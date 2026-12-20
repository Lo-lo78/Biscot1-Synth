// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64CompilerInput.h"
#include <c64/CPU/mos6510.h>

namespace biscot::c64tracker {
// Initial conservative memory contract for new kernels: contiguous writable
// image+BSS below BASIC ROM; no borrowing ZP (including $00/$01), unrelated I/O,
// writes to unrelated host RAM, or implicit external code. Host stack is
// the only exception. It is not a real-machine relocation/IRQ guarantee.
struct NativeImageView {
 std::span<const uint8_t> image;
 unsigned load=loadAddress,init=0,play=0,bssBytes=0;
 uint8_t freePageStart=0,freePageCount=0; // explicit PSID driver range
};
struct NativeVerification {
 bool complete=false;
 std::string error;
 unsigned loadedBytes=0,bssBytes=0,ownedBytes=0,playCalls=0,peakCycles=0;
 double meanCycles=0.;
 std::vector<unsigned> activeFrameCycles;
 uint64_t writes=0,changedBufferedTiming=0;
 unsigned zeroPageReads=0,zeroPageWrites=0,firstBadAddress=0;
 unsigned gateIntervals=0,sameFrameGateIntervals=0,testIntervals=0,sameFrameTestIntervals=0;
 uint64_t minGateOffCycles=0,minTestCycles=0;
};
// Always verify against the resolved source, NOT Program::writesAt() from
// the candidate. A backend must supply memory metadata including BSS. This
// is a flat bus, no VIC/CIA/IRQ/NMI, no analog sound-equivalence assertion.
inline NativeVerification verifyZeroPageFreeImage(const NativeResolvedInput& source,const NativeImageView& code,
 uint64_t maxSchedulerSteps=80000000,unsigned minCalls=0,const DeepCompileOptions* work=nullptr){
 NativeVerification out;
 auto reject=[&](const char* reason){out.error=reason;return out;};
 constexpr unsigned limit=0xa000;
 if(code.load<loadAddress||code.load>=limit||code.image.empty()||code.image.size()>limit-code.load||
    code.bssBytes>limit-code.load-code.image.size())return reject("Image/BSS outside supported writable RAM");
 const unsigned loadedEnd=code.load+unsigned(code.image.size()),ownedEnd=loadedEnd+code.bssBytes;
 if(code.init<code.load||code.init>=loadedEnd||code.play<code.load||code.play>=loadedEnd)return reject("Init/Play outside loaded image");
 out.loadedBytes=unsigned(code.image.size());out.bssBytes=code.bssBytes;out.ownedBytes=out.loadedBytes+out.bssBytes;
 // Do not leave page allocation implicit. The full BSS pages must be
 // excluded from the available host driver range, even if partially used.
 if(!code.freePageCount||code.freePageStart<(ownedEnd+255)/256||
    unsigned(code.freePageStart)+code.freePageCount>limit/256)return reject("No safe explicit PSID driver page range");
 if(source.frames.empty()||source.frames.size()>maxArrangementFrames||source.loopSection< -1||
    source.loopSection>=int(source.sections.size()))return reject("Invalid source timeline");
 unsigned begin=0;uint64_t total=0,loopFrame=0;
 for(unsigned i=0;i<source.sections.size();++i){auto s=source.sections[i];
  if(s.end<=begin||s.end>source.frames.size()||s.repeats<1||s.repeats>256)return reject("Invalid source section");
  if(int(i)==source.loopSection)loopFrame=total;
  total+=uint64_t(s.end-begin)*s.repeats;begin=s.end;
 }
 if(!source.sections.empty()&&(begin!=source.frames.size()||total>maxArrangementFrames))return reject("Invalid source section coverage");
 std::vector<const Frame*> expected;
 expected.reserve(source.playCalls());source.eachPlayFrame([&](const Frame& f){expected.push_back(&f);});
 const bool loop=source.sections.empty()?source.config.loop:source.loopSection>=0;
 const uint64_t count=std::max<uint64_t>(minCalls,expected.size()+(loop?expected.size()-loopFrame:2));
 if(count>maxArrangementFrames*2ull)return reject("Verification call budget exceeded");
 Frame init;
 for(unsigned r=25;r>0;--r){init.push_back({uint8_t(r-1),0});if(source.config.dual)init.push_back({uint8_t(r+31),0});}
 struct Bus final:libsidplayfp::CPUDataBus {
  libsidplayfp::EventScheduler scheduler;
  std::array<uint8_t,65536> ram{};
  const std::vector<const Frame*>& expected;
  const Frame& init;
  const NativeImageView& code;
  NativeVerification& result;
  const unsigned ownedEnd;
  const unsigned frameCycles,budget,latch;
  const bool cia;
  unsigned ciaWrites=0;bool ciaRead=false;
  const bool loop,dual;
  const uint64_t loopFrame;
  uint64_t activeTotal=0;
  unsigned index=0,position=0,salt=0;
  bool active=false,initializing=true,entered=false,valid=true,restarting=false;
  libsidplayfp::event_clock_t start=0;
  std::array<bool,6> gate{};
  std::array<uint64_t,6> off{};
  std::array<unsigned,6> offFrame{};
  std::array<bool,6> haveOff{},test{};
  std::array<uint64_t,6> testOn{};
  std::array<unsigned,6> testFrame{};
  const Frame empty;
  Bus(const std::vector<const Frame*>& e,const Frame& i,const NativeImageView& c,NativeVerification& r,unsigned end,const Config& cfg,bool l,bool d,uint64_t lf)
   :expected(e),init(i),code(c),result(r),ownedEnd(end),frameCycles(cfg.cyclesPerFrame()),budget(cfg.playCycleBudget()),latch(cfg.ciaTimerLatch()),cia(cfg.engineMultiplier()>1),loop(l),dual(d),loopFrame(lf){}
  void fail(const char* reason,unsigned a=0){if(valid){valid=false;result.error=reason;result.firstBadAddress=a;}}
  const Frame& frame()const {if(index<expected.size())return *expected[index];if(loop)return *expected[loopFrame+(index-expected.size())%(expected.size()-loopFrame)];return empty;}
  bool sid(unsigned a)const{return (a>=0xd400&&a<=0xd418)||(dual&&a>=0xd420&&a<=0xd438);}
  bool owned(unsigned a)const{return a>=code.load&&a<ownedEnd;}
  void poisonHost(){for(unsigned i=0;i<256;++i)ram[i]=uint8_t(i*37+salt*13+1);++salt;}
  // Indexed STA performs a CPU dummy read from SID. The flat bus cannot
  // distinguish that from a deliberate SID read; allow only SID addresses.
  uint8_t cpuRead(uint_least16_t a)override{
   if(a==(initializing?code.init:code.play))entered=true;
   if(entered){
    if(cia&&initializing&&a==0xdc0d&&ciaWrites==3&&!ciaRead){ciaRead=true;return 0;}
    if(a<0x100){++result.zeroPageReads;fail("Zero Page read",a);}
    else if(!owned(a)&&!(a>=0x100&&a<0x200)&&!(a>=0x400&&a<0x41a)&&!sid(a))fail("Read outside declared memory",a);
   }
   return ram[a];
  }
  void cpuWrite(uint_least16_t a,uint8_t v)override{
   const auto now=scheduler.getTime(libsidplayfp::EVENT_CLOCK_PHI2);
   if(a==0x0200){
    if(active||(!entered&&initializing)|| (initializing&&(position!=init.size()||(cia&&(ciaWrites!=4||!ciaRead))))){fail("Invalid Init or Play marker",a);return;}
    if(restarting){ram[0x0418]=0x0a;restarting=false;}
    active=true;initializing=false;entered=false;position=0;start=now;poisonHost();return;
   }
   if(a==0x0201){
    if(!active||!entered||position!=frame().size()){fail("Missing or incomplete Play writes",a);return;}
    const auto elapsed=now-start;const auto cycles=elapsed>=12?unsigned(elapsed-12):0u;
    if(cycles>=budget){fail("Play exceeds nominal engine-tick budget",a);return;}
    if(index<expected.size()){activeTotal+=cycles;result.activeFrameCycles.push_back(cycles);}
    result.peakCycles=std::max(result.peakCycles,cycles);++index;result.playCalls=index;
    active=false;entered=false;return;
   }
   if(entered){
    if(cia&&initializing&&a>=0xdc00&&a<=0xdc0f){
     const unsigned addresses[]={0xdc0e,0xdc04,0xdc05,0xdc0e};
     const unsigned values[]={0,latch&255,latch>>8,0x11};
     if(ciaWrites>=4||addresses[ciaWrites]!=a||values[ciaWrites]!=v||(ciaWrites==3&&!ciaRead)){fail("Invalid CIA timer initialization",a);return;}
     ++ciaWrites;return;
    }
    if(a<0x100){++result.zeroPageWrites;fail("Zero Page write",a);}
    else if(!owned(a)&&!(a>=0x100&&a<0x200)&&!sid(a))fail("Write outside declared memory",a);
   }
   ram[a]=v;
   if(!sid(a)||(!initializing&&!active))return;
   const auto& wanted=initializing?init:frame();
   const unsigned reg=a-0xd400;
   if(position>=wanted.size()||wanted[position].reg!=reg||wanted[position].value!=v){fail("Ordered SID register/value mismatch",a);return;}
   if(active){
    const auto cycle=unsigned(now-start);++result.writes;
    if(cycle!=40+28*position)++result.changedBufferedTiming;
    const unsigned r=reg%32;
    if(r==4||r==11||r==18){
     const unsigned voice=(reg/32)*3+r/7;const bool g=(v&1)!=0;
     const uint64_t global=uint64_t(index)*frameCycles+cycle;
     if(gate[voice]&&!g){off[voice]=global;offFrame[voice]=index;haveOff[voice]=true;}
     if(!gate[voice]&&g&&haveOff[voice]){
      const auto gap=global-off[voice];
      if(!result.gateIntervals||gap<result.minGateOffCycles)result.minGateOffCycles=gap;
      ++result.gateIntervals;if(offFrame[voice]==index)++result.sameFrameGateIntervals;haveOff[voice]=false;
     }
     gate[voice]=g;
     const bool t=(v&8)!=0;
     if(!test[voice]&&t){testOn[voice]=global;testFrame[voice]=index;}
     if(test[voice]&&!t){const auto gap=global-testOn[voice];if(!result.testIntervals||gap<result.minTestCycles)result.minTestCycles=gap;
      ++result.testIntervals;if(testFrame[voice]==index)++result.sameFrameTestIntervals;}
     test[voice]=t;
    }
   }
   ++position;
  }
 } bus(expected,init,code,out,ownedEnd,source.config,loop,source.config.dual,loopFrame);
 std::copy(code.image.begin(),code.image.end(),bus.ram.begin()+code.load);
 for(unsigned a=loadedEnd;a<ownedEnd;++a)bus.ram[a]=uint8_t(0x5b+(a-loadedEnd)*31);
 bus.poisonHost();
 const std::array<uint8_t,26> caller{0x78,0xd8,0xa2,0xff,0x9a,0xa9,0,0x20,uint8_t(code.init),uint8_t(code.init>>8),0xa9,0,0x8d,0,2,0x20,uint8_t(code.play),uint8_t(code.play>>8),0xa9,0,0x8d,1,2,0x4c,0x0a,4};
 std::copy(caller.begin(),caller.end(),bus.ram.begin()+0x0400);bus.ram[0xfffc]=0;bus.ram[0xfffd]=4;
 libsidplayfp::MOS6510 cpu(bus.scheduler,bus);bus.scheduler.reset();cpu.reset();
 try{for(uint64_t i=0;i<maxSchedulerSteps&&bus.valid&&bus.index<count;++i){if(work&&(i&32767u)==0)work->update(46+unsigned(50ull*bus.index/count));bus.scheduler.clock();}}
 catch(const libsidplayfp::MOS6510::haltInstruction&){bus.fail("6510 halted");}
 if(!bus.valid)return out;
 if(bus.index!=count)return reject("Incomplete CPU verification (scheduler budget)");
 out.meanCycles=double(bus.activeTotal)/expected.size();
 // Re-enter Init on the SAME already self-modified image. Poison BSS and
 // host ZP again, then verify the beginning without mixing its measurements
 // into the first full traversal's CPU statistics.
 auto full=std::move(out);out=NativeVerification{};
 bus.ram[0x0418]=0x05;bus.restarting=true;bus.initializing=true;bus.entered=false;bus.ciaWrites=0;bus.ciaRead=false;
 bus.index=bus.position=0;bus.activeTotal=0;bus.gate.fill(false);bus.test.fill(false);bus.haveOff.fill(false);
 for(unsigned a=loadedEnd;a<ownedEnd;++a)bus.ram[a]=uint8_t(0x9d+(a-loadedEnd)*13);
 bus.poisonHost();
 const unsigned restartCalls=unsigned(std::min<size_t>(expected.size(),256));
 try{for(uint64_t i=0;i<maxSchedulerSteps&&bus.valid&&bus.index<restartCalls;++i){if(work&&(i&32767u)==0)work->update(97+unsigned(2ull*bus.index/restartCalls));bus.scheduler.clock();}}
 catch(const libsidplayfp::MOS6510::haltInstruction&){bus.fail("6510 halted after reinitialization");}
 if(!bus.valid||bus.index!=restartCalls){if(out.error.empty())out.error="Incomplete Init restart verification";return out;}
 if(out.changedBufferedTiming&&!full.changedBufferedTiming)return reject("Write timing changed after reinitialization");
 full.complete=true;return full;
}
} // namespace biscot::c64tracker
