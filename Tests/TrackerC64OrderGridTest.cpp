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
 // New F3 mix controls: same register resolver for preview and export.
 Config mixCfg;mixCfg.fixedPatternGrid=true;mixCfg.configureProjectMode(Config::ProjectMode::musicCia,2);mixCfg.setNativeStepFrames(6);
 auto mixBank=initialBank();auto& mixTable=mixBank.at(0);mixTable.length=1;
 mixTable.cells(0,0)={{1,60},{2,1.},{2004,2},{3050,0},{1007,15},{1108,500},{1110,1}};
 TrackerSongBank mixSongs;auto& m=mixSongs.at(0);m.laneLengths={1,1,1};for(int op=0;op<3;++op){auto& e=m.atStep(op,0);e.insert(1);e.values[1]=0;e.values[6]=1;}
 SongOrderEntry mixA{0,2},mixB{0,1};mixA.opTranspose={7,0,-12};mixA.curve=100;mixB.opTranspose={0,0,0};mixB.cutoffOffset=200;mixB.masterVolume=0;
 mixCfg.songOrder={mixA,mixB};check(parseSongOrder(songOrderText(mixCfg.songOrder),decoded)&&decoded==mixCfg.songOrder,"F3 mix persistence");
 check(!parseSongOrder("0:0:4:-1:1:0:0:0:0:0:16:0",decoded),"reject invalid master");
 std::array<unsigned,3> pitch0{},pitchEnd{};std::vector<std::array<uint8_t,4>> filter;
 NativeResolutionObserver mixObserver;
 mixObserver.voice=[&](const NativeVoiceObservation& x){if(x.tick==0)pitch0[x.op]=x.registers[0]|unsigned(x.registers[1])<<8;if(x.tick==24)pitchEnd[x.op]=x.registers[0]|unsigned(x.registers[1])<<8;};
 mixObserver.filter=[&](const NativeFilterObservation& x){if(x.tick<36)filter.push_back(x.registers);};
 auto mixed=resolveNativeArrangement(mixCfg,{&mixBank,&mixBank},{&mixSongs,&mixSongs},0,nullptr,&mixObserver);
 check(pitch0==std::array<unsigned,3>{frequency(67,mixCfg),frequency(60,mixCfg),frequency(48,mixCfg)},"independent transposes");
 check(pitchEnd==std::array<unsigned,3>{frequency(60,mixCfg),frequency(60,mixCfg),frequency(60,mixCfg)},"transpose returns to original");
 auto cutoffAt=[&](size_t k){return unsigned(filter[k][0]&7)|(unsigned(filter[k][1])<<3);};
 check(filter.size()==36&&cutoffAt(0)==500&&cutoffAt(12)==600&&cutoffAt(24)==700,"cutoff curve crosses repeat and reaches target");
 check((filter[0][3]&15)==15&&(filter[12][3]&15)==8&&(filter[24][3]&15)==0,"four-bit master fade");
 check((filter[0][3]&0xf0)==(filter[24][3]&0xf0),"preserve filter mode during master fade");
 for(auto profile:{ExportProfile::fast,ExportProfile::compact}){auto pg=compileGeneralNative(mixed,profile);check(pg.fits(),"F3 mix export fits");auto proof=verifyZeroPageFreeImage(mixed,{pg.image,loadAddress,pg.init,pg.play,pg.bssBytes,pg.freePageStart,pg.freePageCount});check(proof.complete,"F3 mix export exact SID writes");}
 std::cout<<"F3 independent pitch, cutoff and master curve: exact writes verified\n";
 // Independent fractional semitone offsets at all three tracker levels.
 mixTable.repeatTransposes={0.25};
 for(int op=0;op<3;++op){m.laneTransposes[op]={-0.15};auto& e=m.atStep(op,0);e.insert(3);e.values[3]=0.51;}
 mixA.transpose=2.25;mixA.opTranspose={0.01,-0.23,1.37};mixA.repeat=1;mixA.curve=0;
 mixB.transpose=0;mixB.opTranspose={};mixCfg.songOrder={mixA,mixB};
 check(parseSongOrder(songOrderText(mixCfg.songOrder),decoded)&&decoded==mixCfg.songOrder,"fractional F3 order persistence");
 check(!parseSongOrder("0:nan:4:-1:1:0",decoded),"reject nonfinite transpose");
 std::array<unsigned,3> fractional{},restored{};NativeResolutionObserver fineObserver;
 fineObserver.voice=[&](const NativeVoiceObservation& x){auto f=x.registers[0]|unsigned(x.registers[1])<<8;if(x.tick==0)fractional[x.op]=f;if(x.tick==12)restored[x.op]=f;};
 auto fine=resolveNativeArrangement(mixCfg,{&mixBank,&mixBank},{&mixSongs,&mixSongs},0,nullptr,&fineObserver);
 const double base=60.+0.25-0.15+0.51;
 for(int op=0;op<3;++op){check(fractional[op]==frequency(base+mixA.transpose+mixA.opTranspose[op],mixCfg),"fractional sum reaches SID frequency");check(restored[op]==frequency(base,mixCfg),"global/independent transpose return to base");}
 for(auto profile:{ExportProfile::fast,ExportProfile::compact}){auto pg=compileGeneralNative(fine,profile);check(pg.fits(),"fractional export fits");auto proof=verifyZeroPageFreeImage(fine,{pg.image,loadAddress,pg.init,pg.play,pg.bssBytes,pg.freePageStart,pg.freePageCount});check(proof.complete,"fractional export exact SID writes");}
 std::cout<<"F1/F2/F3 fractional transpose and independent global transpose verified\n";
 // F3 group moves, inclusive range, repeat, row mute/solo and legacy format.
 Config rangeCfg;rangeCfg.fixedPatternGrid=true;rangeCfg.dual=true;rangeCfg.setNativeStepFrames(6);
 auto rangeBank=initialBank();auto& rangeTable=rangeBank.at(0);rangeTable.length=1;
 rangeTable.cells(0,0)={{1,60},{2,1.},{2004,2},{3050,0}};
 TrackerSongBank rangeSongs;auto& rs=rangeSongs.at(0);rs.laneLengths={4,4,4};
 for(int op=0;op<3;++op)for(int row=0;row<4;++row){auto& e=rs.atStep(op,row);e.insert(1);e.values[1]=0;e.values[6]=1;e.insert(3);e.values[3]=row;}
 SongOrderEntry cut{0,2},full{0,1};cut.patternStart=1;cut.patternEnd=2;
 check(cut.moveGroup(orderStart,1)&&cut.fields()[0]==orderRepeat&&cut.fields()[1]==orderPattern&&cut.fields()[2]==orderStart&&cut.fields()[3]==orderEnd&&cut.fields()[4]==orderLength,"Pattern group moves atomically");
 cut.operatorMix.toggle(0,1,true);cut.operatorMix.toggle(1,2,false);
 check(cut.operatorMix.valid()&&cut.operatorMix.effective()==(5u|32u),"solo per chip and independent mute");
 check(songOrderText({SongOrderEntry{2,4}})=="2x4","plain legacy order retained");
 rangeCfg.songOrder={cut,full};
 check(parseSongOrder(songOrderText(rangeCfg.songOrder),decoded)&&decoded==rangeCfg.songOrder,"F3 range, mixer and layout persistence");
 auto bad=cut;bad.groups[0]=bad.groups[1];check(!parseSongOrder(songOrderText({bad}),decoded),"invalid group permutation rejected");
 std::vector<std::pair<unsigned,int>> cutNotes;std::array<std::array<unsigned,6>,2> controls{};
 NativeResolutionObserver rangeObs;rangeObs.voice=[&](const NativeVoiceObservation& x){
  if(x.op==0&&x.chip==0&&x.retrigger)cutNotes.emplace_back(x.tick,x.note);
  if(x.tick==0||x.tick==24)controls[x.tick==0?0:1][x.chip*3+x.op]=x.registers[4];
 };
 auto cropped=resolveNativeArrangement(rangeCfg,{&rangeBank,&rangeBank},{&rangeSongs,&rangeSongs},0,nullptr,&rangeObs);
 check(cutNotes==std::vector<std::pair<unsigned,int>>{{0,61},{6,62},{12,61},{18,62},{24,60},{30,61},{36,62},{42,63}},"inclusive range, repeated on deterministic clock");
 check(cropped.orderFrames.size()==2&&cropped.orderFrames[1]-cropped.orderFrames[0]==24.,"F3 cropped transport");
 for(unsigned op=0;op<6;++op){check(bool(controls[0][op]&0xf0)==!(cut.operatorMix.effective()&(1u<<op)),"saved mix waveform");check(controls[1][op]&0xf0,"restore unmuted waveform");}
 for(auto profile:{ExportProfile::fast,ExportProfile::compact}){auto pg=compileGeneralNative(cropped,profile);check(pg.fits(),"F3 crop and mute fits");auto proof=verifyZeroPageFreeImage(cropped,{pg.image,loadAddress,pg.init,pg.play,pg.bssBytes,pg.freePageStart,pg.freePageCount});check(proof.complete,"F3 crop and mute exact SID writes");}
 // Curve moved between cutoff and master: only the following master fades.
 mixA.curve=100;mixA.repeat=2;mixB.masterVolume=0;mixB.cutoffOffset=200;mixA.cutoffOffset=0;
 check(mixA.moveGroup(orderCurve,1),"move Curve after cutoff");mixCfg.songOrder={mixA,mixB};filter.clear();
 (void)resolveNativeArrangement(mixCfg,{&mixBank,&mixBank},{&mixSongs,&mixSongs},0,nullptr,&mixObserver);
 check(cutoffAt(0)==cutoffAt(12)&&cutoffAt(24)-cutoffAt(0)==200&&(filter[12][3]&15)==8,"Curve applies only to following fields");
 std::cout<<"F3 cropped repeated range, movable group, dual SID mute/solo and ordered curve verified\n";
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
