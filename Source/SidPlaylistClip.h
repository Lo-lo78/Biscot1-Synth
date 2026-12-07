// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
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
 SidSliceContent content=SidSliceContent::normal;
 double seconds()const noexcept{return traces.empty()||!traces.front()?0.:double(traces.front()->cycles)/traces.front()->initial.clock;}
};
inline bool sidPlaylistTraceValid(const SidTraceSet& traces)noexcept{
 if(traces.empty()||traces.size()>3||!traces.front())return false;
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
 struct Item {std::string hash;unsigned song;double rate,start,end;SidMixSnapshot mix;SidTraceSet traces;size_t bytes;};
 std::vector<Item> items;size_t used=0;
 static bool sameMix(const SidMixSnapshot& a,const SidMixSnapshot& b)noexcept{for(size_t i=0;i<a.size();++i)if(sidIsMixParameter(i)&&a[i]!=b[i])return false;return true;}
public:
 static constexpr size_t limit=SidTrace::maxBytes;
 SidTraceSet find(const std::string& hash,unsigned song,double rate,double start,double end,const SidMixSnapshot& mix)const{
  if(hash.empty())return {};for(const auto& item:items)if(item.hash==hash&&item.song==song&&item.rate==rate&&item.start==start&&item.end==end&&sameMix(item.mix,mix))return item.traces;return {};
 }
 void put(const std::string& hash,unsigned song,double rate,double start,double end,const SidMixSnapshot& mix,const SidTraceSet& traces){
  if(hash.empty()||!sidPlaylistTraceMatches(traces,end-start,unsigned(traces.size()))||!find(hash,song,rate,start,end,mix).empty())return;
  size_t bytes=0;for(const auto& trace:traces){const auto n=sizeof(SidTrace)+trace->events.capacity()*sizeof(SidTraceEvent);if(n>limit-bytes)return;bytes+=n;}
  while(!items.empty()&&(used>limit-bytes||items.size()>=256)){used-=items.front().bytes;items.erase(items.begin());}
  items.push_back({hash,song,rate,start,end,mix,traces,bytes});used+=bytes;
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
}
