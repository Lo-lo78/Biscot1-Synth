// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64NativeCompiler.h"
#include "CompilerLabProjectInput.h"
#include <iostream>
#include "TrackerC64Session.h"
#include <c64/c64.h>
#include <sidmemory.h>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static NativeVerification verify(const NativeResolvedInput& in,const Program& p){
 auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
 if(!v.complete)throw std::runtime_error(v.error);
 check(v.zeroPageReads==0&&v.zeroPageWrites==0&&p.zeroPageBytes==0,"ZP free");
 check(v.activeFrameCycles.size()==in.playCalls(),"exact tick count");
 return v;
}
static void records(){
 using namespace nativePhrase;
 for(const auto& r:std::vector<std::vector<Bytes>>{
  {{8,9,10},{1,2,3,4},{3,4,8,9},{2,3},{},{8,9,10}},
  {{},{},{}},{{0,255,1,0},{1,0,254},{254,0,255},{255,0,255,1}},
  {{2,3,4},{1,2,3},{3,4,5}}}){
  auto p=packRecordsOverlapped(r),old=packRecords(r);
  check(p.data.size()<=old.data.size(),"no packing growth");
  for(unsigned i=0;i<r.size();++i){
   check(p.offset[i]+r[i].size()<=p.data.size(),"valid offset");
   check(std::equal(r[i].begin(),r[i].end(),p.data.begin()+p.offset[i]),"exact record payload");
  }
 }
 const std::vector<Bytes> ordered{{2,3,4},{1,2,3},{3,4,5}};
 check(packRecordsOverlapped(ordered).data==Bytes({1,2,3,4,5}),"cross-record overlap");
}
static unsigned loopOffset(const NativeResolvedInput& in){
 unsigned at=0,begin=0;for(unsigned i=0;i<in.sections.size();++i){if(int(i)==in.loopSection)return at;auto s=in.sections[i];at+=(s.end-begin)*s.repeats;begin=s.end;}return 0;
}
static void sections(){
 NativeResolvedInput in;in.config.loop=true;in.loopSection=1;in.frames.resize(41);in.sections={{13,1},{27,3},{41,1}};
 auto split=nativeLane::splitPackingSections(in,5);check(bool(split),"split");
 check(split->sections.size()==7&&split->sections[3].end==27&&split->sections[3].repeats==3,"atomic repeat");
 check(split->loopSection==3&&loopOffset(in)==loopOffset(*split)&&in.playCalls()==split->playCalls(),"loop target remap");
 std::vector<const Frame*> a,b;in.eachPlayFrame([&](auto& f){a.push_back(&f);});split->eachPlayFrame([&](auto& f){b.push_back(&f);});
 for(unsigned i=0;i<a.size();++i)check(a[i]-in.frames.data()==b[i]-split->frames.data(),"exact frame indices");
 in.frames.resize(300);in.sections={{300,1}};in.loopSection=0;check(!nativeLane::splitPackingSections(in,1),"bounded sections");
}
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
static void cpu(){
 for(bool ntsc:{false,true})for(unsigned speed:{1u,2u,3u,4u}){
  NativeResolvedInput in;in.config.ntsc=ntsc;in.config.configureProjectMode(Config::ProjectMode::musicCia,speed);
  in.config.loop=speed!=3;in.loopSection=in.config.loop?1:-1;const unsigned len=unsigned(std::lround(in.config.stepFrames()*8.))+32;in.frames.resize(2*len+48);
  // Register bus test: the same Gate/TEST pair already used by the native
  // verifier, with descending register numbers and empty frames.
  for(unsigned t=0;t<in.frames.size();t+=8)in.frames[t]={{4,0x48},{4,0x41},{11,0x48},{11,0x41},{4,0x40},{24,15}};
  in.sections={{len,1},{len+48,3},{2*len+48,1}};
  for(bool split:{false,true}){
   auto p=nativeLane::emitPackedOperatorStreams(in,split);auto v=verify(in,p);
   check(p.fits()&&p.loopFrame==loopOffset(in)&&v.testIntervals>0&&v.sameFrameTestIntervals>0,"CPU/loop/TEST");
   check(p.recordSteps.size()==in.playCalls(),"original host timeline");
   if(!ntsc&&speed==1&&split)verifyPlayback(p);
  }
 }
}
static void repeatedMotifs(){
 size_t fixedSize=0,fixedGrain=0;
 for(unsigned count:{1u,2u,4u,16u,32u}){
  NativeResolvedInput in;in.config.configureProjectMode(Config::ProjectMode::musicCia,1);
  in.config.loop=true;in.loopSection=1;
  auto section=[&](unsigned tag){
   const auto at=unsigned(in.frames.size());in.frames.resize(at+16);
   in.frames[at]={{4,0x48},{4,0x41},{11,0x40},{24,uint8_t(tag)}};
   in.frames[at+8]={{4,0x40},{11,0x48},{11,0x41}};
   in.sections.push_back({unsigned(in.frames.size()),1});
  };
  section(3);for(unsigned i=0;i<count;++i){section(4);section(5);}section(6);
  auto folded=foldRepeatedSectionMotifs(in);
  check(bool(folded)==(count>1),"motif discovery");
  const auto& encoded=folded?*folded:in;
  check(encoded.playCalls()==in.playCalls()&&loopOffset(encoded)==loopOffset(in),"motif exact duration and loop entry");
  if(folded)check(encoded.sections.size()==3&&encoded.sections[1].repeats==count,"motif counted once");
  auto p=nativeLane::emitPackedOperatorStreams(in,false,nullptr,&encoded,true);
  verify(in,p);check(p.recordSteps.size()==in.playCalls()&&p.loopFrame==loopOffset(in),"motif host metadata");
  if(count==2)fixedSize=p.sidFileSize();
  if(count>2)check(p.sidFileSize()==fixedSize,"constant bytes for repeated motif");
  auto chunked=nativeLane::emitPackedOperatorStreams(in,false,nullptr,&encoded,true,8);
  verify(in,chunked);
  if(count==2)fixedGrain=chunked.sidFileSize();
  if(count>2)check(chunked.sidFileSize()==fixedGrain,"constant bytes for chunked motif");
  std::cout<<"motif repeats "<<count<<", bytes "<<p.sidFileSize()<<", ticks "<<in.playCalls()<<std::endl;
 }
}
static void project(const char* path){
 auto pr=compilerlab::loadProject(path);compilerlab::checkFragments(pr);
 // The private test projects were saved in Music CIA mode. Older standalone
 // reader does not import the mode field, so restore it explicitly here.
 pr.cfg.configureProjectMode(Config::ProjectMode::musicCia,pr.cfg.engineSpeed);
 auto in=resolveNativeArrangement(pr.cfg,{&pr.patterns[0],&pr.patterns[1]},{&pr.songs[0],&pr.songs[1]},pr.start);
 auto old=compileGeneralNative(in,ExportProfile::fast),now=compileGeneralNative(in,ExportProfile::fast,nullptr,true);
 auto v=verify(in,now);check(now.sidFileSize()<=old.sidFileSize()&&now.monitor.used<=old.monitor.used&&v.peakCycles<=std::max(old.monitor.peakCycles,in.config.cyclesPerFrame()*24/100),"automatic fallback / bounded peak");
 check(now.recordSteps==old.recordSteps&&now.loopFrame==old.loopFrame&&now.orderFrames==old.orderFrames,"unchanged host metadata");
 std::cout<<path<<" "<<in.config.engineSpeed<<"x "<<in.config.cyclesPerFrame()<<" cycles/tick, "<<in.playCalls()<<" ticks; old "<<old.sidFileSize()<<" RAM "<<old.monitor.used<<" peak "<<old.monitor.peakCycles<<" mean "<<old.monitor.nominalMeanCycles<<"; new "<<now.sidFileSize()<<" RAM "<<now.monitor.used<<" peak "<<v.peakCycles<<" mean "<<v.meanCycles<<" writes "<<v.writes<<" BSS "<<now.bssBytes<<std::endl;
 if(now.sidFileSize()<old.sidFileSize()){auto b=now.sid();std::ofstream f(std::filesystem::path(path).filename().string()+".packed.sid",std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());}
}
int main(int argc,char** argv){try{
 records();sections();cpu();repeatedMotifs();std::cout<<"Exact record overlap, section subdivision, repeated sections, PAL/NTSC 1x-4x CPU passed"<<std::endl;
 for(int i=1;i<argc;++i)project(argv[i]);
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<std::endl;return 1;}}
