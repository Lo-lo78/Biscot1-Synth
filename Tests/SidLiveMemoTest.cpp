#include "../Source/SidLiveFilterCore.h"
#include "../Source/DualSidSynth.h"
#include <bit>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <algorithm>
using namespace biscot;
static void check(bool b,const char* why){if(!b){std::cerr<<why<<'\n';std::exit(1);}}
static bool equal(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
int main(){
 check(catalog[230-2].initial==1.f,"Single Chord factory Op1 Master");
 for(double sr:{44100.,48000.,96000.})for(int model=0;model<3;++model){
  SidFilterCore refL,refR;SidLiveFilterCore fastL,fastR;SidLiveFilterCore::CoefficientCache cacheL,cacheR;
  int shares=0;
  for(int i=0;i<32000;++i){
   if(i%8000==0){refL.reset();refR.reset();fastL.reset();fastR.reset();}
   const double x=std::sin(i*.093)*.2, y=i%8000<4000?x:std::sin(i*.07)*.3;
   const double fc=i%8000<6000?1200.:double((i*7)%2048);
   const double res=i%2000<1000?7.5:double(i%16);
   const double offset=i%8000<7000?0.:.25;
   const int modes=(i/1000)%8;
   auto run=[&](auto& f,double in,auto... cache){return f.process(in,fc,res,sr,model==1,modes&1,modes&2,modes&4,1.,.75,1.25,offset,model==2,cache...);};
   const bool share=equal(x,y)&&fastL.sameState(fastR);
   const double a=run(refL,x),b=run(refR,y);
   const double c=run(fastL,x,&cacheL);double d;
   if(share){fastR=fastL;d=c;++shares;}else d=run(fastR,y,&cacheR);
   check(equal(a,c)&&equal(b,d),"cached or shared filter output differs");
   check(fastL.sameState(refL)&&fastR.sameState(refR),"filter history differs");
  }
  check(shares>0,"no shared stereo frames tested");
 }
 SidExactMemo<double,2> memo;int calculations=0;
 for(int i=0;i<10000;++i){const double pitch=i/100,rate=i<5000?44100.:48000.;
  const auto compute=[&]{return std::min(rate*.45,440.*std::pow(2.,std::clamp((pitch-69.)/12.,-130.,130.)));};
  check(equal(memo.get({pitch,rate},[&]{++calculations;return compute();}),compute()),"pitch differs");
 }
 check(calculations==100,"static pitch not cached");
 SidExactMemo<double,1> sign;check(equal(sign.get({0.},[]{return 0.;}),0.),"zero");check(equal(sign.get({-0.},[]{return -0.;}),-0.),"signed zero key");
 std::cout<<"Exact live coefficient, pitch, stereo split and merge, and factory Chord tests passed\n";
}
