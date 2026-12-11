#include "../Source/SidRegisterSynth.h"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <random>
namespace biscot {
struct SidPlayerOscillatorTestAccess {
 static double reference(const SidRegisterSynth& s,unsigned i){return s.oscillatorReference(i);}
 static double fast(const SidRegisterSynth& s,unsigned i){return s.oscillator(i);}
};
}
using namespace biscot;
int main(){
 auto p=std::make_unique<SidRegisterSynth>();auto& s=*p;
 std::mt19937 rng(0x3190);unsigned comparisons=0;
 const auto compare=[&]{for(unsigned i=0;i<3;++i){
  const auto a=SidPlayerOscillatorTestAccess::reference(s,i),b=SidPlayerOscillatorTestAccess::fast(s,i);
  if(std::bit_cast<std::uint64_t>(a)!=std::bit_cast<std::uint64_t>(b)){
   std::cerr<<"oscillator mismatch: voice="<<i<<" test="<<comparisons<<" old="<<a<<" new="<<b<<'\n';std::exit(1);}
  ++comparisons;
 }};
 for(double rate:{44100.,48000.,96000.,192000.})for(bool model:{false,true}){
  s.prepare(model?985248.:1022727.,rate);s.setModel(model);
  for(unsigned mask=0;mask<16;++mask){
   for(unsigned flags=0;flags<8;++flags){
    for(unsigned i=0;i<3;++i){unsigned b=7*i;s.write(b,rng()&255);s.write(b+1,rng()&255);s.write(b+2,rng()&255);s.write(b+3,rng()&15);s.write(b+4,((i==2?(mask+7)&15:mask)<<4)|(flags<<1)|1);}
    for(unsigned n=0;n<128;++n){
     if(n%16==0){const double speed[]={.25,1.,1.5,2.,4.,.75,16.,.0625};s.setPlaybackRate(speed[(n/16)%8],.5+.25*((n/16)%6));
      s.setNoise((rng()%101)/100.,double(int(rng()%49)-24),double(int(rng()%49)-24),double(int(rng()%49)-24));
      for(unsigned i=0;i<3;++i){const double ratio=.0625+(rng()%1021)/64.;s.setVoice(i,1.,false,0.,ratio,n%32?mask:0,double(int(rng()%201)-100)/100.);}
     }
     if(n%11==0)s.write(7*(n%3)+(n%4),rng()&255);
     if(n%19==0){auto point=s.snapshot();s.clockSilent(47);compare();s.restoreSnapshot(point);}
     if(n%31==0){auto point=s.nativeSeekState();s.setVoice(0,1.,false,0.,3.);s.clockSilent(23);compare();s.restoreNativeSeekState(point);}
     s.clockSilent(1+rng()%80);compare();compare();
    }
   }
  }
  s.reset();compare();
  s.setVoice(0,1.,false);s.write(4,0x11);s.write(4,0x09);s.write(1,0x40);s.write(4,0x01);s.write(4,0x11);s.clockSilent(100);s.write(4,0x09);compare();
 }
 std::cout<<comparisons<<" oscillator comparisons, bit-exact (including snapshot restore, model, speed, noise, waveform overrides and cache hits)\n";
}
