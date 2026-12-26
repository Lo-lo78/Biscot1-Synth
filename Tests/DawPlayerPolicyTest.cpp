// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidHostTransport.h"
#include "../Source/PlayerDoublePress.h"
#include "../Source/AdlibMetadata.h"
#include "../Source/ParameterCatalog.h"
#include <iostream>
using namespace biscot;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": " #x "\n";return 1;}}while(false)
int main(){
 using T=DawTransportTarget;using A=SidHostAction;
 static_assert(dawTransportTargetDef.initial==0 && dawTransportTargetDef.index==61000);
 for(auto t:{T::synth,T::player,T::tracker}){
  auto stopped=dawTransportRoute(t,false,true);CHECK(stopped.allowLocalPlayer&&stopped.allowLocalTracker&&!stopped.playerHost&&!stopped.trackerHost);
  auto portable=dawTransportRoute(t,true,true,true);CHECK(portable.allowLocalPlayer&&portable.allowLocalTracker&&!portable.playerHost&&!portable.trackerHost);
  for(bool native:{false,true}){
   auto r=dawTransportRoute(t,true,native);
   CHECK(r.playerHost==(t==T::player));CHECK(r.trackerHost==(t==T::tracker));CHECK(r.nativeTrackerHost==(t==T::tracker&&native));
   CHECK(r.allowLocalPlayer==r.playerHost);CHECK(r.allowLocalTracker==r.trackerHost);
  }
 }
 CHECK(sidDawHostAction(0,0,true,false,false)==A::play);
 CHECK(sidDawHostAction(2,2,true,false,false)==A::play);
 CHECK(sidDawHostAction(1,1,true,false,false)==A::pause);
 CHECK(sidDawHostAction(0,0,true,true,true)==A::none);
 CHECK(sidDawHostAction(0,0,false,true,true)==A::stop);
 CHECK(sidDawHostAction(2,0,true,true,false)==A::play);
 CHECK(sidDawHostAction(1,2,true,true,true)==A::pause);
 CHECK(sidDawHostAction(0,1,true,true,true)==A::stop);
 CHECK(sidDawHostAction(0,0,true,false,false,true)==A::none);
 CHECK(sidHostAction(0,0,true,false,false)==A::none);
 PlayerDoublePress d;using R=PlayerDoublePress::Result;
 CHECK(d.press(10,'J',100)==R::first);CHECK(d.press(10,'J',200)==R::repeat);
 CHECK(d.press(10,'J',800)==R::repeat);d.release();CHECK(d.press(10,'J',810)==R::first);
 d.release();CHECK(d.press(10,'J',950)==R::second);d.release();CHECK(d.press(10,'J',960)==R::first);
 d.release();CHECK(d.press(2,'2',1000)==R::first);d.release();CHECK(d.press(2,'2',1200)==R::second);
 d.reset();CHECK(d.press(2,'2',1210)==R::first);d.reset();CHECK(d.press(1,'1',0xffffff00)==R::first);d.release();CHECK(d.press(1,'1',50)==R::second);
 std::vector<uint8_t> vgm(0x80);
 auto le=[&](size_t p,uint32_t v){for(int i=0;i<4;++i)vgm[p+i]=uint8_t(v>>(i*8));};
 std::memcpy(vgm.data(),"Vgm ",4);le(8,0x151);le(0x18,44100);le(0x1c,0x64);le(0x20,22050);le(0x50,3579545);le(0x34,0x4c);
 vgm.insert(vgm.end(),{0x5a,0x20,1,0x62,0x66});const auto tag=vgm.size();
 le(0x14,uint32_t(tag-0x14));vgm.insert(vgm.end(),{'G','d','3',' ',0,1,0,0,0,0,0,0});
 for(auto str:{u"Test title",u"",u"Game",u"",u"DOS",u"",u"Auth\u00f6r",u"",u"1994",u"Creator",u"Note \U0001f3b5"}){
  for(const char16_t* p=str;*p;++p){vgm.push_back(uint8_t(*p));vgm.push_back(uint8_t(*p>>8));}
  vgm.insert(vgm.end(),{0,0});
 }
 le(tag+8,uint32_t(vgm.size()-tag-12));le(4,uint32_t(vgm.size()-4));
 auto m=describeAdlib(vgm,".vgz");CHECK(m.format=="VGZ (compressed VGM)"&&m.clock==3579545&&m.version==0x151&&m.totalSamples==44100&&m.hasLoop&&m.loopSamples==22050);
 CHECK(m.title=="Test title"&&m.game=="Game"&&m.system=="DOS"&&m.author=="Auth\xc3\xb6r"&&m.released=="1994"&&m.creator=="Creator"&&m.notes=="Note \xf0\x9f\x8e\xb5");
 le(tag+8,0xffffffff);m=describeAdlib(vgm,".vgm");CHECK(m.title.empty()&&m.clock==3579545);
 CHECK(describeAdlib(std::span<const uint8_t>(vgm).first(16),".vgm").title.empty());
 std::cout<<"DAW route, host edge, manual ownership, repeat suppression and bounded GD3 metadata OK\n";
}
