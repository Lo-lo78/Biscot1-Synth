// TEST0.2.22 sparse Song lanes and Lua parameter groups, Release safe.
#include "../Source/TrackerSongBank.h"
#include "../Source/TrackerSongParameters.h"
#include <cstdlib>
#include <cstdio>
using namespace biscot;
#define check(...) do { if(!(__VA_ARGS__)) { std::fprintf(stderr,"TrackerSongBankTest:%d: %s\n",__LINE__,#__VA_ARGS__); std::exit(1); } } while(false)
int main(){
 TrackerSongBank b;
 check(b.songs.size()==1&&b.activeSong==0);
 auto& s=b.at(23);s.laneLengths={16,48,1024};s.laneRepeats={1,3,5};
 check(s.length()==1024&&s.lanes[0].empty()&&s.lanes[1].empty()&&s.lanes[2].empty());
 auto& op1=s.atStep(0,5);check(op1.insert(1));op1.values[1]=4;
 check(op1.insert(3));op1.values[3]=-12;
 const auto visible=op1.visible();
 check((visible==std::vector<int>{1,5,6,21,7,8,3}));
 check(op1.contains(5)&&op1.contains(21)&&!op1.insert(5));
 check(!op1.insert(1)&&op1.erase(1)&&!op1.contains(5));
 auto& op3=s.atStep(2,4095);check(op3.insert(2));
 check(s.lanes[0].size()==1&&s.lanes[1].empty()&&s.lanes[2].size()==1);
 check(b.at(23).laneRepeats[2]==5&&b.at(24).lanes[0].empty());
 check(songParameters.size()==18&&songParam(1)!=nullptr&&songParam(21)==nullptr&&songParam(23)!=nullptr);
 check(songClampValue(1,9999)==999&&songClampValue(22,38)==31);
 check(songClampValue(3,-120)==-96&&songClampValue(2,1.17)==1.25);
 // All hardware synth parameters are available in the native Song picker.
 TrackerSongStep native;for(const auto& param:nativeSongAutomationParameters()){
  const auto* def=c64tracker::songCell(param.id);check(def!=nullptr&&native.insert(param.id));
  check(native.values[param.id]==def->initial&&songParam(param.id)==&param);
 }
 check(native.order.size()==nativeSongAutomationParameters().size());
 check(native.order.size()<=maxSongStepCells);
 // The complete native catalogue and legacy F4 groups must coexist in one
 // sparse step, with exactly the same capacity used by Song deserialization.
 auto full=native;
 for(const auto& param:songParameters)check(full.insert(param.id));
 check(full.order.size()==nativeSongAutomationParameters().size()+songParameters.size());
 check(full.order.size()<=maxSongStepCells);
 for(int id:full.order)check(full.contains(id)&&!full.insert(id));
 check(full.insert(24)&&!full.contains(1)&&full.contains(24));
 check(!native.insert(c64tracker::songCellOffset+1)); // Note is a Pattern command
 const int pw=c64tracker::songCellOffset+2007;check(songClampValue(pw,5000)==4095);
 const auto clone=native;native.values[pw]=3000;check(clone.values[pw]==2048);
 check(native.erase(pw)&&!native.contains(pw)&&native.insert(pw)&&native.values[pw]==2048);
 b.reset();check(b.songs.size()==1&&b.find(23)==nullptr);
 std::printf("OK: %zu native automation cells plus %zu legacy Song groups; capacity %zu\n",nativeSongAutomationParameters().size(),songParameters.size(),maxSongStepCells);
 return 0;
}
