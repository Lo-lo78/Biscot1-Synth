// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidWaveCore.h"
#include "SidFilterCore.h"
#include "SidOutputStage.h"
#include <array>
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace biscot {
// Register-driven mode: SID digital timing, Biscot1's own audio DSP.
// Independent from MIDI, AHDSR, LFO, tracker and the preset parameter tree.
struct SidRegisterEnvelope {
 static constexpr std::array<unsigned,16> periods{9,32,63,95,149,220,267,313,392,977,1954,3126,3907,11720,19532,31251};
 unsigned rateCounter=0, exponentialCounter=0, divider=1, level=0;
 enum State { attack, decay, release } state=release;
 bool gate=false;
 void setGate(bool g) noexcept {if(g!=gate){gate=g;state=g?attack:release;}}
 void tick(unsigned ad,unsigned sr) noexcept {
  const unsigned index=state==attack?ad>>4:state==decay?ad&15:sr&15;
  // Comparator, not >=: changing to a shorter rate can miss the match.
  if(++rateCounter==32768)rateCounter=1;
  if(rateCounter!=periods[index])return;
  rateCounter=0;
  if(state==attack){exponentialCounter=0;if(level<255)++level;if(level==255)state=decay;}
  else {
   if(++exponentialCounter<divider)return;
   exponentialCounter=0;
   if(level && (state==release || level!=((sr>>4)*17)))--level;
  }
  switch(level){case 255:divider=1;break;case 93:divider=2;break;case 54:divider=4;break;case 26:divider=8;break;case 14:divider=16;break;case 6:divider=30;break;case 0:divider=1;break;default:break;}
 }
};
class SidRegisterSynth {
 struct Voice {std::uint32_t phase=0,noise=0x7ffff8;SidRegisterEnvelope env;};
 std::array<Voice,3> voice{};
 std::array<std::uint8_t,32> regs{};
 SidWaveCore wave;
 SidFilterCore filter;
 SidOutputStage output;
 double clockHz=985248.0, sampleRate=44100.0, samplePhase=0;
 std::array<double,3> levels{1,1,1};
 std::array<bool,3> muted{};
 bool model6581=true, ready=false;
 std::uint8_t bus=0;
 unsigned busAge=0;
 unsigned frequency(unsigned i)const noexcept {auto b=7*i;return regs[b]|(unsigned(regs[b+1])<<8);}
 unsigned pulse(unsigned i)const noexcept {auto b=7*i;return regs[b+2]|((unsigned(regs[b+3])&15)<<8);}
 unsigned control(unsigned i)const noexcept {return regs[7*i+4];}
 static unsigned noiseDac(std::uint32_t n) noexcept {
  constexpr unsigned taps[]{22,20,16,13,11,7,4,2};unsigned v=0;
  for(auto t:taps)v=(v<<1)|((n>>t)&1);
  return v;
 }
 void advanceCycle() noexcept {
  std::array<bool,3> rise{};
  for(unsigned i=0;i<3;++i){auto& v=voice[i];const auto c=control(i);v.env.tick(regs[7*i+5],regs[7*i+6]);
   if(c&8){v.phase=0;continue;}
   auto old=v.phase;v.phase=(v.phase+frequency(i))&0xffffff;
   rise[i]=!(old&0x800000)&&(v.phase&0x800000);
   if(!(old&0x080000)&&(v.phase&0x080000))v.noise=((v.noise<<1)|(((v.noise>>22)^(v.noise>>17))&1))&0x7fffff;
  }
  for(unsigned i=0;i<3;++i){auto src=(i+2)%3;auto srcSrc=(src+2)%3;
   if((control(i)&2)&&rise[src]&&!((control(src)&2)&&rise[srcSrc]))voice[i].phase=0;
  }
  if(busAge<1000000)++busAge;
 }
 double oscillator(unsigned i)const noexcept {
  const auto& v=voice[i];const auto c=control(i);const unsigned mask=c>>4;
  if(!mask)return 0;
  const double phase=v.phase/16777216., inc=frequency(i)*clockHz/(16777216.*sampleRate);
  const auto src=(i+2)%3;const double srcPhase=voice[src].phase/16777216.;
  const double srcInc=frequency(src)*clockHz/(16777216.*sampleRate);
  const double noise=noiseDac(v.noise)/127.5-1.;const double width=pulse(i)/4096.;
  constexpr int map[]{-1,0,1,4,2,5,6,7};
  if(mask==8)return noise;
  // Biscot's combined noise is not modeled as a hardware lock-up; approximate.
  const unsigned tonal=mask&7;
  double value=0;
  if(tonal==4&&(c&8))value=1.;
  else if(tonal==4&&(pulse(i)==0))value=1.;
  else if(tonal==4)value=-wave.render(2,phase,inc,width,noise,model6581);
  else if(tonal)value=wave.render(map[tonal],phase,inc,width,noise,model6581,(c&4)!=0,(c&2)!=0,srcPhase,srcInc);
  if(mask&8)value=SidWaveCore::and2(std::clamp(value,-1.,1.),noise);
  return value;
 }
 double synthesize() noexcept {
  double dry=0,wet=0;const unsigned routing=regs[23]&15,mode=regs[24]>>4;
  for(unsigned i=0;i<3;++i){const double x=muted[i]?0.:oscillator(i)*(voice[i].env.level/255.)*levels[i];
   if(routing&(1u<<i))wet+=x;else if(i!=2||!(mode&8))dry+=x;
  }
  const double filtered=filter.process(wet,(regs[21]&7)|(unsigned(regs[22])<<3),regs[23]>>4,sampleRate,model6581,mode&1,mode&2,mode&4);
  // No selected filter mode means no filtered signal on a real SID.
  double mix=(dry*(model6581?1.122018454:1.)+((mode&7)?filtered:0.))/3.;
  if(model6581)mix=.88*mix+.12*SidOutputStage::softclip(mix*1.006)/1.006;
  const double volume=(regs[24]&15)/15.;
  // Approximate 6581 volume-DAC click/digi path BEFORE the DC blocker.
  mix=mix*volume+(model6581?.08:.005)*(volume-1.);
  return output.process(mix,model6581);
 }
public:
 void prepare(double systemClock,double rate){clockHz=std::max(1.,systemClock);sampleRate=std::max(1.,rate);if(!ready){wave.prepare();ready=true;}output.prepare(sampleRate);reset(0);}
 void reset(std::uint8_t volume=0) noexcept {voice={};regs={};regs[24]=volume&15;filter.reset();output.reset();samplePhase=0;bus=0;busAge=0;}
 void setModel(bool m)noexcept{model6581=m;}
 void setVoice(unsigned i,double level,bool mute)noexcept{if(i<3){levels[i]=std::clamp(level,0.,1.);muted[i]=mute;}}
 void write(unsigned addr,std::uint8_t value) noexcept {
  addr&=31;bus=value;busAge=0;
  if(addr>=25)return;
  if(addr<21&&addr%7==4){auto& v=voice[addr/7];v.env.setGate(value&1);if(value&8){v.phase=0;}if((regs[addr]&8)&&!(value&8))v.noise=0x7ffff8;}
  regs[addr]=value;
 }
 std::uint8_t read(unsigned addr) noexcept {
  addr&=31;
  if(addr==25||addr==26)return 255;
  if(addr==27)return static_cast<std::uint8_t>(std::clamp(oscillator(2)*127.5+127.5,0.,255.));
  if(addr==28)return static_cast<std::uint8_t>(voice[2].env.level);
  return busAge<(model6581?0x2000u:0xa2000u)?bus:0;
 }
 unsigned envelope(unsigned i)const noexcept{return voice[i].env.level;}
 std::uint32_t phase(unsigned i)const noexcept{return voice[i].phase;}
 double systemClock()const noexcept{return clockHz;}
 // Every write occurs between clock() calls, including multiple writes within one sample.
 // Audio is evaluated at sample boundaries; high-rate volume DAC is approximate.
 template<class Emit> void clock(unsigned cycles,Emit&& emit) noexcept {
  for(unsigned c=0;c<cycles;++c){advanceCycle();samplePhase+=sampleRate;
   if(samplePhase>=clockHz){samplePhase-=clockHz;emit(synthesize());}
  }
 }
};
}
