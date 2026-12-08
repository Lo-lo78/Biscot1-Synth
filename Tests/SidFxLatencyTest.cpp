// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFxLatency.h"
#include "../Source/SidPlaylistTiming.h"
#include "../Source/SidHostTransport.h"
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
 // Cursor recall is in source seconds, not samples; zero is a valid Start
 // and an exclusive End is a valid cursor but not a playable frame.
 for(double rate:{44100.,48000.,96000.}){
  const auto end=std::int64_t(std::llround(32.*rate));
  CHECK(sidRecallFrame(0.,rate,0,end)==0);
  CHECK(sidRecallFrame(28.125,rate,0,end)==std::llround(28.125*rate));
  CHECK(sidRecallFrame(1.,rate,2000,end)==std::llround(2.*rate));
  CHECK(sidRecallFrame(99.,rate,0,end)==end);
  CHECK(sidRecallFrame(32.,rate,0,end)==end);
  CHECK(sidRecallFrame(-1.,rate,0,end)==-1);
  CHECK(sidRecallFrame(std::numeric_limits<double>::quiet_NaN(),rate,0,end)==-1);
  CHECK(!sidAtPlaybackEnd(0.,end)&&!sidAtPlaybackEnd(double(end-1),end));
  CHECK(sidAtPlaybackEnd(double(end),end)&&!sidAtPlaybackEnd(double(end),-1));
 }
 // Manual Space/Pause/Stop must not also execute a conflicting host edge.
 for(int trigger=0;trigger<3;++trigger)for(int previous=0;previous<3;++previous)
  for(bool host:{false,true})for(bool wasHost:{false,true})for(bool owned:{false,true})
   CHECK(sidHostAction(trigger,previous,host,wasHost,owned,true)==SidHostAction::none);
 CHECK(sidHostAction(2,0,true,true,false)==SidHostAction::play);
 CHECK(sidHostAction(0,2,true,true,true)==SidHostAction::stop);
 std::cout<<"Cursor recall, first-frame/End distinction and manual transport precedence OK\n";
 // Exact decimal pause parsing and long tails, independent of trim and latency.
 CHECK(sidParsePauseMilliseconds("0.000")==0);
 CHECK(sidParsePauseMilliseconds("0.001")==1);
 CHECK(sidParsePauseMilliseconds("2.001")==2001);
 CHECK(sidParsePauseMilliseconds("12.750")==12750);
 CHECK(sidParsePauseMilliseconds("120,125")==120125);
 CHECK(sidParsePauseMilliseconds("2147483.648")==2147483648LL);
 CHECK(!sidParsePauseMilliseconds("-1")&&!sidParsePauseMilliseconds(".")&&!sidParsePauseMilliseconds("1.2345")&&!sidParsePauseMilliseconds("1.2.3"));
 CHECK(sidParsePauseMilliseconds("9223372036854775.807")==INT64_MAX);
 CHECK(!sidParsePauseMilliseconds("9223372036854775.808"));
 CHECK(sidPauseFrameCount(2147483648LL,48000)==103079215104LL);
 CHECK(sidPauseFrameCount(12750,48000)==612000);
 CHECK(sidRealtimePauseFrames(12750,48000)==612000);
 bool overflow=false;try{(void)sidPauseFrameCount(INT64_MAX,48000);}catch(const std::overflow_error&){overflow=true;}CHECK(overflow);
 for(int rate:{44100,48000,96000})for(int ms:{0,1,17,2001})for(int block:{1,17,256,512}){
  const auto expected=sidPauseFrameCount(ms,rate);auto remaining=sidRealtimePauseFrames(ms,rate);std::int64_t consumed=0;
  while(remaining>0){const auto n=sidConsumeIntroFrames(remaining,block);CHECK(n>0&&n<=block);consumed+=n;CHECK(consumed+remaining==expected);}
  CHECK(consumed==expected&&sidConsumeIntroFrames(remaining,block)==0);
 }
 int tailCases=0;
 for(int rate:{44100,48000,96000})for(int ms:{0,1,2001,12750,60000})for(int latency:{0,127,2048,32768}){
  const std::int64_t start=37,end=1024,pause=sidPauseFrameCount(ms,rate),stop=end+pause;
  std::int64_t count=0;
  for(std::int64_t p=0;p<stop+latency;){const int n=int(std::min<std::int64_t>(256,stop+latency-p));const auto crop=sidFxCrop(p,n,start,stop,latency);
   if(crop.count){CHECK(p+crop.offset-latency==start+count);count+=crop.count;}p+=n;}
  CHECK(count==stop-start);++tailCases;
 }
 std::cout<<tailCases<<" long-tail/trim/latency cases and 64-bit duration parsing OK\n";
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
