// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
namespace biscot {
template<class Snapshot> std::array<int,4> sidFxSlotMap(const Snapshot& before,const Snapshot& after){
 std::array<int,4> map{-1,-1,-1,-1};for(std::size_t old=0;old<4;++old)if(before[old].occupied)for(std::size_t now=0;now<4;++now)if(after[now].occupied&&before[old].identity==after[now].identity){map[old]=int(now);break;}return map;
}
// The current topology is authoritative. Song overrides attach to a stable
// insert identity, never to its position or plugin name. Removed IDs cannot
// resurrect an insert, even if a different instance occupies its old slot.
template<class Snapshot>
Snapshot sidFxWithSong(const Snapshot& topology,const Snapshot& song){
 auto result=topology;
 for(auto& slot:result)if(slot.occupied){
  for(const auto& old:song)if(old.occupied&&old.identity==slot.identity){slot.state=old.state;slot.bypass=old.bypass;break;}
 }
 return result;
}
}
