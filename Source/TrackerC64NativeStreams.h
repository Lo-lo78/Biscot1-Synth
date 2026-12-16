// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
namespace biscot::c64tracker {
// A specialized occurrence program. The 6510 evaluates byte-affine and
// second-order recurrences, cyclic tails, or dictionary-coded residuals.
// This is an exact transform of the ordered trace, not an approximate LFO.
// mode: bits 0..3 = dictionary code width (0 = raw/cyclic), bits 4..5 =
// integration order, bit 6 = direct biased codes, bit 7 = no escape.
struct NativeStream {
 uint8_t mode=0,base=0;
 unsigned loop=0;
 std::vector<uint8_t> table,bytes,escapes;
 size_t size()const noexcept{return table.size()+bytes.size()+escapes.size();}
};
inline NativeStream packNativeStream(const std::vector<uint8_t>& values){
 NativeStream best;best.bytes=values;
 if(values.empty())return best;
 auto residual=values;
 for(unsigned order=0;order<3;++order){
  // An exact periodic suffix (including constant first/second differences)
  // needs only its initial prefix and one period, irrespective of duration.
  const unsigned n=unsigned(residual.size());unsigned prefix=n,period=0;
  uint64_t budget=std::max<uint64_t>(8192,std::min<uint64_t>(1000000,uint64_t(n)*64));
  for(unsigned p=1;p<=std::min(1024u,n/2)&&budget;++p){
   if(p>=prefix+period)break;
   unsigned start=n-p;
   while(start&&budget){--budget;if(residual[start-1]!=residual[start-1+p])break;--start;}
   if(n-start>=2*p&&start+p<prefix+period){prefix=start;period=p;}
  }
  if(prefix+period<best.size()){
   best={};best.mode=uint8_t(order<<4);best.loop=prefix;
   best.bytes.assign(residual.begin(),residual.begin()+prefix+period);
  }
  std::array<unsigned,256> histogram{},rank{};
  for(auto b:residual)++histogram[b];for(unsigned j=0;j<256;++j)rank[j]=j;
  std::sort(rank.begin(),rank.end(),[&](unsigned a,unsigned b){return histogram[a]!=histogram[b]?histogram[a]>histogram[b]:a<b;});
  unsigned distinct=0;while(distinct<256&&histogram[rank[distinct]])++distinct;
  for(unsigned width=1;width<=6;++width){
   const unsigned capacity=1u<<width;const bool full=distinct<=capacity;const unsigned count=full?capacity:capacity-1;
   uint64_t bits=uint64_t(n)*width;unsigned escaped=0;if(!full)for(unsigned j=count;j<distinct;++j)escaped+=histogram[rank[j]];
   if(count+(bits+7)/8+escaped>=best.size())continue;
   NativeStream candidate;candidate.mode=uint8_t((order<<4)|width|(full?128:0));
   std::array<uint8_t,256> codes;codes.fill(uint8_t(capacity-1));
   for(unsigned j=0;j<count;++j){candidate.table.push_back(uint8_t(rank[j]));codes[rank[j]]=uint8_t(j);}
   unsigned used=0;auto put=[&](unsigned v,unsigned w){for(unsigned b=w;b-->0;){if(!used)candidate.bytes.push_back(0);candidate.bytes.back()|=uint8_t(((v>>b)&1)<<(7-used));used=(used+1)&7;}};
   for(auto r:residual){const auto code=codes[r];put(code,width);if(!full&&code==capacity-1)candidate.escapes.push_back(r);}
   best=std::move(candidate);
  }
  // A contiguous modulo-256 residual range needs no dictionary. Select
  // the densest range and retain exceptional values as exact side literals.
  for(unsigned width=1;width<=6;++width){
   const unsigned capacity=1u<<width;
   for(bool full:{true,false}){
    const unsigned span=full?capacity:capacity-1;unsigned covered=0,base=0,sum=0;
    for(unsigned j=0;j<span;++j)sum+=histogram[j];
    for(unsigned b=0;b<256;++b){if(sum>covered){covered=sum;base=b;}sum-=histogram[b];sum+=histogram[(b+span)&255];}
    if(full&&covered!=n)continue;const unsigned escaped=n-covered;
    const uint64_t bits=uint64_t(n)*width;if((bits+7)/8+escaped>=best.size())continue;
    NativeStream candidate;candidate.mode=uint8_t((order<<4)|64|width|(full?128:0));candidate.base=uint8_t(base);
    unsigned used=0;auto put=[&](unsigned v){for(unsigned b=width;b-->0;){if(!used)candidate.bytes.push_back(0);candidate.bytes.back()|=uint8_t(((v>>b)&1)<<(7-used));used=(used+1)&7;}};
    for(auto r:residual){const unsigned code=uint8_t(r-base);if(code<span)put(code);else{put(capacity-1);candidate.escapes.push_back(r);}}
    best=std::move(candidate);
   }
  }
  uint8_t prev=0;for(auto& b:residual){const uint8_t old=b;b=uint8_t(b-prev);prev=old;}
 }
 return best;
}
inline std::vector<uint8_t> unpackNativeStream(const NativeStream& s,size_t count,std::vector<unsigned>* costs=nullptr){
 std::vector<uint8_t> out;out.reserve(count);if(!count)return out;
 if(s.bytes.empty())throw std::logic_error("Empty native occurrence program");
 const unsigned width=s.mode&15,order=(s.mode>>4)&3;const bool full=(s.mode&128)!=0;
 size_t cursor=0,bit=0,escapeCursor=0;uint8_t value=0,delta=0;
 auto get=[&](unsigned n){unsigned v=0;for(unsigned i=0;i<n;++i){v=(v<<1)|((s.bytes.at(bit/8)>>(7-bit%8))&1);++bit;}return v;};
 for(size_t i=0;i<count;++i){uint8_t r;unsigned cost;
  if(width){const auto k=get(width);const bool escape=!full&&k==(1u<<width)-1;r=escape?s.escapes.at(escapeCursor++):((s.mode&64)?uint8_t(s.base+k):s.table.at(k));cost=(width==4||width==2?190u:150u+33*width)+(escape?45u:0u);}
  else{r=s.bytes.at(cursor++);if(cursor==s.bytes.size())cursor=s.loop;cost=130;}
  if(order==2){delta=uint8_t(delta+r);r=delta;cost+=12;}
  if(order){value=uint8_t(value+r);cost+=12;}else value=r;
  out.push_back(value);if(costs)costs->push_back(cost);
 }
 return out;
}
inline std::vector<uint8_t> nativeStreamKey(const NativeStream& s){
 std::vector<uint8_t> out{s.mode,s.base,uint8_t(s.loop),uint8_t(s.loop>>8)};
 for(unsigned i=0;i<4;++i)out.push_back(uint8_t(s.bytes.size()>>(8*i)));
 out.insert(out.end(),s.table.begin(),s.table.end());out.insert(out.end(),s.bytes.begin(),s.bytes.end());out.insert(out.end(),s.escapes.begin(),s.escapes.end());return out;
}
}
