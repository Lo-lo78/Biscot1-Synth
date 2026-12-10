// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
namespace biscot {
inline constexpr int monitorVolumeDefault=80, monitorVolumeStep=5;
inline constexpr int monitorVolumeClamp(int value) noexcept {return std::clamp(value,0,100);}
inline constexpr float monitorVolumeGain(int value) noexcept {return float(monitorVolumeClamp(value))*.01f;}
// Audio-thread-only state. No latency, allocation, locks, or gain detector.
class MonitorVolumeRamp {
 float current=1.f,target=1.f,increment=0.f;
 int remaining=0,rampFrames=1;
public:
 void prepare(double rate,int level) noexcept {rampFrames=std::max(1,int(rate*.005));reset(level);}
 void reset(int level) noexcept {current=target=monitorVolumeGain(level);remaining=0;increment=0.f;}
 void setTarget(int level) noexcept {
  const float next=monitorVolumeGain(level);if(next==target)return;
  target=next;remaining=rampFrames;increment=(target-current)/float(remaining);
 }
 float next() noexcept {if(remaining>0){current+=increment;if(--remaining==0)current=target;}return current;}
 bool settled()const noexcept{return remaining==0;}
 float gain()const noexcept{return current;}
};
}
