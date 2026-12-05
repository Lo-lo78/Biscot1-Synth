// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace biscot {
inline constexpr const char* sidFadeCurves[]{"Linear","Ease In","Ease Out","Smooth S","Equal Power"};
struct SidSongFade {std::int64_t inMs=0,outMs=0;int inCurve=0,outCurve=0;};
inline double sidFadeCurve(double x,int curve) noexcept {x=std::clamp(x,0.,1.);switch(curve){case 1:return x*x;case 2:return x*(2.-x);case 3:return x*x*(3.-2.*x);case 4:return std::sin(x*1.5707963267948966);default:return x;}}
inline float sidSongFadeGain(const SidSongFade& fade,double positionMs,double startMs,double endMs) noexcept {
 double gain=1.;if(fade.inMs>0)gain*=sidFadeCurve((positionMs-startMs)/double(fade.inMs),fade.inCurve);
 if(fade.outMs>0&&endMs>startMs)gain*=sidFadeCurve((endMs-positionMs)/double(fade.outMs),fade.outCurve);return float(gain);
}
}
