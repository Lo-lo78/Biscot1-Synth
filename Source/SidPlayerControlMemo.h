// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidExactMemo.h"
#include "SidChipCapacity.h"
#include <algorithm>
#include <cmath>
namespace biscot {
// Cache only pure conversions, never a setter or a restored DSP state.
using SidPlayerPitchMemo=std::array<std::array<SidExactMemo<double,1>,3>,sidMaxChips>;
inline double sidPlayerPitchRatio(SidPlayerPitchMemo& memo,unsigned chip,unsigned voice,double semitones) noexcept {
 return memo[chip][voice].get({semitones},[&]{return std::exp2(semitones/12.);});
}
inline double sidPlayerNoiseRatio(SidExactMemo<double,1>& memo,double pitch) noexcept {
 const double clamped=std::clamp(pitch,-24.,24.);
 return memo.get({clamped},[&]{return std::exp2(clamped/12.);});
}
inline double sidPlayerFilterGain(SidExactMemo<double,1>& memo,double db) noexcept {
 const double clamped=std::clamp(db,-36.,36.);
 return memo.get({clamped},[&]{return std::pow(10.,clamped/20.);});
}
}
