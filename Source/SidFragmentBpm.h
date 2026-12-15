// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidFragment.h"
namespace biscot {
// Work only on the editor thread. Gate onsets provide rhythmic evidence;
// the host tempo is a prior, never a claim about the original C64 tempo.
inline bool calibrateFragmentBpm(SidFragment& f,double host) {
 if(f.bpmDetection==0)return true;
 const double duration=f.endSeconds-f.startSeconds;
 if(!std::isfinite(duration)||duration<=0.)return false;
 const double minimum=sidPlayerParameters[sidSourceBpmIndex].min,maximum=sidPlayerParameters[sidSourceBpmIndex].max;
 if(f.bpmDetection==1){
  host=std::clamp(std::isfinite(host)?host:120.,minimum,maximum);
  std::vector<double> onsets;onsets.reserve(2048);
  if(f.trace){for(const auto& trace:f.traces()){
   auto regs=trace->initial.registers;size_t reset=0;
   for(const auto& event:trace->events){
    const double t=f.traceStart+double(event.cycle)/trace->initial.clock;
    if(t>=f.endSeconds)break;
    while(reset<trace->resets.size()&&trace->resets[reset].cycle<=event.cycle)regs=trace->resets[reset++].state.registers;
    const auto addr=event.address;if(addr>=regs.size())continue;
    if((addr==4||addr==11||addr==18)&&(event.value&1)&&!(regs[addr]&1)&&t>=f.startSeconds&&onsets.size()<8192)onsets.push_back(t-f.startSeconds);
    regs[addr]=event.value;
   }
  }}
  std::sort(onsets.begin(),onsets.end());onsets.erase(std::unique(onsets.begin(),onsets.end(),[](double a,double b){return b-a<.004;}),onsets.end());
  // Fit a beat count to the exact interval. Ambiguous half/double tempos
  // prefer the host. Also allow fractional beats for short regions.
  double best=1.e30,chosen=0.;const int first=std::max(1,int(std::ceil(duration*minimum/60.*8.-1.e-9))),last=std::min(8192,int(std::floor(duration*maximum/60.*8.+1.e-9)));
  for(int n=first;n<=last;++n){const double beats=n/8.,bpm=60.*beats/duration;
   const double prior=std::abs(std::log2(bpm/host));if(prior>1.0&&chosen>0.)continue;
   double grid=0.;const size_t stride=std::max<size_t>(1,onsets.size()/512);
   for(size_t j=0;j<onsets.size();j+=stride){const double p=onsets[j]*beats/duration;const auto err=[](double x){return std::abs(x-std::round(x));};grid+=std::min({err(p),.10+err(p*2)*.5,.18+err(p*4)*.25});}
   if(!onsets.empty())grid/=double((onsets.size()+stride-1)/stride);
   const double fractional=std::abs(beats-std::round(beats));
   const double score=prior*.50+grid+(beats>=1.?fractional*.14:0.);
   if(score<best){best=score;chosen=beats;}
  }
  if(chosen<=0.)return false;f.beats=chosen;
 }
 const double bpm=60.*f.beats/duration;
 if(!std::isfinite(bpm)||bpm<minimum-1.e-6||bpm>maximum+1.e-6)return false;
 f.mix[sidSourceBpmIndex]=float(std::clamp(bpm,minimum,maximum));return true;
}
}
