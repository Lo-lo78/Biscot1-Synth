#include "../Source/SidRegisterSynth.h"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
using namespace biscot;
static void check(bool b){if(!b){std::cerr<<"clock mismatch\n";std::exit(1);}}
static bool eq(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
static void state(const SidRegisterSynth::Snapshot&a,const SidRegisterSynth::Snapshot&b){
 check(a.voices==b.voices&&a.registers==b.registers&&a.digiHold==b.digiHold&&a.digiSample==b.digiSample&&a.filter==b.filter&&a.output==b.output&&a.residFilter==b.residFilter);
 check(eq(a.phase,b.phase)&&eq(a.digi,b.digi)&&a.digiCount==b.digiCount&&a.panAges==b.panAges&&a.panDirections==b.panDirections&&a.nextPan==b.nextPan&&a.noisePhase==b.noisePhase&&a.shiftedNoise==b.shiftedNoise&&a.cleanNoise==b.cleanNoise);
}
int main(){unsigned long long frames=0;unsigned rng=12345;auto next=[&](){return rng=rng*1664525u+1013904223u;};
 for(double clock:{985248.,1022727.,985248.5})for(double rate:{44100.,48000.,96000.,192000.}){
  auto a=std::make_unique<SidRegisterSynth>(),b=std::make_unique<SidRegisterSynth>();
  for(auto*d:{a.get(),b.get()}){d->prepare(clock,rate);d->setModel(false);d->setOutputRouting({0,0,0,0,0});}
  for(unsigned j=0;j<3200;++j){
   if(j>=800&&j%17==0){const double speed[]={1.,2.,.5,1.13,64.,.0625};auto x=speed[(j/17)%6];a->setPlaybackRate(x);b->setPlaybackRate(x);}
   if(j%3==0){unsigned addr=next()%25;unsigned val=next()>>24;a->write(addr,val);b->write(addr,val);}
   if(j%11==0){unsigned v=(j/11)%3;unsigned c=j<800?0x21:(j%22)?0x21:0x83;a->write(v*7+4,c);b->write(v*7+4,c);}
   if(j%19==0){unsigned val=(j/19)%2?15:0;a->write(24,val);b->write(24,val);}
   if(j%137==0){a->setNoise(.4,12.,-7.,0.);b->setNoise(.4,12.,-7.,0.);}
   if(j>=800&&j%281==0){auto x=a->snapshot();x.phase=.125;a->restoreSnapshot(x);b->restoreSnapshot(x);}
   unsigned n=j%23==0?1000:1+next()%90;
   std::vector<SidAudioFrame> x,y;a->clockFrame(n,[&](auto f){x.push_back(f);});b->clockFrame<true,true,false>(n,[&](auto f){y.push_back(f);});
   check(x.size()==y.size());for(size_t i=0;i<x.size();++i)for(size_t k=0;k<x[i].size();++k)check(eq(x[i][k],y[i][k]));frames+=x.size();
   state(a->snapshot(),b->snapshot());check(a->read(27)==b->read(27)&&a->read(28)==b->read(28));
  }
 }
 std::cout<<frames<<" frames, all 26 channels and digital/analog state exact\n";
}
