// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64NativeCompiler.h"
#include "CompilerLabProjectInput.h"
#include <iostream>
#ifdef TEST_LANE_FULL_PLAYBACK
#include "TrackerC64Session.h"
#include <c64/c64.h>
#include <sidmemory.h>
#endif
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}

static NativeVerification verify(const NativeResolvedInput& in,const Program& p){
 auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount},80000000);
 if(!v.complete)throw std::runtime_error(v.error);
 check(v.zeroPageReads==0&&v.zeroPageWrites==0&&p.zeroPageBytes==0,"ZP free");
 check(v.activeFrameCycles.size()==in.playCalls(),"complete active timeline");
 return v;
}

#ifdef TEST_LANE_FULL_PLAYBACK
static void verifyPlayback(const Program& p){
 // Boot the actual PRG stub with the full CIA/VIC/MOS6510 model.
 libsidplayfp::c64 machine;machine.setModel(p.config.ntsc?libsidplayfp::c64::NTSC_M:libsidplayfp::c64::PAL_B);
 auto& mem=machine.getMemInterface();mem.setKernal(nullptr);machine.reset();auto prg=p.prg();
 mem.fillRam(loadAddress,prg.data()+2,unsigned(prg.size()-2));
 const uint8_t boot[]={0x78,0xa2,0xff,0x9a,0xa9,0x2f,0x85,0,0xa9,0x37,0x85,1,0xa9,0x1b,0x8d,0x11,0xd0,0xa9,0,0x8d,0x1a,0xd0,0xa9,0x7f,0x8d,0x0d,0xdc,0x8d,0x0d,0xdd,0x4c,0x0d,0x08};
 mem.fillRam(0x0400,boot,sizeof(boot));mem.installResetHook(0x0400);machine.resetCpu();
 auto tick=[&]{return unsigned(mem.readMemWord(p.tickAddress));};
 auto advance=[&](uint64_t time){auto* scheduler=machine.getEventScheduler();while(uint64_t(scheduler->getTime(libsidplayfp::EVENT_CLOCK_PHI2))<time)machine.clock();};
 const auto start=uint64_t(p.config.clock());advance(start);auto first=tick();advance(start*2);auto second=tick();
 check(first>0&&std::abs(double(second)-first-p.config.frameRate())<2.1,"new PRG CIA tick frequency");
 Session session(p,44100.);check(session.render(nullptr,nullptr,44100),"new PSID first second");first=session.currentFrame.load();
 check(session.render(nullptr,nullptr,44100),"new PSID second second");second=session.currentFrame.load();
 check(std::abs(double(second)-first-p.config.frameRate())<2.1,"new PSID CIA tick frequency");
 Session::SeekState pt;check(session.saveSeekState(pt),"new PSID save checkpoint");
 std::array<float,1024> l{},r{},x{},y{};check(session.render(l.data(),r.data(),l.size()),"new PSID render reference");
 Session resumed(p,44100.);check(resumed.restoreSeekState(pt)&&resumed.render(x.data(),y.data(),x.size())&&l==x&&r==y,"new PSID exact seek");
}
#endif

// Exercise wide phases, modulo Q8 generation, narrow and delta streams,
// literal exceptions, empty ticks and an intentionally descending SID write
// order. Repetition and loop target must reset phase and both wait counters.
static void lanes(bool ntsc,unsigned speed,bool loop){
 NativeResolvedInput in;in.config.engineSpeed=speed;in.config.ntsc=ntsc;in.config.loop=loop;in.loopSection=loop?1:-1;
 nativePhrase::Generated gen;gen.source.fill(-1);gen.source[2]=gen.source[9]=0;gen.source[21]=1;gen.source[22]=2;
 const unsigned period=448,half=period/2;
 for(unsigned sec=0;sec<2;++sec){
  gen.periods.push_back(period);gen.tables.emplace_back(3);
  auto& row=gen.tables.back();
  for(unsigned t=0;t<period;++t){
   unsigned phase=(t+sec*17)%period;unsigned distance=std::min(phase,period-phase);
   row[0].push_back(uint8_t(((1300+distance*8422)&65535)>>8));
   row[1].push_back(uint8_t((phase*3)%8));
   row[2].push_back(uint8_t(100+(distance/3)+(phase%11==0?7:0)));
  }
  check(bool(nativeLane::fitTriangle(row[0])),"wide exact Q8 triangle");
  for(unsigned t=0;t<period*2+37;++t){
   Frame f;
   if(t%13){
    if(t%48==1){for(unsigned v=0;v<3;++v){unsigned o=7*v;f.push_back({uint8_t(o+4),0x40});f.push_back({uint8_t(o+5),0x23});f.push_back({uint8_t(o+0),uint8_t(t)});f.push_back({uint8_t(o+1),32});f.push_back({uint8_t(o+6),0xf0});}}
    f.push_back({2,row[0][t%period]});f.push_back({9,row[0][t%period]});
    f.push_back({21,row[1][t%period]});f.push_back({22,uint8_t(t==103?193:row[2][t%period])});
    if(t%48==1){f.push_back({4,0x48});f.push_back({4,0x40});f.push_back({4,0x41});}
   }
   in.frames.push_back(std::move(f));
  }
  in.sections.push_back({unsigned(in.frames.size()),sec==1?3u:1u});
 }
 auto encoded=in;unsigned begin=0;
 for(unsigned sec=0;sec<in.sections.size();++sec){
  for(unsigned t=begin;t<in.sections[sec].end;++t)for(auto& w:encoded.frames[t]){
   auto id=gen.source[w.reg];
   if(id>=0&&w.value==gen.tables[sec][id][(t-begin)%period]){w.reg+=64;w.value=0;++gen.replacements;}
  }
  begin=in.sections[sec].end;
 }
 auto m=nativeLane::make(encoded,0,2,{},14,3);
 auto p=nativeLane::emit(in,m,gen,0,14,true,true,true);
 auto v=verify(in,p);
 check(p.nativeLaneKernel&&p.nativeModulationKernel&&p.fits(),"native lane flags and hardware budget");
 check(p.sid()[21]==1,"CIA PSID");
 check(p.config.loop==loop&&p.loopFrame==(loop?in.sections[0].end:0),"loop semantics");
 // This same synthetic stream is profitable and inside the 2x limit,
 // but its measured CPU load is above the 4x selection guard.
 if(!ntsc&&(speed==2||speed==4)){
  auto selected=compileGeneralNative(in,ExportProfile::fast);auto measured=verify(in,selected);
  check(selected.nativeLaneKernel==(speed==2),"automatic selection / CPU guard");
  if(speed==2)check(measured.peakCycles<=in.config.cyclesPerFrame()*24/100&&measured.meanCycles<=in.config.cyclesPerFrame()*.12,"balanced limits");
  else check(v.peakCycles>in.config.cyclesPerFrame()*24/100&&selected.fits(),"over-budget lane rejected");
  std::cout<<"Selection "<<speed<<"x: "<<selected.sidFileSize()<<" bytes, peak "<<measured.peakCycles<<" cycles\n";
 }
#ifdef TEST_LANE_FULL_PLAYBACK
 verifyPlayback(p);
#endif
 std::cout<<(ntsc?"NTSC ":"PAL ")<<speed<<"x "<<(loop?"loop":"finite")<<", SID "<<p.sidFileSize()<<", "<<v.playCalls<<" calls, "<<v.writes<<" writes, peak "<<v.peakCycles<<" cycles\n";
}

int main(int argc,char** argv){try{
 for(bool ntsc:{false,true})for(unsigned speed=2;speed<=4;++speed)lanes(ntsc,speed,speed!=3);
 // A small 2x/4x drum-only program must retain the previous Fast strategy.
 for(unsigned speed:{1u,2u,4u}){
  NativeResolvedInput in;in.config.engineSpeed=speed;in.frames.resize(64);
  for(unsigned t=0;t<64;t+=8){in.frames[t]={{4,0x80},{0,0x12},{1,0x34},{5,0},{6,0x80},{4,0x81},{24,15}};in.frames[t+2]={{4,0x80}};}
  for(auto profile:{ExportProfile::fast,ExportProfile::compact}){
   auto p=compileGeneralNative(in,profile);
   check(!p.nativeLaneKernel&&p.fits(),"retain smaller established engine");
   verify(in,p);
  }
 }
 // Optional private real-project regression, never bundled in the source.
 if(argc>1){
  auto project=compilerlab::loadProject(argv[1]);
  auto in=resolveNativeArrangement(project.cfg,{&project.patterns[0],&project.patterns[1]},{&project.songs[0],&project.songs[1]},project.start);
  auto p=compileGeneralNative(in,ExportProfile::fast);auto v=verify(in,p);
  check(p.nativeLaneKernel&&p.sidFileSize()==11992&&v.peakCycles==2004,"balanced 2x reference candidate");
  std::cout<<"Reference: "<<p.sidFileSize()<<" bytes, mean "<<v.meanCycles<<", peak "<<v.peakCycles<<", BSS "<<p.bssBytes<<"\n";
 }
 std::cout<<"Native modulation, ordered streams and fallback passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
