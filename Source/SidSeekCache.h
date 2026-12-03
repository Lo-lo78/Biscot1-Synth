// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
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
 std::array<double,9> pitch{{1,1,1,1,1,1,1,1,1}};
 bool operator==(const SidSeekKey&)const=default;
};
template<class Session> class SidSeekCache {
public:
 static constexpr std::size_t capacity=8;
 struct Point {double frame=0;std::unique_ptr<Session> session;};
private:
 std::array<Point,capacity> points{};
 SidSeekKey key{};
public:
 void reset(const SidSeekKey& next){if(key==next)return;for(auto& p:points)p={};key=next;}
 bool hasCheckpointNear(double frame,double tolerance)const noexcept {for(const auto& p:points)if(p.session&&std::abs(p.frame-frame)<=tolerance)return true;return false;}
 Point take(double limit,double after=-1) noexcept {
  Point* best=nullptr;for(auto& p:points)if(p.session&&p.frame<=limit&&p.frame>after&&(!best||p.frame>best->frame))best=&p;
  if(!best)return {};Point result=std::move(*best);*best={};return result;
 }
 // When the rolling window moves forward, recycle the farthest old
 // machine instead of replaying the entire tune for every checkpoint.
 Point recycle(double target,double centre) noexcept {
  Point* farthest=nullptr;
  for(auto& p:points){if(!p.session)return {};if(!farthest||std::abs(p.frame-centre)>std::abs(farthest->frame-centre))farthest=&p;}
  if(!farthest||farthest->frame>=target||std::abs(farthest->frame-centre)<=std::abs(target-centre))return {};
  Point result=std::move(*farthest);*farthest={};return result;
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
// Five seconds maximum replay for the usual seek, with a little room for DSP warm-up.
inline double sidCheckpointCandidate(double position,double rate,int seekSeconds,int offset){
 const double spacing=std::clamp(seekSeconds,1,5)*rate;
 const double first=std::floor(position/spacing)*spacing;
 return first-offset*spacing-.08*rate;
}
}
