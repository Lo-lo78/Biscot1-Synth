// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace biscot {
inline constexpr const char* sidFadeCurves[]{"Linear","Ease In","Ease Out","Smooth S","Equal Power"};
struct SidSongFade {std::int64_t inMs=0,outMs=0;int inCurve=0,outCurve=0;double inOffsetMs=0.,outOffsetMs=0.;};
inline bool sidFadeActive(const SidSongFade& fade) noexcept {return fade.inMs>0||fade.outMs>0;}
inline double sidFadeCurve(double x,int curve) noexcept {x=std::clamp(x,0.,1.);switch(curve){case 1:return x*x;case 2:return x*(2.-x);case 3:return x*x*(3.-2.*x);case 4:return std::sin(x*1.5707963267948966);default:return x;}}
inline float sidSongFadeGain(const SidSongFade& fade,double positionMs,double startMs,double endMs) noexcept {
 double gain=1.;if(fade.inMs>0)gain*=sidFadeCurve((positionMs-startMs)/double(fade.inMs),fade.inCurve);
 if(fade.outMs>0&&endMs>startMs)gain*=sidFadeCurve((endMs-positionMs)/double(fade.outMs),fade.outCurve);return float(gain);
}
// A structural crop (Mix split or delete) keeps the original envelope domain.
inline SidSongFade sidCropSliceFade(SidSongFade fade,double removedBefore,double removedAfter) noexcept {
 if(fade.inMs>0)fade.inOffsetMs+=1000.*std::max(0.,removedBefore);
 if(fade.outMs>0)fade.outOffsetMs+=1000.*std::max(0.,removedAfter);return fade;
}
// All positions here are on the original source clock, not the ripple-edited song clock.
template<class Regions> bool sidHasSliceFades(const Regions& regions) noexcept {return std::any_of(regions.begin(),regions.end(),[](const auto& r){return sidFadeActive(r.fade);});}
template<class Regions> float sidSliceFadeGain(const Regions& regions,double seconds) noexcept {
 auto it=std::upper_bound(regions.begin(),regions.end(),seconds,[](double t,const auto& r){return t<r.start;});
 if(it==regions.begin())return 1.f;--it;
 if(seconds>=it->end||!sidFadeActive(it->fade))return 1.f;
 return sidSongFadeGain(it->fade,seconds*1000.,it->start*1000.-it->fade.inOffsetMs,it->end*1000.+it->fade.outOffsetMs);
}
}
