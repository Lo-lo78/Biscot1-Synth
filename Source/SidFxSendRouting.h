// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidPlayerParameters.h"
#include <array>
#include <algorithm>
namespace biscot {
inline constexpr int sidFxSendBlockSize=256;
using SidFxTapBlock=std::array<std::array<float,sidFxSendBlockSize>,10>;
struct SidFxRoutingBlock {
 std::array<bool,4> send{};
 std::array<std::array<std::array<float,sidFxSendBlockSize>,2>,4> input{};
};
inline std::array<float*,10> sidFxTapPointers(SidFxTapBlock& taps){std::array<float*,10> ptr{};for(size_t i=0;i<ptr.size();++i)ptr[i]=taps[i].data();return ptr;}
template<class Mix> void sidBuildFxRouting(SidFxRoutingBlock& out,const SidFxTapBlock& taps,int n,const Mix& mix){
 const float master=mix[45]/100.f,width=mix[46]/100.f;
 for(size_t slot=0;slot<4;++slot){const auto base=sidFxModeIndex(slot);out.send[slot]=mix[base]>=.5f;
  std::array<float,5> gains{};for(size_t source=0;source<5;++source)gains[source]=std::clamp(mix[base+1+source],0.f,200.f)/100.f;
  for(int i=0;i<n;++i){float l=0,r=0;for(size_t source=0;source<5;++source){l+=taps[2*source][i]*gains[source];r+=taps[2*source+1][i]*gains[source];}
   if(width==1.f){out.input[slot][0][i]=l*master;out.input[slot][1][i]=r*master;}
   else{const float mid=(l+r)*.5f,side=(l-r)*.5f*width;out.input[slot][0][i]=(mid+side)*master;out.input[slot][1][i]=(mid-side)*master;}
  }
 }
}
}
