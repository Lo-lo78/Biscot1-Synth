#include "../Source/SidSongFade.h"
#include <iostream>
#include <cmath>
using namespace biscot;
int main(){
 int cases=0;
 for(int curve=0;curve<5;++curve)for(double start:{0.,1500.,100000.})for(double duration:{500.,5000.,10000.}){
  const double end=start+duration;
  SidSongFade fade{100,200,curve,curve};
  if(sidSongFadeGain(fade,start,start,end)!=0||sidSongFadeGain(fade,end,start,end)!=0)return 1;
  if(std::abs(sidSongFadeGain(fade,start+250,start,end)-1.f)>1e-6)return 2;
  float previous=0;
  for(int i=0;i<=100;++i){auto gain=sidSongFadeGain(fade,start+i,start,end);if(gain<previous||gain>1)return 3;previous=gain;}
  previous=1;
  for(int i=200;i>=0;--i){auto gain=sidSongFadeGain(fade,end-i,start,end);if(gain>previous||gain<0)return 4;previous=gain;}
  if(sidSongFadeGain({},start,start,end)!=1.f||sidSongFadeGain({},end,start,end)!=1.f)return 5;
  if(sidSongFadeGain(fade,start+250,start,-1)!=1.f)return 6;
  ++cases;
 }
 std::cout<<cases<<" fade curve/timing cases passed\n";
}
