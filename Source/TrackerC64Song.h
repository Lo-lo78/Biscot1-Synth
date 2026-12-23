// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <optional>
#include <tuple>
#include "TrackerC64Program.h"
#include "TrackerC64CompilerInput.h"
#include "TrackerC64FrameCells.h"
#include <memory>
#include <iterator>
#include "TrackerSongPlayback.h"
#include "TrackerC64Catalog.h"
#include "TrackerSongAutomation.h"
#include "SidLfoCore.h"
#include "SidLfoLace.h"
#include "SidFragmentLfo.h"
#include "SidFragmentEnvelope.h"
namespace biscot::c64tracker {
inline std::vector<TrackerCell> defaultNativeStep(){return {{1,60},{2,.92},{2004,2},{2008,0},{2009,5},{2010,10},{2011,0}};}
inline TrackerPattern initialPattern(){TrackerPattern p(false);return p;}
inline TrackerPatternBank initialBank(){TrackerPatternBank b;b.patterns[0]=initialPattern();return b;}
inline void sanitize(TrackerPatternBank& b){
 for(auto& [slot,p]:b.patterns)for(auto& [step,row]:p.steps){
  for(auto& tab:row.tabs){tab.erase(std::remove_if(tab.begin(),tab.end(),[](auto& c){return !parameter(c.id);}),tab.end());for(auto& c:tab)c.value=clampValue(*parameter(c.id),c.value);}
  for(auto it=row.frames.begin();it!=row.frames.end();){
   auto& cells=it->second;std::array<bool,frameParams.size()+1> seen{};
   cells.erase(std::remove_if(cells.begin(),cells.end(),[&](auto& c){const auto* d=frameParameter(c.id);if(!d||!std::isfinite(c.value)||seen[size_t(c.id)])return true;seen[size_t(c.id)]=true;c.value=clampFrameValue(*d,c.value);return false;}),cells.end());
   if(it->first<0||it->first>=trackerMaxStepFrames||cells.empty())it=row.frames.erase(it);else ++it;
  }
 }
}
inline bool songParameterAllowed(int id){return (id>=1&&id<15)||(id>=21&&id<=24)||songCell(id);}
inline void sanitize(TrackerSongBank& b){for(auto& [slot,s]:b.songs)for(auto& lane:s.lanes)for(auto& [row,step]:lane)step.order.erase(std::remove_if(step.order.begin(),step.order.end(),[](int id){return !songParameterAllowed(id);}),step.order.end());}
// Source voice register snapshots at the target video-frame rate. The native
// SID has no PCM or independent analog state injection. Shared filter/volume
// are applied only by the chosen filter owner, not copied onto other voices.
struct NativeFragmentModulationConfig {
 SidFragmentLfoConfig lfo{};SidFragmentEnvelopeConfig filter{};float filterDepth=0;
 bool operator==(const NativeFragmentModulationConfig&)const noexcept=default;
};
struct NativeFragmentVoice {
 unsigned sourceOperator=0;
 double sourceClock=985248.;
 std::vector<std::array<uint8_t,25>> frames;
 // Defaults from Alt+S. The trace is sampled in source time; these rates
 // change scheduling, not the physical clock of the target C64.
 double originalBpm=120.,tempo=0.,varispeed=0.,sourceFrames=0.,previewFrames=0.;
 bool bpmSync=false;
 std::vector<std::pair<size_t,NativeFragmentModulationConfig>> modulation;
 void addModulation(size_t frame,const NativeFragmentModulationConfig& value){
  if(modulation.empty()){if(!value.lfo.used()&&(value.filter.mode==0||value.filterDepth==0))return;}
  else if(modulation.back().second==value)return;
  modulation.emplace_back(frame,value);
 }
 const NativeFragmentModulationConfig* modulationAt(size_t frame)const noexcept{
  const auto it=std::upper_bound(modulation.begin(),modulation.end(),frame,[](size_t n,const auto& entry){return n<entry.first;});
  return it==modulation.begin()?nullptr:&std::prev(it)->second;
 }
};
using NativeFragmentBank=std::map<int,NativeFragmentVoice>;
struct NativeFragmentEvent {double at=0,duration=0,speed=1.;double transpose=0;const NativeFragmentVoice* voice=nullptr;const TrackerSongStep* settings=nullptr;double pitchScale=1.,sourceStart=0.;};
inline double fragmentSetting(const TrackerSongStep& step,int id,double fallback){return step.contains(id)?step.values[id]:fallback;}
struct NativeFragmentRates {double timeline=1.,pitch=1.;};
inline NativeFragmentRates nativeFragmentRates(const NativeFragmentVoice& voice,const TrackerSongStep& step,double grid,double bpm,double trimmedFrames=0.){
 const double baseFrames=trimmedFrames>0?trimmedFrames:voice.sourceFrames>0?voice.sourceFrames:double(voice.frames.size());
 const double beats=fragmentSetting(step,fragmentBeats,0.);
 const double source=fragmentSetting(step,fragmentBpm,0.);
 const double original=source>0?std::clamp(source,20.,300.):std::max(1.,voice.originalBpm);
 const bool synced=fragmentSetting(step,fragmentSync,voice.bpmSync?1.:0.)>.5;
 const double tempo=1.+std::clamp(fragmentSetting(step,fragmentTempo,voice.tempo),-75.,100.)/100.;
 const double pitch=1.+std::clamp(fragmentSetting(step,fragmentVarispeed,voice.varispeed),-75.,100.)/100.;
 // Beats explicitly defines a clip length, including fractional video frames.
 // Do not clamp away an exact BPM match as the desktop tempo engine does.
 const double sync=beats>0?baseFrames/(4.*grid*beats):synced?bpm/original:1.;
 return {sync*tempo*pitch,pitch};
}
struct Event {double at=0,duration=0;const TrackerSongClip* clip=nullptr;int step=0;double transpose=0;double stopAt=1.e30;double end()const noexcept{return std::min(at+duration,stopAt);}};
struct LaneTimeline {std::vector<Event> events,polyEvents;std::vector<NativeFragmentEvent> fragments;std::vector<std::pair<double,const TrackerSongRowFx*>> fx;double end=0,polyEnd=0;std::vector<double> rowFrames;SongAutomationRows automationRows;std::vector<SongAutomationEvent> automation;std::vector<TrackerAutomatedParameter> rangeInitialAutomation;bool cutAtStart=false;};
inline LaneTimeline timeline(const TrackerPlayableSong& song,int lane,double grid,const TrackerSong* source=nullptr,const NativeFragmentBank* fragments=nullptr,double bpm=120.,double fixedEnd=0.,bool carryPastEnd=false){
 const bool fixed=fixedEnd>0.;
 LaneTimeline t;const auto k=size_t(lane);const auto& clips=song.clips[k];
 auto truncate=[&](double at){
  auto cut=[&](std::vector<Event>& seq){while(!seq.empty()&&seq.back().at>=at-1.e-8)seq.pop_back();if(!seq.empty())seq.back().stopAt=std::min(seq.back().stopAt,at);};
  cut(t.events);cut(t.polyEvents);
  while(!t.fragments.empty()&&t.fragments.back().at>=at-1.e-8)t.fragments.pop_back();
  if(!t.fragments.empty())t.fragments.back().duration=std::min(t.fragments.back().duration,at-t.fragments.back().at);
 };
 const bool dynamicTranspose=source&&continuousTranspose(*source,lane);
 if(source)t.automationRows=compileSongAutomation(*source,lane);
 const bool automated=std::any_of(t.automationRows.begin(),t.automationRows.end(),[](const auto& row){return !row.empty();});
 for(int cycle=0;cycle<song.repeats[k];++cycle){size_t ci=0;const double speed=cycle<int(song.laneSpeeds[k].size())?song.laneSpeeds[k][cycle]:1.;const double laneTranspose=cycle<int(song.laneTransposes[k].size())?song.laneTransposes[k][cycle]:0;const double cycleStart=fixed?cycle*song.lengths[k]*grid:std::max(t.end,t.polyEnd);
  t.end=cycleStart;
  double automationAnchor=cycleStart;int anchorRow=0;
  const size_t firstAutomation=t.automation.size();
  for(int row=0;row<song.lengths[k];++row){
   if(fixed)t.end=cycleStart+row*grid;
   if(cycle==0)t.rowFrames.push_back(t.end);
   if(automated){
    const auto* entry=source->findStep(lane,row);
    // Automation-only rows run on the independent Song grid anchored to the
    // most recent clip start. They can modulate a still-sounding long Pattern.
    if(entry&&(entry->contains(1)||entry->contains(24))){automationAnchor=t.end;anchorRow=row;}
    const double at=fixed?t.end:automationAnchor+(row-anchorRow)*grid/speed;
    if(!t.automation.empty()&&t.automation.size()>firstAutomation)t.automation.back().end=at;
    t.automation.push_back({at,at+(fixed?grid:grid/speed),row,&t.automationRows[row]});
    if(cycle==0&&(!entry||(!entry->contains(1)&&!entry->contains(24))))t.rowFrames.back()=at;
   }
   if(t.end>double(maxSongFrames-1))throw std::runtime_error("Song exceeds C64 frame capacity");
   if(auto it=song.fxRows[k].find(row);it!=song.fxRows[k].end())t.fx.emplace_back(automated?t.automation.back().at:t.end,&it->second);
   if(source){if(const auto* step=source->findStep(lane,row);step&&step->contains(24)&&step->values[24]>=0){
    const int id=int(step->values[24]);if(!fragments||!fragments->count(id))throw std::runtime_error("Missing SID Fragment voice");
    const auto& fragment=fragments->at(id);if(fragment.frames.empty())throw std::runtime_error("Empty SID Fragment voice");
    if(ci<clips.size()&&clips[ci].songRow==row)++ci;
    const double sourceLength=fragment.sourceFrames>0?fragment.sourceFrames:double(fragment.frames.size());
    const double rate=grid*bpm/15.;
    const double sourceStart=std::min(sourceLength,fragmentSetting(*step,fragmentStart,0.)*rate);
    const double end=fragmentSetting(*step,fragmentEnd,0.);
    const double sourceEnd=end>0?std::min(sourceLength,end*rate):sourceLength;
    if(sourceEnd<=sourceStart)throw std::runtime_error("Invalid Fragment Start / End");
    const auto rates=nativeFragmentRates(fragment,*step,grid,bpm,sourceEnd-sourceStart);
    const double fragmentSpeed=speed*std::clamp(step->values[2],.25,16.)*rates.timeline;
    double position=t.end+(fixed?grid:grid/speed)*std::clamp(step->values[22],0.,31.)/32.;
    if(fixed)truncate(position);else if(cycle==0)t.rowFrames.back()=position;
    const double fullDuration=(sourceEnd-sourceStart)/fragmentSpeed;
    const double duration=fragment.previewFrames>0?std::min(fullDuration,fragment.previewFrames):fullDuration;
    if(duration<1.)throw std::runtime_error("SID Fragment shorter than one engine frame");
    for(int repeat=0;repeat<std::clamp(int(step->values[4]),1,16);++repeat){if(fixed&&!carryPastEnd&&position>=fixedEnd-1.e-8)break;if(position+duration>maxSongFrames-1)throw std::runtime_error("SID Fragment exceeds C64 frame capacity");t.fragments.push_back({position,duration,fragmentSpeed,laneTranspose+(dynamicTranspose?0:std::clamp(step->values[3],-96.,96.)),&fragment,step,rates.pitch,sourceStart});position+=duration;}
    if(!fixed)t.end=position;continue;
   }}
   if(ci>=clips.size()||clips[ci].songRow!=row){t.end+=grid/speed;continue;}
   const auto& c=clips[ci++];const auto& p=*c.pattern;
   // A purely polyphonic clip is a logical overlay, located at its Song
   // row on the lane grid, even if a longer normal clip is already playing.
   const bool overlay=std::all_of(p.rows.begin()+c.patternStart,p.rows.begin()+c.patternStart+c.playLength,[](const TrackerPlayableRow& r){return r.poly;});
   double position=fixed?t.end+grid*c.startOffset/32.:(overlay?cycleStart+row*grid/speed:t.end)+grid/speed*c.startOffset/32.;
   if(fixed)truncate(position);else if(cycle==0)t.rowFrames.back()=position;
   auto& events=overlay?t.polyEvents:t.events;
   for(int entry=0;entry<c.repeat;++entry)for(int repeat=0;repeat<p.repeat;++repeat){
    const double ps=repeat<int(p.repeatSpeeds.size())?p.repeatSpeeds[repeat]:1.;const double tr=repeat<int(p.repeatTransposes.size())?p.repeatTransposes[repeat]:0;
    const double d=grid/(speed*c.speed*ps);
    if(d<1.)throw std::runtime_error("Pattern step faster than one engine frame; reduce speed");
    for(int step=0;step<c.playLength;++step){if(fixed&&!carryPastEnd&&position>=fixedEnd-1.e-8)break;if(position>double(maxSongFrames-1)||events.size()>=maxSongFrames)throw std::runtime_error("Song exceeds C64 frame capacity");events.push_back({position,d,&c,c.patternStart+step,laneTranspose+(dynamicTranspose?0:c.transpose)+tr});position+=d;}
   }
   if(!fixed){if(overlay){t.polyEnd=std::max(t.polyEnd,position);t.end+=grid/speed;}else t.end=position;}
  }
 }
 if(fixed){if(!carryPastEnd)truncate(fixedEnd);t.end=fixedEnd;t.polyEnd=0.;}
 std::stable_sort(t.polyEvents.begin(),t.polyEvents.end(),[](const Event& a,const Event& b){return a.at<b.at;});
 return t;
}
// Video-frame software envelopes for modulation only (hardware amp ADSR stays intact).
struct ModEnvelope {
 double level=0.;bool oldGate=false;int stage=0;
 double tick(bool gate,bool retrigger,double a,double d,double sustain,double r,double rate){
  if(gate&&(!oldGate||retrigger)){stage=1;if(retrigger)level=0.;}else if(!gate&&oldGate)stage=3;
  oldGate=gate;
  if(stage==1){level=a<=0?1.:std::min(1.,level+1./(a*rate));if(level>=1.)stage=2;}
  else if(stage==2){level=d<=0?sustain:std::max(sustain,level-(1.-sustain)/(d*rate));}
  else if(stage==3){level=r<=0?0.:std::max(0.,level-1./(r*rate));if(level<=0.)stage=0;}
  return level;
 }
};
// The pre-roll is placed on the actual winning voice timeline, not on the
// individual backing Pattern. Consecutive tied gates never schedule a restart.
struct Restart {unsigned tick,reg,lead,mode;uint8_t ad,sr;};
inline void applyRestarts(std::vector<Frame>& frames,const std::vector<Restart>& restarts,const std::array<std::vector<unsigned>,6>& onsets={}){
 if(restarts.empty())return;
 unsigned pre=0;for(auto r:restarts)if(r.lead>r.tick)pre=std::max(pre,r.lead-r.tick);
 std::vector<Frame> out(frames.size()+pre);std::array<uint8_t,64> desired{},actual{};
 std::array<std::vector<Restart>,6> byVoice;
 for(auto r:restarts){r.tick+=pre;byVoice[(r.reg/32)*3+(r.reg%32)/7].push_back(r);}
 std::array<size_t,6> next{},nextOnset{};
 std::array<const Restart*,6> lastPreparation{};
 for(unsigned t=0;t<out.size();++t){
  auto& dst=out[t];const Frame empty;const auto& src=t<pre?empty:frames[t-pre];
  std::array<const Restart*,6> preparing{};std::array<bool,6> ending{};
  for(unsigned i=0;i<6;++i){auto& list=byVoice[i];auto& n=next[i];while(n<list.size()&&list[n].tick<t)++n;
   const auto& starts=onsets[i];auto& start=nextOnset[i];while(start<starts.size()&&starts[start]+pre<t)++start;
   const bool protectedOnset=start<starts.size()&&starts[start]+pre==t;
   // Future HR preparations must never erase the start of a different
   // event. Shorten the pre-roll if the two triggers are too close.
   if(n<list.size()){const auto& r=list[n];if(t==r.tick)ending[i]=true;else if(!protectedOnset&&t+r.lead>=r.tick&&(n==0||t>list[n-1].tick))preparing[i]=&r;}}
  auto write=[&](unsigned reg,uint8_t v){dst.push_back({uint8_t(reg),v});actual[reg]=v;};
  for(auto w:src){desired[w.reg]=w.value;const unsigned chip=w.reg/32,local=w.reg%32,op=local/7,part=local%7;
   if(op<3&&part>=4&&(preparing[chip*3+op]||ending[chip*3+op]))continue;
   write(w.reg,w.value);
  }
  for(unsigned i=0;i<6;++i){const unsigned o=(i/3)*32+(i%3)*7;
   if(auto r=preparing[i]){const auto ctrl=uint8_t(r->mode>=4?(r->mode==5?9:1):((desired[o+4]&0xfe)|(r->mode==3?8:0)));
    // Load the short release before the falling Gate edge. Otherwise the
    // SID can enter release at the old rate, then miss the new comparator.
    // Explicit first-frame writes also protect jumps from other Songs.
    if(r->mode>=2){if(t==0||actual[o+5]!=r->ad)write(o+5,r->ad);if(t==0||actual[o+6]!=r->sr)write(o+6,r->sr);}
    // Entering waveform-gated playback from a held tone needs a real
    // rising edge. Changing TEST/wave bits while Gate stays 1 cannot
    // recharge an envelope already decaying or holding at zero.
    if(r->mode>=4&&lastPreparation[i]!=r&&(actual[o+4]&1))write(o+4,uint8_t(ctrl&0xfe));
    if(t==0||actual[o+4]!=ctrl)write(o+4,ctrl);
   }else if(ending[i]){
    const auto& r=byVoice[i][next[i]];
    if(r.mode<=3&&(actual[o+4]&1)&&(desired[o+4]&1))write(o+4,actual[o+4]&0xfe);
    if(r.mode==2||r.mode==3){
     // SID briefly selects the DECAY rate during the Gate-on pipeline.
     // Make both nibbles equal to the intended Attack until that transition
     // has completed; otherwise the 15-bit comparator can miss a match and
     // delay even Attack 0 by ~33 ms. The 6510 register loop separates these
     // writes by many cycles, but restores musical Decay in the same frame.
     const uint8_t ad=desired[o+5],attack=ad>>4,transitionAD=uint8_t(attack*17);
     write(o+5,transitionAD);write(o+4,desired[o+4]);
     if(transitionAD!=ad)write(o+5,ad);
     // Restore SR after Gate, not while the envelope still uses Release.
     write(o+6,desired[o+6]);
    }else {
     // If the lead was entirely protected (dense events), still send
     // a new Gate edge rather than silently retaining the old envelope.
     if(r.mode>=4&&lastPreparation[i]!=&r&&(actual[o+4]&1))write(o+4,actual[o+4]&0xfe);
     for(unsigned part:{5u,6u,4u})if(actual[o+part]!=desired[o+part])write(o+part,desired[o+part]);
    }
   }
   lastPreparation[i]=preparing[i];
  }
 }
 frames=std::move(out);
}
struct Voice {
 ModEnvelope modEnv;
 std::array<double,trackerSynthSlots> v{};
 double gateEnd=-1.,age=0.,pitch=60.;double note=-1;bool gate=false;
 unsigned releaseUntil=0;bool wasGated=false;
 double lastTrigger=-1.,framePitchValue=0.;bool framePitchActive=false,frameAbsolute=false;
 bool frameFilterClaim=false,frameGateExplicit=false;
 std::array<bool,trackerSynthSlots> frameOverrides{};
 const Event* current=nullptr;size_t next=0,nextFx=0;bool pitchReady=false;
 static const std::array<double,trackerSynthSlots>& instrumentDefaults(){
  static const auto defaults=[] {std::array<double,trackerSynthSlots> x{};for(const auto& d:catalog())if(d.synthIndex>0)x[size_t(d.synthIndex)]=d.initial;
   x[22]=2;x[31]=2048;x[37]=5;x[40]=10;x[108]=1200;x[7]=15;x[114]=x[115]=x[116]=-1;for(int id=370;id<=375;++id)x[id]=-1;return x;}();
  return defaults;
 }
 Voice():v(instrumentDefaults()){}
};
// An overlay has its own Gate, pitch and age. The underlying lane keeps
// advancing even while its register output is masked by a chord.
struct PolyOverlay {
 ModEnvelope modEnv;
 const Event* event=nullptr; double note=-1; double gateEnd=-1.,age=0.,pitch=60.;
 bool gate=false,pitchReady=false,retrigger=false;
 unsigned releaseUntil=0;
 void update(const Event* e,const TrackerPolyVoice* cell,const Voice& underlying,unsigned tick){
  retrigger=false;
  if(!e||!cell||!cell->claims()){gate=false;
   if(event&&tick<releaseUntil&&!underlying.gate&&tick>=underlying.releaseUntil)return;
   event=nullptr;modEnv=ModEnvelope{};return;}
  if(event!=e){
   const bool contiguous=event&&std::abs(event->at+event->duration-e->at)<1e-7;
   const bool held=contiguous&&gate&&gateEnd+1e-7>=e->at;
   const double old=note;
   if(cell->note>=0)note=std::clamp(cell->note+e->transpose,0.,127.);
   else if(!held)note=underlying.note;
   const bool newGate=cell->gate>0&&note>=0;
   retrigger=newGate&&(!held||(old!=note&&!e->clip->legato));
   if(retrigger)age=0.;
   gate=newGate;gateEnd=e->at+e->duration*cell->gate;event=e;
  }
  if(double(tick)+1e-8>=gateEnd)gate=false;
 }
};
// A fixed-grid arrangement is resolved on one musical clock, including the
// boundaries between repeated Patterns. The cached source blocks own all
// pointers used by the merged lane events until the render is finished.
struct FixedOccurrence {int slot;std::array<const TrackerSong*,2> source;unsigned repeat;double transpose=0;unsigned speedQuarter=4;int orderRow=-1;SongOrderEntry mix{};};
struct FixedArrangement {std::vector<FixedOccurrence> order;int loop=-1;};
struct FixedBlock {
 std::array<TrackerPlayableSong,2> songs;
 std::array<TrackerSong,2> editedSources;
 std::array<LaneTimeline,6> lanes;
 std::array<std::pair<int,int>,6> operatorRanges{};
 unsigned windowMask=0;
 int rangeFirst=0,steps=1;
 double duration=0;
};
inline void appendFixedLane(LaneTimeline& dst,const LaneTimeline& src,double offset){
 double first=src.cutAtStart?offset:1.e30;
 if(!src.events.empty())first=std::min(first,src.events.front().at+offset);
 if(!src.polyEvents.empty())first=std::min(first,src.polyEvents.front().at+offset);
 if(!src.fragments.empty())first=std::min(first,src.fragments.front().at+offset);
 auto appendEvents=[&](auto& to,const auto& from){
  while(!to.empty()&&to.back().at>=first-1.e-8)to.pop_back();
  if(!to.empty())to.back().stopAt=std::min(to.back().stopAt,first);
  for(auto e:from){e.at+=offset;e.stopAt+=offset;to.push_back(e);}
 };
 if(first<1.e29){
  appendEvents(dst.events,src.events);appendEvents(dst.polyEvents,src.polyEvents);
  while(!dst.fragments.empty()&&dst.fragments.back().at>=first-1.e-8)dst.fragments.pop_back();
  if(!dst.fragments.empty())dst.fragments.back().duration=std::min(dst.fragments.back().duration,first-dst.fragments.back().at);
  for(auto f:src.fragments){f.at+=offset;dst.fragments.push_back(f);}
 }
 for(auto fx:src.fx){fx.first+=offset;dst.fx.push_back(fx);}
 // Pattern automation is local; persistent F1 voice/LFO state is not reset.
 // Explicit row-0 marker also clears effects from the preceding Pattern if
 // this Pattern has an empty automation lane.
 if(src.automation.empty())dst.automation.push_back({offset,offset+src.end,0,nullptr});
 else{
  for(auto a:src.automation){a.at+=offset;a.end+=offset;dst.automation.push_back(a);}
 }
 if(dst.rowFrames.empty())dst.rowFrames=src.rowFrames;
}
inline void limitFixedLane(LaneTimeline& t,double end){
 auto cut=[&](auto& events){while(!events.empty()&&events.back().at>=end-1.e-8)events.pop_back();if(!events.empty())events.back().stopAt=std::min(events.back().stopAt,end);};
 cut(t.events);cut(t.polyEvents);
 while(!t.fragments.empty()&&t.fragments.back().at>=end-1.e-8)t.fragments.pop_back();
 if(!t.fragments.empty())t.fragments.back().duration=std::min(t.fragments.back().duration,end-t.fragments.back().at);
 t.end=end;t.polyEnd=0.;
}
// Crop the repeated F2 grid; source rows and their automation remain intact.
// A trigger before Start is not re-triggered. Explicit automation is seeded
// from that position, and gating from events in the crop ends at End.
inline void cropFixedLane(LaneTimeline& t,double begin,double end){
 limitFixedLane(t,end);
 auto shift=[&](auto& events){events.erase(std::remove_if(events.begin(),events.end(),[&](const auto& e){return e.at<begin-1.e-8;}),events.end());for(auto& e:events){e.at-=begin;e.stopAt-=begin;}};
 shift(t.events);shift(t.polyEvents);
 t.fragments.erase(std::remove_if(t.fragments.begin(),t.fragments.end(),[&](const auto& e){return e.at<begin-1.e-8;}),t.fragments.end());
 for(auto& e:t.fragments)e.at-=begin;
 t.fx.erase(std::remove_if(t.fx.begin(),t.fx.end(),[&](const auto& x){return x.first>=end-1.e-8;}),t.fx.end());
 for(auto& x:t.fx)x.first=std::max(0.,x.first-begin);
 if(!t.automation.empty()){
  SongAutomationState initial;initial.advance(t.automation,begin);
  std::optional<SongAutomationEvent> seed;
  if(initial.current){
   for(const auto& [id,point]:initial.active)t.rangeInitialAutomation.push_back(point);
   seed=*initial.current;seed->at=0.;seed->end=std::clamp(seed->end-begin,0.,end-begin);seed->points=&t.rangeInitialAutomation;
  }
  t.automation.erase(std::remove_if(t.automation.begin(),t.automation.end(),[&](const auto& a){return a.at<=begin+1.e-8||a.at>=end-1.e-8;}),t.automation.end());
  for(auto& a:t.automation){a.at-=begin;a.end=std::min(end,a.end)-begin;}
  if(seed)t.automation.insert(t.automation.begin(),*seed);
  t.automation.insert(t.automation.begin(),{0.,0.,0,nullptr});
 }
 t.rowFrames.erase(std::remove_if(t.rowFrames.begin(),t.rowFrames.end(),[&](double x){return x<begin-1.e-8||x>=end-1.e-8;}),t.rowFrames.end());
 for(auto& x:t.rowFrames)x-=begin;
 t.end=end-begin;
}
// Operator cropping keeps the shared Pattern clock and preserves pointers to
// owned automation rows. Explicit silence never slides the remaining triggers.
inline void placeFixedLaneWindow(LaneTimeline& t,double displacement,double duration){
 for(auto& e:t.events){e.at+=displacement;e.stopAt+=displacement;}
 for(auto& e:t.polyEvents){e.at+=displacement;e.stopAt+=displacement;}
 for(auto& f:t.fragments)f.at+=displacement;
 for(auto& f:t.fx)f.first+=displacement;
 for(auto& a:t.automation){a.at+=displacement;a.end+=displacement;}
 for(auto& r:t.rowFrames)r+=displacement;
 if(displacement>0.)t.automation.insert(t.automation.begin(),{0.,displacement,0,nullptr});
 t.end=duration;t.cutAtStart=true;
}
static_assert(orderTableSlots==TrackerPatternBank::maxPatterns);
inline std::vector<int> orderUsedTables(const TrackerSong* source,unsigned chip){
 std::set<int> ids;if(source)for(unsigned op=0;op<3;++op)for(const auto& [row,step]:source->lanes[op])
  if(row>=0&&row<source->laneLengths[op]&&step.contains(1)&&step.values[1]>=0&&step.values[1]<orderTableSlots)ids.insert(orderTableGroup(chip,int(step.values[1])));
 return {ids.begin(),ids.end()};
}
inline void applyOrderTableRules(TrackerSong& source,const TrackerPatternBank& bank,unsigned chip,const SongOrderEntry& mix){
 for(unsigned op=0;op<3;++op)for(auto& [row,step]:source.lanes[op]){
  if(!step.contains(1)||step.values[1]<0||step.values[1]>=orderTableSlots)continue;
  const int original=int(step.values[1]);auto it=mix.tableRules.find(orderTableGroup(chip,original));if(it==mix.tableRules.end())continue;
  const auto rule=it->second;
  if(!rule.enabled){step.erase(1);continue;}
  if(rule.replacement<0||rule.replacement==original)continue;
  const auto* target=bank.find(rule.replacement);if(!target)continue; // deleted replacement: original
  const auto* old=bank.find(original);const int first=std::clamp(int(step.values[5]),0,target->length-1);
  const bool full=old&&step.values[5]==0&&step.values[6]>=old->length;
  step.values[1]=rule.replacement;step.values[5]=first;
  step.values[6]=full?target->length:std::clamp(int(step.values[6]),1,target->length-first);
 }
}
struct OrderCurvePlan {
 struct Span {int start,end,shape;double before;};
 std::vector<Span> spans;
 double total=0.;
 double progress(double position)const{
  if(total<=0.)return 0.;
  const auto it=std::upper_bound(spans.begin(),spans.end(),position,[](double p,const Span& span){return p<span.end;});
  if(it==spans.end())return 1.;
  const int n=it->end-it->start;
  return (it->before+n*trackerCurveProgress(std::clamp((position-it->start)/n,0.,1.),it->shape))/total;
 }
};
inline OrderCurvePlan makeOrderCurvePlan(const SongOrderEntry& e,int field,int steps){
 OrderCurvePlan plan;int end=-1;
 std::unordered_map<int,size_t> positions;for(size_t i=0;i<e.groups.size();++i)positions.emplace(e.groups[i],i);
 const auto target=positions.find(field);if(target==positions.end())return plan;
 for(unsigned i=0;i<=e.extraCurves.size();++i){
  const auto& w=e.curveRange(i);const int a=std::max(w.start,end+1);
  if(w.end==-2||a>=steps)break;
  end=w.end<0?steps-1:std::clamp(w.end,a,steps-1);
  const auto group=positions.find(orderCurveGroup(i));const int shape=e.curveShape(i);
  if(!shape||group==positions.end()||group->second>=target->second)continue;
  plan.spans.push_back({a,end+1,shape,plan.total});plan.total+=end-a+1;
 }
 return plan;
}
inline double orderCurveProgress(const SongOrderEntry& e,int field,double position,int steps){
 return makeOrderCurvePlan(e,field,steps).progress(position);
}
inline int orderPatternSteps(const std::array<const TrackerSong*,2>& sources,unsigned chips)noexcept{
 int steps=1;for(unsigned c=0;c<chips;++c)if(sources[c])for(unsigned op=0;op<3;++op)
  steps=std::max(steps,std::clamp(sources[c]->laneLengths[op],1,4096)*std::clamp(sources[c]->laneRepeats[op],1,1000));
 return steps;
}

inline Program compileSong(const Config& cfg,const std::array<const TrackerPatternBank*,2>& banks,const std::array<const TrackerSong*,2>& source,const NativeFragmentBank* fragments=nullptr,std::vector<Frame>* rendered=nullptr,bool terminalTail=true,unsigned* musicalFrames=nullptr,std::vector<Frame>* preparation=nullptr,const DeepCompileOptions* deep=nullptr,NativeMusicHints* arrangementMusic=nullptr,NativeResolvedInput* resolved=nullptr,const NativeResolutionObserver* observer=nullptr,int songSlot=-1,const FixedArrangement* arrangement=nullptr){
 if(rendered&&resolved)throw std::invalid_argument("Conflicting C64 resolution outputs");
 NativeMusicHints localMusic;auto* music=(resolved||arrangementMusic||(deep&&deep->verify))?&localMusic:nullptr;
 if(!std::isfinite(cfg.bpm)||cfg.bpm<20||cfg.bpm>400)throw std::invalid_argument("BPM must be 20 to 400");
 const unsigned chips=cfg.dual?2:1;const double rate=cfg.frameRate(),grid=cfg.stepFrames();
 std::array<TrackerPlayableSong,2> song;
 std::array<LaneTimeline,6> lanes;std::array<Voice,6> voices;
 std::array<std::array<std::array<PolyOverlay,3>,3>,2> overlays{};
 std::array<size_t,6> nextPoly{},nextFragment{};std::array<const NativeFragmentEvent*,6> previousFragment{};
 std::array<SidFragmentLfoState,6> fragmentLfos{};std::array<SidFragmentEnvelopeState,6> fragmentFilterEnvs{};
 std::array<std::vector<const Event*>,6> activePoly;
 std::array<int,6> previousSource{-1,-1,-1,-1,-1,-1};
 std::array<double,6> previousNote{-1,-1,-1,-1,-1,-1};
 double length=0;
 auto createSong=[&](unsigned c,const TrackerSong* src){
  if(!src||!banks[c])throw std::invalid_argument("Missing Song or Pattern bank");
  if(!arrangement&&!rendered&&(src->songEnd>=0||src->chainLoop||src->songRepeat!=1))throw std::invalid_argument("Use native arrangement compiler for Song End / Repeat");
  auto compiled=compileTrackerSong(*src,0,*banks[c]);
  // Native hardware ownership: routing alone is not a filter-control claim;
  // OP pitch/PWM depths are destinations, not shared LFO generator controls.
  // Bits 5..7 independently claim cutoff depths, bit 4 is routing fallback.
  for(auto& lane:compiled.clips)for(auto& clip:lane){clip.resourceFlags=0;
   for(const auto& row:clip.pattern->rows){
    for(const auto& a:row.automation){
    const int id=a.synthIndex;const int resource=trackerSongSharedResource(id);
    if(id>=114&&id<=116)clip.resourceFlags|=16;
    else if(id>=108&&id<=121)clip.resourceFlags|=1;
    else if(id==7||id==376||id==377)clip.resourceFlags|=256;
    else if(resource>0&&resource<=3){const int l=resource-1;
     if(id==132+23*l)clip.resourceFlags|=32<<l;
     else clip.resourceFlags|=2<<l;
    }
   }}
  }
  return compiled;
 };
 std::map<std::tuple<int,double,unsigned,int,int,std::vector<int>>,FixedBlock> cache;
 struct Occurrence {double at;int slot;const FixedBlock* block;int orderRow;const SongOrderEntry* mix;const SongOrderEntry* nextMix;double mixStart,mixEnd;};
 std::vector<Occurrence> occurrences;
 int loopOccurrence=-1;bool continuousLoop=arrangement&&arrangement->loop>=0;
 if(arrangement){
  for(size_t orderIndex=0;orderIndex<arrangement->order.size();++orderIndex){
   const auto& entry=arrangement->order[orderIndex];
   const int fullSteps=orderPatternSteps(entry.source,chips);const auto [rangeFirst,rangeLast]=entry.mix.range(fullSteps);
   auto [it,inserted]=cache.try_emplace(std::make_tuple(entry.slot,entry.transpose,entry.speedQuarter,rangeFirst,rangeLast,entry.mix.variantKey()));
   auto& b=it->second;
   if(inserted){
    const double speed=entry.speedQuarter/4., localGrid=grid/speed;
    auto effective=entry.source;
    for(unsigned c=0;c<chips;++c){
     if(entry.mix.hasTableOverrides()&&effective[c]){b.editedSources[c]=*effective[c];applyOrderTableRules(b.editedSources[c],*banks[c],c,entry.mix);effective[c]=&b.editedSources[c];}
     b.songs[c]=createSong(c,effective[c]);for(unsigned op=0;op<3;++op)b.duration=std::max(b.duration,localGrid*b.songs[c].lengths[op]*b.songs[c].repeats[op]);
    }
    b.rangeFirst=rangeFirst;b.steps=rangeLast-rangeFirst+1;
    if(b.duration>=maxSongFrames-1)throw std::runtime_error("Pattern exceeds C64 frame capacity");
    for(unsigned c=0;c<chips;++c)for(unsigned op=0;op<3;++op){
     auto& lane=b.lanes[c*3+op];lane=timeline(b.songs[c],op,localGrid,effective[c],fragments,cfg.bpm*speed,b.duration,true);
     for(auto& e:lane.events)e.transpose+=entry.transpose;
     for(auto& e:lane.polyEvents)e.transpose+=entry.transpose;
     for(auto& e:lane.fragments)e.transpose+=entry.transpose;
     const unsigned voice=c*3+op;const auto window=entry.mix.operatorWindows[voice];
     if(window.active()){
      const auto [a,z]=window.range(b.songs[c].lengths[op]*b.songs[c].repeats[op]);
      const int begin=std::max(rangeFirst,a),end=std::min(rangeLast,z);
      b.windowMask|=1u<<voice;b.operatorRanges[voice]={begin,end};
      if(end<begin){lane=LaneTimeline{};lane.end=b.steps*localGrid;lane.cutAtStart=true;}
      else {cropFixedLane(lane,begin*localGrid,(end+1)*localGrid);placeFixedLaneWindow(lane,(begin-rangeFirst)*localGrid,b.steps*localGrid);}
     }else if(rangeFirst!=0||rangeLast!=fullSteps-1)cropFixedLane(lane,rangeFirst*localGrid,(rangeLast+1)*localGrid);
    }
    if(rangeFirst!=0||rangeLast!=fullSteps-1)b.duration=(rangeLast-rangeFirst+1)*localGrid;
   }
   if(int(orderIndex)==arrangement->loop)loopOccurrence=int(occurrences.size());
   const double mixStart=length,mixEnd=length+b.duration*entry.repeat;
   const auto* nextMix=orderIndex+1<arrangement->order.size()?&arrangement->order[orderIndex+1].mix:arrangement->loop>=0?&arrangement->order[size_t(arrangement->loop)].mix:&entry.mix;
   for(unsigned rep=0;rep<entry.repeat;++rep){
    if(length+b.duration>=250000.)throw std::runtime_error("Continuous C64 arrangement exceeds 250000 frame capacity");
    occurrences.push_back({length,entry.slot,&b,entry.orderRow,&entry.mix,nextMix,mixStart,mixEnd});
    for(unsigned i=0;i<chips*3;++i)appendFixedLane(lanes[i],b.lanes[i],length);
    length+=b.duration;
   }
  }
  if(occurrences.empty())throw std::runtime_error("Empty C64 order");
  for(unsigned i=0;i<chips*3;++i)limitFixedLane(lanes[i],length);
  song=occurrences.front().block->songs;
 }else{
  for(unsigned c=0;c<chips;++c)song[c]=createSong(c,source[c]);
  double fixedEnd=0.;
  if(cfg.fixedPatternGrid){for(unsigned c=0;c<chips;++c)for(unsigned op=0;op<3;++op)
   fixedEnd=std::max(fixedEnd,grid*song[c].lengths[op]*song[c].repeats[op]);
   if(fixedEnd>=maxSongFrames-1)throw std::runtime_error("Pattern exceeds C64 frame capacity");}
  for(unsigned c=0;c<chips;++c)for(int op=0;op<3;++op){auto& t=lanes[c*3+op];t=timeline(song[c],op,grid,source[c],fragments,cfg.bpm,fixedEnd);length=std::max({length,t.end,t.polyEnd});}
 }
 const unsigned count=std::max(1u,unsigned(std::ceil(length-1.e-8)))+1;
 if(count>(arrangement?250001u:maxSongFrames))throw std::runtime_error("Song exceeds C64 frame capacity");
 std::vector<Frame> frames(count);std::array<uint8_t,64> previous{};
 unsigned renderCount=count;bool tailWrites=false;
 std::array<unsigned,6> outputReleaseUntil{};std::array<bool,6> outputWasGated{};
 auto releaseFrames=[&](double value){return unsigned(std::ceil((releaseTimes[quantize(value,15)]*1000000./cfg.clock()+.05)*rate));};
 std::vector<Restart> restarts;std::array<std::vector<unsigned>,6> onsets;std::array<unsigned,6> previousMode{};std::array<std::array<ModEnvelope,3>,2> filterEnvs{};std::array<double,6> arpPitches{};std::array<bool,6> arpReady{};
 std::array<std::array<SidLfoCore,3>,2> lfos{};
 std::array<int,2> filterOwner{},filterMask{};std::array<std::array<int,3>,2> lfoOwners{};
 std::array<std::array<bool,3>,2> songOwnsLfo{};
 std::array<SongAutomationState,6> songAutomation{};
 std::array<int,2> lastFilterOwner{};std::array<std::array<int,3>,2> lastLfoOwner{};
 for(unsigned c=0;c<chips;++c){filterOwner[c]=song[c].filterOwner;filterMask[c]=song[c].filterMask;lfoOwners[c]=song[c].lfoOwners;lastFilterOwner[c]=filterOwner[c];lastLfoOwner[c]=lfoOwners[c];}
 for(auto& c:lfos)for(int l=0;l<3;++l)c[l].reset(l);
 size_t occurrenceIndex=0;
 const SongOrderEntry* curvePlanEntry=nullptr;std::array<OrderCurvePlan,2> curvePlans;
 for(unsigned tick=0;tick<renderCount;++tick){
  if(deep&&tick%128==0)deep->update(5+unsigned(10ull*tick/std::max(1u,renderCount)));
  if(arrangement){
   while(occurrenceIndex+1<occurrences.size()&&occurrences[occurrenceIndex+1].at<=tick+1.e-8){
    const auto& old=occurrences[occurrenceIndex++].block->songs;const auto& next=occurrences[occurrenceIndex].block->songs;
    for(unsigned c=0;c<chips;++c){
     if(old[c].filterOwner!=next[c].filterOwner){filterOwner[c]=next[c].filterOwner;}
     if(old[c].filterMask!=next[c].filterMask){filterMask[c]=next[c].filterMask;}
     for(unsigned l=0;l<3;++l)if(old[c].lfoOwners[l]!=next[c].lfoOwners[l]){lfoOwners[c][l]=next[c].lfoOwners[l];songOwnsLfo[c][l]=false;}
    }
   }
   songSlot=occurrences[occurrenceIndex].slot;
  }
  // F3 mix controls use the same musical curve as F1/F2, once
  // across all repeats of an order row. No additional engine ticks.
  std::array<double,3> songPitch{};double songCutoff=0.,songMaster=15.;unsigned songMute=0;
  if(arrangement){
   const auto& occ=occurrences[occurrenceIndex];const auto& a=*occ.mix;const auto& b=*occ.nextMix;
   const double localGrid=occ.block->duration/occ.block->steps;
   const int steps=occ.block->steps*int(a.repeat);
   const double position=(tick-occ.mixStart)/localGrid;
   if(curvePlanEntry!=&a){curvePlanEntry=&a;if(a.curveWindow.active()||!a.extraCurves.empty()){curvePlans[0]=makeOrderCurvePlan(a,orderCutoff,steps);curvePlans[1]=makeOrderCurvePlan(a,orderMaster,steps);}}
   auto interp=[&](int field,double from,double to){
    const double progress=!a.curveWindow.active()&&a.extraCurves.empty()?(a.curveAppliesTo(field)?trackerCurveProgress(std::clamp((tick-occ.mixStart)/std::max(1.,occ.mixEnd-occ.mixStart),0.,1.),a.curve):0.):curvePlans[field==orderCutoff?0:1].progress(position);
    return from+(to-from)*progress;
   };
   for(unsigned op=0;op<3;++op)songPitch[op]=a.opTranspose[op];
   songCutoff=interp(orderCutoff,a.cutoffOffset,b.cutoffOffset);
   songMaster=interp(orderMaster,a.masterVolume,b.masterVolume);
   songMute=a.operatorMix.effective();
   if(occ.block->windowMask){
    const int row=occ.block->rangeFirst+int(std::floor((tick-occ.at)/localGrid+1.e-8));
    for(unsigned vi=0;vi<chips*3;++vi)if(occ.block->windowMask&(1u<<vi)){
     const auto [first,last]=occ.block->operatorRanges[vi];if(row<first||row>last)songMute|=1u<<vi;
    }
   }
  }
  auto& frame=frames[tick];std::array<uint8_t,64> regs{};
  auto forceGateOff=[&](unsigned reg){if(previous[reg]&1){previous[reg]&=0xfe;frame.push_back({uint8_t(reg),previous[reg]});}};
  for(unsigned c=0;c<chips;++c){const unsigned base=c*32;const auto& s=arrangement?occurrences[occurrenceIndex].block->songs[c]:song[c];
   for(unsigned op=0;op<3;++op){auto& v=voices[c*3+op];const auto& t=lanes[c*3+op];
    while(v.nextFx<t.fx.size()&&t.fx[v.nextFx].first<=double(tick)+1e-8){const auto& fx=*t.fx[v.nextFx++].second;
     if(fx.present[10]){filterOwner[c]=std::clamp(int(fx.value[10]),1,3);}
     if(fx.present[11]){filterMask[c]=std::clamp(int(fx.value[11]),0,7);}
     for(unsigned l=0;l<3;++l)if(fx.present[12+l]){lfoOwners[c][l]=std::clamp(int(fx.value[12+l]),1,3);songOwnsLfo[c][l]=true;}
    }
   }
   // New Song LFO controls can claim a generator even without a Pattern.
   // Resolve those claims before triggering, so Mode/Phase/One Shot use the
   // same owner as the actual shared LFO calculation later in this frame.
   std::array<int,3> songLfoClaim{},songCutoffClaim{};int songFilterClaim=0,songChipClaim=0;
   for(unsigned op=0;op<3;++op){auto& a=songAutomation[c*3+op];a.advance(lanes[c*3+op].automation,tick);
    for(const auto& [id,point]:a.active){
     const int resource=id==376||id==377?0:trackerSongSharedResource(id);
     if(id==7||id==376||id==377)songChipClaim|=1<<op;
     else if(id==378||id==379||(id>=114&&id<=116)){}
     else if(resource==0)songFilterClaim|=1<<op;
     else if(resource>0&&resource<=3){const int l=resource-1;
      if(id==132+23*l){songCutoffClaim[l]|=1<<op;}
      else songLfoClaim[l]|=1<<op;
     }
    }
   }
   std::array<bool,3> baseRetrigger{},frameGateEdge{},explicitFrame{};
   for(unsigned op=0;op<3;++op){auto& v=voices[c*3+op];const auto& t=lanes[c*3+op];
    const auto& automation=songAutomation[c*3+op];
    if(v.gateEnd>=0&&double(tick)+1e-8>=v.gateEnd){v.gate=false;v.gateEnd=-1;}
    if(cfg.fixedPatternGrid&&v.current&&double(tick)+1.e-8>=v.current->end()&&
       (v.next>=t.events.size()||t.events[v.next].at>v.current->end()+1.e-8)){
      v.gate=false;v.gateEnd=-1;
    }
    while(v.next<t.events.size()&&t.events[v.next].at<=double(tick)+1e-8){
     const auto& e=t.events[v.next++];const bool tableStart=e.step==e.clip->patternStart;
     if(tableStart){v.v=Voice::instrumentDefaults();v.frameFilterClaim=false; // no implicit instrument state from the previous trigger
      if(!e.clip->legato){v.releaseUntil=0;v.wasGated=false;}}
     v.current=&e;v.framePitchActive=false;v.frameAbsolute=false;v.frameGateExplicit=false;v.frameOverrides.fill(false);const auto& r=e.clip->pattern->rows[size_t(e.step)];
     if(!r.poly&&e.step==e.clip->patternStart)for(auto [id,value]:e.clip->initialParams)if(id>0&&id<trackerSynthSlots)v.v[size_t(id)]=value;
     if(!r.poly)for(const auto& a:r.automation)if(a.synthIndex>0&&a.synthIndex<trackerSynthSlots)v.v[size_t(a.synthIndex)]=trackerCurveAt(a,e.step,0.);
     if(r.poly)continue;
     if(tableStart&&!e.clip->legato&&r.note<0){v.gate=false;v.gateEnd=-1;}
     if(r.pause){v.gate=false;v.gateEnd=-1;v.lastTrigger=e.at;}
     else if(r.note>=0){const bool retrigger=!e.clip->legato||v.note<0||!v.gate;v.lastTrigger=e.at;
      if(retrigger)baseRetrigger[op]=true;
      v.note=std::clamp(r.note+e.transpose,0.,127.);v.gate=true;if(retrigger)v.age=0;
     }
     if(v.gate&&(r.note>=0||r.gateExplicit))v.gateEnd=r.holdIntoNext?-1:e.at+e.duration*r.gate;
    }
    if(v.current){const auto& e=*v.current;const auto& r=e.clip->pattern->rows[size_t(e.step)];
     if(!r.poly&&double(tick)<e.end())for(const auto& a:r.automation)if(a.active()&&a.synthIndex>0&&a.synthIndex<trackerSynthSlots&&!v.frameOverrides[size_t(a.synthIndex)]){const int seg=std::clamp(int((double(tick)-e.at)/e.duration*a.segments()),0,a.segments());v.v[size_t(a.synthIndex)]=trackerCurveEventValue(a,e.step,seg);}
    }
    if(v.current&&double(tick)+1.e-8<v.current->end()){
     const auto& e=*v.current;const auto& row=e.clip->pattern->rows[size_t(e.step)];
     if(!row.poly&&!row.nativeFrames.frames.empty()){
      const int local=int(tick)-int(std::ceil(e.at-1.e-8));
      for(auto cmd:frameCommandsAt(row.nativeFrames,local)){
       const auto* def=frameParameter(cmd.id);if(!def)continue;explicitFrame[op]=true;
       if(cmd.id==framePitchMode)v.frameAbsolute=cmd.value>.5;
       else if(cmd.id==framePitch){v.framePitchValue=cmd.value;v.framePitchActive=true;}
       else if(cmd.id==frameGate){
        v.frameGateExplicit=true;const bool gate=cmd.value>.5;if(gate&&!v.gate){frameGateEdge[op]=true;baseRetrigger[op]=true;v.age=0;v.lastTrigger=tick;if(v.note<0)v.note=60;}
        v.gate=gate;v.gateEnd=-1;
       }else if(def->synthIndex>0){v.v[size_t(def->synthIndex)]=cmd.value;v.frameOverrides[size_t(def->synthIndex)]=true;if(cmd.id==frameCutoff||cmd.id==frameResonance)v.frameFilterClaim=true;}
      }
     }
    }
    if(double(tick)>=t.end)v.gate=false;
    // Gate-off starts hardware release, not the end of the modulation voice.
    if(v.gate||v.wasGated)v.releaseUntil=tick+releaseFrames(automation.value(43,tick,v.v[43]));
    v.wasGated=v.gate;
    auto& next=nextFragment[c*3+op];while(next<t.fragments.size()&&tick+1.e-8>=t.fragments[next].at+t.fragments[next].duration)++next;
    if(next<t.fragments.size()&&tick+1.e-8>=t.fragments[next].at){v.lastTrigger=std::max(v.lastTrigger,t.fragments[next].at);v.gate=false;v.gateEnd=-1;v.current=nullptr;baseRetrigger[op]=false;}
   }
   // Maintain a small active set of grid-anchored overlays per lane. This
   // does not change the normal Pattern timeline, including its cursor.
   for(unsigned src=0;src<3;++src){const size_t index=c*3+src;const auto& timeline=lanes[index];auto& active=activePoly[index];
    while(nextPoly[index]<timeline.polyEvents.size()&&timeline.polyEvents[nextPoly[index]].at<=double(tick)+1e-8)active.push_back(&timeline.polyEvents[nextPoly[index]++]);
    active.erase(std::remove_if(active.begin(),active.end(),[tick](const Event* e){return double(tick)+1e-8>=e->end();}),active.end());
   }
   std::array<int,3> selected{-1,-1,-1};std::array<bool,3> retrigger{},selectedActive{};
   std::array<Voice,3> sounding;
   for(unsigned op=0;op<3;++op){
    auto& underlying=voices[c*3+op];
    for(unsigned src=0;src<3;++src){
     auto& ov=overlays[c][src][op];const auto* e=voices[c*3+src].current;
     const TrackerPolyVoice* cell=nullptr;
     if(e&&double(tick)+1e-8<e->end()&&double(tick)<lanes[c*3+src].end&&s.mixer[src]>0){
      const auto& row=e->clip->pattern->rows[size_t(e->step)];if(row.poly&&row.polyVoices[op].claims())cell=&row.polyVoices[op];
     }
     if(s.mixer[src]>0)for(const auto* candidate:activePoly[c*3+src]){
      const auto& row=candidate->clip->pattern->rows[size_t(candidate->step)];
      if(row.polyVoices[op].claims()&&(!cell||candidate->at>=e->at)){e=candidate;cell=&row.polyVoices[op];}
     }
     ov.update(e,cell,underlying,tick);
     if(s.mixer[src]>0&&ov.event&&ov.event->at+1.e-8>=underlying.lastTrigger&&(selected[op]<0||(cell&&!selectedActive[op])||((bool(cell)==selectedActive[op])&&ov.event->at>overlays[c][unsigned(selected[op])][op].event->at+1e-8))){selected[op]=int(src);selectedActive[op]=bool(cell);}
    }
    auto& v=sounding[op];v=underlying;const auto& automation=songAutomation[c*3+op];
    if(selected[op]>=0){
     auto& ov=overlays[c][unsigned(selected[op])][op];const auto& e=*ov.event;
     const auto& row=e.clip->pattern->rows[size_t(e.step)];
     v.framePitchActive=false;v.frameGateExplicit=false;v.frameFilterClaim=false;v.note=ov.note;v.gate=ov.gate;v.age=ov.age;v.pitch=ov.pitch;v.pitchReady=ov.pitchReady;v.current=&e;
     for(const auto& a:row.automation)if(a.synthIndex>0&&a.synthIndex<trackerSynthSlots){
      const int seg=a.active()?std::clamp(int((double(tick)-e.at)/e.duration*a.segments()),0,a.segments()):0;
      v.v[size_t(a.synthIndex)]=a.active()?trackerCurveEventValue(a,e.step,seg):trackerCurveAt(a,e.step,0.);
     }
     v.v[76]=0; // Subnotes / arpeggiation are a different step mode.
     automation.apply(v.v,tick);
     if(ov.retrigger&&!(previousSource[c*3+op]!=selected[op]&&previousNote[c*3+op]==v.note&&(previous[base+op*7+4]&1)))retrigger[op]=true;
    }else {automation.apply(v.v,tick);if(baseRetrigger[op])retrigger[op]=true;}
    previousSource[c*3+op]=selected[op];previousNote[c*3+op]=v.note;
   }
   int filterClaim=0,filterRoutes=0,activeFilterClaim=0,chipClaim=songChipClaim;std::array<int,3> lfoClaim{},cutoffClaim{};
   std::array<int,3> filterPriority{};
   for(unsigned op=0;op<3;++op){const auto& v=sounding[op];const auto& t=lanes[c*3+op];const int bit=1<<op;
    if(v.current&&(selected[op]>=0||tick<(cfg.fixedPatternGrid?v.current->end():t.end)||tick<v.releaseUntil)){
     const int flags=v.current->clip->resourceFlags;
     if(flags&256)chipClaim|=bit;
     const int enable=std::clamp(int(std::lround(v.v[378])),0,2);
     const bool automatic=(flags&(1|32|64|128))||v.frameFilterClaim||(songFilterClaim&bit);
     const auto localRoute=v.v[114+op];
     const bool wantsFilter=enable==2||(enable==0&&(localRoute>=0?localRoute>.5:automatic));
     const unsigned mode=v.v[370]<0?0:unsigned(v.v[370]);
     const bool active=v.gate||(mode<4&&tick<v.current->end());
     if((filterMask[c]&bit)&&wantsFilter&&(active||(mode<4&&v.note>=0&&tick<v.releaseUntil))&&(selected[op]>=0||s.mixer[op]>0)){
      filterRoutes|=bit;filterClaim|=bit;if(active)activeFilterClaim|=bit;
      filterPriority[op]=std::clamp(int(std::lround(v.v[379])),0,15);
     }
     for(unsigned l=0;l<3;++l){if(flags&(2<<l))lfoClaim[l]|=bit;if(flags&(32<<l))cutoffClaim[l]|=bit;}
    }
   }
   // Explicit Pattern automation can also control an already routed voice.
   // It must not turn a dry Table into an implicitly filtered instrument.
   if(activeFilterClaim)filterClaim=activeFilterClaim;
   // An automation-only Pattern lane may still explicitly control the
   // shared filter (without itself being a routed oscillator). Dry Tables
   // never become routed just because this controller exists.
   for(unsigned op=0;op<3;++op)if((songFilterClaim&(1<<op))&&unsigned(std::lround(sounding[op].v[378]))!=1u){
    filterClaim|=1<<op;filterPriority[op]=std::clamp(int(std::lround(sounding[op].v[379])),0,15);
   }
   for(unsigned l=0;l<3;++l){if(songLfoClaim[l])lfoClaim[l]=songLfoClaim[l];if(songCutoffClaim[l])cutoffClaim[l]=songCutoffClaim[l];if(!lfoClaim[l])lfoClaim[l]=cutoffClaim[l];}
   int highest=-1,priorityMask=0;
   for(unsigned op=0;op<3;++op)if(filterClaim&(1<<op)){if(filterPriority[op]>highest){highest=filterPriority[op];priorityMask=0;}if(filterPriority[op]==highest)priorityMask|=1<<op;}
   const int filterSource=priorityMask?trackerSongResolveOwner(priorityMask,filterOwner[c]):lastFilterOwner[c];
   const int chipSource=chipClaim?trackerSongResolveOwner(chipClaim,filterSource):filterSource;
   lastFilterOwner[c]=filterSource;
   std::array<double,3> mod{};std::array<double,3> rateMod{};
   for(unsigned op=0;op<3;++op){const auto& v=sounding[op];const auto& x=v.v;auto& underlying=voices[c*3+op];auto ux=underlying.v;songAutomation[c*3+op].apply(ux,tick);
    const auto under=underlying.modEnv.tick(underlying.gate,baseRetrigger[op],ux[64],ux[67],ux[70],ux[73],rate);
    mod[op]=selected[op]<0?under:overlays[c][unsigned(selected[op])][op].modEnv.tick(v.gate,retrigger[op],x[64],x[67],x[70],x[73],rate);const int target=int(x[58]);if(target>=1&&target<=3)rateMod[target-1]+=mod[op]*x[61];}
   std::array<double,3> lfo{},prior{};for(unsigned l=0;l<3;++l)prior[l]=lfos[c][l].output;double cutoffDepth=0.;
   for(unsigned l=0;l<3;++l){const int b=122+23*l;const int ownerIndex=songOwnsLfo[c][l]?lfoOwners[c][l]:(lfoClaim[l]?trackerSongResolveOwner(lfoClaim[l],lfoOwners[c][l]):lastLfoOwner[c][l]);
    lastLfoOwner[c][l]=ownerIndex;const auto& owner=sounding[ownerIndex-1].v;
    if(retrigger[ownerIndex-1])lfos[c][l].noteTrigger(owner[b]>.5,owner[b+7]>.5,owner[b+9]);
    lfo[l]=lfos[c][l].tick(cfg.bpm/240.*std::max(.125,owner[b+1])*std::pow(2.,std::clamp(rateMod[l],-8.,8.))/rate,int(owner[b+2]),owner[b+5],owner[b+6],owner[b+7]>.5,owner[b+8],owner[b+3],owner[b+4],rate,owner[231+l],owner[234+5*l],int(owner[235+5*l]));
    if(music)music->clocks[c*3+l].observe(lfos[c][l].phase);
    const int lace=int(owner[236+5*l]);if(lace>=1&&lace<=3&&lace!=int(l+1))lfo[l]=sidLfoLace(lfo[l],prior[lace-1],lfos[c][l].phase,int(owner[237+5*l]),owner[238+5*l]);lfos[c][l].output=float(lfo[l]);
    // A shared generator can modulate pitch/PWM on other operators without
    // stealing the filter destination. Explicit cutoff automation wins;
    // otherwise prefer the resolved filter owner among depth claimants.
    const int depthOwner=filterSource; // only the winning instrument controls the shared cutoff
    cutoffDepth+=lfo[l]*sounding[depthOwner-1].v[b+10]*2047.;
    if(observer&&observer->lfo)observer->lfo({songSlot,tick,c,l,unsigned(ownerIndex-1),unsigned(depthOwner-1),lfos[c][l].phase,lfo[l],rateMod[l],sounding[depthOwner-1].v[b+10],retrigger[ownerIndex-1],owner});
   }
   std::array<const NativeFragmentEvent*,3> activeFragment{};
   std::array<const std::array<uint8_t,25>*,3> fragmentRegs{};
   std::array<SidFragmentModulation,3> fragmentMods{};std::array<double,3> fragmentFilterEnvelope{};
   for(unsigned op=0;op<3;++op){const unsigned index=c*3+op;const auto& events=lanes[index].fragments;auto& next=nextFragment[index];
    while(next<events.size()&&tick+1.e-8>=events[next].at+events[next].duration)++next;
    if(next<events.size()&&tick+1.e-8>=events[next].at&&selected[op]<0&&s.mixer[op]>0){const auto& e=events[next];activeFragment[op]=&e;
     const auto k=std::min(e.voice->frames.size()-1,size_t(std::max(0.,e.sourceStart+(tick-e.at)*e.speed+1.e-8)));fragmentRegs[op]=&e.voice->frames[k];
     auto& ls=fragmentLfos[index];auto& env=fragmentFilterEnvs[index];
     const auto* mod=e.voice->modulationAt(k);const bool restart=previousFragment[index]!=&e;
     if(restart){ls=SidFragmentLfoState{};env=SidFragmentEnvelopeState{};}
     if(mod){if(restart)ls.trigger(mod->lfo);fragmentMods[op]=ls.modulation(mod->lfo);if(mod->lfo.used())ls.advance(mod->lfo,cfg.bpm,rate,1);
      if(mod->filter.mode!=0){const auto& raw=*fragmentRegs[op];const bool gate=((raw[4]|raw[11]|raw[18])&1)!=0;env.setGate(gate,mod->filter,rate);fragmentFilterEnvelope[op]=env.tick(mod->filter,rate)*mod->filterDepth*.01*2047.;}
     }}
   }
   const auto calculatePitch=[&](Voice& v,unsigned op,bool audible){const auto& x=v.v;
    double n=x[346]>.5?60.:double(v.note<0?60:v.note);if(v.framePitchActive){n=v.frameAbsolute?std::clamp(v.framePitchValue,0.,127.):n+std::clamp(v.framePitchValue,-96.,96.);}n+=songPitch[op]+x[25]+x[28]/100.+songAutomation[c*3+(audible&&selected[op]>=0?unsigned(selected[op]):op)].transpose;double arpOffset=0.;
    if(v.current&&v.note>=0&&x[76]>.5){const auto& row=v.current->clip->pattern->rows[size_t(v.current->step)];std::vector<double> notes{v.note};for(auto sub:row.subNotes)notes.push_back(std::clamp(sub+v.current->transpose,0.,127.));
     const auto original=notes;for(int oct=1;oct<=int(x[82]);++oct)for(int a:original)notes.push_back(a+12*oct);for(int oct=-1;oct>=int(x[85]);--oct)for(int a:original)notes.push_back(a+12*oct);
     const int mode=int(x[76]);if(mode==1||mode==2||mode==3)std::sort(notes.begin(),notes.end());if(mode==2)std::reverse(notes.begin(),notes.end());if(mode==3&&notes.size()>2)for(int i=int(notes.size())-2;i>0;--i)notes.push_back(notes[size_t(i)]);
     auto pos=unsigned(v.age*cfg.bpm/240.*std::max(.125,x[79]));if(mode==5)pos=(pos*1664525u+1013904223u)>>16;arpOffset=notes[pos%notes.size()]-v.note;
    }
    if(audible){auto& ap=arpPitches[c*3+op];auto& ready=arpReady[c*3+op];if(x[88]>0&&x[76]>.5&&ready&&!retrigger[op])arpOffset=ap+(arpOffset-ap)*std::clamp(1./(rate*(.002+x[88]*.3)),.0001,1.);ap=arpOffset;ready=true;}n+=arpOffset;
    if(audible)n+=mod[op]*x[52];
    double pwm=x[31]+(audible?mod[op]*x[55]*2047.:0.);for(unsigned l=0;l<3;++l){const int b=122+23*l;n+=lfo[l]*x[b+11];pwm+=lfo[l]*x[b+14]*2047.;}
    if(x[46]>0&&v.pitchReady){const double alpha=std::min(1.,1./(rate*x[46]));v.pitch+=(n-v.pitch)*alpha;}else v.pitch=n;v.pitchReady=true;
    return pwm;
   };
   for(unsigned op=0;op<3;++op){auto& v=sounding[op];const auto& x=v.v;const auto o=base+op*7;
    const double pwm=calculatePitch(v,op,true);
    const unsigned f=frequency(v.pitch,cfg),pw=quantize(pwm,4095);
    regs[o]=uint8_t(f);regs[o+1]=uint8_t(f>>8);regs[o+2]=uint8_t(pw);regs[o+3]=uint8_t(pw>>8);
    if(music&&!activeFragment[op]){if(std::isfinite(v.pitch)&&v.pitch>=0&&v.pitch<=127){const auto midi=int(std::lround(v.pitch));if(std::abs(v.pitch-midi)<1e-8)music->note(midi,f);}
     music->instrument(quantize(x[31],4095),uint8_t(quantize(x[34],15)*16+quantize(x[37],15)),uint8_t(quantize(x[40],15)*16+quantize(x[43],15)));}
    const bool audible=v.gate&&(selected[op]>=0||s.mixer[op]>0);
    regs[o+4]=uint8_t(waveform(x[22])*16+(x[100]>.5?8:0)+(x[94]>.5?4:0)+(x[97]>.5?2:0)+(audible?1:0));
    // Mute removes waveform bits; a gated-off voice otherwise retains its
    // waveform so the hardware Release is audible.
    if(s.mixer[op]<=0&&selected[op]<0)regs[o+4]&=15;
    regs[o+5]=uint8_t(quantize(x[34],15)*16+quantize(x[37],15));regs[o+6]=uint8_t(quantize(x[40],15)*16+quantize(x[43],15));
    // An explicit Trigger Mode is authoritative. In its absence, inserting
    // any Hard Restart control opts into HR instead of silently doing nothing.
    const auto hr=[&](unsigned id,unsigned fallback,unsigned max){return x[id]<0?fallback:quantize(x[id],max);};
    const bool hasHR=std::any_of(x.begin()+371,x.begin()+376,[](double value){return value>=0;});
    const unsigned mode=hr(370,hasHR?2u:0u,5);
    const unsigned lead=std::max(1u,hr(371,2,4))*cfg.engineMultiplier();
    // Protect actual onset/frame commands only. Extending protection to
    // every tick of an explicit gate suppresses the following Hard Restart lead.
    if((retrigger[op]&&audible)||explicitFrame[op])onsets[c*3+op].push_back(tick);
    if(const auto* e=activeFragment[op]){const auto& raw=*fragmentRegs[op];const unsigned src=e->voice->sourceOperator*7;
     for(unsigned k=0;k<7;++k)regs[o+k]=raw[src+k];
     const unsigned rawFreq=unsigned(raw[src])|(unsigned(raw[src+1])<<8);
     const auto& a=songAutomation[c*3+op];const auto& settings=*e->settings;
     const double fine=fragmentSetting(settings,fragmentFine,0.);
     const double fixed=fragmentSetting(settings,fragmentFixedPitch,-1.);
     const double baseFreq=fixed>=0?double(frequency(fixed,cfg)):rawFreq*e->voice->sourceClock/cfg.clock();
     double pitchOffset=songPitch[op]+e->transpose+a.transpose+a.value(25,tick,0.)+fragmentSetting(settings,fragmentTune,0.)+12.*fragmentSetting(settings,fragmentOctave,0.)+(fine+a.value(28,tick,0.))/100.+fragmentMods[op].pitch[e->voice->sourceOperator];
     for(unsigned l=0;l<3;++l)pitchOffset+=lfo[l]*a.value(122+23*l+11,tick,0.);
     const unsigned f=quantize(baseFreq*e->pitchScale*std::exp2(pitchOffset/12.),65535);
     regs[o]=uint8_t(f);regs[o+1]=uint8_t(f>>8);
     const unsigned rawPw=unsigned(raw[src+2])|(unsigned(raw[src+3]&15)<<8);
     double pwmOffset=fragmentSetting(settings,fragmentPwm,0.)*4095./100.+fragmentMods[op].pwm[e->voice->sourceOperator]*4095.;
     for(unsigned l=0;l<3;++l)pwmOffset+=lfo[l]*a.value(122+23*l+14,tick,0.)*2047.;
     const unsigned pw=quantize(a.value(31,tick,rawPw)+pwmOffset,4095);
     regs[o+2]=uint8_t(pw);regs[o+3]=uint8_t(pw>>8);
     unsigned wave=unsigned(raw[src+4]>>4);const int waveOverride=int(fragmentSetting(settings,fragmentWave,0.));
     if(waveOverride<0)wave=0;else if(waveOverride>0)wave=unsigned(waveOverride);
     if(a.active.count(22))wave=waveform(a.value(22,tick,0.));
     if(fragmentSetting(settings,fragmentMute,0.)>.5)wave=0;
     auto control=unsigned(regs[o+4]&15);
     const auto flag=[&](unsigned bit,int cell,int index){const int choice=int(fragmentSetting(settings,cell,0.));if(choice)control=(control&~bit)|(choice==2?bit:0);if(a.active.count(index))control=(control&~bit)|(a.value(index,tick,0.)>.5?bit:0);};
     flag(4,fragmentRing,94);flag(2,fragmentSyncBit,97);
     if(a.active.count(100))control=(control&~8u)|(a.value(100,tick,0.)>.5?8u:0u);
     regs[o+4]=uint8_t((wave<<4)|control);
     regs[o+5]=uint8_t(quantize(a.value(34,tick,raw[src+5]>>4),15)*16+quantize(a.value(37,tick,raw[src+5]&15),15));
     regs[o+6]=uint8_t(quantize(a.value(40,tick,raw[src+6]>>4),15)*16+quantize(a.value(43,tick,raw[src+6]&15),15));
     if(previousFragment[c*3+op]!=e&&(regs[o+4]&1))forceGateOff(o+4);
    }else if(mode>=4){ // Precharged envelope; waveform articulation, not an electrical bypass.
     regs[o+5]=0;regs[o+6]=uint8_t(quantize(x[40],15)*16);regs[o+4]|=1;
     if(!audible){regs[o+4]&=15;if(mode==5)regs[o+4]|=8;}
     if(tick+1>=count)regs[o+4]&=0x0e; // stop without exposing a spurious waveform during release
     if(audible&&(previousMode[c*3+op]<4||previousMode[c*3+op]!=mode))restarts.push_back({tick,o,lead,mode,0,regs[o+6]});
    }else if(retrigger[op]&&audible&&!(rendered&&tick==0&&v.current&&v.current->clip->legato)){
     if(mode==0||frameGateEdge[op]){if(rendered&&tick==0)frame.push_back({uint8_t(o+4),uint8_t(regs[o+4]&0xfe)});else forceGateOff(o+4);}
     else if(mode<=3)restarts.push_back({tick,o,lead,mode,uint8_t(hr(372,0,15)*16+hr(373,15,15)),uint8_t(hr(374,0,15)*16+hr(375,0,15))});
    }
    // Track actual sounding register voices, including overlays. Waveform Gate
    // is an intentional immediate cut, so it must not allocate a release tail.
    const unsigned vi=c*3+op;
    if(songMute&(1u<<vi))regs[o+4]&=0x0f; // native per-row mute: keep gate/TEST/ring/sync timeline
    const bool outputGate=(regs[o+4]&1)&&(regs[o+4]&0xf0)&&mode<4&&!activeFragment[op];
    if(outputGate||outputWasGated[vi])outputReleaseUntil[vi]=tick+releaseFrames(x[43]);
    outputWasGated[vi]=outputGate;
    if(observer&&observer->voice){
     NativeVoiceObservation item;item.songSlot=songSlot;item.tick=tick;item.chip=c;item.op=op;
     if(v.current&&!activeFragment[op]){item.patternSlot=v.current->clip->patternId;item.songRow=v.current->clip->songRow;item.patternStep=v.current->step;}
     item.overlayLane=selected[op];item.note=activeFragment[op]?-1:int(std::lround(v.note));item.fragment=bool(activeFragment[op]);
     item.gate=(regs[o+4]&1)!=0;item.retrigger=retrigger[op];item.releaseUntil=outputReleaseUntil[vi];item.triggerMode=activeFragment[op]?0:mode;
     item.pitch=v.pitch;item.age=v.age;item.modEnvelope=mod[op];item.params=x;
     std::copy_n(regs.begin()+o,7,item.registers.begin());observer->voice(item);
    }
    previousFragment[vi]=activeFragment[op];previousMode[vi]=activeFragment[op]?0:mode;v.age+=1./rate;
    auto& under=voices[c*3+op];
    if(selected[op]>=0){auto& ov=overlays[c][unsigned(selected[op])][op];ov.age=v.age;ov.pitch=v.pitch;ov.pitchReady=v.pitchReady;
     if(v.gate)ov.releaseUntil=tick+1+releaseFrames(x[43]);
     auto effective=under;songAutomation[c*3+op].apply(effective.v,tick);calculatePitch(effective,op,false);under.pitch=effective.pitch;under.pitchReady=effective.pitchReady;under.age+=1./rate; // keep hidden pitch/glide timeline moving
    }else{under.age=v.age;under.pitch=v.pitch;under.pitchReady=v.pitchReady;}
   }
   const auto& fv=sounding[filterSource-1].v;
   const auto& ownerVoice=sounding[filterSource-1];
   std::array<double,3> filterLevels{};
   for(unsigned op=0;op<3;++op){const auto& voice=sounding[op];const auto& x=voice.v;
    filterLevels[op]=filterEnvs[c][op].tick(voice.gate,retrigger[op],x[118],x[119],x[120],x[121],rate);}
   const auto env=filterLevels[filterSource-1];
   const unsigned cutoff=quantize(fv[108]+env*fv[117]+cutoffDepth+songCutoff+(ownerVoice.note>=0?(ownerVoice.note-60)*fv[113]*2047./36.:0.),2047);
   regs[base+21]=uint8_t(cutoff&7);regs[base+22]=uint8_t(cutoff>>3);
   const auto& chipControls=sounding[chipSource-1].v;
   int mask=filterRoutes+(chipControls[377]>.5?8:0);
   regs[base+23]=uint8_t(quantize(fv[109],15)*16+mask);
   regs[base+24]=uint8_t((fv[110]>.5?16:0)+(fv[111]>.5?32:0)+(fv[112]>.5?64:0)+(chipControls[376]>.5?128:0)+quantize(chipControls[7],15));
   // Each imported voice owns only its own routing bit. The shared filter
   // and master volume follow the selected Song filter owner, if imported.
   for(unsigned op=0;op<3;++op)if(auto e=activeFragment[op]){
    const auto& raw=*fragmentRegs[op];const unsigned bit=1u<<op;
    regs[base+23]=uint8_t((regs[base+23]&~bit)|((filterMask[c]&bit)&&(raw[23]&(1u<<e->voice->sourceOperator))&&fragmentSetting(*e->settings,fragmentBypass,0.)<.5?bit:0));
    if(int(op+1)==filterSource){const auto& a=songAutomation[c*3+op];const auto& settings=*e->settings;
     const double rawCutoff=(raw[21]&7)|(unsigned(raw[22])<<3);
     const double depth=fragmentSetting(settings,fragmentCutoffDepth,100.)/100.;
     double fragmentCutoffLfo=0.;for(unsigned l=0;l<3;++l)fragmentCutoffLfo+=lfo[l]*a.value(122+23*l+10,tick,0.)*2047.;
     const unsigned cutoff=quantize(a.value(108,tick,1023.5+(rawCutoff-1023.5)*depth)+fragmentSetting(settings,fragmentCutoff,0.)*2047./100.+fragmentCutoffLfo+fragmentMods[op].cutoff*2047.+fragmentFilterEnvelope[op]+songCutoff,2047);
     regs[base+21]=uint8_t(cutoff&7);regs[base+22]=uint8_t(cutoff>>3);
     const unsigned resonance=quantize(a.value(109,tick,raw[23]>>4)+fragmentSetting(settings,fragmentResonance,0.)*15./100.+fragmentMods[op].resonance*15.,15);
     regs[base+23]=uint8_t((regs[base+23]&7)|(raw[23]&8)|(resonance<<4));
     const int filterMode=int(fragmentSetting(settings,fragmentFilterMode,0.));unsigned mode=filterMode>0?unsigned(filterMode-1):unsigned((raw[24]>>4)&7);
     for(unsigned k=0;k<3;++k)if(a.active.count(110+k))mode=(mode&~(1u<<k))|(a.value(110+k,tick,0.)>.5?1u<<k:0);
     regs[base+24]=uint8_t((mode<<4)|quantize(a.value(7,tick,raw[24]&15),15)|((op==2&&e->voice->sourceOperator==2)?raw[24]&0x80:regs[base+24]&0x80));
    }
   }
   if(songMaster!=15.)regs[base+24]=uint8_t((regs[base+24]&0xf0)|quantize((regs[base+24]&15)*songMaster/15.,15));
   if(observer&&observer->filter){
    NativeFilterObservation item{songSlot,tick,c,unsigned(filterSource-1),env,cutoffDepth,fv,{}};
    std::copy_n(regs.begin()+base+21,4,item.registers.begin());observer->filter(item);
   }
   // ADSR and frequency must precede the new Gate edge.
   for(unsigned i=0;i<25;++i)if(i!=4&&i!=11&&i!=18&&regs[base+i]!=previous[base+i])frame.push_back({uint8_t(base+i),regs[base+i]});
   for(unsigned i:{4u,11u,18u})if(regs[base+i]!=previous[base+i])frame.push_back({uint8_t(base+i),regs[base+i]});
   for(unsigned i=0;i<25;++i)previous[base+i]=regs[base+i];
  }
  if(tick>=count&&!frame.empty())tailWrites=true;
  if(tick+1==count&&terminalTail&&!cfg.loop&&!continuousLoop){
   // Only the terminal section gets a tail. Repetitions and jumps retain
   // their exact musical spacing. Static tails need no additional SID data.
   renderCount=std::max(count,*std::max_element(outputReleaseUntil.begin(),outputReleaseUntil.end()));
   frames.resize(renderCount);
  }
 }
 if(!tailWrites)frames.resize(count);
 const bool compiledTail=frames.size()>count;
 const auto unpreparedSize=frames.size();
 // A Hard Restart at the loop entry also needs its lead frames on the
 // previous loop's final ticks; do not insert an extra raster frame.
 if(continuousLoop){
  const unsigned entry=unsigned(std::ceil(occurrences[size_t(loopOccurrence)].at-1.e-8));
  const size_t n=restarts.size();
  for(size_t i=0;i<n;++i){auto r=restarts[i];if(r.tick>=entry&&r.tick-entry<r.lead){r.tick=count-1+(r.tick-entry);restarts.push_back(r);}}
 }
 applyRestarts(frames,restarts,onsets);
 const auto preroll=frames.size()-unpreparedSize;if(music)music->preroll=unsigned(preroll);
 if(preparation)preparation->assign(frames.begin(),frames.begin()+preroll);
 // The extra boundary frame is a Gate-off/tail frame, not a musical beat.
 if(rendered&&!terminalTail&&frames.size()>1)frames.pop_back();
 if(musicalFrames)*musicalFrames=std::max(1u,unsigned(count-1+preroll));
 Program result;
 if(arrangement){
  if(continuousLoop)frames.resize(count-1+preroll);
  const unsigned loopAt=continuousLoop?unsigned(std::ceil(occurrences[size_t(loopOccurrence)].at-1.e-8)+preroll):0;
  if(continuousLoop){
   std::array<uint8_t,64> before{},last{};
   for(unsigned t=0;t<frames.size();++t){if(t==loopAt)before=last;for(auto w:frames[t])last[w.reg]=w.value;}
   std::array<bool,64> written{};for(auto w:frames[loopAt])written[w.reg]=true;
   // Restore only actually different registers that the loop entry doesn't
   // already write. Never clear the chip or insert an additional Play call.
   Frame restore;
   for(unsigned c=0;c<chips;++c)for(unsigned r=0;r<25;++r)if(r!=4&&r!=11&&r!=18&&!written[c*32+r]&&before[c*32+r]!=last[c*32+r])restore.push_back({uint8_t(c*32+r),before[c*32+r]});
   for(unsigned c=0;c<chips;++c)for(unsigned r:{4u,11u,18u})if(!written[c*32+r]&&before[c*32+r]!=last[c*32+r])restore.push_back({uint8_t(c*32+r),before[c*32+r]});
   restore.insert(restore.end(),frames[loopAt].begin(),frames[loopAt].end());frames[loopAt]=std::move(restore);
  }
  std::vector<Frame> stored;std::vector<Section> sections;std::vector<NativeSourceSpan> spans;
  int loopSection=-1;
  auto equalFrame=[](const Frame& a,const Frame& b){return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](Write x,Write y){return x.reg==y.reg&&x.value==y.value;});};
  auto append=[&](unsigned from,unsigned to,int slot,NativeSpanKind kind,bool loopStart=false){
   if(from>=to)return;
   if(loopStart)loopSection=int(sections.size());
   const unsigned prevBegin=sections.size()>1?sections[sections.size()-2].end:0;
   if(!loopStart&&!sections.empty()&&spans.back().kind==kind&&sections.back().repeats<256&&to-from==stored.size()-prevBegin&&
      std::equal(frames.begin()+from,frames.begin()+to,stored.begin()+prevBegin,equalFrame)){++sections.back().repeats;return;}
   const unsigned begin=unsigned(stored.size());stored.insert(stored.end(),frames.begin()+from,frames.begin()+to);
   sections.push_back({unsigned(stored.size()),1});spans.push_back({slot,begin,unsigned(stored.size()),0,kind});
  };
  if(preroll)append(0,unsigned(preroll),occurrences.front().slot,NativeSpanKind::preparation);
  for(size_t i=0;i<occurrences.size();++i){
   const auto from=unsigned(std::ceil(occurrences[i].at-1.e-8)+preroll);
   const auto to=i+1<occurrences.size()?unsigned(std::ceil(occurrences[i+1].at-1.e-8)+preroll):count-1+unsigned(preroll);
   append(from,to,occurrences[i].slot,NativeSpanKind::body,int(i)==loopOccurrence);
  }
  if(frames.size()>count-1+preroll)append(count-1+unsigned(preroll),unsigned(frames.size()),occurrences.back().slot,NativeSpanKind::tail);
  // Very long nonperiodic songs need no hundreds of order descriptors.
  // Keep the intro/loop split exact if combining large numbers of sections.
  if(sections.size()>254){stored=std::move(frames);sections.clear();spans.clear();
   if(continuousLoop&&loopAt){sections.push_back({loopAt,1});loopSection=1;}else loopSection=continuousLoop?0:-1;
   sections.push_back({unsigned(stored.size()),1});
  }
  if(resolved){resolved->config=cfg;resolved->frames=std::move(stored);resolved->sections=std::move(sections);resolved->loopSection=loopSection;resolved->music=std::move(localMusic);resolved->compiledTail=compiledTail;resolved->sourceSpans=std::move(spans);}
  else result=compile(cfg,stored,sections,loopSection,deep,music);
 }else if(rendered){
  // Each compiled section has an explicit initial register state. In the
  // existing cold-start compiler missing first writes mean zero. Materialize
  // those zeroes so a jump from another section cannot inherit stale values.
  // Do not clear the chip or reset its internal oscillator/envelope phase.
  std::array<bool,64> written{};for(auto w:frames.front())written[w.reg]=true;
  Frame init;for(unsigned c=0;c<chips;++c)for(unsigned r=0;r<25;++r)if(!written[c*32+r])init.push_back({uint8_t(c*32+r),0});
  init.insert(init.end(),frames.front().begin(),frames.front().end());frames.front()=std::move(init);
  *rendered=std::move(frames);if(arrangementMusic)*arrangementMusic=std::move(localMusic);
 }else if(resolved){
  resolved->config=cfg;resolved->frames=std::move(frames);resolved->sections.clear();resolved->loopSection=-1;
  resolved->music=std::move(localMusic);resolved->compiledTail=compiledTail;
  resolved->sourceSpans={{songSlot,0,unsigned(resolved->frames.size()),-int(preroll),NativeSpanKind::wholeSong}};
 }else result=compile(cfg,frames,{},-1,deep,music);
 if(compiledTail)result.previewReleaseSeconds=.02;
 if(arrangement&&!cfg.songOrder.empty()){
  result.orderFrames.assign(cfg.songOrder.size(),-1.);
  for(const auto& occurrence:occurrences)if(occurrence.orderRow>=0&&size_t(occurrence.orderRow)<result.orderFrames.size()&&result.orderFrames[size_t(occurrence.orderRow)]<0.)
   result.orderFrames[size_t(occurrence.orderRow)]=std::ceil(occurrence.at-1.e-8)+preroll;
 }
 for(unsigned i=0;i<chips*3;++i){result.rowFrames[i]=std::move(lanes[i].rowFrames);for(auto& t:result.rowFrames[i])t=std::ceil(t-1e-8)+preroll;
  auto& steps=result.patternFrames[i];auto collect=[&](const auto& events){for(const auto& e:events){if(e.clip->songRow!=0)continue;if(size_t(e.step)>=steps.size())steps.resize(size_t(e.step)+1,-1.);if(steps[size_t(e.step)]<0.)steps[size_t(e.step)]=std::ceil(e.at-1e-8)+preroll;}};collect(lanes[i].events);collect(lanes[i].polyEvents);
 }
 // Pattern preview is a single clip on row zero; its individual event times
 // are available separately to the host transport.
 return result;
}
// A single deterministic traversal is sufficient for a functional graph:
// the first repeated Song is the loop target, not a second copy of its data.
struct ArrangementPlan {std::vector<int> songs,orderRows;std::vector<unsigned> repeats;std::vector<double> transposes;std::vector<unsigned> speeds;std::vector<SongOrderEntry> mixes;int loopSection=-1;};
inline ArrangementPlan planArrangement(const TrackerSongBank& global,int start){
 if(start<0||start>=100)throw std::invalid_argument("Invalid starting Song");
 ArrangementPlan plan;std::array<int,100> visited{};visited.fill(-1);
 for(int slot=start;slot>=0;){
  if(slot>=100)throw std::invalid_argument("Invalid Next Song");
  if(visited[slot]>=0){plan.loopSection=visited[slot];break;}
  const auto* song=global.find(slot);if(!song)throw std::invalid_argument("Missing Next Song "+std::to_string(slot));
  visited[slot]=int(plan.songs.size());plan.songs.push_back(slot);plan.repeats.push_back(unsigned(std::clamp(song->songRepeat,1,256)));
  plan.transposes.push_back(0);plan.speeds.push_back(4);plan.mixes.emplace_back();slot=song->songEnd;
 }
 return plan;
}
// The explicit order list is a third level, independent of F2 slot IDs.
// A Pattern may occur anywhere in the list, with different repeat counts.
inline Config auditionOrderConfig(const Config& cfg,int row){
 auto preview=cfg;
 if(row<0||row>=int(cfg.songOrder.size()))throw std::invalid_argument("Invalid Song step");
 preview.songOrder.erase(preview.songOrder.begin(),preview.songOrder.begin()+row);
 for(auto& e:preview.songOrder){if(e.loopTarget<row){e.loopTarget=-1;e.loopCount=1;}else e.loopTarget-=row;}
 preview.songOrderLoop=cfg.songOrderLoop<row?-1:cfg.songOrderLoop-row;
 // Audition from the selected position, independently of any earlier End or Loop.
 preview.loop=false;
 return preview;
}
inline void remapAuditionOrderFrames(std::vector<double>& frames,size_t size,int row){
 if(row<0)return;std::vector<double> mapped(size,-1.);
 for(size_t i=0;i<frames.size()&&i+size_t(row)<size;++i)mapped[i+size_t(row)]=frames[i];
 frames=std::move(mapped);
}
inline ArrangementPlan planArrangement(const Config& cfg,const TrackerSongBank& global,int start){
 if(!cfg.fixedPatternGrid||cfg.songOrder.empty())return planArrangement(global,start);
 if(cfg.songOrder.size()>100||cfg.songOrderLoop< -1||cfg.songOrderLoop>=int(cfg.songOrder.size()))throw std::invalid_argument("Invalid Song order loop");
 ArrangementPlan plan;
 std::vector<int> first(cfg.songOrder.size(),-1);std::vector<unsigned> passes(cfg.songOrder.size(),0);
 for(size_t i=0;i<cfg.songOrder.size();++i){const auto& e=cfg.songOrder[i];if(e.pattern<0||e.pattern>=100||!global.find(e.pattern)||!e.repeat||e.repeat>256||!std::isfinite(e.transpose)||e.transpose<-96||e.transpose>96||e.speedQuarter<1||e.speedQuarter>64||e.loopTarget<-1||e.loopTarget>int(i)||e.loopCount>256)throw std::invalid_argument("Missing or invalid Pattern in Song order");if(!e.validExtension()||e.cutoffOffset<-2047||e.cutoffOffset>2047||e.masterVolume<0||e.masterVolume>15||e.curve<-100||e.curve>100||std::any_of(e.opTranspose.begin(),e.opTranspose.end(),[](double v){return !std::isfinite(v)||v<-96||v>96;}))throw std::invalid_argument("Invalid Song mix controls");if(e.speedQuarter>std::floor(cfg.stepFrames()*4.+1.e-8))throw std::invalid_argument("Song Speed exceeds one Pattern step per engine frame");}
 for(size_t row=0;row<cfg.songOrder.size();){
  if(plan.songs.size()>=4096)throw std::invalid_argument("Song order loop exceeds 4096 entries");
  const auto& e=cfg.songOrder[row];if(first[row]<0)first[row]=int(plan.songs.size());
  plan.songs.push_back(e.pattern);plan.orderRows.push_back(int(row));plan.repeats.push_back(e.repeat);plan.transposes.push_back(e.transpose);plan.speeds.push_back(e.speedQuarter);plan.mixes.push_back(e);
  if(e.end)break;
  if(e.loopTarget>=0){if(e.loopCount==0){plan.loopSection=first[size_t(e.loopTarget)];break;}
   if(++passes[row]<e.loopCount){row=size_t(e.loopTarget);continue;}passes[row]=0;}
  ++row;
  if(row==cfg.songOrder.size()&&cfg.songOrderLoop>=0)plan.loopSection=first[size_t(cfg.songOrderLoop)];
 }
 return plan;
}
inline Program compileArrangement(const Config& cfg,const std::array<const TrackerPatternBank*,2>& banks,
 const std::array<const TrackerSongBank*,2>& songBanks,int start,const NativeFragmentBank* fragments=nullptr,const DeepCompileOptions* deep=nullptr,NativeResolvedInput* resolved=nullptr,const NativeResolutionObserver* observer=nullptr){
 const bool collectMusic=resolved||(deep&&deep->verify);
 if(!songBanks[0]||(cfg.dual&&!songBanks[1]))throw std::invalid_argument("Missing Song bank");
 const auto plan=planArrangement(cfg,*songBanks[0],start);
 TrackerSong empty;empty.laneLengths={1,1,1};
 auto get=[&](unsigned chip,int slot)->const TrackerSong*{const auto* b=songBanks[chip];const auto* s=b?b->find(slot):nullptr;return s?s:&empty;};
 if(plan.songs.size()==1&&plan.loopSection<0&&plan.repeats.front()==1&&plan.transposes.front()==0&&plan.speeds.front()==4&&!plan.mixes.front().hasMix()){
  // Preserve the established single-Song byte stream and audition timing.
  const int slot=plan.songs.front();auto a=*get(0,slot),b=*get(1,slot);b.songEnd=-1;b.chainLoop=false;b.songRepeat=1;a.chainLoop=false;a.songEnd=-1;a.songRepeat=1;
  auto result=compileSong(cfg,banks,{&a,&b},fragments,nullptr,true,nullptr,nullptr,deep,nullptr,resolved,observer,slot);
  if(cfg.fixedPatternGrid&&!cfg.songOrder.empty()){result.orderFrames.assign(cfg.songOrder.size(),-1.);result.orderFrames.front()=result.rowFrames[0].empty()?0.:result.rowFrames[0].front();}
  return result;
 }
 if(cfg.fixedPatternGrid){
  FixedArrangement arrangement;arrangement.loop=plan.loopSection;
  for(size_t i=0;i<plan.songs.size();++i){const int slot=plan.songs[i];arrangement.order.push_back({slot,{get(0,slot),get(1,slot)},plan.repeats[i],plan.transposes[i],plan.speeds[i],plan.orderRows.empty()?-1:plan.orderRows[i],plan.mixes[i]});}
  return compileSong(cfg,banks,arrangement.order.front().source,fragments,nullptr,true,nullptr,nullptr,deep,nullptr,resolved,observer,plan.songs.front(),&arrangement);
 }
 // Compile each distinct Song once. Preparation is outside musical time:
 // initial preparation plays once; on subsequent transitions its writes are
 // folded into the preceding section's last frames, not inserted as silence.
 struct Block {std::vector<Frame> prep,initial,body,tail;unsigned repeat=1;NativeMusicHints music;int songSlot=-1;};
 NativeMusicHints music;
 std::vector<Block> blocks;Program first;uint64_t total=0;bool compiledTail=false;
 for(size_t orderIndex=0;orderIndex<plan.songs.size();++orderIndex){
  const int slot=plan.songs[orderIndex];Block section;section.songSlot=slot;std::vector<Frame> all;unsigned musical=0;
  const bool terminal=orderIndex+1==plan.songs.size()&&plan.loopSection<0;
  auto info=compileSong(cfg,banks,{get(0,slot),get(1,slot)},fragments,&all,terminal,&musical,&section.prep,deep,collectMusic?&section.music:nullptr,nullptr,observer,slot);if(collectMusic)music.mergeOperands(section.music);
  const unsigned pre=unsigned(section.prep.size());
  section.repeat=plan.repeats[orderIndex];
  section.initial.assign(all.begin(),all.begin()+pre);
  section.body.assign(all.begin()+pre,all.begin()+musical);
  section.tail.assign(all.begin()+musical,all.end());
  if(section.body.empty())throw std::runtime_error("Empty C64 section");
  if(pre){ // Re-establish every untouched register on a jump, not the chip's phase.
   std::array<uint8_t,64> state{};std::array<bool,64> written{};
   for(const auto& frame:section.initial)for(auto w:frame)state[w.reg]=w.value;
   for(auto w:section.body.front())written[w.reg]=true;
   Frame init;for(unsigned c=0;c<(cfg.dual?2u:1u);++c)for(unsigned r=0;r<25;++r)if(!written[c*32+r])init.push_back({uint8_t(c*32+r),state[c*32+r]});
   init.insert(init.end(),section.body.front().begin(),section.body.front().end());section.body.front()=std::move(init);
  }
  total+=uint64_t(section.body.size())*section.repeat+section.tail.size()+(blocks.empty()?pre:0);
  if(total>maxArrangementFrames)throw std::runtime_error("C64 arrangement exceeds host timeline capacity");
  if(blocks.empty())first=std::move(info);blocks.push_back(std::move(section));
 }
 auto prepareBoundary=[](std::vector<Frame> body,const std::vector<Frame>& prep){
  if(prep.empty())return body;
  std::array<bool,6> active{};
  // If the musical section is shorter than the preparation, use the
  // available frames rather than lengthening the arrangement.
  const size_t lead=std::min(body.size(),prep.size()),start=body.size()-lead,skip=prep.size()-lead;
  for(size_t t=0;t<lead;++t){Frame writes;const size_t begin=t==0?0:skip+t;
   for(size_t i=begin;i<=skip+t;++i)for(auto w:prep[i]){writes.push_back(w);active[(w.reg/32)*3+(w.reg%32)/7]=true;}
   auto& frame=body[start+t];frame.erase(std::remove_if(frame.begin(),frame.end(),[&](Write w){const unsigned op=(w.reg%32)/7;return op<3&&((w.reg%32)%7)>=4&&active[(w.reg/32)*3+op];}),frame.end());
   frame.insert(frame.end(),writes.begin(),writes.end());
  }return body;
 };
 // Compare preparation bytes so identical repeat/transition paths can use
 // the same native repeat descriptor. Other body variants still share data.
 auto samePrep=[](const std::vector<Frame>& a,const std::vector<Frame>& b){if(a.size()!=b.size())return false;for(size_t i=0;i<a.size();++i){if(a[i].size()!=b[i].size())return false;for(size_t j=0;j<a[i].size();++j)if(a[i][j].reg!=b[i][j].reg||a[i][j].value!=b[i][j].value)return false;}return true;};
 std::vector<Frame> frames;std::vector<Section> sections;int loopSection=-1;
 auto append=[&](const std::vector<Frame>& part,unsigned repeat,const Block& source,int offset,NativeSpanKind kind){if(part.empty())return;const auto begin=unsigned(frames.size());frames.insert(frames.end(),part.begin(),part.end());sections.push_back({unsigned(frames.size()),repeat});if(collectMusic)music.spans.push_back({begin,unsigned(frames.size()),offset,source.music.clocks});if(resolved)resolved->sourceSpans.push_back({source.songSlot,begin,unsigned(frames.size()),offset,kind});};
 append(blocks.front().initial,1,blocks.front(),-int(blocks.front().prep.size()),NativeSpanKind::preparation);
 const std::vector<Frame> emptyPrep;
 for(size_t i=0;i<blocks.size();++i){const auto& b=blocks[i];if(int(i)==plan.loopSection)loopSection=int(sections.size());
  const auto& next=i+1<blocks.size()?blocks[i+1].prep:plan.loopSection>=0?blocks[size_t(plan.loopSection)].prep:emptyPrep;
  if(b.repeat>1&&!samePrep(b.prep,next)){append(prepareBoundary(b.body,b.prep),b.repeat-1,b,0,NativeSpanKind::body);append(prepareBoundary(b.body,next),1,b,0,NativeSpanKind::body);}
  else append(prepareBoundary(b.body,next),b.repeat,b,0,NativeSpanKind::body);
  if(!b.tail.empty()){append(b.tail,1,b,int(b.body.size()),NativeSpanKind::tail);compiledTail=true;}
 }
 Program result;
 if(resolved){
  resolved->config=cfg;resolved->frames=std::move(frames);resolved->sections=std::move(sections);resolved->loopSection=loopSection;
  resolved->music=std::move(music);resolved->compiledTail=compiledTail;
 }else result=compile(cfg,frames,sections,loopSection,deep,deep&&deep->verify?&music:nullptr);
 if(compiledTail)result.previewReleaseSeconds=.02;
 result.rowFrames=std::move(first.rowFrames);result.patternFrames=std::move(first.patternFrames);
 return result;
}
// Pure offline resolver. Do not call on the audio thread. No backend is
// executed, even if progress is supplied. The old public compile calls keep
// their behaviour; native offline export uses this path, preview stays Legacy.
inline NativeResolvedInput resolveNativeArrangement(const Config& cfg,const std::array<const TrackerPatternBank*,2>& banks,
 const std::array<const TrackerSongBank*,2>& songs,int start,const NativeFragmentBank* fragments=nullptr,
 const NativeResolutionObserver* observer=nullptr,const DeepCompileOptions* progress=nullptr){
 NativeResolvedInput input;
 // A bounded typed observation path, not a second render. Other arrangements
 // retain the established general backend. Forward caller observations too.
 NativeResolutionObserver combined;bool mathEligible=false;
 if(!cfg.dual&&!cfg.ntsc&&songs[0]&&(!fragments||fragments->empty())){
  const auto arrangement=planArrangement(cfg,*songs[0],start);
  mathEligible=!cfg.fixedPatternGrid&&arrangement.songs.size()==1&&arrangement.loopSection<0&&arrangement.repeats.front()>1;
 }
 auto getTick=[&](unsigned tick)->NativeMathTick*{if(!mathEligible||tick>=maxSongFrames)return nullptr;if(input.mathTicks.size()<=tick)input.mathTicks.resize(tick+1);return &input.mathTicks[tick];};
 combined.voice=[&](const NativeVoiceObservation& o){if(observer&&observer->voice)observer->voice(o);if(o.chip||o.op>=3||o.params.size()<=182)return;if(auto* t=getTick(o.tick)){auto& v=t->voice[o.op];v={o.note,o.patternSlot,o.patternStep,o.songRow,o.pitch,o.params[31],o.params[136]*2047.,o.params[156],o.params[46],uint16_t(o.registers[0]|unsigned(o.registers[1])<<8),uint16_t(o.registers[2]|unsigned(o.registers[3])<<8),true,o.fragment};}};
 combined.lfo=[&](const NativeLfoObservation& o){if(observer&&observer->lfo)observer->lfo(o);if(o.chip||o.lfo>=3)return;if(auto* t=getTick(o.tick)){t->phase[o.lfo]=o.phase;t->lfo[o.lfo]=o.output;t->cutoffDepth[o.lfo]=o.cutoffDepth*2047.;t->lfoPresent[o.lfo]=true;}};
 combined.filter=[&](const NativeFilterObservation& o){if(observer&&observer->filter)observer->filter(o);if(o.chip||o.ownerParams.size()<=108)return;if(auto* t=getTick(o.tick)){t->cutoffBase=o.ownerParams[108];t->cutoff=uint16_t((o.registers[0]&7)|unsigned(o.registers[1])<<3);t->filterPresent=true;}};
 auto metadata=compileArrangement(cfg,banks,songs,start,fragments,progress,&input,mathEligible?&combined:observer);
 input.rowFrames=std::move(metadata.rowFrames);input.patternFrames=std::move(metadata.patternFrames);input.orderFrames=std::move(metadata.orderFrames);
 return input;
}
// Shared-bank overload for historical tests and callers.
inline Program compileSong(const Config& cfg,const TrackerPatternBank& bank,const std::array<const TrackerSong*,2>& source){
 return compileSong(cfg,{&bank,&bank},source);
}
}
