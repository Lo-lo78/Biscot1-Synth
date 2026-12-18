// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64NativeVerify.h"
#include "CompilerLabProjectInput.h"
#include <iostream>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int main(int argc,char** argv){try{
 // Small native hand-emitted fixture independent of Research 10. Init
 // clears both chips; Play writes repeated Gate values in source order.
 NativeResolvedInput input;input.config.dual=true;input.config.ntsc=true;input.config.loop=true;
 input.frames={Frame{{4,0x48},{4,0x41},{36,0x48},{36,0x41}}};
 std::vector<uint8_t> img{0xa9,0,0xa2,24,0x9d,0x00,0xd4,0x9d,0x20,0xd4,0xca,0x10,0xf7,0x60};
 const auto play=loadAddress+img.size();
 for(auto w:input.frames[0]){img.insert(img.end(),{0xa9,w.value,0x8d,w.reg,0xd4});}img.push_back(0x60);img.push_back(0xea); // RTS dummy fetch stays inside image.
 NativeImageView view{img,loadAddress,loadAddress,unsigned(play),0,9,0x97};
 auto good=verifyZeroPageFreeImage(input,view,100000,8);
 if(!good.complete)std::cerr<<good.error<<" at "<<std::hex<<good.firstBadAddress<<"\n";
 check(good.complete&&good.writes==32&&good.gateIntervals>=14&&good.testIntervals==16&&good.sameFrameTestIntervals==16&&good.changedBufferedTiming==32,"Dual NTSC verification");
 check(!verifyZeroPageFreeImage(input,view,20,8).complete,"Incomplete CPU budget cannot pass");
 auto bad=input;bad.frames[0][1].value=0x43;check(!verifyZeroPageFreeImage(bad,view,100000,8).complete,"Reject wrong musical value");
 auto layout=view;layout.bssBytes=0x100;check(!verifyZeroPageFreeImage(input,layout).complete,"Reject free-page overlap");
 auto zp=img;zp[play-loadAddress]=0xa5;zp[play-loadAddress+1]=0x70;view.image=zp;
 const auto unsafe=verifyZeroPageFreeImage(input,view,100000,8);check(!unsafe.complete&&unsafe.zeroPageReads,"Reject zero page reads");
 auto zpw=img;zpw[play-loadAddress]=0x85;zpw[play-loadAddress+1]=0x70;view.image=zpw;
 const auto unsafeWrite=verifyZeroPageFreeImage(input,view,100000,8);check(!unsafeWrite.complete&&unsafeWrite.zeroPageWrites,"Reject zero page writes");
 std::cout<<"Synthetic Dual NTSC loop: exact ordered writes; bad value, BSS overlap and ZP accesses rejected\n";
 if(argc==3){
  auto project=compilerlab::loadProject(argv[1]);compilerlab::checkFragments(project);project.songs[0].at(project.start).songRepeat=4;
  auto source=resolveNativeArrangement(project.cfg,{&project.patterns[0],&project.patterns[1]},{&project.songs[0],&project.songs[1]},project.start);
  const auto file=compilerlab::readFile(argv[2]);check(file.size()==3068&&file.starts_with("PSID"),"Expected Research 10 checkpoint");
  const auto u=[&](unsigned i){return unsigned(uint8_t(file.at(i)));};const auto be=[&](unsigned i){return (u(i)<<8)|u(i+1);};
  check(be(6)==124&&be(8)==loadAddress,"Expected checkpoint header");
  const auto raw=std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(file.data()),file.size());
  NativeImageView r10{raw.subspan(be(6)),be(8),be(10),be(12),73,uint8_t(u(120)),uint8_t(u(121))};
  const auto report=verifyZeroPageFreeImage(source,r10,80000000,10000);
  if(!report.complete)std::cerr<<report.error<<" at "<<std::hex<<report.firstBadAddress<<std::dec<<" after "<<report.playCalls<<" calls\n";
  check(report.complete&&report.writes==32764&&report.ownedBytes==3017&&report.peakCycles==2320,"Research 10 source-based verification");
  std::cout<<"Research 10 vs resolved project: "<<report.playCalls<<" calls, "<<report.writes<<" writes, "<<report.changedBufferedTiming<<" changed buffered cycle positions, "<<report.loadedBytes<<" loaded bytes, "<<report.bssBytes<<" BSS, "<<report.ownedBytes<<" total; mean "<<report.meanCycles<<", peak "<<report.peakCycles<<" cycles; ZP "<<report.zeroPageReads<<"/"<<report.zeroPageWrites<<"; Gate intervals "<<report.gateIntervals<<", same frame "<<report.sameFrameGateIntervals<<", shortest "<<report.minGateOffCycles<<" cycles; TEST intervals "<<report.testIntervals<<"\n";
 }
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
