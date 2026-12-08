// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <stdexcept>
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

// Cue markers are absolute source positions, independent of slice selection.
inline constexpr int sidCueBankCount=100, sidCueBankSize=10;
inline constexpr int sidCueNumber(int bank,int slot) noexcept {
 return bank>=0&&bank<sidCueBankCount&&slot>=1&&slot<=sidCueBankSize?bank*sidCueBankSize+slot:0;
}
inline constexpr int sidCueNextBank(int bank,int direction) noexcept {
 return std::clamp(bank+(direction>0?1:direction<0?-1:0),0,sidCueBankCount-1);
}
inline bool sidCuePositionValid(double seconds) noexcept {return std::isfinite(seconds)&&seconds>=0.&&seconds<=86400.;}
inline constexpr bool sidRecallOnSelection(bool requested,bool enabled,bool restoreSession) noexcept {return requested&&(enabled||restoreSession);}
// Intro and Tail compact into the first two available information shortcuts.
inline constexpr int sidPauseInfoKind(int digit,std::int64_t intro,std::int64_t tail) noexcept {
 return digit==6?(intro>0?1:tail>0?2:0):digit==7&&intro>0&&tail>0?2:0;
}

// Transport recall uses source seconds, not host samples, so a saved cursor
// survives changes of host sample rate. The exclusive End is a valid edit
// position, but is never a playable source frame.
inline std::int64_t sidRecallFrame(double seconds,double rate,int startMs,std::int64_t endFrame) noexcept {
 if(!std::isfinite(rate)||rate<=0.||rate>192000.||!std::isfinite(seconds)||seconds<0.)return -1;
 const auto maximum=endFrame>=0?endFrame:std::int64_t(rate*24*60*60);
 const auto minimum=std::min(maximum,std::int64_t(std::llround(std::max(0,startMs)*rate/1000.)));
 const auto bounded=std::clamp(seconds,0.,double(maximum)/rate);
 return std::clamp<std::int64_t>(std::llround(bounded*rate),minimum,maximum);
}
inline bool sidAtPlaybackEnd(double frame,std::int64_t endFrame) noexcept {
 return endFrame>=0&&frame>=double(endFrame)-1.e-7;
}

// Decimal seconds, exact to milliseconds. Reject overflow or excess precision.
inline std::optional<std::int64_t> sidParsePauseMilliseconds(std::string_view text) noexcept {
 constexpr auto max=std::numeric_limits<std::int64_t>::max();
 std::int64_t seconds=0,fraction=0;int digits=0;bool point=false,any=false;
 for(char c:text){if(c=='.'||c==','){if(point)return {};point=true;continue;}if(c<'0'||c>'9')return {};any=true;const int d=c-'0';
  if(point){if(++digits>3)return {};fraction=fraction*10+d;}
  else{if(seconds>(max-d)/10)return {};seconds=seconds*10+d;}}
 if(!any)return {};while(digits<3){fraction*=10;++digits;}
 if(seconds>(max-fraction)/1000)return {};return seconds*1000+fraction;
}
inline std::int64_t sidPauseFrameCount(std::int64_t ms,double rate) {
 if(ms<=0)return 0;
 const long double frames=static_cast<long double>(ms)*rate/1000.L;
 // Reserve headroom for latency, song length and rounding, including MSVC
 // where long double has the same precision as double.
 if(!std::isfinite(frames)||frames>=static_cast<long double>(std::numeric_limits<std::int64_t>::max()/2))throw std::overflow_error("Pause exceeds supported audio duration");
 return std::llround(frames);
}
inline std::int64_t sidRealtimePauseFrames(std::int64_t ms,double rate) noexcept {
 // Never throw from the audio callback, even for malformed imported values.
 const long double frames=static_cast<long double>(std::max<std::int64_t>(0,ms))*rate/1000.L;
 constexpr auto limit=std::numeric_limits<std::int64_t>::max()/2;
 return !std::isfinite(frames)||frames>=static_cast<long double>(limit)?limit:std::llround(frames);
}
// Consume only the leading part of a host buffer; Pause does not call this.
inline int sidConsumeIntroFrames(std::int64_t& remaining,int block) noexcept {
 const int n=int(std::clamp<std::int64_t>(remaining,0,std::max(0,block)));remaining-=n;return n;
}
inline std::int64_t sidLengthFrames(int milliseconds,double sampleRate) noexcept {
 return milliseconds>0?std::int64_t(std::llround(milliseconds*sampleRate/1000.)):-1;
}
inline int sidFramesToRender(std::int64_t length,std::int64_t rendered,int block) noexcept {
 return length<0?block:int(std::clamp<std::int64_t>(length-rendered,0,block));
}
}
