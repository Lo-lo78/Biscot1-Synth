// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <string>
#include <cstdint>
namespace biscot {
// Win32 ListView-style type ahead: retain even the repeated characters, so
// L,L,A searches for LLA after the repeated-L cycling mode.
class SidPlaylistTypeAhead {
 std::u32string prefix;
 std::uint32_t last=0;
public:
 static constexpr std::uint32_t timeoutMs=1000;
 void reset(){prefix.clear();last=0;}
 template<class Match>
 int next(char32_t lower,int current,int count,std::uint32_t now,Match&& match){
  if(prefix.empty()||std::uint32_t(now-last)>timeoutMs)prefix.clear();
  last=now;prefix+=lower;
  if(count<=0)return -1;
  const bool repeated=std::all_of(prefix.begin(),prefix.end(),[&](auto c){return c==prefix.front();});
  const auto needle=repeated?prefix.substr(0,1):prefix;
  const int start=repeated?(current+1+count)%count:std::max(0,current);
  for(int i=0;i<count;++i){const int row=(start+i)%count;if(match(row,needle))return row;}
  return -1;
 }
};
// Compute positions independently of the active tree, which is not stored
// inside the inactive-tab container. No wrap at either edge.
inline int sidPlaylistAdjacentTab(int active,int count,int direction){const int next=active+direction;return next>=0&&next<count?next:-1;}
inline int sidPlaylistInactiveIndex(int active,int index){return index-(index>active?1:0);}
inline int sidPlaylistParkIndex(int old,int target){return old-(target<old?1:0);}
inline int sidPlaylistAfterClose(int old,int target){return std::max(0,target-(target>old?1:0));}
}
