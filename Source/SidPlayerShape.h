#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace biscot {
using SidWaveReplacementMap=std::array<unsigned,16>;
// Exact lookup of the ORIGINAL four-bit SID waveform. No chaining, and
// Original on a combined mask is independent of every single-bit selector.
inline constexpr unsigned sidReplaceWave(unsigned original,const SidWaveReplacementMap& map) noexcept {
 original&=15u;return original&&map[original]?std::min(map[original],15u):original;
}
inline double sidScaleRegister(double value,double midpoint,double depth) noexcept {return depth==1.?value:midpoint+(value-midpoint)*depth;}
// MIDI C4 at centre, +/- 3 octaves to either edge. No log of zero.
inline double sidPitchPan(unsigned frequency,double clock) noexcept {
 if(!frequency)return -1.;return std::clamp(std::log2(double(frequency)*clock/(16777216.*261.6255653005986))/3.,-1.,1.);
}
}
