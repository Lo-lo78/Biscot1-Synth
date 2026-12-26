// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include "SidChipCapacity.h"
namespace biscot {
// SID v5, bits 6-7 = layout, bits 8-9 = mode. Keep this independent
// of the installed engine capacity: the format can describe up to 15 chips.
// https://github.com/libsidplayfp/readSID/blob/main/SID_file_format.txt
inline constexpr unsigned sidFormatMaxChips=15;
enum class SidChipPosition : uint8_t { legacy=0, left=1, center=2, right=3 };
using SidV5Positions=std::array<SidChipPosition,sidFormatMaxChips>;
inline constexpr SidV5Positions sidV5Positions(unsigned count,unsigned flags) noexcept {
 using P=SidChipPosition;SidV5Positions result{};
 if(count==0||count>sidFormatMaxChips)return result;
 const unsigned layout=(flags>>6)&3,mode=(flags>>8)&3;
 unsigned pos=0;auto add=[&](P p,unsigned n=1){while(n--&&pos<count)result[pos++]=p;};
 auto alternating=[&](unsigned n,P first=P::left){for(unsigned i=0;i<n;++i)add(i%2?(first==P::left?P::right:P::left):first);};
 if(count==1||layout==3){add(P::center,count);return result;}
 const unsigned side=count/3,center=count-2*side;
 if(mode==0||mode==1){
  const auto l=mode==1?P::right:P::left,r=mode==1?P::left:P::right;
  if(layout==0)alternating(count,l);
  else if(layout==1){for(unsigned i=0;i<count;++i)add(i%3==0?l:i%3==1?P::center:r);}
  else{if(mode==0)add(P::center,center);alternating(2*side,l);if(mode==1)add(P::center,center);}
 }else if(mode==2){
  if(layout==0){if(count==2){add(P::left);add(P::right);}else for(unsigned i=0;i<count;++i)add((i/2)%2?P::right:P::left);}
  else if(layout==1){auto group=[&](unsigned n){const auto s=(n+1)/3;add(P::left,s);add(P::center,n-2*s);add(P::right,s);};if(count>=10){group(6);group(count-6);}else group(count);}
  else{add(P::center,center);unsigned rest=side;if(rest==1){add(P::left);add(P::right);rest=0;}else if(rest%2){add(P::left,3);add(P::right,3);rest-=3;}while(rest){add(P::left,2);add(P::right,2);rest-=2;}}
 }else{
  if(layout==0){add(P::left,(count+1)/2);add(P::right,count/2);}
  else if(layout==1){add(P::left,side);add(P::center,center);add(P::right,side);}
  else{add(P::center,center);add(P::left,side);add(P::right,side);}
 }
 return result;
}
inline constexpr bool sidIsV5Header(const uint8_t* d,std::size_t n) noexcept{return d&&n>=124&&d[4]==0&&d[5]==5;}
inline constexpr bool sidIsWebSidHeader(const uint8_t* d,std::size_t n) noexcept{return d&&n>=124&&d[4]==0&&d[5]==0x4e;}
inline constexpr SidV5Positions sidWebSidPositions(const uint8_t* d,std::size_t n,unsigned count) noexcept {
 SidV5Positions out{};if(!sidIsWebSidHeader(d,n)||count<2||count>sidFormatMaxChips)return out;
 const auto end=(unsigned(d[6])<<8)|d[7];if(end>n||end<0x7a+2*(count-1))return out;
 bool left=false,right=false;for(unsigned c=0;c<count;++c){const bool r=(d[c?0x7b+2*(c-1):119]&0x40)!=0;out[c]=r?SidChipPosition::right:SidChipPosition::left;left|=!r;right|=r;}
 if(!left||!right)for(unsigned c=0;c<count;++c)out[c]=SidChipPosition::center;
 return out;
}
inline constexpr SidChipPosition sidPositionOverride(unsigned choice,SidChipPosition author) noexcept{return choice>=1&&choice<=3?static_cast<SidChipPosition>(choice):author;}
// Match libsidplayfp SimpleMixer's generic stereo reference: each side
// receives its own 1/sqrt(N) coefficient, including centered chips.
// Derive it from the author's layout, not live pan/mute or audio.
struct SidAuthorGains {float left=1.f,right=1.f;};
inline constexpr SidAuthorGains sidAuthorMixGain(unsigned count,const SidV5Positions& positions) noexcept {
 if(count==0||count>sidFormatMaxChips)return {};
 unsigned left=0,right=0;
 for(unsigned c=0;c<count;++c){
  const auto pos=positions[c];
  if(pos!=SidChipPosition::right)++left;
  if(pos!=SidChipPosition::left)++right;
 }
 // An empty author side is silent in Original. Use unity if a Compare
 // override moves a chip there, rather than silently muting that chip.
 return {sidReferenceGain(left?left:1),sidReferenceGain(right?right:1)};
}
struct SidStereoMatrix {
 float ll=1,lr=0,rl=0,rr=1;
 template<class T> void add(T& l,T& r,T a,T b)const noexcept {l+=a*ll+b*lr;r+=a*rl+b*rr;}
};
inline constexpr SidStereoMatrix sidScaleStereoMatrix(SidStereoMatrix m,float gain) noexcept {return {m.ll*gain,m.lr*gain,m.rl*gain,m.rr*gain};}
// A native frame tagged Main-only has six exactly zero auxiliary dry pairs.
// Delay and FX taps are independent and are always retained in the queue.
template<size_t N> inline void sidMixNativeFrame(std::array<float,N>& out,const std::array<float,N>& frame,const SidStereoMatrix& matrix,bool mainOnly) noexcept {
 static_assert(N>=14 && N%2==0);
 matrix.add(out[0],out[1],frame[0],frame[1]);
 if(!mainOnly)for(size_t j=2;j<14;j+=2)matrix.add(out[j],out[j+1],frame[j],frame[j+1]);
 for(size_t j=14;j<N;j+=2)matrix.add(out[j],out[j+1],frame[j],frame[j+1]);
}
inline constexpr SidStereoMatrix sidStereoMatrix(unsigned count,unsigned chip,SidChipPosition position,SidAuthorGains authorGain) noexcept {
 if(position==SidChipPosition::legacy)return {sidChipMixGain(count,chip,false),0,0,sidChipMixGain(count,chip,true)};
 if(position==SidChipPosition::left)return {authorGain.left*.5f,authorGain.left*.5f,0,0};
 if(position==SidChipPosition::right)return {0,0,authorGain.right*.5f,authorGain.right*.5f};
 return {authorGain.left,0,0,authorGain.right};
}
}
