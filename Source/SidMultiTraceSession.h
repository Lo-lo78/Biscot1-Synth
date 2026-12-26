// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidChipCapacity.h"
#include "SidTrace.h"
#include "SidFxSendRouting.h"
namespace biscot {
// Render synchronized register sequencers into the same buses before the common master/delay.
using SidTraceSet=std::vector<SidTracePtr>;
// Each segment has its own chip state, clock and physical chip count.
struct SidMixTraceSegment { SidTraceSet traces; int milliseconds=0; };
using SidMixTraceSequence=std::vector<SidMixTraceSegment>;
inline double sidMixTraceSeconds(const SidMixTraceSequence& s) noexcept {double ms=0.;for(const auto& part:s)ms+=part.milliseconds;return ms/1000.;}
class MultiSidTraceSession {
 std::vector<std::unique_ptr<SidTraceSession>> chips;
 unsigned selected=0;
 std::array<SidChipPosition,sidMaxChips> authorPositions{};std::array<unsigned,sidMaxChips> positionOverrides{};
 std::array<float,sidMaxChips> chipGains=[] {std::array<float,sidMaxChips> a{};a.fill(1.f);return a;}();
 std::vector<std::unique_ptr<MultiSidTraceSession>> parts;
 std::vector<double> ends;
 size_t part=0;double position=0.,speed=1.;unsigned maxChips=0;
 bool needsReset=false;
 template<class F> void eachSelected(F&& f){if(parts.empty()){f(current());return;}for(auto& p:parts)if(selected<p->chipCount()){p->selectChip(selected);p->eachSelected(f);}}
 MultiSidTraceSession& active() noexcept{return *parts[part];}
 SidTraceSession& current() noexcept{return *chips[selected];}
public:
 MultiSidTraceSession(const SidTraceSet& traces,double rate,unsigned song){if(traces.empty()||traces.size()>sidMaxChips)throw std::invalid_argument("Invalid SID trace count");for(const auto& t:traces){if(!t||t->cycles!=traces.front()->cycles||t->initial.clock!=traces.front()->initial.clock)throw std::invalid_argument("Unsynchronized SID traces");authorPositions[chips.size()]=t->authorPosition;chips.push_back(std::make_unique<SidTraceSession>(t,rate,song));}}
 MultiSidTraceSession(SidTracePtr t,double rate,unsigned song):MultiSidTraceSession(SidTraceSet{std::move(t)},rate,song){}
 MultiSidTraceSession(const SidMixTraceSequence& sequence,double rate,unsigned song){
  if(sequence.empty()||sequence.size()>1024)throw std::invalid_argument("Invalid Mix sequence");
  double ms=0.;for(const auto& segment:sequence){if(segment.milliseconds<=0)throw std::invalid_argument("Invalid Mix duration");auto p=std::make_unique<MultiSidTraceSession>(segment.traces,rate,song);maxChips=std::max(maxChips,p->chipCount());parts.push_back(std::move(p));ms+=segment.milliseconds;ends.push_back(std::ceil(ms*rate/1000.-1.e-9));}
  needsReset=true;
 }
 double mixBoundaryBefore(double target)const noexcept {if(parts.empty())return 0.;if(target>=ends.back())return ends.back();auto i=std::upper_bound(ends.begin(),ends.end(),target);return i==ends.begin()?0.:*std::prev(i);}
 double seekMixBoundary(double target)noexcept {if(parts.empty())return 0.;position=mixBoundaryBefore(target);part=std::min(size_t(std::upper_bound(ends.begin(),ends.end(),position)-ends.begin()),parts.size()-1);needsReset=true;return position;}
 bool isMix()const noexcept{return !parts.empty();}
 unsigned chipCount()const noexcept{return parts.empty()?unsigned(chips.size()):maxChips;}
 void selectChip(unsigned c)noexcept{selected=std::min(c,chipCount()-1);}
 double systemClock()const noexcept{return parts.empty()?chips.front()->systemClock():parts[part]->systemClock();}
 void setChipTraceRecorder(unsigned c,SidTraceRecorder* r){if(parts.empty()&&c<chips.size())chips[c]->setTraceRecorder(r);}
 double discardPendingAudio()noexcept{if(!parts.empty())return 0.;double n=0.;for(size_t i=0;i<chips.size();++i){auto d=chips[i]->discardPendingAudio();if(i==0)n=d;}return n;}
 void resetTrace()noexcept{if(!parts.empty()){part=0;position=0.;needsReset=true;return;}for(auto& c:chips)c->resetTrace();}
 struct ScrubPoint {std::array<SidTraceSession::LoopPoint,sidMaxChips> states{};size_t part=0;double position=0.;bool needsReset=false;SidTraceSession::LoopPoint& operator[](size_t i){return states[i];}const SidTraceSession::LoopPoint& operator[](size_t i)const{return states[i];}};
 void captureScrubPoint(ScrubPoint& point)const noexcept{if(!parts.empty()){parts[part]->captureScrubPoint(point);point.part=part;point.position=position;point.needsReset=needsReset;return;}for(size_t i=0;i<chips.size();++i)point[i]=chips[i]->capturePoint();}
 void restoreScrubPoint(const ScrubPoint& point)noexcept{if(!parts.empty()){part=std::min(point.part,parts.size()-1);position=point.position;needsReset=point.needsReset;parts[part]->restoreScrubPoint(point);return;}for(size_t i=0;i<chips.size();++i)chips[i]->restorePoint(point[i]);}
 void jumpFragmentPoint(std::uint64_t at,const std::vector<SidRegisterSynth::Snapshot>& states)noexcept{for(size_t i=0;i<chips.size();++i)chips[i]->jumpFragmentPoint(at,states[i]);}
 void markLoopPoint()noexcept{for(auto& c:chips)c->markLoopPoint();}
 void rewindLoopPoint()noexcept{for(auto& c:chips)c->rewindLoopPoint();}
 void markSustainPoint()noexcept{for(auto& c:chips)c->markSustainPoint();}
 void rewindSustainPoint()noexcept{for(auto& c:chips)c->rewindSustainPoint();}
 void setPlaybackRate(double r,double t=1.){speed=std::clamp(r,.0625,4.);for(auto& c:chips)c->setPlaybackRate(r,t);for(auto& p:parts)p->setPlaybackRate(r,t);}
 void setChipGain(float gain)noexcept{if(parts.empty())chipGains[selected]=std::clamp(gain,0.f,2.f);else for(auto& p:parts)if(selected<p->chipCount()){p->selectChip(selected);p->setChipGain(gain);}}
 void setChipStereoPosition(unsigned choice)noexcept{if(parts.empty())positionOverrides[selected]=choice;else for(auto& p:parts)if(selected<p->chipCount()){p->selectChip(selected);p->setChipStereoPosition(choice);}}
 void setVoice(unsigned i,double gain,bool mute,double pan=0.,double ratio=1.,unsigned wave=0,double pw=0.){eachSelected([&](auto& chip){chip.setVoice(i,gain,mute,pan,ratio,wave,pw);});}
 void setNoise(double character,double pitch){eachSelected([&](auto& chip){chip.setNoise(character,pitch);});}
 void setNoise(double character,double p1,double p2,double p3){eachSelected([&](auto& chip){chip.setNoise(character,p1,p2,p3);});}
 void setNoiseFixed(unsigned i,bool fixed){eachSelected([&](auto& chip){chip.setNoiseFixed(i,fixed);});}
 void setFragmentFixedHz(unsigned i,double hz){eachSelected([&](auto& chip){chip.setFragmentFixedHz(i,hz);});}
 void setNoiseKeyRatio(unsigned i,double ratio){eachSelected([&](auto& chip){chip.setNoiseKeyRatio(i,ratio);});}
 void setFragmentEnvelope(const SidFragmentEnvelopeBank& cfg){eachSelected([&](auto& chip){chip.setFragmentEnvelope(cfg);});}
 void restartFragmentEnvelope(){eachSelected([&](auto& chip){chip.restartFragmentEnvelope();});}
 void setWaveVolumes(unsigned i,const SidWaveVolumeGains& g){eachSelected([&](auto& chip){chip.setWaveVolumes(i,g);});}
 void setNoiseSynthesis(unsigned i,SidNoiseSynthesis s,bool legacy=false){eachSelected([&](auto& chip){chip.setNoiseSynthesis(i,s,legacy);});}
 void setVoiceShape(unsigned i,double d,double p,unsigned m,SidWaveReplacementMap w){eachSelected([&](auto& chip){chip.setVoiceShape(i,d,p,m,w);});}
 void setCutoffDepth(double d){eachSelected([&](auto& chip){chip.setCutoffDepth(d);});}
 void setEventPan(unsigned i,float a,float c,float e,float ec){eachSelected([&](auto& chip){chip.setEventPan(i,a,c,e,ec);});}
 void setFilter(double c,double r,unsigned m,unsigned route,unsigned model,bool bypass){eachSelected([&](auto& chip){chip.setFilter(c,r,m,route,model,bypass);});}
 void setFilterEngine(unsigned e){eachSelected([&](auto& chip){chip.setFilterEngine(e);});}
 void setFilterIO(double i,double o){eachSelected([&](auto& chip){chip.setFilterIO(i,o);});}
 void setFilterGains(double l,double b,double h){eachSelected([&](auto& chip){chip.setFilterGains(l,b,h);});}
 void setDelaySends(double a,double b,double c,double d=0.){eachSelected([&](auto& chip){chip.setDelaySends(a,b,c,d);});}
 void setDigiBoost(bool on){eachSelected([&](auto& chip){chip.setDigiBoost(on);});}
 bool setOutputRouting(SidBusRouting r,bool preserve=false){bool changed=false;eachSelected([&](auto& chip){changed=chip.setOutputRouting(r,preserve)||changed;});return changed;}
 std::uint64_t framesUntil(double f)const noexcept{return parts.empty()?chips.front()->framesUntil(f):std::uint64_t(std::max(0.,std::round(f/speed)));}
 bool render(float* l,float* r,int n,float gain,const std::array<float*,12>& stems={},double* advanced=nullptr,const std::array<float*,2>& send={},const std::array<float*,sidFxTapChannels>& taps={})noexcept{
  if(n<0||n>256)return false;
  if(!parts.empty()){
   if(advanced)*advanced=0.;
   for(int offset=0;offset<n;){
    while(part+1<parts.size()&&position>=ends[part]-1.e-7){++part;needsReset=true;}
    if(needsReset){active().resetTrace();needsReset=false;}
    const int count=part+1==parts.size()?n-offset:int(std::clamp(std::ceil((ends[part]-position)/speed-1.e-9),1.,double(n-offset)));
    auto sub=[offset](auto ptrs){for(auto& p:ptrs)if(p)p+=offset;return ptrs;};double step=0.;
    if(!active().render(l?l+offset:nullptr,r?r+offset:nullptr,count,gain,sub(stems),&step,sub(send),sub(taps)))return false;
    position+=step;if(advanced)*advanced+=step;offset+=count;
   }return true;
  }
  if(chips.size()==1&&authorPositions[0]==SidChipPosition::legacy&&positionOverrides[0]==0)return chips.front()->render(l,r,n,gain*chipGains[0],stems,advanced,send,taps);
  // Seek renders still advance all chip DSP, but need no stem summing.
  const auto empty=[](const auto& a){return std::none_of(a.begin(),a.end(),[](auto* p){return p!=nullptr;});};
  if(!l&&!r&&empty(stems)&&empty(send)&&empty(taps)){
   for(size_t k=0;k<chips.size();++k)if(!chips[k]->render(nullptr,nullptr,n,gain,{},k==0?advanced:nullptr))return false;
   return true;
  }
  for(int i=0;i<n;++i){if(l)l[i]=0;if(r)r[i]=0;for(auto* p:stems)if(p)p[i]=0;for(auto* p:send)if(p)p[i]=0;for(auto* p:taps)if(p)p[i]=0;}
  SidFxTapBlock scratchTaps{};const auto tapPtrs=sidFxTapPointers(scratchTaps);std::array<std::array<float,256>,16> scratch{};const std::array<float*,2> sendPtrs{scratch[14].data(),scratch[15].data()};std::array<float*,12> ptr{};for(size_t c=0;c<12;c+=2)if(stems[c]||stems[c+1]){ptr[c]=scratch[c+2].data();ptr[c+1]=scratch[c+3].data();}
  // Both sides of any requested pair are needed for the author stereo matrix.
  const bool needSend=send[0]||send[1];auto requestedTaps=tapPtrs;for(size_t c=0;c<taps.size();c+=2)if(!taps[c]&&!taps[c+1])requestedTaps[c]=requestedTaps[c+1]=nullptr;
  const auto authorGain=sidAuthorMixGain(unsigned(chips.size()),authorPositions);
  for(size_t k=0;k<chips.size();++k){if(!chips[k]->render(scratch[0].data(),scratch[1].data(),n,gain,ptr,k==0?advanced:nullptr,needSend?sendPtrs:std::array<float*,2>{},requestedTaps))return false;
   const auto matrix=sidScaleStereoMatrix(sidStereoMatrix(unsigned(chips.size()),unsigned(k),sidPositionOverride(positionOverrides[k],authorPositions[k]),authorGain),chipGains[k]);
   for(int i=0;i<n;++i){
    float a=0,b=0;matrix.add(a,b,scratch[0][i],scratch[1][i]);if(l)l[i]+=a;if(r)r[i]+=b;
    for(size_t c=0;c<12;c+=2)if(ptr[c]){a=b=0;matrix.add(a,b,scratch[c+2][i],scratch[c+3][i]);if(stems[c])stems[c][i]+=a;if(stems[c+1])stems[c+1][i]+=b;}
    if(needSend){a=b=0;matrix.add(a,b,scratch[14][i],scratch[15][i]);if(send[0])send[0][i]+=a;if(send[1])send[1][i]+=b;}
    for(size_t c=0;c<taps.size();c+=2)if(requestedTaps[c]){a=b=0;matrix.add(a,b,scratchTaps[c][i],scratchTaps[c+1][i]);if(taps[c])taps[c][i]+=a;if(taps[c+1])taps[c+1][i]+=b;}
   }
  }
  return true;
 }
};
}
