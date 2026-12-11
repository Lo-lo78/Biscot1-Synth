#include "../Source/DualSidSynth.h"
#include "../Source/SidWaveCore.h"
#undef NDEBUG
#include <cassert>
#include <bit>
#include <iostream>
#include <random>
#include <limits>
using namespace biscot;
static bool same(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
static bool same(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
struct Voice {bool gate=false,pedalLatched=false;struct {int stage=0;float level=0.f;} amp;};
static bool referenceIdle(SidIdleSleep& idle,bool held,const std::array<Voice,3>& voices,float l,float r){
 float peak=std::max(std::abs(l),std::abs(r));bool noGate=!held,vcaIdle=true;
 for(const auto& v:voices){noGate=noGate&&!v.gate&&!v.pedalLatched;vcaIdle=vcaIdle&&v.amp.stage==0&&v.amp.level<=.0001f;}
 return idle.observe(noGate,vcaIdle,peak);
}
int main(){
 auto shared=SidWaveCore::makeLiveTables();auto second=shared;
 auto original=std::make_unique<SidWaveCore>();original->prepare();
 assert(shared.get()==second.get());
 for(size_t i=0;i<original->saw.size();++i){assert(same(shared->saw[i],original->saw[i]));assert(same(shared->tri[i],original->tri[i]));assert(same(shared->square[i],original->square[i]));}
 std::mt19937 rng(872023);std::uniform_real_distribution<float> audio(-2.f,2.f),pan(-150.f,150.f);
 SidIdleSleep oldIdle,newIdle;std::array<Voice,3> voices{};
 for(int i=0;i<384000;++i){
  const float p1=i%9==0?-100.f:i%9==1?0.f:i%9==2?100.f:pan(rng);
  const float p2=i%13==0?0.f:pan(rng);
  const float a=audio(rng),b=audio(rng),c=audio(rng),d=audio(rng),digiL=i%17==0?-0.f:audio(rng),digiR=i%17==1?0.f:audio(rng);
  const bool separate=(i%2)==0,asleep=(i%7)==0;
  const auto leftOld=asleep?dualSidPan(digiL,digiR,p1):dualSidPan(a+digiL,b+digiR,p1);
  const auto leftNew=asleep?DualSidPanCoefficients::prepare(p1).apply(digiL,digiR):DualSidPanCoefficients::prepare(p1).apply(a+digiL,b+digiR);
  const auto rightOld=dualSidPan(c,d,p2),rightNew=DualSidPanCoefficients::prepare(p2).apply(c,d);
  for(int ch=0;ch<2;++ch){assert(same(leftOld[ch],leftNew[ch]));assert(same(rightOld[ch],rightNew[ch]));assert(same(leftOld[ch]+(separate?0.f:rightOld[ch]),leftNew[ch]+(separate?0.f:rightNew[ch])));}
  // Long silent stretches test the exact 64-sample transition; held/pedal,
  // release, audible tails and NaN levels test all rejection paths.
  const int phase=i%512;
  if(phase==0){oldIdle.wake();newIdle.wake();}
  for(int op=0;op<3;++op){auto& v=voices[op];v.gate=phase<80&&op==0;v.pedalLatched=phase>=80&&phase<160&&op==1;v.amp.stage=phase>=160&&phase<240&&op==2?4:0;v.amp.level=phase==249&&op==0?std::numeric_limits<float>::quiet_NaN():phase>=240&&phase<250?.0002f:0.f;}
  const float l=phase<320?a:0.f,r=phase<320?b:-0.f;
  assert(referenceIdle(oldIdle,phase<40,voices,l,r)==observeDualSidIdle(newIdle,phase<40,voices,l,r));
  assert(oldIdle.asleep==newIdle.asleep&&oldIdle.quietSamples==newIdle.quietSamples);
  const int wave=i%8;const double ph=(i%10001)/10001.,inc=.0001+(i%500)*.0004,pw=.0002+(i%997)*.001;
  const bool ring=(i%11)==0,sync=(i%13)==0;
  assert(same(original->render(wave,ph,inc,pw,a,(i&1)!=0,ring,sync,1.-ph,inc),second->render(wave,ph,inc,pw,a,(i&1)!=0,ring,sync,1.-ph,inc)));
 }
 std::cout<<"OK: shared immutable waveform bank, 384000 pan/mix, idle state and oscillator comparisons\n";
}
