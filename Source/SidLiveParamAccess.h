#pragma once
#include "DualSidSynth.h"
#include "SidArpSustain.h"
#include <atomic>
#include <cassert>
namespace biscot {
// No value snapshot or block-rate cache: keep host automation at sample rate.
// Only the live oscillator/filter/LFO path may use this restricted reader.
enum class SynthParamPath { generic, single, dual };
template<SynthParamPath Path, std::size_t N>
inline float readLiveSynthParam(const std::array<std::atomic<float>*,N>& values,
                                int index,int dualMode) noexcept {
 static_assert(Path!=SynthParamPath::generic);
 assert(index>=2 && std::size_t(index)<N && !isDigiLocalParameter(index));
 if constexpr(Path==SynthParamPath::dual){
  if(index==3)return float(dualMode);
  if(index==2||(index>=265&&index<=268))return 0.f;
 }
 const auto* p=values[std::size_t(index)];
 return p?p->load(std::memory_order_relaxed):0.f;
}
template<SynthParamPath Path, std::size_t N>
inline bool liveSynthChordMaster(const std::array<std::atomic<float>*,N>& values,
                                 int dualMode,bool dualMaster) noexcept {
 static_assert(Path!=SynthParamPath::generic);
 if constexpr(Path==SynthParamPath::dual)return dualChordSharing(dualMode,dualMaster);
 else return chordMasterEnabled(int(readLiveSynthParam<Path>(values,3,dualMode)),
                                readLiveSynthParam<Path>(values,230,dualMode)>.5f);
}
}
