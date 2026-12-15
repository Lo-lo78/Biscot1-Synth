// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidTrace.h"
#include <functional>
#include "SidFragmentSubslice.h"
namespace biscot {
enum class FragmentOrder : int { forward, random, randomNoRepeat, reverse, pendulum };
// One traversal, with a shuffle bag for Random No Repeat. All storage is fixed.
class FragmentOrderSequence {
 std::array<unsigned,SidFragmentSubslices::capacity*2> order{};
 size_t length=0,cursor=0;unsigned last=UINT32_MAX;std::uint32_t rng=0x9e3779b9u;
 unsigned draw(unsigned n) noexcept {rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng%n;}
public:
 void seed(std::uint32_t value)noexcept{rng=value?value:0x9e3779b9u;last=UINT32_MAX;}
 void begin(FragmentOrder mode,unsigned n) noexcept {
  n=std::min(n,unsigned(SidFragmentSubslices::capacity));cursor=0;length=n;if(!n)return;
  for(unsigned i=0;i<n;++i)order[i]=mode==FragmentOrder::reverse?n-1-i:i;
  if(mode==FragmentOrder::random)for(unsigned i=0;i<n;++i)order[i]=draw(n);
  else if(mode==FragmentOrder::randomNoRepeat){for(unsigned i=n-1;i>0;--i)std::swap(order[i],order[draw(i+1)]);if(n>1&&order[0]==last)std::swap(order[0],order[1+draw(n-1)]);}
  else if(mode==FragmentOrder::pendulum&&n>2)for(unsigned i=n-2;i>0;--i)order[length++]=i;
 }
 bool hasNext()const noexcept{return cursor<length;}
 int next()noexcept{if(!hasNext())return -1;last=order[cursor++];return int(last);}
 // Explicit editor scrub starts at the selected source slice, without
 // destroying the shuffle bag or changing stored markers.
 void seek(unsigned index)noexcept{if(!length)return;auto it=std::find(order.begin(),order.begin()+length,index);if(it!=order.begin()+length)cursor=size_t(it-order.begin());else{cursor=0;order[0]=index;}}
};
inline SidRegisterSynth::Snapshot fragmentStateAt(const SidTrace& t,std::uint64_t at){
 if(at==0)return t.initial;
 auto reset=std::upper_bound(t.resets.begin(),t.resets.end(),at,[](auto x,const auto& r){return x<r.cycle;});
 const auto* state=&t.initial;std::uint64_t pos=0;if(reset!=t.resets.begin()){--reset;pos=reset->cycle;state=&reset->state;}
 if(pos==at)return *state;
 auto chip=std::make_unique<SidRegisterSynth>();chip->prepare(t.initial.clock,t.initial.rate);chip->setFilterEngine(state->filterEngine);chip->restoreSnapshot(*state);
 auto event=std::lower_bound(t.events.begin(),t.events.end(),pos,[](const auto& e,auto x){return e.cycle<x;});
 const auto advance=[&](std::uint64_t target){while(pos<target){const auto n=unsigned(std::min<std::uint64_t>(target-pos,4096));chip->clockFrame(n,[](const auto&){});pos+=n;}};
 for(;event!=t.events.end()&&event->cycle<at;++event){advance(event->cycle);chip->write(event->address,event->value);}advance(at);return chip->snapshot();
}
// Sorted boundaries, one pass per chip. Only the preparation worker calls this.
inline std::vector<SidRegisterSynth::Snapshot> fragmentOrderStates(const SidTrace& t,const std::vector<std::uint64_t>& boundaries,const std::function<bool()>& cancelled){
 std::vector<SidRegisterSynth::Snapshot> result;result.reserve(boundaries.size());
 auto chip=std::make_unique<SidRegisterSynth>();chip->prepare(t.initial.clock,t.initial.rate);chip->setFilterEngine(t.initial.filterEngine);chip->restoreSnapshot(t.initial);
 std::uint64_t pos=0;size_t event=0,reset=0;
 const auto advance=[&](std::uint64_t target){while(pos<target){if(cancelled&&cancelled())throw std::runtime_error("Cancelled");const auto n=unsigned(std::min<std::uint64_t>(target-pos,4096));chip->clockFrame(n,[](const auto&){});pos+=n;}};
 for(auto at:boundaries){
  while(true){const auto e=event<t.events.size()?t.events[event].cycle:UINT64_MAX;const auto r=reset<t.resets.size()?t.resets[reset].cycle:UINT64_MAX;
   if(r<=at&&r<=e){advance(r);chip->setFilterEngine(t.resets[reset].state.filterEngine);chip->restoreSnapshot(t.resets[reset++].state);continue;}
   if(e>=at)break;advance(e);chip->write(t.events[event].address,t.events[event].value);++event;
  }
  advance(at);result.push_back(chip->snapshot());
 }return result;
}
}
