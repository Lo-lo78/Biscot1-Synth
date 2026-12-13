#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include "SidResidPulseTables.h"
#include "SidNoiseSynthesis.h"

namespace biscot {
// A source-level port of the 1x wavetable/AA oscillator in Biscot1 JSFX v2.38.
// Tables use exactly the same Fourier series and 2048+1 / 10-mip layout.
// Cross-oscillator Ring/Sync need the JSFX's separate adaptive oversampling pass:
// these are still approximated by the standalone single-sample legacy path below.
class SidWaveCore {
public:
 static constexpr int tableSize=2048, tableStride=tableSize+1, levels=10;
 static constexpr double pi=3.1415926535897932384626433832795;
 std::array<float,tableStride*levels> saw{}, tri{}, square{};
 void prepare(){
  // The original JSFX accumulates the Fourier series through 512 harmonics
  // and snapshots mip levels at harmonic counts 1,2,4,...512.
  for(int i=0;i<=tableSize;++i){
   const double ph=(double)i/tableSize;
   double sumSaw=0,sumTri=0;int nextLevelAt=1,lev=0;
   for(int h=1;h<=512;++h){
    const double a=2*pi*h*ph;
    sumSaw+=std::sin(a)/h;
    if(h&1)sumTri+=std::cos(a)/(double(h)*h);
    if(h==nextLevelAt){
     saw[(size_t)lev*tableStride+i]=(float)((-2/pi)*sumSaw);
     tri[(size_t)lev*tableStride+i]=(float)((-8/(pi*pi))*sumTri);
     ++lev;nextLevelAt*=2;
    }
   }
  }
  for(int lev=0;lev<levels;++lev)for(int i=0;i<=tableSize;++i){
   int shifted=i+tableSize/2;
   if(shifted>=tableSize)shifted-=tableSize;
   square[(size_t)lev*tableStride+i]=saw[(size_t)lev*tableStride+shifted]-saw[(size_t)lev*tableStride+i];
  }
  SidResidPulseTables::prepare();
 }
 // One immutable prepared table bank may be used by both live chips.
 // Construction stays in prepareToPlay, never in the sample loop.
 static std::shared_ptr<const SidWaveCore> makeLiveTables(){
  auto tables=std::make_shared<SidWaveCore>();tables->prepare();return tables;
 }
 static double clamp(double v,double lo,double hi){return std::max(lo,std::min(hi,v));}
 static int mip(double increment){
  if(increment<=0.00087890625)return 9;
  if(increment<=0.00175781250)return 8;
  if(increment<=0.00351562500)return 7;
  if(increment<=0.00703125000)return 6;
  if(increment<=0.01406250000)return 5;
  if(increment<=0.02812500000)return 4;
  if(increment<=0.05625000000)return 3;
  if(increment<=0.11250000000)return 2;
  if(increment<=0.22500000000)return 1;
  return 0;
 }
 static double wrap(double ph){ph-=std::floor(ph);return ph<0?ph+1:ph;}
 double read(const std::array<float,tableStride*levels>& data,int lev,double ph)const{
  ph=wrap(ph);const double pos=ph*tableSize;
  const int i=(int)pos;const double f=pos-i;
  const size_t ix=(size_t)lev*tableStride+(size_t)i;
  return (double)data[ix]+((double)data[ix+1]-data[ix])*f;
 }
 double sawMip(int lev,double ph)const{return read(saw,lev,ph);}
 double triMip(int lev,double ph)const{return read(tri,lev,ph);}
 double pulseMip(int lev,double ph,double width)const{
  const double pw=clamp(width,0.0002,0.9998);
  if(pw==0.5)return read(square,lev,ph);
  return sawMip(lev,wrap(ph-pw))-sawMip(lev,ph)+2*pw-1;
 }
 static double and2(double a,double b){return 2*((a+1)*0.5)*((b+1)*0.5)-1;}
 static double and3(double a,double b,double c){return 2*((a+1)*0.5)*((b+1)*0.5)*((c+1)*0.5)-1;}
 static double dac8(double x){return std::floor(clamp((x+1)*127.5,0,255)+0.5);}
 static double clip(double x){return x/(1+std::abs(x));}
 static double blep(double t,double dt){
  dt=clamp(dt,1e-7,0.5);
  if(t<dt){double x=t/dt;return x+x-x*x-1;}
  if(t>1-dt){double x=(t-1)/dt;return x*x+x+x+1;}
  return 0;
 }
 // Appended live Wave choices: preserve the eight original indices. The
 // player still supplies its legacy tonal indices (0..7) to this same core.
 static constexpr int noiseTonalWave(int wave) noexcept {
  constexpr int tonal[]{0,1,4,2,5,6,7};
  return wave>=8&&wave<=14?tonal[wave-8]:wave;
 }
 // Historic combination law, retained for Original SID audition.
 // Pulse-only input is in SID comparator polarity (the caller handles raw TEST).
 static double combineNoise(int wave,double tonal,double noise,double width) noexcept {
  // Explicit noise-combined Wave choices already contain noise. The legacy
  // Noise Combine switch must not apply it a second time.
  if(wave>=8&&wave<=14)return tonal;
  if(wave==3)return noise;
  if(wave==2){const double gate=clamp((tonal+1.)*.5,0.,1.);
   const double motion=gate-(1.-clamp(width,0.,1.));
   return noise*(.85+.20*motion)+.30*motion;
  }
  if(wave>=5){const double gate=clamp((tonal+1.)*.5,0.,1.);
   return .85*tonal+noise*(.60+.25*gate);
  }
  return and2(clamp(tonal,-1.,1.),noise);
 }
 // Specialized table path for live 1x rendering, with the same arithmetic
 // and wrap/interpolation order as render(..., false, false).
 double render1x(int wave,double ph,double inc,double pw,double noise,bool r4,
                 SidResidPulseTables::LiveCache& cache)const{
  if(wave>=8&&wave<=14){
   const int base=noiseTonalWave(wave);
   const double tonal=renderTonal1x(base,ph,inc,pw,noise,r4,cache);
   return SidNoiseSynthesis{}.fuse(tonal,noise);
  }
  return renderTonal1x(wave,ph,inc,pw,noise,r4,cache);
 }
private:
 double renderTonal1x(int wave,double ph,double inc,double pw,double noise,bool r4,
                     SidResidPulseTables::LiveCache& cache)const{
  wave=std::clamp(wave,0,7);ph=wrap(ph);
  if(wave>=5)return SidResidPulseTables::renderLive1x(wave,r4,ph,inc,pw,cache);
  if(wave==3)return noise;
  const int lev=mip(std::max(1e-7,inc*(wave>=4?2:1)));
  switch(wave){
   case 0:return triMip(lev,ph);
   case 1:return sawMip(lev,ph);
   case 2:return pulseMip(lev,ph,pw);
   default:{
    const double t=triMip(lev,ph),s=sawMip(lev,ph);
    double v=r4?(0.45*t+0.55*s+0.34*t*s):(0.40*t+0.60*s+0.28*t*s);
    v*=1.412537545;v*=1.258925412;
    return v;
   }
  }
 }
public:
 double render(int wave,double ph,double inc,double pw,double noise,bool r4,
               bool ring=false,bool sync=false,double ringPhase=0,double ringIncrement=0,bool musicalPulse=true)const{
  if(wave>=8&&wave<=14){
   const int base=noiseTonalWave(wave);
   const double tonal=renderTonal(base,ph,inc,pw,noise,r4,ring,sync,ringPhase,ringIncrement,musicalPulse);
   return SidNoiseSynthesis{}.fuse(tonal,noise);
  }
  return renderTonal(wave,ph,inc,pw,noise,r4,ring,sync,ringPhase,ringIncrement,musicalPulse);
 }
private:
 double renderTonal(int wave,double ph,double inc,double pw,double noise,bool r4,
                    bool ring,bool sync,double ringPhase,double ringIncrement,bool musicalPulse)const{
  wave=std::clamp(wave,0,7);ph=wrap(ph);
  // reSID allows Ring on triangle+Pulse only (Saw disables ring mask).
  if(wave>=5)return SidResidPulseTables::render(wave,r4,ph,inc,pw,ring&&wave==5&&ringPhase<.5,musicalPulse);
  const bool tablePath=!ring&&!sync;
  const int lev=mip(std::max(1e-7,inc*(wave==7?4:wave>=4?2:1)));
  const bool nt=wave==0||wave==4||wave==5||wave==7;
  const bool ns=wave==1||wave==4||wave==6||wave==7;
  const bool np=wave==2||wave==5||wave==6||wave==7;
  double t=0,s=0,p=0;
  if(nt){
   if(tablePath)t=triMip(lev,ph);
   else{
    t=1-4*std::abs(ph-0.5);
    if(ring){
     double sign=ringPhase<0.5?1:-1;
     double rdt=std::max(1e-7,ringIncrement);
     sign+=blep(ringPhase,rdt)-blep(wrap(ringPhase-0.5),rdt);
     t*=clamp(sign,-1,1);
    }
   }
  }
  if(ns)s=tablePath?sawMip(lev,ph):clamp(2*ph-1-blep(ph,inc),-1,1);
  if(np){
   if(tablePath)p=pulseMip(lev,ph,pw);
   else{
    double d=clamp(pw,0.0002,0.9998);
    p=clamp((ph<d?1.:-1.)+blep(ph,inc)-blep(wrap(ph-d),inc),-1.,1.);
   }
  }
  if(wave==0)return t;
  if(wave==1)return s;
  if(wave==2)return p;
  if(wave==3)return noise;
  double v=0;
  if(tablePath)v=r4?(0.45*t+0.55*s+0.34*t*s):(0.40*t+0.60*s+0.28*t*s);
  else{
   const int a=(int)dac8(t),b=(int)dac8(s);
   const double product=(a&b)/127.5-1.;
   if(r4){const double analog=clip(0.58*product+0.30*t+0.18*s+0.40*t*s);v=(0.55*product+0.45*analog)*0.88;}
   else{const double analog=clip(0.82*product+0.14*t+0.10*s+0.18*t*s);v=(0.78*product+0.22*analog)*0.96;}
  }
  v*=1.412537545;v*=1.258925412;
  return tablePath?v:clamp(v,-1,1);
 }
};
} // namespace biscot
