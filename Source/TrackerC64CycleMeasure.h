// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include <c64/CPU/mos6510.h>
#include <numeric>
namespace biscot::c64tracker {
// Run the actual emitted 6510 instructions on the bundled cycle-exact CPU.
// This diagnostic has a flat bus, no VIC-II DMA, CIA or IRQ contention. It
// measures nominal CPU cycles, not available raster time on a real C64.
// Never run on an audio callback. The bounded budget keeps the monitor usable.
struct NominalCycleMeasurement {
 bool complete=false;
 unsigned peak=0;
 double mean=0.;
 std::vector<unsigned> frames;
};
inline NominalCycleMeasurement measureNominalCycles(const Program& p,uint64_t maxCycles=12000000){
 NominalCycleMeasurement out;
 const auto ticks=p.monitor.frameCycles.size();
 if(!p.fits()||!ticks||ticks>65534||p.image.size()>ramTotal)return out;
 struct Bus final:libsidplayfp::CPUDataBus {
  libsidplayfp::EventScheduler scheduler;
  std::array<uint8_t,65536> ram{};
  std::vector<unsigned> costs;
  libsidplayfp::event_clock_t start=0;
  bool active=false;
  uint8_t cpuRead(uint_least16_t a) override{return ram[a];}
  void cpuWrite(uint_least16_t a,uint8_t v) override{
   ram[a]=v;
   if(a==0x0200){active=true;start=scheduler.getTime(libsidplayfp::EVENT_CLOCK_PHI2);}
   if(a==0x0201&&active){active=false;const auto elapsed=scheduler.getTime(libsidplayfp::EVENT_CLOCK_PHI2)-start;
    // Exclude the caller's JSR (6) and marker LDA/STA (2+4).
    costs.push_back(elapsed>=12?unsigned(elapsed-12):0u);}
  }
 } bus;
 std::copy(p.image.begin(),p.image.end(),bus.ram.begin()+loadAddress);
 // Interrupts off, binary mode, valid stack; call Init then Play repeatedly.
 const std::array<uint8_t,26> caller{0x78,0xd8,0xa2,0xff,0x9a,0xa9,0,0x20,uint8_t(p.init),uint8_t(p.init>>8),0xa9,0,0x8d,0,2,0x20,uint8_t(p.play),uint8_t(p.play>>8),0xa9,0,0x8d,1,2,0x4c,0x0a,4};
 std::copy(caller.begin(),caller.end(),bus.ram.begin()+0x0400);bus.ram[0xfffc]=0;bus.ram[0xfffd]=4;
 const auto measuredTicks=ticks+(p.config.loop?std::max<size_t>(256,ticks-p.loopFrame):0);
 bus.costs.reserve(measuredTicks);
 libsidplayfp::MOS6510 cpu(bus.scheduler,bus);bus.scheduler.reset();cpu.reset();
 // This also bounds a malformed or non-returning generated routine.
 try{for(uint64_t i=0;i<maxCycles&&bus.costs.size()<measuredTicks;++i)bus.scheduler.clock();}
 catch(const libsidplayfp::MOS6510::haltInstruction&){return out;}
 if(bus.costs.size()!=measuredTicks)return out; // never present a partial peak as a full-song result
 out.peak=*std::max_element(bus.costs.begin(),bus.costs.end());
 bus.costs.resize(ticks);out.frames=std::move(bus.costs);out.complete=true;
 out.mean=double(std::accumulate(out.frames.begin(),out.frames.end(),uint64_t(0)))/out.frames.size();
 return out;
}
}
