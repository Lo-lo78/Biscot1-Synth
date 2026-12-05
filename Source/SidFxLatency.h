// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
namespace biscot {
struct SidFxStartGate {
 int remaining=0;
 void reset(int latency) noexcept {remaining=std::max(0,latency);}
 int consume(int n) noexcept {const int muted=std::min(remaining,std::max(0,n));remaining-=muted;return muted;}
};
struct SidFxCrop {int offset=0,count=0;};
// Output of a chain with L samples of latency corresponds to input at t-L.
// Keep exactly the requested input interval, irrespective of block boundaries.
inline SidFxCrop sidFxCrop(std::int64_t outputStart,int n,std::int64_t inputStart,std::int64_t inputEnd,int latency) noexcept {
 const auto first=std::max(outputStart,inputStart+latency);
 const auto last=std::min(outputStart+n,inputEnd+latency);
 if(last<=first)return {};
 return {int(first-outputStart),int(last-first)};
}
}
