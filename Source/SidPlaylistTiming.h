// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace biscot {
inline std::int64_t sidLengthFrames(int milliseconds,double sampleRate) noexcept {
 return milliseconds>0?std::int64_t(std::llround(milliseconds*sampleRate/1000.)):-1;
}
inline int sidFramesToRender(std::int64_t length,std::int64_t rendered,int block) noexcept {
 return length<0?block:int(std::clamp<std::int64_t>(length-rendered,0,block));
}
}
