// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
using namespace biscot;
int main(int argc,char** argv){
 SidRegisterSynth reference,fast;reference.prepare(985248.,44100.);fast.prepare(985248.,44100.);
 std::mt19937 gen(2026);
 for(unsigned k=0;k<20000;++k){
  const unsigned addr=gen()%25;auto value=std::uint8_t(gen());
  if(addr<21&&addr%7==4&&k%3!=0)value&=~2u;
  if(k%173==0){const double ratio=.0625+double(gen()%1600)/100.;unsigned voice=gen()%3;reference.setVoice(voice,1.,false,0.,ratio);fast.setVoice(voice,1.,false,0.,ratio);}
  reference.write(addr,value);fast.write(addr,value);
  const unsigned cycles=k%11==0?gen()%5000:gen()%350;
  reference.clockFrame(cycles,[](const auto&){});fast.clockSilent(cycles);
  if(reference.snapshot().voices!=fast.snapshot().voices||reference.snapshot().registers!=fast.snapshot().registers){std::cerr<<"digital mismatch "<<k<<"\n";return 1;}
  for(unsigned a:{27u,28u,29u})if(reference.read(a)!=fast.read(a))return 2;
 }
 std::cout<<"Digital state equivalence: 20000 randomized register intervals OK\n";
 if(argc!=2)return 3;
 std::ifstream in(argv[1],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});if(data.empty())return 4;
 for(double rate:{8000.,44100.,48000.,192000.}){
  auto session=std::make_unique<SidNativeSession>(data,rate);double pos=0.;const double target=rate*10.;
  auto start=std::chrono::steady_clock::now();unsigned loops=0;
  while(pos<target-rate*.04){double advance=0.;if(!session->scanSilent(target-rate*.04-pos,advance)||++loops>1000000||advance<0)return 5;pos+=advance;}
  while(pos<target){double advance=0.;const int n=int(std::clamp(std::floor(target-pos),1.,32.));if(!session->render(nullptr,nullptr,n,1.f,{},&advance))return 6;pos+=advance;}
  pos+=session->discardPendingAudio();if(pos<target||pos>target+64)return 7;
  const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  std::array<float,256> block{};if(!session->render(block.data(),nullptr,256,1.f))return 8;for(auto x:block)if(!std::isfinite(x))return 9;
  if(!session->restart())return 10;
  std::cout<<rate<<" Hz: 10 s seek in "<<elapsed<<" s ("<<10./elapsed<<"x), final error "<<(pos-target)*1000/rate<<" ms\n";
 }
}
