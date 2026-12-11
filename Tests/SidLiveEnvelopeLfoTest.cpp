// Exact comparison of live-only phase 5 paths with the retained generic DSP.
#include "../Source/SidAmpEnvelope.h"
#include "../Source/SidLfoCore.h"
#include <array>
#include <bit>
#include <cstdlib>
#include <iostream>
#include <cstdint>
using namespace biscot;
static void check(bool b,const char* msg){if(!b){std::cerr<<msg<<'\n';std::exit(1);}}
static bool eq(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
static bool eq(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
int main(){
 uint64_t frames=0,reads=0,legacyReads=0,lfoFrames=0;
 std::array<unsigned,6> stages{};
 for(double sr:{44100.,48000.,96000.,192000.}){
  // Seven independent envelopes on each of two chips, including gate cycles,
  // retriggers, automated Hold/Release and transitions between generic/live.
  for(int voice=0;voice<14;++voice){
   SidAmpEnvelope a,b;
   for(int n=0;n<24000;++n){
    const int pos=n%6000;
    const bool trigger=voice%7<3 && (n/6000)%2==1;
    const bool gate=pos<4600;
    std::array<float,5> p{{pos<800?.002f:.003f,pos<800?.01f:pos<1400?.001f:.005f,
     pos<1800?.003f:.006f,pos<2200?.37f:pos<2500?.83f:.5f,pos<4900?.1f:pos<5300?.005f:0.f}};
    if(pos==0 || pos==3100){a.noteOn(pos==0);b.noteOn(pos==0);}
    if(pos==4600){a.noteOff(p[4],sr);b.noteOff(p[4],sr);}
    ++stages[b.stage];
    float x=a.tickTrigger(trigger,gate,p[0],p[1],p[2],p[3],p[4],sr);
    float y;
    if(n%701<23){y=b.tickTrigger(trigger,gate,p[0],p[1],p[2],p[3],p[4],sr);reads+=5;}
    else y=b.tickTriggerLive(trigger,gate,[&](int k){++reads;return p[k];},sr);
    legacyReads+=5;++frames;
    check(eq(x,y)&&eq(a.level,b.level)&&eq(a.releaseCoefficient,b.releaseCoefficient)&&
          eq(a.releaseSecondsCache,b.releaseSecondsCache)&&eq(a.holdSecondsCache,b.holdSecondsCache)&&
          a.stage==b.stage&&a.holdSamplesElapsed==b.holdSamplesElapsed&&a.holdSamplesRemaining==b.holdSamplesRemaining,
          "envelope output/state mismatch");
   }
  }
  for(int index=0;index<6;++index){
   SidLfoCore a,b;a.reset(index%3);b.reset(index%3);
   for(int n=0;n<16000;++n){
    const int wave=(n/1900+index)%7;
    const double bpm=n<4000?120.:n<12000?92.:173.25;
    const float rate=n<8000?4.f:8.f;
    const double oct=n<5000?0.:n<9000?2.:std::sin(n*.004)*10.;
    const double smooth=n<2000?0.:n<11000?.6:.15;
    const double delay=n<3000?0.:.01;
    const bool oneShot=n>=5000&&n<9000;
    const double drift=n<2500?0.:.4;
    if(n%1700==0){a.noteTrigger(n%3400==0,oneShot,.31);b.noteTrigger(n%3400==0,oneShot,.31);}
    const double hz=std::max(.001,bpm)/240.*std::max(.125f,rate)*std::pow(2.,std::clamp(oct,-8.,8.));
    const double inc=hz/sr, fast=b.liveIncrement(bpm,rate,oct,sr);
    check(eq(inc,fast),"LFO increment mismatch");
    const float x=a.tick(inc,wave,delay,smooth,oneShot,.25,.2,.6,sr,.37,drift,5);
    const float y=b.tick<true>(fast,wave,delay,smooth,oneShot,.25,.2,.6,sr,.37,drift,5);
    check(eq(x,y)&&eq(a.phase,b.phase)&&eq(a.age,b.age)&&eq(a.delayAge,b.delayAge)&&
          eq(a.hold,b.hold)&&eq(a.smoothed,b.smoothed)&&eq(a.seed,b.seed)&&a.cycles==b.cycles&&a.active==b.active,
          "LFO output/state mismatch");
    ++lfoFrames;
   }
  }
 }
 for(auto n:stages)check(n>0,"missing envelope stage");
 check(reads<legacyReads/2,"stage-dependent reads not reduced");
 std::cout<<"OK: "<<frames<<" envelope frames, "<<lfoFrames<<" LFO frames; parameter reads "<<reads<<" vs "<<legacyReads<<"\n";
}
