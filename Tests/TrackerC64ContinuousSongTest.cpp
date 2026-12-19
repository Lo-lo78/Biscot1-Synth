// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64Song.h"
#include "TrackerC64NativeCompiler.h"
#include <iostream>
using namespace biscot;using namespace biscot::c64tracker;
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
static TrackerSongStep& trigger(TrackerSong& s,int lane,int row,int id,int len,double speed=1.){
 auto& e=s.atStep(lane,row);e.insert(1);e.values[1]=id;e.values[6]=len;
 if(speed!=1.){e.insert(2);e.values[2]=speed;}return e;
}
static std::vector<Frame> expand(const NativeResolvedInput& in){std::vector<Frame> v;in.eachPlayFrame([&](const Frame& f){v.push_back(f);});return v;}
static bool same(const std::vector<Frame>& a,const std::vector<Frame>& b){
 return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](const Frame& x,const Frame& y){
  return x.size()==y.size()&&std::equal(x.begin(),x.end(),y.begin(),[](Write w,Write v){return w.reg==v.reg&&w.value==v.value;});});
}
static NativeVerification cpu(const NativeResolvedInput& in){
 auto p=nativePhrase::emit(in,nativePhrase::plan(in));
 auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
 if(!v.complete)throw std::runtime_error(v.error);
 check(v.zeroPageReads==0&&v.zeroPageWrites==0,"zero page");
 check(v.activeFrameCycles.size()==in.playCalls(),"exact frame count");
 std::cout<<"SID "<<p.sidFileSize()<<" bytes, frames "<<in.playCalls()<<", gate edges "<<v.gateIntervals<<", shortest gate off "<<v.minGateOffCycles<<", peak "<<v.peakCycles<<", mean "<<v.meanCycles<<"\n";
 return v;
}
int main(){try{
 for(bool native:{true,false})for(int speed:{1,2,3})for(bool drumsOnly:{true,false}){
  Config c;c.fixedPatternGrid=true;if(native)c.setNativeStepFrames(7);else c.restoreTempo(123.,0);
  auto bank=initialBank();
  auto& kick=bank.at(0);kick.length=4;
  for(int n=0;n<4;++n)kick.cells(n,0)={{1,double(52-n*5)},{2,1.},{2004,8},{3050,0}};
  auto& hat=bank.at(1);hat.length=2;hat.cells(0,0)={{1,84},{2,1.},{2004,8},{3050,0}};hat.cells(1,0)={{2,0.}};
  TrackerSongBank songs;
  for(int slot:{0,1}){auto& s=songs.at(slot);s.laneLengths={16,16,16};s.laneSpeeds[0]={double(speed)};
   for(int row=0;row<16;row+=4)trigger(s,0,row,0,4);
   if(!drumsOnly){s.laneSpeeds[1]={2.};for(int row=0;row<16;row+=2)trigger(s,1,row,1,2);}
  }
  c.songOrder={{0,2},{1,1}};c.songOrderLoop=-1;
  std::vector<unsigned> starts,hatStarts;NativeResolutionObserver obs;obs.voice=[&](const NativeVoiceObservation& o){
   if(o.op==0&&o.retrigger&&o.patternStep==0)starts.push_back(o.tick);
   if(o.op==1&&o.retrigger&&o.patternStep==0)hatStarts.push_back(o.tick);
  };
  auto in=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0,nullptr,&obs);
  check(starts.size()==12,"12 kick starts");
  for(unsigned i=0;i<starts.size();++i)check(starts[i]==unsigned(std::ceil(i*4*c.stepFrames()-1.e-8)),"kick absolute clock drift");
  if(!drumsOnly){check(hatStarts.size()==24,"24 hi hats");for(unsigned i=0;i<hatStarts.size();++i)check(hatStarts[i]==unsigned(std::ceil(i*2*c.stepFrames()-1.e-8)),"hat independent clock");}
  // A single flat 48-step Pattern is an independent semantic reference.
  TrackerSongBank flat;auto& all=flat.at(0);all=songs.at(0);all.laneLengths={48,48,48};
  for(unsigned lane=0;lane<3;++lane)for(int repeat=1;repeat<=2;++repeat)for(auto [row,e]:songs.at(0).lanes[lane])all.lanes[lane][row+16*repeat]=e;
  Config c2=c;c2.songOrder={{0,1}};
  auto ref=resolveNativeArrangement(c2,{&bank,&bank},{&flat,&flat},0);
  check(same(expand(in),expand(ref)),"ordered frames differ at Pattern boundary");
  auto trace=expand(in);bool volume=false;for(auto w:trace.front())if(w.reg==24&&(w.value&15))volume=true;
  check(volume,"drums initialize D418");std::cout<<(native?"integer ":"fractional ")<<"speed "<<speed<<(drumsOnly?" drum ":" kick+hat ")<<"starts";for(auto t:starts)std::cout<<" "<<t;std::cout<<"\n";
  cpu(in);
 }
 // Unequal Pattern lengths; a Table may cross a Pattern boundary with no
 // new command. A new trigger on that same voice replaces the old one.
 {Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
  auto bank=initialBank();auto& p=bank.at(0);p.length=4;
  for(int n=0;n<4;++n)p.cells(n,0)={{1,double(60+n)},{2,1.},{2004,2},{3050,0}};
  TrackerSongBank s;s.at(0).laneLengths={2,2,2};s.at(1).laneLengths={3,3,3};trigger(s.at(0),0,1,0,4);
  c.songOrder={{0,1},{1,1}};std::vector<std::pair<unsigned,int>> notes;NativeResolutionObserver o;o.voice=[&](const NativeVoiceObservation& v){if(v.op==0&&v.retrigger)notes.emplace_back(v.tick,v.note);};
  auto in=resolveNativeArrangement(c,{&bank,&bank},{&s,&s},0,nullptr,&o);
  check(notes==std::vector<std::pair<unsigned,int>>{{6,60},{12,61},{18,62},{24,63}},"Table carries across empty Pattern boundary");
  cpu(in);trigger(s.at(1),0,0,0,1);notes.clear();auto replacement=resolveNativeArrangement(c,{&bank,&bank},{&s,&s},0,nullptr,&o);
  check(notes==std::vector<std::pair<unsigned,int>>{{6,60},{12,60}},"new Pattern trigger replaces pending table");
  cpu(replacement);
 }
 // Transpose/speed deletion is non-destructive, even before a save/reload.
 {Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
  auto b=initialBank();b.at(0).length=2;b.at(0).cells(0,0)={{1,60},{2,1},{2004,2},{3050,0}};b.at(0).cells(1,0)={{1,61},{2,1},{2004,2},{3050,0}};
  TrackerSongBank s;auto& song=s.at(0);song.laneLengths={8,8,8};auto& e=trigger(song,0,0,0,2);e.insert(3);e.values[3]=7;e.insert(2);e.values[2]=2.;
  auto x=compileTrackerSong(song,0,b);auto t=timeline(x,0,6.,&song,nullptr,c.bpm,48.);
  check(t.events[0].transpose==7&&t.events[1].at==3.,"transpose and speed active");
  e.erase(3);e.erase(2);x=compileTrackerSong(song,0,b);t=timeline(x,0,6.,&song,nullptr,c.bpm,48.);
  check(t.events[0].transpose==0&&t.events[1].at==6.,"deleted transpose/speed restored defaults");
  song.laneSpeeds[0]={3.};song.laneSpeeds[1]={2.};trigger(song,1,0,0,2);x=compileTrackerSong(song,0,b);
  auto a=timeline(x,0,6.,&song,nullptr,c.bpm,48.);auto h=timeline(x,1,6.,&song,nullptr,c.bpm,48.);
  check(a.events[1].at==2.&&h.events[1].at==3.&&a.rowFrames[1]==h.rowFrames[1],"independent lane Speed");
  std::cout<<"Transpose removal, Speed removal, independent lane clocks passed\n";
 }
 // Hard restart lead occurs on the existing timeline rather than as
 // an inserted silent frame at each Pattern or loop boundary.
 {Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
  auto b=initialBank();b.at(0).length=1;b.at(0).cells(0,0)={{1,60},{2,1.},{2004,2},{2008,1},{2009,4},{2010,12},{2011,3},{3050,2},{3051,2}};
  TrackerSongBank s;for(int slot:{0,1}){s.at(slot).laneLengths={1,1,1};trigger(s.at(slot),0,0,0,1);}
  c.songOrder={{0,2},{1,2}};c.songOrderLoop=0;
  auto in=resolveNativeArrangement(c,{&b,&b},{&s,&s},0);check(in.playCalls()==26&&in.loopSection>=0,"only initial two-frame HR preparation");
  auto f=expand(in);unsigned ctrl=0,ad=0;
  for(unsigned t=0;t<f.size();++t){for(auto w:f[t]){if(w.reg==4)ctrl=w.value;if(w.reg==5)ad=w.value;}
   if(t>=2&&(t-2)%6==0)check((ctrl&1)&&ad==0x14,"exact HR Gate/ADSR restoration");
   if(t%6==1)check(!(ctrl&1),"gate off before attack, including loop entry");
  }
  cpu(in);std::cout<<"Hard Restart loop and re-init passed\n";
 }
 // Same pattern repeated, nonconsecutive references and loop: no extra
 // musical frames, exact repeats/Init re-entry even with poisoned BSS/ZP.
 {Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
  auto b=initialBank();b.at(0).length=1;b.at(0).cells(0,0)={{1,60},{2,1.},{2004,2},{3050,0}};
  TrackerSongBank s;for(int slot:{0,1}){s.at(slot).laneLengths={4,4,4};trigger(s.at(slot),0,0,0,1);}
  c.songOrder={{0,2},{1,2},{0,1}};c.songOrderLoop=1;
  auto in=resolveNativeArrangement(c,{&b,&b},{&s,&s},0);check(in.playCalls()==120&&in.loopSection>=0,"loop length");cpu(in);
  c.songOrderLoop=-1;c.songOrder={{0,2},{1,2}};auto small=resolveNativeArrangement(c,{&b,&b},{&s,&s},0);
  auto smallP=nativePhrase::emit(small,nativePhrase::plan(small));
  c.songOrder={{0,100},{1,100}};auto large=resolveNativeArrangement(c,{&b,&b},{&s,&s},0);
  auto largeP=nativePhrase::emit(large,nativePhrase::plan(large));
  check(largeP.sidFileSize()<=smallP.sidFileSize()+64,"200 copies reuse blocks and order counters");cpu(large);
  std::cout<<"Copy order: "<<smallP.sidFileSize()<<" -> "<<largeP.sidFileSize()<<" bytes, 4 -> 200 occurrences\n";
 }
 std::cout<<"Continuous arrangement suite passed\n";return 0;
}catch(std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
