// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidChipCapacity.h"
#include "SidOfflineRender.h"
#include "SidCaptureRegions.h"
#include <functional>
namespace biscot {
// An immutable, independently playable SID interval. No PCM, C64 program,
// path dependency or hosted plugin state belongs to this object.
struct SidPlaylistClip {
 SidTraceSet traces;
 SidMixSnapshot mix{};
 std::vector<SidSliceLane> lanes;
 SidSliceContent content=SidSliceContent::normal;SidSongFade fade{};
 double seconds()const noexcept{return traces.empty()||!traces.front()?0.:double(traces.front()->cycles)/traces.front()->initial.clock;}
};
inline bool sidPlaylistTraceValid(const SidTraceSet& traces)noexcept{
 if(traces.empty()||traces.size()>sidMaxChips||!traces.front())return false;
 const auto& first=*traces.front();size_t bytes=0;
 if(!std::isfinite(first.initial.clock)||first.initial.clock<900000.||first.initial.clock>1100000.||!first.cycles||first.cycles>std::uint64_t(first.initial.clock*sidCaptureMaxSeconds+1.))return false;
 for(const auto& t:traces){
  if(!t||t->cycles!=first.cycles||t->initial.clock!=first.initial.clock)return false;
  if(t->events.size()>(SidTrace::maxBytes-1024)/10)return false;
  const size_t n=1024+t->events.size()*10;if(n>SidTrace::maxBytes-bytes)return false;bytes+=n;
  std::uint64_t prev=0;for(auto e:t->events){if(e.cycle<prev||e.cycle>=t->cycles||e.address>=25)return false;prev=e.cycle;}
 }
 return double(first.cycles)/first.initial.clock>=sidCaptureMinSeconds-1.e-6;
}
inline bool sidPlaylistTraceMatches(const SidTraceSet& traces,double duration,unsigned chips)noexcept{
 return traces.size()==chips&&sidPlaylistTraceValid(traces)&&std::abs(double(traces.front()->cycles)/traces.front()->initial.clock-duration)<=2./traces.front()->initial.clock;
}
// A bounded, RAM-only bank of prepared native song slices. The source key
// includes the base mix because a trace snapshot also contains DSP history.
// This bank survives song and playlist switches without writing to disk.
class SidPreparedSliceBank {
 struct Item {std::string hash;unsigned song;double rate,start,end,tempo;SidMixSnapshot mix;SidTraceSet traces;size_t bytes;};
 std::vector<Item> items;size_t used=0;
 static bool sameMix(const SidMixSnapshot& a,const SidMixSnapshot& b)noexcept{for(size_t i=0;i<a.size();++i)if(sidIsMixParameter(i)&&a[i]!=b[i])return false;return true;}
 static double tempoFor(const SidMixSnapshot& mix,double bpm)noexcept{return sidPlaybackRates(mix[sidSpeedIndex],mix[sidTempoIndex],mix[sidTempoSyncIndex]>0,bpm,mix[sidSourceBpmIndex]).tempo;}
public:
 static constexpr size_t limit=SidTrace::maxBytes;
 SidTraceSet find(const std::string& hash,unsigned song,double rate,double start,double end,const SidMixSnapshot& mix,double bpm=120.)const{
  if(hash.empty())return {};const auto tempo=tempoFor(mix,bpm);for(const auto& item:items)if(item.hash==hash&&item.song==song&&item.rate==rate&&item.start==start&&item.end==end&&item.tempo==tempo&&sameMix(item.mix,mix))return item.traces;return {};
 }
 void put(const std::string& hash,unsigned song,double rate,double start,double end,const SidMixSnapshot& mix,const SidTraceSet& traces,double bpm=120.){
  if(hash.empty()||!sidPlaylistTraceMatches(traces,end-start,unsigned(traces.size()))||!find(hash,song,rate,start,end,mix,bpm).empty())return;
  size_t bytes=0;for(const auto& trace:traces){const auto n=sizeof(SidTrace)+trace->events.capacity()*sizeof(SidTraceEvent);if(n>limit-bytes)return;bytes+=n;}
  while(!items.empty()&&(used>limit-bytes||items.size()>=256)){used-=items.front().bytes;items.erase(items.begin());}
  items.push_back({hash,song,rate,start,end,tempoFor(mix,bpm),mix,traces,bytes});used+=bytes;
 }
};
// Same C64 / register recorder as Alt+S. Apply the song's existing automation
// during the pre-roll as well, so the snapshot includes its DSP history.
// This also works for a previously captured source (no original file needed).
template<class Data>
SidTraceSet captureSidPlaylistClip(const Data& source,double rate,unsigned song,const SidMixSnapshot& base,double bpm,double start,double end,const std::vector<SidCaptureMarker>& regions,const std::function<bool()>& cancelled={}){
 if(!(std::isfinite(start)&&std::isfinite(end)&&start>=0&&end-start>=sidCaptureMinSeconds-1.e-9&&end<=sidCaptureMaxSeconds))throw std::invalid_argument("Invalid slice interval");
 std::vector<std::unique_ptr<SidTraceRecorder>> recorders;
 auto engine=std::make_unique<SidOfflineRender>(source,rate,song,base,bpm,false,1.,true);
 for(unsigned c=0;c<engine->chipCount();++c){recorders.push_back(std::make_unique<SidTraceRecorder>(std::vector<std::pair<double,double>>{{start,end}},engine->systemClock()));engine->setChipTraceRecorder(c,recorders.back().get());}
 const auto done=[&]{return std::all_of(recorders.begin(),recorders.end(),[](const auto& r){return r->complete();});};
 double position=0.;const auto maxFrames=std::uint64_t(std::ceil((end+2.)*rate/engine->playbackRate()));
 SidOfflineRender::AudioBlock discard{};
 for(std::uint64_t rendered=0;rendered<maxFrames&&!done();){
  if(cancelled&&cancelled())throw std::runtime_error("Capture cancelled");
  if(std::any_of(recorders.begin(),recorders.end(),[](const auto& r){return r->failed();}))throw std::runtime_error("Slice capture memory limit");
  const double seconds=position/rate;auto mix=base;sidApplySlice(regions,seconds,mix);engine->applyMix(mix,bpm);
  const int count=sidSliceBlock(regions,seconds,engine->playbackRate()/rate,SidOfflineRender::blockSize);
  double advanced=0.;if(!engine->renderBuses(discard,count,&advanced)||advanced<=0.)throw std::runtime_error("Slice capture failed");position+=advanced;rendered+=count;
 }
 SidTraceSet result;for(unsigned c=0;c<recorders.size();++c){engine->setChipTraceRecorder(c,nullptr);result.push_back(recorders[c]->result().front());}
 if(!sidPlaylistTraceMatches(result,end-start,engine->chipCount()))throw std::runtime_error("Invalid or oversized captured slice");
 return result;
}
inline std::vector<SidSliceLane> sidMixFullLanes(const SidMixSnapshot& base,const std::vector<SidSliceLane>& automation,bool copyFx=false){
 std::vector<SidSliceLane> out;
 for(size_t i=0;i<base.size();++i)if(sidSliceEligible(i)&&(copyFx||!sidIsFxRouting(i)))sidPutSliceLane(out,{i,base[i],base[i],0});
 for(const auto& lane:automation)if(copyFx||!sidIsFxRouting(lane.parameter))sidPutSliceLane(out,lane);
 return out;
}
// Move a range to a new timeline, retaining the curve domain when a cut
// bisects an eased ramp. Gaps of a native song get the original base mix.
inline void sidMixAppendMarkers(std::vector<SidCaptureMarker>& dst,const std::vector<SidCaptureMarker>& src,double from,double to,double dest,const SidMixSnapshot* base=nullptr,bool copyFx=false){
 if(to<=from)return;double cursor=from;
 const auto add=[&](double a,double b,const SidCaptureMarker* marker){
  if(b-a<sidCaptureMinSeconds-1.e-9)return;
  SidCaptureMarker m{dest+(a-from),dest+(b-from),false,{},marker?marker->content:SidSliceContent::normal};
  if(marker)m.fade=sidCropSliceFade(marker->fade,a-marker->start,marker->end-b);
  if(marker)for(auto lane:marker->lanes){const double span=marker->end-marker->start;lane=sidCropSliceLane(lane,std::clamp((a-marker->start)/span,0.,1.),std::clamp((b-marker->start)/span,0.,1.));if(copyFx||!sidIsFxRouting(lane.parameter))sidPutSliceLane(m.lanes,lane);}
  if(base)m.lanes=sidMixFullLanes(*base,m.lanes,copyFx);
  if(!dst.empty()&&std::abs(m.start-dst.back().end)<1.e-8)m.start=dst.back().end;
  dst.push_back(std::move(m));
 };
 for(const auto& m:src){const double a=std::max(from,m.start),b=std::min(to,m.end);if(b<=a)continue;if(base&&a>cursor)add(cursor,a,nullptr);add(a,b,&m);cursor=b;}
 if(base&&to>cursor)add(cursor,to,nullptr);
}

// A Mix is a covered timeline, with an independent slice on either side
// of every physical trace boundary. Preserve existing editable subdivisions.
inline std::vector<SidCaptureMarker> sidMixCoverMarkers(const SidMixTraceSequence& sequence,const std::vector<SidCaptureMarker>& source,const SidMixSnapshot& base){
 std::vector<SidCaptureMarker> result;int ms=0;
 for(const auto& part:sequence){
  const double start=ms/1000.;ms+=part.milliseconds;const double end=ms/1000.;
  const size_t first=result.size();sidMixAppendMarkers(result,source,start,end,start,&base,true);
  if(result.size()==first)result.push_back({start,end,false,sidMixFullLanes(base,{},false)});
  result[first].start=start;result.back().end=end;
  for(size_t i=first+1;i<result.size();++i)result[i].start=result[i-1].end;
  for(size_t i=first;i<result.size();++i){auto& marker=result[i];const SidCaptureMarker* original=nullptr;
   for(const auto& old:source)if(old.start<=marker.start+1.e-9&&old.end>=marker.end-1.e-9){original=&old;if(std::abs(old.start-marker.start)<1.e-9&&std::abs(old.end-marker.end)<1.e-9)marker.saved=old.saved;break;}
   // Hosted routing belongs to the Mix unless explicitly automated here.
   marker.lanes.erase(std::remove_if(marker.lanes.begin(),marker.lanes.end(),[original](const auto& l){return sidIsFxRouting(l.parameter)&&(!original||!sidFindSliceLane(original->lanes,l.parameter));}),marker.lanes.end());
  }
 }
 return result;
}
// Physically compact a Mix, including obsolete ripple-only markers from
// older playlists. The kept trace intervals are independent; whole parts
// are shared, partial parts are recaptured without the original SID file.
struct SidMixDeletion {SidMixTraceSequence sequence;std::vector<SidCaptureMarker> markers;int milliseconds=0,cursorMs=0;};
template<class Crop>
SidMixDeletion sidMixDeleteRange(const SidMixTraceSequence& sequence,const std::vector<SidCaptureMarker>& source,const SidMixSnapshot& base,double start,double end,Crop crop){
 SidMixDeletion out;const auto markers=sidMixCoverMarkers(sequence,source,base);
 const int cutStart=int(std::llround(start*1000.)),cutEnd=int(std::llround(end*1000.));
 if(cutStart<0||cutEnd<=cutStart)throw std::invalid_argument("Invalid Mix slice");
 int offset=0;
 for(const auto& part:sequence){
  const int finish=offset+part.milliseconds;std::vector<SidCaptureMarker> local;
  sidMixAppendMarkers(local,markers,offset/1000.,finish/1000.,0.,nullptr,true);
  int runStart=-1,runEnd=-1;
  const auto flush=[&]{if(runStart<0)return;
   if(runStart==0&&runEnd==part.milliseconds)out.sequence.push_back(part);
   else out.sequence.push_back({crop(part,runStart,runEnd,local),runEnd-runStart});
   runStart=runEnd=-1;
  };
  for(const auto& marker:markers){
   const int a=std::max(offset,int(std::llround(marker.start*1000.))),b=std::min(finish,int(std::llround(marker.end*1000.)));
   if(b<=a)continue;
   const auto keep=[&](int from,int to){if(to<=from)return;
    if(runEnd!=from-offset){flush();runStart=from-offset;}runEnd=to-offset;
    auto m=marker;const double span=marker.end-marker.start;
    if(from!=int(std::llround(marker.start*1000.))||to!=int(std::llround(marker.end*1000.)))for(auto& lane:m.lanes)lane=sidCropSliceLane(lane,std::clamp((from/1000.-marker.start)/span,0.,1.),std::clamp((to/1000.-marker.start)/span,0.,1.));
    m.start=out.milliseconds/1000.;out.milliseconds+=to-from;m.end=out.milliseconds/1000.;m.saved=false;out.markers.push_back(std::move(m));
    out.cursorMs+=std::max(0,std::min(to,cutStart)-from);
   };
   if(marker.content==SidSliceContent::ripple){flush();continue;}
   keep(a,std::min(b,cutStart));keep(std::max(a,cutEnd),b);
  }
  flush();offset=finish;
 }
 return out;
}
struct SidMixPartRange {size_t index=0;double start=0.,end=0.;};
inline SidMixPartRange sidMixPartAt(const SidMixTraceSequence& sequence,double seconds) noexcept {
 int ms=0;for(size_t i=0;i<sequence.size();++i){const double a=ms/1000.;ms+=sequence[i].milliseconds;const double b=ms/1000.;if(seconds<b||i+1==sequence.size())return {i,a,b};}return {};
}

}
