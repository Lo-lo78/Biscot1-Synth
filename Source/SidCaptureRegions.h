// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include <memory>
#include <utility>
#include "SidSliceAutomation.h"
#include "SidSliceContent.h"
#include "SidSongFade.h"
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
struct SidCaptureMarker {double start,end;bool saved=false;std::vector<SidSliceLane> lanes;SidSliceContent content=SidSliceContent::normal;SidSongFade fade{};};
template<class HasMarkers> inline int sidAdjacentCaptureRow(int row,int rows,int direction,HasMarkers has) {
 if(direction==0||row<0||row>=rows)return -1;direction=direction<0?-1:1;
 for(int i=row+direction;i>=0&&i<rows;i+=direction)if(has(i))return i;
 return -1;
}
struct SidTrace;
struct SidCaptureRegion {double start,end;bool saved=false;std::shared_ptr<const SidTrace> trace;std::vector<SidSliceLane> lanes;
 // Transient register sources: never serialized with the playlist.
 std::vector<std::shared_ptr<const SidTrace>> previewTraces;std::uint64_t previewGeneration=0;double previewRate=0.;
 SidSliceContent content=SidSliceContent::normal;SidSongFade fade{};
};
// Message thread edits, audio/seek worker reads: caller holds sidMutex.
struct SidSliceClipboard {double duration=0.;std::vector<SidSliceLane> lanes;SidSongFade fade{};};
inline constexpr int sidSliceScrubStepMs=200, sidSliceScrubMinMs=100, sidSliceScrubMaxMs=5000;
inline constexpr bool sidValidSliceScrubStep(int ms) noexcept {return ms>=sidSliceScrubMinMs&&ms<=sidSliceScrubMaxMs;}
// Preserve the editing cursor, with End represented by the last playable frame.
inline std::int64_t sidSliceRetainedFrame(double start,double end,double anchor,double rate) noexcept {
 if(!(rate>0.)||!std::isfinite(rate)||!std::isfinite(anchor)||!std::isfinite(start)||!std::isfinite(end)||end<=start)return -1;
 const auto first=std::int64_t(std::ceil(start*rate-1.e-7)),last=std::int64_t(std::ceil(end*rate-1.e-7))-1;
 if(first>last)return -1;
 return std::clamp<std::int64_t>(std::llround(std::clamp(anchor,start,end)*rate),first,last);
}
inline std::int64_t sidSliceScrubFrame(double start,double end,std::int64_t current,int deltaMs,double rate) noexcept {
 if(!(rate>0.)||!std::isfinite(rate)||!std::isfinite(start)||!std::isfinite(end)||end<=start||deltaMs==0)return -1;
 const auto first=std::int64_t(std::ceil(start*rate-1.e-7)),last=std::int64_t(std::ceil(end*rate-1.e-7))-1;
 if(first>last||current<first||current>last)return -1;
 return std::clamp<std::int64_t>(current+std::llround(deltaMs*rate/1000.),first,last);
}
// Keep the editing cursor at the exact right edge, but start the audible
// audition slightly earlier. A one-frame audition would immediately wrap
// to Start before the listener could hear the tail.
inline std::int64_t sidSliceAuditionFrame(std::int64_t first,std::int64_t last,std::int64_t target,int direction,double rate) noexcept {
 if(direction<0&&target==last&&rate>0.)return std::max<std::int64_t>(first,last-std::llround(rate*.12));
 return target;
}
struct SidCaptureRegions {
 std::vector<SidCaptureRegion> regions;
 int selected=-1;
 int mergeAnchor=-1; // transient keyboard range, never serialized
 void clearMergeSelection() noexcept {mergeAnchor=-1;}
 double draft=-1;
 double scrubAnchor=-1; // session-only manual seek return point, in source seconds
 double sliceScrubCursor=-1; // fixed manual cursor; independent of audible loop wrapping
 double endCursor=-1; // exact boundary while paused after Jump to End; not serialized
 bool loop=false;
 bool editPinned=false; // explicit Alt+Q/W context survives page changes and playback
 int editMode=0; // -1 explicit Global, 0 automatic, 1 Start, 2 End
 struct Recall {int selection=-1,mode=0;bool loop=false;};
 Recall recall()const noexcept {
  if(!current()||draft>=0||editMode<0||(!loop&&editMode<=0))return {};
  return {selected,editMode==2?2:1,loop&&current()->content!=SidSliceContent::ripple};
 }
 void restoreRecall(Recall memory)noexcept {clearMergeSelection();
  if(memory.mode<=0||memory.selection<0||memory.selection>=int(regions.size())||draft>=0){editMode=0;editPinned=false;loop=false;return;}
  selected=memory.selection;editMode=memory.mode==2?2:1;editPinned=true;loop=memory.loop&&current()->content!=SidSliceContent::ripple;
 }
 void clear(){clearMergeSelection();regions.clear();selected=-1;draft=-1;scrubAnchor=-1;sliceScrubCursor=-1;endCursor=-1;loop=false;editMode=0;editPinned=false;}
 SidCaptureRegion* current() noexcept{return selected>=0&&selected<int(regions.size())?&regions[size_t(selected)]:nullptr;}
 const SidCaptureRegion* current()const noexcept{return selected>=0&&selected<int(regions.size())?&regions[size_t(selected)]:nullptr;}
 void restoreMarkers(const std::vector<SidCaptureMarker>& markers,int selection,double unfinished){
  clear();for(const auto& marker:markers){if(regions.size()>=65535)break;
   if(!std::isfinite(marker.start)||!std::isfinite(marker.end)||marker.start<0||marker.end>sidCaptureMaxSeconds||marker.end-marker.start<sidCaptureMinSeconds-1.e-9||(!regions.empty()&&marker.start<regions.back().end))continue;
   regions.push_back({marker.start,marker.end,marker.saved,{},marker.lanes});regions.back().content=marker.content;regions.back().fade=marker.fade;
   if(marker.content==SidSliceContent::silence){regions.back().content=SidSliceContent::normal;sidPutSliceLane(regions.back().lanes,{sidMasterVolumeIndex,0.f,0.f,0});}
  }
  selected=std::clamp(selection,-1,int(regions.size())-1);
  if(std::isfinite(unfinished)&&unfinished>=0&&unfinished<sidCaptureMaxSeconds&&containing(unfinished)<0)draft=unfinished;
 }
 // Delete only the confirmed region; playback can have changed selection meanwhile.
 bool erase(int index,double start,double end){clearMergeSelection();
  if(draft>=0||index<0||index>=int(regions.size())||regions[size_t(index)].start!=start||regions[size_t(index)].end!=end)return false;
  regions.erase(regions.begin()+index);selected=std::min(index,int(regions.size())-1);sliceScrubCursor=-1;loop=false;editMode=-1;editPinned=false;endCursor=-1;return true;
 }
 std::int64_t scrubReturnFrame(double rate,std::int64_t minimum,std::int64_t maximum) const noexcept {
  if(scrubAnchor<0||!std::isfinite(scrubAnchor)||!(rate>0)||!std::isfinite(rate))return -1;
  return std::clamp<std::int64_t>(std::llround(scrubAnchor*rate),minimum,maximum);
 }
 // Clipboard selection is an explicit editing context, independent of the
 // transport and of a separate unfinished Start. Navigation pins the existing
 // completed interval; merely setting a new Start does not select an old one.
 const SidCaptureRegion* clipboardRegion() const noexcept {
  return editMode>0&&(draft<0||editPinned)?current():nullptr;
 }
 // Copy automation, not the register trace from a different time/song.
 bool copySelected(SidSliceClipboard& destination) const {
  const auto* r=clipboardRegion();if(!r)return false;destination={r->end-r->start,r->lanes,r->fade};return true;
 }
 // Split only the selected completed region. Crop the automation and fade
 // domains so a structural edit does not restart a curve at the new boundary.
 bool splitSelected(double position){clearMergeSelection();
  const auto* original=clipboardRegion();
  if(!original||draft>=0||!std::isfinite(position)||regions.size()>=65535)return false;
  const double at=std::round(position*1000.)/1000.;
  const double a=original->start,b=original->end;
  if(at-a<sidCaptureMinSeconds-1.e-9||b-at<sidCaptureMinSeconds-1.e-9)return false;
  const auto crop=[&](double start,double end){
   SidCaptureRegion part{start,end,false,{}, {}};part.content=original->content;
   part.fade=sidCropSliceFade(original->fade,start-a,b-end);
   for(const auto& lane:original->lanes)sidPutSliceLane(part.lanes,sidCropSliceLane(lane,(start-a)/(b-a),(end-a)/(b-a)));
   return part;
  };
  auto left=crop(a,at),right=crop(at,b);
  // Insert before replacing the old region; allocation failure leaves it intact.
  regions.insert(regions.begin()+selected+1,std::move(right));
  regions[size_t(selected)]=std::move(left);++selected;
  editPinned=true;editMode=1;loop=current()->content!=SidSliceContent::ripple;
  scrubAnchor=at;sliceScrubCursor=loop?at:-1.;endCursor=-1.;return true;
 }
 enum class PasteResult {ok,empty,invalid,overlap,noMixSlice,shortRemainder,capacity};
 // The transport can report a frame immediately to either side of an exact
 // marker. Keep that boundary instead of rounding it into another slice.
 double settingsPasteStart(double position,double rate)const noexcept {
  if(!std::isfinite(position)||position<0.||!(rate>0.)||!std::isfinite(rate))return -1.;
  const double tolerance=1./rate+1.e-9;
  double nearest=position, distance=tolerance;
  for(const auto& r:regions)for(double boundary:{r.start,r.end}){
   const double d=std::abs(position-boundary);if(d<=distance){nearest=boundary;distance=d;}
  }
  return distance<tolerance?nearest:std::round(position*1000.)/1000.;
 }
 PasteResult paste(const SidSliceClipboard& clip,double start){clearMergeSelection();
  if(clip.duration<sidCaptureMinSeconds-1.e-9||!std::isfinite(clip.duration))return PasteResult::empty;
  if(!std::isfinite(start)||start<0)return PasteResult::invalid;
  if(regions.size()>=65535)return PasteResult::capacity;
  // An explicit successful paste supersedes an unfinished Start. Validation
  // never alters it, so a failed paste cannot destroy a pending capture.
  double end=start+clip.duration;
  // Snap only floating-point roundoff, never real overlaps or gaps.
  for(const auto& r:regions){if(std::abs(start-r.end)<1.e-9)start=r.end;if(std::abs(end-r.start)<1.e-9)end=r.start;}
  if(end>sidCaptureMaxSeconds+1.e-9||end-start<sidCaptureMinSeconds-1.e-9)return PasteResult::invalid;
  for(const auto& r:regions)if(start<r.end&&end>r.start)return PasteResult::overlap;
  auto it=std::lower_bound(regions.begin(),regions.end(),start,[](const auto& r,double t){return r.start<t;});
  const int index=int(it-regions.begin());regions.insert(it,{start,std::min(end,sidCaptureMaxSeconds),false,{},clip.lanes});regions[size_t(index)].fade=clip.fade;selected=index;draft=-1;sliceScrubCursor=-1;endCursor=-1;loop=true;editMode=1;return PasteResult::ok;
 }
 // Overlay the settings on existing Mix material without moving any source audio.
 // A physical source boundary is always a marker boundary; never merge it.
 PasteResult pasteMixSettings(const SidSliceClipboard& clip,double start){clearMergeSelection();
  if(!std::isfinite(clip.duration)||clip.duration<sidCaptureMinSeconds-1.e-9)return PasteResult::empty;
  if(!std::isfinite(start)||start<0)return PasteResult::invalid;
  for(const auto& r:regions)if(std::abs(start-r.start)<1.e-9){start=r.start;break;}
  const int index=containing(start);if(index<0)return PasteResult::noMixSlice;
  const auto& original=regions[size_t(index)];double end=start+clip.duration;
  if(std::abs(end-original.end)<1.e-9)end=original.end;
  if(end>original.end||original.content!=SidSliceContent::normal)return PasteResult::overlap;
  const bool left=start>original.start,right=end<original.end;
  if((left&&start-original.start<sidCaptureMinSeconds-1.e-9)||(right&&original.end-end<sidCaptureMinSeconds-1.e-9))return PasteResult::shortRemainder;
  if(regions.size()+size_t(left)+size_t(right)>65535)return PasteResult::capacity;
  auto cropped=[&](double a,double b){SidCaptureRegion r{a,b,false,{}, {}};r.content=original.content;r.fade=sidCropSliceFade(original.fade,a-original.start,original.end-b);for(const auto& lane:original.lanes)sidPutSliceLane(r.lanes,sidCropSliceLane(lane,(a-original.start)/(original.end-original.start),(b-original.start)/(original.end-original.start)));return r;};
  std::vector<SidCaptureRegion> replacement;if(left)replacement.push_back(cropped(original.start,start));
  replacement.push_back({start,end,false,{},clip.lanes});replacement.back().fade=clip.fade;if(right)replacement.push_back(cropped(end,original.end));
  auto next=regions;auto at=next.erase(next.begin()+index);next.insert(at,replacement.begin(),replacement.end());regions.swap(next);
  selected=index+int(left);draft=-1;sliceScrubCursor=-1;endCursor=-1;loop=true;editMode=1;editPinned=true;return PasteResult::ok;
 }
 bool setContent(int index,double start,double end,SidSliceContent mode){clearMergeSelection();
  if(draft>=0||index<0||index>=int(regions.size())||regions[size_t(index)].start!=start||regions[size_t(index)].end!=end||mode==SidSliceContent::normal)return false;
  selected=index;sliceScrubCursor=-1;auto& r=regions[size_t(index)];
  if(mode==SidSliceContent::silence){r.content=SidSliceContent::normal;sidPutSliceLane(r.lanes,{sidMasterVolumeIndex,0.f,0.f,0});editMode=1;editPinned=true;loop=true;}
  else{r.content=mode;leaveSlice();}endCursor=-1;return true;
 }
 bool editRange(int index,double oldStart,double oldEnd,double start,double end){clearMergeSelection();
  if(!std::isfinite(start)||!std::isfinite(end))return false;
  if(start!=oldStart){
   // A previous slice can have an exact legacy sub-millisecond End.
   if(index>0&&index<int(regions.size())&&std::abs(start-regions[size_t(index-1)].end)<=.0005)start=regions[size_t(index-1)].end;
   else start=std::round(start*1000.)/1000.;
  }if(end!=oldEnd)end=adjacentEnd(end);
  if(start<0||end>sidCaptureMaxSeconds||end-start<sidCaptureMinSeconds-1.e-9)return false;
  if(index==-2){if(draft<0||draft!=oldStart||regions.size()>=65535)return false;}
  else if(index<0||index>=int(regions.size())||regions[size_t(index)].start!=oldStart||regions[size_t(index)].end!=oldEnd)return false;
  if(index>=0&&((index>0&&start<regions[size_t(index-1)].end)||(size_t(index+1)<regions.size()&&end>regions[size_t(index+1)].start)))return false;
  for(int i=0;i<int(regions.size());++i)if(i!=index&&start<regions[size_t(i)].end&&end>regions[size_t(i)].start)return false;
  if(index==-2){draft=start;if(!finish(end)){draft=oldStart;return false;}}
  else{auto& region=regions[size_t(index)];if(start!=region.start||end!=region.end){region.start=start;region.end=end;region.saved=false;region.trace.reset();region.previewTraces.clear();region.previewGeneration=0;region.previewRate=0.;}selected=index;
   // Keep an unrelated unfinished Start. If the confirmed resize covers it,
   // it is no longer a valid new interval; discard only that unfinished marker.
   if(draft>=start&&draft<end)draft=-1;
  }
  sliceScrubCursor=-1;loop=current()->content!=SidSliceContent::ripple;editMode=1;editPinned=true;endCursor=-1;return true;
 }
 bool hasContentEdits() const noexcept {return std::any_of(regions.begin(),regions.end(),[](const auto& r){return r.content!=SidSliceContent::normal;});}
 bool pending()const noexcept{return std::any_of(regions.begin(),regions.end(),[](auto& r){return !r.saved&&r.content==SidSliceContent::normal;});}
 int containing(double pos)const noexcept {auto it=std::upper_bound(regions.begin(),regions.end(),pos,[](double t,const auto& r){return t<r.start;});if(it==regions.begin())return -1;--it;return pos<it->end?int(it-regions.begin()):-1;}
 // A loop or explicitly pinned slice owns the boundary edit even while
 // the audible playhead is wrapping or waiting for a seek. A stale selection
 // in Global mode must not intercept the creation of a new slice in a gap.
 int boundaryRegion(double anchor,bool end=false) const noexcept {
  if(draft>=0)return -1;
  if(end){const auto it=std::lower_bound(regions.begin(),regions.end(),anchor-.0005,[](const auto& r,double t){return r.start<t;});if(it!=regions.end()&&it!=regions.begin()&&std::abs(it->start-anchor)<=.0005&&(!current()||!loop||selected==int(it-regions.begin())||selected==int(it-regions.begin())-1))return int(it-regions.begin())-1;}
  if(current()&&(loop||(editPinned&&editMode>0)))return selected;
  return containing(anchor);
 }
 // Ctrl+Q/W target selection is separate from the transport's Global state.
 // A complete explicitly selected slice owns both edges, even during a seek.
 // An unfinished Start may still be closed exactly at a following Start, the
 // deliberate adjacent-capture workflow. A stale draft cannot otherwise hide
 // an existing interval under the playhead or the explicit selection.
 // -2: pending Start; -1: free position; >=0: completed interval.
 int markerBoundaryTarget(double anchor,bool end) const noexcept {
  const int explicitIndex=current()&&(editMode>0||loop)?selected:-1;
  if(draft>=0&&end){
   const auto next=std::lower_bound(regions.begin(),regions.end(),anchor-.0005,[](const auto& r,double t){return r.start<t;});
   if(next!=regions.end()&&std::abs(next->start-anchor)<=.0005&&next->start-draft>=sidCaptureMinSeconds-1.e-9&&
      std::none_of(regions.begin(),regions.end(),[&](const auto& r){return draft<r.end&&next->start>r.start;}))return -2;
  }
  if(explicitIndex>=0)return explicitIndex;
  const int at=containing(anchor);if(at>=0)return at;
  if(draft>=0)return -2;
  // At an exclusive End, Ctrl+Q can start an adjacent new slice; Ctrl+W
  // can still reopen the preceding completed interval.
  if(end){const auto previous=std::lower_bound(regions.begin(),regions.end(),anchor,[](const auto& r,double t){return r.end<t;});if(previous!=regions.end()&&std::abs(previous->end-anchor)<=1.e-9)return int(previous-regions.begin());}
  return -1;
 }
 // End is exclusive. Preserve the exact boundary, including legacy sub-ms markers.
 double adjacentStart(double seconds,double anchor) const noexcept {
  if(seconds==anchor&&containing(anchor)<0){auto it=std::lower_bound(regions.begin(),regions.end(),anchor,[](const auto& r,double t){return r.end<t;});if(it!=regions.end()&&it->end==anchor)return anchor;}
  return std::round(seconds*1000.)/1000.;
 }
 double adjacentEnd(double seconds) const noexcept {
  const auto it=std::lower_bound(regions.begin(),regions.end(),seconds-.0005,[](const auto& r,double t){return r.start<t;});
  if(it!=regions.end()&&std::abs(it->start-seconds)<=.0005)return it->start;
  return std::round(seconds*1000.)/1000.;
 }
 double jumpEnd() noexcept {clearMergeSelection();const auto* r=current();if(!r)return -1.;sliceScrubCursor=-1;loop=false;editMode=0;editPinned=false;endCursor=r->end;return endCursor;}
 bool begin(double pos){clearMergeSelection();if(!std::isfinite(pos)||pos<0||pos>=sidCaptureMaxSeconds||containing(pos)>=0)return false;draft=pos;sliceScrubCursor=-1;endCursor=-1;loop=false;editMode=0;editPinned=false;return true;}
 bool finish(double pos){clearMergeSelection();
  if(draft<0||!std::isfinite(pos)||pos-draft<sidCaptureMinSeconds-1.e-9||pos>sidCaptureMaxSeconds||regions.size()>=65535)return false;
  for(const auto& r:regions)if(draft<r.end&&pos>r.start)return false;
  auto it=std::lower_bound(regions.begin(),regions.end(),draft,[](const auto& r,double t){return r.start<t;});
  selected=int(it-regions.begin());regions.insert(it,{draft,pos,false});draft=-1;sliceScrubCursor=-1;loop=true;return true;
 }
 // Navigation is not cancellation of an unfinished slice. Pin the exact
 // destination Start for a pending capture, independently of audio playback.
 void selectForNavigation(int index) noexcept {
  clearMergeSelection();selected=index;sliceScrubCursor=draft>=0?regions[size_t(index)].start:-1.;endCursor=-1;
 }
 // Shift navigation extends (or contracts) an anchored contiguous range.
 bool extendMergeSelection(int direction) noexcept {
  if(!clipboardRegion()||draft>=0||direction==0)return false;
  const int next=selected+(direction<0?-1:1);
  if(next<0||next>=int(regions.size()))return false;
  const int left=std::min(selected,next),right=std::max(selected,next);
  if(std::abs(regions[size_t(left)].end-regions[size_t(right)].start)>1.e-9)return false;
  const int anchor=mergeAnchor>=0?mergeAnchor:selected;
  selectForNavigation(next);mergeAnchor=anchor;
  loop=loop&&current()->content!=SidSliceContent::ripple;editMode=1;editPinned=true;scrubAnchor=current()->start;
  return true;
 }
 std::pair<int,int> mergeRange() const noexcept {
  if(!clipboardRegion()||draft>=0||mergeAnchor<0||mergeAnchor>=int(regions.size()))return {-1,-1};
  return {std::min(mergeAnchor,selected),std::max(mergeAnchor,selected)};
 }
 bool mergeSelected() {
  const auto [first,last]=mergeRange();if(first<0||last<=first)return false;
  const auto content=regions[size_t(first)].content;
  for(int i=first+1;i<=last;++i)if(std::abs(regions[size_t(i-1)].end-regions[size_t(i)].start)>1.e-9||regions[size_t(i)].content!=content)return false;
  auto& left=regions[size_t(first)];left.end=regions[size_t(last)].end;
  left.saved=false;left.trace.reset();left.previewTraces.clear();left.previewGeneration=0;left.previewRate=0.;
  // Retain the left automation lanes and fade unchanged; their normalized
  // curve domain now spans the new duration. Right-side settings are removed.
  regions.erase(regions.begin()+first+1,regions.begin()+last+1);
  selected=first;clearMergeSelection();editMode=1;editPinned=true;loop=loop&&current()->content!=SidSliceContent::ripple;
  scrubAnchor=current()->start;sliceScrubCursor=-1;endCursor=-1;return true;
 }
 // Explicit UI navigation must not depend on an asynchronously prepared playhead.
 bool navigate(double position,int direction,bool exactEnd=false) noexcept {
  if(!moveFromPlayhead(position,direction,exactEnd))return false;
  loop=loop&&current()->content!=SidSliceContent::ripple;editMode=1;editPinned=true; scrubAnchor=current()->start;return true;
 }
 bool move(int direction){const int next=selected+direction;if(next<0||next>=int(regions.size())||direction==0)return false;selectForNavigation(next);return true;}
 // Vertical navigation is relative to the real (or pending seek) playhead,
 // not to a stale selection in a gap. Inside a slice, skip that slice.
 bool moveNearest(double pos,int direction) noexcept {
  if(!std::isfinite(pos)||direction==0||regions.empty())return false;
  const auto next=std::upper_bound(regions.begin(),regions.end(),pos,[](double t,const auto& r){return t<r.start;});
  int i=int(next-regions.begin());
  if(direction<0){--i;if(i>=0&&pos<regions[size_t(i)].end)--i;}
  if(i<0||i>=int(regions.size()))return false;
  selectForNavigation(i);return true;
 }
 // The audition loop can wrap independently of the user's manual cursor.
 double scrubPosition(double playhead) const noexcept {
  const auto* r=current();return (loop||draft>=0)&&r&&sliceScrubCursor>=r->start&&sliceScrubCursor<r->end?sliceScrubCursor:playhead;
 }
 // When outside, enter the closest playable slice in the requested direction.
 int scrubEntry(double pos,int direction) const noexcept {
  if(!std::isfinite(pos)||direction==0)return -1;
  if(direction<0){for(int i=int(regions.size())-1;i>=0;--i)if(regions[size_t(i)].end<=pos&&regions[size_t(i)].content!=SidSliceContent::ripple)return i;}
  else for(int i=0;i<int(regions.size());++i)if(regions[size_t(i)].start>=pos&&regions[size_t(i)].content!=SidSliceContent::ripple)return i;
  return -1;
 }
 // An exact jump-to-end belongs outside the previous interval, even if the
 // next slice begins at that same boundary. It must remain reachable.
 bool moveFromPlayhead(double pos,int direction,bool atExclusiveEnd=false) noexcept {
  // An explicit editing selection owns Previous/Next even if transport is
  // stopped, the audition loop is off or its asynchronous seek is pending.
  // Global and an exclusive End jump still navigate relative to the cursor.
  if((!atExclusiveEnd||editPinned)&&current()&&(loop||(draft<0&&editMode>0)))return move(direction<0?-1:direction>0?1:0);
  if(direction>0&&(atExclusiveEnd||!loop)){auto it=std::lower_bound(regions.begin(),regions.end(),pos,[](const auto& r,double t){return r.start<t;});if(it!=regions.end()&&(atExclusiveEnd||it->start==pos)){selectForNavigation(int(it-regions.begin()));return true;}}
  if(loop&&current())return move(direction);
  return moveNearest(pos,direction);
 }
 // Normal seeking can leave the loop. If the destination is inside another
 // marked region, that region becomes the current one.
 // Free Mix transport, but never a global parameter editing context.
 void selectMixPosition(double pos)noexcept{
  leaveSlice();if(regions.empty())return;
  const int index=containing(pos);selected=index>=0?index:(pos>=regions.back().end?int(regions.size())-1:0);
  editMode=1;editPinned=false;
 }
 void leaveSlice() noexcept {clearMergeSelection();loop=false;editMode=-1;editPinned=false;sliceScrubCursor=-1;endCursor=-1;}
 void seek(double pos)noexcept{sliceScrubCursor=-1;endCursor=-1;const int i=containing(pos);if(i>=0){if(i!=selected){clearMergeSelection();editPinned=false;editMode=1;}else if(editMode==0)editMode=1;selected=i;}else {clearMergeSelection();loop=false;editMode=0;editPinned=false;}}
 bool hasAutomation()const noexcept{return std::any_of(regions.begin(),regions.end(),[](const auto& r){return !r.lanes.empty();});}
 bool changeBoundary(bool end,double pos){clearMergeSelection();auto* r=current();if(!r||!std::isfinite(pos))return false;pos=end?adjacentEnd(pos):std::round(pos*1000.)/1000.;const double a=end?r->start:pos,b=end?pos:r->end;if(a<0||b>sidCaptureMaxSeconds||b-a<sidCaptureMinSeconds-1.e-9)return false;if(selected>0&&a<regions[size_t(selected-1)].end)return false;if(size_t(selected+1)<regions.size()&&b>regions[size_t(selected+1)].start)return false;if(a!=r->start||b!=r->end){sliceScrubCursor=-1;r->start=a;r->end=b;r->saved=false;r->trace.reset();r->previewTraces.clear();r->previewGeneration=0;r->previewRate=0.;}return true;}
 void markSaved()noexcept{for(auto& r:regions)r.saved=true;}
};
}
