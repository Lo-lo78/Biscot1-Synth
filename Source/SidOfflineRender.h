// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidNativeSession.h"
#include "SidPlayerParameters.h"
#include "TrackerSongFxCore.h"
namespace biscot {
using SidMixSnapshot=std::array<float,sidPlayerParameters.size()>;
inline constexpr SidBusRouting sidExportRoutes{1,2,3,4,5};
// One independent C64 instance per export pass. Multitrack captures real
// logical outputs simultaneously, without muting or soloing individual voices.
template<class Session> class BasicSidOfflineRender {
 Session session;
 TrackerSongFxCore delay;
 SidMixSnapshot params;
 double bpm, speed, tempoRate;
 unsigned delayOutput;
 bool multitrack;
 double pitchRatio=1.;
 SidBusRouting originalRoutes{};
public:
 static constexpr int blockSize=256;
 using AudioBlock=std::array<std::array<float,blockSize>,12>;
 template<class Data> BasicSidOfflineRender(const Data& data,double rate,unsigned song,SidMixSnapshot p,double tempo,bool split=false,double pitch=1.):session(data,rate,song),params{},bpm(120.),speed(1.),tempoRate(1.),delayOutput(0),multitrack(split){
  delay.prepare(rate);applyMix(p,tempo,pitch,true);
  if constexpr (requires {session.resetTrace();}) session.resetTrace();
 }
 // Same controls as the native player, without resetting C64, oscillator,
 // envelope, filter or delay history on ordinary parameter edits.
 void applyMix(const SidMixSnapshot& p,double tempo,double pitch=1.,bool initial=false) noexcept {
  const double newBpm=std::max(1.,tempo);
  if(!initial&&p==params&&newBpm==bpm&&pitch==pitchRatio)return;
  bpm=newBpm;pitchRatio=pitch;
  const bool solo=p[3]>0||p[12]>0||p[21]>0||p[30]>0;
  for(unsigned i=0;i<4;++i){const int j=i<3?sidVoiceIndex(i):28;const bool muted=p[j+1]>0||(solo&&p[j+2]==0);
   if(i<3){const double semitones=p[j+4]*12.+p[j+5]+p[j+6]/100.;session.setVoice(i,p[j]/100.,muted,p[j+3]/100.,std::exp2(semitones/12.)*pitch,unsigned(p[j+7]),p[j+8]/100.);}
   else session.setVoice(3,p[j]/100.,muted,p[j+3]/100.);
  }
  session.setDigiBoost(p[32]>0);session.setFilter(p[33]/100.,p[34]/100.,unsigned(p[35]),unsigned(p[36]),unsigned(p[37]),p[38]>0);
  session.setFilterGains(p[47]/100.,p[48]/100.,p[49]/100.);
  for(size_t i=0;i<originalRoutes.size();++i)originalRoutes[i]=unsigned(std::clamp(int(p[sidOutputFirst+i]),0,5));
  // Preserve the short pending audio queue so no C64 time is lost on routing edits.
  if(session.setOutputRouting(multitrack?sidExportRoutes:originalRoutes,!initial))delay.clearDelay();
  delayOutput=unsigned(std::clamp(int(p[sidDelayOutputIndex]),0,5));
  const auto rates=sidPlaybackRates(p[sidSpeedIndex],p[sidTempoIndex],p[sidTempoSyncIndex]>0,bpm,p[sidSourceBpmIndex]);
  speed=rates.clock;tempoRate=rates.tempo;session.setPlaybackRate(speed,tempoRate);
  constexpr double divisions[]{4.,2.,1.,.5,.25,.125};
  const double ms=p[42]>0?60000./bpm*divisions[std::clamp(int(p[43]),0,5)]:p[39];
  delay.delaySpeed=float(60000./(bpm*ms));delay.feedback=p[40]/100.;delay.volume=p[41]/100.;delay.pingpong=p[44]>0?1.f:0.f;
  params=p;
 }
 double playbackRate()const noexcept{return speed;}
 void setTraceRecorder(SidTraceRecorder* t) requires requires {session.setTraceRecorder(t);} {session.setTraceRecorder(t);}
 double systemClock()const requires requires {session.systemClock();} {return session.systemClock();}
 void markLoopPoint() noexcept requires requires {session.markLoopPoint();} {session.markLoopPoint();}
 void rewindLoopPoint() noexcept requires requires {session.rewindLoopPoint();} {session.rewindLoopPoint();delay.clearDelay();}
 std::uint64_t framesUntil(double sourceFrames)const noexcept{return session.framesUntil(sourceFrames);}
 bool renderBuses(AudioBlock& audio,int n,double* advanced=nullptr) noexcept {
  if(n<0||n>blockSize)return false;
  std::array<float*,10> buses{};
  for(size_t j=0;j<buses.size();++j)buses[j]=audio[j+2].data();
  if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced))return false;
  const float master=params[45]/100.f,width=params[46]/100.f;
  for(int i=0;i<n;++i){
   if(delay.volume>0){
    float inL=audio[0][i],inR=audio[1][i];
    // In split mode all dry sources feed the independent wet delay bus.
    if(multitrack)for(unsigned j=1;j<6;++j){inL+=audio[2*j][i];inR+=audio[2*j+1][i];}
    float a=inL,b=inR;delay.process(inL,inR,a,b,bpm);
    // Bus 1/2 is wet only in the multitrack export.
    const unsigned dest=multitrack?0:delayOutput;
    if(!multitrack&&dest==0){audio[0][i]=a;audio[1][i]=b;}
    else{audio[2*dest][i]+=a-inL;audio[2*dest+1][i]+=b-inR;}
   }
   for(unsigned j=0;j<12;j+=2){const float mid=(audio[j][i]+audio[j+1][i])*.5f,side=(audio[j][i]-audio[j+1][i])*.5f*width;audio[j][i]=(mid+side)*master;audio[j+1][i]=(mid-side)*master;}
  }return true;
 }
 bool render(float* l,float* r,int n) noexcept {
  if(!l||!r)return false;
  AudioBlock audio{};if(!renderBuses(audio,n))return false;
  for(int i=0;i<n;++i){float left=0,right=0;for(unsigned j=0;j<12;j+=2){left+=audio[j][i];right+=audio[j+1][i];}l[i]=left;r[i]=right;}
  return true;
 }
};
using SidOfflineRender=BasicSidOfflineRender<SidNativeSession>;
using SidTraceRender=BasicSidOfflineRender<SidTraceSession>;
}
