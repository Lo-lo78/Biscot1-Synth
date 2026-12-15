// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidOfflineRender.h"
#include "SidFragmentArp.h"
#include "SidFragmentSubslice.h"
#include "SidFragmentControls.h"
#include "SidFragmentOrder.h"
#include <cstdint>
#include <limits>
#include <functional>
#include <memory>
#include <vector>
#include <algorithm>
namespace biscot {
// No PCM stored. New fragments contain a timed register trace and chip state.
// Original SID program descriptors remain readable for older presets.
using SidFragmentBytes=std::vector<std::uint8_t>;
using SidFragmentSource=std::shared_ptr<const SidFragmentBytes>;
// One immutable program per distinct SID, regardless of how many slices refer to it.
class SidFragmentSourcePool {
 std::vector<SidFragmentSource> sources;
 size_t total=0;
public:
 static constexpr size_t maxBytes=16*1024*1024;
 SidFragmentSource intern(SidFragmentSource data){
  if(!data||data->empty())return {};
  for(const auto& s:sources)if(s==data||*s==*data)return s;
  if(data->size()>maxBytes-total)return {};
  total+=data->size();sources.push_back(data);return data;
 }
 size_t bytes()const noexcept{return total;}
};
struct SidFragment {
 std::string name;
 SidFragmentSource sid; // legacy only
 SidTracePtr trace;
 SidTraceSet extraTraces; // chip 2 and 3, synchronized with trace
 unsigned chipCount()const noexcept{return 1+unsigned(extraTraces.size());}
 SidTraceSet traces()const{SidTraceSet result{trace};result.insert(result.end(),extraTraces.begin(),extraTraces.end());return result;}
 double traceStart=0.;
 double traceEnd()const noexcept{return trace?traceStart+double(trace->cycles)/trace->initial.clock:3600.;}
 unsigned subsong=0;
 double startSeconds=0., endSeconds=1., referenceHostBpm=120.;
 SidMixSnapshot mix{};
 SidFragmentNoiseFollow noiseFixed{},keyFixed{},keyAbsolute{};
 std::array<float,sidMaxChips*3> fixedNote=[](){std::array<float,sidMaxChips*3> a{};a.fill(60.f);return a;}();
 double loopStart=-1.,loopEnd=-1.;
 SidFragmentFixedHz fixedFrequencies()const noexcept{SidFragmentFixedHz hz{};for(size_t i=0;i<hz.size();++i)if(keyAbsolute[i])hz[i]=440.*std::exp2((fixedNote[i]-69.)/12.);return hz;}
 SidFragmentLfoBank modulation{};
 SidFragmentArpConfig arp{};
 FragmentOrder playbackOrder=FragmentOrder::forward;
 int bpmDetection=0; // Manual, Auto, Beats
 double beats=4.;
 int division=0; // 0 manual, 1..256 = 2..512 equally spaced parts.
 struct DivisionMemory {std::shared_ptr<const SidFragmentSubslices> slices;SidTraceSet traces;double traceStart=0.,start=0.,end=0.,loopStart=-1.,loopEnd=-1.;};
 using DivisionBank=std::array<DivisionMemory,257>;
 std::shared_ptr<const DivisionBank> divisionBank;
 std::shared_ptr<const SidFragmentSubslices> subslices=std::make_shared<const SidFragmentSubslices>();
 std::array<SidFragmentEnvelopeBank,sidMaxChips> envelopes{};
 bool mapped=false, loop=true;
 float attack=0,hold=0,decay=0,sustain=100,release=.1f;
 float transpose=0,fine=0,pan=0,velocitySensitivity=0;
 bool oneShot=false;
 unsigned originalKey=60,lowKey=60,highKey=60;
 SidFragment(){for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;}
 bool matches(unsigned note)const noexcept {return mapped&&lowKey<=note&&note<=highKey&&note<=127;}
 bool setMapping(unsigned original,unsigned low,unsigned high)noexcept{
  if(original>127||low>127||high>127||low>high)return false;
  originalKey=original;lowKey=low;highKey=high;mapped=true;return true;
 }
};
inline bool fragmentOrderLayoutEqual(const SidFragment& a,const SidFragment& b)noexcept{
 if(a.playbackOrder!=b.playbackOrder)return false;if(a.playbackOrder==FragmentOrder::forward)return true;
 if(a.subslices==b.subslices)return true;const auto& x=a.subslices->regions;const auto& y=b.subslices->regions;
 if(x.size()!=y.size())return false;for(size_t i=0;i<x.size();++i)if(x[i].start!=y[i].start||x[i].end!=y[i].end)return false;return true;
}
inline bool fragmentPreparationEqual(const SidFragment& a,const SidFragment& b)noexcept{
 return &a==&b||(a.trace==b.trace&&a.extraTraces==b.extraTraces&&a.traceStart==b.traceStart&&a.startSeconds==b.startSeconds&&(a.endSeconds==b.endSeconds||(b.playbackOrder==FragmentOrder::forward&&b.loopStart<0.&&b.loopEnd<0.))&&a.loopStart==b.loopStart&&a.loopEnd==b.loopEnd&&fragmentOrderLayoutEqual(a,b));
}
// Capture executes the C64 once. Legacy descriptors still pre-roll on playback.
// New fragments replay only the captured chip-state and register sequence.
inline std::vector<SidTracePtr> captureSidTraces(const SidFragmentBytes& source,double rate,unsigned song,const SidMixSnapshot& mix,double bpm,const std::vector<std::pair<double,double>>& ranges,std::function<bool()> cancelled={}){
 if(ranges.empty())return {};
 auto engine=std::make_unique<SidOfflineRender>(source,rate,song,mix,bpm);
 SidTraceRecorder recorder(ranges,engine->systemClock());engine->setTraceRecorder(&recorder);
 SidOfflineRender::AudioBlock discard{};
 // A small margin handles sample and cycle rounding. Work occurs only at capture time.
 const auto maxFrames=std::uint64_t(std::ceil((ranges.back().second+2.)*rate/engine->playbackRate()));
 for(std::uint64_t pos=0;pos<maxFrames&&!recorder.complete()&&!recorder.failed();pos+=SidOfflineRender::blockSize){if(cancelled&&cancelled())throw std::runtime_error("Capture cancelled");if(!engine->renderBuses(discard,SidOfflineRender::blockSize))throw std::runtime_error("SID capture failed");}
 engine->setTraceRecorder(nullptr);return recorder.result();
}
// One execution of the C64; one independent recorder per installed chip.
template<class Data> inline std::vector<SidTraceSet> captureMultiSidTraces(const Data& source,double rate,unsigned song,const SidMixSnapshot& mix,double bpm,const std::vector<std::pair<double,double>>& ranges,std::function<bool()> cancelled={}){
 if(ranges.empty())return {};
 auto engine=std::make_unique<SidOfflineRender>(source,rate,song,mix,bpm);
 std::vector<std::unique_ptr<SidTraceRecorder>> recorders;
 for(unsigned c=0;c<engine->chipCount();++c){recorders.push_back(std::make_unique<SidTraceRecorder>(ranges,engine->systemClock()));engine->setChipTraceRecorder(c,recorders.back().get());}
 SidOfflineRender::AudioBlock discard{};const auto maxFrames=std::uint64_t(std::ceil((ranges.back().second+2.)*rate/engine->playbackRate()));
 auto done=[&]{return std::all_of(recorders.begin(),recorders.end(),[](const auto& r){return r->complete();});};
 for(std::uint64_t pos=0;pos<maxFrames&&!done();pos+=SidOfflineRender::blockSize){if(cancelled&&cancelled())throw std::runtime_error("Capture cancelled");if(std::any_of(recorders.begin(),recorders.end(),[](const auto& r){return r->failed();})||!engine->renderBuses(discard,SidOfflineRender::blockSize))throw std::runtime_error("SID capture failed");}
 std::vector<SidTraceSet> result(ranges.size());for(unsigned c=0;c<recorders.size();++c){engine->setChipTraceRecorder(c,nullptr);const auto traces=recorders[c]->result();for(size_t i=0;i<traces.size();++i)result[i].push_back(traces[i]);}return result;
}
class PreparedSidFragment {
 std::unique_ptr<SidOfflineRender> engine;
 std::unique_ptr<SidTraceRender> traceEngine;
 double capturedStart=0.,preparedStart=0.,preparedPosition=0.;
 double sourcePosition=0.,sourceEnd=0.;
 double preparedLoopPosition=0.,preparedLoopEnd=0.;bool customLoop=false,looping=false;
 double midiNote=-1;
 bool midiPitchSet=false;
 double sampleRate=48000.;
 SidFragmentLfoBank lfoConfig{};
 std::array<SidFragmentLfoState,sidMaxChips> lfoState{};
 std::array<bool,sidMaxChips> lfoUsed{};
 unsigned modulationChips=1;
 bool modulationActive=false;
 int modulationFrames=0;
 double modulationBpm=120.,hostBpm=120.;
 static constexpr int modulationQuantum=16;
 int currentQuantum=modulationQuantum;
 std::shared_ptr<const SidFragmentSubslices> localSlices;
 SidFragment baseSound,localSound;
 int localFrames=0;
 struct OrderPoint {double start=0.,end=0.;std::uint64_t cycle=0;std::vector<SidRegisterSynth::Snapshot> states;};
 std::vector<OrderPoint> orderPoints;
 FragmentOrderSequence orderSequence;
 FragmentOrder orderMode=FragmentOrder::forward;
 int orderedIndex=-1;double orderRemainder=0.;
 bool ordered()const noexcept{return !orderPoints.empty();}
 void jumpOrdered(unsigned index)noexcept{orderedIndex=int(index);const auto& point=orderPoints[index];traceEngine->jumpFragmentPoint(point.cycle,point.states);sourcePosition=point.start*sampleRate+orderRemainder;}
 void retainOrderRemainder()noexcept{if(orderedIndex>=0)orderRemainder=sourcePosition-orderPoints[size_t(orderedIndex)].end*sampleRate;}
 bool nextOrdered()noexcept{retainOrderRemainder();const int i=orderSequence.next();if(i<0){orderedIndex=-1;return false;}jumpOrdered(unsigned(i));return true;}
 void restartOrder(bool carry=false)noexcept{if(carry)retainOrderRemainder();else orderRemainder=0.;orderedIndex=-1;orderSequence.begin(orderMode,unsigned(orderPoints.size()));nextOrdered();}
 void prepareOrder(const SidFragment& clip,const std::function<bool()>& cancelled){
  if(!traceEngine||clip.playbackOrder==FragmentOrder::forward||!clip.subslices)return;
  const auto clock=clip.trace->initial.clock;std::vector<std::uint64_t> cycles;
  for(const auto& r:clip.subslices->regions){const double a=std::max(r.start,clip.startSeconds),b=std::min(r.end,clip.endSeconds);if(b-a<.001-1.e-9)continue;
   OrderPoint point;point.start=a;point.end=b;point.cycle=std::uint64_t(std::llround(std::max(0.,a-clip.traceStart)*clock));point.states.resize(clip.chipCount());cycles.push_back(point.cycle);orderPoints.push_back(std::move(point));}
  if(orderPoints.empty())return;
  const auto traces=clip.traces();for(size_t c=0;c<traces.size();++c){auto states=fragmentOrderStates(*traces[c],cycles,cancelled);for(size_t i=0;i<states.size();++i)orderPoints[i].states[c]=states[i];}
  orderMode=clip.playbackOrder;customLoop=false;restartOrder();
 }
 std::uint64_t orderedRemaining()const noexcept{if(orderedIndex<0)return 0;const auto n=framesTo(orderPoints[size_t(orderedIndex)].end);return n?n:orderSequence.hasNext()?1:0;}

 static void copySound(SidFragment& to,const SidFragment& from)noexcept{
  to.mix=from.mix;to.noiseFixed=from.noiseFixed;to.keyFixed=from.keyFixed;to.keyAbsolute=from.keyAbsolute;to.fixedNote=from.fixedNote;to.modulation=from.modulation;to.envelopes=from.envelopes;to.transpose=from.transpose;to.fine=from.fine;to.originalKey=from.originalKey;to.referenceHostBpm=from.referenceHostBpm;
 }
 static bool equalSound(const SidFragment& a,const SidFragment& b)noexcept{
  return a.mix==b.mix&&a.noiseFixed==b.noiseFixed&&a.keyFixed==b.keyFixed&&a.keyAbsolute==b.keyAbsolute&&a.fixedNote==b.fixedNote&&a.modulation==b.modulation&&a.envelopes==b.envelopes&&a.transpose==b.transpose&&a.fine==b.fine&&a.originalKey==b.originalKey&&a.referenceHostBpm==b.referenceHostBpm;
 }
 void applySound(const SidFragment& clip)noexcept{
  const double pitch=std::exp2(((!midiPitchSet?0:midiNote-int(clip.originalKey))+clip.transpose+clip.fine/100.)/12.);
  const double rootPitch=std::exp2((clip.transpose+clip.fine/100.)/12.);
  if(traceEngine)traceEngine->applyMix(clip.mix,hostBpm,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch,clip.fixedFrequencies());else engine->applyMix(clip.mix,hostBpm,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch,clip.fixedFrequencies());
  configureEnvelopes(clip);configureModulation(clip);
 }
 void applyLocalAt()noexcept{
  copySound(localSound,baseSound);const double pos=positionSeconds();const auto& regions=localSlices->regions;
  const auto it=std::upper_bound(regions.begin(),regions.end(),pos,[](double p,const auto& r){return p<r.start;});
  double boundary=it==regions.end()?1.e30:it->start;bool ramp=false;
  if(it!=regions.begin()){
   const auto& r=*std::prev(it);if(pos<r.end){boundary=r.end;const double t=std::clamp((pos-r.start)/(r.end-r.start),0.,1.);
    for(const auto& lane:r.lanes){FragmentLaneSpec spec;if(!fragmentLaneSpec(lane.id,spec))continue;const bool smooth=!spec.discrete&&lane.curve!=0&&lane.start!=lane.end;ramp|=smooth;
     const auto v=smooth?fragmentSubsliceLaneValue(lane,t):lane.start;fragmentLaneAssign(localSound,lane.id,v);}
   }
  }
  applySound(localSound);
  localFrames=ramp?16:std::numeric_limits<int>::max();if(boundary<1.e29)localFrames=int(std::min<std::uint64_t>(std::uint64_t(localFrames),std::max<std::uint64_t>(1,framesTo(boundary))));
 }
 void updateModulationQuantum()noexcept {
  double maxHz=0.;for(unsigned c=0;c<modulationChips;++c)if(lfoUsed[c])maxHz=std::max(maxHz,lfoConfig[c].maxRate(modulationBpm));
  currentQuantum=std::clamp(int(std::min(double(modulationQuantum),sampleRate*.49/std::max(1.,maxHz))),1,modulationQuantum);
 }

 void applyModulation(unsigned chip,const SidFragmentModulation& m) noexcept {
  if(traceEngine)traceEngine->applyFragmentModulation(chip,m);else engine->applyFragmentModulation(chip,m);
 }
 void configureEnvelopes(const SidFragment& clip,bool restart=false)noexcept {
  for(unsigned c=0;c<modulationChips;++c){if(traceEngine)traceEngine->applyFragmentEnvelope(c,clip.envelopes[c],restart);else engine->applyFragmentEnvelope(c,clip.envelopes[c],restart);}
 }
 void configureModulation(const SidFragment& clip)noexcept {
  modulationBpm=hostBpm;
  bool any=false;
  for(unsigned c=0;c<modulationChips;++c){const bool active=clip.modulation[c].used();
   if(active&&!lfoUsed[c]){lfoState[c].trigger(clip.modulation[c]);modulationFrames=0;}
   if(!active&&lfoUsed[c])applyModulation(c,{});
   if(active){any=true;lfoConfig[c]=clip.modulation[c];applyModulation(c,lfoState[c].modulation(lfoConfig[c]));}
   lfoUsed[c]=active;
  }
  modulationActive=any;if(!any)modulationFrames=0;else updateModulationQuantum();
 }

 static std::uint64_t frameAt(double seconds,double rate,double speed){
  const double n=seconds*rate/speed;
  if(!std::isfinite(n)||n<0||n>double(std::numeric_limits<std::int64_t>::max()/2))throw std::invalid_argument("Invalid fragment position");
  return std::uint64_t(std::llround(n));
 }
public:
 PreparedSidFragment(const SidFragment& clip,double rate,int note=-1,std::function<bool()> cancelled={},std::uint32_t orderSeed=0x9e3779b9u){
  orderSequence.seed(orderSeed);
  if(!std::isfinite(clip.startSeconds)||!std::isfinite(clip.endSeconds)||clip.startSeconds<0||clip.endSeconds<=clip.startSeconds||!std::isfinite(clip.referenceHostBpm)||clip.referenceHostBpm<=0)throw std::invalid_argument("Invalid fragment interval or BPM");
  hostBpm=clip.referenceHostBpm;const double rootPitch=std::exp2((clip.transpose+clip.fine/100.)/12.);
  const double pitch=std::exp2(((note<0?0:note-int(clip.originalKey))+clip.transpose+clip.fine/100.)/12.);
  if(clip.trace){traceEngine=std::make_unique<SidTraceRender>(clip.traces(),rate,0,clip.mix,clip.referenceHostBpm,false,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch,clip.fixedFrequencies());capturedStart=clip.traceStart;}
  else{if(!clip.sid||clip.sid->empty())throw std::invalid_argument("Missing SID source");engine=std::make_unique<SidOfflineRender>(*clip.sid,rate,clip.subsong,clip.mix,clip.referenceHostBpm,false,pitch,false,clip.noiseFixed,clip.keyFixed,rootPitch,clip.fixedFrequencies());}
  const double speed=traceEngine?traceEngine->playbackRate():engine->playbackRate();
  const bool orderRequested=traceEngine&&clip.playbackOrder!=FragmentOrder::forward&&clip.subslices&&std::any_of(clip.subslices->regions.begin(),clip.subslices->regions.end(),[&](const auto& r){return std::min(r.end,clip.endSeconds)-std::max(r.start,clip.startSeconds)>=.001-1.e-9;});
  const auto start=frameAt(std::max(0.,clip.startSeconds-capturedStart),rate,speed),end=frameAt(clip.endSeconds-capturedStart,rate,speed);
  if(end<=start)throw std::invalid_argument("Fragment shorter than one sample");
  SidOfflineRender::AudioBlock discard{};
  for(std::uint64_t pos=0;!orderRequested&&pos<start;){if(cancelled&&cancelled())throw std::runtime_error("Cancelled");const int n=int(std::min<std::uint64_t>(start-pos,SidOfflineRender::blockSize));if(!(traceEngine?traceEngine->renderBuses(discard,n):engine->renderBuses(discard,n)))throw std::runtime_error("Cannot prepare SID fragment");pos+=n;}
  sampleRate=rate;midiNote=note;midiPitchSet=note>=0;sourcePosition=capturedStart*rate+start*speed;sourceEnd=clip.endSeconds*rate;preparedStart=clip.startSeconds;preparedPosition=sourcePosition;if(traceEngine){
   traceEngine->markLoopPoint();const auto loop=fragmentLoopBounds(clip.startSeconds,clip.endSeconds,clip.loopStart,clip.loopEnd);
   preparedLoopPosition=preparedPosition;preparedLoopEnd=loop[1]*rate;customLoop=clip.loopStart>=0.||clip.loopEnd>=0.;
   if(customLoop&&!orderRequested){const auto frames=traceEngine->framesUntil(loop[0]*rate-sourcePosition);for(std::uint64_t pos=0;pos<frames;){if(cancelled&&cancelled())throw std::runtime_error("Cancelled");const int n=int(std::min<std::uint64_t>(frames-pos,SidOfflineRender::blockSize));double advanced=0.;if(!traceEngine->renderBuses(discard,n,&advanced))throw std::runtime_error("Cannot prepare fragment loop");preparedLoopPosition+=advanced;pos+=n;}traceEngine->markSustainPoint();traceEngine->rewindLoopPoint();}
  }
  prepareOrder(clip,cancelled);modulationChips=std::min<unsigned>(clip.chipCount(),sidMaxChips);configureEnvelopes(clip);configureModulation(clip);if(clip.subslices&&clip.subslices->hasLanes())updateControls(clip);
 }
 std::uint64_t framesTo(double seconds)const noexcept {const double frames=seconds*sampleRate-sourcePosition;return traceEngine?traceEngine->framesUntil(frames):engine->framesUntil(frames);}
 void setLooping(bool enabled)noexcept{looping=enabled;}
 std::uint64_t remaining()const noexcept{if(ordered())return orderedRemaining();const double end=looping&&customLoop?std::min(sourceEnd,preparedLoopEnd):sourceEnd;return traceEngine?traceEngine->framesUntil(end-sourcePosition):engine->framesUntil(end-sourcePosition);}
 bool rewindSustain(const SidFragment& clip,double start,double end)noexcept{
  if(ordered()){if(std::abs(start-preparedStart)>1.e-6)return false;restartOrder(true);updateControls(clip);configureEnvelopes(clip,true);updateEnd(end);return true;}
  if(!customLoop)return rewindCapturedRange(clip,start,end);
  if(!traceEngine||std::abs(start-preparedStart)>1.e-6)return false;
  traceEngine->rewindSustainPoint();sourcePosition=preparedLoopPosition;localFrames=0;updateControls(clip);configureEnvelopes(localSlices?localSound:clip,true);updateEnd(end);return true;
 }
 double positionSeconds()const noexcept{return sourcePosition/sampleRate;}
 // Prepare an audition cursor off the audio thread, retaining the original
 // loop checkpoint. Source time is independent of host MIDI transposition.
 bool advanceTo(double seconds,const std::function<bool()>& cancelled={})noexcept{
  if(!std::isfinite(seconds))return false;
  if(ordered()){
   // Seek to the physical source slice, not an arbitrarily reordered timeline.
   auto it=std::find_if(orderPoints.begin(),orderPoints.end(),[&](const auto& x){return seconds>=x.start&&seconds<x.end;});
   if(it==orderPoints.end())return true;
   orderedIndex=-1;orderRemainder=0.;orderSequence.begin(orderMode,unsigned(orderPoints.size()));orderSequence.seek(unsigned(it-orderPoints.begin()));nextOrdered();
   SidOfflineRender::AudioBlock discard{};while(auto n=framesTo(seconds)){if(cancelled&&cancelled())return false;const int done=renderPlain(discard,int(std::min<std::uint64_t>(n,SidOfflineRender::blockSize)));if(done<=0)return false;}return true;
  }
  if(seconds<=positionSeconds())return true;
  SidOfflineRender::AudioBlock discard{};const double target=std::min(seconds*sampleRate,sourceEnd);
  while(remaining()>0){
   if(cancelled&&cancelled())return false;
   const auto n=traceEngine?traceEngine->framesUntil(target-sourcePosition):engine->framesUntil(target-sourcePosition);
   if(!n)return true;
   if(render(discard,int(std::min<std::uint64_t>(n,SidOfflineRender::blockSize)))<=0)return false;
  }return true;
 }
 // Update live controls on the existing C64 state. Timing stays in original
 // SID seconds, not output frames, even if Tempo/Varispeed changes mid-phrase.
 void setMidiPitch(double note) noexcept {midiNote=note;midiPitchSet=true;}
 void setModulationTempo(double bpm)noexcept {if(std::isfinite(bpm)&&bpm>0.&&bpm!=hostBpm){hostBpm=bpm;localFrames=0;modulationBpm=bpm;if(modulationActive)updateModulationQuantum();}}

 void updateControls(const SidFragment& clip)noexcept{
  if(!ordered()&&clip.subslices&&clip.subslices->hasLanes()){
   if(localSlices!=clip.subslices||!equalSound(baseSound,clip)){localSlices=clip.subslices;copySound(baseSound,clip);localFrames=0;}
   if(!localFrames)applyLocalAt();else applySound(localSound);
  }else{localSlices.reset();localFrames=0;applySound(clip);}
  updateEnd(clip.endSeconds);
 }
 // Only actual MIDI/preview starts retrigger. Internal fragment loops do not.
 void triggerModulation(const SidFragment& clip) noexcept {
  configureModulation(localSlices?localSound:clip);for(unsigned c=0;c<modulationChips;++c)if(lfoUsed[c]){lfoState[c].trigger(lfoConfig[c]);applyModulation(c,lfoState[c].modulation(lfoConfig[c]));}modulationFrames=0;
 }
 void updateEnd(double seconds)noexcept{
  const double n=seconds*sampleRate;
  if(!std::isfinite(n)||n<0||n>double(std::numeric_limits<std::int64_t>::max()/2))return;
  sourceEnd=n;
 }
 // Restart at the captured state with no C64, allocation or worker request.
 bool rewindCaptured(const SidFragment& clip)noexcept{return rewindCapturedRange(clip,clip.startSeconds,clip.endSeconds);}
 bool rewindCapturedRange(const SidFragment& clip,double start,double end)noexcept{
  if(!traceEngine||std::abs(start-preparedStart)>0.000001)return false;
  if(ordered()){traceEngine->rewindLoopPoint();restartOrder();}else{traceEngine->rewindLoopPoint();sourcePosition=preparedPosition;}localFrames=0;updateControls(clip);configureEnvelopes(localSlices?localSound:clip,true);updateEnd(end);return true;
 }
 // Returns actual frames generated. Any unused frames are zeroed.
 // All seven stereo buses are retained, following the captured routing.
 int renderPlain(SidOfflineRender::AudioBlock& out,int requested)noexcept{
  if(requested<0||requested>SidOfflineRender::blockSize)return -1;
  const int count=int(std::min<std::uint64_t>(ordered()?(orderedIndex<0?0:framesTo(orderPoints[size_t(orderedIndex)].end)):remaining(),requested));
  double advanced=0.;
  if(modulationActive){
   for(int offset=0;offset<count;){
    if(modulationFrames==0){for(unsigned c=0;c<modulationChips;++c)if(lfoUsed[c]){lfoState[c].advance(lfoConfig[c],modulationBpm,sampleRate,currentQuantum);applyModulation(c,lfoState[c].modulation(lfoConfig[c]));}modulationFrames=currentQuantum;}
    const int n=std::min(count-offset,modulationFrames);SidOfflineRender::AudioBlock sub{};double step=0.;
    if(!(traceEngine?traceEngine->renderBuses(sub,n,&step):engine->renderBuses(sub,n,&step))){sourceEnd=sourcePosition;for(auto& channel:out)channel.fill(0);return -1;}
    for(size_t c=0;c<out.size();++c)std::copy_n(sub[c].begin(),n,out[c].begin()+offset);
    offset+=n;modulationFrames-=n;advanced+=step;
   }
  }else if(count&&!(traceEngine?traceEngine->renderBuses(out,count,&advanced):engine->renderBuses(out,count,&advanced))){sourceEnd=sourcePosition;for(auto& channel:out)channel.fill(0);return -1;}
  for(auto& channel:out)std::fill(channel.begin()+count,channel.end(),0.f);
  sourcePosition+=advanced;return count;
 }
 int render(SidOfflineRender::AudioBlock& out,int requested)noexcept{
  if(ordered()){
   if(requested<0||requested>SidOfflineRender::blockSize)return -1;
   int offset=0;while(offset<requested&&orderedIndex>=0){
    if(!framesTo(orderPoints[size_t(orderedIndex)].end)){if(!nextOrdered())break;continue;}
    SidOfflineRender::AudioBlock sub{};const int n=renderPlain(sub,requested-offset);
    if(n<=0){for(auto& channel:out)channel.fill(0.f);return -1;}
    for(size_t c=0;c<out.size();++c)std::copy_n(sub[c].begin(),n,out[c].begin()+offset);offset+=n;
   }
   for(auto& channel:out)std::fill(channel.begin()+offset,channel.end(),0.f);return offset;
  }
  if(!localSlices)return renderPlain(out,requested);
  if(requested<0||requested>SidOfflineRender::blockSize)return -1;
  int offset=0;while(offset<requested&&remaining()>0){
   if(!localFrames)applyLocalAt();SidOfflineRender::AudioBlock sub{};
   const int n=renderPlain(sub,std::min(requested-offset,localFrames));if(n<0){for(auto& channel:out)channel.fill(0.f);return -1;}if(n==0)break;
   for(size_t c=0;c<out.size();++c)std::copy_n(sub[c].begin(),n,out[c].begin()+offset);
   offset+=n;localFrames-=n;
  }
  for(auto& channel:out)std::fill(channel.begin()+offset,channel.end(),0.f);return offset;
 }

};
}
