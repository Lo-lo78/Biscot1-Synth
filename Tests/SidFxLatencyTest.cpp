// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFxLatency.h"
#include "../Source/SidFxPlaylistMemory.h"
#include <array>
#include <stdexcept>
#define CHECK(x) do { if(!(x)) throw std::runtime_error("FX latency check failed: " #x); } while(false)
#include <iostream>
#include <vector>
using namespace biscot;
int main(){
 for(int start:{0,1,123,8192})for(int duration:{1,7,256,257,20001})for(int latency:{0,1,127,256,1024,32768})for(int block:{1,17,256,512}){
  const int end=start+duration;std::vector<int> out;
  for(int p=0;p<end+latency;){const int n=std::min(block,end+latency-p);const auto cut=sidFxCrop(p,n,start,end,latency);CHECK(cut.offset>=0&&cut.count>=0&&cut.offset+cut.count<=n);for(int i=0;i<cut.count;++i)out.push_back(p+cut.offset+i-latency);p+=n;}
  CHECK(int(out.size())==duration);for(int i=0;i<duration;++i)CHECK(out[size_t(i)]==start+i);
 }
 for(int latency:{0,1,127,256,1024,32768})for(int block:{1,17,256,512}){
  SidFxStartGate gate;gate.reset(latency);int muted=0;
  for(int p=0;p<latency+2*block;p+=block){const int n=gate.consume(block);CHECK(n>=0&&n<=block);CHECK(n==std::clamp(latency-p,0,block));muted+=n;}
  CHECK(muted==latency);CHECK(gate.consume(block)==0);gate.reset(latency);CHECK(gate.consume(block)==std::min(block,latency));
 }
 // Two songs can use the same insert IDs with independent values and bypass.
 struct Insert {int identity=0,state=0;bool bypass=false,occupied=false;};
 using Rack=std::array<Insert,4>;
 const Rack defaults{{{1,10,false,true},{2,20,false,true},{},{}}};
 const Rack songA{{{1,15,true,true},{2,25,false,true},{},{}}};
 const Rack songB{{{1,16,false,true},{2,26,true,true},{},{}}};
 auto reordered=defaults;std::swap(reordered[0],reordered[1]);
 auto a=sidFxWithSong(reordered,songA),b=sidFxWithSong(reordered,songB);
 CHECK(a[0].identity==2&&a[0].state==25&&!a[0].bypass&&a[1].state==15&&a[1].bypass);
 CHECK(b[0].state==26&&b[0].bypass&&b[1].state==16&&!b[1].bypass);
 reordered[0]={3,30,false,true};reordered[1]={};a=sidFxWithSong(reordered,songA);
 CHECK(a[0].identity==3&&a[0].state==30&&!a[0].bypass&&!a[1].occupied);
 auto empty=sidFxWithSong(Rack{},songA);for(auto& slot:empty)CHECK(!slot.occupied);
 std::cout<<"FX export latency compensation: exact first/last frame and frame count across 480 configurations; 24 startup gate cases; independent song states, reorder, replacement and empty rack\n";
}
