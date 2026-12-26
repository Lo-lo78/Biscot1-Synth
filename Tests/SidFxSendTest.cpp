// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFxSendRouting.h"
#include "../Source/SidFxDelta.h"
#include "../Source/SidFxPlaylistMemory.h"
#include "../Source/SidSliceAutomation.h"
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace biscot;
#define CHECK(x) do {if(!(x))throw std::runtime_error("FX send: " #x);}while(false)
using Mix=std::array<float,sidPlayerParameters.size()>;
static Mix defaults(){Mix m{};for(size_t i=0;i<m.size();++i)m[i]=sidPlayerParameters[i].initial;return m;}
int main()try{
 auto m=defaults();SidFxTapBlock taps{};SidFxRoutingBlock routing{};
 for(size_t s=0;s<5;++s){taps[s*2].fill(float(s+1));taps[s*2+1].fill(-float(s+1)*2.f);}
 sidBuildFxRouting(routing,taps,256,m);
 for(size_t j=0;j<4;++j){CHECK(!routing.send[j]);CHECK(routing.input[j][0][0]==15.f);CHECK(routing.input[j][1][0]==-30.f);const auto mode=sidFxModeIndex(j);CHECK(sidSliceDiscrete(mode));for(size_t k=1;k<=5;++k){CHECK(sidSliceEligible(mode+k));CHECK(!sidSliceDiscrete(mode+k));CHECK(sidBaseParameter(mode+k)==mode+k);CHECK(sidChipParameter(mode+k,2)==mode+k);m[mode+k]=0.f;}}
 for(size_t slot=0;slot<4;++slot)for(size_t src=0;src<5;++src){m[sidFxModeIndex(slot)]=1.f;m[sidFxModeIndex(slot)+src+1]=200.f;sidBuildFxRouting(routing,taps,17,m);CHECK(routing.send[slot]);CHECK(routing.input[slot][0][16]==2.f*float(src+1));CHECK(routing.input[slot][1][16]==-4.f*float(src+1));for(size_t j=0;j<4;++j)if(j!=slot)CHECK(routing.input[j][0][0]==0.f);m[sidFxModeIndex(slot)+src+1]=0.f;}
 m[sidFxModeIndex(0)+1]=100.f;m[45]=50.f;m[46]=0.f;sidBuildFxRouting(routing,taps,1,m);CHECK(routing.input[0][0][0]==-.25f&&routing.input[0][1][0]==-.25f);
 // Each slot can independently select each of the nine YM3812 channels.
 m=defaults();for(size_t slot=0;slot<4;++slot)for(size_t src=1;src<=5;++src)m[sidFxModeIndex(slot)+src]=0.f;
 for(size_t v=0;v<oplVoices;++v){taps[sidRegisterFxTapChannels+2*v].fill(float(v+1));taps[sidRegisterFxTapChannels+2*v+1].fill(-float(v+1));}
 for(size_t slot=0;slot<4;++slot)for(size_t v=0;v<oplVoices;++v){const auto id=sidOplFxSendIndex(slot,v);CHECK(sidSliceEligible(id)&&!sidSliceDiscrete(id)&&sidIsFxSendLevel(id)&&sidFxModeForLevel(id)==sidFxModeIndex(slot));CHECK(sidBaseParameter(id)==id&&sidChipParameter(id,14)==id);m[sidFxModeIndex(slot)]=1;m[id]=200;sidBuildFxRouting(routing,taps,256,m);for(size_t s=0;s<4;++s){CHECK(routing.input[s][0][255]==(s==slot?2.f*float(v+1):0.f));CHECK(routing.input[s][1][255]==(s==slot?-2.f*float(v+1):0.f));}m[id]=0;}
 CHECK(sidParseScrubZoom("0.001")==1&&sidParseScrubZoom("30.000")==30000&&sidParseScrubZoom("1.234")==1234&&sidParseScrubZoom("0.000")==0&&sidParseScrubZoom("30.001")==0&&sidParseScrubZoom("1.2345")==0);
 CHECK(sidAdjacentScrubZoom(1,-1)==1&&sidAdjacentScrubZoom(30000,1)==30000&&sidAdjacentScrubZoom(1234,1)==2000&&sidAdjacentScrubZoom(1234,-1)==1000);
 // The two history taps are the exact operations used by the rack: input
 // delay by all previous stages, dry delay by own stage, add wet only.
 int cases=0;
 for(int prefix:{0,1,7,128,513})for(int own:{0,1,19,256,1024})for(int block:{1,17,256}){
  const int length=prefix+own+1000;SidFxDelta dry,send;dry.prepare(block,own);send.prepare(block,prefix);
  std::array<std::vector<float>,2> main,source,delayed,wet;
  for(int c=0;c<2;++c){main[c].resize(length);source[c].resize(length);delayed[c].resize(length);wet[c].resize(length);for(int i=0;i<length;++i){source[c][i]=float((i*(c+2))%31-15)/16.f;main[c][i]=i>=prefix?float(((i-prefix)*(c+1))%17-8)/8.f:0.f;}}
  for(int off=0;off<length;){const int n=std::min(block,length-off);CHECK(dry.capture(main[0].data()+off,main[1].data()+off,n,own,true));CHECK(send.capture(source[0].data()+off,source[1].data()+off,n,prefix,true));send.copyAligned(delayed[0].data()+off,delayed[1].data()+off,n);for(int c=0;c<2;++c)for(int i=off;i<off+n;++i){CHECK(delayed[c][i]==(i>=prefix?source[c][i-prefix]:0.f));wet[c][i]=i>=own?delayed[c][i-own]*.25f:0.f;}
   dry.addAligned(wet[0].data()+off,wet[1].data()+off,n);for(int c=0;c<2;++c)for(int i=off;i<off+n;++i){const float expected=(i>=prefix+own?source[c][i-prefix-own]*.25f:0.f)+(i>=own?main[c][i-own]:0.f);CHECK(wet[c][i]==expected);}off+=n;}
  ++cases;
 }
 struct Slot{int identity;bool occupied;};using Rack=std::array<Slot,4>;Rack before{{{1,true},{2,true},{3,true},{0,false}}};Rack after{{{3,true},{4,true},{1,true},{0,false}}};CHECK((sidFxSlotMap(before,after)==std::array<int,4>{2,-1,0,-1}));
 std::cout<<"FX sends: 56 independent source/slot combinations, scrub zoom, defaults, 200%, master width/gain, slice and host IDs, "<<cases<<" latency combinations and stable slot identity remapping passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
