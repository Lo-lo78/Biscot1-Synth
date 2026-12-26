// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidSongFade.h"
#include "SidCaptureRegions.h"
#include "SidNativeSession.h"
#include "SidPlayerParameters.h"
#include "SidWetRouting.h"
#include "SidFxSendRouting.h"
#include "SidFragmentLfo.h"
namespace biscot {
using SidFragmentFixedHz=std::array<double,sidMaxChips*3>;
using SidFragmentNoiseFollow=std::array<bool,sidMaxChips*3>;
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
 bool playerDigiCalibration;
 double pitchRatio=1.;
 SidPlayerPitchMemo pitchMemo{};
 SidFragmentNoiseFollow fixedNoise{},fixedKey{};
 double rootPitchRatio=1.;
 SidFragmentFixedHz absoluteHz{};
 SidBusRouting originalRoutes{};
 // Tempo-only edits never reapply voice, routing, filter or envelope state.
 void updateTiming(const SidMixSnapshot& p) noexcept {
  const auto rates=sidPlaybackRates(p[sidSpeedIndex],p[sidTempoIndex],p[sidTempoSyncIndex]>0,bpm,p[sidSourceBpmIndex]);
  speed=rates.clock;tempoRate=rates.tempo;session.setPlaybackRate(speed,tempoRate);
  constexpr double divisions[]{4.,2.,1.,.5,.25,.125};
  const double ms=p[42]>0?60000./bpm*divisions[std::clamp(int(p[43]),0,5)]:p[39];
  delay.delaySpeed=float(60000./(bpm*ms));delay.feedback=p[40]/100.;delay.volume=p[41]/100.;delay.pingpong=p[44]>0?1.f:0.f;
 }
public:
 static constexpr int blockSize=256;
 using AudioBlock=std::array<std::array<float,blockSize>,14>;
 template<class Data> BasicSidOfflineRender(const Data& data,double rate,unsigned song,SidMixSnapshot p,double tempo,bool split=false,double pitch=1.,bool calibrateDigi=false,const SidFragmentNoiseFollow& fixed={},const SidFragmentNoiseFollow& key={},double rootPitch=1.,const SidFragmentFixedHz& hz={}):session(data,rate,song),params{},bpm(120.),speed(1.),tempoRate(1.),fadeSampleRate(rate),delayOutput(0),multitrack(split),playerDigiCalibration(calibrateDigi){
  delay.prepare(rate);applyMix(p,tempo,pitch,true,fixed,key,rootPitch,hz);
  if constexpr (requires {session.resetTrace();}) session.resetTrace();
 }
 // Same controls as the native player, without resetting C64, oscillator,
 // envelope, filter or delay history on ordinary parameter edits.
 void applyMix(const SidMixSnapshot& p,double tempo,double pitch=1.,bool initial=false,const SidFragmentNoiseFollow& fixed={},const SidFragmentNoiseFollow& key={},double rootPitch=1.,const SidFragmentFixedHz& hz={}) noexcept {
  const double newBpm=std::max(1.,tempo);
  if(!initial&&p==params&&pitch==pitchRatio&&fixed==fixedNoise&&key==fixedKey&&rootPitch==rootPitchRatio&&hz==absoluteHz){
   if(newBpm!=bpm){bpm=newBpm;updateTiming(p);}
   return;
  }
  fixedNoise=fixed;fixedKey=key;rootPitchRatio=rootPitch;absoluteHz=hz;
  bpm=newBpm;pitchRatio=pitch;
  unsigned chips=1;if constexpr(requires {session.chipCount();})chips=session.chipCount();
  for(unsigned chip=0;chip<chips;++chip){
  if constexpr(requires {session.selectChip(chip);})session.selectChip(chip);
  const auto v=[&](size_t i){return p[sidChipParameter(i,chip)];};
  if constexpr(requires {session.setChipGain(1.f);})session.setChipGain(v(sidChipVolumeFirst)/100.f);
  if constexpr(requires {session.setChipStereoPosition(0u);})session.setChipStereoPosition(unsigned(v(sidStereoPositionIndex)));
  const bool solo=v(3)>0||v(12)>0||v(21)>0||v(30)>0;
  for(unsigned i=0;i<4;++i){const int j=i<3?sidVoiceIndex(i):28;const bool muted=v(j+1)>0||(solo&&v(j+2)==0);
   if(i<3){const double semitones=v(j+4)*12.+v(j+5)+v(j+6)/100.;session.setVoice(i,v(j)/100.,muted||v(j+7)<0,v(j+3)/100.,sidPlayerPitchRatio(pitchMemo,chip,i,semitones)*(fixedKey[chip*3+i]?rootPitchRatio:pitch),unsigned(std::max(0.f,v(j+7))),v(j+8)/100.);if constexpr(requires {session.setEventPan(i,0.f,0.f,0.f,0.f);}){const auto k=sidEventPanIndex(i);session.setEventPan(i,v(k),v(k+1),v(k+2),v(k+3));if constexpr(requires {session.setVoiceShape(i,1.,0.,0u,SidWaveReplacementMap{});}){const auto sh=sidShapeIndex(i);session.setVoiceShape(i,v(sh+2)/100.,v(sh)/100.,unsigned(v(sh+1)),sidVoiceWaveReplacements(i,v));}}}
   else session.setVoice(3,playerDigiCalibration?sidPlayerDigiLevel(v(j),unsigned(v(sidFilterEngineIndex))):v(j)/100.,muted,v(j+3)/100.);
  }
  if constexpr(requires {session.setWaveVolumes(0u,unityWaveVolumeGains);})for(unsigned i=0;i<3;++i)session.setWaveVolumes(i,sidPlayerWaveVolumes(i,v));
  if constexpr(requires {session.setNoiseSynthesis(0u,SidNoiseSynthesis{});})for(unsigned i=0;i<3;++i)session.setNoiseSynthesis(i,sidPlayerNoiseSynthesis(i,v));
  if constexpr(requires {session.setNoise(1.,0.,0.,0.);})session.setNoise(v(sidNoiseCharacterIndex),v(sidNoisePitchFor(0)),v(sidNoisePitchFor(1)),v(sidNoisePitchFor(2)));
  if constexpr(requires {session.setNoiseFixed(0u,false);})for(unsigned i=0;i<3;++i)session.setNoiseFixed(i,fixedNoise[chip*3+i]);
  if constexpr(requires {session.setFragmentFixedHz(0u,0.);})for(unsigned i=0;i<3;++i)session.setFragmentFixedHz(i,absoluteHz[chip*3+i]);
  if constexpr(requires {session.setNoiseKeyRatio(0u,1.);})for(unsigned i=0;i<3;++i)session.setNoiseKeyRatio(i,fixedKey[chip*3+i]&&!fixedNoise[chip*3+i]?pitch/rootPitchRatio:1.);
  session.setDigiBoost(v(32)>0);if constexpr(requires {session.setDelaySends(0.,0.,0.,0.);})session.setDelaySends(v(sidDelaySendFirst)/100.,v(sidDelaySendFirst+1)/100.,v(sidDelaySendFirst+2)/100.,v(sidDelaySendFirst+3)/100.);if constexpr(requires {session.setCutoffDepth(1.);})session.setCutoffDepth(v(sidCutoffDepthIndex)/100.);session.setFilter(v(33)/100.,v(34)/100.,unsigned(v(35)),unsigned(v(36)),unsigned(v(37)),v(38)>0);
  if constexpr(requires {session.setFilterEngine(0u);})session.setFilterEngine(unsigned(v(sidFilterEngineIndex)));
  session.setFilterGains(v(47)/100.,v(48)/100.,v(49)/100.);
  session.setFilterIO(v(sidFilterInputGainIndex),v(sidFilterOutputGainIndex));
  for(size_t i=0;i<originalRoutes.size();++i)originalRoutes[i]=unsigned(std::clamp(int(v(sidOutputFirst+i)),0,6));
  // Preserve the short pending audio queue so no C64 time is lost on routing edits.
  if(session.setOutputRouting(multitrack?sidExportRoutes:originalRoutes,!initial))delay.clearDelay();
  }
  if constexpr(requires {session.selectChip(0);})session.selectChip(0);
  if constexpr(requires {session.setOplControls(OplControls{});}){OplControls opl{};std::copy_n(p.begin()+sidOplFirst,oplCount,opl.begin());session.setOplControls(opl);session.setOplDelaySend(p[sidOplDelaySend]/100.f);}
  delayOutput=unsigned(std::clamp(int(p[sidDelayOutputIndex]),0,6));
  updateTiming(p);
  params=p;
 }
 void applyFragmentEnvelope(unsigned chip,const SidFragmentEnvelopeBank& cfg,bool restart=false)noexcept {
  if constexpr(requires {session.setFragmentEnvelope(cfg);}){
   if constexpr(requires {session.chipCount();})if(chip>=session.chipCount())return;
   if constexpr(requires {session.selectChip(chip);})session.selectChip(chip);
   session.setFragmentEnvelope(cfg);if(restart)session.restartFragmentEnvelope();
   if constexpr(requires {session.selectChip(0);})session.selectChip(0);
  }
 }
 // Fragment-only control-rate modulation, additive to captured parameters.
 // Do not touch routing, delay, model or the original register sequence.
 void applyFragmentModulation(unsigned chip,const SidFragmentModulation& m) noexcept {
  if constexpr(requires {session.chipCount();})if(chip>=session.chipCount())return;
  if constexpr(requires {session.selectChip(chip);})session.selectChip(chip);
  const auto v=[&](size_t i){return params[sidChipParameter(i,chip)];};
  const bool solo=v(3)>0||v(12)>0||v(21)>0||v(30)>0;
  std::array<double,3> np{};
  for(unsigned i=0;i<3;++i){const int j=sidVoiceIndex(i);const bool muted=v(j+1)>0||(solo&&v(j+2)==0);
   const double semi=v(j+4)*12.+v(j+5)+v(j+6)/100.+m.pitch[i];
   session.setVoice(i,std::clamp(v(j)/100.+m.level[i],0.,4.),muted||v(j+7)<0,std::clamp(v(j+3)/100.+m.pan[i],-1.,1.),sidPlayerPitchRatio(pitchMemo,chip,i,semi)*(fixedKey[chip*3+i]?rootPitchRatio:pitchRatio),unsigned(std::max(0.f,v(j+7))),std::clamp(v(j+8)/100.+m.pwm[i],-1.,1.));
   np[i]=std::clamp(v(sidNoisePitchFor(i))+m.noisePitch[i],-24.,24.);
   if constexpr(requires {session.setNoiseSynthesis(i,SidNoiseSynthesis{});}){auto n=sidPlayerNoiseSynthesis(i,v);n.volume=std::clamp(n.volume+m.noiseVolume[i],-60.,0.);n.density=std::clamp(n.density+m.density[i],0.,1.);n.shape=std::clamp(n.shape+m.shape[i],0.,1.);n.periodicity=std::clamp(n.periodicity+m.periodicity[i],0.,1.);n.duty=std::clamp(n.duty+m.duty[i],-49.,49.);session.setNoiseSynthesis(i,n);}
  }
  if constexpr(requires {session.setNoise(1.,0.,0.,0.);})session.setNoise(v(sidNoiseCharacterIndex),np[0],np[1],np[2]);
  session.setFilter(std::clamp(v(33)/100.+m.cutoff,-1.,1.),std::clamp(v(34)/100.+m.resonance,-1.,1.),unsigned(v(35)),unsigned(v(36)),unsigned(v(37)),v(38)>0);
  if constexpr(requires {session.selectChip(0);})session.selectChip(0);
 }
 double playbackRate()const noexcept{return speed;}
 unsigned chipCount() const noexcept requires requires {session.chipCount();} {return session.chipCount();}
 void setChipTraceRecorder(unsigned c,SidTraceRecorder* t) requires requires {session.setChipTraceRecorder(c,t);} {session.setChipTraceRecorder(c,t);}
 void setTraceRecorder(SidTraceRecorder* t) requires requires {session.setTraceRecorder(t);} {session.setTraceRecorder(t);}
 double systemClock()const requires requires {session.systemClock();} {return session.systemClock();}
 void jumpFragmentPoint(std::uint64_t at,const std::vector<SidRegisterSynth::Snapshot>& states)noexcept requires requires {session.jumpFragmentPoint(at,states);} {session.jumpFragmentPoint(at,states);}
 void markLoopPoint() noexcept requires requires {session.markLoopPoint();} {session.markLoopPoint();}
 void rewindLoopPoint() noexcept requires requires {session.rewindLoopPoint();} {session.rewindLoopPoint();delay.clearDelay();}
 void markSustainPoint()noexcept requires requires {session.markSustainPoint();} {session.markSustainPoint();}
 void rewindSustainPoint()noexcept requires requires {session.rewindSustainPoint();} {session.rewindSustainPoint();delay.clearDelay();}
 std::uint64_t framesUntil(double sourceFrames)const noexcept{return session.framesUntil(sourceFrames);}
 bool renderBuses(AudioBlock& audio,int n,double* advanced=nullptr,SidFxTapBlock* fxTaps=nullptr,const SidSongFade* fade=nullptr,double fadePosition=0.,double fadeStart=0.,double fadeEnd=0.,bool silence=false,const std::vector<SidCaptureMarker>* slices=nullptr,double sliceSourcePosition=0.) noexcept {
  if(n<0||n>blockSize)return false;
  std::array<float*,12> buses{};
  for(size_t j=0;j<buses.size();++j)buses[j]=audio[j+2].data();
  std::array<std::array<float,blockSize>,2> sends{};const std::array<float*,2> sendPtrs{sends[0].data(),sends[1].data()};
  constexpr bool explicitSend=requires {session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs);};
  if constexpr(requires {session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs,std::array<float*,sidFxTapChannels>{});}){
   if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs,fxTaps?sidFxTapPointers(*fxTaps):std::array<float*,sidFxTapChannels>{}))return false;
  }else if constexpr(explicitSend){if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced,sendPtrs))return false;}else if(!session.render(audio[0].data(),audio[1].data(),n,1.f,buses,advanced))return false;
  const float master=params[45]/100.f,width=params[46]/100.f;
  for(int i=0;i<n;++i){
   const double step=advanced?*advanced*i/n:speed*i;
   const float gain=silence?0.f:(fade?sidSongFadeGain(*fade,(fadePosition+step)*1000./fadeSampleRate,fadeStart,fadeEnd):1.f)*(slices?sidSliceFadeGain(*slices,(sliceSourcePosition+step)/fadeSampleRate):1.f);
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
using SidTraceRender=BasicSidOfflineRender<MultiSidTraceSession>;
}
