// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidChipCapacity.h"
#include <array>
#include <cstddef>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <utility>
namespace biscot {
// Full independently executed machines, not PCM or a register-only snapshot.
// This also preserves CPU, RAM, CIA, VIC, event queue and SID digital state.
struct SidSeekKey {
 std::uint64_t generation=0;
 double rate=0,tempo=1;
 std::array<double,sidMaxChips*3> pitch=[] {std::array<double,sidMaxChips*3> values{};values.fill(1.);return values;}();
 std::array<double,sidMaxChips*3> noisePitch{};
 bool operator==(const SidSeekKey&)const=default;
};
template<class Session> class SidSeekCache {
public:
 static constexpr std::size_t capacity=48;
 struct Point {double frame=0;std::unique_ptr<Session> session;};
private:
 std::array<Point,capacity> points{};
 SidSeekKey key{};
public:
 bool matches(const SidSeekKey& next)const noexcept{return key==next;}
 void reset(const SidSeekKey& next){if(key==next)return;for(auto& p:points)p={};key=next;}
 bool hasCheckpointNear(double frame,double tolerance)const noexcept {for(const auto& p:points)if(p.session&&std::abs(p.frame-frame)<=tolerance)return true;return false;}
 double closestFrame(double limit,double after=-1)const noexcept {double best=after;for(const auto& p:points)if(p.session&&p.frame<=limit&&p.frame>best)best=p.frame;return best;}
 Point take(double limit,double after=-1) noexcept {
  Point* best=nullptr;for(auto& p:points)if(p.session&&p.frame<=limit&&p.frame>after&&(!best||p.frame>best->frame))best=&p;
  if(!best)return {};Point result=std::move(*best);*best={};return result;
 }
 // When the rolling window moves forward, recycle the farthest old
 // machine instead of replaying the entire tune for every checkpoint.
 Point recycle(double target,double centre) noexcept {
  Point* farthest=nullptr;
  for(auto& p:points){if(!p.session)return {};if(!farthest||std::abs(p.frame-centre)>std::abs(farthest->frame-centre))farthest=&p;}
  if(!farthest||std::abs(farthest->frame-centre)<=std::abs(target-centre))return {};
  // Recycle a forward-usable checkpoint, even if the absolute farthest
  // machine is ahead of the target. Preserve closer checkpoints.
  Point* reusable=nullptr;
  for(auto& p:points)if(p.frame<target&&std::abs(p.frame-centre)>std::abs(target-centre)&&(!reusable||std::abs(p.frame-centre)>std::abs(reusable->frame-centre)))reusable=&p;
  if(!reusable)return {};farthest=reusable;
  Point result=std::move(*farthest);*farthest={};return result;
 }
 // Reuse a redundant point even before the bank is full, preserving earlier coverage.
 Point recycleRedundant(double target,double centre,double tolerance) noexcept {
  Point* reusable=nullptr;
  for(auto& p:points){if(!p.session||p.frame>=target||std::abs(p.frame-centre)<=std::abs(target-centre))continue;
   for(const auto& q:points)if(&p!=&q&&q.session&&q.frame<=p.frame&&p.frame-q.frame<=tolerance){if(!reusable||p.frame>reusable->frame)reusable=&p;break;}}
  if(!reusable)return {};Point result=std::move(*reusable);*reusable={};return result;
 }
 bool canPut(double frame,double centre)const noexcept {for(const auto& p:points)if(!p.session||std::abs(p.frame-centre)>=std::abs(frame-centre))return true;return false;}
 void put(Point point,double centre){
  if(!point.session)return;
  auto* slot=&points[0];for(auto& p:points){if(!p.session){slot=&p;break;}if(std::abs(p.frame-centre)>std::abs(slot->frame-centre))slot=&p;}
  // Avoid evicting a useful nearby checkpoint for a distant speculative one.
  if(slot->session&&std::abs(point.frame-centre)>std::abs(slot->frame-centre))return;
  *slot=std::move(point);
 }
};
// A second independent bank retains coarse checkpoints across the whole song.
// Local speculative points cannot evict distant history. Sessions are moved,
// never copied or serialized; the original C64 program remains in RAM.
template<class Session> class SidSeekHistory {
public:
 static constexpr std::size_t capacity=48;
 using Point=typename SidSeekCache<Session>::Point;
private:
 std::array<Point,capacity> points{};
 SidSeekKey key{};
 double spacing=0.;
 std::size_t slot(double frame)const noexcept {
  const double n=spacing>0?std::floor((frame+key.rate*.08)/spacing+.5)-1.:0.;
  return std::size_t(std::clamp(n,0.,double(capacity-1)));
 }
 double ideal(std::size_t index)const noexcept{return spacing*double(index+1)-key.rate*.08;}
public:
 bool matches(const SidSeekKey& next)const noexcept{return key==next;}
 void reset(const SidSeekKey& next,double stride){if(key==next&&spacing==stride)return;for(auto& p:points)p={};key=next;spacing=stride;}
 double closestFrame(double limit,double after=-1)const noexcept {double best=after;for(const auto& p:points)if(p.session&&p.frame<=limit&&p.frame>best)best=p.frame;return best;}
 Point take(double limit,double after=-1)noexcept {Point* best=nullptr;for(auto& p:points)if(p.session&&p.frame<=limit&&p.frame>after&&(!best||p.frame>best->frame))best=&p;if(!best)return {};Point result=std::move(*best);*best={};return result;}
 void put(Point point){if(!point.session||spacing<=0)return;const auto i=slot(point.frame);auto& old=points[i];if(!old.session||std::abs(point.frame-ideal(i))<std::abs(old.frame-ideal(i)))old=std::move(point);}
 double candidate(double centre,double maximum)const noexcept {
  if(spacing<=0)return -1.;double best=-1.,distance=0.;
  // Fill nearest missing past/future anchors; never scan beyond the song.
  for(std::size_t i=0;i<capacity;++i){const double t=ideal(i);if(t<=0||t>=maximum)continue;
   if(points[i].session&&std::abs(points[i].frame-t)<=key.rate*.1)continue;
   const double d=std::abs(t-centre)+(t>centre?spacing*.35:0.);
   if(best<0||d<distance){best=t;distance=d;}}
  return best;
 }
};
// 125 ms instead of 500 ms between prepared local points. Keep enough
// margin for the normal analog DSP warm-up performed by serviceSidSeek.
inline double sidCheckpointCandidate(double position,double rate,double /*seekSeconds*/,int offset){
 const double spacing=.125*rate;
 const double first=std::floor(position/spacing)*spacing;
 return first-offset*spacing-.08*rate;
}
// Prefer consecutive backwards and forwards jumps, not just neighbours of
// the current playhead. Repeated Left presses can immediately consume the
// next prepared machine, rather than starting from the beginning again.
inline double sidPrefetchCandidate(double centre,double rate,double seekSeconds,int index){
 const double step=std::max(.001,seekSeconds)*rate;
 const double back=std::max(0.,centre-step);
 if(index==0)return sidCheckpointCandidate(back,rate,seekSeconds,0);
 if(index==1)return sidCheckpointCandidate(centre+step,rate,seekSeconds,0);
 if(index==2)return sidCheckpointCandidate(centre,rate,seekSeconds,0);
 // Prepare an extended backwards ladder first: consecutive Left presses
 // must not run through all cached states and then restart the C64.
 // The distant reverse ladder has priority over fine neighbouring points.
 if(index<30)return sidCheckpointCandidate(std::max(0.,centre-(index-1)*step),rate,seekSeconds,0);
 if(index<34)return sidCheckpointCandidate(centre+(index-28)*step,rate,seekSeconds,0);
 if(index<42){const int k=index-34;return sidCheckpointCandidate(back,rate,seekSeconds,(k%2==0?1:-1)*(1+k/2));}
 const int k=index-42;return sidCheckpointCandidate(centre,rate,seekSeconds,(k%2==0?1:-1)*(1+k/2));
}
// Give the archive a stable spacing throughout an unknown-length tune.
// A moving playback horizon must not clear existing checkpoints.
inline double sidHistoryStride(double rate,double maximum){return std::max(1.*rate,std::ceil(maximum/rate/double(SidSeekHistory<int>::capacity))*rate);}
}
