// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidLoopPreparation.h"
#include <vector>
namespace biscot {
// Bounded RAM-only checkpoints of the active register sequencer. The caller
// owns the audio mutex. All storage is allocated before the audio callback.
class SidTraceScrubCache {
public:
 static constexpr size_t capacity=512;
 static constexpr double intervalSeconds=.05;
 struct Point {double frame=-1.;SidMixSnapshot mix{};MultiSidTraceSession::ScrubPoint state{};};
private:
 // Allocate and value-initialize the bounded pool once, using a runtime loop.
 // A giant aggregate of nested SID snapshots can exhaust MSVC during codegen.
 std::vector<Point> points;
 SidLoopKey key{};SidMixSnapshot base{};double tempo=0.;
public:
 SidTraceScrubCache():points(capacity){}
 void clear()noexcept{key={};for(auto& p:points)p.frame=-1.;}
 bool prepare(SidLoopKey k,const SidMixSnapshot& m,double clock,double t)noexcept{
  if(!k||clock!=1.){if(key)clear();return false;}
  if(!(key==k)||base!=m||tempo!=t){clear();key=k;base=m;tempo=t;}
  return true;
 }
 void put(double frame,const SidMixSnapshot& mix,const MultiSidTraceSession& session)noexcept{
  if(!key||frame<key.start*key.rate||frame>=key.end*key.rate)return;
  const auto bucket=std::uint64_t(std::floor((frame-key.start*key.rate)/(key.rate*intervalSeconds)));
  auto& p=points[size_t(bucket%capacity)];
  // Retain the earliest point of each 50 ms bucket for backward seeks.
  if(p.frame>=0.&&p.frame<=frame&&frame-p.frame<key.rate*intervalSeconds&&std::uint64_t(std::floor((p.frame-key.start*key.rate)/(key.rate*intervalSeconds)))==bucket)return;
  p.frame=frame;p.mix=mix;session.captureScrubPoint(p.state);
 }
 const Point* closest(double target,double after=-1.)const noexcept{
  const Point* best=nullptr;for(const auto& p:points)if(p.frame>=0.&&p.frame<=target&&p.frame>after&&(!best||p.frame>best->frame))best=&p;return best;
 }
};
}
