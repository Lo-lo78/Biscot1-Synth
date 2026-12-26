// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidOfflineRender.h"
#include "../Source/SidFragment.h"
#include "../Source/SidSnapshotIndex.h"
#include <fstream>
#include <iostream>
#include <set>
using namespace biscot;
static std::vector<uint8_t> fixture(unsigned count,bool web,unsigned target){
 const unsigned offset=web?0x7a+count*2:124;
 std::vector<uint8_t>d(offset);d[0]='P';d[1]='S';d[2]='I';d[3]='D';d[5]=web?0x4e:5;d[6]=offset>>8;d[7]=offset;d[8]=d[10]=0x10;d[15]=d[17]=1;d[119]=0x24;
 if(web){for(unsigned c=1;c<count;++c){d[0x7a+2*(c-1)]=0x40+2*c;d[0x7b+2*(c-1)]=(c%2?0x40:0);}}else d[122]=count;
 const auto addr=0xd400+target*0x20;
 auto write=[&](unsigned reg,unsigned val){const auto a=addr+reg;d.insert(d.end(),{0xa9,uint8_t(val),0x8d,uint8_t(a),uint8_t(a>>8)});};
 write(24,15);write(0,0);write(1,32);write(5,0);write(6,0xf0);write(4,0x11);d.push_back(0x60);d[12]=0x10;d[13]=uint8_t(d.size()-offset);d.push_back(0x60);return d;
}
static bool valid(const std::vector<uint8_t>&d){SidTune t(d.data(),uint_least32_t(d.size()));return t.getStatus();}
static bool advance(SidNativeSession& s,double& p,double target){while(p<target){double a=0.;if(!s.scanSilent(target-p,a)||a<=0.)return false;p+=a;}return true;}
int main(int argc,char** argv)try{
 std::set<std::string_view> ids;for(const auto& p:sidPlayerParameters)if(!p.id||!ids.emplace(p.id).second)return 1;
 std::vector<size_t> bases(sidChipBaseParameters.begin(),sidChipBaseParameters.end());bases.push_back(sidFilterEngineIndex);bases.push_back(sidStereoPositionIndex);bases.push_back(sidChipVolumeFirst);for(unsigned i=0;i<12;++i)bases.push_back(sidEventPanFirst+i);for(unsigned i=0;i<3;++i)bases.push_back(sidNoisePitchFor(i));
 std::set<size_t> indices;for(unsigned c=0;c<sidMaxChips;++c)for(auto base:bases){const auto i=sidChipParameter(base,c);if(i>=sidPlayerParameters.size()||sidBaseParameter(i)!=base||!indices.insert(i).second||!sidSliceEligible(i))return 2;const auto&a=sidPlayerParameters[base];const auto&b=sidPlayerParameters[i];if(a.initial!=b.initial||a.min!=b.min||a.max!=b.max||a.step!=b.step||std::string_view(sidPlayerChoices(a)?sidPlayerChoices(a):"")!=std::string_view(sidPlayerChoices(b)?sidPlayerChoices(b):""))return 3;}
 for(unsigned n=2;n<=15;++n){for(bool web:{false,true}){auto d=fixture(n,web,n-1);SidTune t(d.data(),uint_least32_t(d.size()));if(!t.getStatus()||t.getInfo()->sidChips()!=int(n))return 4;for(unsigned c=0;c<n;++c)if(t.getInfo()->sidChipBase(c)!=0xd400+c*32)return 5;}}
 auto duplicate=fixture(8,true,7);duplicate[0x7c]=duplicate[0x7a];if(valid(duplicate))return 6;
 auto broken=fixture(8,true,7);broken[0x7b]=0x80;if(valid(broken))return 7;
 for(double rate:{44100.,48000.,96000.})for(bool web:{false,true}){
  const unsigned n=web?10:15;auto data=fixture(n,web,n-1);auto a=std::make_unique<SidNativeSession>(data,rate);auto b=std::make_unique<SidNativeSession>(data,rate);if(a->chipCount()!=n)return 8;
  double p=0;if(!advance(*a,p,rate*.15))return 9;SidNativeSession::SeekState state;if(!a->saveSeekState(state)||state.devices.size()!=n||!b->restoreSeekState(state))return 10;
  std::array<float,4096> l{},r{},x{},y{};if(!a->render(l.data(),r.data(),4096,1.f)||!b->render(x.data(),y.data(),4096,1.f)||l!=x||r!=y)return 11;
  if(!b->restoreSeekState(state))return 12;b->selectChip(n-1);b->setVoice(0,0,true);if(!b->render(x.data(),y.data(),4096,1.f))return 13;
  double diff=0;for(size_t i=0;i<l.size();++i)diff+=std::abs(l[i]-x[i])+std::abs(r[i]-y[i]);if(diff<.001)return 14;
  // The new post-DSP gain must be isolated to the selected physical chip.
  auto half=std::make_unique<SidNativeSession>(data,rate);if(!half->restoreSeekState(state))return 25;half->selectChip(n-1);half->setChipGain(.5f);if(!half->render(x.data(),y.data(),4096,1.f))return 26;
  auto zero=std::make_unique<SidNativeSession>(data,rate);if(!zero->restoreSeekState(state))return 27;zero->selectChip(n-1);zero->setChipGain(0.f);std::array<float,4096> zl{},zr{};if(!zero->render(zl.data(),zr.data(),4096,1.f))return 28;
  double effect=0,err=0;for(size_t i=0;i<l.size();++i){effect+=std::abs(l[i]-zl[i])+std::abs(r[i]-zr[i]);err+=std::abs(x[i]-(l[i]+zl[i])*.5f)+std::abs(y[i]-(r[i]+zr[i])*.5f);}
  if(effect<.001||err>effect*1.e-4)return 29;
  SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;const auto id=sidChipParameter(1,n-1);std::vector<SidCaptureMarker> regions{{.01,.1,false,{}}};sidPutSliceLane(regions.front().lanes,{id,0,100,1});sidApplySlice(regions,.055,mix);if(std::abs(mix[id]-50)>1.e-4)return 15;
  const auto traces=captureMultiSidTraces(data,rate,1,mix,120.,{{.01,.05}});if(traces.size()!=1||traces[0].size()!=n)return 16;for(const auto&t:traces[0]){auto bytes=encodeSidTrace(*t);auto decoded=decodeSidTrace(bytes.data(),bytes.size());if(!decoded||decoded->authorPosition!=t->authorPosition)return 17;}
  SidTraceRender rendered(traces[0],rate,1,mix,120.,true);SidTraceRender::AudioBlock audio{};if(!rendered.renderBuses(audio,256))return 18;
  auto mutedMix=mix;mutedMix[sidChipVolumeIndex(n-1)]=0.f;
  SidTraceRender silentTrace(traces[0],rate,1,mutedMix,120.,true);SidTraceRender::AudioBlock mutedAudio{};if(!silentTrace.renderBuses(mutedAudio,256))return 30;
  double traceChange=0;for(size_t c=0;c<audio.size();++c)for(size_t k=0;k<256;++k)traceChange+=std::abs(audio[c][k]-mutedAudio[c][k]);if(traceChange<.00001)return 31;
  std::cout<<n<<" chips, "<<rate<<" Hz: native render, last-chip isolation, reusable snapshot, slice and trace export OK\n";
 }
 // Optional user-provided real file, not distributed with the repository.
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>d((std::istreambuf_iterator<char>(f)),{});auto s=std::make_unique<SidNativeSession>(d,48000.);if(s->chipCount()!=8)return 20;std::array<std::unique_ptr<SidTraceRecorder>,8> rec;for(unsigned c=0;c<8;++c){rec[c]=std::make_unique<SidTraceRecorder>(std::vector<std::pair<double,double>>{{.01,3.}},s->systemClock());s->setChipTraceRecorder(c,rec[c].get());}std::array<float,256> l{},r{};double energy=0;for(int i=0;i<650;++i){if(!s->render(l.data(),r.data(),256,1.))return 21;for(size_t j=0;j<l.size();++j)energy+=std::abs(l[j])+std::abs(r[j]);}if(energy<.001)return 22;for(unsigned c=0;c<8;++c){s->setChipTraceRecorder(c,nullptr);const auto traces=rec[c]->result();if(traces.empty())return 23;std::cout<<"real SID "<<c+1<<": "<<traces.front()->events.size()<<" writes\n";if(traces.front()->events.empty())return 24;}}
 return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 99;}
