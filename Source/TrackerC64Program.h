// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
namespace biscot::c64tracker {
// Conservative contiguous RAM below BASIC ROM; screen, stack, KERNAL/PSID
// driver and I/O are not counted as usable music RAM. Same image for SID/PRG.
inline constexpr unsigned loadAddress=0x0801, endAddress=0xa000;
inline constexpr unsigned ramTotal=endAddress-loadAddress;
struct Config {
 bool dual=false,ntsc=false,model8580=true,second8580=true,loop=false;
 double bpm=120.;
 std::string title,author,released;
 double clock()const noexcept{return ntsc?1022727.:985248.;}
 unsigned cyclesPerFrame()const noexcept{return ntsc?17095u:19656u;}
 double frameRate()const noexcept{return clock()/cyclesPerFrame();}
};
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
 uint16_t init=0,play=0,data=0;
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
  be(0x76,flags);out.insert(out.end(),image.begin(),image.end());return out;
 }
};
// Native 6510 driver. Each raster tick consumes one ordered register-write
// record. $fb/$fc are the cursor and $fd the remaining pair count. No self-
// modifying code. PRG and PSID use identical init/play routines. The PRG runs
// with BASIC/KERNAL ROM disabled, I/O enabled, IRQ off, screen blanked.
inline Program compile(const Config& cfg,const std::vector<Frame>& frames){
 if(frames.empty())throw std::invalid_argument("Empty Song");
 Program p;p.config=cfg;auto& a=p.image;
 auto pc=[&](){return unsigned(loadAddress+a.size());};
 auto emit=[&](std::initializer_list<unsigned> v){for(auto x:v)a.push_back(uint8_t(x));};
 auto word=[&](unsigned v){emit({v&255,v>>8});};
 auto abs=[&](unsigned op,unsigned addr){emit({op});word(addr);};
 auto patchWord=[&](size_t pos,unsigned v){a[pos]=uint8_t(v);a[pos+1]=uint8_t(v>>8);};
 auto branch=[&](unsigned op,unsigned target){const int offset=int(target)-int(pc()+2);if(offset< -128||offset>127)throw std::logic_error("6510 branch range");emit({op,unsigned(offset)&255});};
 // BASIC: 10 SYS2061, terminator. Entry $080d.
 emit({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 emit({0x78,0xa9,0x35,0x85,0x01,0xa9,0});emit({0x20});auto initPatch=a.size();word(0);
 abs(0xad,0xd011);emit({0x29,0xef});abs(0x8d,0xd011);
 auto wait=pc();abs(0xad,0xd011);branch(0x30,wait);abs(0xad,0xd012);branch(0xd0,wait);
 emit({0x20});auto playPatch=a.size();word(0);
 auto leave=pc();abs(0xad,0xd012);branch(0xf0,leave);abs(0x4c,wait);
 p.init=uint16_t(pc());patchWord(initPatch,p.init);
 emit({0xa9,0,0xa2,24});auto clear=pc();abs(0x9d,0xd400);if(cfg.dual)abs(0x9d,0xd420);emit({0xca});branch(0x10,clear);
 // pointer reset helper is also the Song loop target.
 const auto reset=pc();emit({0xa9});auto dataLo=a.size();emit({0,0x85,0xfb,0xa9});auto dataHi=a.size();emit({0,0x85,0xfc,0x60});
 p.play=uint16_t(pc());patchWord(playPatch,p.play);
 emit({0xa0,0,0xb1,0xfb,0xc9,0xff});auto normalBranch=a.size();emit({0xd0,0});if(cfg.loop){abs(0x20,reset);emit({0xb1,0xfb});}else emit({0x60});
 a[normalBranch+1]=uint8_t(pc()-(loadAddress+normalBranch+2));
 emit({0x85,0xfd,0xc8,0xc9,0});auto emptyBranch=a.size();emit({0xf0,0});
 auto loop=pc();emit({0xb1,0xfb,0xaa,0xc8,0xb1,0xfb});abs(0x9d,0xd400);emit({0xc8,0xc6,0xfd});branch(0xd0,loop);
 a[emptyBranch+1]=uint8_t(pc()-(loadAddress+emptyBranch+2));
 emit({0x98,0x18,0x65,0xfb,0x85,0xfb,0x90,0x02,0xe6,0xfc,0x60});
 p.data=uint16_t(pc());a[dataLo]=uint8_t(p.data);a[dataHi]=uint8_t(p.data>>8);
 // Exact instruction cycles for the emitted play routine (including RTS),
 // including indexed-indirect page crossings, pointer carry and loop reset.
 // External raster IRQ/PSID driver overhead and VIC bus steals are excluded.
 for(size_t f=0;f<frames.size();++f){
  const auto& frame=frames[f];if(frame.size()>126)throw std::invalid_argument("Too many writes in one C64 frame");
  p.recordAddresses.push_back(pc());
  const unsigned base=pc()&255u,n=unsigned(frame.size());
  unsigned cycles=2+5+2+3+3+2+2+(n?2:3); // LDY,LDA,CMP,BNE,STA,INY,CMP,BEQ
  for(unsigned i=0;i<n;++i){cycles+=5+2+2+5+5+2+5+(i+1<n?3:2);if(base+1+2*i>=256)++cycles;if(base+2+2*i>=256)++cycles;}
  cycles+=2+2+3+3+((base+1+2*n>=256)?7:3)+6;
  // At wrap, BNE not taken instead of taken, JSR + reset helper + LDA.
  if(f==0&&cfg.loop)cycles+=6+2+3+2+3+6+5-1;
  p.monitor.frameCycles.push_back(cycles);p.monitor.peakCycles=std::max(p.monitor.peakCycles,cycles);
  emit({n});for(const auto w:frame){if(w.reg>=25&&(!cfg.dual||w.reg<32||w.reg>=57))throw std::invalid_argument("Invalid SID register");emit({w.reg,w.value});}
 }
 p.recordAddresses.push_back(pc());emit({0xff});p.monitor.used=unsigned(a.size());return p;
}
inline unsigned frequency(double midi,const Config& c)noexcept{return unsigned(std::clamp(std::round(440.*std::exp2((midi-69.)/12.)*16777216./c.clock()),0.,65535.));}
inline unsigned waveform(double value)noexcept{constexpr unsigned bits[]={1,2,4,8,3,5,6,7,9,10,11,12,13,14,15};return bits[std::clamp(int(std::lround(value)),0,14)];}
inline unsigned quantize(double x,unsigned max)noexcept{return unsigned(std::clamp(std::round(x),0.,double(max)));}
}
