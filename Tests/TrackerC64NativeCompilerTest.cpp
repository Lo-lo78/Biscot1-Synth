// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/TrackerC64NativeCompiler.h"
#include "CompilerLabProjectInput.h"
#include <iostream>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static void test(const std::string& tag,const NativeResolvedInput& in){
 const auto legacy=compileResolvedLegacy(in);
 for(auto profile:{ExportProfile::fast,ExportProfile::compact}){
  auto p=compileGeneralNative(in,profile);
  check(p.profile==profile&&p.fits()&&p.monitor.used==p.image.size()+p.bssBytes&&p.zeroPageBytes==0,"native memory report");
  const auto sid=p.sid();const auto prg=p.prg();const auto ref=legacy.sid();
  check(sid.size()==p.sidFileSize()&&sid[120]==p.freePageStart&&sid[121]==p.freePageCount&&prg.size()==p.image.size()+2,"container metadata");
  check(std::equal(sid.end()-8,sid.end(),ref.end()-8),"Legacy duration metadata");
  check(p.loopFrame==legacy.loopFrame&&p.config.loop==legacy.config.loop&&p.monitor.frameCycles.size()==in.playCalls(),"loop, frames");
  check(p.monitor.nominalFrameCycles.size()==in.playCalls()&&p.monitor.nominalPeakCycles==p.monitor.peakCycles,"nominal CPU");
  if(profile==ExportProfile::compact)check(p.changedWriteTiming==0,"Compact exact timing");
  if(tag=="Portamentio 4 repeats"||tag=="Portamentio original"){
   check(p.nativeMathKernel&&sid.size()<=3500&&p.monitor.peakCycles<=(profile==ExportProfile::fast?2400u:4000u),"Research 10 regression");
  }
  if(tag=="Portamentio 4 repeats"){
   NativeImageView view{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount};
   auto stress=verifyZeroPageFreeImage(in,view,80000000,10000);
   check(stress.complete&&stress.playCalls==10000&&stress.writes==32764,"Portamentio 10000 call stress");
   std::cout<<"10000-call stress "<<exportProfileName(profile)<<": "<<stress.writes<<" ordered SID writes, ZP "<<stress.zeroPageReads<<"/"<<stress.zeroPageWrites<<"\n";
  }
  std::cout<<tag<<" "<<exportProfileName(profile)<<": file "<<sid.size()<<" loaded "<<p.image.size()<<" BSS "<<p.bssBytes<<" RAM "<<p.monitor.used<<" mean "<<p.monitor.nominalMeanCycles<<" peak "<<p.monitor.peakCycles<<" changed cycles "<<p.changedWriteTiming<<" Legacy quick "<<ref.size()<<"\n";
 }
}
int main(int argc,char** argv){try{
 // codec stress: all bytes, constant, signed modular affine, packed
 // escapes, varying patterns, empty streams, and first/second differences.
 std::vector<std::vector<uint8_t>> data{{},{1},{1,1,1,1,1}};
 for(unsigned kind=0;kind<5;++kind){std::vector<uint8_t> v;for(unsigned i=0;i<1000;++i)v.push_back(uint8_t(kind==0?i*3:kind==1?i*i:kind==2?(i%17?i%5:i):kind==3?(i%141<80?i%141:77):i*73+(i/3)));data.push_back(v);}
 for(auto& d:data)for(bool n:{false,true})for(bool fast:{false,true})check(native61::unpack(native61::packRuns(d,n,fast),d.size())==d,"stream roundtrip");
 for(bool dual:{false,true})for(bool ntsc:{false,true})for(bool loop:{false,true}){
  NativeResolvedInput in;in.config.dual=dual;in.config.ntsc=ntsc;
  for(unsigned t=0;t<270;++t){Frame f;if(t%9){f={{0,uint8_t(t*7)},{1,uint8_t(t/30)},{2,uint8_t(t*t)},{3,8}};if(t%11==0)f.insert(f.end(),{{4,0x48},{5,0xa2},{4,0x41},{6,0x93}});if(dual)f.insert(f.end(),{{32,uint8_t(t*19)},{36,0x40},{36,0x41},{57-1,15}});}in.frames.push_back(f);}
  in.sections={{130,3},{270,2}};in.loopSection=loop?1:-1;test(std::string(dual?"Dual ":"Single ")+(ntsc?"NTSC ":"PAL ")+(loop?"loop":"finite"),in);
 }
 // Maximum ordered write packet, >255 unique shapes and 256 repetition counter.
 {NativeResolvedInput in;in.config.dual=true;for(unsigned i=0;i<260;++i){Frame f;for(unsigned j=0;j<9;++j)f.push_back({uint8_t((i>>j)&1?32:0),uint8_t(j)});in.frames.push_back(f);}Frame f;for(unsigned j=0;j<126;++j)f.push_back({uint8_t(j%2?36:4),uint8_t(j)});in.frames.push_back(f);in.sections={{261,1}};test("Literal shapes / 126 writes",in);}
 {NativeResolvedInput in;in.frames={Frame{{0,1},{4,0x41}},Frame{{4,0x40}},Frame{}};in.sections={{3,256}};test("256 repeats",in);}
 if(argc==3){for(int i=1;i<argc;++i){auto proj=compilerlab::loadProject(argv[i]);compilerlab::checkFragments(proj);if(i==1){auto original=resolveNativeArrangement(proj.cfg,{&proj.patterns[0],&proj.patterns[1]},{&proj.songs[0],&proj.songs[1]},proj.start);test("Portamentio original",original);proj.songs[0].at(proj.start).songRepeat=4;}
   auto in=resolveNativeArrangement(proj.cfg,{&proj.patterns[0],&proj.patterns[1]},{&proj.songs[0],&proj.songs[1]},proj.start);
   test(i==1?"Portamentio 4 repeats":"Bassoloso2",in);}}
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
