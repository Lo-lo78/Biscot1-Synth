// SPDX-License-Identifier: AGPL-3.0-or-later
// Optional reproducible offline benchmark. Pass local SID paths; no tunes bundled.
#include "../Source/SidNativeSession.h"
#include <bit>
#include <chrono>
#include <fstream>
#include <iostream>
using namespace biscot;
int main(int argc,char** argv) try {
 if(argc<2){std::cerr<<"Usage: SidNativeWorkBenchmark file.sid [file.sid ...]\n";return 1;}
 for(int a=1;a<argc;++a){
  std::ifstream f(argv[a],std::ios::binary);
  if(!f)return 1;
  std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),{});
  SidNativeSession session(data,48000.);
  for(unsigned c=0;c<session.chipCount();++c){session.selectChip(c);session.setFilterEngine(1);session.setOutputRouting({0,0,0,0,0},true);}
  std::array<std::array<float,256>,sidAudioFrameChannels> out{};
  std::array<float*,12> stems{};std::array<float*,2> send{};std::array<float*,sidFxTapChannels> taps{};
  for(unsigned i=0;i<stems.size();++i)stems[i]=out[i+2].data();
  for(unsigned i=0;i<send.size();++i)send[i]=out[i+14].data();
  for(unsigned i=0;i<sidRegisterFxTapChannels;++i)taps[i]=out[i+sidFxTapFirst].data();
  uint64_t hash=14695981039346656037ull;double energy=0.;
  const auto start=std::chrono::steady_clock::now();
  for(int i=0;i<938;++i){
   if(!session.render(out[0].data(),out[1].data(),256,1.,stems,nullptr,send,taps))return 2;
   for(auto& channel:out)for(float x:channel){hash=(hash^std::bit_cast<uint32_t>(x))*1099511628211ull;energy+=std::abs(x);}
  }
  const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::cout<<argv[a]<<" "<<session.chipCount()<<" chips "<<seconds<<" s hash "<<std::hex<<hash<<std::dec<<" energy "<<energy<<std::endl;
 }
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 3;}
