// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidTrace.h"
#include "SidFxSendRouting.h"
namespace biscot {
// Render synchronized register sequencers into the same buses before the common master/delay.
using SidTraceSet=std::vector<SidTracePtr>;
class MultiSidTraceSession {
 std::vector<std::unique_ptr<SidTraceSession>> chips;
 unsigned selected=0;
 SidTraceSession& current() noexcept{return *chips[selected];}
public:
 MultiSidTraceSession(const SidTraceSet& traces,double rate,unsigned song){if(traces.empty()||traces.size()>3)throw std::invalid_argument("Invalid SID trace count");for(const auto& t:traces){if(!t||t->cycles!=traces.front()->cycles||t->initial.clock!=traces.front()->initial.clock)throw std::invalid_argument("Unsynchronized SID traces");chips.push_back(std::make_unique<SidTraceSession>(t,rate,song));}}
 MultiSidTraceSession(SidTracePtr t,double rate,unsigned song):MultiSidTraceSession(SidTraceSet{std::move(t)},rate,song){}
 unsigned chipCount()const noexcept{return unsigned(chips.size());}
 void selectChip(unsigned c)noexcept{selected=std::min(c,chipCount()-1);}
 double systemClock()const noexcept{return chips.front()->systemClock();}
 void setChipTraceRecorder(unsigned c,SidTraceRecorder* r){if(c<chips.size())chips[c]->setTraceRecorder(r);}
 double discardPendingAudio()noexcept{double n=0.;for(size_t i=0;i<chips.size();++i){auto d=chips[i]->discardPendingAudio();if(i==0)n=d;}return n;}
 void resetTrace()noexcept{for(auto& c:chips)c->resetTrace();}
 using ScrubPoint=std::array<SidTraceSession::LoopPoint,3>;
 void captureScrubPoint(ScrubPoint& point)const noexcept{for(size_t i=0;i<chips.size();++i)point[i]=chips[i]->capturePoint();}
 void restoreScrubPoint(const ScrubPoint& point)noexcept{for(size_t i=0;i<chips.size();++i)chips[i]->restorePoint(point[i]);}
 void markLoopPoint()noexcept{for(auto& c:chips)c->markLoopPoint();}
 void rewindLoopPoint()noexcept{for(auto& c:chips)c->rewindLoopPoint();}
 void setPlaybackRate(double r,double t=1.){for(auto& c:chips)c->setPlaybackRate(r,t);}
 void setVoice(unsigned i,double gain,bool mute,double pan=0.,double ratio=1.,unsigned wave=0,double pw=0.){current().setVoice(i,gain,mute,pan,ratio,wave,pw);}
 void setNoise(double character,double pitch){current().setNoise(character,pitch);}
 void setNoise(double character,double p1,double p2,double p3){current().setNoise(character,p1,p2,p3);}
 void setEventPan(unsigned i,float a,float c,float e,float ec){current().setEventPan(i,a,c,e,ec);}
 void setFilter(double c,double r,unsigned m,unsigned route,unsigned model,bool bypass){current().setFilter(c,r,m,route,model,bypass);}
 void setFilterEngine(unsigned e){current().setFilterEngine(e);}
 void setFilterIO(double i,double o){current().setFilterIO(i,o);}
 void setFilterGains(double l,double b,double h){current().setFilterGains(l,b,h);}
 void setDelaySends(double a,double b,double c,double d=0.){current().setDelaySends(a,b,c,d);}
 void setDigiBoost(bool on){current().setDigiBoost(on);}
 bool setOutputRouting(SidBusRouting r,bool preserve=false){return current().setOutputRouting(r,preserve);}
 std::uint64_t framesUntil(double f)const noexcept{return chips.front()->framesUntil(f);}
 bool render(float* l,float* r,int n,float gain,const std::array<float*,12>& stems={},double* advanced=nullptr,const std::array<float*,2>& send={},const std::array<float*,10>& taps={})noexcept{
  if(n<0||n>256)return false;
  if(chips.size()==1)return chips.front()->render(l,r,n,gain,stems,advanced,send,taps);
  // Seek renders still advance all chip DSP, but need no stem summing.
  const auto empty=[](const auto& a){return std::none_of(a.begin(),a.end(),[](auto* p){return p!=nullptr;});};
  if(!l&&!r&&empty(stems)&&empty(send)&&empty(taps)){
   for(size_t k=0;k<chips.size();++k)if(!chips[k]->render(nullptr,nullptr,n,gain,{},k==0?advanced:nullptr))return false;
   return true;
  }
  for(int i=0;i<n;++i){if(l)l[i]=0;if(r)r[i]=0;for(auto* p:stems)if(p)p[i]=0;for(auto* p:send)if(p)p[i]=0;for(auto* p:taps)if(p)p[i]=0;}
  SidFxTapBlock scratchTaps{};const auto tapPtrs=sidFxTapPointers(scratchTaps);std::array<std::array<float,256>,16> scratch{};const std::array<float*,2> sendPtrs{scratch[14].data(),scratch[15].data()};std::array<float*,12> ptr{};for(size_t c=0;c<12;++c)ptr[c]=scratch[c+2].data();
  for(size_t k=0;k<chips.size();++k){if(!chips[k]->render(scratch[0].data(),scratch[1].data(),n,gain,ptr,k==0?advanced:nullptr,sendPtrs,tapPtrs))return false;const float norm=chips.size()==2?1.f/1.5f:1.f/2.5f;const float left=(k==chips.size()-1?.5f:1.f)*norm,right=(k==0?.5f:1.f)*norm;for(int i=0;i<n;++i){if(l)l[i]+=scratch[0][i]*left;if(r)r[i]+=scratch[1][i]*right;for(size_t c=0;c<12;++c)if(stems[c])stems[c][i]+=scratch[c+2][i]*(c%2?right:left);for(size_t c=0;c<2;++c)if(send[c])send[c][i]+=scratch[14+c][i]*(c?right:left);for(size_t c=0;c<taps.size();++c)if(taps[c])taps[c][i]+=scratchTaps[c][i]*(c%2?right:left);}}
  return true;
 }
};
}
