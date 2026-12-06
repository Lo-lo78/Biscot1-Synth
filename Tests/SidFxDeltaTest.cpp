// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFxDelta.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace biscot;
#define CHECK(x) do { if(!(x)) throw std::runtime_error("FX delta check failed: " #x); } while(false)
using Stereo=std::array<std::vector<float>,2>;
static Stereo signal(int length){Stereo x;for(auto& c:x)c.resize(length);for(int i=0;i<length;++i){x[0][i]=float(i%103-51)/64.f;x[1][i]=float(i%83-41)/64.f;}return x;}
static Stereo stage(const Stereo& in,int latency,int block,float gain,int onAt,bool resetAtSwitch=false){
 SidFxDelta d;d.prepare(block);CHECK(d.supports(latency));CHECK(!d.supports(-1));CHECK(!d.supports(SidFxDelta::reserveLatency+1));
 Stereo wet;const int total=int(in[0].size());for(auto& c:wet)c.resize(total);
 int origin=0;
 for(int off=0;off<total;){
  int n=std::min(block,total-off);if(off<onAt)n=std::min(n,onAt-off);
  if(resetAtSwitch&&off==onAt){d.reset();origin=off;}
  const bool audition=off>=onAt;
  CHECK(d.capture(in[0].data()+off,in[1].data()+off,n,latency,audition)==audition);
  for(int ch=0;ch<2;++ch)for(int i=off;i<off+n;++i)wet[ch][i]=i-latency>=origin?gain*in[ch][i-latency]:0.f;
  if(audition)d.subtract(wet[0].data()+off,wet[1].data()+off,n);
  for(int ch=0;ch<2;++ch)for(int i=off;i<off+n;++i){const float dry=i-latency>=origin?in[ch][i-latency]:0.f;const float expected=audition?dry*(1.f-gain):dry*gain;CHECK(std::abs(wet[ch][i]-expected)<1e-6f);}
  off+=n;
 }
 return wet;
}
int main(){try{
 int cases=0;
 for(int delay:{0,1,17,255,256,1024,32768})for(int block:{1,17,256,513})for(float gain:{0.f,.5f,1.f,1.5f}){
  const int length=delay+1201;auto input=signal(length);stage(input,delay,block,gain,333);++cases;
 }
 // Verify reset, ring wrap, maximal supported latency, and serial FX latency.
 auto input=signal(SidFxDelta::reserveLatency+2049);
 stage(input,SidFxDelta::reserveLatency,256,.5f,19);++cases;
 stage(input,17,256,1.f,1000,true);++cases;
 auto x=signal(4096);auto first=stage(x,127,17,.5f,0);auto second=stage(first,512,256,.25f,5000);auto third=stage(second,33,513,1.f,5000);
 for(int ch=0;ch<2;++ch)for(int i=0;i<4096;++i)CHECK(third[ch][i]==(i>=672?x[ch][i-672]*.125f:0.f));++cases;
 // A changing latency selects a different history tap without allocation or stale data.
 SidFxDelta d;d.prepare(64);auto a=signal(512);float l[64],r[64];for(int off=0;off<512;off+=64){int delay=off<256?7:53;CHECK(d.capture(a[0].data()+off,a[1].data()+off,64,delay,true));for(int i=0;i<64;++i){int t=off+i-delay;l[i]=t>=0?a[0][t]:0.f;r[i]=t>=0?a[1][t]:0.f;}d.subtract(l,r,64);for(int i=0;i<64;++i)CHECK(l[i]==0.f&&r[i]==0.f);}++cases;
 // The Original path taps the entire rack input, not a downstream wet signal.
 for(int latency:{0,1,17,672,1024}){auto dry=signal(2048);SidFxDelta history;history.prepare(256,4096);float l[256],r[256];for(int off=0;off<2048;off+=256){const bool original=off>=768;CHECK(history.capture(dry[0].data()+off,dry[1].data()+off,256,latency,original)==original);std::fill_n(l,256,99.f);std::fill_n(r,256,-99.f);if(original){history.copyAligned(l,r,256);for(int i=0;i<256;++i){const int t=off+i-latency;CHECK(l[i]==(t>=0?dry[0][t]:0.f));CHECK(r[i]==(t>=0?dry[1][t]:0.f));}}}++cases;}
 // Hard F9 boundary: old audition samples must not leak via the rack dry history.
 for(int latency:{0,1,17,256,672}){SidFxDelta history;history.prepare(128,1024);
  float oldL[128],oldR[128],freshL[128],freshR[128],l[128],r[128];
  std::fill_n(oldL,128,9.f);std::fill_n(oldR,128,-9.f);std::fill_n(freshL,128,.25f);std::fill_n(freshR,128,-.5f);
  for(int off=0;off<1024;off+=128)history.capture(oldL,oldR,128,latency,false);
  history.reset();
  for(int off=0;off<1024;off+=128){CHECK(history.capture(freshL,freshR,128,latency,true));history.copyAligned(l,r,128);for(int i=0;i<128;++i){CHECK(l[i]==(off+i<latency?0.f:.25f));CHECK(r[i]==(off+i<latency?0.f:-.5f));}}
  ++cases;
 }
 std::cout<<"FX Delta: "<<cases<<" stereo configurations passed (including serial inserts, reset, wrap and latency changes)\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
