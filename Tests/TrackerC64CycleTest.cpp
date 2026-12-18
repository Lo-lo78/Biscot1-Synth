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
   check(verifiedNominalPeak(p)>0,"offline verifier accepts all exact variants");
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
 // A long repeated musical phrase inside a single Song, interrupted by
 // a different restart boundary and followed by a non-repeating tail.
 // Deep search must preserve every write, including duplicates and rests.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;
  std::vector<Frame> body;uint32_t seed=1234567;
  for(unsigned i=0;i<320;++i){seed=1664525u*seed+1013904223u;const auto pwm=uint8_t(seed>>24);Frame f{{2,pwm},{3,uint8_t(i%16)},{9,uint8_t(pwm+17)},{16,pwm},{22,uint8_t((i*3)%59)}};if(dual)f.push_back({34,pwm});if(i%32==0){f.push_back({4,9});f.push_back({4,0x41});}if(i==17)f.clear();body.push_back(f);}
  std::vector<Frame> trace{{{4,9},{5,0xff}},{{4,0x41}}};trace.insert(trace.end(),body.begin(),body.end());trace.push_back({{4,0x40}});trace.insert(trace.end(),body.begin(),body.end());for(unsigned i=0;i<77;++i)trace.push_back({{2,uint8_t(i*i)},{22,uint8_t(i%50)}});
  std::vector<std::vector<unsigned>> cuts(1);discoverPhraseCuts(trace,{},cuts,1);check(std::find(cuts[0].begin(),cuts[0].end(),2)!=cuts[0].end()&&std::find(cuts[0].begin(),cuts[0].end(),323)!=cuts[0].end(),"internal repeated phrase discovered");
  auto fast=compile(c,trace);DeepCompileOptions options;unsigned progress=0;options.progress=[&](unsigned p){check(p>=progress,"monotonic offline optimization progress");progress=p;};options.verify=verifiedNominalPeak;
  auto deep=compile(c,trace,{},-1,&options);check(progress==99&&deep.sidFileSize()<=fast.sidFileSize(),"deep selection retains baseline or reduces bytes");
  Bus a,b;a.run(fast,unsigned(trace.size()+2));b.run(deep,unsigned(trace.size()+2));check(a.frames==b.frames,"deep compilation preserves ordered nominal timing and end");
  check(verifiedNominalPeak(deep)>0,"deep result independently verified");
  // Corrupt a hardware writer opcode: never trust a malformed candidate.
  auto damaged=deep;damaged.image[damaged.play-loadAddress]=0x60;check(!verifiedNominalPeak(damaged),"reject a candidate with missing writes");
  std::cout<<"Deep search "<<(dual?"Dual":"Single")<<' '<<(ntsc?"NTSC":"PAL")<<" "<<fast.sidFileSize()<<" -> "<<deep.sidFileSize()<<" bytes\n";
 }
 // Native musical operands: compare actual emitted bus, not just decoded data.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;NativeMusicHints h;std::vector<Frame> trace;
  for(unsigned i=0;i<320;++i){Frame f;for(unsigned v=0;v<(dual?6u:3u);++v){unsigned o=v/3*32+v%3*7,midi=36+(i*(v+1)+v*7)%48,freq=frequency(midi,c),pw=(i%3)*256+1024;h.note(midi,freq);h.instrument(pw,0x24,0xa3);
   f.insert(f.end(),{{uint8_t(o),uint8_t(freq)},{uint8_t(o+1),uint8_t(freq>>8)},{uint8_t(o+2),uint8_t(pw)},{uint8_t(o+3),uint8_t(pw>>8)},{uint8_t(o+5),0x24},{uint8_t(o+6),0xa3},{uint8_t(o+4),0x41}});}
   if(i%3==0)f.clear();trace.push_back(std::move(f));}
  const std::vector<Section> sections{{160,2},{320,1}};auto ref=compile(c,trace,sections,1);Bus a;a.run(ref,650);
  for(unsigned layout:{0u,1u,2u}){auto p=compileVariant(c,trace,sections,1,false,false,false,false,false,255,false,false,false,0,&h,layout!=0,layout==2);Bus b;b.run(p,650);check(a.frames==b.frames,"native musical operands preserve repeated/looped timed bus");check(verifiedNominalPeak(p)>0,"native musical operands verified");std::cout<<"Native music "<<dual<<ntsc<<" layout "<<layout<<" bytes "<<p.sidFileSize()<<" peak "<<verifiedNominalPeak(p)<<'\n';}
  DeepCompileOptions options;options.verify=verifiedNominalPeak;auto old=compile(c,trace,sections,1,&options);auto chosen=compile(c,trace,sections,1,&options,&h);check(chosen.sidFileSize()<=old.sidFileSize(),"new export retains old deep candidate");Bus selected;selected.run(chosen,650);check(selected.frames==a.frames,"selected native music exact");std::cout<<"Native selection "<<dual<<ntsc<<" "<<old.sidFileSize()<<" -> "<<chosen.sidFileSize()<<'\n';
 }
 // Source phase clock: two separately initialized sections, repeated first
 // section and looped second section, exact residues, silent ticks and Gate.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;NativeMusicHints h;std::vector<Frame> trace;
  constexpr unsigned inc=0x018f5c,mask=0xffffff;
  for(unsigned section=0;section<2;++section){NativeMusicHints::PhaseSpan span;span.begin=unsigned(trace.size());span.end=span.begin+384;unsigned phase=section?0x400000:0;
   for(unsigned t=0;t<384;++t){span.clocks[0].observe(double(phase)/16777216.);const auto idx=phase>>17;const auto v=uint8_t(idx*idx+idx*13);Frame f{{2,uint8_t(v+(t%79==0?7:0))},{22,uint8_t(v^0x35)}};if(dual)f.push_back({34,v});if(t%93==0){f.push_back({4,9});f.push_back({4,0x41});}if(t==17)f.clear();trace.push_back(f);phase=(phase+inc)&mask;}h.spans.push_back(span);}
  const std::vector<Section> sections{{384,2},{768,1}};auto ref=compile(c,trace,sections,1);Bus a;a.run(ref,1300);
  for(bool columns:{false,true}){auto p=compileVariant(c,trace,sections,1,false,false,false,false,columns,columns?65534:255,columns,columns,columns,columns?1:0,&h,!columns,!columns,0,7);Bus b;b.run(p,1300);check(a.frames==b.frames,"native phase exact across section restarts and residuals");check(verifiedNominalPeak(p)>0,"native phase verified");std::cout<<"Native phase "<<dual<<ntsc<<" columns "<<columns<<" bytes "<<p.sidFileSize()<<" peak "<<verifiedNominalPeak(p)<<'\n';}
  DeepCompileOptions options;options.verify=verifiedNominalPeak;auto old=compile(c,trace,sections,1,&options);auto chosen=compile(c,trace,sections,1,&options,&h);check(chosen.sidFileSize()<=old.sidFileSize(),"phase search retains deep fallback");Bus b;b.run(chosen,1300);check(a.frames==b.frames,"selected phase exact");std::cout<<"Phase selection "<<dual<<ntsc<<" "<<old.sidFileSize()<<" -> "<<chosen.sidFileSize()<<'\n';
 }
 // ROM phrase programs: nonperiodic phrase ordering, independent register
 // cadences, sparse writes, exact restarts and cross-page dictionary pointers.
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;
  std::array<std::array<uint8_t,23>,12> motifs{};uint32_t seed=42;
  for(auto& m:motifs)for(auto& v:m){seed=1664525u*seed+1013904223u;v=uint8_t(seed>>24);}
  std::vector<uint8_t> sequence;std::vector<Frame> trace;
  for(unsigned i=0;i<60;++i){seed=1664525u*seed+1013904223u;const auto& m=motifs[(seed>>24)%motifs.size()];for(unsigned j=0;j<m.size();++j){sequence.push_back(m[j]);Frame f{{0,m[j]},{2,uint8_t(i*17+j)}};if(j%3==0)f.push_back({1,uint8_t(i%12)});if(dual)f.push_back({32,m[22-j]});if(j==0){f.push_back({4,9});f.push_back({4,0x41});}trace.push_back(std::move(f));}}
  const auto raw=packNativeStream(sequence);const auto phrase=packNativeStream(sequence,true);
  check((phrase.mode&15)==7&&phrase.size()<raw.size(),"independent ROM phrase saves data");check(unpackNativeStream(phrase,sequence.size())==sequence,"ROM phrase host decode exact");
  const std::vector<Section> sections{{690,2},{1380,1}};auto ref=compileVariant(c,trace,sections,1,false,false,false,false,true,65534,true,true,false);auto p=compileVariant(c,trace,sections,1,false,false,false,false,true,65534,true,true,false,0,nullptr,false,false,-1,8,~uint64_t(0),false,true);
  Bus a,b;a.run(ref,2200);b.run(p,2200);check(a.frames==b.frames,"ROM phrase 6510 bus exact across repeats and loop");check(verifiedNominalPeak(p)>0,"ROM phrase verified on full loop");
  std::cout<<"ROM phrases "<<dual<<ntsc<<" stream "<<raw.size()<<" -> "<<phrase.size()<<" program "<<ref.sidFileSize()<<" -> "<<p.sidFileSize()<<'\n';
 }
 std::cout<<"Cycle-stable ordered SID writer passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
