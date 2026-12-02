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
  std::array<float,256> block{},right{}; double energy=0;
  std::array<float,4096> initial{},restart{};
  if(!session.render(initial.data(),nullptr,int(initial.size()),1.f))return 9;
  for(int n=0;n<40;++n)if(!session.render(block.data(),nullptr,256,1.f))return 9;
  if(!session.restart()||!session.render(restart.data(),nullptr,int(restart.size()),1.f))return 9;
  double firstEnergy=0.;for(unsigned i=0;i<initial.size();++i){firstEnergy+=initial[i]*initial[i];if(std::abs(initial[i]-restart[i])>1e-5f){std::cerr<<"Restart mismatch at "<<i<<'\n';return 10;}}
  if(firstEnergy<.01)return 13;
  for(int n=0;n<int(rate/256)*2;++n){
   if(!session.render(block.data(),nullptr,256,1.f))return 3;
   for(float x:block){if(!std::isfinite(x))return 4; energy+=x*x;}
  }
  std::cout<<rate<<" Hz: native energy="<<energy<<std::endl;
  if(energy<0.01)return 5;
  for(unsigned i=0;i<3;++i)session.setVoice(i,1,false,-1);
  session.setVoice(3,0,true);double el=0,er=0;
  for(int n=0;n<100;++n){if(!session.render(block.data(),right.data(),256,1.f))return 11;if(n>50)for(size_t i=0;i<block.size();++i){el+=block[i]*block[i];er+=right[i]*right[i];}}
  if(el<.01||er>el*.001)return 12;
  for(unsigned i=0;i<3;++i)session.setVoice(i,0,true);
  double muted=0;
  for(int n=0;n<100;++n){if(!session.render(block.data(),nullptr,256,1.f))return 6; if(n>50)for(float x:block)muted+=x*x;}
  if(muted>0.01){std::cerr<<"Muted energy="<<muted<<std::endl;return 7;}
 }
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 8;}
