// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <memory>
#include "SidSliceAutomation.h"
namespace biscot {
inline constexpr double sidCaptureMaxSeconds=3600., sidCaptureMinSeconds=.001;
// Edit in integer milliseconds to keep Grid, Value and the render interval in sync.
inline bool editSidFragmentBoundary(double& start,double& end,bool editEnd,double value) noexcept {
 if(!std::isfinite(value)||!std::isfinite(start)||!std::isfinite(end))return false;
 const double ms=std::round(std::clamp(value,0.,sidCaptureMaxSeconds)*1000.);
 const double old=editEnd?end:start;
 if(editEnd)end=std::clamp(ms,std::min(3600000.,std::ceil(start*1000.+1.-1.e-7)),3600000.)/1000.;
 else start=std::clamp(ms,0.,std::max(0.,std::floor(end*1000.-1.+1.e-7)))/1000.;
 return old!=(editEnd?end:start);
}
struct SidCaptureMarker {double start,end;bool saved=false;std::vector<SidSliceLane> lanes;};
template<class HasMarkers> inline int sidAdjacentCaptureRow(int row,int rows,int direction,HasMarkers has) {
 if(direction==0||row<0||row>=rows)return -1;direction=direction<0?-1:1;
 for(int i=row+direction;i>=0&&i<rows;i+=direction)if(has(i))return i;
 return -1;
}
struct SidTrace;
struct SidCaptureRegion {double start,end;bool saved=false;std::shared_ptr<const SidTrace> trace;std::vector<SidSliceLane> lanes;};
// Message thread edits, audio/seek worker reads: caller holds sidMutex.
struct SidCaptureRegions {
 std::vector<SidCaptureRegion> regions;
 int selected=-1;
 double draft=-1;
 bool loop=false;
 int editMode=0; // -1 explicit Global, 0 automatic, 1 Start, 2 End
 void clear(){regions.clear();selected=-1;draft=-1;loop=false;editMode=0;}
 SidCaptureRegion* current() noexcept{return selected>=0&&selected<int(regions.size())?&regions[size_t(selected)]:nullptr;}
 const SidCaptureRegion* current()const noexcept{return selected>=0&&selected<int(regions.size())?&regions[size_t(selected)]:nullptr;}
 void restoreMarkers(const std::vector<SidCaptureMarker>& markers,int selection,double unfinished){
  clear();for(const auto& marker:markers){if(regions.size()>=65535)break;
   if(!std::isfinite(marker.start)||!std::isfinite(marker.end)||marker.start<0||marker.end>sidCaptureMaxSeconds||marker.end-marker.start<sidCaptureMinSeconds-1.e-9||(!regions.empty()&&marker.start<regions.back().end))continue;
   regions.push_back({marker.start,marker.end,marker.saved,{},marker.lanes});
  }
  selected=std::clamp(selection,-1,int(regions.size())-1);
  if(std::isfinite(unfinished)&&unfinished>=0&&unfinished<sidCaptureMaxSeconds&&containing(unfinished)<0)draft=unfinished;
 }
 bool pending()const noexcept{return std::any_of(regions.begin(),regions.end(),[](auto& r){return !r.saved;});}
 int containing(double pos)const noexcept {auto it=std::upper_bound(regions.begin(),regions.end(),pos,[](double t,const auto& r){return t<r.start;});if(it==regions.begin())return -1;--it;return pos<it->end?int(it-regions.begin()):-1;}
 bool begin(double pos){if(!std::isfinite(pos)||pos<0||pos>=sidCaptureMaxSeconds||containing(pos)>=0)return false;draft=pos;loop=false;editMode=0;return true;}
 bool finish(double pos){
  if(draft<0||!std::isfinite(pos)||pos-draft<sidCaptureMinSeconds||pos>sidCaptureMaxSeconds||regions.size()>=65535)return false;
  for(const auto& r:regions)if(draft<r.end&&pos>r.start)return false;
  auto it=std::lower_bound(regions.begin(),regions.end(),draft,[](const auto& r,double t){return r.start<t;});
  selected=int(it-regions.begin());regions.insert(it,{draft,pos,false});draft=-1;loop=true;return true;
 }
 bool move(int direction){const int next=selected+direction;if(next<0||next>=int(regions.size())||direction==0)return false;selected=next;draft=-1;return true;}
 // Vertical navigation is relative to the real (or pending seek) playhead,
 // not to a stale selection in a gap. Inside a slice, skip that slice.
 bool moveNearest(double pos,int direction) noexcept {
  if(!std::isfinite(pos)||direction==0||regions.empty())return false;
  const auto next=std::upper_bound(regions.begin(),regions.end(),pos,[](double t,const auto& r){return t<r.start;});
  int i=int(next-regions.begin());
  if(direction<0){--i;if(i>=0&&pos<regions[size_t(i)].end)--i;}
  if(i<0||i>=int(regions.size()))return false;
  selected=i;draft=-1;return true;
 }
 // Normal seeking can leave the loop. If the destination is inside another
 // marked region, that region becomes the current one.
 void seek(double pos)noexcept{const int i=containing(pos);if(i>=0){if(i!=selected||editMode==0)editMode=1;selected=i;}else {loop=false;editMode=0;}}
 bool hasAutomation()const noexcept{return std::any_of(regions.begin(),regions.end(),[](const auto& r){return !r.lanes.empty();});}
 bool changeBoundary(bool end,double pos){auto* r=current();if(!r||!std::isfinite(pos))return false;pos=std::round(pos*1000.)/1000.;const double a=end?r->start:pos,b=end?pos:r->end;if(a<0||b>sidCaptureMaxSeconds||b-a<sidCaptureMinSeconds-1.e-9)return false;if(selected>0&&a<regions[size_t(selected-1)].end)return false;if(size_t(selected+1)<regions.size()&&b>regions[size_t(selected+1)].start)return false;if(a!=r->start||b!=r->end){r->start=a;r->end=b;r->saved=false;r->trace.reset();}return true;}
 void markSaved()noexcept{for(auto& r:regions)r.saved=true;}
};
}
