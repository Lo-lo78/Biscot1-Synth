// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidSongFade.h"
#include "SidNativeSession.h"
#include "SidPlayerParameters.h"
#include "SidWetRouting.h"
#include "SidFxSendRouting.h"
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
 double fadeSampleRate;
 unsigned delayOutput;
 bool multitrack;
 double pitchRatio=1.;
 SidBusRouting originalRoutes{};
public:
 static constexpr int blockSize=256;
 using AudioBlock=std::array<std::array<float,blockSize>,14>;
 template<class Data> BasicSidOfflineRender(const Data& data,double rate,unsigned song,SidMixSnapshot p,double tempo,bool split=false,double pitch=1.):session(data,rate,song),params{},bpm(120.),speed(1.),tempoRate(1.),fadeSampleRate(rate),delayOutput(0),multitrack(split){
  delay.prepare(rate);applyMix(p,tempo,pitch,true);
  if constexpr (requires {session.resetTrace();}) session.resetTrace();
 }
 // Same controls as the native player, without resetting C64, oscillator,
 // envelope, filter or delay history on ordinary parameter edits.
 void applyMix(const SidMixSnapshot& p,double tempo,double pitch=1.,bool initial=false) noexcept {
  const double newBpm=std::max(1.,tempo);
  if(!initial&&p==params&&newBpm==bpm&&pitch==pitchRatio)return;
  bpm=newBpm;pitchRatio=pitch;
  unsigned chips=1;if constexpr(requires {session.chipCount();})chips=session.chipCount();
  for(unsigned chip=0;chip<chips;++chip){
  if constexpr(requires {session.selectChip(chip);})session.selectChip(chip);
  const auto v=[&](size_t i){return p[sidChipParameter(i,chip)];};
  const bool solo=v(3)>0||v(12)>0||v(21)>0||v(30)>0;
  for(unsigned i=0;i<4;++i){const int j=i<3?sidVoiceIndex(i):28;const bool muted=v(j+1)>0||(solo&&v(j+2)==0);
   if(i<3){const double semitones=v(j+4)*12.+v(j+5)+v(j+6)/100.;session.setVoice(i,v(j)/100.,muted,v(j+3)/100.,std::exp2(semitones/12.)*pitch,unsigned(v(j+7)),v(j+8)/100.);if constexpr(requires {session.setEventPan(i,0.f,0.f,0.f,0.f);}){const auto k=sidEventPanIndex(i);session.setEventPan(i,v(k),v(k+1),v(k+2),v(k+3));}}
   else session.setVoice(3,v(j)/100.,muted,v(j+3)/100.);
  }
  if constexpr(requires {session.setNoise(1.,0.,0.,0.);})session.setNoise(v(sidNoiseCharacterIndex),v(sidNoisePitchFor(0)),v(sidNoisePitchFor(1)),v(sidNoisePitchFor(2)));
  session.setDigiBoost(v(32)>0);if constexpr(requires {session.setDelaySends(0.,0.,0.,0.);})session.setDelaySends(v(sidDelaySendFirst)/100.,v(sidDelaySendFirst+1)/100.,v(sidDelaySendFirst+2)/100.,v(sidDelaySendFirst+3)/100.);session.setFilter(v(33)/100.,v(34)/100.,unsigned(v(35)),unsigned(v(36)),unsigned(v(37)),v(38)>0);
  if constexpr(requires {session.setFilterEngine(0u);})session.setFilterEngine(unsigned(v(sidFilterEngineIndex)));
  session.setFilterGains(v(47)/100.,v(48)/100.,v(49)/100.);
  session.setFilterIO(v(sidFilterInputGainIndex),v(sidFilterOutputGainIndex));
  for(size_t i=0;i<originalRoutes.size();++i)originalRoutes[i]=unsigned(std::clamp(int(v(sidOutputFirst+i)),0,6));
  // Preserve the short pending audio queue so no C64 time is lost on routing edits.
  if(session.setOutputRouting(multitrack?sidExportRoutes:originalRoutes,!initial))delay.clearDelay();
  }
  if constexpr(requires {session.selectChip(0);})session.selectChip(0);
  delayOutput=unsigned(std::clamp(int(p[sidDelayOutputIndex]),0,6));
  const auto rates=sidPlaybackRates(p[sidSpeedIndex],p[sidTempoIndex],p[sidTempoSyncIndex]>0,bpm,p[sidSourceBpmIndex]);
  speed=rates.clock;tempoRate=rates.tempo;session.setPlaybackRate(speed,tempoRate);
  constexpr double divisions[]{4.,2.,1.,.5,.25,.125};
  const double ms=p[42]>0?60000./bpm*divisions[std::clamp(int(p[43]),0,5)]:p[39];
  delay.delaySpeed=float(60000./(bpm*ms));delay.feedback=p[40]/100.;delay.volume=p[41]/100.;delay.pingpong=p[44]>0?1.f:0.f;
  params=p;
 }
 double playbackRate()const noexcept{return speed;}
 unsigned chipCount() const noexcept requires requires {session.chipCount();} {return session.chipCount();}
 void setChipTraceRecorder(unsigned c,SidTraceRecorder* t) requires requires {session.setChipTraceRecorder(c,t);} {session.setChipTraceRecorder(c,t);}
 void setTraceRecorder(SidTraceRecorder* t) requires requires {session.setTraceRecorder(t);} {session.setTraceRecorder(t);}
 double systemClock()const requires requires {session.systemClock();} {return session.systemClock();}
 void markLoopPoint() noexcept requires requires {session.markLoopPoint();} {session.markLoopPoint();}
 void rewindLoopPoint() noexcept requires requires {session.rewindLoopPoint();} {session.rewindLoopPoint();delay.clearDelay();}
 std::uint64_t framesUntil(double sourceFrames)const noexcept{return session.framesUntil(sourceFrames);}
 bool renderBuses(AudioBlock& audio,int n,double* advanced=nullptr,SidFxTapBlock* fxTaps=nullptr,const SidSongFade* fade=nullptr,double fadePosition=0.,double fadeStart=0.,double fadeEnd=0.,bool silence=false) noexcept {
  if(n<0||n>blockSize)return false;
  std::array<float*,12> buses{};
  for(size_t j=0;j<buses.size();++j)buses[j]=audio[j+2].data();
  std::array<std::array<float,blockSize>,2> sends{};const std::array<float*,2> sendPtrs{sends[0].data(),sends[1].data()};
  constexpr bool explicitSend=requires {session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs);};
  if constexpr(requires {session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs,std::array<float*,10>{});}){
   if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs,fxTaps?sidFxTapPointers(*fxTaps):std::array<float*,10>{}))return false;
  }else if constexpr(explicitSend){if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs))return false;}else if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced))return false;
  const float master=params[45]/100.f,width=params[46]/100.f;
  for(int i=0;i<n;++i){
   const float gain=silence?0.f:fade?sidSongFadeGain(*fade,(fadePosition+(advanced?*advanced*i/n:speed*i))*1000./fadeSampleRate,fadeStart,fadeEnd):1.f;
   std::array<float,14> frame{};for(unsigned j=0;j<frame.size();++j)frame[j]=audio[j][i]*gain;
   if(fxTaps)for(auto& tap:*fxTaps)tap[i]*=gain;
   const std::array<float,2> send{sends[0][i]*gain,sends[1][i]*gain};sidProcessWet(frame,delay,multitrack?6:delayOutput,bpm,master,width,explicitSend?&send:nullptr);
   for(unsigned j=0;j<frame.size();++j)audio[j][i]=frame[j];
  }return true;
 }
 bool discardSource(int n,double* advanced) noexcept {return session.render(nullptr,nullptr,n,1.f,{},advanced);}
 void renderTail(AudioBlock& audio,int n) noexcept {
  const std::array<float,2> noSend{};for(int i=0;i<n;++i){std::array<float,14> frame{};sidProcessWet(frame,delay,multitrack?6:delayOutput,bpm,params[45]/100.f,params[46]/100.f,&noSend);for(unsigned j=0;j<frame.size();++j)audio[j][i]=frame[j];}
 }
 bool render(float* l,float* r,int n) noexcept {
  if(!l||!r)return false;
  AudioBlock audio{};if(!renderBuses(audio,n))return false;
  for(int i=0;i<n;++i){float left=0,right=0;for(unsigned j=0;j<14;j+=2){left+=audio[j][i];right+=audio[j+1][i];}l[i]=left;r[i]=right;}
  return true;
 }
};
using SidOfflineRender=BasicSidOfflineRender<SidNativeSession>;
// Render synchronized register sequencers into the same buses before the common master/delay.
using SidTraceSet=std::vector<SidTracePtr>;
class MultiSidTraceSession {
 std::vector<std::unique_ptr<SidTraceSession>> chips;
 unsigned selected=0;
 SidTraceSession& current() noexcept{return *chips[selected];}
public:
 MultiSidTraceSession(const SidTraceSet& traces,double rate,unsigned song){if(traces.empty()||traces.size()>3)throw std::invalid_argument("Invalid SID trace count");for(const auto& t:traces){if(!t||t->cycles!=traces.front()->cycles||t->initial.clock!=traces.front()->initial.clock)throw std::invalid_argument("Unsynchronized SID traces");chips.push_back(std::make_unique<SidTraceSession>(t,rate,song));}}
 MultiSidTraceSession(SidTracePtr t,double rate,unsigned song):MultiSidTraceSession(SidTraceSet{std::move(t)},rate,song){}
 unsigned chipCount()const noexcept{return unsigned(chips.size());}
 void selectChip(unsigned c)noexcept{selected=std::min(c,chipCount()-1);}
 void resetTrace()noexcept{for(auto& c:chips)c->resetTrace();}
 using ScrubPoint=std::array<SidTraceSession::LoopPoint,3>;
 void captureScrubPoint(ScrubPoint& point)const noexcept{for(size_t i=0;i<chips.size();++i)point[i]=chips[i]->capturePoint();}
 void restoreScrubPoint(const ScrubPoint& point)noexcept{for(size_t i=0;i<chips.size();++i)chips[i]->restorePoint(point[i]);}
 void markLoopPoint()noexcept{for(auto& c:chips)c->markLoopPoint();}
 void rewindLoopPoint()noexcept{for(auto& c:chips)c->rewindLoopPoint();}
 void setPlaybackRate(double r,double t=1.){for(auto& c:chips)c->setPlaybackRate(r,t);}
 void setVoice(unsigned i,double gain,bool mute,double pan=0.,double ratio=1.,unsigned wave=0,double pw=0.){current().setVoice(i,gain,mute,pan,ratio,wave,pw);}
 void setNoise(double character,double pitch){current().setNoise(character,pitch);}
 void setNoise(double character,double p1,double p2,double p3){current().setNoise(character,p1,p2,p3);}
 void setEventPan(unsigned i,float a,float c,float e,float ec){current().setEventPan(i,a,c,e,ec);}
 void setFilter(double c,double r,unsigned m,unsigned route,unsigned model,bool bypass){current().setFilter(c,r,m,route,model,bypass);}
 void setFilterEngine(unsigned e){current().setFilterEngine(e);}
 void setFilterIO(double i,double o){current().setFilterIO(i,o);}
 void setFilterGains(double l,double b,double h){current().setFilterGains(l,b,h);}
 void setDelaySends(double a,double b,double c,double d=0.){current().setDelaySends(a,b,c,d);}
 void setDigiBoost(bool on){current().setDigiBoost(on);}
 bool setOutputRouting(SidBusRouting r,bool preserve=false){return current().setOutputRouting(r,preserve);}
 std::uint64_t framesUntil(double f)const noexcept{return chips.front()->framesUntil(f);}
 bool render(float* l,float* r,int n,float gain,const std::array<float*,12>& stems={},double* advanced=nullptr,const std::array<float*,2>& send={},const std::array<float*,10>& taps={})noexcept{
  if(n<0||n>256)return false;
  if(chips.size()==1)return chips.front()->render(l,r,n,gain,stems,advanced,send,taps);
  // Seek renders still advance all chip DSP, but need no stem summing.
  const auto empty=[](const auto& a){return std::none_of(a.begin(),a.end(),[](auto* p){return p!=nullptr;});};
  if(!l&&!r&&empty(stems)&&empty(send)&&empty(taps)){
   for(size_t k=0;k<chips.size();++k)if(!chips[k]->render(nullptr,nullptr,n,gain,{},k==0?advanced:nullptr))return false;
   return true;
  }
  for(int i=0;i<n;++i){if(l)l[i]=0;if(r)r[i]=0;for(auto* p:stems)if(p)p[i]=0;for(auto* p:send)if(p)p[i]=0;for(auto* p:taps)if(p)p[i]=0;}
  SidFxTapBlock scratchTaps{};const auto tapPtrs=sidFxTapPointers(scratchTaps);std::array<std::array<float,256>,16> scratch{};const std::array<float*,2> sendPtrs{scratch[14].data(),scratch[15].data()};std::array<float*,12> ptr{};for(size_t c=0;c<12;++c)ptr[c]=scratch[c+2].data();
  for(size_t k=0;k<chips.size();++k){if(!chips[k]->render(scratch[0].data(),scratch[1].data(),n,gain,ptr,k==0?advanced:nullptr,sendPtrs,tapPtrs))return false;const float norm=chips.size()==2?1.f/1.5f:1.f/2.5f;const float left=(k==chips.size()-1?.5f:1.f)*norm,right=(k==0?.5f:1.f)*norm;for(int i=0;i<n;++i){if(l)l[i]+=scratch[0][i]*left;if(r)r[i]+=scratch[1][i]*right;for(size_t c=0;c<12;++c)if(stems[c])stems[c][i]+=scratch[c+2][i]*(c%2?right:left);for(size_t c=0;c<2;++c)if(send[c])send[c][i]+=scratch[14+c][i]*(c?right:left);for(size_t c=0;c<taps.size();++c)if(taps[c])taps[c][i]+=scratchTaps[c][i]*(c%2?right:left);}}
  return true;
 }
};
using SidTraceRender=BasicSidOfflineRender<MultiSidTraceSession>;
}
