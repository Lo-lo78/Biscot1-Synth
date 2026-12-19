// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64NativeCompiler.h"
#include "TrackerC64Song.h"
#include <iostream>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
int main(){try{
 NativeResolvedInput in;in.config.loop=true;in.loopSection=1;
 for(unsigned sec=0;sec<3;++sec){
  for(unsigned t=0;t<480;++t){
   Frame f;
   // Non-power-of-two phases, two voices share exact PWM; cutoff has a
   // different curve and isolated literal exceptions. Duplicate gates and
   // ADSR writes retain order, including at a section boundary.
   if(t%13!=0){
    unsigned phase=(t+sec*3)%48;uint8_t lo=uint8_t(phase*5+1),hi=uint8_t(phase/4);
    if(t%12==1){f.push_back({4,0x40});f.push_back({5,0x23});}
    for(unsigned base:{0u,7u}){f.push_back({uint8_t(base+2),lo});f.push_back({uint8_t(base+3),hi});}
    f.push_back({21,uint8_t(phase&7)});f.push_back({22,uint8_t(t==103?193:(phase*3+sec))});
    if(t%12==1){f.push_back({4,0x41});f.push_back({4,0x40});f.push_back({4,0x41});}
   }
   in.frames.push_back(std::move(f));
  }
  in.sections.push_back({unsigned(in.frames.size()),sec==1?3u:1u});
 }
 NativeResolvedInput encoded;auto gen=nativePhrase::discoverModulation(in,encoded);
 check(bool(gen)&&gen->replacements>1000,"phase discovery");
 check(gen->source[2]>=0&&gen->source[2]==gen->source[9],"shared PWM source");
 auto plan=nativePhrase::plan(encoded,nullptr,true,true,true);
 auto p=nativePhrase::emit(in,plan,&*gen);
 auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
 if(!v.complete)throw std::runtime_error(v.error);
 check(v.zeroPageReads==0&&v.zeroPageWrites==0,"zero page");
 // Independent exact verifier covers repeated play, loop and poisoned init.
 auto old=nativePhrase::emit(in,nativePhrase::plan(in));
 auto selected=compileGeneralNative(in,ExportProfile::fast);
 check(selected.monitor.used<=old.monitor.used||!selected.nativeModulationKernel,"size guard");
 std::cout<<"phase "<<gen->replacements<<" writes, "<<gen->tables[0].size()<<" sources; old "<<old.sidFileSize()<<" new "<<p.sidFileSize()<<" selected "<<selected.sidFileSize()<<"; peak "<<v.peakCycles<<" mean "<<v.meanCycles<<"\n";
 // F2 lane repeat transposes are additive to F1/step transpose and do not
 // change the deterministic start times or mutate the source table.
 TrackerPatternBank bank;auto& table=bank.at(0);table.length=1;
 TrackerSong song;song.laneLengths={1,1,1};song.laneRepeats[0]=3;song.laneTransposes[0]={7,-5,0};song.laneSpeeds[0]={1,2,1};
 auto& row=song.atStep(0,0);row.insert(1);row.values[1]=0;row.insert(3);row.values[3]=2;
 auto playable=compileTrackerSong(song,0,bank);
 auto t=timeline(playable,0,6.,&song,nullptr,125.,18.);
 const auto& events=t.events.empty()?t.polyEvents:t.events;
 check(events.size()==3,"F2 repeat events");check(events[0].transpose==9&&events[1].transpose==-3&&events[2].transpose==2,"F2 repeat transpose");
 check(events[0].at==0&&events[1].at==6&&events[2].at==12,"F2 fixed timeline");
 check(events[0].duration==6&&events[1].duration==3&&events[2].duration==6,"F2 repeat speed");
 std::cout<<"F2 repeat Speed/Transpose and exact phase playback passed\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
