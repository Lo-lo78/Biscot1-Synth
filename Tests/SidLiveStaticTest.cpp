#include "../Source/SidWaveCore.h"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace biscot;
static void check(bool b,const char* s){if(!b){std::cerr<<s<<'\n';std::exit(1);}}
static bool eq(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
int main(){
 std::array<std::array<SidLiveTuningMemo,3>,2> memos{};
 std::array<std::array<SidResidPulseTables::LiveCache,3>,2> pulses{};
 unsigned long long frames=0,misses=0,expected=0;
 for(double rate:{44100.,48000.,96000.,192000.}){
  for(int n=0;n<16000;++n)for(int chip=0;chip<2;++chip)for(int op=0;op<3;++op){
   const float pitch=42.f+float(chip*7+op*3)+float(n/64)*.25f+(n>=8000?float(n%64)*.01f:0.f);
   auto hz=[&]{return std::min(rate*.45,440.*std::pow(2.,std::clamp((double)(pitch-69.)/12.,-130.,130.)));};
   auto& m=memos[chip][op];
   if(!m.valid||!sidExactKeys(m.key,std::array<double,2>{pitch,rate}))++expected;
   const auto& tuning=sidLiveTuning(m,pitch,rate,[&]{++misses;return hz();});
   check(eq(tuning[0],hz())&&eq(tuning[1],hz()/rate),"tuning mismatch");
   const int wave=5+(n/211+op)%3;const bool model=(n/977+chip)%2;
   const double width=n<8000?double((n/400+op)%11)/10.:double((n+op*19)%101)/100.;
   const double ph=std::fmod(n*.017+op*.1+chip*.3,1.);
   const double ref=SidResidPulseTables::render(wave,model,ph,tuning[1],width,false,true);
   const double fast=SidResidPulseTables::renderLive1x(wave,model,ph,tuning[1],width,pulses[chip][op]);
   check(eq(ref,fast),"combined waveform mismatch");++frames;
  }
 }
 check(misses==expected&&misses<frames,"static tuning reuse failed");
 std::cout<<"Exact tuning and combined pulse: "<<frames<<" operator frames; tuning recomputations "<<misses<<"\n";
}
