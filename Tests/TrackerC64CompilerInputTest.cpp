// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerC64Song.h"
#if defined(TEST_GENERAL_NATIVE)
#include "TrackerC64NativeCompiler.h"
#endif
#include "CompilerLabProjectInput.h" // standalone Lab reader, test-only (never in plugin)
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <set>
using namespace biscot;
using namespace biscot::c64tracker;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
static bool same(const Frame& a,const Frame& b){
 return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](Write x,Write y){return x.reg==y.reg&&x.value==y.value;});
}
static uint64_t hash(const std::vector<uint8_t>& v){uint64_t h=14695981039346656037ull;for(auto b:v)h=(h^b)*1099511628211ull;return h;}
static void run(const std::string& tag,Config cfg,const std::array<TrackerPatternBank,2>& patterns,const std::array<TrackerSongBank,2>& songs,int start,const NativeFragmentBank* fragments=nullptr){
 const std::array<const TrackerPatternBank*,2> banks{&patterns[0],&patterns[1]};
 const std::array<const TrackerSongBank*,2> songBanks{&songs[0],&songs[1]};
 // Exact production quick backend, including source arrangement semantics.
 auto old=compileArrangement(cfg,banks,songBanks,start,fragments);
 check(old.fits(),"Legacy reference must fit");
 const auto sid=old.sid(),prg=old.prg();
 if(const char* root=std::getenv("BISCOT_TEST_OUTPUT_DIR")){
  std::filesystem::path dir(root);std::filesystem::create_directories(dir);
  const auto save=[&](const std::string& ext,const std::vector<uint8_t>& data){
   std::ofstream out(dir/(tag+ext),std::ios::binary);
   check(bool(out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()))),"test byte comparison file");
  };save(".sid",sid);save(".prg",prg);
 }
 size_t writes=0;for(size_t i=0;i<old.monitor.frameCycles.size();++i)writes+=old.writesAt(i).size();
 std::cout<<tag<<": "<<old.monitor.frameCycles.size()<<" frames, "<<writes<<" ordered writes, "<<sid.size()<<" SID bytes, SID FNV64 "<<std::hex<<hash(sid)<<", PRG FNV64 "<<hash(prg)<<std::dec<<"\n";
#ifndef BASELINE
 size_t voices=0,lfos=0,filters=0,frag=0,notes=0;
 std::set<int> slots;std::set<unsigned> chips;
 NativeResolutionObserver observer;
 observer.voice=[&](const NativeVoiceObservation& o){
  ++voices;slots.insert(o.songSlot);chips.insert(o.chip);
  check(o.op<3&&o.chip<(cfg.dual?2u:1u)&&o.params.size()==trackerSynthSlots,"voice view");
  check(bool(o.registers[4]&1)==o.gate,"resolved voice Gate");
  if(o.fragment){++frag;check(o.note==-1,"fragment must not be inferred to be note");}
  else if(o.note>=0)++notes;
 };
 observer.lfo=[&](const NativeLfoObservation& o){++lfos;check(o.owner<3&&o.cutoffOwner<3&&o.lfo<3&&o.ownerParams.size()==trackerSynthSlots&&std::isfinite(o.phase),"LFO view");};
 observer.filter=[&](const NativeFilterObservation& o){++filters;check(o.owner<3&&o.ownerParams.size()==trackerSynthSlots,"filter view");};
 auto input=resolveNativeArrangement(cfg,banks,songBanks,start,fragments,&observer);
 check(voices==lfos&&voices==3*filters&&voices>0,"source callback coverage");
 check(chips.size()==(cfg.dual?2u:1u)&&slots.count(start),"source provenance");
 if(fragments)check(frag>0,"fragment callback");
 else check(notes>0,"note callback");
 check(input.playCalls()==old.monitor.frameCycles.size(),"duration");
 unsigned next=0;
 for(const auto& span:input.sourceSpans){check(span.begin==next&&span.end>span.begin&&slots.count(span.songSlot),"source span mapping");next=span.end;}
 check(next==input.frames.size(),"source spans cover all stored frames");
 if(!input.sections.empty())check(input.sourceSpans.size()==input.sections.size(),"source span per descriptor");
 size_t frame=0;input.eachPlayFrame([&](const Frame& f){check(same(f,old.writesAt(frame++)),"ordered writes differ");});
 check(frame==input.playCalls(),"expanded duration");
 auto rebuilt=compileResolvedLegacy(input);
 check(rebuilt.sid()==sid&&rebuilt.prg()==prg,"resolved Legacy byte identity");
 check(rebuilt.monitor.frameCycles==old.monitor.frameCycles&&rebuilt.loopFrame==old.loopFrame&&rebuilt.config.loop==old.config.loop,"loop and cycle estimate");
 check(rebuilt.rowFrames==old.rowFrames&&rebuilt.patternFrames==old.patternFrames&&rebuilt.previewReleaseSeconds==old.previewReleaseSeconds,"transport metadata");
 check(!input.music.notes.empty()||fragments,"musical hints");
 auto noObserver=resolveNativeArrangement(cfg,banks,songBanks,start,fragments);
 check(noObserver.playCalls()==input.playCalls(),"observer independent");
 size_t i=0;noObserver.eachPlayFrame([&](const Frame& f){check(same(f,old.writesAt(i++)),"observer changed writes");});
 std::cout<<"  resolved: "<<input.frames.size()<<" stored frames, "<<input.sections.size()<<" descriptors, "<<voices<<" voice observations, "<<frag<<" fragment observations; byte-identical Legacy\n";
#if defined(TEST_GENERAL_NATIVE)
 for(auto profile:{ExportProfile::fast,ExportProfile::compact}){
  auto native=compileGeneralNative(noObserver,profile);
  check(native.fits()&&native.profile==profile&&native.zeroPageBytes==0,"native memory/CPU contract");
  auto ns=native.sid();check(std::equal(ns.end()-8,ns.end(),sid.end()-8),"native duration metadata");
  check(native.loopFrame==old.loopFrame&&native.monitor.frameCycles.size()==old.monitor.frameCycles.size(),"native arrangement");
  if(profile==ExportProfile::compact)check(native.changedWriteTiming==0,"Compact timing");
  std::cout<<"  "<<exportProfileName(profile)<<": "<<ns.size()<<" SID bytes, "<<native.monitor.used<<" RAM, "<<native.monitor.nominalMeanCycles<<" mean cycles, "<<native.monitor.nominalPeakCycles<<" peak cycles\n";
 }
#endif
#endif
}
int main(int argc,char** argv){try{
 std::array<TrackerPatternBank,2> p{initialBank(),initialBank()};
 std::array<TrackerSongBank,2> s;
 for(unsigned c=0;c<2;++c){
  auto& pat=p[c].at(0);pat.length=4;
  pat.cells(0,0)={{1,double(60+c*7)},{2,1},{2004,2},{2008,1},{2009,4},{2010,12},{2011,3},{3050,2},{3051,2}};
  pat.cells(1,0)={{1,double(64+c*7)},{2,.7}};pat.cells(2,0)={{1,double(67+c*7)}};pat.cells(3,0)={{6,1}};
  TrackerSong song;song.laneLengths={1,1,1};auto& e=song.atStep(0,0);e.insert(1);e.values[1]=0;e.values[6]=4;
  s[c].at(0)=song;s[c].at(1)=song;s[c].at(2)=song;
 }
 for(bool dual:{false,true})for(bool ntsc:{false,true}){
  Config c;c.dual=dual;c.ntsc=ntsc;c.model8580=false;c.second8580=true;
  const std::string tag=std::string(dual?"Dual ":"Single ")+(ntsc?"NTSC":"PAL");
  run(tag+" finite HR",c,p,s,0);
  auto chain=s;for(auto& b:chain){b.at(0).songRepeat=3;b.at(0).songEnd=2;b.at(2).songRepeat=2;b.at(2).songEnd=1;b.at(1).songEnd=2;}
  run(tag+" non-linear loop",c,p,chain,0);
  for(auto& b:chain)b.at(1).songEnd=-1;
  run(tag+" linked finite",c,p,chain,0);
  auto withFragment=s;NativeFragmentBank fragments;NativeFragmentVoice v;v.frames.resize(18);v.sourceClock=c.clock();v.sourceFrames=18;
  for(unsigned i=0;i<v.frames.size();++i){auto& f=v.frames[i];f[0]=uint8_t(i*3);f[1]=0x20;f[3]=8;f[4]=i<14?0x41:0x40;f[5]=0x12;f[6]=0xa3;f[21]=1;f[22]=64;f[23]=0x91;f[24]=0x1f;}
  fragments.emplace(0,v);
  auto& entry=withFragment[0].at(0).atStep(0,0);entry=TrackerSongStep{};entry.insert(24);entry.values[24]=0;
  run(tag+" fragment",c,p,withFragment,0,&fragments);
  // Continued modulation after Gate-off: real tracker controls from the
  // production regression, with two independently resolved chip banks.
  std::array<TrackerPatternBank,2> releases{initialBank(),initialBank()};
  std::array<TrackerSongBank,2> rs;
  for(unsigned chip=0;chip<2;++chip){
   auto& pat=releases[chip].at(0);pat.length=1;
   pat.cells(0,0)={{1,double(60+chip*4)},{2,.5},{2004,4},{2007,2048},{2008,0},{2009,0},{2010,15},{2011,10},
    {2014,5},{2015,.15},{2016,1},{2017,.5},{2018,0},{2019,0},{2020,1},{2021,1}};
   pat.cells(0,1)={{1108,1024},{1117,200},{1118,0},{1119,0},{1120,1},{1121,1},{1114,1},{1115,1},{1116,1}};
   pat.cells(0,2)={{1123,4},{1124,0},{1132,.25},{1133,2},{1136,.4},{1146,3},{1156,1},{1159,.1},{1169,2},{1178,.1},{1182,.1}};
   auto& song=rs[chip].at(0);song.laneLengths={4,1,1};song.songRepeat=2;
   auto& e=song.atStep(2,0);e.insert(1);e.values[1]=0;e.values[6]=1;
   auto& f=song.atStep(0,0);f.insert(10);f.values[10]=3;f.insert(11);f.values[11]=4;
  }
  run(tag+" modulated release",c,releases,rs,0);
  auto automP=p;std::array<TrackerSongBank,2> automS;
  for(unsigned chip=0;chip<2;++chip){
   auto& pat=automP[chip].at(0);pat.length=8;pat.steps.clear();
   pat.cells(0,0)={{1,60},{2,1},{2004,3},{2007,1024},{2011,5}};
   pat.cells(1,0)={{3,1}};pat.cells(2,0)={{2007,500}};
   auto& song=automS[chip].at(0);song.laneLengths={5,5,1};
   auto cell=[](TrackerSongStep& row,int id,double val){if(!row.contains(id))check(row.insert(id),"insert automation");row.values[id]=val;};
   auto& a=song.atStep(0,0);cell(a,1,0);a.values[6]=8;
   cell(a,songCellOffset+4,100);cell(a,3,0);cell(a,songCellOffset+2007,1200);
   auto& z=song.atStep(0,4);cell(z,3,12);cell(z,songCellOffset+2007,3200);
   auto& f=song.atStep(1,0);cell(f,10,2);cell(f,11,1);cell(f,songCellOffset+4,100);cell(f,songCellOffset+1108,200);
   cell(song.atStep(1,4),songCellOffset+1108,1800);
  }
  run(tag+" Song automation",c,automP,automS,0);
 }
 if(argc==3){
  auto port=compilerlab::loadProject(argv[1]);compilerlab::checkFragments(port);
  port.songs[0].at(port.start).songRepeat=4;
  run("Portamentio 4 repeats",port.cfg,port.patterns,port.songs,port.start);
  auto bass=compilerlab::loadProject(argv[2]);compilerlab::checkFragments(bass);
  run("Bassoloso2",bass.cfg,bass.patterns,bass.songs,bass.start);
 }
 return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}}
