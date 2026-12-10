// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidRegisterSynth.h"
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
using namespace biscot;
static bool equalFrame(const SidAudioFrame& a,const SidAudioFrame& b){
 for(size_t i=0;i<a.size();++i)if(std::bit_cast<uint64_t>(a[i])!=std::bit_cast<uint64_t>(b[i]))return false;return true;
}
int main(){
 for(double rate:{44100.,48000.,96000.})for(bool model:{false,true})for(unsigned engine:{0u,1u,5u,6u}){
  SidRegisterSynth reference,fast;std::mt19937 rng(173);
  for(auto* s:{&reference,&fast}){s->prepare(985248.,rate);s->setModel(model);s->setFilterEngine(engine);s->setOutputRouting({0,0,0,0,0});}
  std::vector<SidAudioFrame> a,b;a.reserve(2048);b.reserve(2048);
  for(unsigned k=0;k<6000;++k){
   // Identical wet paths first, then independent pans, then return to centre.
   if(k%500==0){const double pan=(k/500)%3==1?.65:0.;for(auto* s:{&reference,&fast}){
    s->setVoice(0,1.,false,pan,1.);s->setVoice(1,.8,false,-pan,1.125);s->setVoice(2,.9,false,0.,.75);
    s->setNoise(.7,0.,-5.,7.);s->setPlaybackRate((k/500)%2==0?1.:.77,1.);
    s->setDelaySends(.3,.4,.5,.2);s->setFilterIO(0.,0.);}}
   if(k%1000==0){auto state=reference.nativeSeekState();fast.restoreNativeSeekState(state);reference.restoreNativeSeekState(state);}
   unsigned addr=rng()%25;uint8_t v=uint8_t(rng());
   if(k<4){addr=k==0?24:k==1?23:k==2?22:4;v=k==0?0x1f:k==1?0xf7:k==2?0x70:0x21;}
   reference.write(addr,v);fast.write(addr,v);
   // Short writes and long gaps; hard sync, TEST, ADSR, waveform and digi
   // registers all vary. Include accelerated and fractional sample clocks.
   const unsigned cycles=k%83==0?1000:rng()%100;
   a.clear();b.clear();reference.clockFrame<false>(cycles,[&](const SidAudioFrame& x){a.push_back(x);});fast.clockFrame(cycles,[&](const SidAudioFrame& x){b.push_back(x);});
   if(a.size()!=b.size()){std::cerr<<"sample count mismatch\n";return 1;}
   for(size_t i=0;i<a.size();++i)if(!equalFrame(a[i],b[i])){std::cerr<<"sample mismatch rate="<<rate<<" model="<<model<<" engine="<<engine<<" step="<<k<<" frame="<<i<<'\n';return 2;}
   const auto x=reference.snapshot(),y=fast.snapshot();
   if(x.voices!=y.voices||x.registers!=y.registers||x.digiHold!=y.digiHold||x.digiSample!=y.digiSample||x.phase!=y.phase||x.digi!=y.digi||x.digiCount!=y.digiCount||x.filter!=y.filter||x.residFilter!=y.residFilter||x.output!=y.output||x.panAges!=y.panAges||x.noisePhase!=y.noisePhase||x.shiftedNoise!=y.shiftedNoise||x.cleanNoise!=y.cleanNoise){std::cerr<<"state mismatch rate="<<rate<<" model="<<model<<" engine="<<engine<<" step="<<k<<'\n';return 3;}
   for(unsigned reg:{0u,25u,26u,27u,28u})if(reference.read(reg)!=fast.read(reg)){std::cerr<<"register read mismatch\n";return 4;}
  }
  std::cout<<rate<<" Hz, "<<(model?"6581":"8580")<<", engine "<<engine<<": cycle and batch DSP identical\n";
 }
}
