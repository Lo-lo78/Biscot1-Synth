// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64Song.h"
#include "TrackerC64NativeCompiler.h"
#include <iostream>
using namespace biscot;using namespace biscot::c64tracker;
static void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
int main(){try{
 Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
 auto bank=initialBank();auto& t=bank.at(0);t.length=1;t.cells(0,0)={{1,60},{2,1.},{2004,2},{3050,0}};
 TrackerSongBank songs;
 for(int i=0;i<3;i++){auto& s=songs.at(i);s.laneLengths={2,2,2};auto& e=s.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=1;}
 c.songOrder={{0,1,7,4},{1,1,-5,8},{2,1,0,4,-1,1,true}};
 auto encoded=songOrderText(c.songOrder);std::vector<SongOrderEntry> decoded;
 check(parseSongOrder(encoded,decoded)&&decoded==c.songOrder,"F3 persistence");
 std::vector<std::pair<unsigned,int>> notes;
 NativeResolutionObserver o;o.voice=[&](const NativeVoiceObservation& v){if(v.op==0&&v.retrigger)notes.emplace_back(v.tick,v.note);};
 auto in=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0,nullptr,&o);
 check(notes==std::vector<std::pair<unsigned,int>>{{0,67},{12,55},{18,60}},"F3 transpose, speed and end");
 auto image=nativePhrase::emit(in,nativePhrase::plan(in));auto v=verifyZeroPageFreeImage(in,{image.image,loadAddress,image.init,image.play,image.bssBytes,image.freePageStart,image.freePageCount});
 check(v.complete&&v.zeroPageReads==0&&v.zeroPageWrites==0,"F3 CPU trace");
 c.songOrder={{0,1},{1,2,0,4,0,3},{2,1,0,4,-1,1,true}};
 auto plan=planArrangement(c,songs,0);check(plan.songs==std::vector<int>{0,1,0,1,0,1,2},"finite backward loop");
 c.songOrder[1].loopCount=0;plan=planArrangement(c,songs,0);check(plan.songs==std::vector<int>{0,1}&&plan.loopSection==0,"infinite loop");
 // Synthetic absence of writes: one WAIT opcode and one block terminator.
 NativeResolvedInput silent;silent.config=c;silent.frames.resize(100);silent.sections={{100,1}};
 auto old=nativePhrase::plan(silent,nullptr,false,false);auto improved=nativePhrase::plan(silent);
 check(improved.shortWaitBase==1&&improved.blocks.size()==1&&improved.blocks.front().size()==2,"100 frames use one WAIT byte");
 auto a=nativePhrase::emit(silent,old);auto b=nativePhrase::emit(silent,improved);
 auto verified=verifyZeroPageFreeImage(silent,{b.image,loadAddress,b.init,b.play,b.bssBytes,b.freePageStart,b.freePageCount});
 check(verified.complete,"full-range WAIT verification");
 std::cout<<"F3 serialization, timing, transposition, loops, exact 6510 writes passed; 100 frame WAIT: "<<a.sidFileSize()<<" -> "<<b.sidFileSize()<<" bytes\n";
 return 0;
}catch(std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
