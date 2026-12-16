#pragma once
#include "../Source/TrackerC64Song.h"
#include <iostream>
#include <stdexcept>
inline void testNativeSharedFilterLfo(){
 using namespace biscot; using namespace biscot::c64tracker;
 const auto check=[](bool b,const char* why){if(!b)throw std::runtime_error(why);};
 TrackerPatternBank bank;for(int slot=0;slot<3;++slot)bank.patterns[slot]=TrackerPattern(false);
 for(int slot=0;slot<3;++slot){auto& p=bank.at(slot);p.length=slot==2?16:8;p.cells(0,0)={{1,double(48+slot*7)},{2,1},{2004,3},{2007,2048},{2010,15},{2011,2}};}
 // The two unfiltered voices have local pitch / PWM modulation and explicit routing settings.
 bank.at(0).cells(0,1)={{1114,0},{1115,0}};
 bank.at(1).cells(0,1)={{1114,0},{1115,0}};
 bank.at(0).cells(0,2)={{1123,4},{1124,0},{1133,2}};
 bank.at(1).cells(0,2)={{1136,.15}};
 bank.at(2).cells(0,1)={{1108,1024},{1114,0},{1115,0},{1116,1},{1110,1}};
 bank.at(2).cells(0,2)={{1123,4},{1124,0},{1132,.25}};
 TrackerSong trio;trio.laneLengths={1,1,1};
 for(int op=0;op<3;++op){auto& e=trio.atStep(op,0);e.insert(1);e.values[1]=op;e.values[6]=bank.at(op).length;}
 auto& routing=trio.atStep(2,0);routing.insert(11);routing.values[11]=4;
 auto solo=trio;solo.lanes[0].clear();solo.lanes[1].clear();
 auto read=[](const Program& prog){std::vector<std::array<unsigned,64>> result;std::array<unsigned,64> state{};for(size_t frame=0;frame<prog.monitor.frameCycles.size();++frame){for(auto w:prog.writesAt(frame))state[w.reg]=w.value;result.push_back(state);}return result;};
 for(bool dual:{false,true})for(bool ntsc:{false,true})for(bool explicitFilter:{false,true})for(bool explicitMask:{false,true}){
  Config cfg;cfg.dual=dual;cfg.ntsc=ntsc;cfg.bpm=120;
  auto both=trio,only=solo;if(!explicitMask){both.atStep(2,0).erase(11);only.atStep(2,0).erase(11);}
  if(explicitFilter){for(auto* s:{&both,&only}){auto& r=s->atStep(2,0);r.insert(10);r.values[10]=3;}}
  auto a=read(compileSong(cfg,bank,{&both,&both}));auto b=read(compileSong(cfg,bank,{&only,&only}));
  const unsigned end=unsigned(8*cfg.frameRate()*15./cfg.bpm);const unsigned tail=unsigned(14*cfg.frameRate()*15./cfg.bpm);
  for(unsigned chip=0;chip<(dual?2u:1u);++chip){const auto base=32*chip;bool changed=false,pitch=false,pwm=false;
   auto cut=[&](const auto& r){return (r[base+21]&7)|(r[base+22]<<3);};
   for(unsigned t=1;t<tail;++t){check(cut(a[t])==cut(b[t]),"cutoff must match isolated bass, even with other LFO destinations");check((a[t][base+23]&7)==4,"filter routing remains exclusive");if(t<end){changed|=cut(a[t])!=cut(a[0]);pitch|=a[t][base]!=a[0][base]||a[t][base+1]!=a[0][base+1];pwm|=a[t][base+9]!=a[0][base+9]||a[t][base+10]!=a[0][base+10];}}
   check(changed&&pitch&&pwm,"cutoff, pitch and PWM all move during simultaneous playback");
  }
 }
 std::cout<<"Native shared filter LFO regression passed\n";
}
