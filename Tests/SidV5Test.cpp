// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidPlayerParameters.h"
#include "../Source/SidV5Metadata.h"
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
 if(valid(fixture(0,5))||valid(fixture(7,4)))return 4;
 auto invalid=extended;invalid.back()=0xff;if(valid(invalid))return 5;invalid=d;invalid[118]|=8;if(valid(invalid))return 6;
 auto legacy=d;legacy[5]=4;legacy[122]=0x42;legacy[123]=0x44;SidTune old(legacy.data(),uint_least32_t(legacy.size()));if(!old.getStatus()||old.getInfo()->sidChips()!=3)return 7;
 auto explicitStart=fixture(4,4,0x48);SidTune p(explicitStart.data(),uint_least32_t(explicitStart.size()));if(!p.getStatus()||p.getInfo()->sidChipBase(1)!=0xd480||p.getInfo()->sidChipBase(2)!=0xd4a0||p.getInfo()->sidChipBase(3)!=0xd500)return 8;
 const unsigned expected[7][3]={{0xd420,0xd440,0xd460},{0xd440,0xd480,0xd4c0},{0xd480,0xd500,0xd580},{0xd500,0xd600,0xd700},{0xd420,0xd480,0xd4a0},{0xd420,0xd500,0xd520},{0xd500,0xde00,0xdf00}};
 for(unsigned cfg=0;cfg<7;++cfg){auto data=fixture(cfg,4,0,false,expected[cfg][2]);SidTune mapped(data.data(),uint_least32_t(data.size()));if(!mapped.getStatus())return 19;for(unsigned c=0;c<3;++c)if(mapped.getInfo()->sidChipBase(c+1)!=expected[cfg][c])return 20;auto session=std::make_unique<SidNativeSession>(data,44100.);std::array<float,4096> x{};if(!session->render(x.data(),nullptr,4096,1.f))return 21;double energy=0.;for(auto v:x)energy+=std::abs(v);if(energy<.001)return 22;}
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
 std::cout<<"SID v5: four-chip parsing, fourth-chip audio, repeatable checkpoints, footer validation, legacy v4 and parameter mapping passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 99;}}
