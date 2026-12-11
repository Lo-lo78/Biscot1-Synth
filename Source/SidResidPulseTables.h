#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "SidExactMemo.h"

namespace biscot {
// Combined-waveform measurements from reSID, Dag Lem, GPL-2.0-or-later.
// The unmodified upstream tables and notices are shipped in ThirdParty.
// This adapter is Biscot1 code: no reSID oscillator, envelope or filter linked.
class SidResidPulseTables {
 static constexpr int n=4096;
 using Samples=std::array<std::uint16_t,n>;
 inline static constexpr Samples samples[2][3]={
  {
#include "../ThirdParty/libsidplayfp/src/builders/resid-builder/resid/wave8580_P_T.h"
#include "../ThirdParty/libsidplayfp/src/builders/resid-builder/resid/wave8580_PS_.h"
#include "../ThirdParty/libsidplayfp/src/builders/resid-builder/resid/wave8580_PST.h"
  },{
#include "../ThirdParty/libsidplayfp/src/builders/resid-builder/resid/wave6581_P_T.h"
#include "../ThirdParty/libsidplayfp/src/builders/resid-builder/resid/wave6581_PS_.h"
#include "../ThirdParty/libsidplayfp/src/builders/resid-builder/resid/wave6581_PST.h"
  }
 };
 struct Integrals {
  std::array<double,n+1> sum{},square{};
 };
 using Bank=std::array<std::array<Integrals,3>,2>;
 static const Bank& integrals(){
  static const Bank bank=[] {
   Bank b{};
   for(int m=0;m<2;++m)for(int w=0;w<3;++w)for(int i=0;i<n;++i){
    const double v=samples[m][w][i]/2047.5;
    auto& t=b[m][w];t.sum[i+1]=t.sum[i]+v;t.square[i+1]=t.square[i]+v*v;
   }
   return b;
  }();return bank;
 }
 static double prefix(const std::array<double,n+1>& t,double x) noexcept {
  x=std::clamp(x,0.,double(n));const int i=std::min(n-1,int(x));
  return t[i]+(t[i+1]-t[i])*(x-i);
 }
 // Integrate the periodic table over [a,b]. Ring only flips the table
 // index by half a cycle; it never flips the pulse comparator.
 static double periodic(const std::array<double,n+1>& t,double x) noexcept {
  const double cycles=std::floor(x/n);return cycles*t[n]+prefix(t,x-cycles*n);
 }
 static double range(const std::array<double,n+1>& t,double a,double b,bool flip) noexcept {
  const double shift=flip?n*.5:0.;return periodic(t,b+shift)-periodic(t,a+shift);
 }
 static double gated(const std::array<double,n+1>& t,double a,double b,double pw,bool flip) noexcept {
  if(b<=a)return 0.;
  // At most two cycle fragments in the audio aperture (<= one period).
  double sum=0.;const auto first=std::floor(a/n),last=std::floor(b/n);
  for(double k=first;k<=last;++k){const double lo=std::max(pw,a-k*n),hi=std::min(double(n),b-k*n);
   if(hi>lo)sum+=range(t,lo,hi,flip);
  }
  return sum;
 }
public:
 // Live 1x only: the aperture integral still runs every sample, but the
 // DC correction and gain depend on pulse width, model and waveform only.
 // Per-operator cache; no shared mutable state and no control-rate sampling.
 struct LiveCache {
  struct Correction {double mean,gain;};
  SidExactMemo<Correction,3> correction;
 };
 static double renderLive1x(int wave,bool model,double phase,double inc,double width,LiveCache& cache) noexcept {
  const double p=(phase-std::floor(phase))*n;
  const double pw=std::clamp(width,0.,1.)*n;
  const auto& t=integrals()[model][wave-5];
  const double half=std::clamp(std::abs(inc)*n*.5,.0001,n*.5);
  const double raw=gated(t.sum,p-half,p+half,pw,false)/(2*half);
  const auto& c=cache.correction.get({double(wave),double(model),pw},[&]{
   const double mean=range(t.sum,pw,n,false)/n;
   const double energy=range(t.square,pw,n,false)/n;
   const double rms=std::sqrt(std::max(0.,energy-mean*mean));
   const double fullMean=t.sum[n]/n;
   const double fullRms=std::sqrt(std::max(0.,t.square[n]/n-fullMean*fullMean));
   const double gain=std::clamp(fullRms/std::max(.000001,rms),1.,4.);
   return LiveCache::Correction{mean,gain};
  });
  return (raw-c.mean)*c.gain;
 }
 static void prepare(){(void)integrals();}
 static unsigned code(int wave,bool model,unsigned phase,unsigned pw,bool flip=false) noexcept {
  phase&=4095;return phase>=pw?samples[model][wave-5][phase^(flip?2048:0)]:0;
 }
 static double render(int wave,bool model,double phase,double inc,double width,bool flip,bool musical) noexcept {
  const double p=(phase-std::floor(phase))*n;
  const double pw=std::clamp(width,0.,1.)*n;
  if(!musical)return (code(wave,model,unsigned(p),unsigned(pw),flip)>>4)/127.5-1.;
  const auto& t=integrals()[model][wave-5];
  // Exact table-area averaging of the pulse-masked waveform over the sample
  // aperture. No injected carrier, no interpolation across the pulse gate.
  const double half=std::clamp(std::abs(inc)*n*.5,.0001,n*.5);
  const double raw=gated(t.sum,p-half,p+half,pw,flip)/(2*half);
  const double mean=range(t.sum,pw,n,flip)/n;
  const double energy=range(t.square,pw,n,flip)/n;
  const double rms=std::sqrt(std::max(0.,energy-mean*mean));
  const double fullMean=t.sum[n]/n;
  const double fullRms=std::sqrt(std::max(0.,t.square[n]/n-fullMean*fullMean));
  // Bounded gain before ADSR. Preserve the chip/model's inherent level;
  // never synthesize new harmonics to replace an actually silent table.
  const double gain=std::clamp(fullRms/std::max(.000001,rms),1.,4.);
  return (raw-mean)*gain;
 }
};
}
