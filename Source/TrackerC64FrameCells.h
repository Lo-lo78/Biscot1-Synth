// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerPatternBank.h"
#include <cmath>
namespace biscot::c64tracker {
// Native hardware-frame keyframes, distinct from musical row automation.
// Values use SID units; Pitch is relative semitones or absolute MIDI.
enum FrameCellId {frameWave=1,framePitch,framePitchMode,framePulse,frameGate,frameTest,frameSync,frameRing,frameCutoff,frameCurve,frameAttack,frameDecay,frameSustain,frameRelease,frameResonance,frameFilterEnable,frameFilterPriority};
struct FrameParam {int id;const char* name;double min,max,step,initial;int synthIndex;};
inline constexpr std::array<FrameParam,17> frameParams{{
 {frameWave,"Waveform",0,8,1,2,22},
 {framePitch,"Pitch",-96,127,1,0,0},
 {framePitchMode,"Pitch Mode",0,1,1,0,0},
 {framePulse,"Pulse Width",0,4095,1,2048,31},
 {frameGate,"Gate",0,1,1,1,0},
 {frameTest,"Test Bit",0,1,1,0,100},
 {frameSync,"Sync",0,1,1,0,97},
 {frameRing,"Ring Modulation",0,1,1,0,94},
 {frameCutoff,"Filter Cutoff",-2047,2047,1,1200,108},
 {frameCurve,"Curve",-100,100,1,0,0},
 {frameAttack,"Attack",0,15,1,0,34},{frameDecay,"Decay",0,15,1,5,37},
 {frameSustain,"Sustain",0,15,1,10,40},{frameRelease,"Release",0,15,1,0,43},
 {frameResonance,"Filter Resonance",0,15,1,0,109},
 {frameFilterEnable,"Filter Enable",0,2,1,0,378},
 {frameFilterPriority,"Filter Priority",0,15,1,0,379}
}};
inline const FrameParam* frameParameter(int id){for(const auto& p:frameParams)if(p.id==id)return &p;return nullptr;}
inline double clampFrameValue(const FrameParam& p,double v){if(!std::isfinite(v))return p.initial;return std::clamp(std::round(v/p.step)*p.step,p.min,p.max);}
inline bool validFrameCell(const TrackerCell& cell){auto p=frameParameter(cell.id);return p&&std::isfinite(cell.value)&&cell.value>=p->min&&cell.value<=p->max;}
inline bool frameContinuous(int id){return id==framePitch||id==framePulse||id==frameCutoff;}
inline double frameCurveProgress(double t,double amount){
 if(std::abs(amount)<1.e-9)return 0.;
 const double span=std::clamp(std::abs(amount)/100.,.0001,1.);
 const double x=amount>0?std::clamp(t/span,0.,1.):std::clamp((t-(1.-span))/span,0.,1.);
 return x*x*(3.-2*x);
}
// Scan a sparse step's frames. Curve precedes (and applies to) continuous
// values on its row, until the next explicit keyframe of the same parameter.
// Empty frames keep state, except programmed interpolation.
inline std::vector<TrackerCell> frameCommandsAt(const TrackerStep& step,int frame){
 std::vector<TrackerCell> out;
 if(frame<0||frame>=trackerMaxStepFrames||step.frames.empty())return out;
 if(auto it=step.frames.find(frame);it!=step.frames.end())for(auto cell:it->second)if(cell.id!=frameCurve)out.push_back(cell);
 for(int id:{framePitch,framePulse,frameCutoff}){
  if(std::any_of(out.begin(),out.end(),[&](auto c){return c.id==id;}))continue;
  int from=-1,to=-1;double a=0,b=0,curve=0;
  auto it=step.frames.upper_bound(frame);
  for(auto f=it;f!=step.frames.begin();){--f;double c=0;bool found=false;for(auto val:f->second){if(val.id==frameCurve)c=val.value;if(val.id==id){a=val.value;curve=c;found=true;}}if(found){from=f->first;break;}}
  if(from<0||curve==0)continue;
  for(auto f=it;f!=step.frames.end()&&to<0;++f)for(auto val:f->second)if(val.id==id){to=f->first;b=val.value;break;}
  if(to>from)out.push_back({id,a+(b-a)*frameCurveProgress(double(frame-from)/(to-from),curve)});
 }
 return out;
}
inline int frameCountForStep(double stepFrames,double speed=1.){
 return std::clamp(int(std::ceil(stepFrames/std::clamp(speed,.25,16.)-1.e-8)),1,trackerMaxStepFrames);
}
}
