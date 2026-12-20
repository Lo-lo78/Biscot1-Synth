// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64NativeCompiler.h"
#include "TrackerC64Song.h"
#include "TrackerC64Session.h"
#include <iostream>
#include <c64/c64.h>
#include <sidmemory.h>
using namespace biscot;using namespace biscot::c64tracker;
static void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
static void verifyPRG(const Program& p){
 // Boot the actual emitted SYS stub with the full CIA/VIC/6510 model.
 // BASIC itself is not needed: the KERNAL reset hook jumps to SYS 2061.
 libsidplayfp::c64 machine;machine.setModel(p.config.ntsc?libsidplayfp::c64::NTSC_M:libsidplayfp::c64::PAL_B);
 auto& mem=machine.getMemInterface();mem.setKernal(nullptr);machine.reset();auto prg=p.prg();
 check(prg[0]==1&&prg[1]==8,"PRG load address");mem.fillRam(loadAddress,prg.data()+2,unsigned(prg.size()-2));const uint8_t boot[]={0x78,0xa2,0xff,0x9a,0xa9,0x2f,0x85,0,0xa9,0x37,0x85,1,0xa9,0x1b,0x8d,0x11,0xd0,0xa9,0,0x8d,0x1a,0xd0,0xa9,0x7f,0x8d,0x0d,0xdc,0x8d,0x0d,0xdd,0x4c,0x0d,0x08};mem.fillRam(0x0400,boot,sizeof(boot));mem.installResetHook(0x0400);machine.resetCpu();
 auto tick=[&]{return unsigned(mem.readMemWord(p.tickAddress));};
 auto advance=[&](uint64_t time){auto* scheduler=machine.getEventScheduler();while(uint64_t(scheduler->getTime(libsidplayfp::EVENT_CLOCK_PHI2))<time)machine.clock();};
 const auto start=uint64_t(p.config.clock());advance(start);auto first=tick();advance(start*2);auto second=tick();
 if(!(first>0&&std::abs(double(second)-first-p.config.frameRate())<2.1)){std::cerr<<"PRG ticks "<<first<<" -> "<<second<<", expected "<<p.config.frameRate()<<" / address "<<p.tickAddress<<"\n";throw std::runtime_error("standalone PRG tick rate");}
}
int main(){try{
 for(bool ntsc:{false,true})for(unsigned speed=1;speed<=4;++speed){
  Config slow;slow.ntsc=ntsc;slow.engineSpeed=speed;slow.setNativeStepFrames(slow.maxStepFrames());check(frameCountForStep(slow.stepFrames(),.25)==int(slow.stepFrames()*4),"slow Table has all editable ticks");
  Config c;c.ntsc=ntsc;c.fixedPatternGrid=true;c.setNativeStepFrames(6);double bpm=c.bpm;c.engineSpeed=speed;
  check(c.bpm==bpm&&c.nearestStepFrames(bpm)==6,"BPM unchanged");
  check(c.stepFrames()==6*speed&&frameCountForStep(c.stepFrames())==6*speed&&frameCountForStep(c.stepFrames(),2)==3*speed,"frame expansion / independently scaled local speed");
  check(c.playCycleBudget()<=c.cyclesPerFrame(),"engine budget");
  auto bank=initialBank();auto& tab=bank.at(0);tab.length=1;
  tab.cells(0,0)={{1,60},{2,1.},{2004,3},{2008,0},{2009,0},{2010,15},{2011,0},{3050,0}};
  auto& micro=tab.steps[0].frames;micro[0]={{frameWave,3},{frameTest,1}};micro[1]={{frameTest,0}};micro[6*speed-1]={{framePitch,12}};
  TrackerSongBank songs;for(int k=0;k<2;++k){auto& s=songs.at(k);s.laneLengths={16,16,16};for(int row=0;row<16;row+=4){auto& e=s.atStep(0,row);e.insert(1);e.values[1]=0;e.values[6]=1;}}
  c.songOrder={{0,2},{1,1}};c.songOrder[1].loopTarget=0;c.songOrder[1].loopCount=0;
  auto in=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0);
  check(in.orderFrames.size()==2&&in.orderFrames[0]==0&&in.orderFrames[1]==192*speed,"F3 same musical positions");
  check(in.playCalls()>=288*speed,"same song length");
  for(auto profile:{ExportProfile::fast,ExportProfile::compact}){
   auto p=compileGeneralNative(in,profile);
   check(p.fits()&&p.zeroPageBytes==0,"CPU/RAM/ZP budget");
   auto sid=p.sid();check(sid[18]==0&&sid[19]==0&&sid[20]==0&&sid[21]==(speed>1?1:0),"PSID playback flag");
   auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
   if(!v.complete)throw std::runtime_error(v.error);
   if(speed>1)verifyPRG(p);
   Session session(p,44100.);check(session.render(nullptr,nullptr,44100),"render first second");auto first=session.currentFrame.load();
   check(session.render(nullptr,nullptr,44100),"render second second");auto second=session.currentFrame.load();
   double delta=double(second)-double(first);
   check(std::abs(delta-c.frameRate())<2.1,"actual PSID CIA tick frequency");
   Session::SeekState pt;check(session.saveSeekState(pt),"CIA checkpoint");
   std::array<float,1024> l{},r{},x{},y{};check(session.render(l.data(),r.data(),l.size()),"render reference");
   Session resumed(p,44100.);check(resumed.restoreSeekState(pt)&&resumed.render(x.data(),y.data(),x.size())&&l==x&&r==y,"CIA bit exact seek");
   std::cout<<(ntsc?"NTSC ":"PAL ")<<speed<<"x "<<(profile==ExportProfile::fast?"Fast":"Compact")<<": "<<delta<<" ticks/s, "<<p.sidFileSize()<<" bytes, peak "<<v.peakCycles<<" cycles ("<<100.*v.peakCycles/c.cyclesPerFrame()<<"%)\n";
  }
  auto p=compileArrangement(c,{&bank,&bank},{&songs,&songs},0);check(p.fits(),"legacy preview fits");if(speed>1)verifyPRG(p);
  Session preview(p,44100.);check(preview.render(nullptr,nullptr,44100),"legacy preview render");auto f=preview.currentFrame.load();
  check(preview.render(nullptr,nullptr,44100)&&std::abs(double(preview.currentFrame.load())-f-c.frameRate())<2.1,"legacy CIA preview rate");
  // The frame editor auditions a bounded engine tick, not an entire raster.
  if(speed==4){
   Config isolated=c;isolated.fixedPatternGrid=false;isolated.songOrder.clear();
   TrackerSong single;single.laneLengths={1,1,1};auto& e=single.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=1;
   auto f1=compileSong(isolated,{&bank,&bank},{&single,&single});
   Session micro(f1,44100.,false,true);check(micro.prepareFrameAudition(6*speed-1),"last expanded frame preview");
   std::array<float,1024> l{},r{};check(micro.renderMonitor(l.data(),r.data(),l.size())&&micro.monitorFinished.load(),"bounded expanded tick");
   const auto bound=unsigned(std::llround(44100./c.frameRate()));for(unsigned i=bound;i<l.size();++i)check(l[i]==0&&r[i]==0,"no audio beyond preview tick");
  }
 }
 // Both SID models, dual-chip register routing, exact CIA init and Play.
 for(bool ntsc:{false,true}){
  NativeResolvedInput in;in.config.engineSpeed=4;in.config.dual=true;in.config.ntsc=ntsc;in.config.model8580=false;in.config.second8580=true;in.config.loop=true;
  in.frames.resize(1000);for(unsigned chip=0;chip<2;++chip){const unsigned base=32*chip;auto put=[&](unsigned tick,unsigned reg,unsigned val){in.frames[tick].push_back({uint8_t(base+reg),uint8_t(val)});};
   put(0,24,15);put(0,0,50);put(0,1,32);put(0,5,0);put(0,6,0xf0);put(0,4,0x21);
   for(unsigned t=1;t<1000;++t)put(t,0,t&255);
  }
  auto p=compileGeneralNative(in,ExportProfile::fast);check(p.fits(),"dual 4x fit");
  Session dual(p,44100.);check(dual.render(nullptr,nullptr,44100),"dual 4x first second");auto f=dual.currentFrame.load();
  check(dual.render(nullptr,nullptr,44100)&&std::abs(double(dual.currentFrame.load())-f-in.config.frameRate())<2.1,"dual 4x actual CIA rate");
  std::cout<<(ntsc?"NTSC":"PAL")<<" dual SID 4x verified\n";
 }
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
