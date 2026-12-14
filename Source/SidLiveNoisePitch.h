#pragma once
#include <algorithm>
#include <cmath>
#include "SidExactMemo.h"
namespace biscot {
inline float liveFixedTonalPitch(float pitch,float fine,float modulation,float trackerShift=0.f) noexcept {
 return 60.f+(pitch-trackerShift)+fine/100.f+modulation;
}
// C4 reference for Fixed. Chromatic includes all effective tonal pitch
// modulation, with the offset applied before the existing 0.45 Fs limit.
// A neutral chromatic setting returns the original increment exactly.
inline double liveNoiseIncrement(SidLiveTuningMemo& memo,double tonalPitch,
 double tonalIncrement,double sampleRate,float offset,bool fixed,bool reuseTonal=true) noexcept {
 if(reuseTonal&&!fixed&&offset==0.f)return tonalIncrement;
 const double pitch=(fixed?60.:tonalPitch)+std::clamp(double(offset),-48.,48.);
 return sidLiveTuning(memo,pitch,sampleRate,[&]{
  return std::min(sampleRate*0.45,440.*std::pow(2.,std::clamp((pitch-69.)/12.,-130.,130.)));
 })[1];
}
}
