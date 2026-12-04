// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidAudioLock.h"
#include "../Source/SidNativeSession.h"
#include "../Source/SidWetRouting.h"
#include <atomic>
#include <bit>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <thread>
using namespace biscot;
using Audio=std::array<std::vector<float>,14>;
static void configure(SidNativeSession& session){
 for(unsigned c=0;c<session.chipCount();++c){session.selectChip(c);session.setFilterEngine(1);session.setOutputRouting({0,0,0,0,0});}session.selectChip(0);
}
static bool render(SidNativeSession& session,Audio& audio,int count,bool irregular){
 std::mt19937 rng(12345);TrackerSongFxCore delay;delay.prepare(44100.);delay.volume=0;
 for(auto& c:audio)c.resize(count);
 for(int offset=0;offset<count;){int n=std::min(count-offset,irregular?int(1+rng()%513):256);
  std::array<float*,12> stems{};for(unsigned c=0;c<12;++c)stems[c]=audio[c+2].data()+offset;
  double advanced=0.;if(!session.render(audio[0].data()+offset,audio[1].data()+offset,n,1.f,stems,&advanced)||advanced!=n)return false;
  if(irregular)for(int i=offset;i<offset+n;++i){std::array<float,14> frame{};for(unsigned c=0;c<14;++c)frame[c]=audio[c][i];sidProcessWet(frame,delay,0,120.,1.f,1.f);for(unsigned c=0;c<14;++c)audio[c][i]=frame[c];}
  offset+=n;
 }return true;
}
int main(int argc,char** argv){
 std::mutex m;std::atomic<bool> held{false},attempt{false};
 std::thread worker([&]{std::lock_guard<std::mutex> l(m);held=true;const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(250);while(!attempt.load()&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();std::this_thread::sleep_for(std::chrono::milliseconds(2));});
 while(!held.load())std::this_thread::yield();
 const bool silentSeekAllowed=!sidLockAudio(m,true).owns_lock();attempt=true;
 const bool steadyPlaybackKeepsBlock=sidLockAudio(m,false).owns_lock();worker.join();
 if(!silentSeekAllowed||!steadyPlaybackKeepsBlock)return 1;
 std::cout<<"Audio lock collision: no dropped block during playback; active seek stays nonblocking\n";
 TrackerSongFxCore delay;delay.prepare(44100.);delay.volume=0;
 std::array<float,14> frame{.123456789f,-.987654321f,1.e-9f,.456123f,-.00001f,.75f,-.875f,.03125f,.31f,-.17f,.9f,.6f,-.2f,.5f};const auto original=frame;
 sidProcessWet(frame,delay,0,120.,1.f,1.f);
 for(unsigned c=0;c<14;++c)if(std::bit_cast<std::uint32_t>(frame[c])!=std::bit_cast<std::uint32_t>(original[c]))return 2;
 if(argc<2)return 3;
 for(int f=1;f<argc;++f){std::ifstream in(argv[f],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return 4;
  for(double rate:{44100.,48000.,96000.}){
   auto first=std::make_unique<SidNativeSession>(data,rate);auto second=std::make_unique<SidNativeSession>(data,rate);configure(*first);configure(*second);
   Audio a,b;const int n=int(rate*6);if(!render(*first,a,n,false)||!render(*second,b,n,true))return 5;
   double energy=0.;for(unsigned c=0;c<14;++c)for(int i=0;i<n;++i){const float x=a[c][i],y=b[c][i];if(!std::isfinite(x)||std::bit_cast<std::uint32_t>(x)!=std::bit_cast<std::uint32_t>(y)){std::cerr<<argv[f]<<" "<<rate<<" ch "<<c<<" sample "<<i<<" "<<x<<" != "<<y<<"\n";return 6;}energy+=double(x)*x;}
   if(energy<=0)return 7;std::cout<<argv[f]<<" "<<rate<<" Hz: "<<n<<" frames x 14 outputs, exact float equality\n";
  }
 }
}
