#include "../Source/SidLiveOscillator1x.h"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace biscot;
struct Voice {
 int note=-1;struct {int stage=0;} amp;
 double phase=0,oldPhase=0,noiseClock=0,cleanNoiseClock=0;
 uint64_t cleanNoiseSeed=1234567,sidNoiseSeed=5930003;
 float noise=0,cleanNoiseValue=0,sidNoiseValue=0;
};
static void check(bool b,const char* why){if(!b){std::cerr<<why<<'\n';std::exit(1);}}
static bool eq(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
static bool eq(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
static int integer(float v){return int(v);}
template<class Param>
static std::array<double,3> reference(std::array<Voice,3>& voices,const SidWaveCore& waveCore,
 const std::array<double,3>& increments,const std::array<double,3>& widths,
 float noiseCharacter,bool noiseCharacterChanged,Param param,
 const std::array<bool,3>& ring,const std::array<bool,3>& sync,int oversample,
 const std::array<double,3>& noiseIncrements){
 std::array<double,3> accumulated{};
 for(int sub=0;sub<oversample;++sub){
  std::array<bool,3> msb{};
  for(int i=0;i<3;++i){
   auto& v=voices[(size_t)i];
   const int next=(i+1)%3;
   const bool phaseActive=v.note>=0||v.amp.stage!=0||
       ((ring[(size_t)next]||sync[(size_t)next]) && voices[(size_t)next].note>=0);
   v.oldPhase=v.phase;
   if(param(100+i)>0.5f){v.phase=0.;continue;}
   if(phaseActive){
    v.phase+=increments[(size_t)i]/oversample;
    if(v.phase>=1.)v.phase-=std::floor(v.phase);
    // The clean noise retains its original 4 updates per oscillator cycle.
    // SID's 23-bit shift register is clocked at the rising edge of phase
    // accumulator bit 19: 16 rises per 24-bit oscillator cycle.
    const double clockDelta=noiseIncrements[(size_t)i]/oversample;
    v.cleanNoiseClock+=clockDelta*4.;
    v.noiseClock+=clockDelta*16.;
    bool updated=false;
    while(v.cleanNoiseClock>=1.){
     v.cleanNoiseClock-=1.;
     v.cleanNoiseSeed=(v.cleanNoiseSeed*1103515245ULL+12345ULL)%2147483647ULL;
     v.cleanNoiseValue=(float)((double)v.cleanNoiseSeed/1073741823.5-1.);
     updated=true;
    }
    // Always advance the SID register, even when Noise Character is zero:
    // automating the blend must never alter its phase or sequence.
    while(v.noiseClock>=1.){
     v.noiseClock-=1.;
     uint32_t sid=(uint32_t)(v.sidNoiseSeed&0x7fffffULL);
     if(sid==0)sid=0x7fffffU;
     const uint32_t feedback=((sid>>17)^(sid>>22))&1U;
     sid=((sid<<1)&0x7fffffU)|feedback;
     v.sidNoiseSeed=sid;
     const int dac=((sid>>22)&1U)*128+((sid>>20)&1U)*64+
       ((sid>>16)&1U)*32+((sid>>13)&1U)*16+
       ((sid>>11)&1U)*8+((sid>>7)&1U)*4+
       ((sid>>4)&1U)*2+((sid>>2)&1U);
     v.sidNoiseValue=(float)(dac/127.5-1.);
     updated=true;
    }
    if(updated || (noiseCharacterChanged && sub==0))
     v.noise=v.cleanNoiseValue*(1.f-noiseCharacter)+v.sidNoiseValue*noiseCharacter;
   }
   msb[(size_t)i]=(v.oldPhase<0.5 && v.phase>=0.5);
  }
  for(int i=0;i<3;++i)if(sync[(size_t)i] && msb[(size_t)((i+2)%3)])
    voices[(size_t)i].phase=0.;
  for(int i=0;i<3;++i){
   const auto& v=voices[(size_t)i];
   if((v.note<0 && v.amp.stage==0) || param(100+i)>0.5f)continue;
   const int source=(i+2)%3;
   int shape=integer(param(22+i));
   if(shape<8&&shape!=3&&param(270+i)>0.5f)shape=sidLiveNoiseWave(shape);
   const int base=SidWaveCore::noiseTonalWave(shape);
   double sample=waveCore.render(base,v.phase,
      increments[(size_t)i]/oversample,widths[(size_t)i],v.noise,
      param(5)>0.5f,ring[(size_t)i],sync[(size_t)i],
      voices[(size_t)source].phase,increments[(size_t)source]/oversample);
   if(shape==3||shape>=8){const auto settings=sidReadNoise([&](int f){return param(sidLiveNoiseFirst+3*f+i);});
    const double noise=settings.transform(v.noise,std::uint32_t(v.sidNoiseSeed)^std::uint32_t(v.cleanNoiseSeed),v.noiseClock);
    sample=shape==3?noise*settings.gain():settings.fuse(sample,noise);
   }
   accumulated[(size_t)i]+=sample;
  }
 }
 return accumulated;
}
static void states(const Voice& a,const Voice& b){
 check(eq(a.phase,b.phase)&&eq(a.oldPhase,b.oldPhase),"phase mismatch");
 check(eq(a.noiseClock,b.noiseClock)&&eq(a.cleanNoiseClock,b.cleanNoiseClock),"noise clock mismatch");
 check(a.cleanNoiseSeed==b.cleanNoiseSeed&&a.sidNoiseSeed==b.sidNoiseSeed,"noise seed mismatch");
 check(eq(a.noise,b.noise)&&eq(a.cleanNoiseValue,b.cleanNoiseValue)&&eq(a.sidNoiseValue,b.sidNoiseValue),"noise sample mismatch");
}
int main(){
 static SidWaveCore core;core.prepare();
 // Independent tuning and exact neutral identity at multiple sample rates.
 for(double sr:{44100.,48000.,96000.,192000.}){
  SidLiveTuningMemo memo{};
  const double c4=440.*std::pow(2.,-9./12.)/sr;
  check(liveFixedTonalPitch(12,50,-.5f)==72.f&&liveFixedTonalPitch(24,0,0,12)==72.f,"fixed tonal pitch and tracker shift");
  check(eq(liveNoiseIncrement(memo,60,.1,sr,0.f,false,false),c4),"independent chromatic noise with fixed tone");
  for(int n=0;n<128;++n){
   const double tone=std::min(.45,440.*std::pow(2.,(n-69.)/12.)/sr);
   check(eq(liveNoiseIncrement(memo,n,tone,sr,0.f,false),tone),"neutral clock not exact");
   check(eq(liveNoiseIncrement(memo,n,tone,sr,0.f,true),c4),"fixed C4 follows tonal pitch");
   check(std::abs(liveNoiseIncrement(memo,n,tone,sr,12.f,true)-2.*c4)<1.e-14,"fixed octave");
   check(std::abs(liveNoiseIncrement(memo,n,tone,sr,-24.f,true)-c4*.25)<1.e-14,"fixed two octaves down");
   const double expected=std::min(.45,440.*std::pow(2.,(n+12.-69.)/12.)/sr);
   check(std::abs(liveNoiseIncrement(memo,n,tone,sr,12.f,false)-expected)<1.e-14,"chromatic octave");
  }
 }
 // Verify actual 1x renderer: noise modulation cannot shift a pure tonal wave.
 {
  std::array<Voice,3> a{},b{};for(auto& v:a)v.note=60;b=a;
  std::array<double,3> inc{.015,.02,.025},w{.3,.5,.7},noiseInc{.03,.005,.05};
  std::array<SidResidPulseTables::LiveCache,3> ca{},cb{};
  auto param=[](int id){return id==22?0.f:id==23?1.f:id==24?2.f:0.f;};
  for(int i=0;i<4096;++i){
   auto x=renderLiveOscillators1x(a,core,inc,w,.5f,i==0,param,integer,ca,inc);
   auto y=renderLiveOscillators1x(b,core,inc,w,.5f,i==0,param,integer,cb,noiseInc);
   for(int op=0;op<3;++op)check(eq(x[op],y[op])&&eq(a[op].phase,b[op].phase),"noise changed tonal output or phase");
  }
  for(int op=0;op<3;++op)check(a[op].sidNoiseSeed!=b[op].sidNoiseSeed,"noise pitch did not change noise sequence");
 }

 // Two independent banks, note/release/TEST, PWM and wave/noise automation,
 // both model tables, all oversampling thresholds and transitions back to 1x.
 unsigned long long frames=0;
 for(double sr:{44100.,48000.,96000.,192000.}){
  std::array<std::array<Voice,3>,2> ref{},fast{};
  for(int chip=0;chip<2;++chip)for(int op=0;op<3;++op){
   ref[chip][op].phase=(op+chip)*.13;
   ref[chip][op].cleanNoiseSeed+=chip*111111+op*33333;
   ref[chip][op].sidNoiseSeed+=chip*55555+op*77777;
  }
  fast=ref;float previous=-1.f;
  std::array<std::array<SidResidPulseTables::LiveCache,3>,2> pulseCaches{};
  for(int n=0;n<48000;++n){
   const float character=float((n/73)%101)/100.f;
   for(int chip=0;chip<2;++chip){
    std::array<double,3> inc{},widths{},noiseInc{};std::array<bool,3> ring{},sync{};
    for(int op=0;op<3;++op){
     auto& a=ref[chip][op];auto& b=fast[chip][op];
     a.note=b.note=(n/137+op+chip)%5==0?-1:60+op;
     a.amp.stage=b.amp.stage=(n/89+op)%4;
     inc[op]=a.note<0&&a.amp.stage==0?0.:std::min(.45, (n%20==0?18000.:40.+((n*13+op*173+chip*23)%13000))/sr);
     noiseInc[op]=(n/3000)%2==0?inc[op]:std::min(.45,inc[op]*(op+1)*(chip+1)*.5);
     widths[op]=(n%17==0)?.5:double((n+op*19)%101)/100.;
     ring[op]=(n/509)%5==1&&op==chip;
     sync[op]=(n/509)%5==2&&op==2-chip;
    }
    auto param=[&](int id)->float{
     if(id==5)return float((n/109+chip)%2);
     if(id>=22&&id<=24)return float((n/61+id+chip)%15);
     if(id>=100&&id<=102)return float((n/127+id+chip)%7==0);
     if(id>=270&&id<=272)return float((n/43+id)%2);
     if(id>=319&&id<=345){const int f=(id-319)/3;const float x=float((n/73+id)%101)/100.f;
      if(f==0)return -60.f*x;if(f==4||f==5)return float((n/31+id)%8);if(f==6)return float((n/31+id)%256);if(f==7)return float((n/31+id)%7);if(f==8)return 98.f*x-49.f;return x;}
     return 0.f;
    };
    bool hot=false;for(int op=0;op<3;++op)hot|=ring[op]||sync[op];
    const double maxInc=std::max({inc[0],inc[1],inc[2]});
    const int os=!hot?1:maxInc>.105?16:maxInc>.065?8:maxInc>.032?4:2;
    const auto a=reference(ref[chip],core,inc,widths,character,character!=previous,param,ring,sync,os,noiseInc);
    const auto b=hot?reference(fast[chip],core,inc,widths,character,character!=previous,param,ring,sync,os,noiseInc):
        renderLiveOscillators1x(fast[chip],core,inc,widths,character,character!=previous,param,integer,pulseCaches[chip],noiseInc);
    for(int op=0;op<3;++op){check(eq(a[op],b[op]),"oscillator output mismatch");states(ref[chip][op],fast[chip][op]);}
    ++frames;
   }
   previous=character;
  }
 }
 std::cout<<"Bit-exact 1x/adaptive transitions, waveforms and noise histories: "<<frames<<" chip frames\n";
}
