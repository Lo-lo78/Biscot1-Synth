#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include "SidWaveCore.h"
#include "SidLiveNoisePitch.h"

namespace biscot {
// No effective Ring or Sync on ANY operator. Each voice is independent here.
// Keep oldPhase and both noise histories identical to the adaptive path.
// Param and Round are the actual sample-rate live reader and host rounding.
template<class Voices,class Param,class Round>
inline std::array<double,3> renderLiveOscillators1x(
    Voices& voices,const SidWaveCore& waveCore,
    const std::array<double,3>& increments,const std::array<double,3>& widths,
    float noiseCharacter,bool noiseCharacterChanged,Param param,Round integer,
    std::array<SidResidPulseTables::LiveCache,3>& pulseCaches,
    const std::array<double,3>& noiseIncrements){
 std::array<double,3> accumulated{};
 for(int i=0;i<3;++i){
  auto& v=voices[(size_t)i];
  const bool active=v.note>=0||v.amp.stage!=0;
  v.oldPhase=v.phase;
  if(param(100+i)>0.5f){v.phase=0.;continue;}
  if(!active)continue;
  v.phase+=increments[(size_t)i];
  if(v.phase>=1.)v.phase-=std::floor(v.phase);
    // The clean noise retains its original 4 updates per oscillator cycle.
    // SID's 23-bit shift register is clocked at the rising edge of phase
    // accumulator bit 19: 16 rises per 24-bit oscillator cycle.
    const double clockDelta=noiseIncrements[(size_t)i];
    v.cleanNoiseClock+=clockDelta*4.;
    v.noiseClock+=clockDelta*16.;
    bool updated=false;
    while(v.cleanNoiseClock>=1.){
     v.cleanNoiseClock-=1.;
     v.cleanNoiseSeed=(v.cleanNoiseSeed*1103515245ULL+12345ULL)%2147483647ULL;
     v.cleanNoiseValue=(float)((double)v.cleanNoiseSeed/1073741823.5-1.);
     updated=true;
    }
    // Always advance the SID register, even when Noise Character is zero:
    // automating the blend must never alter its phase or sequence.
    while(v.noiseClock>=1.){
     v.noiseClock-=1.;
     uint32_t sid=(uint32_t)(v.sidNoiseSeed&0x7fffffULL);
     if(sid==0)sid=0x7fffffU;
     const uint32_t feedback=((sid>>17)^(sid>>22))&1U;
     sid=((sid<<1)&0x7fffffU)|feedback;
     v.sidNoiseSeed=sid;
     const int dac=((sid>>22)&1U)*128+((sid>>20)&1U)*64+
       ((sid>>16)&1U)*32+((sid>>13)&1U)*16+
       ((sid>>11)&1U)*8+((sid>>7)&1U)*4+
       ((sid>>4)&1U)*2+((sid>>2)&1U);
     v.sidNoiseValue=(float)(dac/127.5-1.);
     updated=true;
    }
    if(updated || noiseCharacterChanged)
     v.noise=v.cleanNoiseValue*(1.f-noiseCharacter)+v.sidNoiseValue*noiseCharacter;

  // No source-oscillator reads or MSB edges in this path. Preserve the
  // original zero-initialized accumulation (including signed zero).
  int shape=integer(param(22+i));
  if(shape<8&&shape!=3&&param(270+i)>0.5f)shape=sidLiveNoiseWave(shape);
  const int base=SidWaveCore::noiseTonalWave(shape);
  double sample=waveCore.render1x(base,v.phase,increments[(size_t)i],
      widths[(size_t)i],v.noise,param(5)>0.5f,pulseCaches[(size_t)i]);
  if(shape==3||shape>=8){const auto settings=sidReadNoise([&](int f){return param(sidLiveNoiseFirst+3*f+i);});
   const double noise=settings.transform(v.noise,std::uint32_t(v.sidNoiseSeed)^std::uint32_t(v.cleanNoiseSeed),v.noiseClock);
   sample=shape==3?noise*settings.gain():settings.fuse(sample,noise);
  }
  accumulated[(size_t)i]+=sample;
 }
 return accumulated;
}
} // namespace biscot
