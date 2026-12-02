// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFragment.h"
#include <fstream>
#include <iostream>
#include <iterator>
using namespace biscot;
int main(int argc,char** argv)try{
 if(argc!=2)return 1;
 SidFragment clip;std::ifstream in(argv[1],std::ios::binary);clip.sid.assign(std::istreambuf_iterator<char>(in),{});if(clip.sid.empty())return 2;
 clip.name="Test phrase";clip.startSeconds=.125;clip.endSeconds=.375;
 if(clip.matches(60)||!clip.setMapping(60,0,127)||!clip.matches(0)||!clip.matches(127)||clip.setMapping(60,100,10))return 3;
 for(double sr:{44100.,48000.,96000.})for(float tempo:{0.f,50.f}){
  clip.mix[sidTempoIndex]=tempo;clip.mix[4]=-35;clip.mix[11]=1;clip.mix[33]=4.25f;clip.mix[34]=10;clip.mix[39]=20;clip.mix[41]=35;clip.mix[44]=1;clip.mix[45]=70;clip.mix[46]=120;clip.mix[sidOutputFirst]=2;clip.mix[sidDelayOutputIndex]=3;
  const auto saved=clip.mix;
  auto reference=std::make_unique<SidOfflineRender>(clip.sid,sr,clip.subsong,clip.mix,clip.referenceHostBpm);
  const auto start=std::uint64_t(std::llround(clip.startSeconds*sr/reference->playbackRate()));
  const auto end=std::uint64_t(std::llround(clip.endSeconds*sr/reference->playbackRate()));
  SidOfflineRender::AudioBlock expected{},actual{};
  for(std::uint64_t pos=0;pos<start;){const int n=int(std::min<std::uint64_t>(start-pos,256));if(!reference->renderBuses(expected,n))return 4;pos+=n;}
  PreparedSidFragment fragment(clip,sr);if(fragment.remaining()!=end-start)return 5;
  double energy=0;
  while(fragment.remaining()){
   const int n=int(std::min<std::uint64_t>(fragment.remaining(),256));if(fragment.render(actual,256)!=n||!reference->renderBuses(expected,n))return 6;
   for(int c=0;c<12;++c){for(int i=0;i<n;++i){if(actual[c][i]!=expected[c][i])return 7;energy+=double(actual[c][i])*actual[c][i];}for(int i=n;i<256;++i)if(actual[c][i]!=0)return 8;}
  }
  if(energy<.001||fragment.render(actual,256)!=0||clip.mix!=saved)return 9;
  std::cout<<sr<<" Hz, tempo "<<tempo<<": exact six-bus excerpt, no mutation, no stored PCM\n";
 }
 // Cancellation during pre-roll and independent pitch transposition.
 bool cancelled=false;try{PreparedSidFragment c(clip,48000.,-1,[]{return true;});}catch(const std::runtime_error&){cancelled=true;}
 if(!cancelled)return 11;
 clip.mix[sidTempoIndex]=0;clip.mix[sidSpeedIndex]=0;clip.transpose=0;
 PreparedSidFragment base(clip,48000.,60),transposed(clip,48000.,72);
 SidOfflineRender::AudioBlock a{},b{};if(base.remaining()!=transposed.remaining()||base.render(a,256)!=256||transposed.render(b,256)!=256)return 12;
 if(a==b)return 13;
 std::cout<<"Cancellation and MIDI pitch without duration change: OK\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 10;}
