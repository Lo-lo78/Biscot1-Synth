#pragma once
#include <algorithm>
#include <cmath>
namespace biscot {
// Phase and direction are latched independently for each operator trigger.
// Only the next direction is shared by the synth.
struct SidEventPan {
 double phase=0.; float direction=1.f;
 void begin(float sign) noexcept {direction=sign;phase=0.;}
 float tick(float autoAmount,float autoCurve,float envAmount,float envCurve,float envelope,bool held,double rate) noexcept {
  float a=0.f,e=0.f;
  if(autoAmount!=0.f){
   if(autoCurve<=0.f)a=-direction*autoAmount*.01f;
   else {
    // Triangle: centre, first side, centre, opposite side, centre.
    const double p=phase;const double wave=p<.25?4.*p:p<.75?2.-4.*p:4.*p-4.;
    a=-direction*autoAmount*.01f*float(wave);
    if(held){const double factor=double(autoCurve)*.01;const double speed=.1+19.9*factor*factor;phase+=speed/std::max(1.,rate);if(phase>=1.)phase-=std::floor(phase);}
   }
  }
  if(envAmount!=0.f){const float gain=envCurve<=0.f?1.f:std::pow(std::clamp(envelope,0.f,1.f),1.f-.75f*std::clamp(envCurve*.01f,0.f,1.f));e=direction*envAmount*.01f*gain;}
  return a+e;
 }
};
}
