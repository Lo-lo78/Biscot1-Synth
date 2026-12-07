// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFragment.h"
#include "../Source/SidPlaylistClip.h"
#include "../Source/SidLoopPreparation.h"
#include "../Source/SidEmbeddedDigi.h"
#include <iostream>
#include <fstream>
#include <set>
using namespace biscot;
// Self-contained 6510 program, writing distinct pitches into each chip.
static std::vector<std::uint8_t> tune(unsigned chips){
 std::vector<std::uint8_t> s(124,0);s[0]='P';s[1]='S';s[2]='I';s[3]='D';s[5]=chips==3?4:chips==2?3:2;s[7]=124;s[8]=s[10]=0x10;s[15]=s[17]=1;s[119]=0x24;if(chips>1)s[122]=0x42;if(chips>2)s[123]=0x44;
 auto write=[&](unsigned addr,unsigned val){s.insert(s.end(),{0xa9,std::uint8_t(val),0x8d,std::uint8_t(addr),std::uint8_t(addr>>8)});};
 for(unsigned c=0;c<chips;++c){unsigned a=0xd400+0x20*c;write(a+0,0x33);write(a+1,0x15+0x0b*c);write(a+5,0);write(a+6,0xf0);write(a+4,0x11);write(a+24,15);}
 s.push_back(0x60);unsigned play=0x1000+unsigned(s.size()-124);s[12]=std::uint8_t(play>>8);s[13]=std::uint8_t(play);s.push_back(0x60);return s;
}
// Synthetic player layouts with original 6/8-bit PCM, no third-party tune data.
static std::vector<std::uint8_t> embeddedFixture(bool polly){
 constexpr unsigned load=0x0800;std::vector<std::uint8_t> b(124+0x1000,0);b[0]='P';b[1]='S';b[2]='I';b[3]='D';b[5]=2;b[7]=124;b[8]=8;b[10]=8;b[15]=b[17]=1;
 auto put=[&](unsigned a,std::initializer_list<unsigned> v){for(auto x:v)b[124+a++-load]=std::uint8_t(x);};
 auto byte=[&](unsigned a,unsigned v){b[124+a-load]=std::uint8_t(v);};
 if(polly){
  put(0x0800,{0xa9,0xc1,0x85,0xfb,0x85,0x2d,0xa9,0x11,0x85,0x2e,0xa9,0xdf,0x85,0xfc,0xc6,0xfc,0xb1,0x2d,0x91,0xfb,0xc8,0xd0,0xf9,0xc6,0x2e,0xa5,0x2e,0xc9,0x0a,0xd0,0xef,0x84,0x2d,0xa9,0xe0,0x85,0x2e});
  put(0x0840,{0xbd,0x80,0xff,0x99,0x00,0x05,0xbd,0x90,0xff,0x99,0x00,0x06});
  put(0x0860,{0xc9,0xae,0xf0,0x06,0x20,0x59,0x09,0x18,0x90,0xf3,0x20,0x68,0x09,0xaa,0xf0,0x13,0xe0,0x04,0xb0,0x04,0xa9,0xae});
  b.resize(124+0x0bc1-load);b.insert(b.end(),{0xae,0});std::vector<std::uint8_t> expanded(8192+256,0);expanded[0x1f80]=0x10;expanded[0x1f90]=1;for(unsigned i=0;i<256;++i)expanded[8192+i]=std::uint8_t(i%64);
  for(size_t i=0;i<expanded.size();){size_t n=1;while(i+n<expanded.size()&&n<255&&expanded[i+n]==expanded[i])++n;if(n>=4)b.insert(b.end(),{0xae,std::uint8_t(n),expanded[i]});else for(size_t k=0;k<n;++k)b.push_back(expanded[i]);i+=n;}b.insert(b.end(),{0xae,0});
 }else{
  put(0x0800,{0xb9,0x80,0x0c,0xf0,0x20,0x85,0x26,0xb9,0x60,0x0c,0x85,0x25,0xb9,0x00,0x0c,0xf0,0x0b,0xa9,0x00,0x85,0xe2});
  put(0x0840,{0xa5,0x25,0xd9,0xa0,0x0c,0xa5,0x26,0xf9,0xc0,0x0c,0x90});
  put(0x0860,{0xa2,0x11,0x8e,0x12,0xd4,0xa2,0x09,0x8e,0x12,0xd4,0xae,0x08,0x04,0x8e,0x0f,0xd4,0xa2,0x01,0x8e,0x12,0xd4});
  byte(0x0c61,0);byte(0x0c81,0x0d);byte(0x0ca1,0);byte(0x0cc1,0x0e);for(unsigned i=0;i<256;++i)byte(0x0d00+i,i);
 }
 return b;
}
static double energy(const float* p,unsigned n){double e=0.;for(unsigned i=0;i<n;++i){if(!std::isfinite(p[i]))return -1.;e+=p[i]*p[i];}return e;}
int main(int argc,char** argv)try{
 // Every original host ID and all chip controls are independently addressable.
 std::set<std::string_view> ids;for(const auto& p:sidPlayerParameters)if(!ids.insert(p.id).second)return 1;
 for(unsigned c=1;c<3;++c)for(auto i:sidChipBaseParameters){auto j=sidChipParameter(i,c);if(j<sidSingleParameterCount||sidBaseParameter(j)!=i||!sidIsMixParameter(j)||sidPlayerParameters[i].initial!=sidPlayerParameters[j].initial||std::string_view(sidPlayerChoices(sidPlayerParameters[i])?sidPlayerChoices(sidPlayerParameters[i]):"")!=std::string_view(sidPlayerChoices(sidPlayerParameters[j])?sidPlayerChoices(sidPlayerParameters[j]):""))return 2;}
 if(sidChipParameter(sidTriggerIndex,2)!=sidTriggerIndex||sidChipParameter(sidMasterVolumeIndex,2)!=sidMasterVolumeIndex)return 3;
 for(unsigned chips:{1u,2u,3u}){
  const auto data=tune(chips);auto session=std::make_unique<SidNativeSession>(data,44100.);if(session->chipCount()!=chips)return 4;
  for(unsigned c=0;c<chips;++c){session->selectChip(c);session->setOutputRouting({c+1,c+1,c+1,c+1,c+1});session->setVoice(3,0.,true);}
  std::array<std::array<float,256>,14> audio{};std::array<float*,12> stems{};for(unsigned i=0;i<12;++i)stems[i]=audio[i+2].data();
  auto render=[&](){return session->render(audio[0].data(),audio[1].data(),256,1.,stems);};
  for(int n=0;n<100;++n)if(!render())return 5;
  if(energy(audio[0].data(),256)!=0)return 6;
  for(unsigned c=0;c<chips;++c)if(energy(audio[2*(c+1)].data(),256)<.001)return 7;
  session->selectChip(chips-1);session->setVoice(0,0.,true);
  for(int n=0;n<100;++n)if(!render())return 8;
  if(energy(audio[2*chips].data(),256)>1e-5)return 9;
  if(chips>1&&energy(audio[2].data(),256)<.001)return 10;
  session->setVoice(0,1.,false);session->discardPendingAudio();double pos=0.;while(pos<44100.){double advanced=0.;if(!session->scanSilent(44100.-pos,advanced))return 11;pos+=advanced;}
  for(int n=0;n<20;++n)if(!render())return 12;
  for(unsigned c=0;c<chips;++c)if(energy(audio[2*(c+1)].data(),256)<.001)return 13;
  SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;
  for(unsigned c=0;c<chips;++c)for(unsigned j=0;j<5;++j)mix[sidChipParameter(sidOutputFirst+j,c)]=float(c+1);
  auto offline=std::make_unique<SidOfflineRender>(data,44100.,1,mix,120.);
  for(int n=0;n<100;++n)if(!offline->renderBuses(audio,256))return 14;
  for(unsigned c=0;c<chips;++c)if(energy(audio[2*(c+1)].data(),256)<.001)return 15;
  SidLoopPreparation preview(data,1,{1,44100.,.15,1.45},mix,120.);int iterations=0;while(!preview.step())if(++iterations>1000000)return 39;
  const auto loopSources=preview.finish();if(loopSources.size()!=chips)return 40;
  MultiSidTraceSession loop(loopSources,44100.,1);for(unsigned c=0;c<chips;++c){loop.selectChip(c);loop.setOutputRouting({c+1,c+1,c+1,c+1,c+1});loop.setVoice(3,0.,true);}loop.resetTrace();
  if(!loop.render(audio[0].data(),audio[1].data(),256,1.,stems))return 41;const auto first=audio;
  for(int n=0;n<40;++n)if(!loop.render(audio[0].data(),audio[1].data(),256,1.,stems))return 42;loop.resetTrace();if(!loop.render(audio[0].data(),audio[1].data(),256,1.,stems)||audio!=first)return 43;
  for(unsigned c=0;c<chips;++c)if(energy(audio[2*(c+1)].data(),256)<.001)return 44;
  const auto sets=captureMultiSidTraces(data,44100.,1,mix,120.,{{.15,1.45}});if(sets.size()!=1||sets[0].size()!=chips)return 24;
  SidFragment fragment;fragment.mix=mix;fragment.trace=sets[0][0];fragment.extraTraces.assign(sets[0].begin()+1,sets[0].end());fragment.traceStart=fragment.startSeconds=.15;fragment.endSeconds=1.45;
  // Round-trip each chip independently, then play the group without C64 source.
  for(const auto& trace:fragment.traces()){const auto enc=encodeSidTrace(*trace);auto restored=decodeSidTrace(enc.data(),enc.size());if(!restored||restored->cycles!=trace->cycles)return 25;}
  PreparedSidFragment voice(fragment,44100.);for(int n=0;n<10;++n)if(voice.render(audio,256)!=256)return 26;
  for(unsigned c=0;c<chips;++c)if(energy(audio[2*(c+1)].data(),256)<.001)return 27;
  fragment.mix[sidChipParameter(2,chips-1)]=1;voice.updateControls(fragment);for(int n=0;n<100;++n)if(voice.render(audio,256)!=256)return 28;
  if(energy(audio[2*chips].data(),256)>1e-5)return 29;if(chips>1&&energy(audio[2].data(),256)<.001)return 30;
  if(!voice.rewindCaptured(fragment)||voice.render(audio,256)!=256)return 31;
  const auto autonomous=captureSidPlaylistClip(data,44100.,1,mix,120.,.15,.45,{});
  if(!sidPlaylistTraceMatches(autonomous,.3,chips))return 45;
  for(unsigned c=0;c<chips;++c)if(autonomous[c]->initial.registers[1]!=0x15+0x0b*c)return 46;
  SidPreparedSliceBank bank;bank.put("fixture",1,44100.,.15,.45,mix,autonomous);if(bank.find("fixture",1,44100.,.15,.45,mix)!=autonomous)return 47;
  auto changed=mix;changed[1]=400;if(!bank.find("fixture",1,44100.,.15,.45,changed).empty())return 48;
  SidNativeSession captured(autonomous,44100.,1);if(!captured.isCaptured()||captured.chipCount()!=chips||!captured.sourceBytes().empty())return 49;
  for(unsigned c=0;c<chips;++c){captured.selectChip(c);captured.setOutputRouting({c+1,c+1,c+1,c+1,c+1});captured.setVoice(3,0.,true);}
  if(!captured.render(audio[0].data(),audio[1].data(),256,1.,stems))return 50;
  for(unsigned c=0;c<chips;++c)if(energy(audio[2*(c+1)].data(),256)<.001)return 51;
  MultiSidTraceSession::ScrubPoint point;captured.capturedSession()->captureScrubPoint(point);
  if(!captured.render(audio[0].data(),audio[1].data(),256,1.,stems))return 52;const auto expected=audio;
  captured.restoreCapturedPoint(point);if(!captured.render(audio[0].data(),audio[1].data(),256,1.,stems)||audio!=expected)return 53;
  std::cout<<chips<<" SID: actual independent playlist capture, chip state, RAM cache and scrub OK\n";
  std::cout<<chips<<" SID: native, offline and fragment independent buses, mute isolation, rewind and seek OK\n";
 }
 // THCM's 0x11 -> 0x09 -> frequency -> 0x01 -> 0x11 -> 0x09 sequence.
 SidRegisterSynth chip,fast;chip.prepare(985248.,44100.);fast.prepare(985248.,44100.);chip.setModel(false);fast.setModel(false);
 auto write=[&](unsigned a,unsigned v){chip.write(a,std::uint8_t(v));fast.write(a,std::uint8_t(v));};
 auto clock=[&](unsigned n){chip.clockFrame(n,[](const auto&){});fast.clockSilent(n);};
 write(24,15);write(19,0);write(20,0xf0);write(18,0x11);clock(100);write(18,0x09);write(15,32);write(18,0x01);clock(106);write(18,0x11);clock(6);write(18,0x09);
 const auto low=chip.snapshot();if(!low.digiHold[8]||low.digiSample[2]>=0.)return 16;
 write(15,224);write(18,0x01);clock(106);write(18,0x11);clock(6);write(18,0x09);const auto high=chip.snapshot();
 if(!high.digiHold[8]||high.digiSample[2]<=low.digiSample[2]+.5||high.digiSample!=fast.snapshot().digiSample||high.digiHold!=fast.snapshot().digiHold)return 17;
 SidTrace trace;trace.cycles=100;trace.initial=high;const auto encoded=encodeSidTrace(trace);auto restored=decodeSidTrace(encoded.data(),encoded.size());if(!restored||restored->initial.digiSample!=high.digiSample||restored->initial.digiHold!=high.digiHold)return 18;
 write(18,0x21);if(chip.snapshot().digiHold[8])return 19;
 std::cout<<"THCM DAC hold: two sample levels, silent-scan and trace-state equivalence OK\n";
 // Test independent 8-bit capture and rejection of ordinary frame-rate writes.
 SidDigiCapture eight(985248.,255);for(unsigned i=0;i<512;++i)eight.write(i*123,unsigned(128+110*std::sin(i*.15)));eight.advance(100000);auto dig=eight.take();if(dig.size()!=1)return 32;
 if(extractEmbeddedDigi(tune(1)))return 33;
 for(bool polly:{false,true}){auto fixture=embeddedFixture(polly);auto bank=extractEmbeddedDigi(fixture);if(!bank||bank->samples.size()!=1||bank->format!=(polly?"Pollytracker":"THCM"))return 34;const auto& pcm=bank->samples.front().pcm;if(pcm.size()!=size_t(std::llround(256*digiSampleRate/(polly?8000.:8363.)))||pcm.front()!=-32767)return 35;
  if(*std::max_element(pcm.begin(),pcm.end())<30000)return 36;
  auto broken=fixture;broken[124]=0;if(extractEmbeddedDigi(broken))return 37;
  if(polly){fixture.pop_back();if(extractEmbeddedDigi(fixture))return 38;}
 }
 std::cout<<"Embedded Pollytracker and THCM banks: direct sample decoding and malformed data rejection OK\n";
 // Optional user-supplied real tunes; no copyrighted music shipped with source.
 for(int a=1;a<argc;++a){std::ifstream f(argv[a],std::ios::binary);std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(f)),{});auto session=std::make_unique<SidNativeSession>(data,44100.);std::array<float,256> l{},r{};double e=0.;for(int i=0;i<1723;++i){if(!session->render(l.data(),r.data(),256,1.))return 20;const auto le=energy(l.data(),256),re=energy(r.data(),256);if(le<0||re<0)return 21;e+=le+re;}if(e<.01)return 22;std::cout<<argv[a]<<": "<<session->chipCount()<<" SID(s), 10 s of finite audio, energy="<<e<<'\n';}
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 23;}
