// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace biscot {
// Monitoring only: no SID register, mix, playlist or offline-render state.
struct SidMetronomeSettings {
 int beats=4, unit=4, subdivisions=1, volume=100, accent=150, beatHz=1000, accentHz=1600, lengthMs=20;
 bool valid() const noexcept {
  return beats>=1&&beats<=32&&(unit==1||unit==2||unit==4||unit==8||unit==16)&&subdivisions>=1&&subdivisions<=8&&volume>=0&&volume<=1000&&accent>=0&&accent<=200&&beatHz>=100&&beatHz<=4000&&accentHz>=100&&accentHz<=4000&&lengthMs>=1&&lengthMs<=100;
 }
 // A coherent single atomic snapshot for the audio thread.
 constexpr std::uint64_t pack() const noexcept {
  return std::uint64_t(beats)|(std::uint64_t(unit)<<6)|(std::uint64_t(subdivisions)<<11)|(std::uint64_t(volume)<<15)|(std::uint64_t(accent)<<25)|(std::uint64_t(beatHz)<<33)|(std::uint64_t(accentHz)<<45)|(std::uint64_t(lengthMs)<<57);
 }
 static constexpr SidMetronomeSettings unpack(std::uint64_t x) noexcept {
  return {int(x&63),int((x>>6)&31),int((x>>11)&15),int((x>>15)&1023),int((x>>25)&255),int((x>>33)&4095),int((x>>45)&4095),int((x>>57)&127)};
 }
};
class SidMonitorMetronome {
 double phase=0., oscillator=0., increment=0.;
 int pulse=0, age=0, length=0, meter=0, unit=0, subdivisions=0;
 float gain=0.f;
 bool pending=true;
public:
 void reset() noexcept {phase=oscillator=increment=0.;pulse=age=length=meter=unit=subdivisions=0;gain=0.f;pending=true;}
 float next(double sr,double bpm,const SidMetronomeSettings& s,bool* tick=nullptr) noexcept {
  if(tick)*tick=false;
  if(!(sr>0.)||!(bpm>0.)||!std::isfinite(bpm)||!s.valid()){reset();return 0.f;}
  if(meter!=s.beats||unit!=s.unit||subdivisions!=s.subdivisions){reset();meter=s.beats;unit=s.unit;subdivisions=s.subdivisions;}
  constexpr double tau=6.2831853071795864769;
  if(pending){
   if(tick)*tick=true;
   const bool strong=pulse==0&&s.accent>0, beat=pulse%s.subdivisions==0;
   gain=.25f*(strong?s.accent/100.f:beat?1.f:.5f);
   increment=tau*std::min(double(strong?s.accentHz:s.beatHz),sr*.45)/sr;
   length=std::max(2,int(std::lround(sr*s.lengthMs/1000.)));age=0;oscillator=0.;
   pulse=(pulse+1)%(s.beats*s.subdivisions);pending=false;
  }
  float out=0.f;
  if(age<length){
   const double attack=std::min(1.,double(age)/std::max(1.,sr*.0005));
   const double decay=double(length-1-age)/double(length-1);
   out=float(std::sin(oscillator)*attack*decay*decay)*gain*(s.volume/100.f);
   oscillator+=increment;++age;
  }
  phase+=bpm/60.*s.unit/4.*s.subdivisions/sr;
  if(phase>=1.){phase-=std::floor(phase);pending=true;}
  return out;
 }
};
}
