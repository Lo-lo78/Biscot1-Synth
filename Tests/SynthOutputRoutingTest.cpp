#include "../Source/SynthOutputRouting.h"
#include "../Source/ParameterCatalog.h"
#include "../Source/SidOutputStage.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <bit>
#include <cstdint>
#include <random>
using namespace biscot;
int main(){
 static_assert(catalog.size()==311);
 static_assert(catalog[293].index==295);
 static_assert(catalog[305].initial==0.f);
 const std::array<float,8> sources{{1.f,2.f,3.f,4.f,5.f,6.f,7.f,8.f}};
 const auto all=synthBusMix({{0,0,0,0}},sources);
 assert(all.dry[0][0]==9.f && all.dry[0][1]==12.f);
 assert(all.filtered[0][0]==7.f && all.filtered[0][1]==8.f);
 for(int bus=1;bus<7;++bus)assert(!all.assigned[bus]&&all.dry[bus][0]==0&&all.filtered[bus][0]==0);
 const auto split=synthBusMix({{1,1,2,5}},sources);
 assert(!split.assigned[0]&&split.dry[0][0]==0&&split.filtered[0][0]==0);
 assert(split.dry[1][0]==4.f&&split.dry[1][1]==6.f);
 assert(split.dry[2][0]==5.f&&split.dry[2][1]==6.f);
 assert(split.filtered[5][0]==7.f&&split.filtered[5][1]==8.f);
 for(int bus=0;bus<7;++bus){const auto r=synthBusMix({{bus,bus,bus,bus}},sources);for(int b=0;b<7;++b)assert(r.assigned[b]==(b==bus));}
 // The old all-main arithmetic uses the same float additions and 6581 weighting.
 for(bool model:{false,true}){
  SidOutputStage a,b;a.prepare(48000);b.prepare(48000);
  for(int n=0;n<1000;++n){
   std::array<float,8> x{};for(int i=0;i<8;++i)x[i]=float((n+i*7)%29-14)*0.023f;
   const auto r=synthBusMix({{0,0,0,0}},x);
   float dry=0;for(int i=0;i<3;++i)dry+=x[2*i];
   double old=(dry*(model?1.122018454:1.0)+x[6])/1.0001;
   double now=(r.dry[0][0]*(model?1.122018454:1.0)+r.filtered[0][0])/1.0001;
   if(model){old=old*.88+SidOutputStage::softclip(old*1.006)/1.006*.12;now=now*.88+SidOutputStage::softclip(now*1.006)/1.006*.12;}
   assert(a.process(old,model)==b.process(now,model));
  }
 }
 // Exact direct-vs-general output comparison, including route automation,
 // independent channel histories, filter/mute exclusion and release to zero.
 for(int a=0;a<7;++a)for(int b=0;b<7;++b)for(int c=0;c<7;++c)for(int d=0;d<7;++d){
  const SynthRoutes routes{{a,b,c,d}};
  assert(synthMainOnly(false,routes)==(a==0&&b==0&&c==0&&d==0));
  assert(!synthMainOnly(true,routes));
 }
 std::mt19937 rng(831);
 auto equal=[](auto a,auto b){return std::bit_cast<std::array<unsigned char,sizeof(a)>>(a)==std::bit_cast<std::array<unsigned char,sizeof(b)>>(b);};
 unsigned frames=0;
 for(double sr:{44100.,48000.,96000.,192000.}){
  std::array<SidOutputStage,14> ref,fast;
  for(auto& stage:ref)stage.prepare(sr);
  for(auto& stage:fast)stage.prepare(sr);
  SynthRoutes previous{{-1,-1,-1,-1}};
  for(int n=0;n<96000;++n){
   const bool model=(n/137)%2!=0;
   const double norm=n%2?3.0001:1.0001;
   const double master=(n%103)*0.031;
   const float filterGain=float(n%43)*0.076f;
   SynthRoutes routes{{0,0,0,0}};
   if(n%997>=930)routes={{1,2,6,5}};
   if(routes!=previous){if(previous[0]>=0){for(auto& t:ref)t.reset();for(auto& t:fast)t.reset();}previous=routes;}
   std::array<float,8> src{};
   float dry[2]{};
   for(int op=0;op<3;++op){
    if((rng()&3)==0)continue; // routed to filter or muted
    for(int ch=0;ch<2;++ch){
     const float x=n%211<20? -0.f:float(int(rng()%20001)-10000)*.00031f;
     src[2*op+ch]=x;dry[ch]+=x;
    }
   }
   const std::array<float,2> filtered{{n%109?float(int(rng()%10001)-5000)*.00041f:-0.f,
                                      n%111?float(int(rng()%10001)-5000)*.00041f:-0.f}};
   for(int ch=0;ch<2;++ch)src[6+ch]=filtered[ch]*filterGain;
   const auto mix=synthBusMix(routes,src);
   std::array<float,14> refOut{},fastOut{};
   const auto general=[&](auto& stages,auto& out){
    for(int bus=0;bus<7;++bus)if(mix.assigned[bus])for(int ch=0;ch<2;++ch){
     double v=(mix.dry[bus][ch]*(model?1.122018454:1.0)+mix.filtered[bus][ch])/norm;
     if(model){const double dirty=SidOutputStage::softclip(v*1.006)/1.006;v=v*0.88+dirty*0.12;}
     out[2*bus+ch]=(float)(stages[2*bus+ch].process(v,model)*master);
    }
   };
   general(ref,refOut);
   if(synthMainOnly(false,routes)){
    for(int ch=0;ch<2;++ch)fastOut[ch]=synthMainOutput(dry[ch],filtered[ch]*filterGain,norm,model,master,fast[ch]);
   }else general(fast,fastOut);
   for(int i=0;i<14;++i){
    assert(equal(refOut[i],fastOut[i]));
    assert(equal(ref[i].lowpass,fast[i].lowpass));
    assert(equal(ref[i].previousLowpass,fast[i].previousLowpass));
    assert(equal(ref[i].previousHighpass,fast[i].previousHighpass));
   }
   ++frames;
  }
 }
 std::cout<<"OK: "<<frames<<" stereo/multibus frames, bit-exact 14 outputs and amplifier histories\n";
 std::cout<<"OK: seven exclusive destinations, summing, empty Main, unchanged all-Main arithmetic\n";
}
