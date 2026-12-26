// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidRegisterSynth.h"
#include "../Source/SidMultiTraceSession.h"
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
 // Compare pure per-chip conversion keys with the original formula,
 // including repeated values and independently moving fractional controls.
 SidPlayerPitchMemo pitchMemo{};std::mt19937 controlsRng(781);
 for(unsigned n=0;n<2000;++n)for(unsigned chip=0;chip<sidMaxChips;++chip)for(unsigned v=0;v<3;++v){
  const double semitones=(n%8==0)?double(int(controlsRng()%9601)-4800)/100.:double(chip)-double(v)*.25;
  if(std::bit_cast<uint64_t>(sidPlayerPitchRatio(pitchMemo,chip,v,semitones))!=std::bit_cast<uint64_t>(std::exp2(semitones/12.)))return 13;
 }
 std::cout<<"Pitch cache: 90000 exact conversions across 15 SID\n";
 // The native mixer must keep every tap and delay sample, even for an
 // all-Main frame. Mix arbitrary old/new routing frames in the same burst.
 std::mt19937 mixRng(481);for(unsigned chips=1;chips<=sidMaxChips;++chips){
  const auto pos=sidV5Positions(chips,0x140);const auto gain=sidAuthorMixGain(chips,pos);
  for(unsigned n=0;n<1000;++n){std::array<float,sidAudioFrameChannels> ref{},fast{};
   for(unsigned c=0;c<chips;++c){std::array<float,sidAudioFrameChannels> in{};const bool mainOnly=(mixRng()%3)!=0;
    for(size_t j=0;j<in.size();++j)if(!mainOnly||j<2||j>=14)in[j]=float(int(mixRng()%2001)-1000)/1000.f;
    const auto m=sidStereoMatrix(chips,c,sidPositionOverride(mixRng()%4,pos[c]),gain);
    for(size_t j=0;j<in.size();j+=2)m.add(ref[j],ref[j+1],in[j],in[j+1]);
    sidMixNativeFrame(fast,in,m,mainOnly);
   }
   for(size_t j=0;j<ref.size();++j)if(std::bit_cast<uint32_t>(ref[j])!=std::bit_cast<uint32_t>(fast[j]))return 10;
  }
 }
 std::cout<<"Native mixer: 15000 frames, 1..15 SID, all 26 values exact\n";
 // Compare partial requests to a full render, including one-sided requests
 // that still need both inputs for the stereo matrix. Re-enable every pair.
 {
  auto initial=std::make_unique<SidRegisterSynth>();initial->prepare(985248.,48000.);
  auto t=std::make_shared<SidTrace>();t->initial=initial->snapshot();t->cycles=985248;
  t->events={{0,0,0x68},{0,1,0x1d},{0,5,0},{0,6,0xf0},{0,24,0x1f},{0,4,0x21},{20000,23,1},{40000,24,0x1c}};
  t->authorPosition=SidChipPosition::left;auto r=std::make_shared<SidTrace>(*t);r->authorPosition=SidChipPosition::right;
  MultiSidTraceSession a(SidTraceSet{t,r},48000.,0),b(SidTraceSet{t,r},48000.,0);
  for(auto* s:{&a,&b}){for(unsigned c=0;c<2;++c){s->selectChip(c);s->setOutputRouting({1,2,0,3,4});s->setDelaySends(.3,.4,.5,.2);}s->resetTrace();}
  for(unsigned block=0;block<40;++block){std::array<std::array<float,256>,26> x{},y{};std::array<float*,12> xs{},ys{};std::array<float*,2> xd{},yd{};std::array<float*,sidFxTapChannels> xt{},yt{};
   auto requested=[&](unsigned j){return block%4==0||j%3==block%3;};
   for(unsigned j=0;j<12;++j){xs[j]=x[j+2].data();if(requested(j+2))ys[j]=y[j+2].data();}
   for(unsigned j=0;j<2;++j){xd[j]=x[j+14].data();if(requested(j+14))yd[j]=y[j+14].data();}
   for(unsigned j=0;j<10;++j){xt[j]=x[j+16].data();if(requested(j+16))yt[j]=y[j+16].data();}
   double ax=0,by=0;if(!a.render(x[0].data(),x[1].data(),256,1.,xs,&ax,xd,xt)||!b.render(y[0].data(),y[1].data(),256,1.,ys,&by,yd,yt)||ax!=by)return 11;
   for(unsigned j=0;j<26;++j)if((j<2||requested(j))&&x[j]!=y[j])return 12;
  }
  std::cout<<"Multi-trace: partial and full requests exact, 10240 frames\n";
 }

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
   if(k%600==0){const SidBusRouting routes=(k/600)%3==1?SidBusRouting{1,2,0,4,5}:SidBusRouting{};reference.setOutputRouting(routes);fast.setOutputRouting(routes);}
   // Apply the same control set every iteration, as a host would do for
   // dense slice automation. The reference always recomputes conversions.
   const double ratio=std::exp2((double((k/157)%9)-4.)/12.);
   const double noise=double((k/113)%51)-25.,db=double((k/73)%81)-40.;
   for(unsigned v=0;v<3;++v){const auto level=.8+v*.1;const auto pan=(v==1?.3:-.2);const bool muted=(k/173)%5==v;
    reference.setVoice<false>(v,level,muted,pan,ratio,0,0.);fast.setVoice(v,level,muted,pan,ratio,0,0.);}
   reference.setNoise<false>(.65,noise,noise*.5,-noise);fast.setNoise(.65,noise,noise*.5,-noise);
   reference.setFilterIO<false>(db,-db);fast.setFilterIO(db,-db);
   if(k%1000==0){auto state=reference.nativeSeekState();fast.restoreNativeSeekState(state);reference.restoreNativeSeekState(state);}
   if(k%997==0){auto x=reference.snapshot(),y=fast.snapshot();reference.restoreSnapshot(x);fast.restoreSnapshot(y);}
   if(k%1300==0){reference.reset(15);fast.reset(15);}
   if(k%311==0){const double tempo=.5+double((k/311)%6)*.25;reference.setPlaybackRate(1.,tempo);fast.setPlaybackRate(1.,tempo);}
   unsigned addr=rng()%25;uint8_t v=uint8_t(rng());
   if(k<4){addr=k==0?24:k==1?23:k==2?22:4;v=k==0?0x1f:k==1?0xf7:k==2?0x70:0x21;}
   reference.write(addr,v);fast.write(addr,v);
   // Short writes and long gaps; hard sync, TEST, ADSR, waveform and digi
   // registers all vary. Include accelerated and fractional sample clocks.
   const unsigned cycles=k%83==0?1000:rng()%100;
   a.clear();b.clear();reference.clockFrame<false,false>(cycles,[&](const SidAudioFrame& x){a.push_back(x);});fast.clockFrame(cycles,[&](const SidAudioFrame& x){b.push_back(x);});
   if(a.size()!=b.size()){std::cerr<<"sample count mismatch\n";return 1;}
   for(size_t i=0;i<a.size();++i)if(!equalFrame(a[i],b[i])){std::cerr<<"sample mismatch rate="<<rate<<" model="<<model<<" engine="<<engine<<" step="<<k<<" frame="<<i<<'\n';return 2;}
   const auto x=reference.snapshot(),y=fast.snapshot();
   if(x.voices!=y.voices||x.registers!=y.registers||x.digiHold!=y.digiHold||x.digiSample!=y.digiSample||x.phase!=y.phase||x.digi!=y.digi||x.digiCount!=y.digiCount||x.filter!=y.filter||x.residFilter!=y.residFilter||x.output!=y.output||x.panAges!=y.panAges||x.noisePhase!=y.noisePhase||x.shiftedNoise!=y.shiftedNoise||x.cleanNoise!=y.cleanNoise){std::cerr<<"state mismatch rate="<<rate<<" model="<<model<<" engine="<<engine<<" step="<<k<<'\n';return 3;}
   for(unsigned reg:{0u,25u,26u,27u,28u})if(reference.read(reg)!=fast.read(reg)){std::cerr<<"register read mismatch\n";return 4;}
  }
  std::cout<<rate<<" Hz, "<<(model?"6581":"8580")<<", engine "<<engine<<": cycle and batch DSP identical\n";
 }
}
