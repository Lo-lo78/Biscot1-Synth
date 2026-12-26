// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidPlaylistClip.h"
#include <iostream>
#include <bit>
using namespace biscot;
using Block=std::array<std::array<float,256>,sidAudioFrameChannels>;
static SidTracePtr fixture(double clock,double rate){
 SidRegisterSynth chip;chip.prepare(clock,rate);chip.write(24,15);chip.write(0,0x81);chip.write(1,0x20);chip.write(5,0);chip.write(6,0xf2);chip.write(4,0x21);
 auto t=std::make_shared<SidTrace>();t->initial=chip.snapshot();t->cycles=std::uint64_t(clock*3.);
 for(std::uint64_t c=0;c<t->cycles/24;c+=3011){t->events.push_back({c,0,std::uint8_t(c/3011)});t->events.push_back({c,4,std::uint8_t((c/3011)%2?0x81:0x21)});t->events.push_back({c,24,std::uint8_t(c/3011%16)});}
 return t;
}
static bool samePoint(const SidTraceSession::LoopPoint& a,const SidTraceSession::LoopPoint& b){
 SidTrace x,y;x.initial=a.state;y.initial=b.state;
 return encodeSidTrace(x)==encodeSidTrace(y)&&a.cycle==b.cycle&&a.next==b.next&&a.read==b.read&&a.write==b.write&&a.pending==b.pending&&a.pendingSpeed==b.pendingSpeed;
}
int main(){
 std::uint64_t frames=0;
 for(double clock:{985248.,1022727.})for(double rate:{44100.,48000.,96000.,192000.}){
  auto t=fixture(clock,rate);SidTraceSession ref(t,rate,1),fast(t,rate,1);ref.resetTrace();fast.resetTrace();
  SidTraceRecorder rr(100000),rf(100000);ref.setTraceRecorder(&rr);fast.setTraceRecorder(&rf);
  SidTraceSession::LoopPoint ar{},af{};
  for(int j=0;j<180;++j){
   if(j==100){ref.setTraceRecorder(nullptr);fast.setTraceRecorder(nullptr);}
   if(j==140){ref.resetTrace();fast.resetTrace();}
   if(j==35){ar=ref.capturePoint();af=fast.capturePoint();}if(j==71){ref.restorePoint(ar);fast.restorePoint(af);}
   if(j%13==0){const double speed[]={.0625,.73,1.,2.,4.};ref.setPlaybackRate(speed[j/13%5],.83);fast.setPlaybackRate(speed[j/13%5],.83);}
   if(j%17==0){SidBusRouting route{0,1,2,3,4};if(j%2)route={0,0,0,0,0};ref.setOutputRouting(route);fast.setOutputRouting(route);}
   if(j%19==0){ref.setVoice(0,.8,false,.25,1.1);fast.setVoice(0,.8,false,.25,1.1);}
   // Re-capture does not rewind its own clock; both engines receive the same calls.
   Block a{},b{};std::array<float*,12> sa{},sb{};std::array<float*,2> da{},db{};std::array<float*,sidFxTapChannels> ta{},tb{};
   const auto requested=[&](unsigned c){return j%4==0||(j%4==1&&c<2)||(j%4==2&&c%3==0);};
   for(unsigned c=0;c<12;++c)if(requested(c+2)){sa[c]=a[c+2].data();sb[c]=b[c+2].data();}
   for(unsigned c=0;c<2;++c)if(requested(c+14)){da[c]=a[c+14].data();db[c]=b[c+14].data();}
   for(unsigned c=0;c<10;++c)if(requested(c+16)){ta[c]=a[c+16].data();tb[c]=b[c+16].data();}
   const int n=1+(j*73)%256;double x=0,y=0;
   ref.render<false>(requested(0)?a[0].data():nullptr,requested(1)?a[1].data():nullptr,n,.77f,sa,&x,da,ta);
   fast.render(requested(0)?b[0].data():nullptr,requested(1)?b[1].data():nullptr,n,.77f,sb,&y,db,tb);
   for(unsigned c=0;c<sidAudioFrameChannels;++c)for(int i=0;i<n;++i)if(std::bit_cast<uint32_t>(a[c][i])!=std::bit_cast<uint32_t>(b[c][i]))return 1;
   if(x!=y||!samePoint(ref.capturePoint(),fast.capturePoint()))return 2;frames+=n;
  }
  auto a=rr.finishLive(),b=rf.finishLive();if(!a||!b||encodeSidTrace(*a)!=encodeSidTrace(*b))return 3;
 }
 auto t=fixture(985248.,48000.);SidTraceSet set{t};SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;
 mix[sidTempoSyncIndex]=1;mix[sidSourceBpmIndex]=120;SidPreparedSliceBank bank;bank.put("raw-a",1,48000.,0.,3.,mix,set,120.);
 if(bank.find("raw-a",1,48000.,0.,3.,mix,120.)!=set||!bank.find("raw-a",1,48000.,0.,3.,mix,90.).empty()||!bank.find("raw-b",1,48000.,0.,3.,mix,120.).empty()||!bank.find("raw-a",2,48000.,0.,3.,mix,120.).empty())return 4;
 mix[sidTempoSyncIndex]=0;bank.put("raw-a",1,48000.,0.,3.,mix,set,120.);if(bank.find("raw-a",1,48000.,0.,3.,mix,90.)!=set)return 5;
 std::cout<<frames<<" exact trace frames, all 26 outputs, seek states, recapture and cache identity/tempo OK\n";
}
