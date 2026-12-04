#include "../Source/SidEventPan.h"
#include <cmath>
#include <iostream>
int main(){
 biscot::SidEventPan a,b; a.begin(1);b.begin(-1);
 if(a.tick(100,0,0,0,0,true,1000)!=-1||b.tick(100,0,0,0,0,true,1000)!=1)return 1;
 a.begin(1);b.begin(-1);bool left=false,right=false;
 for(int i=0;i<100;++i){const float x=a.tick(100,100,0,0,0,true,1000),y=b.tick(100,100,0,0,0,true,1000);if(std::abs(x+y)>1e-6||(!i&&x!=0))return 2;left|=x<-.9;right|=x>.9;}
 if(!left||!right)return 3;
 a.begin(1);b.begin(-1);if(a.tick(0,0,100,100,0,true,1000)!=0||a.tick(0,0,100,100,1,true,1000)!=1||b.tick(0,0,100,0,0,true,1000)!=-1)return 4;
 a.begin(1);b.begin(-1);for(int i=0;i<10;++i){a.tick(100,100,0,0,0,true,1000);b.tick(50,20,0,0,0,true,1000);}
 const double phaseB=b.phase;const float directionB=b.direction;a.begin(1);if(b.phase!=phaseB||b.direction!=directionB||a.phase!=0.)return 5;
 if(a.tick(100,100,0,0,0,true,1000)!=0.f||b.tick(50,20,0,0,0,true,1000)<=0.f)return 6;
 std::cout<<"Event pan: centre start, alternating polarity, sustained sweep and envelope OK\n";
}
