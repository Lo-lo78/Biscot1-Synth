#include "../Source/SidLiveFilterCore.h"
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace biscot;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
static bool eq(double a,double b){return std::bit_cast<uint64_t>(a)==std::bit_cast<uint64_t>(b);}
int main(){
 SidFilterCore ref[2];SidLiveFilterCore fast[2],uncached[2];SidLiveFilterCore::CoefficientCache shared;
 // Shared pure coefficients, independent stereo state, including engine/rate switches.
 constexpr double rates[]{44100.,48000.,96000.,192000.};
 unsigned frames=0;
 for(double sr:rates)for(int model=0;model<3;++model){
  for(int i=0;i<32000;++i){
   if(i%8000==0)for(int c=0;c<2;++c){ref[c].reset();fast[c].reset();uncached[c].reset();}
   const int section=i/8000;
   const double fc=section==1||section==3?double((i*17)%2300)-100.:1024.;
   const double res=section>=2?double(i%151)/10.:7.5;
   const double ro=section==3?double(i%101)/100.:.25;
   const int modes=(i/1000)%8;
   const double lg=double(i%17)/8.,bg=double(i%23)/11.,hg=double(i%29)/14.;
   const double x=std::sin(i*.093)*.2,y=i%8000<4000?x:std::sin(i*.071)*.3;
   for(int c=0;c<2;++c){
    const double input=c?y:x;
    auto run=[&](auto& f,auto... cache){return f.process(input,fc,res,sr,model==1,modes&1,modes&2,modes&4,lg,bg,hg,ro,model==2,cache...);};
    const double a=run(ref[c]),b=run(fast[c],&shared),d=run(uncached[c]);
    check(eq(a,b)&&eq(a,d),"filter output differs");
    check(fast[c].sameState(ref[c])&&uncached[c].sameState(ref[c]),"filter state differs");
   }
   ++frames;
  }
 }
 std::cout<<frames<<" stereo frames, "<<frames*2<<" channel samples: exact output and state\n";
}
