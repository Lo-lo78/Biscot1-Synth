// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include <unordered_map>
#include <limits>
#include "SidV5Metadata.h"
namespace biscot::c64tracker {
// Conservative contiguous RAM below BASIC ROM; screen, stack, KERNAL/PSID
// driver and I/O are not counted as usable music RAM. Same image for SID/PRG.
inline constexpr unsigned loadAddress=0x0801, endAddress=0xa000;
inline constexpr unsigned ramTotal=endAddress-loadAddress;
inline constexpr unsigned maxSongFrames=65534;
inline constexpr unsigned maxArrangementFrames=4000000; // host cursor/monitor safety limit, not C64 RAM
struct Section {unsigned end=0,repeats=1;};
struct Config {
 bool dual=false,ntsc=false,model8580=true,second8580=true,loop=false;
 double bpm=120.;
 std::string title,author,released;
 double clock()const noexcept{return ntsc?1022727.:985248.;}
 unsigned cyclesPerFrame()const noexcept{return ntsc?17095u:19656u;}
 double frameRate()const noexcept{return clock()/cyclesPerFrame();}
};
// Nominal full-scale hardware Release durations at 1 MHz.
inline constexpr std::array<double,16> releaseTimes{.006,.024,.048,.072,.114,.168,.204,.240,.300,.750,1.5,2.4,3.,9.,15.,24.};
struct Write {uint8_t reg=0,value=0;}; // chip two registers are 32..56 ($d420..$d438)
using Frame=std::vector<Write>;
struct Monitor {
 unsigned used=0,total=ramTotal,peakCycles=0;
 std::vector<unsigned> frameCycles;
 unsigned free()const noexcept{return used<total?total-used:0;}
 double ramPercent()const noexcept{return 100.*used/total;}
 double cpuPercent(unsigned frame,const Config& cfg)const noexcept{return frame<frameCycles.size()?100.*frameCycles[frame]/cfg.cyclesPerFrame():0.;}
 double cpuPeak(const Config& cfg)const noexcept{return 100.*peakCycles/cfg.cyclesPerFrame();}
 bool ramWarning()const noexcept{return ramPercent()>=95.;}
 bool cpuWarning(const Config& cfg)const noexcept{return cpuPeak(cfg)>=95.;}
};
struct Program {
 Config config;
 Monitor monitor;
 std::vector<uint8_t> image;
 std::vector<unsigned> recordAddresses;
 std::array<std::vector<double>,6> rowFrames,patternFrames; // host-only Song/Pattern cursor timestamps
 uint16_t init=0,play=0,data=0,tickAddress=0;
 unsigned loopFrame=0;
 bool arranged=false; // logical frame of the loop target, host only
 double previewReleaseSeconds=.02; // host-only; does not change the SID image
 bool fits()const noexcept{return monitor.used<=monitor.total && monitor.peakCycles<config.cyclesPerFrame();}
 std::vector<uint8_t> prg()const {
  if(!fits())throw std::runtime_error("C64 RAM or CPU budget exceeded");
  std::vector<uint8_t> out{uint8_t(loadAddress&255),uint8_t(loadAddress>>8)};
  out.insert(out.end(),image.begin(),image.end());return out;
 }
 std::vector<uint8_t> sid()const {
  if(!fits())throw std::runtime_error("C64 RAM or CPU budget exceeded");
  std::vector<uint8_t> out(0x7c,0);out[0]='P';out[1]='S';out[2]='I';out[3]='D';
  auto be=[&](size_t i,unsigned v){out[i]=uint8_t(v>>8);out[i+1]=uint8_t(v);};
  be(4,config.dual?3:2);be(6,0x7c);be(8,loadAddress);be(10,init);be(12,play);be(14,1);be(16,1);
  auto field=[&](size_t i,const std::string& s){for(size_t n=0;n<std::min<size_t>(32,s.size());++n){const auto c=static_cast<unsigned char>(s[n]);out[i+n]=(c>=32&&c<=126)?c:'?';}};
  field(22,config.title);field(54,config.author);field(86,config.released);
  unsigned flags=(config.ntsc?2u:1u)<<2;flags|=(config.model8580?2u:1u)<<4;
  if(config.dual){flags|=(config.second8580?2u:1u)<<6;out[0x7a]=0x42;}
  be(0x76,flags);out.insert(out.end(),image.begin(),image.end());
  // The host may refine previewReleaseSeconds after compile(). Write duration
  // at export time, not while packing the musical records. Zero means loop.
  const auto ms=config.loop?0u:std::uint32_t(std::ceil(1000.*(monitor.frameCycles.size()/config.frameRate()+previewReleaseSeconds)));
  auto at=out.size()-8;for(unsigned i=0;i<4;++i){out[at+i]=uint8_t(ms>>(8*i));out[at+4+i]=uint8_t((~ms)>>(8*i));}return out;
 }
};
// Intern ordered register records, then reuse contiguous sequences of them.
// A descriptor contains a record address, frame count and repeat count. It
// is independent of the musical state: only byte-identical writes are shared.
struct PackedFrames {
 struct Block {unsigned first,count,repeats;};
 std::vector<unsigned> pool,logical;
 std::vector<Block> blocks;
 std::vector<unsigned> sectionBlocks;
};
inline PackedFrames packFrames(const std::vector<Frame>& frames,const std::vector<Section>& sections={}){
 PackedFrames out;
 std::unordered_map<std::string,unsigned> ids;
 std::vector<unsigned> keys;keys.reserve(frames.size());
 for(const auto& frame:frames){std::string key;for(auto w:frame){key+=char(w.reg);key+=char(w.value);}auto [it,inserted]=ids.emplace(std::move(key),unsigned(ids.size()));keys.push_back(it->second);}
 std::vector<std::vector<unsigned>> positions(ids.size());
 size_t end=keys.size(),section=0; if(!sections.empty())end=sections.front().end;
 out.sectionBlocks.push_back(0);
 auto match=[&](size_t at){unsigned best=0,n=0;const auto& pos=positions[keys[at]];
  auto tryAt=[&](unsigned p){unsigned k=0;while(k<255&&at+k<end&&p+k<out.pool.size()&&keys[out.pool[p+k]]==keys[at+k])++k;if(k>n){best=p;n=k;}};
  if(!pos.empty()){tryAt(pos.front());for(size_t i=pos.size();i>0&&i+32>pos.size()&&n<255;--i)tryAt(pos[i-1]);}
  return std::pair{best,n};};
 auto bytes=[&](size_t at,unsigned n){size_t sum=0;for(unsigned i=0;i<n;++i)sum+=1+2*frames[at+i].size();return sum;};
 auto run=[&](size_t at,unsigned n){unsigned reps=1;while(reps<255&&at+size_t(reps+1)*n<=end&&std::equal(keys.begin()+at,keys.begin()+at+n,keys.begin()+at+size_t(reps)*n))++reps;return reps;};
 for(size_t at=0;at<frames.size();){if(at==end&&!sections.empty()){end=sections.at(++section).end;out.sectionBlocks.push_back(unsigned(out.blocks.size()));}auto [first,n]=match(at);unsigned reps=n?run(at,n):1;
  const unsigned singleRun=run(at,1);
  // Detect complete repeated phrases before splitting their silent ticks.
  unsigned motif=0,motifRepeats=1;size_t motifSavings=0;
  if(singleRun==1)for(unsigned period=1;period<=255&&at+2*period<=end;++period){
   if(keys[at]!=keys[at+period])continue;const unsigned times=run(at,period);
   if(times<2)continue;const auto savings=bytes(at,period)*(times-1);
   if(savings>motifSavings){motifSavings=savings;motif=period;motifRepeats=times;}
  }
  if(motif&&motifSavings>4&&motif*motifRepeats>n*reps){
   first=unsigned(out.pool.size());n=motif;reps=motifRepeats;
   for(unsigned k=0;k<n;++k){positions[keys[at+k]].push_back(unsigned(out.pool.size()));out.pool.push_back(unsigned(at+k));}
  }
  // Long repeated empty records (and any other identical frame) need only
  // one record plus a descriptor, even on their first occurrence.
  else if(singleRun>1&&(n==0||singleRun>n*reps)){n=1;reps=singleRun;if(positions[keys[at]].empty()){first=unsigned(out.pool.size());positions[keys[at]].push_back(first);out.pool.push_back(unsigned(at));}else first=positions[keys[at]].front();}
  else if(!n||bytes(at,n)*reps<=4){first=unsigned(out.pool.size());n=0;reps=1;
   do{positions[keys[at+n]].push_back(unsigned(out.pool.size()));out.pool.push_back(unsigned(at+n));++n;
    if(at+n>=end||n==255)break;const auto m=match(at+n);if(run(at+n,1)>4||(m.second&&bytes(at+n,m.second)>4))break;
   }while(true);
   reps=run(at,n);
  }
  out.blocks.push_back({first,n,reps});for(unsigned r=0;r<reps;++r)for(unsigned i=0;i<n;++i)out.logical.push_back(first+i);at+=size_t(n)*reps;
 }
 return out;
}
// Native 6510 driver. The PSID and PRG share the same init/play routine.
// $fb/$fc record cursor, $fd pair count, $f7/$f8 descriptor cursor.
// The remaining state is private RAM in the emitted program, not zero page.
inline Program compile(const Config& cfg,const std::vector<Frame>& frames,const std::vector<Section>& sections={},int loopSection=-1){
 if(frames.empty()||frames.size()>(sections.empty()?maxSongFrames:maxArrangementFrames))throw std::invalid_argument("C64 Song frame capacity exceeded");
 for(const auto& frame:frames){if(frame.size()>126)throw std::invalid_argument("Too many writes in one C64 frame");for(auto w:frame)if(w.reg>=25&&(!cfg.dual||w.reg<32||w.reg>=57))throw std::invalid_argument("Invalid SID register");}
 if(!sections.empty()){
  unsigned prev=0;uint64_t total=0;for(auto sec:sections){if(sec.end<=prev||sec.end>frames.size()||sec.repeats<1||sec.repeats>256)throw std::invalid_argument("Invalid C64 section");total+=uint64_t(sec.end-prev)*sec.repeats;prev=sec.end;}
  if(prev!=frames.size()||loopSection>=int(sections.size())||total>maxArrangementFrames)throw std::invalid_argument("C64 arrangement exceeds host timeline capacity");
 }
 const auto packed=packFrames(frames,sections);
 Program p;p.config=cfg;p.arranged=!sections.empty();if(p.arranged)p.config.loop=loopSection>=0;auto& a=p.image;
 // SID's 16 hardware decay/release times (nominal at 1 MHz). Allow the
 // final gated note to release in an audition, even for long envelopes.
 std::array<uint8_t,64> final{};std::array<bool,6> sounded{};
 for(const auto& frame:frames)for(auto w:frame){final[w.reg]=w.value;const unsigned chip=w.reg/32,reg=w.reg%32;if(reg<21&&reg%7==4&&(w.value&0xf1)>0x10&&(w.value&1))sounded[chip*3+reg/7]=true;}
 for(unsigned i=0;i<(cfg.dual?6u:3u);++i){const unsigned o=(i/3)*32+(i%3)*7;if(sounded[i]&&(final[o+4]&0xf0)&&!(final[o+4]&1))p.previewReleaseSeconds=std::max(p.previewReleaseSeconds,releaseTimes[final[o+6]&15]*1000000./cfg.clock()+.05);}

 auto pc=[&](){return unsigned(loadAddress+a.size());};
 auto emit=[&](std::initializer_list<unsigned> v){for(auto x:v)a.push_back(uint8_t(x));};
 auto word=[&](unsigned v){emit({v&255,v>>8});};
 auto abs=[&](unsigned op,unsigned addr){emit({op});word(addr);};
 auto patchWord=[&](size_t pos,unsigned v){a[pos]=uint8_t(v);a[pos+1]=uint8_t(v>>8);};
 auto branch=[&](unsigned op,unsigned target){const int offset=int(target)-int(pc()+2);if(offset< -128||offset>127)throw std::logic_error("6510 branch range");emit({op,unsigned(offset)&255});};
 auto forward=[&](unsigned op){emit({op,0});return a.size()-1;};
 auto patchBranch=[&](size_t pos){const int offset=int(pc())-int(loadAddress+pos+1);if(offset< -128||offset>127)throw std::logic_error("6510 branch range");a[pos]=uint8_t(offset);};
 enum Var{blockLo,blockHi,blockCount,left,reps,tickLo,tickHi,sectionRepeat,varCount};
 std::array<std::vector<size_t>,varCount> fix;
 auto variable=[&](unsigned op,Var v){emit({op});fix[v].push_back(a.size());word(0);};
 emit({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 emit({0x78,0xa9,0x35,0x85,0x01,0xa9,0});emit({0x20});auto initPatch=a.size();word(0);
 abs(0xad,0xd011);emit({0x29,0xef});abs(0x8d,0xd011);
 auto wait=pc();abs(0xad,0xd011);branch(0x30,wait);abs(0xad,0xd012);branch(0xd0,wait);
 emit({0x20});auto playPatch=a.size();word(0);
 auto leave=pc();abs(0xad,0xd012);branch(0xf0,leave);abs(0x4c,wait);
 p.init=uint16_t(pc());patchWord(initPatch,p.init);
 emit({0xa9,0,0xa2,24});auto clear=pc();abs(0x9d,0xd400);if(cfg.dual)abs(0x9d,0xd420);emit({0xca});branch(0x10,clear);
 const auto reset=pc();emit({0xa9});auto dataLo=a.size();emit({0,0x85,0xf7,0xa9});auto dataHi=a.size();emit({0,0x85,0xf8,0xa9,0});
 for(auto v:{left,reps,tickLo,tickHi})variable(0x8d,v);if(!sections.empty())variable(0x8d,sectionRepeat);emit({0x60});
 p.play=uint16_t(pc());patchWord(playPatch,p.play);
 variable(0xad,left);size_t active=0,repeat=0;
 if(sections.empty())active=forward(0xd0);else{emit({0xf0,3,0x4c});active=a.size();word(0);}
 variable(0xad,reps);if(sections.empty())repeat=forward(0xd0);else{emit({0xf0,3,0x4c});repeat=a.size();word(0);}
 const auto newBlock=pc();emit({0xa0,2,0xb1,0xf7});auto nonEnd=forward(0xd0);
 if(sections.empty()){
  if(cfg.loop){abs(0x20,reset);abs(0x4c,newBlock);}else emit({0x60});
 }else{
  // Count zero: address zero = stop; repeat byte zero = jump;
  // otherwise repeat the preceding section N additional times.
  emit({0xa0,0,0xb1,0xf7,0xc8,0x11,0xf7});auto hasTarget=forward(0xd0);emit({0x60});patchBranch(hasTarget);
  emit({0xa0,3,0xb1,0xf7});auto jump=forward(0xf0);
  variable(0xad,sectionRepeat);auto counterReady=forward(0xd0);emit({0xb1,0xf7});variable(0x8d,sectionRepeat);auto firstRepeat=forward(0xd0);patchBranch(counterReady);
  variable(0xce,sectionRepeat);auto lastRepeat=forward(0xf0);patchBranch(firstRepeat);
  // The first visit loads N additional jumps (1..255); subsequent visits
  // decrement it and fall through at zero. No 8-bit overflow for 256 plays.
  patchBranch(jump);emit({0xa0,0,0xb1,0xf7,0xaa,0xc8,0xb1,0xf7,0x85,0xf8,0x86,0xf7});abs(0x4c,newBlock);
  patchBranch(lastRepeat);emit({0x18,0xa5,0xf7,0x69,4,0x85,0xf7,0x90,2,0xe6,0xf8});abs(0x4c,newBlock);
 }
 patchBranch(nonEnd);variable(0x8d,blockCount);emit({0xc8,0xb1,0xf7});variable(0x8d,reps);
 emit({0xa0,0,0xb1,0xf7});variable(0x8d,blockLo);emit({0xc8,0xb1,0xf7});variable(0x8d,blockHi);
 emit({0x18,0xa5,0xf7,0x69,4,0x85,0xf7,0x90,2,0xe6,0xf8});
 if(sections.empty())patchBranch(repeat);else patchWord(repeat,pc());variable(0xad,blockCount);variable(0x8d,left);variable(0xad,blockLo);emit({0x85,0xfb});variable(0xad,blockHi);emit({0x85,0xfc});
 if(sections.empty())patchBranch(active);else patchWord(active,pc());
 emit({0xa0,0,0xb1,0xfb,0x85,0xfd,0xc8,0xc9,0});auto empty=forward(0xf0);
 const auto loop=pc();emit({0xb1,0xfb,0xaa,0xc8,0xb1,0xfb});abs(0x9d,0xd400);emit({0xc8,0xc6,0xfd});branch(0xd0,loop);
 patchBranch(empty);emit({0x98,0x18,0x65,0xfb,0x85,0xfb,0x90,2,0xe6,0xfc});
 variable(0xce,left);auto more=forward(0xd0);variable(0xce,reps);patchBranch(more);
 variable(0xee,tickLo);auto noCarry=forward(0xd0);variable(0xee,tickHi);patchBranch(noCarry);emit({0x60});
 for(unsigned v=0;v<(sections.empty()?unsigned(sectionRepeat):unsigned(varCount));++v){if(v==tickLo)p.tickAddress=uint16_t(pc());for(auto pos:fix[v])patchWord(pos,pc());emit({0});}
 p.data=uint16_t(pc());a[dataLo]=uint8_t(p.data);a[dataHi]=uint8_t(p.data>>8);
 const size_t table=a.size();
 struct Entry{int block=-1,target=-1;unsigned repeat=0;};std::vector<Entry> entries;
 std::vector<unsigned> sectionEntries;
 if(sections.empty()){for(unsigned b=0;b<packed.blocks.size();++b)entries.push_back({int(b),-1,0});}
 else for(unsigned sec=0;sec<sections.size();++sec){sectionEntries.push_back(unsigned(entries.size()));const unsigned last=sec+1<sections.size()?packed.sectionBlocks[sec+1]:unsigned(packed.blocks.size());
  for(unsigned b=packed.sectionBlocks[sec];b<last;++b)entries.push_back({int(b),-1,0});
  if(sections[sec].repeats>1)entries.push_back({-1,int(sec),sections[sec].repeats-1});
 }
 if(!sections.empty()&&loopSection>=0)entries.push_back({-1,loopSection,0});
 a.resize(a.size()+entries.size()*4+4,0);
 std::vector<unsigned> addr;addr.reserve(packed.pool.size());
 for(auto index:packed.pool){addr.push_back(pc());const auto& f=frames[index];emit({unsigned(f.size())});for(auto w:f)emit({w.reg,w.value});}
 std::vector<unsigned> cyclesByFrame;std::vector<unsigned> addressesByFrame;
 size_t f=0;for(size_t e=0;e<entries.size();++e){const auto& entry=entries[e];const size_t off=table+4*e;
  if(entry.block<0){patchWord(off,loadAddress+table+4*sectionEntries.at(size_t(entry.target)));a[off+3]=uint8_t(entry.repeat);continue;}
  const auto& block=packed.blocks[size_t(entry.block)];patchWord(off,addr[block.first]);a[off+2]=uint8_t(block.count);a[off+3]=uint8_t(block.repeats);
  for(unsigned r=0;r<block.repeats;++r)for(unsigned k=0;k<block.count;++k,++f){const unsigned address=addr[block.first+k];addressesByFrame.push_back(address);const unsigned n=unsigned(frames[f].size()),base=address&255u;
   unsigned cycles=(k==0?(r==0?128u:48u):8u)+2+5+3+2+2+(n?2:3);
   for(unsigned i=0;i<n;++i){cycles+=5+2+2+5+5+2+5+(i+1<n?3:2);if(base+1+2*i>=256)++cycles;if(base+2+2*i>=256)++cycles;}
   cycles+=2+2+3+3+((base+1+2*n>=256)?7:3)+6+(k+1==block.count?8:3)+6+8+6;
   if(f==0&&cfg.loop)cycles+=48;
   if(!sections.empty())cycles+=8; // long dispatch branches
   cyclesByFrame.push_back(cycles);
  }
 }
 if(sections.empty()){p.recordAddresses=std::move(addressesByFrame);p.monitor.frameCycles=std::move(cyclesByFrame);}
 else {unsigned begin=0;for(unsigned i=0;i<sections.size();++i){const auto sec=sections[i];if(int(i)==loopSection)p.loopFrame=unsigned(p.monitor.frameCycles.size());
  for(unsigned r=0;r<sec.repeats;++r)for(unsigned k=begin;k<sec.end;++k){p.recordAddresses.push_back(addressesByFrame[k]);p.monitor.frameCycles.push_back(cyclesByFrame[k]+(k==begin?240:0));}begin=sec.end;}
 }
 for(auto cycles:p.monitor.frameCycles)p.monitor.peakCycles=std::max(p.monitor.peakCycles,cycles);
 p.recordAddresses.push_back(pc());emit({0xff});a.insert(a.end(),nativeSidLengthTag.begin(),nativeSidLengthTag.end());a.resize(a.size()+8,0);p.monitor.used=unsigned(a.size());return p;
}
inline unsigned frequency(double midi,const Config& c)noexcept{return unsigned(std::clamp(std::round(440.*std::exp2((midi-69.)/12.)*16777216./c.clock()),0.,65535.));}
inline unsigned waveform(double value)noexcept{constexpr unsigned bits[]={1,2,4,8,3,5,6,7,0,0,0,0,0,0,0,0};return bits[std::clamp(int(std::lround(value)),0,15)];}
inline unsigned quantize(double x,unsigned max)noexcept{return unsigned(std::clamp(std::round(x),0.,double(max)));}
}
