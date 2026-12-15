// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <vector>
#include "SidSliceAutomation.h"
namespace biscot {
// Stored source-time markers; independent of Player regions and MIDI mappings.
// A completed marker is half-open [start,end); adjacent markers are legal.
struct SidFragmentSubsliceLane {int id=0;float start=0.f,end=0.f;int curve=0;double curveFrom=0.,curveTo=1.;};
inline float fragmentSubsliceLaneValue(const SidFragmentSubsliceLane& lane,double t)noexcept{if(t>=1.)return lane.end;if(t<=0.||lane.curve==0)return lane.start;const auto a=sidSliceCurve(lane.curveFrom,lane.curve),b=sidSliceCurve(lane.curveTo,lane.curve);const auto v=b>a?(sidSliceCurve(lane.curveFrom+(lane.curveTo-lane.curveFrom)*t,lane.curve)-a)/(b-a):float(t);return lane.start+(lane.end-lane.start)*v;}
inline std::array<double,2> fragmentLoopBounds(double start,double end,double ls,double le) noexcept {
 if(!(end>start))return {start,end};const double minimum=std::min(.001,end-start);
 const double a=std::clamp(std::isfinite(ls)&&ls>=0.?ls:start,start,std::max(start,end-minimum));
 return {a,std::clamp(std::isfinite(le)&&le>=0.?le:end,std::min(end,a+minimum),end)};
}
inline bool editFragmentLoop(double start,double end,double& ls,double& le,bool isEnd,double at)noexcept{
 if(!std::isfinite(at)||end-start<.001-1.e-9)return false;
 const auto b=fragmentLoopBounds(start,end,ls,le);
 if(isEnd){le=std::clamp(at,std::min(end,b[0]+.001),end);}else ls=std::clamp(at,start,std::max(start,b[1]-.001));return true;
}
struct SidFragmentSubslice {double start=0.,end=0.;std::vector<SidFragmentSubsliceLane> lanes;double loopStart=-1.,loopEnd=-1.;};
inline const SidFragmentSubsliceLane* fragmentFindLane(const SidFragmentSubslice& r,int id)noexcept{
 const auto it=std::lower_bound(r.lanes.begin(),r.lanes.end(),id,[](const auto& a,int b){return a.id<b;});return it!=r.lanes.end()&&it->id==id?&*it:nullptr;
}
inline void fragmentPutLane(SidFragmentSubslice& r,SidFragmentSubsliceLane lane){
 const auto it=std::lower_bound(r.lanes.begin(),r.lanes.end(),lane.id,[](const auto& a,int b){return a.id<b;});if(it!=r.lanes.end()&&it->id==lane.id)*it=lane;else r.lanes.insert(it,lane);
}
struct SidFragmentSubslices {
 static constexpr size_t capacity=1024;
 std::vector<SidFragmentSubslice> regions;
 int selected=-1;
 double draft=-1.;
 static constexpr double minimum=.001;
 SidFragmentSubslice* current()noexcept{return selected>=0&&selected<int(regions.size())?&regions[size_t(selected)]:nullptr;}
 bool hasLanes()const noexcept{return std::any_of(regions.begin(),regions.end(),[](const auto& r){return !r.lanes.empty();});}
 const SidFragmentSubslice* current()const noexcept{return selected>=0&&selected<int(regions.size())?&regions[size_t(selected)]:nullptr;}
 bool valid(double a,double b,double low,double high,int except=-1)const noexcept {
  if(!std::isfinite(a)||!std::isfinite(b)||a<low-1.e-9||b>high+1.e-9||b-a<minimum-1.e-9)return false;
  for(size_t i=0;i<regions.size();++i)if(int(i)!=except&&a<regions[i].end-1.e-9&&b>regions[i].start+1.e-9)return false;
  return true;
 }
 double snap(double at,double low,double high)const noexcept {
  if(!std::isfinite(at))return at;
  if(std::abs(at-low)<.00051)return low;if(std::abs(at-high)<.00051)return high;
  for(const auto& r:regions)for(double p:{r.start,r.end})if(std::abs(at-p)<.00051)return p;
  return std::clamp(std::round(at*1000.)/1000.,low,high);
 }
 bool begin(double at,double low,double high){
  at=snap(at,low,high);if(!std::isfinite(at)||at<low||at>=high)return false;
  for(const auto& r:regions)if(at>=r.start&&at<r.end)return false;
  draft=at;return true;
 }
 bool finish(double at,double low,double high){
  at=snap(at,low,high);if(draft<0||regions.size()>=capacity||!valid(draft,at,low,high))return false;
  const auto it=std::lower_bound(regions.begin(),regions.end(),draft,[](const auto& r,double x){return r.start<x;});
  selected=int(it-regions.begin());regions.insert(it,{draft,at});draft=-1.;return true;
 }
 bool boundary(bool end,double at,double low,double high){
  if(!current())return false;at=snap(at,low,high);auto r=regions[size_t(selected)];
  if(end)r.end=at;else r.start=at;
  if(!valid(r.start,r.end,low,high,selected))return false;
  // Prevent a boundary edit from jumping over another interval.
  if(selected>0&&r.start<regions[size_t(selected-1)].end-1.e-9)return false;
  if(size_t(selected+1)<regions.size()&&r.end>regions[size_t(selected+1)].start+1.e-9)return false;
  regions[size_t(selected)]=r;return true;
 }
 bool navigate(int direction)noexcept{
  const int n=selected<0?(direction>0?0:int(regions.size())-1):selected+direction;
  if(n<0||n>=int(regions.size())||!direction)return false;selected=n;return true;
 }
 bool recall()noexcept{if(current())return true;if(regions.empty())return false;selected=0;return true;}
 bool divide(int count,double low,double high){
  if(count<2||count>512||(count%2)||!std::isfinite(low)||!std::isfinite(high)||(high-low)/count<minimum-1.e-9)return false;
  regions.clear();regions.reserve(size_t(count));for(int i=0;i<count;++i)regions.push_back({low+(high-low)*i/count,i+1==count?high:low+(high-low)*(i+1)/count});selected=0;draft=-1.;return true;
 }
 bool erase(){if(!current())return false;regions.erase(regions.begin()+selected);selected=std::min(selected,int(regions.size())-1);draft=-1;return true;}
};
}
