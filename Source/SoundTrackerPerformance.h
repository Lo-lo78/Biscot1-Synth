// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerSongPlayback.h"
#include "SidMidiNoteState.h"
#include <memory>
namespace biscot {
// Independent from the editor transport and from Song. Only immutable compiled
// Patterns reach the audio thread; a selected slot is pinned for the phrase.
struct SoundTrackerBank {
 std::array<std::shared_ptr<const TrackerPlayablePattern>,TrackerPatternBank::maxPatterns> slots{};
 std::array<int,TrackerPatternBank::maxPatterns> resourceFlags{};
};
inline SoundTrackerBank compileSoundTrackerBank(const TrackerPatternBank& bank){
 SoundTrackerBank out;
 for(const auto& [slot,pattern]:bank.patterns)
  if(slot>=0&&slot<TrackerPatternBank::maxPatterns){
   out.slots[size_t(slot)]=std::make_shared<const TrackerPlayablePattern>(compileTrackerPattern(pattern));
   const auto& compiled=*out.slots[size_t(slot)];
   int flags=trackerSongResourceFlags(compiled);
   // Later shared LFO controls use IDs outside the original Lua LFO blocks.
   for(const auto& row:compiled.rows)for(const auto& a:row.automation){
    const int resource=trackerSongSharedResource(a.synthIndex);if(resource>=0)flags|=1<<resource;
   }
   out.resourceFlags[size_t(slot)]=flags;
  }
 return out;
}
struct SoundTrackerKeys {
 SidHeldStack held{};
 bool pedal=false;
 int root=-1;
 enum class Action{none,start,retune,stop};
 void clear() noexcept{held.clear();pedal=false;root=-1;}
 Action noteOn(int note,bool retrigger,bool running) noexcept{
  if(note<0||note>127)return Action::none;
  const bool first=root<0;
  held.add(note);root=note;
  return first||retrigger||!running?Action::start:Action::retune;
 }
 Action noteOff(int note) noexcept{
  if(!held.removeNewest(note))return Action::none;
  if(held.empty()){
   if(pedal)return Action::none;
   root=-1;return Action::stop;
  }
  if(root==held.top())return Action::none;
  root=held.top();return Action::retune;
 }
 Action sustain(bool down) noexcept{
  pedal=down;
  if(!down&&held.empty()&&root>=0){root=-1;return Action::stop;}
  return Action::none;
 }
};
// Keep old tracker transport semantics unchanged. Only the MIDI performance
// opts into fractional timing and whole-Pattern looping.
struct SoundTrackerClock {
 TrackerPatternTransport transport{};
 int soundingRepeat=0;
 void start(const TrackerPlayablePattern& p) noexcept{transport.start(0,p);soundingRepeat=0;}
 void stop() noexcept{transport.stop();soundingRepeat=0;}
 TrackerTransportTick tick(const TrackerPlayablePattern& p,double rate,double bpm,bool loop) noexcept{
  const int repeat=transport.repeatIndex;
  auto event=transport.tick(p,rate,bpm,true);
  if(event.startStep>=0)soundingRepeat=repeat;
  if(event.finished&&loop){
   const bool off=event.gateOff;
   // Release any held last-row note before the next cycle, even at full gate.
   const double remainder=transport.stepRemaining;
   const int oldNote=transport.activeNote,oldCount=transport.activeSubCount;
   const auto oldSubs=transport.activeSubNotes;
   transport.start(0,p);transport.stepRemaining=remainder;
   transport.activeNote=oldNote;transport.activeSubCount=oldCount;transport.activeSubNotes=oldSubs;
   event=transport.tick(p,rate,bpm,true);event.gateOff=off||oldNote>=0; soundingRepeat=0;
  }
  return event;
 }
 // Read tempo and loop controls only at the sample that can consume them.
 // No change to the original fractional step or gate counters.
 template<class Tempo,class Loop>
 TrackerTransportTick tickWithControls(const TrackerPlayablePattern& p,double rate,Tempo&& tempo,Loop&& loop) noexcept{
  const bool boundary=transport.stepRemaining<=0.;
  return tick(p,rate,boundary?tempo():120.,boundary&&loop());
 }
 double transpose(const TrackerPlayablePattern& p)const noexcept{
  return soundingRepeat>=0&&soundingRepeat<(int)p.repeatTransposes.size()?p.repeatTransposes[size_t(soundingRepeat)]:0;
 }
};
inline double soundTrackerTranspose(int note,int root,double offset) noexcept{return note-root+offset;}
// The editor stores generic OP columns as Op1 IDs. Match Song lane
// addressing, including the later Sustain Pedal column and OP LFO depths.
inline constexpr int soundTrackerOperatorParameter(int id,int op) noexcept {
 if(op<0||op>=3)return -1;
 if(id>=349&&id<370)return (id-349)%3==0?id+op:-1;
 if(id>=10&&id<=102)return (id-10)%3==0?id+op:-1;
 if(id==227||id==249||id==252||id==256||id==259||id==313||id==316||id==346||(id>=319&&id<=345&&(id-319)%3==0))return id+op;
 for(int lfo=0;lfo<3;++lfo){const int base=133+23*lfo;
  if(id>=base&&id<base+12)return (id-base)%3==0?id+op:-1;}
 return id; // explicit shared filter/LFO/global parameters
}
inline std::array<int,4> soundTrackerResourceOwners(const std::array<int,3>& flags,const std::array<int,4>& preferred) noexcept {
 std::array<int,4> result{};
 for(int resource=0;resource<4;++resource){int claimants=0;
  for(int op=0;op<3;++op)if(flags[size_t(op)]&(1<<resource))claimants|=1<<op;
  result[size_t(resource)]=trackerSongResolveOwner(claimants,preferred[size_t(resource)])-1;
 }
 return result;
}
struct SoundTrackerLane {
 std::shared_ptr<const TrackerPlayablePattern> snapshot;
 SoundTrackerClock clock;
 SoundTrackerKeys keys;
 std::array<int,128> curves{};
 std::array<bool,15> subNotes{};
 std::array<bool,370> overrideMask{};
 std::array<float,370> overrideValues{};
 int resourceFlags=0;
 const TrackerPlayableRow* polyRow=nullptr;
 std::array<TrackerPolyGateState,3> poly{};
 std::array<bool,trackerSynthSlots> polyMask{};
 std::array<float,trackerSynthSlots> polyValues{};
 uint64_t polyOrder=0;
 int velocity=100;
 float pitchTarget=0.f;
 bool direct=false;
};
}
