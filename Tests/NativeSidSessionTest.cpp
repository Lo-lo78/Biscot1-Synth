// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc,char** argv) try {
 if(argc!=2) return 1;
 std::ifstream in(argv[1],std::ios::binary);
 std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});
 if(data.empty()) return 2;
 for(double rate:{44100.,48000.,96000.}) {
  biscot::SidNativeSession session(data,rate);
  std::array<float,256> block{}; double energy=0;
  for(int n=0;n<int(rate/256)*2;++n){
   if(!session.render(block.data(),nullptr,256,1.f))return 3;
   for(float x:block){if(!std::isfinite(x))return 4; energy+=x*x;}
  }
  std::cout<<rate<<" Hz: native energy="<<energy<<std::endl;
  if(energy<0.01)return 5;
  for(unsigned i=0;i<3;++i)session.setVoice(i,0,true);
  double muted=0;
  for(int n=0;n<100;++n){if(!session.render(block.data(),nullptr,256,1.f))return 6; if(n>50)for(float x:block)muted+=x*x;}
  if(muted>0.01){std::cerr<<"Muted energy="<<muted<<std::endl;return 7;}
 }
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 8;}
