// SPDX-License-Identifier: AGPL-3.0-or-later
// Locale-independent numeric entry helper for the native Biscot1 tracker.
#pragma once
#include <algorithm>
#include <charconv>
#include <cmath>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace biscot {
inline bool parseTrackerManualNumeric(std::string_view input,double& result){
 const auto left=input.find_first_not_of(" \t\r\n");
 if(left==std::string_view::npos)return false;
 const auto right=input.find_last_not_of(" \t\r\n");
 std::string token(input.substr(left,right-left+1));
 std::replace(token.begin(),token.end(),',','.');
 // std::from_chars accepts a leading minus but not a leading plus.
 if(!token.empty() && token.front()=='+')token.erase(token.begin());
 if(token.empty())return false;
 double value=0.0;
 const auto converted=std::from_chars(token.data(),token.data()+token.size(),value,
                                       std::chars_format::general);
 if(converted.ec!=std::errc{} || converted.ptr!=token.data()+token.size() ||
    !std::isfinite(value))return false;
 result=value;
 return true;
}
enum class NumericKey {none,up,down,pageUp,pageDown,minimum,maximum};
inline int trackerNumericDelta(NumericKey k,int jump){
 return k==NumericKey::up?jump:k==NumericKey::down?-jump:k==NumericKey::pageUp?5*jump:k==NumericKey::pageDown?-5*jump:0;
}
inline double trackerNumericAdjust(double current,double lo,double hi,double step,int jump,NumericKey k){
 if(hi<lo)hi=lo;
 if(k==NumericKey::minimum)return lo;if(k==NumericKey::maximum)return hi;
 if(!std::isfinite(step)||step<=0.)step=1.;
 const double snapped=lo+std::round((std::clamp(current,lo,hi)-lo)/step)*step;
 return std::clamp(snapped+step*trackerNumericDelta(k,jump),lo,hi);
}
// Discrete choices (e.g. existing table IDs or end sentinels) in sorted
// order. If input is between choices, advance to the next valid choice.
inline double trackerNumericChoice(double current,const std::vector<double>& choices,int jump,NumericKey k){
 if(choices.empty())return current;
 if(k==NumericKey::minimum)return choices.front();if(k==NumericKey::maximum)return choices.back();
 const int delta=trackerNumericDelta(k,jump);if(!delta)return current;
 auto it=std::lower_bound(choices.begin(),choices.end(),current);
 int index=int(it-choices.begin());if(delta>0&&(it==choices.end()||*it!=current))--index;
 return choices[size_t(std::clamp(index+delta,0,int(choices.size())-1))];
}
// A contiguous integer interval preceded by one or two negative sentinels.
// Compress the gap arithmetically: even a multi-million-step curve is O(1).
inline double trackerNumericSentinelRange(double current,int lo,int hi,int first,int jump,NumericKey k){
 if(k==NumericKey::minimum)return lo;if(k==NumericKey::maximum)return hi;
 const int delta=trackerNumericDelta(k,jump);if(!delta)return current;
 if(hi<first)return std::clamp(current+delta,double(lo),double(hi));
 const int gap=std::max(0,first);
 double compact=current<0?current:current>=first?current-gap:(delta>0?-1.:0.);
 compact=std::clamp(compact+delta,double(lo),double(hi-gap));
 return compact<0?compact:compact+gap;
}
}
