// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "TrackerC64Catalog.h"

namespace biscot {
// Native, sparse port of the Lua 0.166 Song memory. This module never runs
// from processBlock(): the audio engine will later use immutable snapshots.
// Keep the legacy fixed cells cheap; native automation is sparse, like the Pattern bank.
struct TrackerSongValues {
 std::array<double,25> base{};
 std::map<int,double> automation;
 double& operator[](size_t id){return id<base.size()?base[id]:automation[int(id)];}
 double operator[](size_t id)const{if(id<base.size())return base[id];auto it=automation.find(int(id));return it==automation.end()?0.:it->second;}
};
// Sparse cells: the native catalogue alone already exceeds the old 128 limit.
// This shared ceiling also protects binary Song deserialization; no fixed audio buffer.
inline constexpr size_t maxSongStepCells=256;
struct TrackerSongStep {
 // _order from Lua: only explicitly inserted parameters are present.
 // Pattern (1) is one indivisible ordered group; its auxiliary controls
 // (5/6 and read-only 7/8/21) are exposed by the editor, not separately ordered.
 std::vector<int> order;
 TrackerSongValues values;
 TrackerSongStep() {
  values[1]=-1;values[24]=-1;values[2]=1;values[4]=1;values[6]=1;
  values[10]=1;values[11]=7;values[12]=values[13]=values[14]=1;
  values[19]=100;values[23]=3; // preview duration, independently saved per Song step
 }
 bool contains(int id) const {
  if(id==5||id==6||id==7||id==8||id==21)return contains(1);
  return std::find(order.begin(),order.end(),id)!=order.end();
 }
 bool insert(int id,int pos=-1){
  if(id<1||(id>24&&!c64tracker::songCell(id))||id==5||id==6||id==7||id==8||id==21||contains(id)||order.size()>=maxSongStepCells)return false;
  if(const auto* def=c64tracker::songCell(id))values[id]=def->initial;
  if(id==24)erase(1);else if(id==1)erase(24);
  order.insert(order.begin()+(pos<0?(int)order.size():std::clamp(pos,0,(int)order.size())),id);
  return true;
 }
 bool erase(int id){
  if(id==5||id==6||id==7||id==8||id==21)id=1;
  const auto it=std::find(order.begin(),order.end(),id);
  if(it==order.end())return false;
  order.erase(it);values.automation.erase(id);
  if(id<25){TrackerSongStep defaults;values[id]=defaults.values[id];if(id==1){values[5]=0;values[6]=1;}}
  return true;
 }
 std::vector<int> visible() const {
  std::vector<int> result;
  for(int id:order){
   if(id==1)result.insert(result.end(),{1,5,6,21,7,8});
   else result.push_back(id);
  }
  return result;
 }
 bool empty() const noexcept {return order.empty();}
};
struct TrackerSong {
 std::string name;
 std::array<int,3> laneLengths{16,16,16};
 int midiNote=-1,songEnd=-1,loopTarget=-1;
 int songRepeat=1; // native C64 arrangement repeat count
 bool chainLoop=false;
 std::array<int,3> laneRepeats{1,1,1};
 std::array<std::vector<double>,3> laneSpeeds{{{1.0},{1.0},{1.0}}};
 std::array<std::vector<double>,3> laneTransposes{{{0},{0},{0}}};
 int filterOwner=1,filterMask=7;
 std::array<int,3> lfoOwners{1,1,1};
 std::array<int,3> mixerVolumes{100,100,100};
 int mixerMuteMask=0,mixerSoloLane=0;
 std::array<std::map<int,TrackerSongStep>,3> lanes;
 int length() const noexcept {return std::max({laneLengths[0],laneLengths[1],laneLengths[2]});}
 const TrackerSongStep* findStep(int lane,int step) const {
  if(lane<0||lane>2||step<0||step>=4096)return nullptr;
  const auto& a=lanes[(size_t)lane];const auto it=a.find(step);
  return it==a.end()?nullptr:&it->second;
 }
 TrackerSongStep& atStep(int lane,int step){return lanes[(size_t)std::clamp(lane,0,2)][std::clamp(step,0,4095)];}
};
class TrackerSongBank {
public:
 static constexpr int maxSongs=100,maxSteps=4096,maxLanes=3,maxLaneRepeats=1000;
 std::map<int,TrackerSong> songs;
 int activeSong=0;
 TrackerSongBank(){songs.try_emplace(0);}
 TrackerSong& at(int n){return songs.try_emplace(std::clamp(n,0,99)).first->second;}
 const TrackerSong* find(int n)const {const auto it=songs.find(n);return it==songs.end()?nullptr:&it->second;}
 void reset(){songs.clear();songs.try_emplace(0);activeSong=0;}
};
}
