// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidOfflineRender.h"
#include <stdexcept>
namespace biscot {
// A temporary source for an auditioned interval. The song and its normal
// continuous native playback remain authoritative outside the loop.
struct SidLoopKey {
 std::uint64_t generation=0;double rate=0,start=-1,end=-1;
 bool operator==(const SidLoopKey&)const=default;
 explicit operator bool()const noexcept{return generation&&rate>0&&start>=0&&end>start;}
};
// Half-open source-frame interval. A small numerical tolerance prevents a
// one-sample extension caused by floating point round-off at an exact cut.
inline int sidLoopBlock(double position,double end,double speed,int maximum)noexcept{
 if(maximum<=0||speed<=0)return 0;
 return int(std::clamp(std::ceil((end-position)/speed-1.e-7),0.,double(maximum)));
}
inline bool sidLoopAtEnd(double position,double end,double speed)noexcept{return position>=end-speed*1.e-7;}
class SidLoopPreparation {
 // Recorders must outlive the session's devices.
 std::vector<std::unique_ptr<SidTraceRecorder>> recorders;
 std::unique_ptr<SidNativeSession> engine;
 SidLoopKey key;
 double position=0.;
 static void configure(SidNativeSession& s,const SidMixSnapshot& mix,double bpm){
  for(unsigned c=0;c<s.chipCount();++c){s.selectChip(c);const auto v=[&](size_t i){return mix[sidChipParameter(i,c)];};
   s.setChipGain(v(sidChipVolumeFirst)/100.f);
   s.setChipStereoPosition(unsigned(v(sidStereoPositionIndex)));
   const bool solo=v(3)>0||v(12)>0||v(21)>0||v(30)>0;
   for(unsigned i=0;i<3;++i){const auto j=sidVoiceIndex(i);s.setVoice(i,v(j)/100.,v(j+1)>0||(solo&&v(j+2)==0)||v(j+7)<0,v(j+3)/100.,std::exp2((v(j+4)*12.+v(j+5)+v(j+6)/100.)/12.),unsigned(std::max(0.f,v(j+7))),v(j+8)/100.);const auto k=sidEventPanIndex(i);s.setEventPan(i,v(k),v(k+1),v(k+2),v(k+3));const auto sh=sidShapeIndex(i);s.setVoiceShape(i,v(sh+2)/100.,v(sh)/100.,unsigned(v(sh+1)),sidVoiceWaveReplacements(i,v));s.setNoiseSynthesis(i,sidPlayerNoiseSynthesis(i,v));if constexpr(requires {s.setWaveVolumes(i,unityWaveVolumeGains);})s.setWaveVolumes(i,sidPlayerWaveVolumes(i,v));}
   s.setVoice(3,sidPlayerDigiLevel(v(28),unsigned(v(sidFilterEngineIndex))),v(29)>0||(solo&&v(30)==0),v(31)/100.);s.setDigiBoost(v(32)>0);s.setNoise(v(sidNoiseCharacterIndex),v(sidNoisePitchFor(0)),v(sidNoisePitchFor(1)),v(sidNoisePitchFor(2)));
   s.setCutoffDepth(v(sidCutoffDepthIndex)/100.);s.setFilter(v(33)/100.,v(34)/100.,unsigned(v(35)),unsigned(v(36)),unsigned(v(37)),v(38)>0);s.setFilterEngine(unsigned(v(sidFilterEngineIndex)));s.setFilterGains(v(47)/100.,v(48)/100.,v(49)/100.);s.setFilterIO(v(sidFilterInputGainIndex),v(sidFilterOutputGainIndex));
   s.setDelaySends(v(sidDelaySendFirst)/100.,v(sidDelaySendFirst+1)/100.,v(sidDelaySendFirst+2)/100.,v(sidDelaySendFirst+3)/100.);
   SidBusRouting routes{};for(size_t i=0;i<routes.size();++i)routes[i]=unsigned(std::clamp(int(v(sidOutputFirst+i)),0,6));s.setOutputRouting(routes,true);
  }
  s.selectChip(0);const auto rates=sidPlaybackRates(mix[sidSpeedIndex],mix[sidTempoIndex],mix[sidTempoSyncIndex]>0,bpm,mix[sidSourceBpmIndex]);
  // Source time is in C64 seconds; speed is applied during audition.
  s.setPlaybackRate(1.,rates.tempo);
 }
public:
 template<class Data> SidLoopPreparation(const Data& data,unsigned song,SidLoopKey k,const SidMixSnapshot& mix,double bpm,std::unique_ptr<SidNativeSession> seed={},double seedFrame=0.):engine(std::move(seed)),key(k){
  if(!key)throw std::invalid_argument("Invalid loop interval");
  if(engine){position=seedFrame+engine->discardPendingAudio();if(position<0||position>key.start*key.rate){engine.reset();position=0.;}}
  if(!engine)engine=std::make_unique<SidNativeSession>(data,key.rate,song);
  configure(*engine,mix,bpm);
  for(unsigned c=0;c<engine->chipCount();++c){recorders.push_back(std::make_unique<SidTraceRecorder>(std::vector<std::pair<double,double>>{{std::max(0.,key.start-position/key.rate),key.end-position/key.rate}},engine->systemClock()));engine->setChipTraceRecorder(c,recorders.back().get());}
 }
 bool complete()const noexcept{return std::all_of(recorders.begin(),recorders.end(),[](const auto& r){return r->complete();});}
 // Small interruptible chunks, exclusively on the existing seek worker.
 bool step(){
  if(complete())return true;
  if(std::any_of(recorders.begin(),recorders.end(),[](const auto& r){return r->failed();}))throw std::runtime_error("Loop trace memory limit");
  const double warmStart=std::max(0.,key.start-.08)*key.rate,warmEnd=std::min(key.end,key.start+.02)*key.rate;
  double advanced=0.;
  if(position>=warmStart&&position<warmEnd){
   const int n=int(std::clamp(std::floor(warmEnd-position),1.,32.));
   if(!engine->render(nullptr,nullptr,n,1.f,{},&advanced))throw std::runtime_error("Loop warm-up failed");
  }else{
   position+=engine->discardPendingAudio();
   if(complete())return true;
   const double target=position<warmStart?warmStart:(key.end+.002)*key.rate;
   if(!engine->scanSilent(std::max(1.,target-position),advanced))throw std::runtime_error("Loop scan failed");
  }
  position+=advanced;
  if(position>(key.end+2.)*key.rate&&!complete())throw std::runtime_error("Incomplete loop trace");
  return complete();
 }
 SidTraceSet finish(){
  if(!complete())throw std::runtime_error("Incomplete loop source");
  SidTraceSet traces;size_t bytes=0;
  for(unsigned c=0;c<recorders.size();++c){engine->setChipTraceRecorder(c,nullptr);auto t=recorders[c]->result().front();bytes+=700+t->events.capacity()*sizeof(SidTraceEvent);if(bytes>SidTrace::maxBytes)throw std::runtime_error("Loop trace memory limit");traces.push_back(std::move(t));}
  return traces;
 }
};
}
