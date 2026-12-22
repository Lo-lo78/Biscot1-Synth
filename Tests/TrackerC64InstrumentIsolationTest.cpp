// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64Song.h"
#include "TrackerC64NativeCompiler.h"
#include "TrackerPatternText.h"
#include "TrackerCellPresentation.h"
#include <iostream>
using namespace biscot;using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static TrackerSongStep& trigger(TrackerSong& s,int lane,int row,int id,int len=1){auto& e=s.atStep(lane,row);e.insert(1);e.values[1]=id;e.values[6]=len;return e;}
static NativeResolvedInput resolve(const Config& cfg,const TrackerPatternBank& bank,const TrackerSong& song,NativeResolutionObserver* obs=nullptr){
 NativeResolvedInput in;auto m=compileSong(cfg,{&bank,&bank},{&song,&song},nullptr,nullptr,true,nullptr,nullptr,nullptr,nullptr,&in,obs);in.rowFrames=m.rowFrames;in.patternFrames=m.patternFrames;return in;
}
static void verify(const NativeResolvedInput& in){
 auto p=compileGeneralNative(in,ExportProfile::fast);auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
 if(!v.complete)throw std::runtime_error(v.error);
 check(p.fits()&&p.zeroPageBytes==0,"Fast export and 0 ZP");
}
int main(){try{
 check(parameter(1108)->min==-2047&&frameParameter(frameCutoff)->min==-2047,"signed filter cutoff");
 check(trackerCellValue(3058,0)=="Auto"&&trackerCellValue(3058,1)=="Off"&&trackerCellValue(3058,2)=="On","filter enable speech");
 for(unsigned speed=1;speed<=4;++speed){
  Config c;c.fixedPatternGrid=true;c.configureProjectMode(Config::ProjectMode::musicCia,speed);c.setNativeStepFrames(6);
  const unsigned grid=unsigned(c.stepFrames());
  TrackerPatternBank bank;for(int m=0;m<6;++m){auto& p=bank.at(m);p=TrackerPattern(false);p.length=1;p.cells(0,0)={{1,double(48+m)},{2,1.},{2004,2},{2008,0},{2009,0},{2010,15},{2011,6},{3050,double(m)},{3051,2}};}
  // Use 36 pairs with a gap between pairs. A held first instrument must
  // never eat the second onset, even across a waveform/ADSR transition.
  TrackerSong s;s.laneLengths={108,1,1};unsigned pair=0;
  for(int a=0;a<6;++a)for(int b=0;b<6;++b){trigger(s,0,pair*3,a);trigger(s,0,pair*3+1,b);++pair;}
  unsigned onsets=0;NativeResolutionObserver obs;obs.voice=[&](auto& o){if(o.op==0&&o.retrigger&&o.gate){++onsets;check(o.tick%grid==0,"fixed grid second onset");check(o.triggerMode==unsigned(o.patternSlot),"chosen trigger mode");}};
  auto in=resolve(c,bank,s,&obs);check(onsets==72,"all 72 triggers");
  std::vector<std::array<unsigned,25>> states;std::array<unsigned,25> r{};
  in.eachPlayFrame([&](auto& f){for(auto w:f)if(w.reg<25)r[w.reg]=w.value;states.push_back(r);});
  const unsigned pre=in.music.preroll;const unsigned lead=unsigned(c.engineMultiplier()*2);
  pair=0;for(int a=0;a<6;++a)for(int b=0;b<6;++b){
   unsigned t=pre+(pair*3+1)*grid;check(t<states.size()&&(states[t][4]&0xf1)==0x41,"second note waveform and gate");
   if(a<4&&b>=4){
    bool off=false,on=false;for(unsigned i=t-lead;i<t;++i)for(auto w:in.frames.at(i))if(w.reg==4){if(!(w.value&1))off=true;else if(off)on=true;}
    check(off&&on,"wave precharge includes real Gate edge from held voice");
   }++pair;
  }
  verify(in);
  // One sustained bass and one filtered kick, then dry noise. The first
  // kick frame overrides the priority, and frame 2 returns ownership.
  TrackerPatternBank fb;auto& bass=fb.at(0);bass=TrackerPattern(false);bass.length=4;bass.cells(0,0)={{1,36},{2,1},{2004,2},{2010,15},{3050,2},{3051,3}};
  bass.cells(0,1)={{1108,-500},{1117,1000},{1118,0},{1119,0},{1120,1},{3058,2},{3059,1}};
  bass.cells(0,2)={{1122,1},{1136,.5}};
  auto& kick=fb.at(1);kick=TrackerPattern(false);kick.length=1;kick.cells(0,0)={{1,60},{2,1},{2004,3},{3050,5},{2010,15}};
  kick.cells(0,1)={{1108,100},{3058,2},{3059,0}};
  kick.steps[0].frames[0]={{frameFilterPriority,15},{frameCutoff,200}};
  kick.steps[0].frames[2]={{frameFilterEnable,1}};
  auto& dry=fb.at(2);dry=TrackerPattern(false);dry.length=2;dry.cells(0,0)={{1,74},{2,1},{2004,3},{2010,15}};dry.cells(1,0)={{1,67}};
  int slot=-1;TrackerPattern restored(false);auto txt=serializeTrackerPattern(kick,1);
  check(deserializeTrackerPattern(txt,slot,restored)&&serializeTrackerPattern(restored,slot)==txt,"new frame controls persist");
  TrackerSong mix;mix.laneLengths={4,4,1};trigger(mix,0,0,0,4);trigger(mix,1,1,1);trigger(mix,1,2,2,2);
  std::map<unsigned,std::pair<unsigned,unsigned>> filters;
  obs.filter=[&](auto& f){filters[f.tick]={f.owner,unsigned(f.registers[2]&7)};if(f.tick==0)check((f.registers[0]|unsigned(f.registers[1])<<3)==500,"negative cutoff only clamped after envelope");};
  obs.voice=[&](auto& v){
   if(v.op==1&&v.tick==2*grid){check(v.triggerMode==0&&v.params[371]<0,"HR settings not inherited");check(v.params[108]==1200&&v.params[136]==0,"filter and PWM not inherited");}
  };
  auto input=resolve(c,fb,mix,&obs);
  check(filters[0]==std::pair<unsigned,unsigned>{0,1},"bass alone is filtered");
  check(filters[grid]==std::pair<unsigned,unsigned>{1,3},"kick takes priority with both filtered");
  check(filters[grid+2]==std::pair<unsigned,unsigned>{0,1},"frame bypass returns to bass");
  check(filters[2*grid]==std::pair<unsigned,unsigned>{0,1},"dry Table does not route");
  verify(input);
  std::cout<<"1x-4x speed "<<speed<<": 36 mode pairs, cutoff, priority, frame bypass, native verification passed\n";
 }
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
