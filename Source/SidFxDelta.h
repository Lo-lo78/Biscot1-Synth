// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <vector>
namespace biscot {
// Per-insert dry history, kept warm even while Delta Solo is off. All storage
// is allocated on prepare/load, never on the real-time processing path.
class SidFxDelta {
 std::array<std::vector<float>,2> history, dry;
 std::size_t next=0, filled=0;
public:
 static constexpr int reserveLatency=262144;
 void prepare(int maxBlock,int maxLatency=reserveLatency){
  for(auto& c:history)c.resize(std::size_t(std::max(0,maxLatency))+1);
  for(auto& c:dry)c.resize(std::size_t(std::max(1,maxBlock)));
  reset();
 }
 void reset() noexcept {next=filled=0;} // stale samples are inaccessible
 bool supports(int latency)const noexcept {return latency>=0&&std::size_t(latency)<history[0].size();}
 bool capture(const float* left,const float* right,int n,int latency,bool audition) noexcept {
  const auto capacity=history[0].size();if(capacity==0)return false;
  const bool aligned=audition&&supports(latency)&&std::size_t(n)<=dry[0].size();
  for(int i=0;i<n;++i){
   history[0][next]=left[i];history[1][next]=right[i];
   if(filled<capacity)++filled;
   if(aligned){const auto delay=std::size_t(latency);const auto tap=next>=delay?next-delay:capacity-(delay-next);
    for(int ch=0;ch<2;++ch)dry[ch][std::size_t(i)]=std::size_t(latency)<filled?history[ch][tap]:0.f;
   }
   if(++next==capacity)next=0;
  }
  return aligned;
 }
 void copyAligned(float* left,float* right,int n)const noexcept {for(int i=0;i<n;++i){left[i]=dry[0][std::size_t(i)];right[i]=dry[1][std::size_t(i)];}}
 void addAligned(float* left,float* right,int n)const noexcept {for(int i=0;i<n;++i){left[i]+=dry[0][std::size_t(i)];right[i]+=dry[1][std::size_t(i)];}}
 void subtract(float* left,float* right,int n)const noexcept {
  for(int i=0;i<n;++i){left[i]=dry[0][std::size_t(i)]-left[i];right[i]=dry[1][std::size_t(i)]-right[i];}
 }
};
}
