// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/TrackerC64Song.h"
#include "../Source/TrackerC64NativeCompiler.h"
#include "CompilerLabProjectInput.h"
#include <iostream>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static TrackerSongStep& trigger(TrackerSong& s,int lane,int row,int id,int len,double speed=1.){
 auto& e=s.atStep(lane,row);check(e.insert(1),"insert Table");e.values[1]=id;e.values[6]=len;
 if(speed!=1.){e.insert(2);e.values[2]=speed;}return e;
}
static void verifyPhrase(const NativeResolvedInput& in){
 auto plan=nativePhrase::plan(in);auto p=nativePhrase::emit(in,plan);
 auto v=verifyZeroPageFreeImage(in,{p.image,loadAddress,p.init,p.play,p.bssBytes,p.freePageStart,p.freePageCount});
 if(!v.complete)throw std::runtime_error("Phrase verifier: "+v.error);
 check(v.zeroPageReads==0&&v.zeroPageWrites==0&&p.bssBytes==9,"Phrase memory contract");
 check(v.activeFrameCycles.size()==in.playCalls(),"Phrase frame count");
 check(p.sidFileSize()==p.sid().size()&&p.prg().size()==p.image.size()+2,"SID/PRG container bytes");
 check(p.monitor.frameCycles.size()==in.playCalls(),"Phrase host transport count");
}
int main(int argc,char** argv){try{
 for(bool ntsc:{false,true}){
  Config c;c.ntsc=ntsc;c.setNativeStepFrames(6);c.fixedPatternGrid=true;
  auto bank=initialBank();auto& kick=bank.at(0);kick.length=4;
  for(int n=0;n<4;++n)kick.cells(n,0)={{1,double(60+n)},{2,1.},{2004,2},{3050,0}};
  auto& other=bank.at(1);other.length=1;other.cells(0,0)={{1,72},{2,1.},{2004,2},{3050,0}};
  for(double speed:{1.,2.,3.,4.,6.}){
   TrackerSong s;s.laneLengths={16,16,16};
   for(int row=0;row<16;++row)trigger(s,0,row,0,4,speed);
   // A slow table on operator 2 cannot affect the first operator's clock.
   trigger(s,1,0,0,4,1.);trigger(s,1,8,1,1);
   // Different repeat speed is a Table speed, not the F2 lane clock.
   s.laneSpeeds[1]={2.};
   TrackerSongBank songs;songs.at(0)=s;
   std::vector<unsigned> restarts;
   NativeResolutionObserver observer;observer.voice=[&](const NativeVoiceObservation& o){
    if(o.chip==0&&o.op==0&&o.patternStep==0&&o.retrigger)restarts.push_back(o.tick);
   };
   auto in=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0,nullptr,&observer);
   check(in.rowFrames[0].size()==16&&in.rowFrames[1].size()==16,"16 step row count");
   for(unsigned i=0;i<16;++i){
    check(in.rowFrames[0][i]==in.rowFrames[0][0]+i*6&&in.rowFrames[1][i]==in.rowFrames[0][i],"deterministic shared grid");
    check(std::find(restarts.begin(),restarts.end(),i*6)!=restarts.end(),"every trigger starts on its step");
   }
   check(in.frames.size()>=97,"complete musical grid");
   unsigned pos=0,lo=0,hi=0;
   for(const auto& frame:in.frames){for(auto w:frame){if(w.reg==0)lo=w.value;if(w.reg==1)hi=w.value;}
    if(pos<96&&pos%6==0)check((lo|(hi<<8))==frequency(60,c),"retrigger wins over old table event");++pos;}
   if(speed==4.)verifyPhrase(in);
  }
  // Empty cells continue the table; a later Table overrides rather than
  // queuing it. All F2 cell timestamps remain on integer video frames.
  TrackerSong s;s.laneLengths={8,8,8};trigger(s,0,0,0,4);trigger(s,0,2,1,1);
  auto playable=compileTrackerSong(s,0,bank);
  auto lane=timeline(playable,0,6.,&s,nullptr,c.bpm,48.);
  check(lane.events.size()==3&&lane.events[0].at==0&&lane.events[1].at==6&&lane.events[2].at==12,"empty continuation and interruption");
  check(lane.events[2].clip->patternId==1&&lane.end==48.,"replacement and end");
  // A fragment does not grow the F2 grid; preserve original fragment rate
  // and stop at the next trigger. Legacy remains serial.
  NativeFragmentVoice frag;frag.sourceClock=c.clock();frag.frames.resize(18);NativeFragmentBank fragments{{0,frag}};
  TrackerSong fs;fs.laneLengths={4,4,4};auto& e=fs.atStep(0,0);e.insert(24);e.values[24]=0;trigger(fs,0,1,1,1);
  auto fp=compileTrackerSong(fs,0,bank);auto ft=timeline(fp,0,6.,&fs,&fragments,c.bpm,24.);
  check(ft.fragments.size()==1&&ft.fragments[0].duration==6.&&ft.events.front().at==6.,"fixed fragment replacement");
  check(timeline(fp,0,6.,&fs,&fragments,c.bpm).events.front().at==18.,"legacy fragment still serial");
  c.fixedPatternGrid=false;TrackerSong old;old.laneLengths={2,2,2};trigger(old,0,0,0,4);trigger(old,0,1,1,1);
  auto original=compileSong(c,bank,{&old,&old});check(original.rowFrames[0][1]-original.rowFrames[0][0]==24.,"legacy timing retained");
  c.fixedPatternGrid=true;auto fixed=compileSong(c,bank,{&old,&old});check(fixed.rowFrames[0][1]-fixed.rowFrames[0][0]==6.,"new fixed timing");
 }
 // Independent 6510 checks: dual/SID2 registers, ordered repeated gate
 // writes, empty runs, large wait spans, finite/loop sequences, 256 repeats.
 for(bool dual:{false,true})for(bool loop:{false,true}){
  NativeResolvedInput in;in.config.dual=dual;in.config.ntsc=dual;
  for(unsigned i=0;i<290;++i){Frame f;if(i%9==0){f={{4,0x40},{0,uint8_t(i)},{1,24},{4,0x41},{5,0xa2},{4,0x40}};if(dual)f.insert(f.end(),{{32,uint8_t(i)},{36,0x40},{36,0x41}});}in.frames.push_back(f);}
  in.sections={{270,2},{290,4}};in.loopSection=loop?1:-1;verifyPhrase(in);
 }
 {NativeResolvedInput in;in.frames={Frame{{0,17},{4,0x41}},Frame{{4,0x40}},Frame{}};in.sections={{3,256}};verifyPhrase(in);}
 // Repeat an exactly identical phrase with a counter in the 6510.
 {NativeResolvedInput in;std::vector<Frame> body={{ {4,0x40},{0,10},{4,0x41} },{},{{4,0x40}},{},{},{}};
  for(unsigned i=0;i<100;++i)in.frames.insert(in.frames.end(),body.begin(),body.end());
  auto plan=nativePhrase::plan(in);bool repeat=false;for(auto& order:plan.orders)for(auto x:order)repeat|=x.repeat>1;check(repeat,"shared block repeat counter selected");
  auto out=nativePhrase::emit(in,plan);check(out.sidFileSize()<800,"100 identical phrases stored once");verifyPhrase(in);
 }
 // Manual dictionary vectors force the mixed-template decoder and shared
 // physical byte suffixes, including a constant with bit 7 set, repeated
 // writes to the same Gate, variable bytes, and dual-SID register 56.
 {using namespace nativePhrase;
  NativeResolvedInput in;in.config.dual=true;in.config.ntsc=true;
  const Frame first={{4,0x80},{0,0xfe},{4,0x81},{56,0x88}};
  const Frame second={{4,0x80},{0,0x7f},{4,0x81},{56,0x01}};
  const Frame full={{32,1},{33,0x81},{36,0x21}};
  in.frames={first,second,full,{},second,full,{}};
  in.sections={{4,2},{7,3}};in.loopSection=1;
  Plan p;p.sections=in.sections;p.loop=1;
  p.packets={{uint8_t(128|4),uint8_t(128|4),0x80,0,uint8_t(128|4),0x81,56},{3,32,1,33,0x81,36,0x21}};
  p.blocks={{128,0xfe,0x88,128,0x7f,0x01,129,64,127},{128,0x7f,0x01,129,64,127}};
  p.orders={{{0,1}},{{1,1}}};
  check(p.mixedPackets()&&packetArgs(p.packets[0])==2,"mixed descriptor operands");
  auto packed=packRecords(p.blocks);check(packed.data.size()==p.blocks[0].size()&&packed.offset[1]==3,"shared physical suffix");
  auto out=emit(in,p);auto v=verifyZeroPageFreeImage(in,{out.image,loadAddress,out.init,out.play,out.bssBytes,out.freePageStart,out.freePageCount});
  if(!v.complete)throw std::runtime_error("mixed template: "+v.error+" at "+std::to_string(v.firstBadAddress));check(v.zeroPageReads==0&&v.zeroPageWrites==0,"mixed template/aliased block actual 6510");
  // Force a one-use mixed descriptor to be more expensive than literal.
  NativeResolvedInput one;one.config.dual=true;one.frames={first};
  Plan tiny;tiny.sections={{1,1}};tiny.packets={p.packets[0]};tiny.blocks={{128,0xfe,0x88,127}};tiny.orders={{{0,1}}};
  trimPackets(tiny);check(tiny.packets.empty()&&tiny.blocks[0]==Bytes({4,4,0x80,0,0xfe,4,0x81,56,0x88,127}),"mixed descriptor expands to exact literal");
  auto oneOut=emit(one,tiny);auto oneV=verifyZeroPageFreeImage(one,{oneOut.image,loadAddress,oneOut.init,oneOut.play,oneOut.bssBytes,oneOut.freePageStart,oneOut.freePageCount});
  check(oneV.complete,"one-use mixed trim");
  trimPackets(p);auto trimmed=emit(in,p);
  auto v2=verifyZeroPageFreeImage(in,{trimmed.image,loadAddress,trimmed.init,trimmed.play,trimmed.bssBytes,trimmed.freePageStart,trimmed.freePageCount});
  check(v2.complete,"trimmed mixed descriptors preserve ordered register/value");
  std::cout<<"Mixed template, shared suffix, dual SID, loop and trim passed\n";
 }
 // Max representable full packet (126 writes, 252 bytes in Y), short
 // waits near the threshold and long waits crossing a memory page.
 {using namespace nativePhrase;
  NativeResolvedInput in;Frame longFrame;for(unsigned i=0;i<126;++i)longFrame.push_back({uint8_t(i%25),uint8_t(i*7)});
  in.frames.push_back(longFrame);in.frames.resize(260);in.frames.push_back(longFrame);
  Plan p;p.shortWaitBase=127;p.sections={{261,1}};Bytes packet{126};for(auto w:longFrame){packet.push_back(w.reg);packet.push_back(w.value);}p.packets={packet};
  p.blocks={{128,0,255,0,4,128,127}};p.orders={{{0,1}}};
  auto out=emit(in,p);auto v=verifyZeroPageFreeImage(in,{out.image,loadAddress,out.init,out.play,out.bssBytes,out.freePageStart,out.freePageCount});
  check(v.complete&&v.zeroPageReads==0&&v.zeroPageWrites==0,"126-write packet and long waits");
 }
 // The Song is a true order list: nonconsecutive references to the same
 // F2 Pattern can have different repeats and a loop to an order position.
 {Config c;c.fixedPatternGrid=true;c.setNativeStepFrames(6);
  check(parseSongOrder("0x2, 1, 0x3",c.songOrder)&&songOrderText(c.songOrder)=="0x2, 1, 0x3","order parser roundtrip");
  auto save=c.songOrder;check(!parseSongOrder("1x0",c.songOrder)&&c.songOrder==save,"invalid order atomic");
  check(!parseSongOrder("0,",c.songOrder)&&!parseSongOrder("100",c.songOrder),"invalid order rejected");
  auto bank=initialBank();bank.at(0).length=1;bank.at(0).cells(0,0)={{1,60},{2,1.},{2004,2},{3050,0}};
  TrackerSongBank songs;for(int slot:{0,1}){auto& s=songs.at(slot);s.laneLengths={4,4,4};trigger(s,0,0,0,1);}
  auto plan=planArrangement(c,songs,1);check(plan.songs==std::vector<int>({0,1,0})&&plan.repeats==std::vector<unsigned>({2,1,3}),"independent order and counts");
  c.songOrderLoop=1;
  auto in=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},1);
  check(in.loopSection>=0&&in.playCalls()==144,"explicit order musical duration, no inserted steps");
  verifyPhrase(in);
  c.songOrder={{1,1}};c.songOrderLoop=-1;
  auto single=resolveNativeArrangement(c,{&bank,&bank},{&songs,&songs},0);
  check(single.sourceSpans.front().songSlot==1,"explicit single order honors selected Pattern");
 }
 // Optional private project: never bundle personal benchmark sources or SID.
 if(argc>1){auto p=compilerlab::loadProject(argv[1]);compilerlab::checkFragments(p);
  for(bool fixed:{false,true}){p.cfg.fixedPatternGrid=fixed;
   auto in=resolveNativeArrangement(p.cfg,{&p.patterns[0],&p.patterns[1]},{&p.songs[0],&p.songs[1]},p.start);
   auto out=compileGeneralNative(in,ExportProfile::fast);check(out.nativePhraseKernel,"private benchmark uses verified phrases");
   auto v=verifyZeroPageFreeImage(in,{out.image,loadAddress,out.init,out.play,out.bssBytes,out.freePageStart,out.freePageCount});
   check(v.complete&&v.zeroPageReads==0&&v.zeroPageWrites==0,"private benchmark verifier");
   std::cout<<(fixed?"Fixed":"Legacy timing")<<": SID "<<out.sidFileSize()<<" bytes, frames "<<in.playCalls()<<", writes "<<v.writes<<", mean "<<v.meanCycles<<", peak "<<v.peakCycles<<", BSS "<<out.bssBytes<<"\n";
  }
 }
 std::cout<<"Fixed F2 grid, retriggers, blank continuation, interruption, legacy timing and zero-page-free phrase execution passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
