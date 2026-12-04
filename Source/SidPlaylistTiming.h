// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace biscot {
// Editing is an audition-only unlimited playback override, never a saved trim.
inline constexpr int sidEditingEnd(int storedEnd,bool editing) noexcept {return editing?-1:storedEnd;}
// Per-playlist-row overrides are independent of each row's length mode.
inline constexpr int sidTrackEnd(int modeEnd,int explicitEnd) noexcept {return explicitEnd>0?explicitEnd:modeEnd;}
inline constexpr bool sidValidTrim(int start,int end,int modeEnd) noexcept {
 const int last=sidTrackEnd(modeEnd,end);
 return start>=-1&&end>=-1&&end!=0&&(last<=0||std::max(0,start)<last);
}
inline constexpr int sidTrackDuration(int start,int end) noexcept {return end>0?std::max(0,end-std::max(0,start)):-1;}

inline std::int64_t sidLengthFrames(int milliseconds,double sampleRate) noexcept {
 return milliseconds>0?std::int64_t(std::llround(milliseconds*sampleRate/1000.)):-1;
}
inline int sidFramesToRender(std::int64_t length,std::int64_t rendered,int block) noexcept {
 return length<0?block:int(std::clamp<std::int64_t>(length-rendered,0,block));
}
}
