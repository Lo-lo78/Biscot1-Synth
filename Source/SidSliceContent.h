// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace biscot {
enum class SidSliceContent : int { normal=0, silence=1, ripple=2 };
inline SidSliceContent sidSliceContent(int v) noexcept {return v==1?SidSliceContent::silence:v==2?SidSliceContent::ripple:SidSliceContent::normal;}
// All edits remain on the original SID source clock. Half-open intervals.
template<class Regions> const typename Regions::value_type* sidContentAt(const Regions& regions,double seconds) noexcept {
 auto it=std::upper_bound(regions.begin(),regions.end(),seconds+1.e-10,[](double t,const auto& r){return t<r.start;});
 if(it==regions.begin())return nullptr;--it;
 return seconds+1.e-10<it->end&&it->content!=SidSliceContent::normal?&*it:nullptr;
}
template<class Regions> double sidRippleSeconds(const Regions& regions,double start,double end) noexcept {
 double removed=0.;for(const auto& r:regions)if(r.content==SidSliceContent::ripple)removed+=std::max(0.,std::min(end,r.end)-std::max(start,r.start));return removed;
}
struct SidContentFrames {std::int64_t start,end;SidSliceContent content;};
// Compute cuts on the same integer output-frame grid as the existing render plan.
inline std::int64_t sidContentFrame(double seconds,double framesPerSecond) noexcept {return std::int64_t(std::ceil(seconds*framesPerSecond-1.e-8));}
template<class Regions> std::vector<SidContentFrames> sidContentFrameRanges(const Regions& regions,double framesPerSecond,std::int64_t end){
 std::vector<SidContentFrames> out;for(const auto& r:regions)if(r.content!=SidSliceContent::normal){const auto a=std::clamp(sidContentFrame(r.start,framesPerSecond),std::int64_t(0),end),b=std::clamp(sidContentFrame(r.end,framesPerSecond),std::int64_t(0),end);if(b>a)out.push_back({a,b,r.content});}return out;
}
inline std::int64_t sidRippleFrames(const std::vector<SidContentFrames>& cuts,std::int64_t start,std::int64_t end) noexcept {std::int64_t removed=0;for(const auto& c:cuts)if(c.content==SidSliceContent::ripple)removed+=std::max<std::int64_t>(0,std::min(end,c.end)-std::max(start,c.start));return removed;}
inline SidSliceContent sidContentBlock(const std::vector<SidContentFrames>& cuts,std::int64_t pos,int& n) noexcept {
 for(const auto& c:cuts){if(c.end<=pos)continue;const auto boundary=pos<c.start?c.start:c.end;n=int(std::min<std::int64_t>(n,boundary-pos));return pos<c.start?SidSliceContent::normal:c.content;}return SidSliceContent::normal;
}
// Gate follows the delayed audio, not the undelayed input cursor. DSP histories
// keep running while the final output is silenced. No audio-thread allocation.
class SidContentGate {
 std::vector<unsigned char> history;size_t next=0,filled=0,marked=0;
public:
 void prepare(int maxLatency){history.assign(size_t(std::max(0,maxLatency))+1,0);reset();}
 void reset() noexcept {next=filled=marked=0;}
 bool apply(float* l,float* r,int n,int latency,bool silence) noexcept {
  const auto size=history.size();if(!size)return !silence;
  const bool aligned=latency>=0&&size_t(latency)<size;
  if(!aligned&&(silence||marked))return false;
  for(int i=0;i<n;++i){if(filled==size)marked-=history[next];else ++filled;history[next]=silence?1:0;marked+=history[next];if(aligned){const auto tap=(next+size-size_t(latency))%size;if(size_t(latency)<filled&&history[tap])l[i]=r[i]=0.f;}if(++next==size)next=0;}return true;
 }
};
}
