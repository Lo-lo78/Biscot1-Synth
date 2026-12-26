// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidRegisterSynth.h"
#include "SidV5Panning.h"
#include <bit>
#include <vector>
#include <memory>
#include <stdexcept>
namespace biscot {
// No PCM: only chip state at the cut and subsequent timed register writes.
struct SidTraceEvent {std::uint64_t cycle;std::uint8_t address,value;};
struct SidTrace {
 SidRegisterSynth::Snapshot initial{};
 std::uint64_t cycles=0;
 SidChipPosition authorPosition=SidChipPosition::legacy;
 std::vector<SidTraceEvent> events;
 struct Reset {std::uint64_t cycle;SidRegisterSynth::Snapshot state;};
 std::vector<Reset> resets;
 static constexpr size_t maxBytes=32*1024*1024;
};
using SidTracePtr=std::shared_ptr<const SidTrace>;
// One pass through the original program, recording only marked intervals.
class SidTraceRecorder {
 struct Region {std::uint64_t begin,end;std::shared_ptr<SidTrace> trace;};
 std::vector<Region> regions;
 size_t index=0,bytes=0;
 std::uint64_t position=0;
 bool started=false,overflow=false,live=false;
 void boundary(SidRegisterSynth& chip){
  while(index<regions.size()&&position>=regions[index].end){++index;started=false;}
  if(index<regions.size()&&!started&&position>=regions[index].begin){regions[index].trace->initial=chip.snapshot();started=true;}
 }
public:
 // Live capture starts at the next chip clock boundary. Reserve outside the callback.
 explicit SidTraceRecorder(size_t maxEvents):live(true){auto t=std::make_shared<SidTrace>();t->events.reserve(maxEvents);regions.push_back({0,UINT64_MAX,std::move(t)});}
 SidTracePtr finishLive(){if(!live||overflow||!started||!position)return {};auto t=regions.front().trace;t->cycles=position;while(!t->events.empty()&&t->events.back().cycle>=position)t->events.pop_back();t->events.shrink_to_fit();return t;}
 SidTraceRecorder(const std::vector<std::pair<double,double>>& ranges,double clock){
  for(auto [a,b]:ranges){if(!std::isfinite(a)||!std::isfinite(b)||a<0||b<=a||b>3600)throw std::invalid_argument("Invalid capture interval");auto start=std::uint64_t(std::llround(a*clock)),end=std::uint64_t(std::llround(b*clock));if(end<=start||(!regions.empty()&&start<regions.back().end))throw std::invalid_argument("Overlapping capture intervals");auto trace=std::make_shared<SidTrace>();trace->cycles=end-start;regions.push_back({start,end,std::move(trace)});}
 }
 template<class Emit>void clock(SidRegisterSynth& chip,unsigned count,Emit&& emit){
  while(count){boundary(chip);unsigned n=count;if(index<regions.size()){const auto next=started?regions[index].end:regions[index].begin;n=unsigned(std::min<std::uint64_t>(n,next-position));}
   chip.clockFrame(n,emit);position+=n;count-=n;}
  boundary(chip);
 }
 // During preparation the C64 runs without producing audio, but the trace
 // still advances at the exact chip clock and records every register write.
 void clockSilent(SidRegisterSynth& chip,unsigned count){
  while(count){boundary(chip);unsigned n=count;if(index<regions.size()){const auto next=started?regions[index].end:regions[index].begin;n=unsigned(std::min<std::uint64_t>(n,next-position));}
   chip.clockSilent(n);position+=n;count-=n;}
  boundary(chip);
 }
 void write(SidRegisterSynth& chip,unsigned addr,std::uint8_t value){boundary(chip);if(started&&index<regions.size()&&addr<25){if(bytes+10>SidTrace::maxBytes||(live&&regions[index].trace->events.size()>=regions[index].trace->events.capacity())){overflow=true;return;}try{regions[index].trace->events.push_back({position-regions[index].begin,std::uint8_t(addr),value});bytes+=10;}catch(...){overflow=true;}}}
 void setAuthorPosition(SidChipPosition p)noexcept{for(auto& r:regions)r.trace->authorPosition=p;}
 bool complete()const noexcept{return index==regions.size();}
 bool failed()const noexcept{return overflow;}
 std::vector<SidTracePtr> result()const{if(!complete()||overflow)throw std::runtime_error("Incomplete capture or capture memory limit");std::vector<SidTracePtr> out;for(const auto& r:regions)out.push_back(r.trace);return out;}
};
// Versioned little-endian serialization, never raw compiler struct layout.
inline std::vector<std::uint8_t> encodeSidTrace(const SidTrace& t){
 const bool withPitch=t.initial.hasPanPitchState||!t.resets.empty();
 const bool withPosition=withPitch||t.authorPosition!=SidChipPosition::legacy;
 std::vector<std::uint8_t> out{'B','S','T',std::uint8_t(!t.resets.empty()?'A':withPitch?'9':withPosition?'8':'7')};out.reserve(700+t.events.size()*10);
 auto put=[&](std::uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)out.push_back(std::uint8_t(v>>(8*i)));};
 auto real=[&](double v){put(std::bit_cast<std::uint64_t>(v),8);};
 put(t.cycles,8);const auto& s=t.initial;for(auto v:s.voices)put(v,4);for(auto v:s.registers)put(v,1);for(auto v:s.filter)real(v);for(auto v:s.output)real(v);real(s.clock);real(s.rate);real(s.phase);real(s.digi);put(s.digiCount,4);put(s.model,1);for(auto v:s.digiHold)put(v,4);for(auto v:s.digiSample)real(v);for(const auto& f:s.residFilter)for(auto v:f)real(v);for(auto v:s.panAges)put(v,8);for(auto v:s.panDirections)put(v<0,1);put(s.nextPan<0,1);put(s.filterEngine,1);put(s.hasNoiseState,1);for(auto v:s.noisePhase)put(v,8);for(auto v:s.shiftedNoise)put(v,4);for(auto v:s.cleanNoise)put(v,4);if(withPosition)put(static_cast<unsigned>(t.authorPosition),1);if(withPitch){for(auto v:s.gatePitch)put(v,2);for(auto v:s.heldPitch)put(v,2);}put(t.events.size(),4);for(auto e:t.events){put(e.cycle,8);put(e.address,1);put(e.value,1);}if(!t.resets.empty()){put(t.resets.size(),4);for(const auto& reset:t.resets){SidTrace state;state.initial=reset.state;state.cycles=1;const auto bytes=encodeSidTrace(state);put(reset.cycle,8);put(bytes.size(),4);out.insert(out.end(),bytes.begin(),bytes.end());}}return out;
}
inline SidTracePtr decodeSidTrace(const std::uint8_t* data,size_t n){
 if(!data||n<4||n>SidTrace::maxBytes+1024||data[0]!='B'||data[1]!='S'||data[2]!='T'||(data[3]!='1'&&data[3]!='2'&&data[3]!='3'&&data[3]!='4'&&data[3]!='5'&&data[3]!='6'&&data[3]!='7'&&data[3]!='8'&&data[3]!='9'&&data[3]!='A'))return {};
 try{size_t pos=4;auto get=[&](unsigned count){if(count>n-pos)throw std::runtime_error("Truncated trace");std::uint64_t v=0;for(unsigned i=0;i<count;++i)v|=std::uint64_t(data[pos++])<<(8*i);return v;};auto real=[&](){auto v=std::bit_cast<double>(get(8));if(!std::isfinite(v))throw std::runtime_error("Bad trace state");return v;};
  auto t=std::make_shared<SidTrace>();t->cycles=get(8);auto& s=t->initial;for(auto& v:s.voices)v=std::uint32_t(get(4));for(auto& v:s.registers)v=std::uint8_t(get(1));for(auto& v:s.filter)v=real();for(size_t i=0;i<(data[3]=='1'?36u:s.output.size());++i)s.output[i]=real();s.clock=real();s.rate=real();s.phase=real();s.digi=real();s.digiCount=std::uint32_t(get(4));s.model=get(1)!=0;if(data[3]>='3'){for(auto& v:s.digiHold)v=std::uint32_t(get(4));for(auto& v:s.digiSample)v=real();}if(data[3]>='4')for(auto& f:s.residFilter)for(auto& v:f)v=real();if(data[3]>='5'){for(auto& v:s.panAges){v=get(8);if(v>UINT64_C(1000000000000))return {};}for(auto& v:s.panDirections)v=get(1)?-1.f:1.f;s.nextPan=get(1)?-1.f:1.f;}else{for(unsigned i=0;i<3;++i)if(s.voices[i*11+10]){s.panDirections[i]=s.nextPan;s.nextPan=-s.nextPan;}}if(data[3]>='6'){s.filterEngine=unsigned(get(1));if(s.filterEngine>sidBiscotWarm8580)return {};}else{const auto e=s.residFilter[0][0];if(e>=1&&e<=5&&e==std::floor(e))s.filterEngine=unsigned(e);else{const auto other=s.residFilter[1][0];if(other>=1&&other<=5&&other==std::floor(other))s.filterEngine=unsigned(other);}}if(data[3]>='7'){s.hasNoiseState=get(1)!=0;for(auto& v:s.noisePhase)v=get(8);for(auto& v:s.shiftedNoise)v=std::uint32_t(get(4));for(auto& v:s.cleanNoise)v=std::uint32_t(get(4));}if(data[3]>='8'){const auto pan=get(1);if(pan>3)return {};t->authorPosition=static_cast<SidChipPosition>(pan);}if(data[3]>='9'){s.hasPanPitchState=true;for(auto& v:s.gatePitch)v=unsigned(get(2));for(auto& v:s.heldPitch)v=unsigned(get(2));}const auto count=get(4);
  if(s.clock<900000||s.clock>1100000||s.rate<8000||s.rate>192000||s.phase<0||s.phase>=s.clock||!t->cycles||t->cycles>std::uint64_t(s.clock*3600+1)||count>(n-pos)/10||(data[3]!='A'&&(count!=(n-pos)/10||(n-pos)%10)))return {};
  t->events.reserve(size_t(count));std::uint64_t prev=0;for(size_t i=0;i<count;++i){SidTraceEvent e{get(8),std::uint8_t(get(1)),std::uint8_t(get(1))};if(e.cycle<prev||e.cycle>=t->cycles||e.address>=25)return {};prev=e.cycle;t->events.push_back(e);}if(data[3]=='A'){const auto nr=get(4);if(nr>4096)return {};std::uint64_t last=0;for(size_t i=0;i<nr;++i){const auto at=get(8),len=get(4);if(at<=last||at>=t->cycles||len<4||len>2048||len>n-pos||data[pos+3]=='A')return {};const auto state=decodeSidTrace(data+pos,size_t(len));if(!state||state->cycles!=1||!state->events.empty()||state->initial.clock!=s.clock)return {};t->resets.push_back({at,state->initial});pos+=size_t(len);last=at;}if(pos!=n)return {};}return t;
 }catch(...){return {};}
}
// Register sequencer: no CPU emulation, no access to the original SID file.
class SidTraceSession {
 SidTracePtr trace;SidRegisterSynth chip;SidTraceRecorder* recorder=nullptr;std::uint64_t cycle=0;size_t next=0,nextReset=0;double speed=1.,pendingSpeed=1.;std::array<SidAudioFrame,8> pending{};unsigned read=0,write=0;
public:
 struct LoopPoint {SidRegisterSynth::Snapshot state;std::uint64_t cycle=0;size_t next=0;double pendingSpeed=1.;std::array<SidAudioFrame,8> pending{};unsigned read=0,write=0;size_t nextReset=0;};
 private:
 LoopPoint loopPoint{},sustainPoint{};
public:
 SidTraceSession(SidTracePtr t,double rate,unsigned):trace(std::move(t)){if(!trace)throw std::invalid_argument("Missing trace");chip.prepare(trace->initial.clock,rate);}
 double systemClock()const noexcept{return trace->initial.clock;}
 void setTraceRecorder(SidTraceRecorder* r)noexcept{recorder=r;if(r)r->setAuthorPosition(trace->authorPosition);}
 double discardPendingAudio()noexcept{const double n=(write-read)*pendingSpeed;read=write=0;return n;}
 void resetTrace()noexcept{cycle=0;next=nextReset=0;read=write=0;chip.restoreSnapshot(trace->initial);}
 LoopPoint capturePoint()const noexcept{return {chip.snapshot(),cycle,next,pendingSpeed,pending,read,write,nextReset};}
 void restorePoint(const LoopPoint& p)noexcept{chip.restoreSnapshot(p.state);cycle=p.cycle;next=p.next;nextReset=p.nextReset;pendingSpeed=p.pendingSpeed;pending=p.pending;read=p.read;write=p.write;}
 void jumpFragmentPoint(std::uint64_t at,const SidRegisterSynth::Snapshot& state)noexcept{
  chip.restoreSpliceSnapshot(state);cycle=at;read=write=0;
  next=size_t(std::lower_bound(trace->events.begin(),trace->events.end(),at,[](const auto& e,auto x){return e.cycle<x;})-trace->events.begin());
  nextReset=size_t(std::upper_bound(trace->resets.begin(),trace->resets.end(),at,[](auto x,const auto& r){return x<r.cycle;})-trace->resets.begin());
 }
 void markLoopPoint()noexcept{loopPoint=capturePoint();}
 void rewindLoopPoint()noexcept{restorePoint(loopPoint);}
 void markSustainPoint()noexcept{sustainPoint=capturePoint();}
 void rewindSustainPoint()noexcept{restorePoint(sustainPoint);}
 void setPlaybackRate(double r,double tempo=1.){speed=std::clamp(r,.0625,4.);chip.setPlaybackRate(speed,tempo);}
 void setVoice(unsigned i,double gain,bool mute,double pan=0.,double ratio=1.,unsigned wave=0,double pw=0.){chip.setVoice(i,gain,mute,pan,ratio,wave,pw);}
 void setNoise(double character,double pitch){chip.setNoise(character,pitch);}
 void setNoise(double character,double p1,double p2,double p3){chip.setNoise(character,p1,p2,p3);}
 void setNoiseFixed(unsigned i,bool fixed){chip.setNoiseFixed(i,fixed);}
 void setFragmentFixedHz(unsigned i,double hz){chip.setFragmentFixedHz(i,hz);}
 void setNoiseKeyRatio(unsigned i,double ratio){chip.setNoiseKeyRatio(i,ratio);}
 void setFragmentEnvelope(const SidFragmentEnvelopeBank& cfg){chip.setFragmentEnvelope(cfg);}
 void restartFragmentEnvelope(){chip.restartFragmentEnvelope();}
 void setWaveVolumes(unsigned i,const SidWaveVolumeGains& g){chip.setWaveVolumes(i,g);}
 void setNoiseSynthesis(unsigned i,SidNoiseSynthesis s,bool legacy=false){chip.setNoiseSynthesis(i,s,legacy);}
 void setVoiceShape(unsigned i,double d,double p,unsigned m,SidWaveReplacementMap w){chip.setVoiceShape(i,d,p,m,w);}
 void setCutoffDepth(double d){chip.setCutoffDepth(d);}
 void setEventPan(unsigned i,float a,float c,float e,float ec){chip.setEventPan(i,a,c,e,ec);}
 void setFilter(double c,double r,unsigned m,unsigned route,unsigned model,bool bypass){chip.setFilter(c,r,m,route,model,bypass);}
 void setFilterEngine(unsigned e){chip.setFilterEngine(e);}
 void setFilterIO(double input,double output){chip.setFilterIO(input,output);}
 void setFilterGains(double lp,double bp,double hp){chip.setFilterGains(lp,bp,hp);}
 void setDelaySends(double a,double b,double c,double d=0.){chip.setDelaySends(a,b,c,d);}
 void setDigiBoost(bool on){chip.setDigiBoost(on);}
 bool setOutputRouting(SidBusRouting routes,bool=false){return chip.setOutputRouting(routes);}
 std::uint64_t framesUntil(double frames)const noexcept{if(frames<=0)return 0;const auto queued=write-read;const double q=queued*pendingSpeed;if(frames<=q)return std::uint64_t(std::llround(frames/pendingSpeed));return queued+std::uint64_t(std::llround((frames-q)/speed));}
 // The immutable register list is already the cache: keep a local deadline,
 // and build the requested output list once per call. No PCM is cached and
 // no clock interval or same-cycle register write is reordered.
 template<bool Fast=true>
 bool render(float* l,float* r,int n,float gain,const std::array<float*,12>& stems={},double* advanced=nullptr,const std::array<float*,2>& send={},const std::array<float*,sidFxTapChannels>& taps={})noexcept{
  if constexpr(!Fast){
  if(advanced)*advanced=0.;for(int i=0;i<n;++i){if(read==write){read=write=0;pendingSpeed=speed;
   while(!write){while(nextReset<trace->resets.size()&&trace->resets[nextReset].cycle<=cycle)chip.restoreSpliceSnapshot(trace->resets[nextReset++].state);while(next<trace->events.size()&&trace->events[next].cycle<=cycle){auto e=trace->events[next++];if(recorder)recorder->write(chip,e.address,e.value);chip.write(e.address,e.value);}unsigned count=chip.cyclesUntilFrame();if(next<trace->events.size())count=unsigned(std::min<std::uint64_t>(count,trace->events[next].cycle-cycle));if(nextReset<trace->resets.size())count=unsigned(std::min<std::uint64_t>(count,trace->resets[nextReset].cycle-cycle));auto emit=[&](const SidAudioFrame& x){if(write<pending.size())pending[write++]=x;};if(recorder)recorder->clock(chip,count,emit);else chip.clockFrame(count,emit);cycle+=count;}}
   const auto& frame=pending[read++];if(advanced)*advanced+=pendingSpeed;if(l)l[i]=float(frame[0])*gain;if(r)r[i]=float(frame[1])*gain;for(unsigned c=0;c<stems.size();++c)if(stems[c])stems[c][i]=float(frame[c+2])*gain;for(unsigned c=0;c<2;++c)if(send[c])send[c][i]=float(frame[14+c])*gain;for(unsigned c=0;c<taps.size();++c)if(taps[c])taps[c][i]=c<sidRegisterFxTapChannels?float(frame[sidFxTapFirst+c])*gain:0.f;
  }return true;
  }else{
   struct Output {float* dest;unsigned channel;};
   std::array<Output,sidAudioFrameChannels> outputs;unsigned used=0;
   const auto add=[&](float* dest,unsigned channel){if(dest)outputs[used++]={dest,channel};};
   add(l,0);add(r,1);for(unsigned c=0;c<stems.size();++c)add(stems[c],c+2);
   for(unsigned c=0;c<send.size();++c)add(send[c],14+c);for(unsigned c=0;c<sidRegisterFxTapChannels;++c)add(taps[c],sidFxTapFirst+c);for(unsigned c=sidRegisterFxTapChannels;c<taps.size();++c)if(taps[c])std::fill_n(taps[c],n,0.f);
   const auto& events=trace->events;const auto deadline=[&](){return next<events.size()?events[next].cycle:UINT64_MAX;};
   auto nextCycle=deadline();
   if(advanced)*advanced=0.;
   for(int i=0;i<n;++i){
    if(read==write){read=write=0;pendingSpeed=speed;
     while(!write){
      while(nextReset<trace->resets.size()&&trace->resets[nextReset].cycle<=cycle)chip.restoreSpliceSnapshot(trace->resets[nextReset++].state);
      if(cycle>=nextCycle){while(next<events.size()&&events[next].cycle<=cycle){const auto e=events[next++];if(recorder)recorder->write(chip,e.address,e.value);chip.write(e.address,e.value);}nextCycle=deadline();}
      unsigned count=chip.cyclesUntilFrame();if(nextCycle-cycle<count)count=unsigned(nextCycle-cycle);if(nextReset<trace->resets.size()&&trace->resets[nextReset].cycle-cycle<count)count=unsigned(trace->resets[nextReset].cycle-cycle);
      auto emit=[&](const SidAudioFrame& x){if(write<pending.size())pending[write++]=x;};
      if(recorder)recorder->clock(chip,count,emit);else chip.clockFrame(count,emit);cycle+=count;
     }
    }
    const auto& frame=pending[read++];if(advanced)*advanced+=pendingSpeed;
    for(unsigned c=0;c<used;++c)outputs[c].dest[i]=float(frame[outputs[c].channel])*gain;
   }
   return true;
  }
 }

};
}
