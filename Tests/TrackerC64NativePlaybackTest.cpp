// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/TrackerC64NativeCompiler.h"
#include "../Source/TrackerC64Session.h"
#include "CompilerLabProjectInput.h"
#include <iostream>
using namespace biscot::c64tracker;
int main(int argc,char** argv){try{
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  NativeResolvedInput in;in.config.dual=dual;in.config.ntsc=ntsc;in.config.model8580=true;in.config.second8580=false;
  for(unsigned t=0;t<120;++t){
   Frame frame;
   for(unsigned chip=0;chip<(dual?2u:1u);++chip){
    const auto b=chip*32;
    if(t==0)frame.insert(frame.end(),{{uint8_t(b+24),15},{uint8_t(b+5),0x02},{uint8_t(b+6),0xf4},{uint8_t(b+4),0x21}});
    if(t==60)frame.insert(frame.end(),{{uint8_t(b+4),0x28},{uint8_t(b+5),0x02},{uint8_t(b+4),0x21}});
    if(t==110)frame.push_back({uint8_t(b+4),0x20});
    const auto f=frequency(48+chip*12,in.config)+t*7;
    frame.insert(frame.end(),{{uint8_t(b),uint8_t(f)},{uint8_t(b+1),uint8_t(f>>8)}});
   }
   in.frames.push_back(std::move(frame));
  }
  for(auto profile:{ExportProfile::fast,ExportProfile::compact}){
   auto p=compileGeneralNative(in,profile);
   Session playback(std::move(p),44100.);
   std::array<float,256> left{},right{};double energy=0.;
   for(unsigned block=0;block<400;++block){
    if(!playback.render(left.data(),right.data(),int(left.size())))throw std::runtime_error("real player render failed");
    for(size_t i=0;i<left.size();++i){if(!std::isfinite(left[i])||!std::isfinite(right[i]))throw std::runtime_error("nonfinite audio");energy+=double(left[i])*left[i]+double(right[i])*right[i];}
   }
   if(energy<.001||playback.currentFrame.load()<80||playback.currentFrame.load()>=120)throw std::runtime_error("audio silence or invalid C64 play position");
   std::cout<<(dual?"Dual ":"Single ")<<(ntsc?"NTSC ":"PAL ")<<exportProfileName(profile)<<" reSIDfp: frame "<<playback.currentFrame.load()<<", energy "<<energy<<"\n";
  }
 }
 // Temporary monitoring changes audio, never the PSID bytes or Play counter.
 {NativeResolvedInput in;in.config.model8580=true;in.frames.resize(80);
  const auto f=frequency(60,in.config);in.frames.front()={{24,15},{0,uint8_t(f)},{1,uint8_t(f>>8)},{5,0},{6,0xf0},{4,0x21}};
  auto p=compileGeneralNative(in,ExportProfile::fast);const auto bytes=p.sid();
  Session original(p,22050.),muted(p,22050.);
  std::array<float,256> a{},b{};double energy=0.,silent=0.;
  for(int n=0;n<80;++n){if(!original.renderMonitor(a.data(),nullptr,256)||!muted.renderMonitor(b.data(),nullptr,256,1))throw std::runtime_error("monitor mute render failed");if(n>20)for(size_t i=0;i<a.size();++i){energy+=a[i]*a[i];silent+=b[i]*b[i];}}
  std::cout<<"Monitor energy "<<energy<<", muted "<<silent<<", frames "<<original.currentFrame.load()<<"/"<<muted.currentFrame.load()<<", bytes equal "<<(muted.program.sid()==bytes)<<"\n";
  if(energy<.001||silent>energy*.05||original.currentFrame.load()!=muted.currentFrame.load()||muted.program.sid()!=bytes||!muted.hasMonitorHistory()||original.hasMonitorHistory())throw std::runtime_error("monitor mute changes timer or PSID, or fails to silence");
  Session::SeekState checkpoint;if(muted.saveSeekState(checkpoint))throw std::runtime_error("muted analog history must not enter seek index");
  double restored=0.;for(int n=0;n<20;++n){if(!muted.renderMonitor(b.data(),nullptr,256))throw std::runtime_error("monitor unmute render");if(n>5)for(float x:b)restored+=x*x;}
  if(restored<.001)throw std::runtime_error("monitor unmute does not restore voice");
  std::cout<<"Temporary monitor mute/unmute: unchanged PSID and Play counter\n";
 }
 if(argc==3)for(int i=1;i<argc;++i){
  auto project=biscot::compilerlab::loadProject(argv[i]);biscot::compilerlab::checkFragments(project);
  if(i==1)project.songs[0].at(project.start).songRepeat=4;
  auto source=resolveNativeArrangement(project.cfg,{&project.patterns[0],&project.patterns[1]},{&project.songs[0],&project.songs[1]},project.start);
  for(auto profile:{ExportProfile::fast,ExportProfile::compact}){
   auto p=compileGeneralNative(source,profile);const auto count=p.monitor.frameCycles.size();
   Session playback(std::move(p),22050.);std::array<float,256> left{},right{};double energy=0.;
   const auto blocks=(playback.durationSamples()+22050+255)/256;
   for(uint64_t j=0;j<blocks;++j){
    if(!playback.render(left.data(),right.data(),int(left.size())))throw std::runtime_error("benchmark real player render failed");
    for(size_t k=0;k<left.size();++k){if(!std::isfinite(left[k])||!std::isfinite(right[k]))throw std::runtime_error("benchmark nonfinite audio");energy+=double(left[k])*left[k]+double(right[k])*right[k];}
   }
   if(energy<.001||(!playback.program.config.loop&&(!playback.finished.load()||playback.currentFrame.load()+1!=count)))throw std::runtime_error("benchmark silence or incomplete C64 traversal");
   std::cout<<(i==1?"Portamentio 4 repeats ":"Bassoloso2 ")<<exportProfileName(profile)<<" reSIDfp: frame "<<playback.currentFrame.load()<<"/"<<count<<", energy "<<energy<<"\n";
  }
 }
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
