#include "../Source/SidRegisterSynth.h"
#include <bit>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
using namespace biscot;
static void check(bool b){if(!b){std::cerr<<"player filter mismatch\n";std::exit(1);}}
static bool eq(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
int main(){unsigned long long samples=0,frames=0;
 // Direct reSIDfp reference vs remembered stationary state, including stereo
 // copies, cutoff and input changes, fractional clock and restored states.
 for(bool model:{false,true})for(unsigned engine=1;engine<=5;++engine){
  SidResidFilter a,b,c,d;for(auto*f:{&a,&b,&c,&d})f->prepare();
  for(unsigned i=0;i<12000;++i){
   unsigned section=i/2000;double x=section==0||section==4?0.:section==1?.125:std::sin(i*.1)*.5;
   double fc=section==3?double(i%2048):512.;double res=section==2?double(i%16):7.;unsigned routed=section==0?0:1+section%3;unsigned mode=(i/300)%8;
   double rate=i%4?44100.:96000.;double ro=section==3?.3:0.;
   auto run=[&](SidResidFilter& f,bool fast,double in){return f.process(in,fc,res,rate,985248.,model,engine,routed,mode&1,mode&2,mode&4,1.,1.5,1.25,ro,fast);};
   check(eq(run(a,true,x),run(b,false,x)));check(a.snapshot()==b.snapshot());
   if(i%5==0){c.copyStateFrom(a);d.copyStateFrom(b);}else {check(eq(run(c,true,-x),run(d,false,-x)));check(c.snapshot()==d.snapshot());}
   if(i%509==0){auto s=a.snapshot();a.restore(s);b.restore(s);}
   samples+=2;
  }
 }
 // Integration: independent stereo histories, all engines, mode changes,
 // native seek and portable snapshots with the cache outside serialized state.
 for(double rate:{44100.,48000.,96000.,192000.})for(bool model:{false,true}){
  auto a=std::make_unique<SidRegisterSynth>(),b=std::make_unique<SidRegisterSynth>();
  for(auto*d:{a.get(),b.get()}){d->prepare(985248.,rate);d->setModel(model);d->setOutputRouting({0,0,0,0,0});d->write(24,0x1f);d->write(23,0x91);d->write(22,90);d->write(0,0x68);d->write(1,0x1d);d->write(5,0);d->write(6,0xf0);d->write(4,0x21);}
  for(unsigned j=0;j<2100;++j){
   for(auto*d:{a.get(),b.get()}){
    if(j%300==0)d->setFilterEngine(j/300);
    if(j%41==0){d->write(22,(j*17)%256);d->write(23,((j/41)%16)*16+1);d->write(24,((j/41)%8)*16+15);}
    if(j%19==0)d->setVoice(0,1.,false,(j/19)%3==0?0.:(j/19)%3==1?-.7:.7);
    if(j%37==0)d->setFilter(double(j%11)*.02,double(j%13)*.02,0,0,0,false);
   }
   if(j%211==0){auto sa=a->nativeSeekState(),sb=b->nativeSeekState();a->restoreNativeSeekState(sa);b->restoreNativeSeekState(sb);}
   if(j%307==0){auto sa=a->snapshot(),sb=b->snapshot();a->restoreSnapshot(sa);b->restoreSnapshot(sb);}
   std::vector<SidAudioFrame> x,y;a->clockFrame(45,[&](auto f){x.push_back(f);});b->clockFrame<true,true,true,false>(45,[&](auto f){y.push_back(f);});
   check(x.size()==y.size());for(size_t i=0;i<x.size();++i)for(size_t k=0;k<x[i].size();++k)check(eq(x[i][k],y[i][k]));frames+=x.size();
   auto sa=a->snapshot(),sb=b->snapshot();check(sa.filter==sb.filter&&sa.residFilter==sb.residFilter&&sa.output==sb.output);
  }
 }
 std::cout<<samples<<" direct reSIDfp channel cases and "<<frames<<" full player frames: exact outputs and states\n";
}
