// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerPatternPlayback.h"
#include "SidMidiNoteState.h"
#include <memory>
namespace biscot {
// Independent from the editor transport and from Song. Only immutable compiled
// Patterns reach the audio thread; a selected slot is pinned for the phrase.
struct SoundTrackerBank {
 std::array<std::shared_ptr<const TrackerPlayablePattern>,TrackerPatternBank::maxPatterns> slots{};
};
inline SoundTrackerBank compileSoundTrackerBank(const TrackerPatternBank& bank){
 SoundTrackerBank out;
 for(const auto& [slot,pattern]:bank.patterns)
  if(slot>=0&&slot<TrackerPatternBank::maxPatterns)
   out.slots[size_t(slot)]=std::make_shared<const TrackerPlayablePattern>(compileTrackerPattern(pattern));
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
 int transpose(const TrackerPlayablePattern& p)const noexcept{
  return soundingRepeat>=0&&soundingRepeat<(int)p.repeatTransposes.size()?p.repeatTransposes[size_t(soundingRepeat)]:0;
 }
};
// Existing F1 Pattern OP cells address generic Op1. A performance can redirect
// those cells, without changing the saved Pattern or the other synth controls.
inline int soundTrackerParameterForOp(int index,int op) noexcept{
 if(index>=10&&index<=102&&(index-10)%3==0)return index+op;
 if(index==227||index==249||index==252||index==256||index==259)return index+op;
 for(int l=0;l<3;++l){const int b=122+l*23;if(index>=b+11&&index<=b+22&&(index-b-11)%3==0)return index+op;}
 return index;
}
inline bool soundTrackerGenericOpParameter(int index) noexcept{return soundTrackerParameterForOp(index,1)!=index;}
inline int soundTrackerTranspose(int note,int root,int offset) noexcept{return note-root+offset;}
}
