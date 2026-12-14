#pragma once
// Fragment-local modulators: no change to the player or to live synth host IDs.
#include "ParameterCatalog.h"
#include "SidPlayerParameters.h"
#include "SidLfoCore.h"
#include "SidLfoLace.h"
namespace biscot {
inline constexpr int fragmentLfoBase=14000, fragmentLfoFields=49, fragmentLfoChipStride=3*fragmentLfoFields;
inline constexpr int fragmentLfoId(unsigned lfo,unsigned field,unsigned chip=0) noexcept {return fragmentLfoBase+int(chip)*fragmentLfoChipStride+int(lfo)*fragmentLfoFields+int(field);}
inline constexpr bool fragmentLfoControl(int id) noexcept {return id>=fragmentLfoBase&&id<fragmentLfoBase+int(sidMaxChips)*fragmentLfoChipStride;}
inline constexpr unsigned fragmentLfoPage(int id) noexcept {return unsigned((id-fragmentLfoBase)%fragmentLfoChipStride/fragmentLfoFields);}
inline constexpr int fragmentLfoForChip(int id,unsigned chip) noexcept {return fragmentLfoBase+int(chip)*fragmentLfoChipStride+(id-fragmentLfoBase)%fragmentLfoChipStride;}
#define BISCOT_FRAGMENT_NOISE_NAMES(L,O) "LFO" #L " Op" #O " Noise Pitch Depth", "LFO" #L " Op" #O " Noise Density Depth", "LFO" #L " Op" #O " Noise Shape Depth", "LFO" #L " Op" #O " Noise Periodicity Depth", "LFO" #L " Op" #O " Noise Duty Depth", "LFO" #L " Op" #O " Noise Volume Depth"
inline constexpr const char* fragmentNoiseDepthNames[]={BISCOT_FRAGMENT_NOISE_NAMES(1,1),BISCOT_FRAGMENT_NOISE_NAMES(1,2),BISCOT_FRAGMENT_NOISE_NAMES(1,3),BISCOT_FRAGMENT_NOISE_NAMES(2,1),BISCOT_FRAGMENT_NOISE_NAMES(2,2),BISCOT_FRAGMENT_NOISE_NAMES(2,3),BISCOT_FRAGMENT_NOISE_NAMES(3,1),BISCOT_FRAGMENT_NOISE_NAMES(3,2),BISCOT_FRAGMENT_NOISE_NAMES(3,3)};
#undef BISCOT_FRAGMENT_NOISE_NAMES
inline constexpr auto fragmentLfoDefs=[] {
 std::array<ParameterDef,sidMaxChips*fragmentLfoChipStride> a{};
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned l=0;l<3;++l)for(unsigned f=0;f<fragmentLfoFields;++f){
  ParameterDef d{};
  if(f<23)d=catalog[122+l*23+f-2];
  else if(f==23)d=catalog[231+l-2];
  else if(f<29)d=catalog[234+l*5+(f-24)-2];
  else if(f<31)d=catalog[220+l*2+(f-29)-2];
  else {const auto k=(f-31)%6;constexpr float max[]{24,1,1,1,49,60};d={0,fragmentNoiseDepthNames[l*18+f-31],-max[k],max[k],k==0||k>=4?.1f:.001f,0,""};}
  d.index=fragmentLfoId(l,f,c);a[size_t(d.index-fragmentLfoBase)]=d;
 }
 return a;
}();
inline constexpr int fragmentCrossBase=18000,fragmentCrossStride=9;
inline constexpr int fragmentCrossId(unsigned field,unsigned chip=0) noexcept{return fragmentCrossBase+int(chip)*fragmentCrossStride+int(field);}
inline constexpr bool fragmentCrossControl(int id)noexcept{return id>=fragmentCrossBase&&id<fragmentCrossBase+int(sidMaxChips)*fragmentCrossStride;}
inline constexpr auto fragmentCrossDefs=[] {
 std::array<ParameterDef,sidMaxChips*fragmentCrossStride> a{};
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned j=0;j<fragmentCrossStride;++j){auto d=catalog[211+j-2];d.index=fragmentCrossId(j,c);a[size_t(d.index-fragmentCrossBase)]=d;}return a;
}();
struct SidFragmentLfoConfig {
 std::array<float,fragmentCrossStride> cross{};
 std::array<float,fragmentLfoChipStride> values{};
 SidFragmentLfoConfig(){for(size_t i=0;i<values.size();++i)values[i]=fragmentLfoDefs[i].initial;}
 bool operator==(const SidFragmentLfoConfig&)const noexcept=default;
 const float* get(unsigned l)const noexcept{return values.data()+l*fragmentLfoFields;}
 // Bound the fastest possible cross-rate modulation so high-rate LFOs
 // use a smaller control block rather than silently slowing their clock.
 double maxRate(double bpm) const noexcept {double hz=0.;for(unsigned l=0;l<3;++l){const auto* p=get(l);const double oct=p[29]>0?std::min(8.,std::abs(double(p[30]))*4.):0.;hz=std::max(hz,bpm/240.*p[1]*std::exp2(oct));}return hz;}
 bool used()const noexcept {for(unsigned l=0;l<3;++l){const auto* p=get(l);for(int f=10;f<23;++f)if(p[f]!=0)return true;for(int f=31;f<fragmentLfoFields;++f)if(p[f]!=0)return true;}for(unsigned j=0;j<fragmentCrossStride;j+=3)if(cross[j]>0&&cross[j+1]>0&&cross[j+2]!=0)return true;return false;}
};
using SidFragmentLfoBank=std::array<SidFragmentLfoConfig,sidMaxChips>;
struct SidFragmentModulation {
 std::array<double,3> pitch{},pwm{},level{},pan{},noisePitch{},density{},shape{},periodicity{},duty{},noiseVolume{};
 double cutoff=0.,resonance=0.;
};
struct SidFragmentLfoState {
 std::array<SidLfoCore,3> lfos{};
 SidFragmentLfoState(){for(int l=0;l<3;++l)lfos[size_t(l)].reset(l);}
 void trigger(const SidFragmentLfoConfig& cfg)noexcept {for(unsigned l=0;l<3;++l){const auto* p=cfg.get(l);lfos[l].noteTrigger(p[0]>.5f,p[7]>.5f,p[9]);}}
 SidFragmentModulation modulation(const SidFragmentLfoConfig& cfg)const noexcept {
  SidFragmentModulation m;
  for(unsigned l=0;l<3;++l){const auto* p=cfg.get(l);const double x=lfos[l].output;m.cutoff+=x*p[10];
   for(unsigned o=0;o<3;++o){m.pitch[o]+=x*p[11+o];m.pwm[o]+=x*p[14+o];m.level[o]+=x*p[17+o];m.pan[o]+=x*p[20+o];const auto* q=p+31+o*6;m.noisePitch[o]+=x*q[0];m.density[o]+=x*q[1];m.shape[o]+=x*q[2];m.periodicity[o]+=x*q[3];m.duty[o]+=x*q[4];m.noiseVolume[o]+=x*q[5];}
  }
  for(unsigned j=0;j<fragmentCrossStride;j+=3){const int src=int(cfg.cross[j]),dst=int(cfg.cross[j+1]);if(src<1||src>3)continue;const double a=lfos[size_t(src-1)].output*cfg.cross[j+2];
   switch(dst){case 1:m.cutoff+=a;break;case 2:m.pitch[0]+=a*24;break;case 3:m.pitch[1]+=a*24;break;case 4:m.pwm[0]+=a*.5;break;case 5:m.pwm[1]+=a*.5;break;case 6:m.pitch[2]+=a*24;break;case 7:m.pwm[2]+=a*.5;break;case 8:m.level[0]+=a;break;case 9:m.level[1]+=a;break;case 10:m.level[2]+=a;break;case 11:m.resonance+=a;break;}
  }return m;
 }
 void advance(const SidFragmentLfoConfig& cfg,double bpm,double sampleRate,int frames)noexcept {
  if(frames<=0)return;
  const double rate=sampleRate/frames;
  const std::array<float,3> prev{lfos[0].output,lfos[1].output,lfos[2].output};
  for(unsigned l=0;l<3;++l){auto& core=lfos[l];const auto* p=cfg.get(l);const int src=int(p[29]);const double oct=src>0&&src<=3?prev[size_t(src-1)]*p[30]*4.:0.;
   const auto inc=core.liveIncrement(bpm,p[1],oct,rate);
   const auto x=core.tick<true>(inc,int(p[2]),p[5],p[6],p[7]>.5f,p[8],p[3],p[4],rate,p[23],p[24],int(p[25]));
   const int lace=int(p[26]);if(lace>0&&lace<=3&&p[28]>0&&core.active&&core.delayAge>=p[5])core.output=sidLfoLace(x,prev[size_t(lace-1)],core.phase,int(p[27]),p[28]);
  }
 }
};
}
