// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidNativeSession.h"
#include "../Source/SidOfflineRender.h"
#include <iostream>
using namespace biscot;
int main(){try{
 std::vector<uint8_t> imf;auto w=[&](uint8_t r,uint8_t v,unsigned dt=0){imf.insert(imf.end(),{r,v,uint8_t(dt),uint8_t(dt>>8)});};
 w(1,32);w(0x20,0x21);w(0x23,0x21);w(0x40,24);w(0x43,0);w(0x60,0xf5);w(0x63,0xf5);w(0x80,0x48);w(0x83,0x48);w(0xa0,0x44);w(0xb0,0x32,560);w(0xb0,0x12,56);
 auto t=decodeAdlib(imf,".imf");if(std::abs(t.seconds-1.1)>1e-8)return 1;auto b=t.encode();auto a=std::make_unique<SidNativeSession>(b,44100),q=std::make_unique<SidNativeSession>(b,44100);if(!a->hasOpl()||a->chipCount()!=0||!a->isAdlib())return 2;
 std::array<float,256> x{},y{};double energy=0;for(int n=0;n<20;++n){if(!a->render(x.data(),nullptr,256,1))return 3;for(auto v:x)energy+=v*v;}if(energy<.001)return 4;SidNativeSession::SeekState checkpoint;if(!a->saveSeekState(checkpoint)||!q->restoreSeekState(checkpoint))return 5;if(!a->render(x.data(),nullptr,256,1)||!q->render(y.data(),nullptr,256,1)||x!=y)return 6;
 auto mix=SidMixSnapshot{};for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;auto offline=std::make_unique<SidOfflineRender>(b,44100,1,mix,120);energy=0;for(int n=0;n<20;++n){if(!offline->render(x.data(),y.data(),256))return 7;for(auto v:x)energy+=v*v;}if(energy<.001)return 8;
 auto muted=oplOriginalControls();muted[0]=0;a->setOplControls(muted);a->render(x.data(),nullptr,256,1);for(auto v:x)if(v!=0)return 9;
 // Synthetic VGM, one register write plus 1/60 s wait and end.
 std::vector<uint8_t> vgm(0x80);std::memcpy(vgm.data(),"Vgm ",4);vgm[8]=0x51;vgm[9]=1;vgm[0x34]=0x4c;vgm[0x50]=0x99;vgm[0x51]=0x9e;vgm[0x52]=0x36;vgm.insert(vgm.end(),{0x5a,0x20,1,0x62,0x66});if(decodeAdlib(vgm,".vgm").events.size()!=1)return 10;
 std::vector<uint8_t> dro(27);std::memcpy(dro.data(),"DBRAWOPL",8);dro[8]=2;dro[12]=2;dro[23]=0x7e;dro[24]=0x7f;dro[25]=1;dro[26]=0x20;dro.insert(dro.end(),{0,1,0x7e,99});if(std::abs(decodeAdlib(dro,".dro").seconds-.1)>1e-8)return 11;
 std::vector<uint8_t> raw{'R','A','W','A','D','A','T','A',0xe8,3,1,0x20,10,0,255,255};if(decodeAdlib(raw,".raw").events.size()!=1)return 12;
 try{vgm[0x53]=0x40;decodeAdlib(vgm,".vgm");return 13;}catch(const std::runtime_error&){}
 std::cout<<"Native AdLib IMF, DRO, RAW, VGM, BOPL, audio, mute, seek and export OK\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 20;}}
