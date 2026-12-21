// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerPatternBank.h"
#include "TrackerParameterCatalog.h"
#include "TrackerPatternAutomation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace biscot {
// Message-thread compiled, immutable Pattern snapshot. The audio thread never
// visits the editable TrackerPatternBank/map or allocates Pattern rows.
struct TrackerPolyVoice {int note=-1; float gate=.92f; bool gateExplicit=false;
 bool claims() const noexcept{return note>=0||gateExplicit;}
};
// A full gate survives the exact next step boundary. Missing Note AND Gate
// is transparent; an explicit zero Gate owns the operator but closes it.
struct TrackerPolyGateState {
 bool claimed=false,gate=false;int note=-1;double fineTranspose=0.;double remaining=0.;unsigned generation=0;
 void begin(const TrackerPolyVoice* cell,double transpose,double duration,int fallback=-1) noexcept {
  const bool held=claimed&&gate&&remaining>=-1e-8;
  const int old=note;
  if(!cell||!cell->claims()){claimed=false;gate=false;note=-1;fineTranspose=0.;remaining=0.;return;}
  claimed=true;
  if(cell->note>=0){const double pitch=std::clamp(cell->note+transpose,0.,127.);note=int(std::lround(pitch));fineTranspose=pitch-note;}
  else if(!held){note=fallback;fineTranspose=0.;}
  gate=note>=0&&cell->gate>0;
  remaining=gate?std::max(1.,cell->gate>=1.f?std::ceil(duration):std::floor(duration*cell->gate)):0.;
  if(gate&&(!held||old!=note))++generation;
 }
 void expire() noexcept {if(gate&&remaining<=0.)gate=false;}
 void advance() noexcept {if(gate)--remaining;}
};
struct TrackerPlayableRow {
 bool poly=false;
 std::array<TrackerPolyVoice,3> polyVoices{};
 std::vector<TrackerCell> ordered;
 int note=-1;
 float gate=0.92f;
 bool pause=false;
 std::vector<int> subNotes;
 bool gateExplicit=false;
 bool holdIntoNext=false;
 std::vector<TrackerAutomatedParameter> automation;
 std::vector<int> curveIndices;
 TrackerStep nativeFrames;
};
struct TrackerPlayablePattern {
 int length=16, repeat=1;
 bool releaseArp=false,hasNotes=false;
 std::vector<double> repeatSpeeds;
 std::vector<double> repeatTransposes;
 std::vector<TrackerPlayableRow> rows;
};
inline TrackerPlayablePattern compileTrackerPattern(const TrackerPattern& pattern) {
 TrackerPlayablePattern result;
 result.length=std::clamp(pattern.length,1,1024);
 result.repeat=std::clamp(pattern.repeat,1,1000);
 result.repeatSpeeds=pattern.repeatSpeeds;
 result.repeatTransposes=pattern.repeatTransposes;
 result.releaseArp=pattern.releaseArp;
 result.rows.resize((size_t)result.length);
 std::vector<std::vector<TrackerCell>> flattened;flattened.reserve((size_t)result.length);
 for(int i=0;i<result.length;++i)flattened.push_back(trackerFlatten(pattern,i));
 auto automation=trackerCompileAllAutomation(pattern,flattened);
 for(int i=0;i<result.length;++i){
  auto& out=result.rows[(size_t)i];
  if(auto found=pattern.steps.find(i);found!=pattern.steps.end())out.nativeFrames.frames=found->second.frames;
  out.automation=std::move(automation[(size_t)i]);
  for(int a=0;a<(int)out.automation.size();++a)
   if(out.automation[(size_t)a].active())out.curveIndices.push_back(a);
  out.poly=trackerStepPoly(pattern.view(i,0));
  bool arpeggiatorEnabled=false; // Sub Notes require an earlier active Arp Mode (Lua 0.166).
  for(int tab=0;tab<3;++tab)
   for(const auto& c:pattern.view(i,tab)){
    if(out.poly && trackerPolyNote(c.id)){auto& v=out.polyVoices[size_t((c.id-3041)/2)];v.note=std::clamp(int(std::lround(c.value)),-1,127);if(v.note>=0)result.hasNotes=true;}
    if(out.poly && trackerPolyGate(c.id)){auto& v=out.polyVoices[size_t((c.id-3042)/2)];v.gate=float(std::clamp(c.value,0.,1.));v.gateExplicit=true;}
    if(!trackerCellVisible(c.id,out.poly))continue;
    if(out.ordered.size()<128)out.ordered.push_back(c);
    if(c.id==1){out.note=std::clamp((int)std::lround(c.value),0,127);result.hasNotes=true;}
    if(c.id==2){out.gate=(float)std::clamp(c.value,0.01,1.);out.gateExplicit=true;}
    if(c.id==6)out.pause=true;
    if(c.id==2022)arpeggiatorEnabled=c.value>0.5;
    if(c.id==7 && arpeggiatorEnabled && out.subNotes.size()<15)
     out.subNotes.push_back(std::clamp((int)std::lround(c.value),0,127));
   }
  // The Lua's Previous value at the next step preserves the preceding gate.
  if(!out.poly&&i+1<result.length)for(int tab=0;tab<3;++tab)
   for(const auto& c:pattern.view(i+1,tab))
    if(c.id==3 && c.value<1.5)out.holdIntoNext=true;
 }
 return result;
}
// Lua 0.166 previews a step only when that step has an explicit Note.
// Previewing a parameter-only row must not restart an unrelated held note.
// During Release no Note On is generated; only the oscillator pitch changes.
inline int trackerReleaseArpNote(const TrackerPlayablePattern& p,int step,int previous) noexcept {
 if(p.rows.empty())return previous;
 const auto& row=p.rows[(size_t)(std::clamp(step,0,p.length-1))];
 return row.note>=0?row.note:previous;
}
inline bool trackerStepHasAuditionNote(const TrackerPattern& pattern,int step){
 if(step<0 || step>=pattern.length)return false;
 for(int tab=0;tab<3;++tab)
  for(const auto& c:pattern.view(step,tab))
   if(trackerStepPoly(pattern.view(step,0))?trackerPolyNote(c.id)&&c.value>=0:c.id==1)return true;
 return false;
}
// Status 1 is a user-started complete Pattern: editing must not interrupt it.
// Status 3 is a one-step audition, which an edit is allowed to restart.
inline bool trackerCanAuditionStep(const TrackerPattern& pattern,int step,int status){
 return status!=1 && trackerStepHasAuditionNote(pattern,step);
}
struct TrackerTransportTick {int startStep=-1; bool gateOff=false, finished=false;};
class TrackerPatternTransport {
public:
 bool running=false, audition=false;
 int currentStep=-1, nextStep=0, repeatIndex=0, activeNote=-1,lastNote=-1;
 int previewLimit=0,previewPlayed=0;
 std::array<int,15> activeSubNotes{};int activeSubCount=0;
 double stepRemaining=0,stepLength=0,gateRemaining=-1;
 void start(int step,const TrackerPlayablePattern& p,bool onlyOne=false,int maxPreviewSteps=0){
  running=true;audition=onlyOne;currentStep=-1;nextStep=std::clamp(step,0,p.length-1);
  repeatIndex=0;activeNote=-1;lastNote=-1;activeSubCount=0;stepRemaining=0;stepLength=0;gateRemaining=-1;
  previewLimit=std::clamp(maxPreviewSteps,0,1024);previewPlayed=0;
 }
 void stop(){running=false;audition=false;currentStep=-1;activeNote=-1;activeSubCount=0;stepRemaining=0;stepLength=0;gateRemaining=-1;previewLimit=previewPlayed=0;}
 double stepSamples(const TrackerPlayablePattern& p,double rate,double bpm)const{
  const double speed=repeatIndex<(int)p.repeatSpeeds.size()?p.repeatSpeeds[(size_t)repeatIndex]:1.;
  // Original JSFX division_value(slider3==4) = 16, i.e. 16th notes.
  return std::max(1.,rate/((std::clamp(bpm,1.,999.)/60.)*4.*std::clamp(speed,0.25,16.)));
 }
 void gateFor(double samples,bool hold){gateRemaining=hold?-1:std::max(1.,std::floor(samples));}
 TrackerTransportTick tick(const TrackerPlayablePattern& p,double rate,double bpm,bool precise=false){
  TrackerTransportTick ev;
  if(!running)return ev;
  if(gateRemaining>0){gateRemaining-=1.;if(gateRemaining<=0){ev.gateOff=true;gateRemaining=-1;}}
  if(stepRemaining<=0){
   if(nextStep<0){ev.finished=true;running=false;return ev;}
   currentStep=nextStep;ev.startStep=currentStep;
   stepLength=stepSamples(p,rate,bpm);stepRemaining=stepLength+(precise?stepRemaining:0.);
   ++nextStep;++previewPlayed;
   if(audition || (previewLimit>0 && previewPlayed>=previewLimit))nextStep=-1;
   else if(nextStep>=p.length){
    ++repeatIndex;
    nextStep=repeatIndex<p.repeat?0:-1;
   }
  }
  stepRemaining-=1.;
  return ev;
 }
};
}
