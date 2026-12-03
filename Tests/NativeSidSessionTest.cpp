#include "../Source/SidPlayerParameters.h"
#include "../Source/SidHostTransport.h"
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidPlaylistTiming.h"
#include <utils/SidDatabase.h>
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc,char** argv) try {
 if(argc<2||argc>3) return 1;
 std::ifstream in(argv[1],std::ios::binary);
 std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(in)),{});
 if(data.empty()) return 2;
 for(double rate:{44100.,48000.,96000.}) {
  biscot::SidNativeSession session(data,rate);
  if(session.md5().size()!=32)return 14;
  if(std::string(argv[1]).ends_with("TestTone.sid")&&session.md5()!="d48d23ef09c80c094510496c7590b8d5")return 21;
  if(biscot::sidLengthFrames(5108,rate)!=std::llround(5.108*rate))return 15;
  if(biscot::sidFramesToRender(1000,900,256)!=100||biscot::sidFramesToRender(1000,1000,256)!=0||biscot::sidFramesToRender(-1,500,256)!=256)return 16;
  std::array<float,256> block{},right{}; double energy=0;
  std::array<float,4096> initial{},restart{};
  if(!session.render(initial.data(),nullptr,int(initial.size()),1.f))return 9;
  for(int n=0;n<40;++n)if(!session.render(block.data(),nullptr,256,1.f))return 9;
  if(!session.restart()||!session.render(restart.data(),nullptr,int(restart.size()),1.f))return 9;
  double firstEnergy=0.;for(unsigned i=0;i<initial.size();++i){firstEnergy+=initial[i]*initial[i];if(std::abs(initial[i]-restart[i])>1e-5f){std::cerr<<"Restart mismatch at "<<i<<'\n';return 10;}}
  if(firstEnergy<.01)return 13;
  // Seeking discards audio but executes exactly the same C64/chip cycles.
  if(!session.restart()||!session.render(initial.data(),nullptr,4096,1.f)||!session.render(block.data(),nullptr,256,1.f))return 28;
  if(!session.restart()||!session.render(nullptr,nullptr,4096,1.f)||!session.render(restart.data(),nullptr,256,1.f))return 29;
  for(size_t i=0;i<block.size();++i)if(std::abs(block[i]-restart[i])>1e-5f)return 30;
  if(!session.render(nullptr,nullptr,4096,1.f)||!session.restart()||!session.render(nullptr,nullptr,4096,1.f)||!session.render(restart.data(),nullptr,256,1.f))return 31;
  for(size_t i=0;i<block.size();++i)if(std::abs(block[i]-restart[i])>1e-5f)return 32;

  // TEST23.1: host transport with a closed panel, including a held Play
  // after Escape and a fresh host playback pass. Test the production policy.
  using biscot::SidHostAction; using biscot::sidHostAction; using biscot::sidRenderRequested;
  if(sidHostAction(2,0,true,true,false)!=SidHostAction::play ||
     sidHostAction(2,2,true,true,false)!=SidHostAction::none ||
     sidHostAction(2,2,true,false,false)!=SidHostAction::play ||
     sidHostAction(1,2,true,true,true)!=SidHostAction::pause ||
     sidHostAction(2,1,true,true,true)!=SidHostAction::play ||
     sidHostAction(0,2,true,true,true)!=SidHostAction::stop ||
     sidHostAction(2,2,false,true,true)!=SidHostAction::stop ||
     sidHostAction(2,2,false,true,false)!=SidHostAction::none ||
     sidRenderRequested(false,false,false,false,false) ||
     !sidRenderRequested(false,true,true,false,false) ||
     !sidRenderRequested(false,false,true,false,false) ||
     !sidRenderRequested(true,false,false,false,false))return 44;
  std::cout<<rate<<" Hz: closed-panel host transport policy OK\n";
  using biscot::songHasTransportPriority;
  // Active Song (Play/Pause) wins, otherwise an active SID (Play/Pause)
  // retains ownership; only idle simultaneous requests give Song priority.
  static_assert(songHasTransportPriority(true,false,false));
  static_assert(songHasTransportPriority(true,true,false));
  static_assert(!songHasTransportPriority(false,true,true));
  static_assert(songHasTransportPriority(false,true,false));
  static_assert(!songHasTransportPriority(false,false,false));
  static_assert(!songHasTransportPriority(false,false,true));
  std::cout<<rate<<" Hz: exclusive Song/SID transport priority OK\n";

  // TEST17: parameter bounds and compatibility of the transport grid order.
  static_assert(biscot::sidPlayerParameters[biscot::sidSeekSpeedIndex].initial==32);
  static_assert(biscot::sidPlayerParameters[biscot::sidSeekSecondsIndex].initial==5);
  static_assert(biscot::sidTransportGridValue(0.)==0.&&biscot::sidTransportGridValue(.5)==.5&&biscot::sidTransportGridValue(1.)==1.);
  static_assert(biscot::sidSeekStepMs(5)==5000&&biscot::sidSeekStepMs(60)==60000&&biscot::sidSeekStepMs(0)==1000);
  if(biscot::sidScanRate(rate*2,rate,32.)!=32.||biscot::sidScanRate(rate*.5,rate,8.)!=8.||biscot::sidScanRate(rate*.1,rate,64.)!=1.)return 39;
  if(!session.restart())return 40;
  for(double scan:{8.,32.,64.}){
   session.setScanRate(scan);double progressed=0.;
   if(!session.render(nullptr,nullptr,64,1.f,{},&progressed)||progressed<64.)return 41;
   if(session.discardPendingAudio()<0.)return 42;
  }
  session.setPlaybackRate(1.);double resumed=0.;
  if(!session.render(block.data(),right.data(),256,1.f,{},&resumed)||resumed!=256.)return 43;
  std::cout<<rate<<" Hz: silent adjustable seek and normal-rate resume OK\n";
  // TEST15: accelerated audio preview at 64x, accurate consumed timeline
  // accounting even when pending samples were generated at an earlier rate.
  if(!session.restart())return 33;
  session.setOutputRouting({0,0,0,0,0});session.setScanRate(64.);
  double advanced=0,scanFrames=0,scanEnergy=0;
  for(int n=0;n<16;++n){if(!session.render(block.data(),right.data(),256,1.f,{},&advanced))return 34;scanFrames+=advanced;for(float x:block){if(!std::isfinite(x))return 35;scanEnergy+=x*x;}}
  if(scanFrames!=64.*4096.||scanEnergy<.001)return 36;
  session.setPlaybackRate(1.);if(!session.render(block.data(),right.data(),256,1.f,{},&advanced)||advanced<256.||advanced>256.+64.*32.)return 37;
  if(!session.restart()||!session.render(block.data(),right.data(),256,1.f,{},&advanced)||advanced!=256.)return 38;
  std::cout<<rate<<" Hz: 64x scan preview and return to normal rate OK\n";
  for(int n=0;n<int(rate/256)*2;++n){
   if(!session.render(block.data(),nullptr,256,1.f))return 3;
   for(float x:block){if(!std::isfinite(x))return 4; energy+=x*x;}
  }
  std::cout<<rate<<" Hz: native energy="<<energy<<std::endl;
  if(energy<0.01)return 5;
  // Actual SID execution: send everything to 13/14, then back to Main.
  std::array<float,256> auxL{},auxR{};std::array<float*,12> buses{};buses[10]=auxL.data();buses[11]=auxR.data();
  session.setOutputRouting({6,6,6,6,6});double routed=0;
  for(int n=0;n<100;++n){if(!session.render(block.data(),right.data(),256,1.f,buses))return 23;
   for(unsigned i=0;i<block.size();++i){if(block[i]!=0||right[i]!=0)return 24;routed+=auxL[i]*auxL[i]+auxR[i]*auxR[i];}}
  if(routed<.01)return 25;
  session.setOutputRouting({0,0,0,0,0});
  for(int n=0;n<10;++n){if(!session.render(block.data(),right.data(),256,1.f,buses))return 26;for(unsigned i=0;i<block.size();++i)if(auxL[i]!=0||auxR[i]!=0)return 27;}
  for(unsigned i=0;i<3;++i)session.setVoice(i,1,false,-1);
  session.setVoice(3,0,true);double el=0,er=0;
  for(int n=0;n<100;++n){if(!session.render(block.data(),right.data(),256,1.f))return 11;if(n>50)for(size_t i=0;i<block.size();++i){el+=block[i]*block[i];er+=right[i]*right[i];}}
  if(el<.01||er>el*.001)return 12;
  for(unsigned i=0;i<3;++i)session.setVoice(i,0,true);
  double muted=0;
  for(int n=0;n<100;++n){if(!session.render(block.data(),nullptr,256,1.f))return 6; if(n>50)for(float x:block)muted+=x*x;}
  if(muted>0.01){std::cerr<<"Muted energy="<<muted<<std::endl;return 7;}
 }
 if(argc==3){
  std::ifstream fixture(argv[2],std::ios::binary);
  char magic[4]{};fixture.read(magic,4);
  if(!fixture||std::string(magic,4)=="RIFF"){
   std::cerr<<"Invalid SID song-length database: "<<argv[2]<<" (missing or WAV data)\n";return 17;
  }
  SidDatabase db;if(!db.open(argv[2])){std::cerr<<"Cannot open SID song-length database: "<<argv[2]<<'\n';return 17;}
  if(db.lengthMs("c7c299ce06ec5ccffb2261fb11b42a73",1)!=273108){std::cerr<<"Song-length fixture mismatch: expected 273108 ms\n";return 18;}
  if(db.lengthMs("0abd3403504a324100ac70168a2e8d3c",6)!=17255){std::cerr<<"Song-length fixture mismatch: expected 17255 ms\n";return 19;}
  if(db.lengthMs("0abd3403504a324100ac70168a2e8d3c",7)!=-1)return 20;
  if(std::string(argv[2]).ends_with("SidLengthFixture.md5")){biscot::SidNativeSession session(data,44100.);if(db.lengthMs(session.md5().c_str(),session.song())!=5108){std::cerr<<"TestTone duration mismatch: expected 5108 ms\n";return 22;}}
  std::cout<<"SID song-length database checks OK\n";
 }
 return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 8;}
