// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidPlayerParameters.h"
#include "../Source/SidV5Metadata.h"
#include "../Source/SidV5Panning.h"
#include <iostream>
#include <memory>
#include <cmath>
using namespace biscot;
static std::vector<uint8_t> fixture(unsigned config=0,unsigned count=4,unsigned start=0,bool tail=false,unsigned target=0xd460){
 std::vector<uint8_t> d(124);d[0]='P';d[1]='S';d[2]='I';d[3]='D';d[5]=5;d[7]=124;d[8]=d[10]=0x10;d[15]=d[17]=1;d[119]=0x14;d[122]=uint8_t(config*16+count);d[123]=uint8_t(start);
 auto write=[&](unsigned reg,unsigned val){const auto addr=target+reg;d.insert(d.end(),{0xa9,uint8_t(val),0x8d,uint8_t(addr),uint8_t(addr>>8)});};
 write(24,15);write(0,0);write(1,32);write(5,0);write(6,0xf0);write(4,0x11);d.push_back(0x60);d[12]=0x10;d[13]=uint8_t(d.size()-124);d.push_back(0x60);
 if(tail){d[118]|=4;d.insert(d.end(),{0x01,0x23,0x04,0x56});}return d;
}
static bool valid(const std::vector<uint8_t>& d){SidTune t(d.data(),uint_least32_t(d.size()));return t.getStatus();}
int main(){try{
 auto d=fixture();SidTune t(d.data(),uint_least32_t(d.size()));if(!t.getStatus()||t.getInfo()->sidChips()!=4)return 1;
 for(unsigned c=0;c<4;++c)if(t.getInfo()->sidChipBase(c)!=0xd400+0x20*c)return 2;
 auto extended=fixture(0,4,0,true);SidTune e(extended.data(),uint_least32_t(extended.size()));if(!e.getStatus()||e.getInfo()->c64dataLen()!=t.getInfo()->c64dataLen())return 3;
 if(sidV5EmbeddedLengthMs(extended.data(),extended.size(),1)!=83456)return 18;
 if(!valid(fixture(0,15))||valid(fixture(7,4)))return 4;
 auto invalid=extended;invalid.back()=0xff;if(valid(invalid))return 5;invalid=d;invalid[118]|=8;if(!valid(invalid))return 6;auto conflict=fixture(6,4);conflict[118]|=8;if(valid(conflict))return 39;
 auto legacy=d;legacy[5]=4;legacy[122]=0x42;legacy[123]=0x44;SidTune old(legacy.data(),uint_least32_t(legacy.size()));if(!old.getStatus()||old.getInfo()->sidChips()!=3)return 7;
 auto explicitStart=fixture(4,4,0x48);SidTune p(explicitStart.data(),uint_least32_t(explicitStart.size()));if(!p.getStatus()||p.getInfo()->sidChipBase(1)!=0xd480||p.getInfo()->sidChipBase(2)!=0xd4a0||p.getInfo()->sidChipBase(3)!=0xd500)return 8;
 const unsigned expected[7][3]={{0xd420,0xd440,0xd460},{0xd440,0xd480,0xd4c0},{0xd480,0xd500,0xd580},{0xd500,0xd600,0xd700},{0xd420,0xd480,0xd4a0},{0xd420,0xd500,0xd520},{0xd500,0xde00,0xdf00}};
 for(unsigned cfg=0;cfg<7;++cfg){auto data=fixture(cfg,4,0,false,expected[cfg][2]);SidTune mapped(data.data(),uint_least32_t(data.size()));if(!mapped.getStatus())return 19;for(unsigned c=0;c<3;++c)if(mapped.getInfo()->sidChipBase(c+1)!=expected[cfg][c])return 20;auto session=std::make_unique<SidNativeSession>(data,44100.);std::array<float,4096> x{},y{};if(!session->render(x.data(),y.data(),4096,1.f))return 21;double energy=0.;for(size_t i=0;i<x.size();++i)energy+=std::abs(x[i])+std::abs(y[i]);if(energy<.001)return 22;}
 for(auto base:sidChipBaseParameters){auto i=sidChipParameter(base,3);if(i<242||i>=290||sidBaseParameter(i)!=base)return 9;}
 for(unsigned i=0;i<3;++i)if(sidBaseParameter(sidNoisePitchFor(i,3))!=sidNoisePitchFor(i))return 10;
 for(double rate:{44100.,48000.,96000.}){
  auto a=std::make_unique<SidNativeSession>(d,rate);auto b=std::make_unique<SidNativeSession>(d,rate);if(a->chipCount()!=4)return 11;
  double pos=0.;while(pos<rate*.2){double step=0.;if(!a->scanSilent(rate*.2-pos,step)||step<=0.)return 12;pos+=step;}
  SidNativeSession::SeekState state;if(!a->saveSeekState(state)||!b->restoreSeekState(state))return 13;
  std::array<float,4096> l{},r{},x{},y{};if(!a->render(l.data(),r.data(),4096,1.f)||!b->render(x.data(),y.data(),4096,1.f))return 14;
  double energy=0.;for(size_t i=0;i<l.size();++i){energy+=std::abs(l[i])+std::abs(r[i]);if(l[i]!=x[i]||r[i]!=y[i])return 15;}if(energy<.001)return 16;
  if(!b->restoreSeekState(state)||!b->render(x.data(),y.data(),4096,1.f)||l!=x||r!=y)return 17;
 }
 // Spec examples for all 16 combinations at N=4, and larger groups at N=15.
 const char* expected4[4][4]={{"LRLR","LCRL","CCLR","CCCC"},{"RLRL","RCLR","RLCC","CCCC"},{"LLRR","LCCR","CCLR","CCCC"},{"LLRR","LCCR","CCLR","CCCC"}};
 const char* expected15[4][4]={{"LRLRLRLRLRLRLRL","LCRLCRLCRLCRLCR","CCCCCLRLRLRLRLR","CCCCCCCCCCCCCCC"},{"RLRLRLRLRLRLRLR","RCLRCLRCLRCLRCL","RLRLRLRLRLCCCCC","CCCCCCCCCCCCCCC"},{"LLRRLLRRLLRRLLR","LLCCRRLLLCCCRRR","CCCCCLLLRRRLLRR","CCCCCCCCCCCCCCC"},{"LLLLLLLLRRRRRRR","LLLLLCCCCCRRRRR","CCCCCLLLLLRRRRR","CCCCCCCCCCCCCCC"}};
 auto letters=[](unsigned n,unsigned flags){std::string r;auto positions=sidV5Positions(n,flags);for(unsigned i=0;i<n;++i)r+="?LCR"[unsigned(positions[i])];return r;};
 for(unsigned mode=0;mode<4;++mode)for(unsigned layout=0;layout<4;++layout){const unsigned flags=(mode<<8)|(layout<<6);auto large=std::string(expected15[mode][layout]);large.erase(std::remove(large.begin(),large.end(),' '),large.end());if(letters(4,flags)!=expected4[mode][layout]||letters(15,flags)!=large)return 23;for(unsigned n=1;n<=15;++n){const auto p=sidV5Positions(n,flags);for(unsigned i=0;i<15;++i)if((i<n)==(p[i]==SidChipPosition::legacy))return 24;if(n==1&&p[0]!=SidChipPosition::center)return 25;}}
 // Independent reference calculation of the upstream Q16 gain and fixed
 // 1-3 chip matrix. Coherent sums may exceed unity; do not clip the DSP.
 auto ref=[](unsigned n){return n?float(unsigned(65536.0/std::sqrt(double(n))))/65536.f:0.f;};
 for(unsigned n=1;n<=15;++n)if(sidReferenceGain(n)!=ref(n))return 35;
 for(unsigned n=1;n<=15;++n)for(unsigned flags=0;flags<1024;flags+=64){
  const auto positions=sidV5Positions(n,flags);const auto g=sidAuthorMixGain(n,positions);
  unsigned lc=0,rc=0;for(unsigned c=0;c<n;++c){lc+=positions[c]!=SidChipPosition::right;rc+=positions[c]!=SidChipPosition::left;}
  if(g.left!=ref(lc?lc:1)||g.right!=ref(rc?rc:1))return 36;
  float l=0,r=0;
  for(unsigned c=0;c<n;++c){const auto p=positions[c];const auto m=sidStereoMatrix(n,c,p,g);m.add(l,r,1.f,1.f);
   float x=0,y=0;m.add(x,y,.75f,-.25f);
   if(p==SidChipPosition::center&&(x!=.75f*g.left||y!=-.25f*g.right))return 35;
   if(p==SidChipPosition::left&&(x!=.25f*g.left||y!=0))return 35;
   if(p==SidChipPosition::right&&(x!=0||y!=.25f*g.right))return 35;
   for(unsigned choice=1;choice<=3;++choice){float a=0,b=0;sidStereoMatrix(n,c,sidPositionOverride(choice,p),g).add(a,b,1.f,1.f);if(a!=(choice==3?0:g.left)||b!=(choice==1?0:g.right))return 38;}
  }
  if(std::abs(l-lc*ref(lc))>2.e-6f||std::abs(r-rc*ref(rc))>2.e-6f)return 36;
 }
 for(unsigned n=1;n<=15;++n){SidV5Positions legacy{};const auto g=sidAuthorMixGain(n,legacy);for(unsigned c=0;c<n;++c){const auto m=sidStereoMatrix(n,c,legacy[c],g);const float el=ref(n)*(n>=2&&n<=3&&c==n-1?.5f:1.f),er=ref(n)*(n>=2&&n<=3&&c==0?.5f:1.f);if(m.ll!=el||m.rr!=er||m.lr!=0||m.rl!=0)return 37;}}
 // The original 6581 model has a small idle/DC signal even on unplayed chips.
 // Subtract a reference with only the target voice muted to measure its placement.
 auto checkTone=[&](std::vector<uint8_t> data,unsigned chip,SidChipPosition pan,unsigned choice=0){
  auto live=std::make_unique<SidNativeSession>(data,44100.);auto silent=std::make_unique<SidNativeSession>(data,44100.);
  live->selectChip(chip);silent->selectChip(chip);live->setChipStereoPosition(choice);silent->setChipStereoPosition(choice);silent->setVoice(0,0.,true);
  std::array<float,4096> l{},r{},x{},y{};if(!live->render(l.data(),r.data(),4096,1.f)||!silent->render(x.data(),y.data(),4096,1.f))return false;
  double le=0,re=0;for(size_t i=0;i<l.size();++i){le+=std::abs(l[i]-x[i]);re+=std::abs(r[i]-y[i]);}
  if(le+re<.001||(pan==SidChipPosition::left&&re>1.e-6)||(pan==SidChipPosition::right&&le>1.e-6)||(pan==SidChipPosition::center&&(le<.001||re<.001))){std::cerr<<"tone placement "<<unsigned(pan)<<" L "<<le<<" R "<<re<<"\n";return false;}return true;
 };
 for(unsigned mode=0;mode<4;++mode)for(unsigned layout=0;layout<4;++layout){
  const unsigned flags=(mode<<8)|(layout<<6);
  for(unsigned chip=0;chip<4;++chip){auto data=fixture(0,4,0,false,0xd400+0x20*chip);data[118]|=uint8_t(flags>>8);data[119]|=uint8_t(flags);if(!checkTone(data,chip,sidV5Positions(4,flags)[chip]))return 27;}
 }
 if(!checkTone(d,3,SidChipPosition::left,1)||!checkTone(d,3,SidChipPosition::center,2)||!checkTone(d,3,SidChipPosition::right,3))return 29;
 // Capture/reload must retain the author's layout, not the legacy mix.
 {auto session=std::make_unique<SidNativeSession>(d,44100.);std::vector<std::unique_ptr<SidTraceRecorder>> recorders;for(unsigned c=0;c<4;++c){recorders.push_back(std::make_unique<SidTraceRecorder>(std::vector<std::pair<double,double>>{{.01,.07}},session->systemClock()));session->setChipTraceRecorder(c,recorders.back().get());}for(int i=0;i<16;++i)if(!session->render(nullptr,nullptr,256,1.f))return 30;SidTraceSet traces;for(unsigned c=0;c<4;++c){session->setChipTraceRecorder(c,nullptr);auto t=recorders[c]->result().front();auto bytes=encodeSidTrace(*t);auto decoded=decodeSidTrace(bytes.data(),bytes.size());if(!decoded||decoded->authorPosition!=sidV5Positions(4,0)[c])return 31;traces.push_back(decoded);}
  MultiSidTraceSession replay(traces,44100.,1);replay.resetTrace();std::array<float,256> l{},r{};double le=0,re=0;for(int i=0;i<6;++i){if(!replay.render(l.data(),r.data(),256,1.f))return 32;for(size_t j=0;j<l.size();++j){le+=std::abs(l[j]);re+=std::abs(r[j]);}}if(re<.001||le>re*.1)return 33;
 }
 for(unsigned c=0;c<4;++c){const auto i=sidChipParameter(sidStereoPositionIndex,c);if(i!=306+c||sidBaseParameter(i)!=sidStereoPositionIndex||sidPlayerParameters[i].initial!=0)return 34;}
 std::cout<<"SID v5: four-chip parsing, fourth-chip audio, repeatable checkpoints, footer validation, legacy v4, parameter mapping, 16 stereo configurations, overrides and trace roundtrip passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 99;}}
