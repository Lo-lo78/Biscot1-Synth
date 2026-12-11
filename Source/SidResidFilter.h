// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <memory>
namespace biscot {
// Model is independent of oscillator/envelope implementation. Curve positions
// are the public reSIDfp control (not measured silicon revision identities).
// Append choices: stored raw engine IDs 0..5 remain unchanged.
inline constexpr unsigned sidBiscotWarm8580=6;
inline constexpr bool sidUsesResidFilter(unsigned e) noexcept {return e>=1&&e<=5;}
inline constexpr const char* sidFilterEngineChoices="Biscot|reSIDfp Default|reSIDfp Bright|reSIDfp Dark|reSIDfp Very Bright|reSIDfp Very Dark|Biscot 8580 Warm";
inline constexpr std::array<const char*,7> sidFilterEngineNames{"Biscot","reSIDfp Default","reSIDfp Bright","reSIDfp Dark","reSIDfp Very Bright","reSIDfp Very Dark","Biscot 8580 Warm"};
inline constexpr std::array<double,6> sidFilterCurvePositions{.5,.5,.25,.75,.10,.90};
class SidResidFilter {
 struct Impl;
 std::unique_ptr<Impl> impl;
public:
 // model/curve, two integrator states, three voltage taps and fractional clock.
 using State=std::array<double,10>;
 SidResidFilter();
 ~SidResidFilter();
 SidResidFilter(const SidResidFilter&)=delete;
 SidResidFilter& operator=(const SidResidFilter&)=delete;
 void prepare();
 void reset() noexcept;
 State snapshot() const noexcept;
 void restore(const State&) noexcept;
 bool sameState(const SidResidFilter&) const noexcept;
 void copyStateFrom(const SidResidFilter&) noexcept;
 double process(double input,double cutoff,double resonance,double rate,double clock,
                bool model6581,unsigned engine,unsigned routedVoices,bool lp,bool bp,bool hp,
                double lpGain=1.,double bpGain=1.,double hpGain=1.,double resonanceOffset=0.,bool playerFast=false) noexcept;
};
}
