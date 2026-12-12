// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidWaveCore.h"
namespace biscot {
// Monitoring only. This independent oscillator borrows the immutable tables
// prepared by Biscot, but never changes a live voice or the active SID session.
class SidDownloadNotice {
 unsigned sample=0;
 double phase=0.;
 bool running=false;
public:
 bool active()const noexcept{return running;}
 void start()noexcept{sample=0;phase=0.;running=true;}
 float next(const SidWaveCore& waves,double rate)noexcept{
  if(!running)return 0.f;
  rate=std::max(1.,rate);const double t=double(sample++)/rate;
  if(t>=.32){running=false;return 0.f;}
  const double local=t<.16?t:t-.16,increment=(t<.16?523.2511306:783.990872)/rate;
  const double envelope=std::clamp(std::min(local/.006,(.145-local)/.025),0.,1.);
  const float cue=float(.09*envelope*waves.pulseMip(SidWaveCore::mip(increment),phase,.5));
  phase=SidWaveCore::wrap(phase+increment);return cue;
 }
};
}
