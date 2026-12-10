// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "player.h"
#include <array>
#include <algorithm>
#include <cstring>
#include <type_traits>
#include <stdexcept>
namespace libsidplayfp {
// No raw object copies, pointers, callbacks or vtables in the archive.
// This format is private, ephemeral and only valid for an identical loaded tune/config.
class C64SeekState {
 std::vector<uint8_t>* out=nullptr;
 const std::vector<uint8_t>* in=nullptr;
 size_t pos=0;
 std::array<Event*,64> events{};
 size_t eventCount=0;
 template<class T> void field(T& v) {
  static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T>);
  if(out){auto* p=reinterpret_cast<const uint8_t*>(&v);out->insert(out->end(),p,p+sizeof(T));}
  else {if(pos>in->size()||sizeof(T)>in->size()-pos)throw std::runtime_error("Invalid C64 seek state");std::memcpy(&v,in->data()+pos,sizeof(T));pos+=sizeof(T);}
 }
 template<class... T> void fields(T&... v){(field(v),...);}
 template<class... T> void registerEvents(T&... v){((events.at(eventCount++)=static_cast<Event*>(&v)),...);}
 void timer(Timer& t){fields(t.ciaEventPauseTime,t.pbToggle,t.timer,t.latch,t.lastControlValue,t.state);registerEvents(t,t.m_cycleSkippingEvent);}
 void cia(MOS652X& c){
  field(c.regs);timer(c.timerA);timer(c.timerB);
  auto& i=*c.interruptSource;fields(i.last_clear,i.last_set,i.icr,i.idr,i.idrTemp,i.scheduled,i.asserted);registerEvents(i.interruptEvent,i.updateIdrEvent,i.setIrqEvent,i.clearIrqEvent);
  auto& t=c.tod;fields(t.cycles,t.period,t.todtickcounter,t.isLatched,t.isStopped,t.clock,t.latch,t.alarm);registerEvents(t);
  auto& s=c.serialPort;fields(s.lastSync,s.count,s.cnt,s.cntHistory,s.loaded,s.pending,s.forceFinish,s.model4485);registerEvents(s,s.flipCntEvent,s.flipFakeEvent,s.startSdrEvent,c.bTickEvent);
 }
 template<int Bit> void portBit(dataBit<Bit>& b){fields(b.dataSetClk,b.isFallingOff,b.dataSet);}
 void machine(c64& c){
  fields(c.irqCount,c.oldBAState);auto& cpu=c.cpu;
  fields(cpu.cycleCount,cpu.interruptCycle,cpu.irqAssertedOnPin,cpu.nmiFlag,cpu.rstFlag,cpu.rdy,cpu.adl_carry,cpu.d1x1,cpu.rdyOnThrowAwayRead,cpu.flags,cpu.Register_ProgramCounter,cpu.Cycle_EffectiveAddress,cpu.Cycle_Pointer,cpu.Cycle_Data,cpu.Register_StackPointer,cpu.Register_Accumulator,cpu.Register_X,cpu.Register_Y);
  registerEvents(cpu.m_nosteal,cpu.m_steal,cpu.clearInt);
  cia(c.cia1);field(c.cia1.last_ta);cia(c.cia2);
  auto& v=c.vic;fields(v.rasterClk,v.lineCycle,v.rasterY,v.yscroll,v.areBadLinesEnabled,v.isBadLine,v.rasterYIRQCondition,v.vblanking,v.lpAsserted,v.irqFlags,v.irqMask,v.regs,v.lp,v.sprites.exp_flop,v.sprites.dma,v.sprites.mc_base,v.sprites.mc);
  registerEvents(v,v.badLineStateChangeEvent,v.rasterYIRQEdgeDetectorEvent,v.lightpenTriggerEvent);
  auto& m=c.mmu;fields(m.loram,m.hiram,m.charen,m.ramBank.ram,m.seed);auto& z=m.zeroRAMBank;portBit(z.dataBit6);portBit(z.dataBit7);fields(z.dir,z.data,z.dataRead,z.procPortPins);
  // The ROM and IO bank topology are initialized by loading the same tune.
  // Color RAM has value semantics, but copy its bytes through the public bank.
  std::array<uint8_t,1024> color{};if(out)for(unsigned j=0;j<color.size();++j)color[j]=c.colorRAMBank.peek(j);field(color);if(in){for(unsigned j=0;j<color.size();++j)c.colorRAMBank.poke(j,color[j]);m.updateMappingPHI2();}
  auto& scheduler=c.eventScheduler;field(scheduler.currentTime);
  if(out){unsigned count=0;for(auto* e=scheduler.firstEvent;e;e=e->next){if(++count>eventCount)throw std::runtime_error("Invalid C64 event queue");}field(count);
   for(auto* e=scheduler.firstEvent;e;e=e->next){auto it=std::find(events.begin(),events.begin()+eventCount,e);if(it==events.begin()+eventCount)throw std::runtime_error("Unknown C64 event");unsigned id=unsigned(it-events.begin());fields(id,e->triggerTime);}}
  else {unsigned count=0;field(count);if(count>eventCount)throw std::runtime_error("Invalid C64 event count");Event** link=&scheduler.firstEvent;std::array<bool,64> seen{};
   for(unsigned j=0;j<count;++j){unsigned id=0;event_clock_t time=0;fields(id,time);if(id>=eventCount||seen[id])throw std::runtime_error("Invalid C64 event id");seen[id]=true;auto* e=events[id];e->triggerTime=time;*link=e;link=&e->next;}*link=nullptr;}
 }
 void player(Player& p){machine(p.m_c64);fields(p.m_rand,p.m_startTime);}
public:
 static bool save(Player& p,std::vector<uint8_t>& bytes){try{bytes.clear();bytes.reserve(70000);C64SeekState a;a.out=&bytes;a.player(p);return true;}catch(...){bytes.clear();return false;}}
 static bool restore(Player& p,const std::vector<uint8_t>& bytes){try{if(bytes.empty())return false;C64SeekState a;a.in=&bytes;a.player(p);return a.pos==bytes.size();}catch(...){return false;}}
};
}
