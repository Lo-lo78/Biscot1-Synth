// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/TrackerC64CycleMeasure.h"
#include <c64/CPU/mos6510.h>
#include <iostream>
using namespace biscot::c64tracker;
using namespace libsidplayfp;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
struct TimedWrite {unsigned cycle,reg,value;bool operator==(const TimedWrite&)const=default;};
struct Bus final:CPUDataBus {
 EventScheduler scheduler;
 std::array<uint8_t,65536> ram{};
 std::vector<std::vector<TimedWrite>> frames;
 std::vector<unsigned> costs;
 event_clock_t start=0;
 bool active=false;
 uint8_t cpuRead(uint_least16_t a) override{return ram[a];}
 void cpuWrite(uint_least16_t a,uint8_t v) override{
  ram[a]=v;const auto now=scheduler.getTime(EVENT_CLOCK_PHI2);
  if(a==0x0200){active=true;start=now;frames.emplace_back();}
  if(a==0x0201&&active){active=false;costs.push_back(unsigned(now-start));}
  if(active&&a>=0xd400&&a<=0xd438)frames.back().push_back({unsigned(now-start),unsigned(a-0xd400),v});
 }
 void run(const Program& p,unsigned ticks){
  std::copy(p.image.begin(),p.image.end(),ram.begin()+loadAddress);
  // SEI/CLD, initialise stack, JSR Init, mark, JSR Play, mark, repeat.
  const std::vector<uint8_t> caller{0x78,0xd8,0xa2,0xff,0x9a,0xa9,0,0x20,uint8_t(p.init),uint8_t(p.init>>8),0xa9,0,0x8d,0,2,0x20,uint8_t(p.play),uint8_t(p.play>>8),0xa9,0,0x8d,1,2,0x4c,0x0a,4};
  std::copy(caller.begin(),caller.end(),ram.begin()+0x0400);ram[0xfffc]=0;ram[0xfffd]=4;
  MOS6510 cpu(scheduler,*this);scheduler.reset();cpu.reset();
  for(uint64_t i=0;i<uint64_t(ticks+2)*50000&&costs.size()<ticks;++i)scheduler.clock();
  check(costs.size()==ticks,"6510 play completion");
 }
};
int main(){try{
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;
  std::vector<Frame> trace;
  for(unsigned i=0;i<320;++i){Frame f{{0,uint8_t(i*3)},{2,uint8_t(i*5)},{3,8}};if(dual)f.push_back({32,uint8_t(i*7)});trace.push_back(f);}
  for(unsigned i=0;i<70;++i){Frame f{{5,0xff},{4,0x09},{5,uint8_t(i*3)},{6,0xc0},{4,0x41},{0,uint8_t(i*i)}};if(dual)f.push_back({36,0x41});trace.push_back(f);}
  trace[0].clear();trace[321].clear();trace.back()={{4,0x40}};
  const std::vector<Section> sections{{320,2},{390,1}};
  std::vector<std::vector<TimedWrite>> reference;
  // The TEST32.53 direct writer remains callable for A/B measurements.
  auto legacyCfg=c;legacyCfg.bufferedWrites=false;
  auto legacy=compileVariant(legacyCfg,trace,sections,1,false,false,false,false,true,255);
  Bus legacyBus;legacyBus.run(legacy,780);
  const auto legacyPeak=*std::max_element(legacyBus.costs.begin(),legacyBus.costs.end());
  std::cout<<(dual?"Dual":"Single")<<' '<<(ntsc?"NTSC":"PAL")<<" legacy columns RAM "<<legacy.image.size()<<" peak cycles "<<legacyPeak<<'\n';
  for(unsigned mode=0;mode<7;++mode){
   auto p=mode>=5 ? compileVariant(c,trace,sections,1,false,false,false,false,true,65534,true,true,mode==6) : compileVariant(c,trace,sections,1,mode==1||mode==2||mode==3,mode==3, false,mode==2||mode==3,mode==4,255);
   check(p.sidFileSize()==p.sid().size(),"exact SID file size"); Bus bus;bus.run(p,780);unsigned worst=0;uint64_t total=0;
   for(unsigned t=0;t<780;++t){const unsigned logical=t<710?t:640+(t-710)%70;const auto& expected=trace[logical<640?logical%320:320+logical-640];const auto& actual=bus.frames[t];
    check(actual.size()==expected.size(),"all physical writes retained");
    for(size_t j=0;j<actual.size();++j){check(actual[j].reg==expected[j].reg&&actual[j].value==expected[j].value,"physical write order and values");if(j)check(actual[j].cycle-actual[j-1].cycle==28,"fixed adjacent write cycles");}
    if(mode)check(actual==reference[t],"identical write timing across decoder variants");
    check(legacyBus.frames[t].size()==actual.size(),"legacy ordered count");
    for(size_t j=0;j<actual.size();++j)check(legacyBus.frames[t][j].reg==actual[j].reg&&legacyBus.frames[t][j].value==actual[j].value,"legacy ordered values");
    check(bus.costs[t]<=p.monitor.frameCycles[logical]+12,"measured CPU within estimate");worst=std::max(worst,bus.costs[t]);total+=bus.costs[t];
   }
   if(!mode)reference=bus.frames;
   const auto measured=measureNominalCycles(p);check(measured.complete&&measured.frames.size()==710,"whole song measured nominal CPU");
   for(size_t t=0;t<measured.frames.size();++t)check(measured.frames[t]+12==bus.costs[t],"diagnostic excludes caller overhead");
   std::cout<<(dual?"Dual":"Single")<<' '<<(ntsc?"NTSC":"PAL")<<" variant "<<mode<<" RAM "<<p.image.size()<<" peak cycles "<<worst<<" mean "<<double(total)/780<<'\n';
  }
  // Finite songs: first/last tick, empty ticks, no stale writes after end.
  auto p=compile(c,{{{4,9},{4,0x41}},{},{{4,0x40}}});Bus bus;bus.run(p,6);
  check(bus.frames[0].size()==2&&bus.frames[1].empty()&&bus.frames[2].size()==1&&bus.frames[3].empty()&&bus.frames[4].empty()&&bus.frames[5].empty(),"finite prefetch boundaries");
  check(!measureNominalCycles(p,1).complete,"bounded diagnostic never returns a partial peak");
  // Maximum queue length, same-register writes, and entirely silent frames.
  Frame dense;for(unsigned i=0;i<126;++i)dense.push_back({4,uint8_t(i)});
  auto denseProgram=compileVariant(c,{dense,{},dense});Bus denseBus;denseBus.run(denseProgram,4);
  check(denseBus.frames[0].size()==126&&denseBus.frames[1].empty()&&denseBus.frames[2]==denseBus.frames[0]&&denseBus.frames[3].empty(),"252-byte queue and silent tick");
  for(size_t i=1;i<126;++i)check(denseBus.frames[0][i].cycle-denseBus.frames[0][i-1].cycle==28,"maximum queue page-safe timing");
  auto silence=compileVariant(c,{{},{},{}}, {},-1,false,false,false,false,true);Bus silentBus;silentBus.run(silence,4);for(auto& f:silentBus.frames)check(f.empty(),"sparse shape-only stream");
 }
 std::cout<<"Cycle-stable ordered SID writer passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
