#include "../Source/SynthOutputRouting.h"
#include "../Source/ParameterCatalog.h"
#include "../Source/SidOutputStage.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
using namespace biscot;
int main(){
 static_assert(catalog.size()==294);
 static_assert(catalog.back().index==295);
 static_assert(catalog.back().initial==0.f);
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
 std::cout<<"OK: seven exclusive destinations, summing, empty Main, unchanged all-Main arithmetic\n";
}
