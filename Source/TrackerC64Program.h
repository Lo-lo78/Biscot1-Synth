// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
#include <unordered_map>
#include <limits>
#include <functional>
#include <map>
#include <set>
#include <numeric>
#include <charconv>
#include <string_view>
#include <cctype>
#include "SidV5Metadata.h"
#include "TrackerC64NativeStreams.h"
namespace biscot::c64tracker {
// Contiguous music image; keep screen, stack, PSID driver space, I/O and
// KERNAL/vector space outside it. Larger images bank out BASIC only while
// playing, restoring the caller's memory map on return.
inline constexpr unsigned loadAddress=0x0801, basicBoundary=0xa000, endAddress=0xd000;
inline constexpr unsigned ramTotal=endAddress-loadAddress;
inline constexpr unsigned maxSongFrames=65534;
inline constexpr unsigned maxArrangementFrames=4000000; // host cursor/monitor safety limit, not C64 RAM
struct Section {unsigned end=0,repeats=1;};
// Display order is musical-data independent. The Pattern and its range
// are one movable group, just like SID Table in F2.
enum OrderField : int { orderPattern,orderStart,orderEnd,orderLength,orderRepeat,
 orderTranspose1,orderTranspose2,orderTranspose3,orderGlobalTranspose,orderSpeed,
 orderSongEnd,orderCutoff,orderMaster,orderCurve,orderMute,orderSolo };
inline constexpr std::array<int,13> legacyOrderGroups{orderPattern,orderRepeat,
 orderTranspose1,orderTranspose2,orderTranspose3,orderGlobalTranspose,orderSpeed,
 orderSongEnd,orderCurve,orderCutoff,orderMaster,orderMute,orderSolo};
inline constexpr int orderLoopTarget=16,orderLoopCount=17,orderCurveStart=18,orderCurveEnd=19,orderCurveLength=20;
inline constexpr int orderOperatorBase=100,orderCurveBase=200,orderTableBase=2000000,maxOrderCurves=250000;
inline constexpr int maxOrderPatternSteps=4096*1000;
inline constexpr int orderTableSlots=1000,orderTableChipStride=2*orderTableSlots;
inline const std::vector<int> defaultOrderGroups{orderPattern,orderRepeat,orderTranspose1,orderTranspose2,orderTranspose3,orderGlobalTranspose,orderSpeed,
 orderLoopTarget,orderLoopCount,orderSongEnd,orderCurve,orderCutoff,orderMaster};
inline int orderOperatorGroup(unsigned voice){return orderOperatorBase+4*int(voice);}
inline bool isOrderOperatorField(int f){return f>=orderOperatorBase&&f<orderOperatorBase+24&&(f-orderOperatorBase)%4<3;}
inline int orderCurveGroup(unsigned index){return index==0?orderCurve:orderCurveBase+4*int(index-1);}
inline bool isOrderCurveField(int f){return f==orderCurve||(f>=orderCurveStart&&f<=orderCurveLength)||(f>=orderCurveBase&&f<orderCurveBase+4*(maxOrderCurves-1));}
inline bool isOrderTableField(int f){return f>=orderTableBase&&f<orderTableBase+2*orderTableChipStride;}
inline int orderTableGroup(unsigned chip,int table){return orderTableBase+orderTableChipStride*int(chip)+2*table;}
inline int orderGroup(int f){
 if(f>=orderStart&&f<=orderLength)return orderPattern;
 if(f>=orderCurveStart&&f<=orderCurveLength)return orderCurve;
 if(isOrderOperatorField(f))return f-(f-orderOperatorBase)%4;
 if(f>=orderCurveBase&&isOrderCurveField(f))return f-(f-orderCurveBase)%4;
 if(isOrderTableField(f))return f-(f-orderTableBase)%2;
 return f;
}
inline bool isCoreOrderGroup(int g){return std::find(defaultOrderGroups.begin(),defaultOrderGroups.end(),g)!=defaultOrderGroups.end();}
struct OrderWindow {
 int start=0,end=-1; // inclusive; -1 Auto; -2 disabled (Length 0)
 bool operator==(const OrderWindow&)const=default;
 bool valid()const{return start>=0&&start<maxOrderPatternSteps&&end>=-2&&end<maxOrderPatternSteps&&(end<0||end>=start);}
 bool active()const{return start!=0||end!=-1;}
 std::pair<int,int> range(int steps)const{
  const int a=std::clamp(start,0,std::max(0,steps-1));
  return {a,end==-2?a-1:end==-1?steps-1:std::clamp(end,a,std::max(a,steps-1))};
 }
};
struct OrderCurveSegment {int shape=100;OrderWindow window{};bool operator==(const OrderCurveSegment&)const=default;};
struct OrderTableRule {bool enabled=true;int replacement=-1;bool operator==(const OrderTableRule&)const=default;};
struct TrackerOperatorMix {
 unsigned mute=0,solo=0; // 3 bits per SID; one solo per SID
 bool operator==(const TrackerOperatorMix&)const=default;
 unsigned effective()const noexcept {
  unsigned result=mute&63u;
  for(unsigned shift:{0u,3u}){const auto bits=(solo>>shift)&7u;if(bits)result|=(7u^bits)<<shift;}
  return result;
 }
 void toggle(unsigned chip,unsigned op,bool isSolo)noexcept{
  if(chip>1||op>2)return;const unsigned shift=chip*3,bit=1u<<(shift+op);
  if(isSolo){const bool was=(solo&bit)!=0;solo&=~(7u<<shift);if(!was){solo|=bit;mute&=~bit;}}
  else{mute^=bit;if(mute&bit)solo&=~bit;}
 }
 bool valid()const noexcept{return mute<=63&&solo<=63&&!(mute&solo)&&
  std::popcount(solo&7u)<=1&&std::popcount((solo>>3)&7u)<=1;}
};
struct SongOrderEntry {int pattern=0;unsigned repeat=1;double transpose=0;unsigned speedQuarter=4;int loopTarget=-1;unsigned loopCount=1;bool end=false;std::array<double,3> opTranspose{};int cutoffOffset=0,masterVolume=15,curve=0;
 int patternStart=0,patternEnd=-1; // inclusive, -1 follows the full Pattern
 TrackerOperatorMix operatorMix{};
 std::vector<int> groups=defaultOrderGroups;
 std::array<OrderWindow,6> operatorWindows{};
 std::map<int,OrderTableRule> tableRules; // keyed by the source Table and SID, not the replacement
 OrderWindow curveWindow{};
 std::vector<OrderCurveSegment> extraCurves;
 bool hasWindows()const{return std::any_of(operatorWindows.begin(),operatorWindows.end(),[](auto w){return w.active();});}
 bool hasTableOverrides()const{for(auto [id,r]:tableRules)if(!r.enabled||(r.replacement>=0&&r.replacement!=(id-orderTableBase)%orderTableChipStride/2))return true;return false;}
 bool hasExtension()const{return patternStart!=0||patternEnd!=-1||operatorMix!=TrackerOperatorMix{}||groups!=defaultOrderGroups||hasWindows()||!tableRules.empty()||curveWindow.active()||!extraCurves.empty();}
 bool hasMix()const{return opTranspose!=std::array<double,3>{}||cutoffOffset!=0||masterVolume!=15||curve!=0||patternStart!=0||patternEnd!=-1||operatorMix!=TrackerOperatorMix{}||hasWindows()||hasTableOverrides()||curveWindow.active()||!extraCurves.empty();}
 bool validExtension()const{
  if(patternStart<0||patternStart>=maxOrderPatternSteps||patternEnd< -1||patternEnd>=maxOrderPatternSteps||(patternEnd>=0&&patternEnd<patternStart)||!operatorMix.valid()||groups.size()>size_t(maxOrderCurves+2*orderTableSlots+30)||extraCurves.size()>=maxOrderCurves||!curveWindow.valid()||tableRules.size()>2*orderTableSlots)return false;
  std::set<int> seen;
  for(int id:groups){
   if(orderGroup(id)!=id||!seen.insert(id).second)return false;
   if(!isCoreOrderGroup(id)&&!(id>=orderTranspose1&&id<=orderTranspose3)&&!isOrderOperatorField(id)&&!(id>=orderCurveBase&&isOrderCurveField(id))&&!isOrderTableField(id))return false;
   if(id>=orderCurveBase&&isOrderCurveField(id)&&size_t((id-orderCurveBase)/4)>=extraCurves.size())return false;
  }
  for(int id:defaultOrderGroups)if(!seen.count(id))return false;
  for(auto w:operatorWindows)if(!w.valid())return false;
  for(auto x:extraCurves)if(!x.window.valid()||x.shape< -100||x.shape>100)return false;
  for(auto [id,r]:tableRules)if(!isOrderTableField(id)||orderGroup(id)!=id||r.replacement< -1||r.replacement>=orderTableSlots)return false;
  return true;
 }
 std::pair<int,int> range(int steps)const noexcept{
  steps=std::max(1,steps);const int first=std::clamp(patternStart,0,steps-1);
  const int last=patternEnd<0?steps-1:std::clamp(patternEnd,first,steps-1);
  return {first,last};
 }
 std::vector<int> fields()const{
  std::vector<int> out;
  for(int id:groups){out.push_back(id);
   if(id==orderPattern)out.insert(out.end(),{orderStart,orderEnd,orderLength});
   else if(id==orderCurve)out.insert(out.end(),{orderCurveStart,orderCurveEnd,orderCurveLength});
   else if(isOrderOperatorField(id))out.insert(out.end(),{id+1,id+2});
   else if(isOrderCurveField(id))out.insert(out.end(),{id+1,id+2,id+3});
   else if(isOrderTableField(id))out.push_back(id+1);
  }
  return out;
 }
 bool curveAppliesTo(int field,int group=orderCurve)const noexcept{return std::find(groups.begin(),groups.end(),group)<std::find(groups.begin(),groups.end(),field);}
 bool moveGroup(int field,int direction)noexcept{
  const int group=orderGroup(field);
  auto it=std::find(groups.begin(),groups.end(),group);if(it==groups.end())return false;
  const auto pos=it-groups.begin(),next=pos+direction;if(next<0||next>=int(groups.size()))return false;
  std::swap(groups[size_t(pos)],groups[size_t(next)]);return true;
 }
 void addGroup(int g){if(std::find(groups.begin(),groups.end(),g)==groups.end())groups.push_back(g);}
 OrderWindow& curveRange(unsigned i){return i?extraCurves.at(i-1).window:curveWindow;}
 const OrderWindow& curveRange(unsigned i)const{return i?extraCurves.at(i-1).window:curveWindow;}
 int& curveShape(unsigned i){return i?extraCurves.at(i-1).shape:curve;}
 int curveShape(unsigned i)const{return i?extraCurves.at(i-1).shape:curve;}
 std::pair<int,int> resolvedCurveRange(unsigned index,int steps)const{
  int end=-1;
  for(unsigned i=0;i<=index;++i){
   const auto& w=curveRange(i);const int a=std::max(w.start,end+1);
   if(w.end==-2||a>=steps)return {std::min(a,steps),std::min(a,steps)-1};
   end=w.end<0?steps-1:std::clamp(w.end,a,steps-1);
   if(i==index)return {a,end};
  }return {0,-1};
 }
 std::vector<int> variantKey()const{
  std::vector<int> k;
  if(hasWindows()||hasTableOverrides()){for(auto w:operatorWindows){k.push_back(w.start);k.push_back(w.end);}for(auto [id,r]:tableRules)if(!r.enabled||(r.replacement>=0&&r.replacement!=(id-orderTableBase)%orderTableChipStride/2)){k.push_back(id);k.push_back(r.enabled);k.push_back(r.replacement);}}
  return k;
 }
 bool operator==(const SongOrderEntry&)const=default;};
// User-facing order list uses the existing zero-based F2 slot numbers.
// Empty list retains the older Next Song graph. No silent coercion.
inline std::string songOrderPitchText(double v){
 char buffer[64];auto result=std::to_chars(buffer,buffer+sizeof(buffer),v);return result.ec==std::errc{}?std::string(buffer,result.ptr):std::string("0");
}
inline std::string songOrderText(const std::vector<SongOrderEntry>& order){
 std::string s;for(auto e:order){if(!s.empty())s+=", ";s+=std::to_string(e.pattern);if(e.repeat!=1)s+="x"+std::to_string(e.repeat);if(e.transpose||e.speedQuarter!=4||e.loopTarget!=-1||e.loopCount!=1||e.end||e.hasMix()||e.hasExtension())s+=":"+songOrderPitchText(e.transpose)+":"+std::to_string(e.speedQuarter)+":"+std::to_string(e.loopTarget)+":"+std::to_string(e.loopCount)+":"+std::to_string(int(e.end));if(e.hasMix()||e.hasExtension()){for(double v:e.opTranspose)s+=":"+songOrderPitchText(v);for(int v:{e.cutoffOffset,e.masterVolume,e.curve})s+=":"+std::to_string(v);if(e.hasExtension()){auto add=[&](int v){s+=":"+std::to_string(v);};for(int v:{-2,e.patternStart,e.patternEnd,int(e.operatorMix.mute),int(e.operatorMix.solo),int(e.groups.size())})add(v);
 for(int v:e.groups)add(v);for(auto w:e.operatorWindows){add(w.start);add(w.end);}add(int(e.tableRules.size()));for(auto [id,r]:e.tableRules){add(id);add(int(r.enabled));add(r.replacement);}
 add(e.curveWindow.start);add(e.curveWindow.end);add(int(e.extraCurves.size()));for(auto x:e.extraCurves){add(x.shape);add(x.window.start);add(x.window.end);}}}}return s;
}
inline bool parseSongOrder(std::string_view text,std::vector<SongOrderEntry>& out){
 std::vector<SongOrderEntry> next;
 auto trim=[&]{while(!text.empty()&&std::isspace(static_cast<unsigned char>(text.front())))text.remove_prefix(1);};
 auto number=[&](unsigned& value){trim();if(text.empty())return false;auto r=std::from_chars(text.data(),text.data()+text.size(),value);if(r.ec!=std::errc{})return false;text.remove_prefix(size_t(r.ptr-text.data()));trim();return true;};
 auto field=[&](auto& value){if(text.empty()||text.front()!=':')return false;text.remove_prefix(1);trim();auto r=std::from_chars(text.data(),text.data()+text.size(),value);if(r.ec!=std::errc{})return false;text.remove_prefix(size_t(r.ptr-text.data()));trim();return true;};
 trim();while(!text.empty()){
  unsigned pattern=0,repeat=1;if(!number(pattern)||pattern>=100)return false;
  if(!text.empty()&&(text.front()=='x'||text.front()=='X'||text.front()=='*')){text.remove_prefix(1);if(!number(repeat)||repeat<1||repeat>256)return false;}
  SongOrderEntry entry{int(pattern),repeat};
  if(!text.empty()&&text.front()==':'){
   if(!field(entry.transpose)||!std::isfinite(entry.transpose)||entry.transpose<-96||entry.transpose>96)return false;
   int fields[4]{};for(auto& v:fields)if(!field(v))return false;
   if(fields[0]<1||fields[0]>64||fields[1]<-1||fields[1]>int(next.size())||fields[2]<0||fields[2]>256||fields[3]<0||fields[3]>1)return false;
   entry.speedQuarter=unsigned(fields[0]);entry.loopTarget=fields[1];entry.loopCount=unsigned(fields[2]);entry.end=fields[3]!=0;
   if(!text.empty()&&text.front()==':'){
    for(auto& v:entry.opTranspose)if(!field(v)||!std::isfinite(v)||v<-96||v>96)return false;
    int mix[3]{};for(auto& v:mix)if(!field(v))return false;
    if(mix[0]<-2047||mix[0]>2047||mix[1]<0||mix[1]>15||mix[2]<-100||mix[2]>100)return false;
    entry.cutoffOffset=mix[0];entry.masterVolume=mix[1];entry.curve=mix[2];
    if(!text.empty()&&text.front()==':'){
     int marker=0;if(!field(marker))return false;
     if(marker==-2){
      int n=0;if(!field(entry.patternStart)||!field(entry.patternEnd)||!field(entry.operatorMix.mute)||!field(entry.operatorMix.solo)||!field(n)||n<0||n>maxOrderCurves+2*orderTableSlots+30)return false;
      entry.groups.resize(size_t(n));for(auto& id:entry.groups)if(!field(id))return false;
      for(auto& w:entry.operatorWindows)if(!field(w.start)||!field(w.end))return false;
      if(!field(n)||n<0||n>2*orderTableSlots)return false;
      for(int i=0;i<n;++i){int id=0,on=0,r=-1;if(!field(id)||!field(on)||!field(r)||on<0||on>1||!entry.tableRules.emplace(id,OrderTableRule{on!=0,r}).second)return false;}
      if(!field(entry.curveWindow.start)||!field(entry.curveWindow.end)||!field(n)||n<0||n>=maxOrderCurves)return false;
      entry.extraCurves.resize(size_t(n));for(auto& x:entry.extraCurves)if(!field(x.shape)||!field(x.window.start)||!field(x.window.end))return false;
     }else{
      entry.patternStart=marker;if(!field(entry.patternEnd)||!field(entry.operatorMix.mute)||!field(entry.operatorMix.solo)||!entry.operatorMix.valid())return false;
      auto legacy=legacyOrderGroups;for(auto& id:legacy)if(!field(id))return false;
      if(!std::is_permutation(legacy.begin(),legacy.end(),legacyOrderGroups.begin()))return false;
      entry.groups.clear();for(int id:legacy)if(id!=orderMute&&id!=orderSolo)entry.addGroup(id);
      entry.addGroup(orderLoopTarget);entry.addGroup(orderLoopCount);
      // Old recorded mixer states become explicit zero-length operator windows.
      for(unsigned i=0;i<6;++i)if(entry.operatorMix.effective()&(1u<<i)){entry.operatorWindows[i].end=-2;entry.addGroup(orderOperatorGroup(i));}
      entry.operatorMix={};
     }
     if(!entry.validExtension())return false;
    }
   }
  }
  if(next.size()>=100)return false;next.push_back(entry);
  if(text.empty())break;if(text.front()!=',')return false;text.remove_prefix(1);trim();if(text.empty())return false;
 }
 out=std::move(next);return true;
}
struct Config {
 bool dual=false,ntsc=false,model8580=true,second8580=true,loop=false;
 bool optimize=true; // host compiler selection; legacy reference remains available
 std::vector<SongOrderEntry> songOrder;int songOrderLoop=-1; // loop order position, not Pattern ID
 bool fixedPatternGrid=false; // old saved projects retain serial clip timing until explicitly converted
 bool bufferedWrites=true; // prefetch tick zero in Init, emit ordered writes first in Play
 double bpm=120.;
 std::string title,author,released;
 double clock()const noexcept{return ntsc?1022727.:985248.;}
 // Engine ticks are independent of the musical/raster grid. At 1x retain
 // the original VBI player and byte-identical raster bootstrap.
 enum class ProjectMode { legacy=0, gameRaster=1, musicCia=2 };
 ProjectMode projectMode=ProjectMode::legacy;
 unsigned engineSpeed=1;
 unsigned engineMultiplier()const noexcept{return projectMode==ProjectMode::gameRaster?1u:std::clamp(engineSpeed,1u,4u);}
 bool usesCia()const noexcept{return projectMode==ProjectMode::musicCia||(projectMode==ProjectMode::legacy&&engineMultiplier()>1);}
 ProjectMode effectiveProjectMode()const noexcept{return usesCia()?ProjectMode::musicCia:ProjectMode::gameRaster;}
 void configureProjectMode(ProjectMode mode,unsigned speed)noexcept{projectMode=mode;engineSpeed=mode==ProjectMode::gameRaster?1u:std::clamp(speed,1u,4u);}
 unsigned videoCyclesPerFrame()const noexcept{return ntsc?17095u:19656u;}
 double videoFrameRate()const noexcept{return clock()/videoCyclesPerFrame();}
 unsigned cyclesPerFrame()const noexcept{return (videoCyclesPerFrame()+engineMultiplier()/2)/engineMultiplier();}
 unsigned ciaTimerLatch()const noexcept{return cyclesPerFrame()-1;}
 // Leave room for IRQ dispatch and typical VIC-II badline DMA. Nominal
 // cycles do not prove worst-case physical hardware with active sprites.
 unsigned playCycleBudget()const noexcept{return cyclesPerFrame()-(usesCia()?cyclesPerFrame()/10+128u:0u);}
 double frameRate()const noexcept{return clock()/cyclesPerFrame();}
 // Native Tempo: one tracker row (a sixteenth note) occupies a whole
 // number of raster frames. Zero retains the old arbitrary-BPM projects.
 unsigned nativeStepFrames=0;
 double bpmForFrames(unsigned frames)const noexcept{return frames?15.*videoFrameRate()/frames:0.;}
 unsigned minStepFrames()const noexcept{return unsigned(std::ceil(15.*videoFrameRate()/400.));}
 unsigned maxStepFrames()const noexcept{return unsigned(std::floor(15.*videoFrameRate()/20.));}
 bool validStepFrames(unsigned frames)const noexcept{return frames>=minStepFrames()&&frames<=maxStepFrames();}
 unsigned nearestStepFrames(double target)const noexcept{
  if(!std::isfinite(target))target=120.;
  unsigned best=minStepFrames();
  for(unsigned n=best+1;n<=maxStepFrames();++n)
   if(std::abs(bpmForFrames(n)-target)<std::abs(bpmForFrames(best)-target))best=n;
  return best;
 }
 unsigned adjacentStepFrames(int direction)const noexcept{
  unsigned chosen=0;double distance=1.e10;
  for(unsigned n=minStepFrames();n<=maxStepFrames();++n){
   const double delta=(bpmForFrames(n)-bpm)*direction;
   if(delta>1.e-7&&delta<distance){chosen=n;distance=delta;}
  }
  return chosen;
 }
 void setNativeStepFrames(unsigned frames)noexcept{
  nativeStepFrames=std::clamp(frames,minStepFrames(),maxStepFrames());
  bpm=bpmForFrames(nativeStepFrames);
 }
 void restoreTempo(double savedBpm,int savedFrames)noexcept{
  nativeStepFrames=0;
  bpm=std::isfinite(savedBpm)?std::clamp(savedBpm,20.,400.):120.;
  if(savedFrames>0&&validStepFrames(unsigned(savedFrames)))setNativeStepFrames(unsigned(savedFrames));
 }
 double stepFrames()const noexcept{return validStepFrames(nativeStepFrames)?double(nativeStepFrames)*engineMultiplier():15.*frameRate()/bpm;}
};
// Set CIA1 timer A only after the actual player Init has completed. PSID
// driver enables the interrupt, PRG polls ICR with interrupts disabled.
// $DC0D is read (not written): preserve the host interrupt mask.
template<class Emit> inline void emitCiaTimer(const Config& cfg,Emit emit){
 const unsigned latch=cfg.ciaTimerLatch();
 emit({0xa9,0,0x8d,0x0e,0xdc,0xa9,latch&255,0x8d,0x04,0xdc,
       0xa9,latch>>8,0x8d,0x05,0xdc,0xad,0x0d,0xdc,0xa9,0x11,0x8d,0x0e,0xdc});
}
// Nominal full-scale hardware Release durations at 1 MHz.
inline constexpr std::array<double,16> releaseTimes{.006,.024,.048,.072,.114,.168,.204,.240,.300,.750,1.5,2.4,3.,9.,15.,24.};
struct Write {uint8_t reg=0,value=0;}; // chip two registers are 32..56 ($d420..$d438)
using Frame=std::vector<Write>;
// Musical operands gathered from the resolved Pattern/Song voices, before
// register serialization. No imported fragment is inferred to be a note.
struct NativeMusicHints {
 struct PhaseClock {
  double first=0,previous=0,step=0;unsigned ticks=0;bool valid=true;
  void observe(double phase){if(!std::isfinite(phase)){valid=false;return;}if(!ticks)first=phase;else{double delta=phase-previous;delta-=std::floor(delta);if(ticks==1)step=delta;else if(std::abs(delta-step)>1.e-7&&std::abs(std::abs(delta-step)-1.)>1.e-7)valid=false;}previous=phase;++ticks;}
 };
 struct PhaseSpan{unsigned begin=0,end=0;int offset=0;std::array<PhaseClock,6> clocks{};};
 std::array<PhaseClock,6> clocks{};unsigned preroll=0;
 std::vector<PhaseSpan> spans;
 void mergeOperands(const NativeMusicHints& other){notes.insert(other.notes.begin(),other.notes.end());for(const auto& x:other.instruments)if(instruments.size()<1024)instruments.insert(x);}
 std::map<uint16_t,uint8_t> notes; // hardware frequency -> chromatic source note
 std::set<std::array<uint8_t,4>> instruments; // PW lo/hi, AD, SR
 void note(int midi,unsigned freq){if(midi>=0&&midi<128)notes.emplace(uint16_t(freq),uint8_t(midi));}
 void instrument(unsigned pw,uint8_t ad,uint8_t sr){if(instruments.size()<1024)instruments.insert({uint8_t(pw),uint8_t(pw>>8),ad,sr});}
};
// Native note/instrument operand compiler. A packet holds ordered operations:
// literal register/value, chromatic note, instrument PWM or instrument ADSR.
// A note or instrument operation emits two actual bus writes, not a collapsed
// register snapshot. Gates, restarts and irregular modulation remain literal.
struct NativeMusicPackets {
 std::vector<uint16_t> notes;
 std::vector<std::array<uint8_t,4>> instruments;
 std::vector<std::vector<uint8_t>> packets;
 std::vector<std::vector<uint8_t>> templates;
 struct PhaseTable{uint8_t reg=0;std::vector<uint8_t> values;};
 std::vector<PhaseTable> phaseTables;std::vector<unsigned> phaseBefore;unsigned phaseInitial=0,phaseIncrement=0,phaseBits=8,phaseOps=0;
 unsigned noteOps=0,instrumentOps=0;
};
inline NativeMusicPackets makeNativeMusicPackets(const std::vector<Frame>& frames,const std::vector<unsigned>& pool,const NativeMusicHints& hints){
 NativeMusicPackets p;std::map<uint16_t,unsigned> noteUse,pwUse,envUse;
 auto pair=[&](const Frame& f,size_t j){return j+1<f.size()&&f[j].reg<57&&f[j].reg%32<21&&f[j+1].reg==f[j].reg+1;};
 auto key=[](Write a,Write b){return uint16_t(unsigned(a.value)|(unsigned(b.value)<<8));};
 for(auto i:pool){const auto& f=frames.at(i);for(size_t j=0;j<f.size();++j)if(pair(f,j)){
  const auto k=key(f[j],f[j+1]);switch((f[j].reg%32)%7){case 0:if(hints.notes.count(k))++noteUse[k];break;case 2:++pwUse[k];break;case 5:++envUse[k];break;default:break;}
 }}
 std::map<uint16_t,uint8_t> noteIndex,pwIndex,envIndex;
 // A two-byte lookup entry saves two bytes for each use. Omit one-off notes.
 for(auto [k,count]:noteUse)if(count>=2&&p.notes.size()<256){noteIndex[k]=uint8_t(p.notes.size());p.notes.push_back(k);}
 // One instrument supplies both pairs. Choose greedily by uncovered savings;
 // unused pairs do not enter the reverse maps. Stable source ordering ties.
 while(p.instruments.size()<256){unsigned best=0;std::array<uint8_t,4> chosen{};
  for(const auto& x:hints.instruments){const uint16_t pw=uint16_t(x[0]|unsigned(x[1])<<8),env=uint16_t(x[2]|unsigned(x[3])<<8);
   const unsigned score=(pwIndex.count(pw)?0:pwUse[pw])+(envIndex.count(env)?0:envUse[env]);if(score>best){best=score;chosen=x;}}
  if(best<3)break;const auto idx=uint8_t(p.instruments.size());p.instruments.push_back(chosen);
  const uint16_t pw=uint16_t(chosen[0]|unsigned(chosen[1])<<8),env=uint16_t(chosen[2]|unsigned(chosen[3])<<8);
  if(pwUse[pw])pwIndex.emplace(pw,idx);if(envUse[env])envIndex.emplace(env,idx);
 }
 for(auto i:pool){const auto& f=frames.at(i);std::vector<uint8_t> b{0};unsigned count=0;
  for(size_t j=0;j<f.size();++j){const auto w=f[j];bool found=false;if(pair(f,j)){
   const auto k=key(w,f[j+1]);const unsigned part=(w.reg%32)%7;const auto* table=part==0?&noteIndex:part==2?&pwIndex:part==5?&envIndex:nullptr;
   if(table)if(auto it=table->find(k);it!=table->end()){b.push_back(uint8_t(w.reg|(part==0?64:part==2?128:192)));b.push_back(it->second);++j;found=true;if(part==0)++p.noteOps;else ++p.instrumentOps;}
  }if(!found){b.push_back(w.reg);b.push_back(w.value);}++count;}
  b[0]=uint8_t(count);p.packets.push_back(std::move(b));
 }
 return p;
}
// Source-clock phase programs. The actual source LFO clock determines the
// fixed-point step; an exact per-register lookup is trained only from the
// reference writes. Unmatched occurrences remain literal (no approximation).
// Symbolic packets are then interned by operation, not by precomputed value.
inline NativeMusicPackets makePhaseMusicPackets(const std::vector<Frame>& frames,const NativeMusicHints& hints,unsigned clock,unsigned bits,bool buildPackets=true,uint64_t tableMask=~uint64_t(0),bool median=false){
 NativeMusicPackets p;constexpr unsigned mask=0xffffff;const unsigned size=1u<<bits;
 auto spans=hints.spans;if(spans.empty())spans.push_back({0,unsigned(frames.size()),-int(hints.preroll),hints.clocks});
 p.phaseBits=bits;std::vector<uint8_t> indices;indices.reserve(frames.size());p.phaseBefore.reserve(frames.size());
 for(const auto& span:spans){const auto& c=span.clocks.at(clock);if(!c.valid||c.ticks<2||c.step<1.e-8||c.step>=1.||span.begin!=indices.size()||span.end>frames.size())throw std::invalid_argument("No constant source LFO clock");
  const unsigned inc=unsigned(std::llround(c.step*16777216.))&mask;if(!inc||p.phaseIncrement&&inc!=p.phaseIncrement)throw std::invalid_argument("Inconsistent source phase step");p.phaseIncrement=inc;
  const double start=c.first+(span.offset-1)*c.step;const auto fraction=start-std::floor(start);unsigned phase=unsigned(std::llround(fraction*16777216.))&mask;if(indices.empty())p.phaseInitial=phase;
  for(unsigned t=span.begin;t<span.end;++t){p.phaseBefore.push_back(phase);phase=(phase+inc)&mask;indices.push_back(uint8_t(phase>>(24-bits)));}
 }
 if(indices.size()!=frames.size()||frames.size()<64)throw std::invalid_argument("Incomplete source phase timeline");
 struct Cell{std::map<uint8_t,unsigned> count;};
 std::array<std::vector<Cell>,57> hist;std::array<unsigned,57> count{};std::array<std::array<bool,256>,57> distinct{};
 auto eligible=[](unsigned r){const auto k=r%32;return k==21||k==22||(k<21&&k%7<4);};
 for(size_t t=0;t<frames.size();++t)for(auto w:frames[t])if(eligible(w.reg)){if(hist[w.reg].empty())hist[w.reg].resize(size);++hist[w.reg][indices[t]].count[w.value];++count[w.reg];distinct[w.reg][w.value]=true;}
 std::array<int,57> table;table.fill(-1);
 for(unsigned r=0;r<57;++r){if(!(tableMask&(uint64_t(1)<<r))||count[r]<size+64||std::count(distinct[r].begin(),distinct[r].end(),true)<8)continue;unsigned matches=0;std::vector<uint8_t> values(size,0);
  for(unsigned i=0;i<size;++i){unsigned best=0;for(auto [v,n]:hist[r][i].count)if(n>best){best=n;values[i]=v;}matches+=best;
   if(median&&!hist[r][i].count.empty()){
    // Circular L1 centre minimizes the typical signed residual without
    // treating a low-byte wrap as a large discontinuity.
    uint64_t bestCost=std::numeric_limits<uint64_t>::max();unsigned chosen=values[i];
    for(auto [candidate,n]:hist[r][i].count){(void)n;uint64_t cost=0;for(auto [v,k]:hist[r][i].count){const unsigned distance=uint8_t(v-candidate);cost+=uint64_t(std::min(distance,256-distance))*k;}if(cost<bestCost){bestCost=cost;chosen=candidate;}}
    values[i]=uint8_t(chosen);
   }
  }
  if(!median&&(matches<size+64||matches*100ull<count[r]*45ull))continue;table[r]=int(p.phaseTables.size());p.phaseTables.push_back({uint8_t(r),std::move(values)});
 }
 if(p.phaseTables.empty())throw std::invalid_argument("No profitable source-clock lookup");
 if(!buildPackets)return p;
 for(size_t t=0;t<frames.size();++t){const auto& f=frames[t];std::vector<uint8_t> packet{uint8_t(f.size())};for(auto w:f){const auto id=table[w.reg];if(id>=0&&p.phaseTables[size_t(id)].values[indices[t]]==w.value){packet.push_back(57);packet.push_back(uint8_t(id));++p.phaseOps;}else{packet.push_back(w.reg);packet.push_back(w.value);}}p.packets.push_back(std::move(packet));}
 return p;
}
// Specialize the event packet layout independently of its musical operands.
// A template carries ordered operations and immutable operands; the stream
// contains only the changing note/instrument IDs and exceptional literals.
inline void specializeNativeMusicPackets(NativeMusicPackets& p){
 struct Shape{std::vector<unsigned> members;std::vector<uint8_t> tokens,operands;std::vector<bool> fixed;};
 std::map<std::vector<uint8_t>,Shape> shapes;
 for(unsigned i=0;i<p.packets.size();++i){const auto& b=p.packets[i];if(b[0]==0||b[0]>84)continue;std::vector<uint8_t> key;for(unsigned j=0;j<b[0];++j){key.push_back(b[1+j*2]);if(b[1+j*2]==57)key.push_back(b[2+j*2]);}auto& sh=shapes[key];
  if(sh.members.empty()){for(unsigned j=0;j<b[0];++j)sh.tokens.push_back(b[1+j*2]);sh.fixed.assign(b[0],true);for(unsigned j=0;j<b[0];++j)sh.operands.push_back(b[2+j*2]);}
  else for(unsigned j=0;j<b[0];++j)sh.fixed[j]=sh.fixed[j]&&sh.operands[j]==b[2+j*2];sh.members.push_back(i);
 }
 std::vector<std::pair<size_t,Shape*>> ranked;for(auto& [key,sh]:shapes){const auto n=sh.tokens.size(),fixed=size_t(std::count(sh.fixed.begin(),sh.fixed.end(),true));const auto gross=sh.members.size()*(n+fixed),cost=3+3*n;if(gross>cost)ranked.emplace_back(gross-cost,&sh);}
 std::stable_sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a.first>b.first;});
 for(auto [saving,ptr]:ranked){(void)saving;if(p.templates.size()>=128)break;const auto& sh=*ptr;std::vector<uint8_t> t{uint8_t(sh.tokens.size())};for(unsigned j=0;j<sh.tokens.size();++j){t.push_back(sh.tokens[j]);t.push_back(sh.fixed[j]?1:0);t.push_back(sh.fixed[j]?sh.operands[j]:0);}
  const auto tag=uint8_t(128+p.templates.size());p.templates.push_back(std::move(t));for(auto i:sh.members){const auto& old=p.packets[i];std::vector<uint8_t> b{tag};for(unsigned j=0;j<sh.tokens.size();++j)if(!sh.fixed[j])b.push_back(old[2+j*2]);p.packets[i]=std::move(b);}
 }
}
struct Monitor {
 unsigned used=0,total=ramTotal,peakCycles=0;
 std::vector<unsigned> frameCycles;
 // Optional diagnostic: measured nominal CPU cycles (no VIC/CIA contention).
 bool nominalMeasurementAttempted=false;
 std::vector<unsigned> nominalFrameCycles;
 unsigned nominalPeakCycles=0;
 double nominalMeanCycles=0.;
 unsigned free()const noexcept{return used<total?total-used:0;}
 double ramPercent()const noexcept{return 100.*used/total;}
 double cpuPercent(unsigned frame,const Config& cfg)const noexcept{return frame<frameCycles.size()?100.*frameCycles[frame]/cfg.cyclesPerFrame():0.;}
 double cpuPeak(const Config& cfg)const noexcept{return 100.*peakCycles/cfg.cyclesPerFrame();}
 bool ramWarning()const noexcept{return ramPercent()>=95.;}
 bool cpuWarning(const Config& cfg)const noexcept{return cpuPeak(cfg)>=95.;}
};
enum class ExportProfile { legacy, fast, compact };
inline const char* exportProfileName(ExportProfile p)noexcept{return p==ExportProfile::fast?"Fast":p==ExportProfile::compact?"Compact":"Legacy";}
struct Program {
 Config config;
 Monitor monitor;
 std::vector<uint8_t> image;
 std::vector<unsigned> recordAddresses;
 // Host diagnostics only. A compact record may represent several different
 // frames, so its physical address alone no longer describes the writes.
 std::vector<unsigned> recordSteps;
 std::vector<unsigned> templateAddresses;
 std::vector<Frame> streamFrames; // host-only decoded independent streams
 bool independentStreams=false,nativeOccurrencePrograms=false,nativeMusicPrograms=false,nativePhasePrograms=false;
 Frame writesAt(size_t frame)const {
  if(independentStreams)return frame<recordSteps.size()&&recordSteps[frame]<streamFrames.size()?streamFrames[recordSteps[frame]]:Frame{};
  if(frame>=recordAddresses.size())return {};
  size_t at=recordAddresses[frame]-loadAddress; if(at>=image.size())return {};
  const unsigned tag=image[at++]; Frame out;
  if(tag==255)return out;
  if(tag==127){const unsigned n=image.at(at++),step=recordSteps.at(frame);for(unsigned i=0;i<n;++i){const auto reg=image.at(at++),base=image.at(at++),delta=image.at(at++);out.push_back({reg,uint8_t(base+step*delta)});}return out;}
  if(tag>=128){size_t t=templateAddresses.at(tag-128)-loadAddress;const unsigned n=image.at(t++);for(unsigned i=0;i<n;++i){const auto r=image.at(t++);out.push_back({uint8_t(r&127),r&128?image.at(t++):image.at(at++)});}return out;}
  for(unsigned i=0;i<tag;++i){const auto r=image.at(at++),v=image.at(at++);out.push_back({r,v});}return out;
 }
 std::array<std::vector<double>,6> rowFrames,patternFrames; // host-only Song/Pattern cursor timestamps
 std::vector<double> orderFrames; // first reachable occurrence of each F3 row, including HR pre-roll; -1 unreachable
 uint16_t init=0,play=0,data=0,tickAddress=0;
 unsigned loopFrame=0;
 bool arranged=false; // logical frame of the loop target, host only
 // Native export diagnostics; Legacy packet/image generation stays unchanged.
 ExportProfile profile=ExportProfile::legacy;
 unsigned bssBytes=0,zeroPageBytes=0;
 uint8_t freePageStart=0,freePageCount=0;
 uint64_t changedWriteTiming=0;
 bool nativeMathKernel=false,nativePhraseKernel=false,nativeModulationKernel=false,nativeLaneKernel=false;
 double previewReleaseSeconds=.02; // host-only; does not change the SID image
 bool fits()const noexcept{return monitor.used<=monitor.total && monitor.peakCycles<config.playCycleBudget();}
 std::vector<uint8_t> prg()const {
  if(!fits())throw std::runtime_error("C64 RAM or CPU budget exceeded");
  std::vector<uint8_t> out{uint8_t(loadAddress&255),uint8_t(loadAddress>>8)};
  out.insert(out.end(),image.begin(),image.end());return out;
 }
 size_t sidFileSize()const noexcept{return 0x7c+image.size();}
 std::vector<uint8_t> sid()const {
  if(!fits())throw std::runtime_error("C64 RAM or CPU budget exceeded");
  std::vector<uint8_t> out(0x7c,0);out[0]='P';out[1]='S';out[2]='I';out[3]='D';
  auto be=[&](size_t i,unsigned v){out[i]=uint8_t(v>>8);out[i+1]=uint8_t(v);};
  be(4,config.dual?3:2);be(6,0x7c);be(8,loadAddress);be(10,init);be(12,play);be(14,1);be(16,1);if(config.usesCia())out[21]=1; // CIA1 Timer A
  auto field=[&](size_t i,const std::string& s){for(size_t n=0;n<std::min<size_t>(32,s.size());++n){const auto c=static_cast<unsigned char>(s[n]);out[i+n]=(c>=32&&c<=126)?c:'?';}};
  field(22,config.title);field(54,config.author);field(86,config.released);
  unsigned flags=(config.ntsc?2u:1u)<<2;flags|=(config.model8580?2u:1u)<<4;
  if(config.dual){flags|=(config.second8580?2u:1u)<<6;out[0x7a]=0x42;}
  be(0x76,flags);if(profile!=ExportProfile::legacy){out[0x78]=freePageStart;out[0x79]=freePageCount;}out.insert(out.end(),image.begin(),image.end());
  // The host may refine previewReleaseSeconds after compile(). Write duration
  // at export time, not while packing the musical records. Zero means loop.
  const auto ms=config.loop?0u:std::uint32_t(std::ceil(1000.*(monitor.frameCycles.size()/config.frameRate()+previewReleaseSeconds)));
  auto at=out.size()-8;for(unsigned i=0;i<4;++i){out[at+i]=uint8_t(ms>>(8*i));out[at+4+i]=uint8_t((~ms)>>(8*i));}return out;
 }
};
// Only explicit offline export/monitor requests use the deep search. The
// callbacks belong to the caller, never to the executable Program or audio thread.
struct DeepCompileOptions {
 std::function<void(unsigned)> progress;
 std::function<unsigned(const Program&)> verify; // zero = incomplete/invalid, otherwise nominal peak
 void update(unsigned percent)const{if(progress)progress(percent);}
};
// Intern ordered register records, then reuse contiguous sequences of them.
// A descriptor contains a record address, frame count and repeat count. It
// is independent of the musical state: only byte-identical writes are shared.
struct PackedFrames {
 struct Block {unsigned first,count,repeats;bool ramp=false;};
 std::vector<unsigned> pool,logical;
 std::vector<Block> blocks;
 std::vector<unsigned> sectionBlocks;
};
inline std::vector<std::vector<unsigned>> sharedSectionCuts(const std::vector<Frame>& frames,const std::vector<Section>& sections){
  const unsigned sectionCount=sections.empty()?1u:unsigned(sections.size());
  std::vector<std::vector<unsigned>> cuts(sectionCount);
  if(sectionCount>1){
   auto same=[](const Frame& a,const Frame& b){return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](Write x,Write y){return x.reg==y.reg&&x.value==y.value;});};
   std::vector<unsigned> starts(sectionCount+1);for(unsigned i=0;i<sectionCount;++i)starts[i+1]=sections[i].end;
   // Bound pairwise scanning. Prefer exact common prefix/suffix of complete
   // sections, including those with one or more differing boundary ticks.
   uint64_t budget=4000000;
   for(unsigned i=0;i<sectionCount&&budget;++i)for(unsigned j=i+1;j<sectionCount&&budget;++j){
    const unsigned ni=starts[i+1]-starts[i],nj=starts[j+1]-starts[j],n=std::min(ni,nj);if(n<32)continue;
    unsigned k=0;while(k<n&&budget){--budget;if(!same(frames[starts[i]+k],frames[starts[j]+k]))break;++k;}
    if(k>=32){if(k<ni)cuts[i].push_back(k);if(k<nj)cuts[j].push_back(k);}
    unsigned z=0;while(z<n-k&&budget){--budget;if(!same(frames[starts[i+1]-1-z],frames[starts[j+1]-1-z]))break;++z;}
    if(z>=32){if(z<ni)cuts[i].push_back(ni-z);if(z<nj)cuts[j].push_back(nj-z);}
   }
   for(auto& c:cuts){std::sort(c.begin(),c.end());c.erase(std::unique(c.begin(),c.end()),c.end());}
  }
 return cuts;
}
// Discover exact repeated phrases inside (and across) section boundaries.
// A cut is only a storage boundary; section repeat and jump semantics stay intact.
inline void discoverPhraseCuts(const std::vector<Frame>& frames,const std::vector<Section>& sections,std::vector<std::vector<unsigned>>& cuts,unsigned policy){
 std::vector<unsigned> starts{0};if(sections.empty())starts.push_back(unsigned(frames.size()));else for(auto sec:sections)starts.push_back(sec.end);
 std::vector<unsigned> keys,ends;keys.reserve(frames.size());ends.reserve(frames.size());
 std::unordered_map<std::string,unsigned> ids;std::vector<std::vector<unsigned>> positions;
 for(unsigned sec=0;sec+1<starts.size();++sec)for(unsigned i=starts[sec];i<starts[sec+1];++i){std::string key;for(auto w:frames[i]){key+=char(w.reg);key+=char(w.value);}auto [it,fresh]=ids.emplace(std::move(key),unsigned(ids.size()));if(fresh)positions.emplace_back();keys.push_back(it->second);ends.push_back(starts[sec+1]);}
 struct Match{unsigned first,second,count;};std::vector<Match> matches;uint64_t budget=12000000;
 for(unsigned i=0;i<keys.size()&&budget;++i){auto& pos=positions[keys[i]];unsigned best=0,from=0;
  auto probe=[&](unsigned j){const unsigned n=std::min({i-j,ends[j]-j,ends[i]-i});if(n<=best||n<64)return;unsigned k=0;while(k<n&&budget){--budget;if(keys[j+k]!=keys[i+k])break;++k;}if(k>best){best=k;from=j;}};
  if(!pos.empty()){probe(pos.front());for(size_t k=pos.size();k>0&&pos.size()-k<48&&budget;--k)probe(pos[k-1]);}
  pos.push_back(i);if(best>=64)matches.push_back({from,i,best});
 }
 std::stable_sort(matches.begin(),matches.end(),[](auto a,auto b){return a.count>b.count;});
 std::vector<std::pair<unsigned,unsigned>> claimed;
 auto overlaps=[&](unsigned a,unsigned b){return std::any_of(claimed.begin(),claimed.end(),[&](auto x){return a<x.second&&x.first<b;});};
 auto cut=[&](unsigned a,unsigned n){auto sec=unsigned(std::upper_bound(starts.begin(),starts.end(),a)-starts.begin()-1);if(a>starts[sec])cuts[sec].push_back(a-starts[sec]);if(a+n<starts[sec+1])cuts[sec].push_back(a+n-starts[sec]);};
 for(auto m:matches){if(claimed.size()>=24)break;
  // Start the shared block on a light tick to amortize stream setup.
  unsigned offset=0;auto weight=[&](unsigned k){return frames[m.first+k].size()*3+(m.first+k?frames[m.first+k-1].size():0)+(m.second+k?frames[m.second+k-1].size():0);};
  if(policy==2)for(unsigned k=1;k<std::min(32u,m.count-63);++k)if(weight(k)<weight(offset))offset=k;
  m.first+=offset;m.second+=offset;m.count-=offset;if(overlaps(m.first,m.first+m.count)||overlaps(m.second,m.second+m.count))continue;cut(m.first,m.count);cut(m.second,m.count);claimed.emplace_back(m.first,m.first+m.count);claimed.emplace_back(m.second,m.second+m.count);}
 for(auto& c:cuts){std::sort(c.begin(),c.end());c.erase(std::unique(c.begin(),c.end()),c.end());}
}
inline PackedFrames packFrames(const std::vector<Frame>& frames,const std::vector<Section>& sections={},bool nativeRamps=false){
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
 auto rampLength=[&](size_t at){
  if(!nativeRamps||at+4>end)return 0u;
  const auto& a=frames[at];const auto& b=frames[at+1];
  if(a.empty()||a.size()!=b.size())return 0u;
  std::array<bool,64> seen{};bool changes=false;
  for(size_t j=0;j<a.size();++j){const unsigned r=a[j].reg,local=r%32;if(r!=b[j].reg||seen[r]||(local<21&&local%7>=4)||local>=23)return 0u;seen[r]=true;changes|=a[j].value!=b[j].value;}
  if(!changes)return 0u;
  unsigned n=2;while(n<255&&at+n<end){const auto& f=frames[at+n];if(f.size()!=a.size())break;bool same=true;for(size_t j=0;j<a.size();++j)if(f[j].reg!=a[j].reg||f[j].value!=uint8_t(a[j].value+n*(unsigned(b[j].value)-unsigned(a[j].value)))){same=false;break;}if(!same)break;++n;}
  return n>=4&&n*(1+2*a.size())>2+3*a.size()+4?n:0u;
 };
 for(size_t at=0;at<frames.size();){if(at==end&&!sections.empty()){end=sections.at(++section).end;out.sectionBlocks.push_back(unsigned(out.blocks.size()));}auto [first,n]=match(at);unsigned reps=n?run(at,n):1;
  const unsigned ramp=rampLength(at);
  if(ramp>=4&&ramp>n*reps){out.blocks.push_back({unsigned(at),ramp,1,true});at+=ramp;continue;}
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
    if(at+n>=end||n==255||rampLength(at+n))break;const auto m=match(at+n);if(run(at+n,1)>4||(m.second&&bytes(at+n,m.second)>4))break;
   }while(true);
   reps=run(at,n);
  }
  out.blocks.push_back({first,n,reps});for(unsigned r=0;r<reps;++r)for(unsigned i=0;i<n;++i)out.logical.push_back(first+i);at+=size_t(n)*reps;
 }
 return out;
}
// Independent register programs: literal (1..127), affine (128..191),
// cyclic (192..255), with 16-bit extensions for long affine/cyclic runs.
// Counts are occurrences, not ticks: other registers
// and ordered gate writes may interleave without breaking a modulation.
inline std::vector<uint8_t> packRegisterStreamBasic(const std::vector<uint8_t>& values){
 const size_t n=values.size();std::vector<unsigned> cost(n+1,0),length(n),kind(n),period(n);
 // Reverse longest-match lengths for each candidate period. Even a very
 // long periodic modulation is examined in O(64*N), not rescanned from
 // every occurrence. Short alternatives remain available to the packer.
 std::array<unsigned,65> ahead{};unsigned affineAhead=0;
 for(size_t i=n;i-->0;){cost[i]=std::numeric_limits<unsigned>::max();
  auto take=[&](unsigned len,unsigned bytes,unsigned mode,unsigned p=0){if(bytes+cost[i+len]<cost[i]){cost[i]=bytes+cost[i+len];length[i]=len;kind[i]=mode;period[i]=p;}};
  for(unsigned k=1;k<=127&&i+k<=n;++k)take(k,k+1,0);
  if(i+1<n){if(i+2<n&&uint8_t(values[i+1]-values[i])==uint8_t(values[i+2]-values[i+1]))affineAhead=std::min(65535u,affineAhead+1);else affineAhead=2;
   for(unsigned k=2;k<=std::min(64u,affineAhead);++k)take(k,3,1);
   if(affineAhead>64)take(affineAhead,5,1);
  }else affineAhead=1;
  for(unsigned p=1;p<=64;++p){ahead[p]=i+p<n&&values[i]==values[i+p]?std::min(65535u,ahead[p]+1):0u;
   const unsigned kmax=std::min(65535u,p+ahead[p]);
   for(unsigned k=2*p;k<=std::min(255u,kmax);k+=p)take(k,p+2,2,p);
   const unsigned longCount=kmax-kmax%p;if(longCount>255)take(longCount,p+4,2,p);
  }
 }
 std::vector<uint8_t> out;for(size_t i=0;i<n;i+=length[i]){const auto k=length[i],p=period[i];
  if(kind[i]==0){out.push_back(uint8_t(k));out.insert(out.end(),values.begin()+i,values.begin()+i+k);}
  else if(kind[i]==1){if(k<=64)out.push_back(uint8_t(128+k-1));else{out.push_back(128);out.push_back(uint8_t(k));out.push_back(uint8_t(k>>8));}out.push_back(values[i]);out.push_back(uint8_t(values[i+1]-values[i]));}
  else {out.push_back(uint8_t(192+p-1));if(k<=255)out.push_back(uint8_t(k));else{out.push_back(0);out.push_back(uint8_t(k));out.push_back(uint8_t(k>>8));}out.insert(out.end(),values.begin()+i,values.begin()+i+p);}
 }return out;
}
// A zero tag introduces a predictive sequence: 15 shared modulo-256
// first/second differences, then packed nibble indices. Escape 15 carries
// a literal residual byte.
// A sequence restarts its accumulator at zero and consumes exactly N values.
inline std::vector<uint8_t> packRegisterStream(const std::vector<uint8_t>& values){
 auto best=packRegisterStreamBasic(values);if(values.size()<40)return best;
 std::vector<uint8_t> encoded;
 for(size_t start=0;start<values.size();){const unsigned n=unsigned(std::min<size_t>(255,values.size()-start));
  std::vector<uint8_t> candidate;
  for(unsigned prediction=1;prediction<=2;++prediction){
   std::array<unsigned,256> histogram{},order{};uint8_t prev=0,lastDelta=0;std::vector<uint8_t> residuals;
   for(unsigned j=0;j<n;++j){const auto v=values[start+j],d=uint8_t(v-prev),res=uint8_t(prediction==1?d:d-lastDelta);++histogram[res];residuals.push_back(res);prev=v;lastDelta=d;}
   for(unsigned j=0;j<256;++j)order[j]=j;
   std::sort(order.begin(),order.end(),[&](unsigned a,unsigned b){return histogram[a]!=histogram[b]?histogram[a]>histogram[b]:a<b;});
   std::array<uint8_t,256> index;index.fill(15);
   std::vector<uint8_t> trial{0,uint8_t(n),uint8_t(prediction)};for(unsigned j=0;j<15;++j){trial.push_back(uint8_t(order[j]));index[order[j]]=uint8_t(j);}
   bool high=false;auto nibble=[&](unsigned v){if(!high)trial.push_back(uint8_t(v));else trial.back()|=uint8_t(v<<4);high=!high;};
   for(auto res:residuals){const auto tag=index[res];nibble(tag);if(tag==15){nibble(res&15);nibble(res>>4);}}
   if(candidate.empty()||trial.size()<candidate.size())candidate=std::move(trial);
  }
  auto raw=packRegisterStreamBasic(std::vector<uint8_t>(values.begin()+start,values.begin()+start+n));
  const auto& chosen=candidate.size()<raw.size()?candidate:raw;encoded.insert(encoded.end(),chosen.begin(),chosen.end());start+=n;
 }return encoded.size()<best.size()?encoded:best;
}
inline std::vector<uint8_t> unpackRegisterStream(const std::vector<uint8_t>& data,std::vector<unsigned>* costs=nullptr){
 std::vector<uint8_t> out;for(size_t i=0;i<data.size();){const unsigned tag=data.at(i++);if(!tag){const unsigned n=data.at(i++),prediction=data.at(i++);const auto table=i;i+=15;bool high=false;auto nibble=[&](){const auto byte=data.at(i);if(high)++i;const unsigned v=high?byte>>4:byte&15;high=!high;return v;};uint8_t prev=0,delta=0;for(unsigned j=0;j<n;++j){const unsigned k=nibble();uint8_t res;if(k==15){const auto low=nibble();res=uint8_t(low|(nibble()<<4));}else res=data.at(table+k);delta=uint8_t(prediction==1?res:delta+res);prev=uint8_t(prev+delta);out.push_back(prev);if(costs)costs->push_back((k==15?385u:270u)+(j==0?175u:0u));}if(high)++i;}
  else if(tag<128){if(i+tag>data.size())throw std::logic_error("invalid literal stream");out.insert(out.end(),data.begin()+i,data.begin()+i+tag);if(costs)for(unsigned j=0;j<tag;++j)costs->push_back(j?135u:190u);i+=tag;}
  else if(tag<192){unsigned n=(tag&63)+1;if(tag==128){n=data.at(i++);n|=unsigned(data.at(i++))<<8;}const auto base=data.at(i++),delta=data.at(i++);if(!n)throw std::logic_error("invalid affine stream");for(unsigned j=0;j<n;++j){out.push_back(uint8_t(base+j*delta));if(costs)costs->push_back(j?135u:(tag==128?330u:265u));}}
  else {const unsigned p=(tag&63)+1;unsigned n=data.at(i++);const bool extended=!n;if(extended){n=data.at(i++);n|=unsigned(data.at(i++))<<8;}if(!n||n%p||i+p>data.size())throw std::logic_error("invalid cyclic stream");for(unsigned j=0;j<n;++j){out.push_back(data[i+j%p]);if(costs)costs->push_back(j?195u:(extended?355u:290u));}i+=p;}}
 return out;
}
// Native 6510 driver. The PSID and PRG share the same init/play routine.
// $fb/$fc record cursor, $fd pair count, $f7/$f8 descriptor cursor.
// The remaining state is private RAM in the emitted program, not zero page.
inline Program compileVariant(const Config& cfg,const std::vector<Frame>& frames,const std::vector<Section>& sections={},int loopSection=-1,bool compact=false,bool ramps=false,bool banked=false,bool fullDictionary=false,bool columns=false,unsigned columnBlockSize=255,bool phraseColumns=false,bool nativeStreams=false,bool selectiveFields=false,unsigned deepPhrases=0,const NativeMusicHints* music=nullptr,bool musicTemplates=false,bool musicCode=false,int musicPhase=-1,unsigned phaseBits=8,uint64_t phaseMask=~uint64_t(0),bool phaseMedian=false,bool phraseStreams=false){
 if(frames.empty()||frames.size()>(sections.empty()?maxSongFrames:maxArrangementFrames))throw std::invalid_argument("C64 Song frame capacity exceeded");
 for(const auto& frame:frames){if(frame.size()>126)throw std::invalid_argument("Too many writes in one C64 frame");for(auto w:frame)if(w.reg>=25&&(!cfg.dual||w.reg<32||w.reg>=57))throw std::invalid_argument("Invalid SID register");}
 if(!sections.empty()){
  unsigned prev=0;uint64_t total=0;for(auto sec:sections){if(sec.end<=prev||sec.end>frames.size()||sec.repeats<1||sec.repeats>256)throw std::invalid_argument("Invalid C64 section");total+=uint64_t(sec.end-prev)*sec.repeats;prev=sec.end;}
  if(prev!=frames.size()||loopSection>=int(sections.size())||total>maxArrangementFrames)throw std::invalid_argument("C64 arrangement exceeds host timeline capacity");
 }
 const unsigned registerCount=cfg.dual?57:25, streamCount=registerCount+1;
 const bool buffered=cfg.bufferedWrites;
 const unsigned entrySize=musicPhase>=0?7u:4u;
 if(musicPhase>=0&&(!music||(!musicCode&&!(columns&&nativeStreams))||(phaseBits<5||phaseBits>8)))throw std::invalid_argument("Source-clock programs require native layouts");
 if(musicCode&&!musicTemplates)throw std::invalid_argument("Native event code requires layouts");
 if(music&&(!buffered||compact||ramps||(columns&&musicPhase<0)))throw std::invalid_argument("Native music requires a buffered exact backend");
 unsigned scratchBytes=0;
 if(buffered)for(const auto& frame:frames)scratchBytes=std::max(scratchBytes,unsigned(frame.size()*2));
 NativeMusicPackets musicPackets;std::array<int,57> phaseTableForReg;phaseTableForReg.fill(-1);
 if(musicPhase>=0){musicPackets=makePhaseMusicPackets(frames,*music,unsigned(musicPhase),phaseBits,!columns,phaseMask,phaseMedian);for(unsigned i=0;i<musicPackets.phaseTables.size();++i)phaseTableForReg[musicPackets.phaseTables[i].reg]=int(i);}
 auto phaseValue=[&](unsigned reg,unsigned tick){if(musicPhase<0||reg>=phaseTableForReg.size()||phaseTableForReg[reg]<0)return uint8_t(0);const auto phase=(musicPackets.phaseBefore.at(tick)+musicPackets.phaseIncrement)&0xffffff;return musicPackets.phaseTables[size_t(phaseTableForReg[reg])].values[phase>>(24-phaseBits)];};
 PackedFrames packed;
 std::vector<Frame> streamShapes;std::unordered_map<std::string,unsigned> streamShapeIds;
 std::vector<unsigned> streamTags;
 struct StreamBlock {std::vector<uint8_t> shapes;std::vector<std::vector<uint8_t>> data;std::vector<NativeStream> native;std::vector<unsigned> counts;bool raw=false;};
 std::vector<StreamBlock> streamBlocks;
 if(nativeStreams&&(!buffered||!columns))throw std::invalid_argument("Native streams require buffered columns");
 struct NativeField{uint8_t kind=0,value=0;}; // 0 stream, 1 constant, 2 earlier write in this tick
 std::vector<std::vector<NativeField>> nativeFields;
 std::array<uint8_t,64> nativeStreamIds{};unsigned nativeStateCount=streamCount;std::vector<bool> usedNativeShapes;
 if(columns){
  if(!columnBlockSize||columnBlockSize>65535)throw std::invalid_argument("Invalid independent stream block length");
  // Keep the existing section repeat/jump semantics, but make each stream
  // block self-contained so a jump/repeat never inherits a stale cursor.
  for(const auto& frame:frames){std::string key;for(auto w:frame)key+=char(w.reg);auto [it,fresh]=streamShapeIds.emplace(key,unsigned(streamShapes.size()));if(fresh)streamShapes.push_back(frame);streamTags.push_back(it->second);}
  if(streamShapes.size()>128)throw std::invalid_argument("Too many independent stream shapes");
  if(nativeStreams){
   // Specialize each ordered shape, not just each register. Constants and
   // equal earlier occurrences become native instructions with no stream
   // data, even when a register is written more than once in a tick.
   struct FieldProof{bool constant=true;std::vector<unsigned> sources;};
   std::vector<std::vector<FieldProof>> proof(streamShapes.size());nativeFields.resize(streamShapes.size());
   for(unsigned i=0;i<streamShapes.size();++i){const auto& shape=streamShapes[i];proof[i].resize(shape.size());nativeFields[i].resize(shape.size());
    for(unsigned j=0;j<shape.size();++j)for(unsigned k=0;k<j;++k)if(shape[k].value==shape[j].value)proof[i][j].sources.push_back(k);}
   for(unsigned t=0;t<frames.size();++t){const auto id=streamTags[t];const auto& frame=frames[t];for(unsigned j=0;j<frame.size();++j){auto& p=proof[id][j];p.constant=p.constant&&frame[j].value==streamShapes[id][j].value;
    p.sources.erase(std::remove_if(p.sources.begin(),p.sources.end(),[&](unsigned k){return frame[k].value!=frame[j].value;}),p.sources.end());}}
   for(unsigned i=0;i<streamShapes.size();++i)for(unsigned j=0;j<streamShapes[i].size();++j){const auto& p=proof[i][j];if(p.constant)nativeFields[i][j]={1,streamShapes[i][j].value};else if(!p.sources.empty())nativeFields[i][j]={2,uint8_t(p.sources.front())};}
   if(selectiveFields){
    // Preserve uniform occurrence cadence for continuous frequency/PWM/
    // cutoff recurrences unless every occurrence can be folded away.
    std::array<bool,64> dynamic{};for(unsigned i=0;i<streamShapes.size();++i)for(unsigned j=0;j<streamShapes[i].size();++j)if(!nativeFields[i][j].kind)dynamic[streamShapes[i][j].reg]=true;
    for(unsigned i=0;i<streamShapes.size();++i)for(unsigned j=0;j<streamShapes[i].size();++j){const unsigned r=streamShapes[i][j].reg,local=r%32;const bool mod=local==21||local==22||(local<21&&local%7<4);if(mod&&dynamic[r])nativeFields[i][j]={};}
   }
  }

  // Split almost-identical Song bodies at the boundary where their ordered
  // writes diverge (e.g. a different hard-restart preparation). All chunks
  // remain inside their original section, so section repeats/jumps are unchanged.
  const unsigned sectionCount=sections.empty()?1u:unsigned(sections.size());
  auto cuts=phraseColumns?sharedSectionCuts(frames,sections):std::vector<std::vector<unsigned>>(sectionCount);
  if(deepPhrases)discoverPhraseCuts(frames,sections,cuts,deepPhrases);
  if(nativeStreams){unsigned begin=0;for(unsigned sec=0;sec<sectionCount;++sec){const unsigned end=sections.empty()?unsigned(frames.size()):sections[sec].end;
    if(end-begin>=32&&frames[begin].size()>=16){unsigned k=1;while(k<8&&frames[begin+k].size()>=16)++k;cuts[sec].push_back(k);std::sort(cuts[sec].begin(),cuts[sec].end());cuts[sec].erase(std::unique(cuts[sec].begin(),cuts[sec].end()),cuts[sec].end());}begin=end;}}
  unsigned begin=0;for(unsigned sec=0;sec<sectionCount;++sec){const unsigned end=sections.empty()?unsigned(frames.size()):sections[sec].end;packed.sectionBlocks.push_back(unsigned(packed.blocks.size()));
   for(unsigned start=begin;start<end;){unsigned count=std::min(columnBlockSize,end-start);
    if(phraseColumns){auto cut=std::upper_bound(cuts[sec].begin(),cuts[sec].end(),start-begin);if(cut!=cuts[sec].end())count=std::min(count,begin+*cut-start);}packed.blocks.push_back({start,count,1,true});StreamBlock block;block.data.resize(streamCount);std::vector<std::vector<uint8_t>> values(registerCount);
    for(unsigned k=0;k<count;++k){block.shapes.push_back(uint8_t(streamTags[start+k]));for(unsigned j=0;j<frames[start+k].size();++j){const auto w=frames[start+k][j];if(!nativeStreams||nativeFields[streamTags[start+k]][j].kind==0)values[w.reg].push_back(uint8_t(w.value-phaseValue(w.reg,start+k)));}}
    if(nativeStreams){
     block.native.resize(streamCount);block.counts.resize(streamCount);values.push_back(block.shapes);
     size_t estimate=3,rawSize=3;for(unsigned r=0;r<streamCount;++r)if(!values[r].empty()){block.counts[r]=unsigned(values[r].size());block.native[r]=packNativeStream(values[r],phraseStreams);block.data[r]=nativeStreamKey(block.native[r]);estimate+=8+block.native[r].size();}
     for(unsigned k=0;k<count;++k)rawSize+=1+2*frames[start+k].size();
     // A few boundary frames are cheaper as ordinary pairs; avoid
     // starting twenty independent machines for a single restart tick.
     block.raw=rawSize<=estimate||count<8;
    }else{for(unsigned r=0;r<registerCount;++r)block.data[r]=packRegisterStream(values[r]);block.data[registerCount]=packRegisterStream(block.shapes);}
    streamBlocks.push_back(std::move(block));start+=count;
   }begin=end;
  }
  if(nativeStreams){std::array<bool,64> active{};usedNativeShapes.assign(streamShapes.size(),false);for(const auto& block:streamBlocks)if(!block.raw){for(unsigned r=0;r<streamCount;++r)if(block.counts[r])active[r]=true;for(auto tag:block.shapes)usedNativeShapes[tag]=true;}
   nativeStateCount=0;nativeStreamIds.fill(255);for(unsigned r=0;r<streamCount;++r)if(active[r])nativeStreamIds[r]=uint8_t(nativeStateCount++);if(!nativeStateCount)throw std::invalid_argument("No native occurrence programs");}
 }else packed=packFrames(frames,sections,ramps);
 if(music&&!columns){
  if(musicPhase>=0){std::vector<Frame> symbols;symbols.reserve(frames.size());
   for(const auto& packet:musicPackets.packets){Frame f;for(unsigned i=0;i<packet[0];++i)f.push_back({packet[1+2*i],packet[2+2*i]});symbols.push_back(std::move(f));}
   packed=packFrames(symbols,sections,false);std::vector<std::vector<uint8_t>> pool;for(auto i:packed.pool)pool.push_back(musicPackets.packets[i]);musicPackets.packets=std::move(pool);
  }else musicPackets=makeNativeMusicPackets(frames,packed.pool,*music);
  if(!musicPackets.noteOps&&!musicPackets.instrumentOps&&!musicPackets.phaseOps)throw std::invalid_argument("No reusable musical operands");
  if(musicTemplates){specializeNativeMusicPackets(musicPackets);if(musicPackets.templates.empty()&&musicPhase<0)throw std::invalid_argument("No reusable musical event layout");}
 }
 struct Shape {std::vector<unsigned> members;std::vector<Write> first;std::vector<bool> constant;unsigned saving=0;};
 std::vector<Shape> shapes;std::unordered_map<std::string,unsigned> shapeIds;
 std::vector<int> tags(packed.pool.size(),-1);std::vector<unsigned> chosen;
 if(compact){
  for(unsigned i=0;i<packed.pool.size();++i){const auto& f=frames[packed.pool[i]];if(f.empty())continue;std::string key;bool safe=true;for(auto w:f){const unsigned r=w.reg%32;if((r<21&&r%7>=4)||r>=23){safe=false;break;}key+=char(w.reg);}if(!safe&&!fullDictionary)continue;
   if(!safe){key.clear();for(auto w:f)key+=char(w.reg);}
   auto [it,inserted]=shapeIds.emplace(key,unsigned(shapes.size()));if(inserted){Shape sh;sh.first=f;sh.constant.assign(f.size(),true);shapes.push_back(std::move(sh));}auto& sh=shapes[it->second];sh.members.push_back(i);for(size_t j=0;j<f.size();++j)if(f[j].value!=sh.first[j].value)sh.constant[j]=false;
  }
  for(unsigned i=0;i<shapes.size();++i){auto& sh=shapes[i];const unsigned n=unsigned(sh.first.size()),c=unsigned(std::count(sh.constant.begin(),sh.constant.end(),true));const unsigned gross=unsigned(sh.members.size())*(n+c),cost=3+n+c;if(gross>cost){sh.saving=gross-cost;chosen.push_back(i);}}
  std::sort(chosen.begin(),chosen.end(),[&](unsigned a,unsigned b){return shapes[a].saving==shapes[b].saving?a<b:shapes[a].saving>shapes[b].saving;});if(chosen.size()>127)chosen.resize(127);
  for(unsigned i=0;i<chosen.size();++i)for(auto member:shapes[chosen[i]].members)tags[member]=int(i);
 }
 const bool dictionary=!chosen.empty();const bool nativeRamp=!columns&&std::any_of(packed.blocks.begin(),packed.blocks.end(),[](auto b){return b.ramp;});
 Program p;p.independentStreams=columns||music;p.nativeOccurrencePrograms=nativeStreams;p.nativeMusicPrograms=music!=nullptr;p.nativePhasePrograms=musicPhase>=0;if(music&&!columns)p.streamFrames=frames;p.config=cfg;p.arranged=!sections.empty();if(p.arranged)p.config.loop=loopSection>=0;auto& a=p.image;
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
 enum Var{blockLo,blockHi,blockCount,left,reps,tickLo,tickHi,sectionRepeat,tempIndex,scratchIndex,tempReg,shapePtrLo,shapePtrHi,leftHi,streamNew,queueReady,queueSavedY,streamRaw,bitResult,bitCount,readerY,musicPhaseLo,musicPhaseMid,musicPhaseHi,varCount};
 std::array<std::vector<size_t>,varCount> fix;
 auto variable=[&](unsigned op,Var v){emit({op});fix[v].push_back(a.size());word(0);};
 emit({0x0b,0x08,10,0,0x9e,'2','0','6','1',0,0,0});
 emit({0x78,0xa9,0x35,0x85,0x01,0xa9,0});emit({0x20});auto initPatch=a.size();word(0);
 if(cfg.projectMode!=Config::ProjectMode::gameRaster){abs(0xad,0xd011);emit({0x29,0xef});abs(0x8d,0xd011);}
 if(cfg.projectMode==Config::ProjectMode::musicCia){emit({0xa9,0});abs(0x8d,0xd015);abs(0x8d,0xd01a);abs(0x8d,0xd020);abs(0x8d,0xd021);}
 auto wait=pc();
 if(cfg.usesCia()){abs(0xad,0xdc0d);emit({0x29,1});branch(0xf0,wait);}
 else if(cfg.projectMode==Config::ProjectMode::gameRaster){abs(0xad,0xd011);branch(0x10,wait);auto wrap=pc();abs(0xad,0xd011);branch(0x30,wrap);}
 else {abs(0xad,0xd011);branch(0x30,wait);abs(0xad,0xd012);branch(0xd0,wait);}
 emit({0x20});auto playPatch=a.size();word(0);
 if(!cfg.usesCia()&&cfg.projectMode!=Config::ProjectMode::gameRaster){auto leave=pc();abs(0xad,0xd012);branch(0xf0,leave);}abs(0x4c,wait);
 p.init=uint16_t(pc());patchWord(initPatch,p.init);
 if(cfg.usesCia()){emit({0x20});auto core=a.size();word(0);emitCiaTimer(cfg,emit);emit({0x60});patchWord(core,pc());}
 emit({0xa9,0,0xa2,24});auto clear=pc();abs(0x9d,0xd400);if(cfg.dual)abs(0x9d,0xd420);emit({0xca});branch(0x10,clear);
 std::vector<size_t> scratchFix,doneFix,stageCalls;size_t initPrefetch=0,playPrefetch=0;
 if(buffered){emit({0xa9,0});variable(0x8d,tickLo);variable(0x8d,tickHi);}
 size_t resetCall=0;
 if(buffered){emit({0x20});resetCall=a.size();word(0);emit({0x4c});initPrefetch=a.size();word(0);}
 const auto reset=pc();if(buffered)patchWord(resetCall,reset);emit({0xa9});auto dataLo=a.size();emit({0,0x85,0xf7,0xa9});auto dataHi=a.size();emit({0,0x85,0xf8,0xa9,0});
 for(auto v:{left,reps})variable(0x8d,v);if(!buffered){variable(0x8d,tickLo);variable(0x8d,tickHi);}if(columns){variable(0x8d,leftHi);variable(0x8d,streamNew);}if(!sections.empty())variable(0x8d,sectionRepeat);if(musicCode)variable(0x8d,shapePtrHi);
 if(musicPhase>=0){unsigned shift=0;for(auto v:{musicPhaseLo,musicPhaseMid,musicPhaseHi}){emit({0xa9,uint8_t(musicPackets.phaseInitial>>shift)});variable(0x8d,v);shift+=8;}}
 emit({0x60});
 p.play=uint16_t(pc());patchWord(playPatch,p.play);
 if(buffered){
  // The hardware writer runs BEFORE any data-dependent decoding or banking.
  // One ordered pair per iteration, including repeated writes to one register.
  variable(0xad,queueReady);auto haveFrame=forward(0xd0);emit({0x60});patchBranch(haveFrame);
  variable(0xad,scratchIndex);auto noWrites=forward(0xf0);emit({0xa0,0});
  const auto output=pc();emit({0xb9});scratchFix.push_back(a.size());word(0);emit({0xaa,0xc8,0xb9});scratchFix.push_back(a.size());word(0);emit({0xea});abs(0x9d,0xd400);emit({0xc8});variable(0xcc,scratchIndex);branch(0xd0,output);
  patchBranch(noWrites);variable(0xee,tickLo);auto noCarry=forward(0xd0);variable(0xee,tickHi);patchBranch(noCarry);
  emit({0x4c});playPrefetch=a.size();word(0);
  patchWord(initPrefetch,pc());patchWord(playPrefetch,pc());
  emit({0x08,0xd8,0x20});const auto binaryBody=a.size();word(0);emit({0x28,0x60});patchWord(binaryBody,pc());
 }
 if(banked){ // Preserve $01 and the caller's interrupt status; BASIC off, KERNAL and I/O on.
  emit({0x08,0x78,0xa5,0x01,0x48,0x29,0xfe,0x09,0x06,0x85,0x01,0x20});auto body=a.size();word(0);
  emit({0x68,0x85,0x01,0x28,0x60});patchWord(body,pc());
 }
 if(buffered){emit({0xa9,0});variable(0x8d,queueReady);variable(0x8d,scratchIndex);}
 variable(0xad,left);if(columns)variable(0x0d,leftHi);size_t active=0,repeat=0;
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
  patchBranch(lastRepeat);emit({0x18,0xa5,0xf7,0x69,entrySize,0x85,0xf7,0x90,2,0xe6,0xf8});abs(0x4c,newBlock);
 }
 patchBranch(nonEnd);variable(0x8d,blockCount);emit({0xc8,0xb1,0xf7});variable(0x8d,reps);
 emit({0xa0,0,0xb1,0xf7});variable(0x8d,blockLo);emit({0xc8,0xb1,0xf7});variable(0x8d,blockHi);
 if(musicPhase>=0){emit({0xa0,4});for(auto v:{musicPhaseLo,musicPhaseMid,musicPhaseHi}){emit({0xb1,0xf7});variable(0x8d,v);emit({0xc8});}}
 emit({0x18,0xa5,0xf7,0x69,entrySize,0x85,0xf7,0x90,2,0xe6,0xf8});
 if(sections.empty())patchBranch(repeat);else patchWord(repeat,pc());variable(0xad,blockCount);variable(0x8d,left);variable(0xad,blockLo);emit({0x85,0xfb});variable(0xad,blockHi);emit({0x85,0xfc});if(columns){emit({0xa9,1});variable(0x8d,streamNew);}
 if(sections.empty())patchBranch(active);else patchWord(active,pc());
 if(musicPhase>=0){emit({0x18});unsigned shift=0;for(auto v:{musicPhaseLo,musicPhaseMid,musicPhaseHi}){variable(0xad,v);emit({0x69,uint8_t(musicPackets.phaseIncrement>>shift)});variable(0x8d,v);shift+=8;}}
 // The original raw-pair decoder remains for all timing-sensitive writes.
 std::vector<size_t> dictionaryFix;size_t rampDispatch=0,dictDispatch=0;
 auto writePair=[&](){if(buffered){emit({0x20});stageCalls.push_back(a.size());word(0);}else abs(0x9d,0xd400);};
 std::vector<size_t> rampStateFix;std::array<std::vector<size_t>,6> musicTableFix;std::vector<size_t> musicLayoutFix;std::vector<unsigned> musicRoutineAddresses;std::vector<std::pair<size_t,unsigned>> musicScratchFix;std::vector<std::pair<size_t,std::vector<uint8_t>>> musicStaticQueues;std::vector<size_t> phaseRegFix,phasePointerFix,phaseStreamPointerFix;std::vector<std::pair<size_t,unsigned>> phaseValueFix;
 if(!columns){
 if(dictionary||nativeRamp){emit({0xa0,0,0xb1,0xfb});if(dictionary){emit({0x10,3,0x4c});dictDispatch=a.size();word(0);}if(nativeRamp){emit({0xc9,127,0xd0,3,0x4c});rampDispatch=a.size();word(0);}}
 if(musicTemplates){
  auto jump=[&](){emit({0x4c});auto at=a.size();word(0);return at;};
  auto call=[&](){emit({0x20});auto at=a.size();word(0);return at;};
  emit({0xa0,0,0xb1,0xfb,0x30,3});auto toRaw=jump();
  // Packet tag >=128 selects a reusable musical event layout. Advance
  // the source cursor past the tag; the template owns its own Y cursor.
  size_t directJump=0,layoutCall=0,layoutDone=0;
  if(musicCode){
   emit({0x0a,0xaa,0xbd});musicLayoutFix.push_back(a.size());word(0);emit({0x8d});const auto lo=a.size();word(0);emit({0xbd});musicLayoutFix.push_back(a.size());word(0);emit({0x8d});const auto hi=a.size();word(0);
   emit({0xe6,0xfb,0xd0,2,0xe6,0xfc});directJump=jump();patchWord(lo,loadAddress+directJump);patchWord(hi,loadAddress+directJump+1);
  }else{
  emit({0x0a,0xaa,0xbd});musicLayoutFix.push_back(a.size());word(0);emit({0x85,0xf9,0xbd});musicLayoutFix.push_back(a.size());word(0);emit({0x85,0xfa,0xe6,0xfb,0xd0,2,0xe6,0xfc,0xb1,0xf9,0x85,0xfd,0xc8});
  const auto layoutLoop=pc();emit({0xb1,0xf9,0xaa,0xc8,0xb1,0xf9});auto dynamic=forward(0xf0);
  emit({0xc8,0xb1,0xf9,0xc8});auto operandReady=jump();patchBranch(dynamic);emit({0xc8,0xc8});variable(0x8c,shapePtrLo);emit({0xa0,0,0xb1,0xfb,0xe6,0xfb,0xd0,2,0xe6,0xfc});variable(0xac,shapePtrLo);patchWord(operandReady,pc());layoutCall=call();emit({0xc6,0xfd});branch(0xd0,layoutLoop);layoutDone=jump();
  }
  patchWord(toRaw,pc());if(musicCode){emit({0x48,0xa9,0});variable(0x8d,shapePtrHi);emit({0x68});}emit({0x85,0xfd,0xc8,0xc9,0});auto empty=forward(0xf0);
  const auto rawLoop=pc();emit({0xb1,0xfb,0xaa,0xc8,0xb1,0xfb,0xc8});auto rawCall=call();emit({0xc6,0xfd});branch(0xd0,rawLoop);patchBranch(empty);
  emit({0x98,0x18,0x65,0xfb,0x85,0xfb,0x90,2,0xe6,0xfc});auto rawDone=jump();
  // Shared native operand dispatch: X=operation, A=operand. Preserve
  // the raw/template cursor Y, and stage every write in its original order.
  patchWord(rawCall,pc());if(layoutCall)patchWord(layoutCall,pc());size_t phaseCall=0;if(musicPhase>=0){emit({0xe0,57,0xd0,3});phaseCall=jump();}emit({0x48,0x8a,0xc9,64});auto literal=forward(0x90);emit({0xc9,128});auto notNote=forward(0xb0);
  auto pairRoutine=[&](unsigned table){emit({0x29,63,0xaa});variable(0x8c,tempIndex);emit({0x68,0xa8,0xb9});musicTableFix[table].push_back(a.size());word(0);writePair();emit({0xe8,0xb9});musicTableFix[table+1].push_back(a.size());word(0);writePair();variable(0xac,tempIndex);emit({0x60});};
  if(!musicPackets.notes.empty())pairRoutine(0);else emit({0x68,0x60});patchBranch(notNote);emit({0xc9,192});auto envelope=forward(0xb0);if(!musicPackets.instruments.empty())pairRoutine(2);else emit({0x68,0x60});patchBranch(envelope);if(!musicPackets.instruments.empty())pairRoutine(4);else emit({0x68,0x60});
  patchBranch(literal);emit({0x68});writePair();emit({0x60});
  if(phaseCall){patchWord(phaseCall,pc());emit({0xaa,0xbd});phaseRegFix.push_back(a.size());word(0);variable(0x8d,tempReg);emit({0x8a,0x0a,0xaa,0xbd});phasePointerFix.push_back(a.size());word(0);emit({0x8d});const auto lo=a.size();word(0);emit({0xbd});phasePointerFix.push_back(a.size());word(0);emit({0x8d});const auto hi=a.size();word(0);
   variable(0xad,musicPhaseHi);for(unsigned shift=phaseBits;shift<8;++shift)emit({0x4a});emit({0xaa,0xbd});const auto operand=a.size();word(0);patchWord(lo,loadAddress+operand);patchWord(hi,loadAddress+operand+1);variable(0xae,tempReg);writePair();emit({0x60});}
  std::vector<size_t> nativeDone;
  if(musicCode){
   // Each distinct ordered event layout is compiled to actual 6510 code.
   // Direct absolute stores fill the same page-safe ordered SID queue.
   // There is no per-operation interpreter in this path. Static instrument
   // bytes are cached in the queue, changing operands index shared musical tables.
   for(unsigned id=0;id<musicPackets.templates.size();++id){const auto& t=musicPackets.templates[id];
    if(a.size()>16000)throw std::invalid_argument("Native layout code budget exceeded");
    musicRoutineAddresses.push_back(pc());std::vector<uint8_t> baseQueue;unsigned out=0;
    struct Dynamic{unsigned token,offset;};std::vector<Dynamic> dynamic;std::vector<std::pair<unsigned,unsigned>> phaseDynamic;
    for(unsigned j=0;j<t[0];++j){const unsigned token=t[1+3*j],kind=token>>6,reg=token&63;const bool fixed=t[2+3*j]!=0;const unsigned v=t[3+3*j];
     if(token==57){if(!fixed)throw std::logic_error("Phase table ID must be fixed in a native layout");baseQueue.push_back(musicPackets.phaseTables.at(v).reg);baseQueue.push_back(0);phaseDynamic.emplace_back(v,out+1);out+=2;continue;}
     baseQueue.push_back(uint8_t(reg));baseQueue.push_back(0);
     if(kind){baseQueue.push_back(uint8_t(reg+1));baseQueue.push_back(0);}
     if(fixed){if(!kind)baseQueue[out+1]=uint8_t(v);else{const unsigned table=(kind-1)*2;
      baseQueue[out+1]=uint8_t(kind==1?musicPackets.notes.at(v)&255:musicPackets.instruments.at(v)[table-2]);baseQueue[out+3]=uint8_t(kind==1?musicPackets.notes.at(v)>>8:musicPackets.instruments.at(v)[table-1]);}}
     else dynamic.push_back({token,out});out+=kind?4:2;
    }
    // The writer only reads the queue. Reuse its static bytes on consecutive
    // uses of the same layout, even across a repeat or section boundary.
    // Init and every raw packet invalidate the tag before decoding.
    emit({0xa9,128+id});variable(0xcd,shapePtrHi);auto already=forward(0xf0);variable(0x8d,shapePtrHi);emit({0xa0,0});const auto copy=pc();emit({0xb9});const auto staticFix=a.size();word(0);emit({0x99});scratchFix.push_back(a.size());word(0);emit({0xc8,0xc0,out});branch(0xd0,copy);patchBranch(already);
    musicStaticQueues.emplace_back(staticFix,std::move(baseQueue));emit({0xa0,0});
    auto store=[&](unsigned offset){emit({0x8d});musicScratchFix.emplace_back(a.size(),offset);word(0);};
    if(!phaseDynamic.empty()){variable(0xad,musicPhaseHi);for(unsigned shift=phaseBits;shift<8;++shift)emit({0x4a});emit({0xaa});for(auto [id,offset]:phaseDynamic){emit({0xbd});phaseValueFix.emplace_back(a.size(),id);word(0);store(offset);}}
    for(auto d:dynamic){const unsigned kind=d.token>>6;emit({0xb1,0xfb,0xc8});if(!kind){store(d.offset+1);continue;}const unsigned table=(kind-1)*2;
     emit({0xaa,0xbd});musicTableFix[table].push_back(a.size());word(0);store(d.offset+1);emit({0xbd});musicTableFix[table+1].push_back(a.size());word(0);store(d.offset+3);
    }
    emit({0xa9,out});variable(0x8d,scratchIndex);emit({0x98,0x18,0x65,0xfb,0x85,0xfb,0x90,2,0xe6,0xfc});nativeDone.push_back(jump());
   }
  }
  if(layoutDone)patchWord(layoutDone,pc());patchWord(rawDone,pc());for(auto pos:nativeDone)patchWord(pos,pc());
 }else{
 emit({0xa0,0,0xb1,0xfb,0x85,0xfd,0xc8,0xc9,0});auto empty=forward(0xf0);
 const auto loop=pc();
 if(music){
  // Decode one semantic operation. Preserve Y (packet cursor) while the
  // selected native note/instrument routine reads its shared operand table.
  emit({0xb1,0xfb,0xc8,0xaa,0xc9,64});auto raw=forward(0x90);
  emit({0xc9,128});auto notNote=forward(0xb0);
  std::vector<size_t> pairDone;
  auto pairRoutine=[&](unsigned table){emit({0x29,63,0xaa,0xb1,0xfb,0xc8});variable(0x8c,tempIndex);emit({0xa8,0xb9});musicTableFix[table].push_back(a.size());word(0);writePair();emit({0xe8,0xb9});musicTableFix[table+1].push_back(a.size());word(0);writePair();variable(0xac,tempIndex);emit({0x4c});pairDone.push_back(a.size());word(0);};
  if(!musicPackets.notes.empty())pairRoutine(0);else{emit({0x4c});pairDone.push_back(a.size());word(0);}
  patchBranch(notNote);emit({0xc9,192});auto envelope=forward(0xb0);
  if(!musicPackets.instruments.empty())pairRoutine(2);else{emit({0x4c});pairDone.push_back(a.size());word(0);}
  patchBranch(envelope);if(!musicPackets.instruments.empty())pairRoutine(4);else{emit({0x4c});pairDone.push_back(a.size());word(0);}
  patchBranch(raw);emit({0xb1,0xfb});writePair();emit({0xc8});for(auto at:pairDone)patchWord(at,pc());
  emit({0xc6,0xfd,0xf0,3});abs(0x4c,loop);
 }else{emit({0xb1,0xfb,0xaa,0xc8,0xb1,0xfb});writePair();emit({0xc8,0xc6,0xfd});branch(0xd0,loop);}
 patchBranch(empty);emit({0x98,0x18,0x65,0xfb,0x85,0xfb,0x90,2,0xe6,0xfc});
 }
 if(dictionary||nativeRamp){emit({0x4c});doneFix.push_back(a.size());word(0);}
 if(dictionary){patchWord(dictDispatch,pc());
  // 128..254: ordered register template. High-bit entries are constants.
  emit({0x0a,0xaa,0xbd});dictionaryFix.push_back(a.size());word(0);emit({0x85,0xf9,0xbd});dictionaryFix.push_back(a.size());word(0);emit({0x85,0xfa});
  emit({0xa0,0,0xb1,0xf9,0x85,0xfd,0xe6,0xfb,0xd0,2,0xe6,0xfc,0xc8});
  if(fullDictionary){ // Stage pairs before performing hardware writes. This keeps the original pair order and nominal spacing.
   for(auto i:chosen)scratchBytes=std::max(scratchBytes,unsigned(shapes[i].first.size()*2));
   emit({0xa9,0});variable(0x8d,scratchIndex);
   const auto dloop=pc();emit({0xb1,0xf9,0xc8});variable(0x8d,tempReg);variable(0x8c,tempIndex);
   variable(0xac,scratchIndex);emit({0x29,127,0x99});scratchFix.push_back(a.size());word(0);emit({0xc8});variable(0x8c,scratchIndex);
   variable(0xad,tempReg);auto constant=forward(0x30);
   emit({0xa0,0,0xb1,0xfb,0xe6,0xfb,0xd0,2,0xe6,0xfc,0x4c});const auto store=a.size();word(0);
   patchBranch(constant);variable(0xac,tempIndex);emit({0xb1,0xf9,0xc8});variable(0x8c,tempIndex);
   patchWord(store,pc());variable(0xac,scratchIndex);emit({0x99});scratchFix.push_back(a.size());word(0);emit({0xc8});variable(0x8c,scratchIndex);
   variable(0xac,tempIndex);emit({0xc6,0xfd});branch(0xd0,dloop);
   if(!buffered){emit({0xa0,0,0xb1,0xf9,0x85,0xfd});const auto output=pc();emit({0xb9});scratchFix.push_back(a.size());word(0);emit({0xaa,0xc8,0xb9});scratchFix.push_back(a.size());word(0);emit({0xea});abs(0x9d,0xd400);emit({0xc8,0xc6,0xfd});branch(0xd0,output);}
  }else{
  const auto dloop=pc();emit({0xb1,0xf9,0xc8,0xaa});auto constant=forward(0x30);
  variable(0x8c,tempIndex);emit({0xa0,0,0xb1,0xfb,0xe6,0xfb,0xd0,2,0xe6,0xfc});variable(0xac,tempIndex);emit({0x4c});const auto writeFix=a.size();word(0);
  patchBranch(constant);emit({0x8a,0x29,127,0xaa,0xb1,0xf9,0xc8});patchWord(writeFix,pc());writePair();emit({0xc6,0xfd});branch(0xd0,dloop);
  }
  emit({0x4c});doneFix.push_back(a.size());word(0);
 }
 if(nativeRamp){patchWord(rampDispatch,pc());
  // One descriptor = a byte-affine sequence. Initialise on its first tick,
  // then add deltas in private RAM; no multiplication or per-tick data.
  variable(0xad,left);variable(0xcd,blockCount);auto subsequent=forward(0xd0);
  emit({0xa9,1});auto setFlag=forward(0xd0);patchBranch(subsequent);emit({0xa9,0});patchBranch(setFlag);variable(0x8d,tempIndex);
  emit({0xa0,1,0xb1,0xfb,0x85,0xfd,0xc8});const auto rloop=pc();emit({0xb1,0xfb,0xaa,0xc8});variable(0xad,tempIndex);auto advance=forward(0xf0);
  emit({0xb1,0xfb,0xc8,0xc8});emit({0x4c});auto storeFix=a.size();word(0);
  patchBranch(advance);emit({0xc8,0xbd});rampStateFix.push_back(a.size());word(0);emit({0x18,0x71,0xfb,0xc8});patchWord(storeFix,pc());
  emit({0x9d});rampStateFix.push_back(a.size());word(0);writePair();emit({0xc6,0xfd});branch(0xd0,rloop);
 }
 } // original decoder
 std::array<std::vector<size_t>,12> streamFix;

 std::vector<size_t> streamShapeFix,nativeIdFix;size_t nativeShapeCountFix=0;
 std::vector<uint8_t> nativePool;std::vector<unsigned> nativeShapeOffsets;std::vector<std::vector<unsigned>> nativePayloadOffsets;
 if(nativeStreams){
  // Immutable byte spans may overlap or be substrings even when their
  // native programs have different modes, biases, or loop positions.
  // Keep the address/length metadata separate from the pooled bytes.
  struct Span{std::vector<uint8_t> bytes;unsigned* offset;};std::vector<Span> spans;
  nativeShapeOffsets.resize(streamShapes.size());nativePayloadOffsets.resize(streamBlocks.size());
  for(unsigned i=0;i<streamShapes.size();++i)if(usedNativeShapes[i]){std::vector<uint8_t> bytes;for(unsigned j=0;j<streamShapes[i].size();++j){const auto w=streamShapes[i][j];const auto field=nativeFields[i][j];bytes.push_back(uint8_t(w.reg|(field.kind==1?128u:field.kind==2?64u:0u)));if(field.kind)bytes.push_back(uint8_t(field.kind==1?field.value:2u*field.value+1));}spans.push_back({std::move(bytes),&nativeShapeOffsets[i]});}
  for(unsigned b=0;b<streamBlocks.size();++b){const auto& block=streamBlocks[b];nativePayloadOffsets[b].resize(streamCount);if(block.raw)continue;for(unsigned r=0;r<streamCount;++r)if(block.counts[r]){const auto& ns=block.native[r];auto bytes=ns.table;bytes.insert(bytes.end(),ns.bytes.begin(),ns.bytes.end());bytes.insert(bytes.end(),ns.escapes.begin(),ns.escapes.end());spans.push_back({std::move(bytes),&nativePayloadOffsets[b][r]});}}
  std::stable_sort(spans.begin(),spans.end(),[](const auto& x,const auto& y){return x.bytes.size()>y.bytes.size();});
  // Bounded exact substring search. For large/irregular songs, interning
  // remains useful without repeatedly scanning an unbounded pool.
  uint64_t budget=24000000;std::unordered_map<std::string,unsigned> exact;
  for(auto& span:spans){if(span.bytes.empty()){*span.offset=0;continue;}std::string key(span.bytes.begin(),span.bytes.end());if(auto it=exact.find(key);it!=exact.end()){*span.offset=it->second;continue;}
   size_t found=nativePool.size(),overlap=0;const auto work=uint64_t(nativePool.size())*std::min<size_t>(span.bytes.size(),16);
   if(work<=budget){budget-=work;const auto it=std::search(nativePool.begin(),nativePool.end(),span.bytes.begin(),span.bytes.end());if(it!=nativePool.end())found=size_t(it-nativePool.begin());}
   if(found==nativePool.size()){for(size_t n=std::min({nativePool.size(),span.bytes.size()-1,size_t(256)});n>0;--n)if(std::equal(nativePool.end()-n,nativePool.end(),span.bytes.begin())){overlap=n;break;}found-=overlap;nativePool.insert(nativePool.end(),span.bytes.begin()+overlap,span.bytes.end());}
   *span.offset=unsigned(found);exact.emplace(std::move(key),unsigned(found));
  }
 }
 if(columns&&!nativeStreams){
  enum State{ptrLo,ptrHi,remain,mode,value,delta,period,phase,tableLo,tableHi,predictOrder,remainHi};
  auto state=[&](unsigned op,State v){emit({op});streamFix[v].push_back(a.size());word(0);};
  auto jsr=[&](){emit({0x20});auto at=a.size();word(0);return at;};
  // At block entry, load stream cursors, reset per-register counters,
  // and set shape cursor. Header: 16-bit tick count, then sparse register/pointer triples
  // (buffered) or legacy dense lo/hi pairs, including the shape stream.
  variable(0xad,streamNew);auto already=forward(0xf0);emit({0xa9,0});variable(0x8d,streamNew);
  emit({0xa0,0,0xb1,0xfb});variable(0x8d,left);emit({0xc8,0xb1,0xfb});variable(0x8d,leftHi);
  if(buffered){ // Sparse block header: only initialise streams actually consumed in this block.
   emit({0xc8,0xb1,0xfb,0x85,0xfd,0xc8});const auto setup=pc();emit({0xb1,0xfb,0xaa,0xc8,0xb1,0xfb});state(0x9d,ptrLo);emit({0xc8,0xb1,0xfb});state(0x9d,ptrHi);emit({0xc8,0xa9,0});state(0x9d,remain);state(0x9d,remainHi);emit({0xc6,0xfd});branch(0xd0,setup);
  }else{emit({0xa2,0,0xc8});const auto setup=pc();emit({0xb1,0xfb});state(0x9d,ptrLo);emit({0xc8,0xb1,0xfb});state(0x9d,ptrHi);emit({0xc8,0xa9,0});state(0x9d,remain);state(0x9d,remainHi);emit({0xe8,0xe0,streamCount});branch(0xd0,setup);}
  patchBranch(already);
  // Shape sequence is itself an independent register program.
  emit({0xa2,registerCount});auto shapeValue=jsr();emit({0x0a,0xaa});
  emit({0xbd});streamShapeFix.push_back(a.size());word(0);variable(0x8d,shapePtrLo);emit({0x85,0xf9,0xbd});streamShapeFix.push_back(a.size());word(0);variable(0x8d,shapePtrHi);emit({0x85,0xfa,0xa0,0,0xb1,0xf9,0x85,0xfd});
  // Empty shape skips all hardware writes. Otherwise stage pairs and emit
  // them with the same nominal spacing as the legacy staged dictionary.
  emit({0xc9,0,0xd0,3,0x4c});auto skip=a.size();word(0);
  emit({0xa9,1});variable(0x8d,tempIndex);emit({0xa9,0});variable(0x8d,scratchIndex);
  const auto gather=pc();variable(0xad,shapePtrLo);emit({0x85,0xf9});variable(0xad,shapePtrHi);emit({0x85,0xfa});variable(0xac,tempIndex);emit({0xb1,0xf9,0xaa});variable(0xee,tempIndex);
  variable(0xac,scratchIndex);emit({0x99});scratchFix.push_back(a.size());word(0);emit({0xc8});variable(0x8c,scratchIndex);
  auto getValue=jsr();variable(0xac,scratchIndex);emit({0x99});scratchFix.push_back(a.size());word(0);emit({0xc8});variable(0x8c,scratchIndex);emit({0xc6,0xfd});branch(0xd0,gather);
  if(!buffered){variable(0xad,shapePtrLo);emit({0x85,0xf9});variable(0xad,shapePtrHi);emit({0x85,0xfa,0xa0,0,0xb1,0xf9,0x85,0xfd});
  const auto output=pc();emit({0xb9});scratchFix.push_back(a.size());word(0);emit({0xaa,0xc8,0xb9});scratchFix.push_back(a.size());word(0);emit({0xea});abs(0x9d,0xd400);emit({0xc8,0xc6,0xfd});branch(0xd0,output);}
  emit({0x4c});doneFix.push_back(a.size());word(0);
  // getValue(X=SID register): consume one value from its private stream.
  // The affine path updates an accumulator, while cyclic tables rewind
  // on period boundaries. Both preserve the exact ordered write stream.
  patchWord(getValue,pc());patchWord(shapeValue,pc());state(0xbd,ptrLo);emit({0x85,0xf9});state(0xbd,ptrHi);emit({0x85,0xfa});state(0xbd,remain);state(0x1d,remainHi);emit({0xf0,3,0x4c});auto ready=a.size();word(0);
  std::vector<size_t> readCalls;auto read=[&](){readCalls.push_back(jsr());};
  read();state(0x9d,mode);emit({0xc9,0});auto normal=forward(0xd0);
  read();state(0x9d,remain);read();state(0x9d,predictOrder);emit({0xa5,0xf9});state(0x9d,tableLo);emit({0xa5,0xfa});state(0x9d,tableHi);
  emit({0x18,0xa5,0xf9,0x69,15,0x85,0xf9,0x90,2,0xe6,0xfa,0xa9,0});state(0x9d,value);state(0x9d,delta);state(0x9d,phase);emit({0x4c});auto readyPredict=a.size();word(0);
  patchBranch(normal);emit({0xc9,128});auto notLiteral=forward(0xb0);state(0x9d,remain);emit({0x4c});auto readyLiteral=a.size();word(0);
  patchBranch(notLiteral);emit({0xc9,192});auto cyclic=forward(0xb0);
  emit({0xc9,128});auto shortAffine=forward(0xd0);read();state(0x9d,remain);read();state(0x9d,remainHi);emit({0x4c});auto affineSetup=a.size();word(0);patchBranch(shortAffine);emit({0x29,63,0x18,0x69,1});state(0x9d,remain);patchWord(affineSetup,pc());read();state(0x9d,value);read();state(0x9d,delta);state(0xbd,value);emit({0x38});state(0xfd,delta);state(0x9d,value);emit({0x4c});auto readyAffine=a.size();word(0);
  patchBranch(cyclic);emit({0x29,63,0x18,0x69,1});state(0x9d,period);state(0x9d,phase);read();state(0x9d,remain);emit({0xc9,0});auto shortCycle=forward(0xd0);read();state(0x9d,remain);read();state(0x9d,remainHi);patchBranch(shortCycle);
  patchWord(ready,pc());patchWord(readyLiteral,pc());patchWord(readyAffine,pc());patchWord(readyPredict,pc());
  state(0xbd,mode);emit({0xd0,3,0x4c});auto predict=a.size();word(0);emit({0xc9,128});auto literal=forward(0x90);emit({0xc9,192});auto useCycle=forward(0xb0);
  state(0xbd,value);emit({0x18});state(0x7d,delta);state(0x9d,value);emit({0x4c});auto valueReady=a.size();word(0);
  patchBranch(literal);read();emit({0x4c});auto literalDone=a.size();word(0);
  patchBranch(useCycle);read();emit({0x48});state(0xde,phase);auto phaseReady=forward(0xd0);state(0xbd,remainHi);auto rewind=forward(0xd0);state(0xbd,remain);emit({0xc9,1});auto phaseFinal=forward(0xf0);patchBranch(rewind);
  state(0xbd,period);state(0x9d,phase);emit({0xa5,0xf9,0x38});state(0xfd,period);emit({0x85,0xf9,0xb0,2,0xc6,0xfa});
  patchBranch(phaseFinal);patchBranch(phaseReady);emit({0x68});
  emit({0x4c});auto cyclicDone=a.size();word(0);
  patchWord(predict,pc());std::vector<size_t> nibbleCalls;auto nibble=[&](){nibbleCalls.push_back(jsr());};
  nibble();emit({0xc9,15});auto lookup=forward(0xd0);
  nibble();variable(0x8d,tempReg);nibble();emit({0x0a,0x0a,0x0a,0x0a});variable(0x0d,tempReg);emit({0x4c});auto predictorStore=a.size();word(0);
  patchBranch(lookup);emit({0xa8,0xa5,0xf9,0x48,0xa5,0xfa,0x48});state(0xbd,tableLo);emit({0x85,0xf9});state(0xbd,tableHi);emit({0x85,0xfa,0xb1,0xf9});variable(0x8d,tempReg);emit({0x68,0x85,0xfa,0x68,0x85,0xf9});variable(0xad,tempReg);
  patchWord(predictorStore,pc());emit({0x48});state(0xbd,predictOrder);emit({0xc9,2});auto firstOrder=forward(0xd0);emit({0x68,0x18});state(0x7d,delta);emit({0x4c});auto integrate=a.size();word(0);patchBranch(firstOrder);emit({0x68});patchWord(integrate,pc());state(0x9d,delta);emit({0x18});state(0x7d,value);state(0x9d,value);
  patchWord(valueReady,pc());patchWord(literalDone,pc());patchWord(cyclicDone,pc());emit({0x48});state(0xbd,remain);auto remainNoBorrow=forward(0xd0);state(0xde,remainHi);patchBranch(remainNoBorrow);state(0xde,remain);emit({0xa5,0xf9});state(0x9d,ptrLo);emit({0xa5,0xfa});state(0x9d,ptrHi);emit({0x68,0x60});
  for(auto at:nibbleCalls)patchWord(at,pc());state(0xbd,phase);auto high=forward(0xd0);read();state(0x9d,period);emit({0xa9,1});state(0x9d,phase);state(0xbd,period);emit({0x29,15,0x60});patchBranch(high);emit({0xa9,0});state(0x9d,phase);state(0xbd,period);emit({0x4a,0x4a,0x4a,0x4a,0x60});
  for(auto at:readCalls)patchWord(at,pc());emit({0xa0,0,0xb1,0xf9,0xe6,0xf9,0xd0,2,0xe6,0xfa,0x60});
  patchWord(skip,pc());
  for(const auto& shape:streamShapes)scratchBytes=std::max(scratchBytes,unsigned(shape.size()*2));
 }

 if(nativeStreams){
  const bool hasPhrases=std::any_of(streamBlocks.begin(),streamBlocks.end(),[](const auto& b){return !b.raw&&std::any_of(b.native.begin(),b.native.end(),[](const auto& n){return (n.mode&15)==7;});});
  enum State{ptrLo,ptrHi,mode,auxLo,auxHi,endLo,endHi,bits,value,delta,phase};
  auto state=[&](unsigned op,State v){emit({op});streamFix[v].push_back(a.size());word(0);};
  auto jsr=[&](){emit({0x20});auto at=a.size();word(0);return at;};
  auto jmp=[&](){emit({0x4c});auto at=a.size();word(0);return at;};
  // Block header: 16-bit duration, active stream count. Zero denotes a
  // short raw-pair block. Otherwise each entry carries the prelinked
  // native program's mode, payload, table/loop and end addresses.
  variable(0xad,streamNew);emit({0xd0,3});auto already=jmp();emit({0xa9,0});variable(0x8d,streamNew);
  emit({0xa0,0,0xb1,0xfb});variable(0x8d,left);emit({0xc8,0xb1,0xfb});variable(0x8d,leftHi);emit({0xc8,0xb1,0xfb,0x85,0xfd});
  emit({0x18,0xa5,0xfb,0x69,3,0x85,0xfb,0x90,2,0xe6,0xfc,0xa5,0xfd});auto columnSetup=forward(0xd0);
  emit({0xa9,1});variable(0x8d,streamRaw);auto rawSetupDone=jmp();
  patchBranch(columnSetup);emit({0xa9,0});variable(0x8d,streamRaw);
  const auto setup=pc();emit({0xa0,0,0xb1,0xfb,0xaa});
  for(auto v:{mode,ptrLo,ptrHi,auxLo,auxHi,endLo,endHi}){emit({0xc8,0xb1,0xfb});state(0x9d,v);}
  emit({0xa9,128});state(0x9d,bits);emit({0xa9,0});state(0x9d,value);state(0x9d,delta);state(0x9d,phase);
  emit({0x18,0xa5,0xfb,0x69,8,0x85,0xfb,0x90,2,0xe6,0xfc,0xc6,0xfd});branch(0xd0,setup);
  patchWord(already,pc());patchWord(rawSetupDone,pc());
  variable(0xad,streamRaw);auto nonRaw=forward(0xf0);
  emit({0xa0,0,0xb1,0xfb,0x85,0xfd,0xc8,0xc9,0});auto emptyRaw=forward(0xf0);
  const auto rawLoop=pc();emit({0xb1,0xfb,0xaa,0xc8,0xb1,0xfb});writePair();emit({0xc8,0xc6,0xfd});branch(0xd0,rawLoop);
  patchBranch(emptyRaw);emit({0x98,0x18,0x65,0xfb,0x85,0xfb,0x90,2,0xe6,0xfc});doneFix.push_back(jmp());
  patchBranch(nonRaw);
  // Ordered shape index is a native stream as well. Keep the hardware
  // writer and its 28-cycle spacing unchanged, including duplicate writes.
  emit({0xa2,nativeStreamIds[registerCount]});auto shapeValue=jsr();emit({0xaa,0xbd});nativeShapeCountFix=a.size();word(0);emit({0x85,0xfd,0x8a,0x0a,0xaa});
  emit({0xbd});streamShapeFix.push_back(a.size());word(0);emit({0x8d});auto shapeLo=a.size();word(0);emit({0x8d});auto extraLo=a.size();word(0);emit({0xbd});streamShapeFix.push_back(a.size());word(0);emit({0x8d});auto shapeHi=a.size();word(0);emit({0x8d});auto extraHi=a.size();word(0);emit({0xa5,0xfd});
  emit({0xc9,0,0xd0,3});doneFix.push_back(jmp());
  emit({0xa9,0});variable(0x8d,tempIndex);
  const auto gather=pc();variable(0xac,tempIndex);emit({0xb9});patchWord(shapeLo,pc());patchWord(shapeHi,pc()+1);word(0);emit({0xaa,0x29,63});variable(0xee,tempIndex);
  variable(0xac,scratchIndex);emit({0x99});scratchFix.push_back(a.size());word(0);emit({0xc8});variable(0x8c,scratchIndex);
  // Constants and aliases are shape instructions. The latter read an
  // already staged value (not a final register snapshot).
  emit({0x8a,0x29,192});auto own=forward(0xf0);emit({0x8a,0x48});variable(0xac,tempIndex);emit({0xb9});const auto extraOperand=pc();word(0);patchWord(extraLo,extraOperand);patchWord(extraHi,extraOperand+1);variable(0xee,tempIndex);emit({0xa8,0x68});auto constant=forward(0x30);emit({0xb9});scratchFix.push_back(a.size());word(0);auto aliasReady=jmp();patchBranch(constant);emit({0x98});auto constantReady=jmp();
  patchBranch(own);emit({0xbd});nativeIdFix.push_back(a.size());word(0);emit({0xaa});auto getValue=jsr();
  if(musicPhase>=0){ // residual + exact source-clock prediction for this stream
   emit({0x48,0xbd});phaseStreamPointerFix.push_back(a.size());word(0);auto noPhase=forward(0xf0);emit({0x85,0xfa,0xbd});phaseStreamPointerFix.push_back(a.size());word(0);emit({0x85,0xf9});variable(0xad,musicPhaseHi);for(unsigned shift=phaseBits;shift<8;++shift)emit({0x4a});emit({0xa8,0x68,0x18,0x71,0xf9,0x4c});const auto done=a.size();word(0);patchBranch(noPhase);emit({0x68});patchWord(done,pc());
  }
  patchWord(aliasReady,pc());patchWord(constantReady,pc());
  // Patch both indexed shape-read operands from the same table entry.
  // The first operand is already updated at dispatch; update the second
  // with the same two bytes before entering the gather loop.
  variable(0xac,scratchIndex);emit({0x99});scratchFix.push_back(a.size());word(0);emit({0xc8});variable(0x8c,scratchIndex);emit({0xc6,0xfd});if(musicPhase>=0){emit({0xf0,3});abs(0x4c,gather);}else branch(0xd0,gather);doneFix.push_back(jmp());
  // X=stream. Only its mode-specific arithmetic runs. No count/tag decoder
  // on the hot path: a periodic raw program simply rewinds its pointer.
  patchWord(getValue,pc());patchWord(shapeValue,pc());state(0xbd,ptrLo);emit({0x85,0xf9});state(0xbd,ptrHi);emit({0x85,0xfa});state(0xbd,mode);emit({0x29,15});auto packed=forward(0xd0);
  std::vector<size_t> readCalls,bitCalls;auto read=[&](){readCalls.push_back(jsr());};auto readBits=[&](){bitCalls.push_back(jsr());};
  emit({0xa0,0,0xb1,0xf9,0x48});state(0xfe,ptrLo);auto noCarry=forward(0xd0);state(0xfe,ptrHi);patchBranch(noCarry);state(0xbd,ptrLo);state(0xdd,endLo);auto noRewindLo=forward(0xd0);state(0xbd,ptrHi);state(0xdd,endHi);auto noRewindHi=forward(0xd0);state(0xbd,auxLo);state(0x9d,ptrLo);state(0xbd,auxHi);state(0x9d,ptrHi);patchBranch(noRewindHi);patchBranch(noRewindLo);auto rawIntegrate=jmp();
  patchBranch(packed);size_t phraseCall=0;if(hasPhrases){emit({0xc9,7,0xd0,3});phraseCall=jmp();}emit({0xa8,0xc9,4});auto not4=forward(0xd0);
  state(0xbd,phase);auto lowNibble=forward(0xd0);read();state(0x9d,bits);emit({0xa9,1});state(0x9d,phase);state(0xbd,bits);emit({0x4a,0x4a,0x4a,0x4a});auto lookup4=jmp();
  patchBranch(lowNibble);emit({0xa9,0});state(0x9d,phase);state(0xbd,bits);emit({0x29,15});auto lookupLow=jmp();
  patchBranch(not4);emit({0xc9,2});auto not2=forward(0xd0);state(0xbd,phase);auto haveTwo=forward(0xd0);read();state(0x9d,bits);emit({0xa9,4});state(0x9d,phase);patchBranch(haveTwo);state(0xbd,bits);state(0x1e,bits);state(0x1e,bits);emit({0x4a,0x4a,0x4a,0x4a,0x4a,0x4a});state(0xde,phase);auto lookup2=jmp();
  patchBranch(not2);readBits();patchWord(lookup4,pc());patchWord(lookupLow,pc());patchWord(lookup2,pc());emit({0x48});state(0xbd,mode);auto full=forward(0x30);emit({0x29,15,0xa8,0x68,0xd9});const auto maskFix=a.size();word(0);auto lookup=forward(0xd0);
  // Escape literals live in a separate side stream. Codes never lose
  // alignment, so the fast nibble/2-bit readers work even with escapes.
  state(0xbd,endLo);emit({0x85,0xfb});state(0xbd,endHi);emit({0x85,0xfc,0xa0,0,0xb1,0xfb,0x48});state(0xfe,endLo);auto escapeCarry=forward(0xd0);state(0xfe,endHi);patchBranch(escapeCarry);emit({0x68});auto escaped=jmp();patchBranch(full);emit({0x68});patchBranch(lookup);emit({0xa8});state(0xbd,mode);emit({0x29,64});auto dictionary=forward(0xf0);emit({0x98,0x18});state(0x7d,auxLo);auto biased=jmp();patchBranch(dictionary);state(0xbd,auxLo);emit({0x85,0xfb});state(0xbd,auxHi);emit({0x85,0xfc,0xb1,0xfb});
  patchWord(biased,pc());patchWord(escaped,pc());emit({0x48,0xa5,0xf9});state(0x9d,ptrLo);emit({0xa5,0xfa});state(0x9d,ptrHi);patchWord(rawIntegrate,pc());
  state(0xbd,mode);emit({0x29,0x30});auto noOrder=forward(0xf0);emit({0xc9,0x20});auto noSecond=forward(0xd0);emit({0x68,0x18});state(0x7d,delta);state(0x9d,delta);emit({0x48});patchBranch(noSecond);
  emit({0x68,0x18});state(0x7d,value);auto store=jmp();patchBranch(noOrder);emit({0x68});patchWord(store,pc());state(0x9d,value);emit({0x60});
  if(hasPhrases){patchWord(phraseCall,pc());state(0xbd,phase);auto havePhrase=forward(0xd0);
   read();state(0x9d,phase);read();emit({0x18});state(0x7d,endLo);state(0x9d,auxLo); // low offset + dictionary base
   // Read preserves carry, so the high-byte addition includes low-byte carry.
   read();state(0x7d,endHi);state(0x9d,auxHi);emit({0xa5,0xf9});state(0x9d,ptrLo);emit({0xa5,0xfa});state(0x9d,ptrHi);
   patchBranch(havePhrase);state(0xbd,auxLo);emit({0x85,0xf9});state(0xbd,auxHi);emit({0x85,0xfa,0xa0,0,0xb1,0xf9,0x48});state(0xfe,auxLo);auto noCarryPhrase=forward(0xd0);state(0xfe,auxHi);patchBranch(noCarryPhrase);state(0xde,phase);abs(0x4c,unsigned(a[rawIntegrate])|(unsigned(a[rawIntegrate+1])<<8));
  }
  // MSB-first sentinel bit reader. ASL consumes the next bit; when only
  // the sentinel remains, refill and ROL in that sentinel. Read preserves C.
  for(auto at:bitCalls)patchWord(at,pc());emit({0xa9,0});variable(0x8d,bitResult);const auto bitLoop=pc();state(0x1e,bits);auto haveBit=forward(0xd0);read();emit({0x2a});state(0x9d,bits);patchBranch(haveBit);variable(0x2e,bitResult);emit({0x88});branch(0xd0,bitLoop);variable(0xad,bitResult);emit({0x60});
  for(auto at:readCalls)patchWord(at,pc());variable(0x8c,readerY);emit({0xa0,0,0xb1,0xf9,0xe6,0xf9,0xd0,2,0xe6,0xfa});variable(0xac,readerY);emit({0x60});
  patchWord(maskFix,pc());emit({0,1,3,7,15,31,63,127});
 }

 for(auto pos:doneFix)patchWord(pos,pc());
 if(columns){variable(0xad,left);auto noBorrow=forward(0xd0);variable(0xce,leftHi);patchBranch(noBorrow);variable(0xce,left);variable(0xad,left);variable(0x0d,leftHi);}else variable(0xce,left);auto more=forward(0xd0);variable(0xce,reps);patchBranch(more);
 if(buffered){emit({0xa9,1});variable(0x8d,queueReady);}else{variable(0xee,tickLo);auto noCarry=forward(0xd0);variable(0xee,tickHi);patchBranch(noCarry);}emit({0x60});
 if(!stageCalls.empty()){
  // A=value, X=register, Y=decoder cursor. Restore Y, keep X, A is scratch.
  for(auto pos:stageCalls)patchWord(pos,pc());variable(0x8c,queueSavedY);variable(0xac,scratchIndex);emit({0xc8,0x99});scratchFix.push_back(a.size());word(0);emit({0x88,0x8a,0x99});scratchFix.push_back(a.size());word(0);emit({0xc8,0xc8});variable(0x8c,scratchIndex);variable(0xac,queueSavedY);emit({0x60});
 }
 for(unsigned v=0;v<unsigned(varCount);++v){if(fix[v].empty())continue;if(v==tickLo)p.tickAddress=uint16_t(pc());for(auto pos:fix[v])patchWord(pos,pc());emit({0});}
 if(!scratchFix.empty()){
  // No indexed read can cross a page: nominal interval is independent of buffer placement.
  if(buffered&&(pc()&255u)+scratchBytes>256)a.resize(a.size()+256-(pc()&255u),0);
  for(auto pos:scratchFix)patchWord(pos,pc());for(auto [pos,offset]:musicScratchFix)patchWord(pos,pc()+offset);a.resize(a.size()+scratchBytes,0);
 }
 if(nativeRamp){for(auto pos:rampStateFix)patchWord(pos,pc());a.resize(a.size()+(cfg.dual?57:25),0);}
 if(dictionary){const auto base=pc();patchWord(dictionaryFix[0],base);patchWord(dictionaryFix[1],base+1);const auto tbl=a.size();a.resize(a.size()+2*chosen.size(),0);
  for(unsigned i=0;i<chosen.size();++i){patchWord(tbl+i*2,pc());p.templateAddresses.push_back(pc());const auto& sh=shapes[chosen[i]];emit({unsigned(sh.first.size())});for(size_t j=0;j<sh.first.size();++j){emit({unsigned(sh.first[j].reg)|(sh.constant[j]?128u:0u)});if(sh.constant[j])emit({sh.first[j].value});}}
 }
 unsigned nativePoolBase=0;
 if(columns){for(auto& refs:streamFix){if(nativeStreams&&refs.empty())continue;for(auto at:refs)patchWord(at,pc());a.resize(a.size()+(nativeStreams?nativeStateCount:streamCount),0);}
  if(nativeStreams){for(auto at:nativeIdFix)patchWord(at,pc());a.insert(a.end(),nativeStreamIds.begin(),nativeStreamIds.begin()+registerCount);patchWord(nativeShapeCountFix,pc());for(unsigned i=0;i<streamShapes.size();++i)emit({unsigned(streamShapes[i].size())});}
  const auto base=pc();patchWord(streamShapeFix[0],base);patchWord(streamShapeFix[1],base+1);const auto tbl=a.size();a.resize(a.size()+2*streamShapes.size(),0);
  if(nativeStreams){nativePoolBase=pc();for(unsigned i=0;i<streamShapes.size();++i)if(usedNativeShapes[i])patchWord(tbl+i*2,nativePoolBase+nativeShapeOffsets[i]);a.insert(a.end(),nativePool.begin(),nativePool.end());}
  else for(unsigned i=0;i<streamShapes.size();++i){patchWord(tbl+i*2,pc());emit({unsigned(streamShapes[i].size())});for(auto w:streamShapes[i])emit({w.reg});}
 }
 if(musicPhase>=0){
  size_t pointerAt=0,streamHiAt=0,streamLoAt=0;
  if(columns){patchWord(phaseStreamPointerFix.at(0),pc());streamHiAt=a.size();a.resize(a.size()+nativeStateCount,0);patchWord(phaseStreamPointerFix.at(1),pc());streamLoAt=a.size();a.resize(a.size()+nativeStateCount,0);}
  else{for(auto at:phaseRegFix)patchWord(at,pc());for(const auto& t:musicPackets.phaseTables)emit({t.reg});const auto ptr=pc();patchWord(phasePointerFix.at(0),ptr);patchWord(phasePointerFix.at(1),ptr+1);pointerAt=a.size();a.resize(a.size()+2*musicPackets.phaseTables.size(),0);}
  std::map<std::vector<uint8_t>,unsigned> sharedPhase;
  for(unsigned i=0;i<musicPackets.phaseTables.size();++i){const auto& t=musicPackets.phaseTables[i];if(columns&&nativeStreamIds[t.reg]==255)continue;const auto& bytes=t.values;auto [it,fresh]=sharedPhase.emplace(bytes,pc());
   if(columns){const auto id=nativeStreamIds[t.reg];a[streamHiAt+id]=uint8_t(it->second>>8);a[streamLoAt+id]=uint8_t(it->second);}
   else{patchWord(pointerAt+2*i,it->second);for(auto [fix,id]:phaseValueFix)if(id==i)patchWord(fix,it->second);}if(fresh)a.insert(a.end(),bytes.begin(),bytes.end());}
 }
 if(musicCode){for(const auto& [pos,bytes]:musicStaticQueues){patchWord(pos,pc());a.insert(a.end(),bytes.begin(),bytes.end());}}
 if(musicTemplates){const auto base=pc();patchWord(musicLayoutFix.at(0),base);patchWord(musicLayoutFix.at(1),base+1);const auto tbl=a.size();a.resize(a.size()+2*musicPackets.templates.size(),0);for(unsigned i=0;i<musicPackets.templates.size();++i){if(musicCode)patchWord(tbl+i*2,musicRoutineAddresses.at(i));else{patchWord(tbl+i*2,pc());const auto& t=musicPackets.templates[i];a.insert(a.end(),t.begin(),t.end());}}}
 if(music&&!columns){for(unsigned t=0;t<6;++t){if(musicTableFix[t].empty())continue;for(auto at:musicTableFix[t])patchWord(at,pc());if(t<2){for(auto n:musicPackets.notes)emit({uint8_t(n>>(8*t))});}else for(const auto& instrument:musicPackets.instruments)emit({instrument[t-2]});}}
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
 a.resize(a.size()+entries.size()*entrySize+entrySize,0);
 std::vector<unsigned> addr;addr.reserve(packed.pool.size());
 for(unsigned i=0;i<packed.pool.size();++i){addr.push_back(pc());const auto& f=frames[packed.pool[i]];if(music&&!columns){const auto& packet=musicPackets.packets[i];a.insert(a.end(),packet.begin(),packet.end());}else if(tags[i]<0){emit({unsigned(f.size())});for(auto w:f)emit({w.reg,w.value});}else{emit({128u+unsigned(tags[i])});const auto& sh=shapes[chosen[size_t(tags[i])]];for(size_t j=0;j<f.size();++j)if(!sh.constant[j])emit({f[j].value});}}
 std::unordered_map<std::string,unsigned> sharedStreams,sharedBlocks;std::vector<unsigned> streamFrameCycles;
 std::vector<unsigned> rampAddresses(packed.blocks.size());for(unsigned i=0;i<packed.blocks.size();++i){const auto& b=packed.blocks[i];if(!b.ramp)continue;rampAddresses[i]=pc();
  if(columns){const auto& block=streamBlocks[i];const auto header=a.size();
   // Intern complete block headers as well as their streams. Include all
   // lengths and positions in the key: identical bytes alone do not imply
   // identical occurrence programs or duration.
   std::string blockKey;auto addSize=[&](size_t n){for(unsigned b=0;b<4;++b)blockKey+=char(n>>(8*b));};
   if(phraseColumns){addSize(b.count);blockKey+=char(block.raw);if(nativeStreams&&block.raw){for(unsigned k=0;k<b.count;++k){const auto& frame=frames[b.first+k];blockKey+=char(frame.size());for(auto w:frame){blockKey+=char(w.reg);blockKey+=char(w.value);}}}else for(const auto& bytes:block.data){addSize(bytes.size());blockKey.append(bytes.begin(),bytes.end());}}
   bool writeBlock=true;if(phraseColumns){auto [it,fresh]=sharedBlocks.emplace(std::move(blockKey),pc());writeBlock=fresh;rampAddresses[i]=it->second;}
   unsigned activeStreams=0;for(const auto& bytes:block.data)if(!bytes.empty())++activeStreams;
   if(nativeStreams){
    if(writeBlock){
     emit({b.count&255,b.count>>8,block.raw?0u:activeStreams});
     if(block.raw){for(unsigned k=0;k<b.count;++k){const auto& frame=frames[b.first+k];emit({unsigned(frame.size())});for(auto w:frame)emit({w.reg,w.value});}}
     else{const auto entriesAt=a.size();a.resize(a.size()+8*activeStreams,0);size_t pos=entriesAt;
      for(unsigned r=0;r<streamCount;++r){if(block.data[r].empty())continue;const auto& ns=block.native[r];const unsigned address=nativePoolBase+nativePayloadOffsets[i][r];
       a[pos++]=nativeStreamIds[r];a[pos++]=ns.mode;patchWord(pos,address+unsigned(ns.table.size()));pos+=2;
       patchWord(pos,(ns.mode&64)?unsigned(ns.base):address+(ns.mode&15?0u:ns.loop));pos+=2;patchWord(pos,(ns.mode&15)==7?address:ns.mode&15?address+unsigned(ns.table.size()+ns.bytes.size()):address+unsigned(ns.size()));pos+=2;
      }
     }
    }
    if(block.raw){for(unsigned k=0;k<b.count;++k){const auto& frame=frames[b.first+k];p.streamFrames.push_back(frame);streamFrameCycles.push_back(300+100*unsigned(frame.size())+(k==0?130u:0u));}}
    else{std::vector<std::vector<uint8_t>> decoded(streamCount);std::vector<std::vector<unsigned>> costs(streamCount);std::vector<unsigned> cursors(streamCount);
     for(unsigned r=0;r<streamCount;++r)decoded[r]=unpackNativeStream(block.native[r],block.counts[r],&costs[r]);
     unsigned tick=0;
     for(auto tag:decoded[registerCount]){Frame frame;unsigned cycles=230+costs[registerCount].at(tick)+(tick==0?activeStreams*120+190:0);
      for(unsigned j=0;j<streamShapes.at(tag).size();++j){const auto w=streamShapes[tag][j];const auto field=nativeFields[tag][j];uint8_t v;if(field.kind){v=field.kind==1?field.value:frame.at(field.value).value;cycles+=95;}else{const auto k=cursors[w.reg]++;v=uint8_t(decoded[w.reg].at(k)+phaseValue(w.reg,b.first+tick));cycles+=100+costs[w.reg].at(k)+(musicPhase>=0?55u:0u);}frame.push_back({w.reg,v});}
      const auto& original=frames[b.first+tick];if(frame.size()!=original.size()||!std::equal(frame.begin(),frame.end(),original.begin(),[](Write x,Write y){return x.reg==y.reg&&x.value==y.value;}))throw std::logic_error("Native occurrence program changed SID trace");
      p.streamFrames.push_back(std::move(frame));streamFrameCycles.push_back(cycles);++tick;
     }
     for(unsigned r=0;r<registerCount;++r)if(cursors[r]!=decoded[r].size())throw std::logic_error("Unused native stream data");
    }
    continue;
   }
   if(writeBlock){a.resize(a.size()+2+(buffered?1+activeStreams*3:streamCount*2),0);patchWord(header,b.count);
   if(buffered)a[header+2]=uint8_t(activeStreams);
   size_t cursor=header+(buffered?3:2);
   for(unsigned r=0;r<streamCount;++r){const auto& bytes=block.data[r];if(buffered&&bytes.empty())continue;if(buffered)a[cursor++]=uint8_t(r);
    std::string key(bytes.begin(),bytes.end());auto [it,fresh]=sharedStreams.emplace(std::move(key),pc());patchWord(cursor,it->second);cursor+=2;if(fresh)a.insert(a.end(),bytes.begin(),bytes.end());}}
   // Decode the actual compressed register programs independently for host diagnostics.
   std::vector<std::vector<uint8_t>> decoded(streamCount);std::vector<std::vector<unsigned>> costs(streamCount);std::vector<unsigned> cursors(registerCount);
   for(unsigned r=0;r<streamCount;++r)decoded[r]=unpackRegisterStream(block.data[r],&costs[r]);
   unsigned tick=0;for(auto tag:decoded[registerCount]){Frame frame;unsigned cycles=340+costs[registerCount].at(tick)+(tick==0?(buffered?activeStreams*58+120:streamCount*48+100):0);
    for(auto w:streamShapes[tag]){const auto j=cursors[w.reg]++;frame.push_back({w.reg,decoded[w.reg].at(j)});cycles+=110+costs[w.reg].at(j);}
    streamFrameCycles.push_back(cycles);p.streamFrames.push_back(std::move(frame));++tick;}
   for(unsigned r=0;r<registerCount;++r)if(cursors[r]!=decoded[r].size())throw std::logic_error("Unused register stream data");
   continue;
  }
  const auto& f=frames[b.first];const auto& next=frames[b.first+1];emit({127,unsigned(f.size())});for(size_t j=0;j<f.size();++j)emit({f[j].reg,f[j].value,uint8_t(next[j].value-f[j].value)}); }
 std::vector<unsigned> cyclesByFrame;std::vector<unsigned> addressesByFrame,stepsByFrame;
 size_t f=0;for(size_t e=0;e<entries.size();++e){const auto& entry=entries[e];const size_t off=table+entrySize*e;
  if(entry.block<0){patchWord(off,loadAddress+table+entrySize*sectionEntries.at(size_t(entry.target)));a[off+3]=uint8_t(entry.repeat);continue;}
  const auto& block=packed.blocks[size_t(entry.block)];patchWord(off,block.ramp?rampAddresses[size_t(entry.block)]:addr[block.first]);a[off+2]=columns?1:uint8_t(block.count);a[off+3]=uint8_t(block.repeats);if(musicPhase>=0){const unsigned phase=musicPackets.phaseBefore.at(f);for(unsigned j=0;j<3;++j)a[off+4+j]=uint8_t(phase>>(8*j));}
  for(unsigned r=0;r<block.repeats;++r)for(unsigned k=0;k<block.count;++k,++f){const unsigned address=block.ramp?rampAddresses[size_t(entry.block)]:addr[block.first+k];addressesByFrame.push_back(address);stepsByFrame.push_back((columns||music)?f:(block.ramp?k:0));const unsigned n=unsigned(frames[f].size()),base=address&255u;
   unsigned cycles=(k==0?(r==0?128u:48u):8u)+2+5+3+2+2+(n?2:3);
   for(unsigned i=0;i<n;++i){cycles+=5+2+2+5+5+2+5+(i+1<n?3:2);if(base+1+2*i>=256)++cycles;if(base+2+2*i>=256)++cycles;}
   cycles+=2+2+3+3+((base+1+2*n>=256)?7:3)+6+(k+1==block.count?8:3)+6+8+6;
   // Conservative upper bounds for the new decoders, including page crossings.
   if(dictionary||nativeRamp)cycles+=24;
   if(music&&!columns)cycles=260+(musicTemplates&&!musicCode?145:100)*n;
   if(columns)cycles=streamFrameCycles.at(f);else if(block.ramp)cycles=300+65*n;else if(tags[block.first+k]>=0)cycles=fullDictionary?350+135*n:300+75*n;
   if(f==0&&cfg.loop)cycles+=48;
   if(!sections.empty())cycles+=8; // long dispatch branches
   if(banked)cycles+=50;
   if(buffered){const bool staged=columns||(!block.ramp&&tags[block.first+k]>=0&&fullDictionary); // old staged estimate already contains its writer
    if(!staged)cycles+=46*n; // staging helper including JSR/RTS
    cycles+=60; // ready/reset and binary arithmetic wrapper overhead
   }
   cyclesByFrame.push_back(cycles);
  }
 }
 if(sections.empty()){p.recordAddresses=std::move(addressesByFrame);p.recordSteps=std::move(stepsByFrame);p.monitor.frameCycles=std::move(cyclesByFrame);}
 else {unsigned begin=0;for(unsigned i=0;i<sections.size();++i){const auto sec=sections[i];if(int(i)==loopSection)p.loopFrame=unsigned(p.monitor.frameCycles.size());
  for(unsigned r=0;r<sec.repeats;++r)for(unsigned k=begin;k<sec.end;++k){p.recordAddresses.push_back(addressesByFrame[k]);p.recordSteps.push_back(stepsByFrame[k]);p.monitor.frameCycles.push_back(cyclesByFrame[k]+(k==begin?240:0));}begin=sec.end;}
 }

 if(buffered){ // The cost of Play(f) is output(f) plus preparation(f+1).
  const auto decode=p.monitor.frameCycles;
  for(size_t i=0;i<decode.size();++i){const auto next=i+1<decode.size()?i+1:(p.config.loop?p.loopFrame:decode.size());
   p.monitor.frameCycles[i]=80+32*unsigned(p.writesAt(i).size())+(next<decode.size()?decode[next]:240u);
  }
  // Init also prefetches, but is not part of the per-frame Play budget.
 }
 for(auto cycles:p.monitor.frameCycles)p.monitor.peakCycles=std::max(p.monitor.peakCycles,cycles);
 p.recordAddresses.push_back(pc());p.recordSteps.push_back((columns||music)?unsigned(p.streamFrames.size()):0);emit({0xff});a.insert(a.end(),nativeSidLengthTag.begin(),nativeSidLengthTag.end());a.resize(a.size()+8,0);p.monitor.used=unsigned(a.size());
 if(!banked&&p.monitor.used>basicBoundary-loadAddress)return compileVariant(cfg,frames,sections,loopSection,compact,ramps,true,fullDictionary,columns,columnBlockSize,phraseColumns,nativeStreams,selectiveFields,deepPhrases,music,musicTemplates,musicCode,musicPhase,phaseBits,phaseMask,phaseMedian,phraseStreams);
 return p;
}
// Select the smallest complete executable that meets the CPU budget.
// A small tune or a timing-sensitive trace may still prefer the old decoder.
inline Program compile(const Config& cfg,const std::vector<Frame>& frames,const std::vector<Section>& sections={},int loopSection=-1,const DeepCompileOptions* deep=nullptr,const NativeMusicHints* music=nullptr){
 if(deep)deep->update(20);
 auto best=compileVariant(cfg,frames,sections,loopSection,false,false);
 // Aim for game-friendly headroom without excluding complex music. If the
 // current image already fits, do not trade a sub-25% peak for a high peak
 // just to save bytes. Above that target, prefer lower CPU first.
 const auto target=cfg.cyclesPerFrame()/4;
 auto prefer=[&](const Program& candidate,unsigned minSaving){
  if(!candidate.fits())return false;
  if(!best.fits())return true;
  if(cfg.bufferedWrites){if(candidate.monitor.peakCycles>target||best.monitor.peakCycles>target){
   if(candidate.monitor.peakCycles!=best.monitor.peakCycles)return candidate.monitor.peakCycles<best.monitor.peakCycles;
  }}
  return candidate.image.size()+minSaving<best.image.size();
 };
 if(cfg.optimize){for(bool full:{false,true})for(bool ramps:{false,true}){auto candidate=compileVariant(cfg,frames,sections,loopSection,true,ramps,false,full);
  if(cfg.bufferedWrites?prefer(candidate,0):(candidate.monitor.peakCycles<cfg.playCycleBudget()&&candidate.image.size()<best.image.size()))best=std::move(candidate);}}
 if(deep)deep->update(27);
 if(cfg.optimize&&frames.size()>=64&&frames.size()<=maxSongFrames){
  size_t writes=0;for(const auto& frame:frames)writes+=frame.size();
  unsigned longest=unsigned(frames.size());if(!sections.empty()){longest=0;unsigned begin=0;for(auto sec:sections){longest=std::max(longest,sec.end-begin);begin=sec.end;}}
  if(writes<=500000)try{unsigned previous=0;for(unsigned limit:{255u,1024u,65534u}){
   const unsigned blockSize=std::min(limit,longest);if(blockSize==previous)continue;previous=blockSize;
   auto candidate=compileVariant(cfg,frames,sections,loopSection,false,false,false,false,true,blockSize);
   // The independent interpreter uses more cycles. Keep the existing fast
   // decoder when the RAM saving is small, or the new peak exceeds 80%.
   const auto ceiling=cfg.cyclesPerFrame()*80/100;
   if(candidate.fits()&&candidate.monitor.peakCycles<ceiling&&(cfg.bufferedWrites?prefer(candidate,128):(!best.fits()||candidate.image.size()+128<best.image.size())))best=std::move(candidate);
  }}catch(const std::invalid_argument&){/* raw/previous optimizer is always available */}
 }
 // New specialized native occurrence programs. They are an additional
 // exact backend; never replace the established fast player on a marginal
 // saving or when its conservative cycle cost exceeds the existing target.
 if(deep)deep->update(35);
 if(cfg.optimize&&cfg.bufferedWrites&&frames.size()>=128&&frames.size()<=maxSongFrames){
  size_t writes=0;for(const auto& frame:frames)writes+=frame.size();
  if(writes<=500000)for(bool selective:{true,false})try{
   auto candidate=compileVariant(cfg,frames,sections,loopSection,false,false,false,false,true,65534,true,true,selective);
   if(candidate.fits()&&candidate.monitor.peakCycles<cfg.cyclesPerFrame()*80/100&&prefer(candidate,64))best=std::move(candidate);
  }catch(const std::invalid_argument&){/* previous exact backends remain available */}
 }
 // Offline search explores distinct block boundaries and stream layouts.
 // Admission uses the real 6510 bus verifier, not just a pessimistic estimate.
 // Keep the entire old search as a fallback; never accept an unverified variant.
 if(deep&&deep->verify&&cfg.optimize&&cfg.bufferedWrites&&frames.size()>=128&&frames.size()<=maxSongFrames&&best.monitor.frameCycles.size()<=maxSongFrames){
  size_t writes=0;for(const auto& frame:frames)writes+=frame.size();
  deep->update(42);
  if(writes<=500000){
   const unsigned baselinePeak=deep->verify(best);
   {
    const unsigned ceiling=baselinePeak?std::min(cfg.cyclesPerFrame()*80/100,std::max(target,baselinePeak)):(best.fits()?target:cfg.cyclesPerFrame()*80/100);
    unsigned done=0;constexpr unsigned attempts=3*8*2;
    for(unsigned policy:{0u,1u,2u})for(unsigned limit:{65534u,1024u,768u,512u,384u,320u,255u,192u})for(bool selective:{false,true}){
     deep->update(43+unsigned(37.*done++/attempts));
     try{
      auto candidate=compileVariant(cfg,frames,sections,loopSection,false,false,false,false,true,limit,true,true,selective,policy);
      if(!candidate.fits()||(best.fits()&&candidate.image.size()>=best.image.size())||candidate.monitor.peakCycles>cfg.cyclesPerFrame()*80/100)continue;
      const unsigned peak=deep->verify(candidate);
      if(peak&&peak<=ceiling)best=std::move(candidate);
     }catch(const std::invalid_argument&){/* ineligible representation */}
    }
    for(unsigned policy:{0u,1u,2u})for(unsigned limit:{65534u,1024u,512u})for(bool selective:{false,true}){
     deep->update(80);
     try{auto candidate=compileVariant(cfg,frames,sections,loopSection,false,false,false,false,true,limit,true,true,selective,policy,nullptr,false,false,-1,8,~uint64_t(0),false,true);
      if(!candidate.fits()||(best.fits()&&candidate.image.size()>=best.image.size())||candidate.monitor.peakCycles>cfg.cyclesPerFrame()*80/100)continue;
      const unsigned peak=deep->verify(candidate);if(peak&&peak<=ceiling)best=std::move(candidate);
     }catch(const std::invalid_argument&){/* ineligible ROM phrase layout */}
    }
   }
  }
 }
 // Source-level note/instrument packets are an additional, verified
 // backend. No change to preview or to unsupported musical functions.
 if(deep&&deep->verify&&music&&cfg.optimize&&cfg.bufferedWrites&&best.monitor.frameCycles.size()<=maxSongFrames&&std::accumulate(frames.begin(),frames.end(),uint64_t(0),[](uint64_t n,const Frame& f){return n+f.size();})<=500000){
  deep->update(81);
  for(unsigned layout:{0u,1u,2u})try{auto candidate=compileVariant(cfg,frames,sections,loopSection,false,false,false,false,false,255,false,false,false,0,music,layout!=0,layout==2);
   if(candidate.fits()&&(!best.fits()||candidate.image.size()<best.image.size())){
    const auto baseline=deep->verify(best);const auto peak=deep->verify(candidate);
    if(peak&&peak<=std::min(cfg.cyclesPerFrame()*80/100,std::max(target,baseline)))best=std::move(candidate);
   }
  }catch(const std::invalid_argument&){/* no eligible operands */}
  if(frames.size()<=maxSongFrames){
   deep->update(83);
   // Identical source clocks are common (unused free-running LFOs). Avoid
   // repeating the same search. Clock identity includes all section phases.
   std::set<std::vector<unsigned>> testedClocks;
   for(unsigned l=0;l<music->clocks.size();++l){std::vector<unsigned> identity;auto appendClock=[&](const NativeMusicHints::PhaseClock& c){identity.push_back(c.valid?1u:0u);identity.push_back(c.ticks);identity.push_back(unsigned(std::llround(c.first*16777216.)));identity.push_back(unsigned(std::llround(c.step*16777216.)));};
    if(music->spans.empty())appendClock(music->clocks[l]);else for(const auto& span:music->spans)appendClock(span.clocks[l]);if(!testedClocks.insert(identity).second)continue;
    for(unsigned bits:{5u,6u,7u,8u})for(bool median:{false,true}){
     const unsigned progress=83+unsigned(15.*(l*8+(bits-5)*2+unsigned(median))/48.);deep->update(progress);NativeMusicPackets proof;try{proof=makePhaseMusicPackets(frames,*music,l,bits,false,~uint64_t(0),median);}catch(const std::invalid_argument&){continue;}
     auto admit=[&](Program candidate){if(candidate.fits()&&(!best.fits()||candidate.image.size()<best.image.size())){const auto baseline=deep->verify(best);const auto peak=deep->verify(candidate);if(peak&&peak<=std::min(cfg.cyclesPerFrame()*80/100,std::max(target,baseline)))best=std::move(candidate);}};
     // A table that predicts many writes can still cost more RAM than it
     // saves after residual packing. Estimate the net gain section by section.
     std::vector<std::pair<int,unsigned>> gains;for(const auto& t:proof.phaseTables){int gain=-int(t.values.size());unsigned begin=0;
      auto cost=[&](unsigned end){std::vector<uint8_t> raw,residual;for(unsigned i=begin;i<end;++i){const auto phase=(proof.phaseBefore[i]+proof.phaseIncrement)&0xffffff;for(auto w:frames[i])if(w.reg==t.reg){raw.push_back(w.value);residual.push_back(uint8_t(w.value-t.values[phase>>(24-bits)]));}}gain+=int(packNativeStream(raw).size())-int(packNativeStream(residual).size());begin=end;};
      if(sections.empty())cost(unsigned(frames.size()));else for(auto sec:sections)cost(sec.end);gains.emplace_back(gain,t.reg);
     }
     std::sort(gains.begin(),gains.end(),std::greater<>());uint64_t profitable=0;for(auto [gain,reg]:gains)if(gain>0)profitable|=uint64_t(1)<<reg;
     std::vector<uint64_t> masks{~uint64_t(0)};if(profitable)masks.push_back(profitable);if(!gains.empty())masks.push_back(uint64_t(1)<<gains.front().second);std::sort(masks.begin(),masks.end());masks.erase(std::unique(masks.begin(),masks.end()),masks.end());
     for(auto mask:masks)for(bool selective:{true,false})try{deep->update(progress);admit(compileVariant(cfg,frames,sections,loopSection,false,false,false,false,true,65534,true,true,selective,1,music,false,false,int(l),bits,mask,median));}catch(const std::invalid_argument&){/* occurrence representation ineligible */}
     if(!median&&bits==7)try{admit(compileVariant(cfg,frames,sections,loopSection,false,false,false,false,false,255,false,false,false,0,music,true,true,int(l),bits));}catch(const std::invalid_argument&){/* packet representation ineligible */}
    }
   }
  }
 }
 if(deep)deep->update(99);
 return best;
}
inline unsigned frequency(double midi,const Config& c)noexcept{return unsigned(std::clamp(std::round(440.*std::exp2((midi-69.)/12.)*16777216./c.clock()),0.,65535.));}
inline unsigned waveform(double value)noexcept{constexpr unsigned bits[]={1,2,4,8,3,5,6,7,0,0,0,0,0,0,0,0};return bits[std::clamp(int(std::lround(value)),0,15)];}
inline unsigned quantize(double x,unsigned max)noexcept{return unsigned(std::clamp(std::round(x),0.,double(max)));}
}
