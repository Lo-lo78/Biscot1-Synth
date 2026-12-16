#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace biscot {
inline constexpr int liveWaveVolumeFirst=349, liveWaveVolumeCount=7, liveSynthSlots=370;
inline constexpr int liveWaveVolumeIndex(int op,int shape) noexcept {
 const int field=shape<3?shape:shape>=4&&shape<=7?shape-1:-1;
 return field<0?-1:liveWaveVolumeFirst+field*3+op;
}
inline constexpr bool liveWaveVolumeParameter(int id) noexcept{return id>=liveWaveVolumeFirst&&id<liveSynthSlots;}
inline double waveVolumeGain(double db) noexcept {return db==0.?1.:std::pow(10.,std::clamp(db,-60.,0.)/20.);}
using SidWaveVolumeGains=std::array<double,8>;
inline constexpr SidWaveVolumeGains unityWaveVolumeGains{1.,1.,1.,1.,1.,1.,1.,1.};
inline constexpr std::array<unsigned,7> sidVolumeMasks{1,2,4,3,5,6,7};
}
