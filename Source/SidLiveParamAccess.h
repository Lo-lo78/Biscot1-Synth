#pragma once
#include "DualSidSynth.h"
#include "SidArpSustain.h"
#include <atomic>
#include <cassert>
namespace biscot {
// No value snapshot or block-rate cache: keep host automation at sample rate.
// Only the live oscillator/filter/LFO path may use this restricted reader.
enum class SynthParamPath { generic, single, dual, trackerSingle, trackerDual };
template<SynthParamPath Path>
inline constexpr bool soundTrackerParamPath=Path==SynthParamPath::trackerSingle||Path==SynthParamPath::trackerDual;
template<SynthParamPath Path, std::size_t N>
inline float readLiveSynthParam(const std::array<std::atomic<float>*,N>& values,
                                int index,int dualMode) noexcept {
 static_assert(Path==SynthParamPath::single||Path==SynthParamPath::dual);
 assert(index>=2 && std::size_t(index)<N && !isDigiLocalParameter(index));
 if constexpr(Path==SynthParamPath::dual){
  if(index==3)return float(dualMode);
  if(index==2||(index>=265&&index<=268))return 0.f;
 }
 const auto* p=values[std::size_t(index)];
 return p?p->load(std::memory_order_relaxed):0.f;
}
// Only called by the MIDI-triggered Tracker DSP, never the Song editor or
// Digi/Fragment parameter editor. Preserve the generic reader's precedence:
// synthetic MIDI mode, forced Main routing on Dual, Pattern, then host value.
// Host and override atomics are still read at the original sample rate.
template<SynthParamPath Path, std::size_t N>
inline float readSoundTrackerSynthParam(const std::array<std::atomic<float>*,N>& values,
 const std::atomic<bool>& enabled,const std::array<std::atomic<bool>,N>& mask,
 const std::array<std::atomic<float>,N>& overrides,int index,int internalMode,
 const std::array<float,3>& pitch) noexcept {
 static_assert(soundTrackerParamPath<Path>);
 assert(index>=2 && std::size_t(index)<N && !isDigiLocalParameter(index));
 if(index==3)return float(internalMode);
 if constexpr(Path==SynthParamPath::trackerDual){
  if(index==2||(index>=265&&index<=268))return 0.f;
 }
 const auto slot=std::size_t(index);
 const auto* p=values[slot];
 const float value=enabled.load(std::memory_order_relaxed)&&mask[slot].load(std::memory_order_relaxed)
  ?overrides[slot].load(std::memory_order_relaxed):(p?p->load(std::memory_order_relaxed):0.f);
 return index>=25&&index<=27?value+pitch[std::size_t(index-25)]:value;
}
template<SynthParamPath Path, std::size_t N>
inline bool liveSynthChordMaster(const std::array<std::atomic<float>*,N>& values,
                                 int dualMode,bool dualMaster) noexcept {
 static_assert(Path!=SynthParamPath::generic);
 if constexpr(soundTrackerParamPath<Path>)return false;
 else if constexpr(Path==SynthParamPath::dual)return dualChordSharing(dualMode,dualMaster);
 else return chordMasterEnabled(int(readLiveSynthParam<Path>(values,3,dualMode)),
                                readLiveSynthParam<Path>(values,230,dualMode)>.5f);
}
}
