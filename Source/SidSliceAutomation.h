// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidPlayerParameters.h"
#include <vector>
#include <cmath>
#include <iterator>
namespace biscot {
inline constexpr const char* sidSliceCurveNames[]{"Square", "Linear", "Ease In", "Ease Out", "Smooth S", "Exponential", "Logarithmic"};
inline constexpr int sidSliceCurveCount=7;
inline constexpr int sidSliceDefaultCurve=0; // Square for newly created lanes
// Transport controls remain song-wide; audio controls on pages 2 through 8
// may be automated. Enumerated parameters always switch discretely.
inline constexpr bool sidSliceEligible(size_t i) noexcept {return i<sidPlayerParameters.size()&&(sidPlayerParameters[i].page>=2||i==sidNoiseCharacterIndex)&&sidIsMixParameter(i);}
// Global is read/write song settings only. Both endpoint and curve edits
// require an explicitly selected local slice.
inline constexpr bool sidSliceCurveRowsVisible(int sliceNumber) noexcept {return sliceNumber>0;}
inline constexpr bool sidSliceCanEdit(int sliceNumber,int mode,bool /*curve*/) noexcept {return sidSliceCurveRowsVisible(sliceNumber)&&mode>0;}
inline constexpr bool sidSliceDiscrete(size_t i) noexcept {return sidSliceEligible(i)&&(sidPlayerChoices(sidPlayerParameters[i])!=nullptr||(sidIsOpl(i)&&(sidPlayerParameters[i].initial==-1||(i>=sidOplFirst+oplGlobalCount&&i<sidOplDelaySend&&((i-sidOplFirst-oplGlobalCount)%oplVoiceStride==oplMute||(i-sidOplFirst-oplGlobalCount)%oplVoiceStride==oplSolo))))||(i>=sidNoiseSynthesisFirst&&i<sidWaveVolumeFirst&&((i-sidNoiseSynthesisFirst)%sidNoiseFieldCount>=4)&&((i-sidNoiseSynthesisFirst)%sidNoiseFieldCount<=7)));}
// Use the same row expansion for every page and every physical SID.
inline std::vector<size_t> sidSliceGridRows(const std::vector<size_t>& base,size_t curveFirst){
 std::vector<size_t> rows;rows.reserve(base.size()*2);
 for(auto i:base){rows.push_back(i);if(sidSliceEligible(i))rows.push_back(curveFirst+i);}
 return rows;
}
struct SidSliceLane {size_t parameter=0;float start=0,end=0;int curve=sidSliceDefaultCurve;double curveFrom=0.,curveTo=1.;};
inline float sidSliceCurve(double t,int curve) noexcept {
 t=std::clamp(t,0.,1.);
 switch(curve){case 0:return t<1.?0.f:1.f;case 2:return float(t*t);case 3:return float(t*(2.-t));case 4:return float(t*t*(3.-2.*t));case 5:return float(std::expm1(4.*t)/std::expm1(4.));case 6:return float(std::log1p(std::expm1(4.)*t)/4.);default:return float(t);}
}
// Square is a zero-order hold: keep Start until End, including discrete controls.
inline float sidSliceLaneValue(const SidSliceLane& lane,double t) noexcept {
 if(t>=1.)return lane.end;
 if(t<=0.||lane.curve==0||sidSliceDiscrete(lane.parameter))return lane.start;
 const auto a=sidSliceCurve(lane.curveFrom,lane.curve),b=sidSliceCurve(lane.curveTo,lane.curve);const auto f=b>a?(sidSliceCurve(lane.curveFrom+(lane.curveTo-lane.curveFrom)*t,lane.curve)-a)/(b-a):float(t);return lane.start+(lane.end-lane.start)*f;
}
inline bool sidValidSliceLane(const SidSliceLane& lane) noexcept {return sidSliceEligible(lane.parameter)&&std::isfinite(lane.start)&&std::isfinite(lane.end)&&lane.curve>=0&&lane.curve<sidSliceCurveCount&&std::isfinite(lane.curveFrom)&&std::isfinite(lane.curveTo)&&lane.curveFrom>=0.&&lane.curveTo<=1.&&lane.curveTo>lane.curveFrom;}
inline void sidPutSliceLane(std::vector<SidSliceLane>& lanes,SidSliceLane lane){
 if(!sidValidSliceLane(lane))return;const auto& d=sidPlayerParameters[lane.parameter];lane.start=std::clamp(lane.start,d.min,d.max);lane.end=std::clamp(lane.end,d.min,d.max);if(sidSliceDiscrete(lane.parameter)){lane.start=std::round(lane.start);lane.end=std::round(lane.end);lane.curve=0;}
 auto it=std::lower_bound(lanes.begin(),lanes.end(),lane.parameter,[](const auto& l,size_t i){return l.parameter<i;});if(it!=lanes.end()&&it->parameter==lane.parameter)*it=lane;else lanes.insert(it,lane);
}
inline const SidSliceLane* sidFindSliceLane(const std::vector<SidSliceLane>& lanes,size_t i) noexcept {auto it=std::lower_bound(lanes.begin(),lanes.end(),i,[](const auto& l,size_t j){return l.parameter<j;});return it!=lanes.end()&&it->parameter==i?&*it:nullptr;}
// A new lane starts from the song value at BOTH endpoints. Editing one
// endpoint never changes the other, including discrete Mute/Solo.
inline void sidEditSliceLane(std::vector<SidSliceLane>& lanes,size_t i,float global,float value,int mode,bool curve){
 SidSliceLane lane{i,global,global,sidSliceDefaultCurve};
 if(const auto* old=sidFindSliceLane(lanes,i))lane=*old;
 if(curve){lane.curve=int(value);lane.curveFrom=0.;lane.curveTo=1.;}else if(mode==2)lane.end=value;else lane.start=value;
 sidPutSliceLane(lanes,lane);
}
inline SidSliceLane sidCropSliceLane(const SidSliceLane& lane,double from,double to) noexcept {
 auto out=lane;out.start=sidSliceLaneValue(lane,from);out.end=sidSliceLaneValue(lane,to);
 out.curveFrom=lane.curveFrom+(lane.curveTo-lane.curveFrom)*from;out.curveTo=lane.curveFrom+(lane.curveTo-lane.curveFrom)*to;return out;
}
// All intervals are sorted, non-overlapping and half-open [start,end).
// Called from both the real-time and offline players, without allocations.
template<class Regions> const typename Regions::value_type* sidAutomationAt(const Regions& regions,double seconds) noexcept {
 auto it=std::upper_bound(regions.begin(),regions.end(),seconds,[](double t,const auto& r){return t<r.start;});if(it==regions.begin())return nullptr;--it;return seconds<it->end&&!it->lanes.empty()?&*it:nullptr;
}
template<class Regions,class Mix> void sidApplySlice(const Regions& regions,double seconds,Mix& mix) noexcept {
 if(const auto* r=sidAutomationAt(regions,seconds)){const double t=(seconds-r->start)/(r->end-r->start);for(const auto& lane:r->lanes)if(sidValidSliceLane(lane))mix[lane.parameter]=sidSliceLaneValue(lane,t);}
}
template<class Regions> int sidSliceBlock(const Regions& regions,double seconds,double secondsPerFrame,int maxFrames) noexcept {
 if(regions.empty()||secondsPerFrame<=0||maxFrames<=0)return maxFrames;
 auto it=std::upper_bound(regions.begin(),regions.end(),seconds,[](double t,const auto& r){return t<r.start;});
 double boundary=it==regions.end()?1.e30:it->start;int cap=maxFrames;
 if(it!=regions.begin()){auto prev=std::prev(it);if(seconds<prev->end){boundary=prev->end;if(std::any_of(prev->lanes.begin(),prev->lanes.end(),[](const auto& l){return l.start!=l.end&&l.curve!=0&&!sidSliceDiscrete(l.parameter);}))cap=std::min(cap,32);}}
 return int(std::clamp(std::ceil((boundary-seconds)/secondsPerFrame-1.e-9),1.,double(cap)));
}
}
