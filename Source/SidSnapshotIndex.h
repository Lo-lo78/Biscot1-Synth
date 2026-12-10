// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidSeekCache.h"
#include <vector>
#include <cstring>
namespace biscot {
// Single-pass, immutable, random-access snapshots. Pages unchanged since
// the previous snapshot are shared, not stored a second time. No delta chain
// must be replayed on restore. Owned by the seek worker, never the audio thread.
template<class Session> class SidSnapshotIndex {
 static constexpr size_t pageSize=4096;
 using State=typename Session::SeekState;
 using Page=std::array<uint8_t,pageSize>;
 struct Entry {double frame=0.;State state;std::vector<std::shared_ptr<const Page>> pages;size_t bytes=0;};
 std::vector<Entry> points;
 SidSeekKey key{};double step=0.;
public:
 static constexpr size_t capacity=1536; // worst case ~110 MiB, usually much less by sharing
 bool matches(const SidSeekKey& k)const noexcept{return key==k;}
 void reset(const SidSeekKey& k,double maximum=0.){if(key==k)return;points.clear();key=k;step=k.rate>0?std::max(.2,std::ceil(maximum/k.rate/double(capacity-1)/.2)*.2)*k.rate:0.;}
 // Caller must verify identical source bytes, subsong and machine controls.
 void rebindGeneration(std::uint64_t generation) noexcept {key.generation=generation;}
 double stride()const noexcept{return step;}
 size_t size()const noexcept{return points.size();}
 double lastFrame()const noexcept{return points.empty()?-1.:points.back().frame;}
 bool put(double frame,State state){
  if(state.machine.empty()||(!points.empty()&&frame<=points.back().frame))return false;
  if(points.size()>=capacity){size_t j=0;for(size_t i=0;i<points.size();i+=2){if(j!=i)points[j]=std::move(points[i]);++j;}points.resize(j);step*=2.;}
  Entry e;e.frame=frame;e.bytes=state.machine.size();const auto pages=(e.bytes+pageSize-1)/pageSize;e.pages.reserve(pages);
  for(size_t i=0;i<pages;++i){const auto off=i*pageSize,n=std::min(pageSize,e.bytes-off);const auto* data=state.machine.data()+off;
   if(!points.empty()&&i<points.back().pages.size()&&std::memcmp(data,points.back().pages[i]->data(),n)==0)e.pages.push_back(points.back().pages[i]);
   else{auto page=std::make_shared<Page>();std::memcpy(page->data(),data,n);e.pages.push_back(std::move(page));}}
  std::vector<uint8_t>().swap(state.machine);e.state=std::move(state);points.push_back(std::move(e));return true;
 }
 double closestFrame(double limit,double after=-1.)const noexcept {
  auto it=std::upper_bound(points.begin(),points.end(),limit,[](double f,const Entry& e){return f<e.frame;});if(it==points.begin())return after;--it;return it->frame>after?it->frame:after;
 }
 bool restore(Session& session,double limit,double after,double& frame)const {
  auto it=std::upper_bound(points.begin(),points.end(),limit,[](double f,const Entry& e){return f<e.frame;});if(it==points.begin())return false;--it;if(it->frame<=after)return false;
  auto state=it->state;state.machine.resize(it->bytes);for(size_t i=0;i<it->pages.size();++i){const auto off=i*pageSize;std::memcpy(state.machine.data()+off,it->pages[i]->data(),std::min(pageSize,it->bytes-off));}
  if(!session.restoreSeekState(state))return false;frame=it->frame;return true;
 }
};
}
