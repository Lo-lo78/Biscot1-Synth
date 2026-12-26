#pragma once
#include "SidPlayerParameters.h"
#include "SidFragmentLfo.h"
#include "SidFragmentEnvelope.h"
#include "SidFragmentArp.h"
#include "SidSliceAutomation.h"
#include "SidFragmentSubslice.h"
namespace biscot {
// Editor-only IDs: disjoint from synth, Tracker, and Dual SID host IDs.
inline constexpr int fragmentMixBase=10000, fragmentSelectId=1014,fragmentRootId=1015,fragmentMidiMode=4;
inline constexpr int fragmentNoiseFollowBase=13000;
inline constexpr int fragmentNoiseFollowId(unsigned op,unsigned chip=0) noexcept {return fragmentNoiseFollowBase+int(chip*3+op);}
inline constexpr bool fragmentNoiseFollowControl(int id) noexcept{return id>=fragmentNoiseFollowBase&&id<fragmentNoiseFollowBase+int(sidMaxChips*3);}
inline constexpr int fragmentKeyFollowBase=13100;
inline constexpr int fragmentKeyFollowId(unsigned op,unsigned chip=0) noexcept{return fragmentKeyFollowBase+int(chip*3+op);}
inline constexpr bool fragmentKeyFollowControl(int id) noexcept{return id>=fragmentKeyFollowBase&&id<fragmentKeyFollowBase+int(sidMaxChips*3);}
inline constexpr int fragmentFixedNoteBase=13200,fragmentLoopStartId=1016,fragmentLoopEndId=1017,fragmentDivisionId=1018,fragmentOrderId=1019,fragmentBpmDetectionId=1020,fragmentBeatsId=1021;
inline constexpr int fragmentFixedNoteId(unsigned op,unsigned chip=0) noexcept{return fragmentFixedNoteBase+int(chip*3+op);}
inline constexpr bool fragmentFixedNoteControl(int id) noexcept{return id>=fragmentFixedNoteBase&&id<fragmentFixedNoteBase+int(sidMaxChips*3);}
inline constexpr bool fragmentLoopBoundary(int id) noexcept{return id==fragmentLoopStartId||id==fragmentLoopEndId;}
inline constexpr bool fragmentTimeBoundary(int id) noexcept{return id==1007||id==1008||fragmentLoopBoundary(id);}
inline constexpr bool fragmentWaveParameter(size_t i) noexcept {const auto b=sidBaseParameter(i);return b==8||b==17||b==26||(b>=sidShapeFirst&&b<sidShapeFirst+21&&(b-sidShapeFirst)%7>=3)||(b>=sidCombinedWaveFirst&&b<sidCombinedWaveFirst+sidCombinedWaveStride);}
inline constexpr float fragmentMixMinimum(size_t i) noexcept{return fragmentWaveParameter(i)?-1.f:sidPlayerParameters[i].min;}
inline constexpr int fragmentEnvBase=17000,fragmentEnvStride=31;
inline constexpr int fragmentEnvId(unsigned field,unsigned chip=0) noexcept {return fragmentEnvBase+int(chip)*fragmentEnvStride+int(field);}
inline constexpr bool fragmentEnvControl(int id) noexcept {return id>=fragmentEnvBase&&id<fragmentEnvBase+int(sidMaxChips)*fragmentEnvStride;}
inline constexpr int fragmentEnvPage(int id) noexcept {const int f=(id-fragmentEnvBase)%fragmentEnvStride;return f<24?1+f/8:5;}
inline constexpr int fragmentEnvForChip(int id,unsigned chip) noexcept {return fragmentEnvId(unsigned((id-fragmentEnvBase)%fragmentEnvStride),chip);}
inline constexpr const char* fragmentEnvNames[]={"Op1 Envelope Mode","Op1 Attack","Op1 Hold","Op1 Decay","Op1 Sustain","Op1 Release","Op1 Ring Modulation","Op1 Hard Sync","Op2 Envelope Mode","Op2 Attack","Op2 Hold","Op2 Decay","Op2 Sustain","Op2 Release","Op2 Ring Modulation","Op2 Hard Sync","Op3 Envelope Mode","Op3 Attack","Op3 Hold","Op3 Decay","Op3 Sustain","Op3 Release","Op3 Ring Modulation","Op3 Hard Sync","Filter Envelope Mode","Filter Attack","Filter Hold","Filter Decay","Filter Sustain","Filter Release","Filter Envelope Depth"};
inline constexpr auto fragmentEnvDefs=[] {
 std::array<ParameterDef,sidMaxChips*fragmentEnvStride> a{};
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned f=0;f<fragmentEnvStride;++f){
  const unsigned k=f<24?f%8:f-24;const auto id=fragmentEnvId(f,c);
  ParameterDef d{id,fragmentEnvNames[f],0,5,.001f,0,""};
  if(k==0){d.high=f<24?2:1;d.step=1;d.choices=f<24?"Original|Multiply|Replace":"Off|On";}
  else if(f==30){d.low=-100;d.high=100;d.step=.1f;}
  else if(k==6||k==7){d.high=2;d.step=1;d.choices="Original|Off|On";}
  else if(k==1)d.initial=.005f;else if(k==3||k==5)d.initial=.1f;else if(k==4){d.high=100;d.step=.1f;d.initial=100;}
  a[size_t(id-fragmentEnvBase)]=d;
 }return a;
}();
template<class Bank> inline decltype(auto) fragmentEnvField(Bank& b,unsigned f) noexcept {
 auto& e=f<24?b.voice[f/8].env:b.filter;
 switch(f<24?f%8:f-24){case 0:return (e.mode);case 1:return (e.attack);case 2:return (e.hold);case 3:return (e.decay);case 4:return (e.sustain);case 5:return (e.release);case 6:if(f==30)return (b.filterDepth);return (b.voice[f/8].ring);default:return (b.voice[f/8].sync);}
}
inline constexpr int fragmentCurveBase=30000,fragmentCurveLimit=19000;
inline constexpr bool fragmentCurveId(int id) noexcept{return id>=fragmentCurveBase&&id<fragmentCurveBase+fragmentCurveLimit;}
inline constexpr bool fragmentLocalId(int id) noexcept{return fragmentCurveId(id)|| fragmentArpControl(id)||fragmentCrossControl(id)||fragmentEnvControl(id)||fragmentLfoControl(id)||fragmentNoiseFollowControl(id)||fragmentKeyFollowControl(id)||fragmentFixedNoteControl(id)||fragmentLoopBoundary(id)||id==fragmentDivisionId||id==fragmentOrderId||id==fragmentBpmDetectionId||id==fragmentBeatsId|| (id>=1000&&id<=fragmentRootId)||(id>=fragmentMixBase&&id<fragmentMixBase+int(sidPlayerParameters.size()));}
inline constexpr bool fragmentBaseMix(size_t i) noexcept {
 if(i<sidSingleParameterCount)return sidIsMixParameter(i);
 return i==sidChipVolumeFirst||i==sidFilterEngineIndex||(i>=sidDelaySendFirst&&i<sidDelaySendFirst+4)||(i>=sidEventPanFirst&&i<sidEventPanFirst+sidEventPanPerChip)||i==sidNoiseCharacterIndex||(i>=sidNoisePitchIndex&&i<sidNoisePitchIndex+3)||i==sidStereoPositionIndex||(i>=sidShapeFirst&&i<sidShapeFirst+sidShapeStride)||(i>=sidCombinedWaveFirst&&i<sidCombinedWaveFirst+sidCombinedWaveStride)||(i>=sidNoiseSynthesisFirst&&i<sidNoiseSynthesisFirst+sidNoiseSynthesisStride)||(i>=sidWaveVolumeFirst&&i<sidWaveVolumeFirst+sidWaveVolumeStride);
}
inline constexpr bool fragmentNoiseVolumeId(int id) noexcept {return !fragmentEnvControl(id)&&!fragmentLfoControl(id)&&!fragmentNoiseFollowControl(id)&&id>=fragmentMixBase+int(sidNoiseSynthesisFirst)&&id<fragmentMixBase+int(sidWaveVolumeFirst)&&(sidBaseParameter(size_t(id-fragmentMixBase))-sidNoiseSynthesisFirst)%sidNoiseFieldCount==0;}
inline constexpr int fragmentGroup(size_t i) noexcept {const int page=sidPlayerParameters[i].page;return page>=2&&page<=4?page-1:page==6?5:0;}
struct FragmentLaneSpec {float low=0.f,high=0.f;bool discrete=false;};
inline bool fragmentLaneSpec(int id,FragmentLaneSpec& spec)noexcept{
 if(id==1009){spec={-48.f,48.f,false};return true;}if(id==1010){spec={-100.f,100.f,false};return true;}
 if(fragmentKeyFollowControl(id)){spec={0.f,2.f,true};return true;}
 if(fragmentFixedNoteControl(id)){spec={0.f,127.f,true};return true;}
 if(fragmentNoiseFollowControl(id)){spec={0.f,1.f,true};return true;}
 const ParameterDef* d=nullptr;
 if(fragmentLfoControl(id))d=&fragmentLfoDefs[size_t(id-fragmentLfoBase)];
 else if(fragmentEnvControl(id))d=&fragmentEnvDefs[size_t(id-fragmentEnvBase)];
 else if(fragmentCrossControl(id))d=&fragmentCrossDefs[size_t(id-fragmentCrossBase)];
 if(d){spec={d->low,d->high,d->choices&&d->choices[0]};return true;}
 const int j=id-fragmentMixBase;if(j>=0&&j<int(sidPlayerParameters.size())&&fragmentBaseMix(sidBaseParameter(size_t(j)))&&sidSliceEligible(size_t(j))){const auto& m=sidPlayerParameters[size_t(j)];spec={fragmentMixMinimum(size_t(j)),m.max,sidSliceDiscrete(size_t(j))};return true;}
 return false;
}
inline bool fragmentLaneEligible(int id)noexcept{FragmentLaneSpec spec;return fragmentLaneSpec(id,spec);}
template<class Clip> inline float fragmentLaneGlobal(const Clip& f,int id)noexcept{
 if(id==1009)return f.transpose;if(id==1010)return f.fine;
 if(fragmentKeyFollowControl(id)){const auto j=size_t(id-fragmentKeyFollowBase);return f.keyAbsolute[j]?2.f:float(f.keyFixed[j]);}
 if(fragmentFixedNoteControl(id))return f.fixedNote[size_t(id-fragmentFixedNoteBase)];
 if(fragmentNoiseFollowControl(id))return float(f.noiseFixed[size_t(id-fragmentNoiseFollowBase)]);
 if(fragmentLfoControl(id)){const size_t j=size_t(id-fragmentLfoBase);return f.modulation[j/fragmentLfoChipStride].values[j%fragmentLfoChipStride];}
 if(fragmentEnvControl(id)){const unsigned j=unsigned(id-fragmentEnvBase);return fragmentEnvField(f.envelopes[j/fragmentEnvStride],j%fragmentEnvStride);}
 if(fragmentCrossControl(id)){const size_t j=size_t(id-fragmentCrossBase);return f.modulation[j/fragmentCrossStride].cross[j%fragmentCrossStride];}
 return f.mix[size_t(id-fragmentMixBase)];
}
template<class Clip> inline void fragmentLaneAssign(Clip& f,int id,float v)noexcept{
 if(id==1009){f.transpose=v;return;}if(id==1010){f.fine=v;return;}
 if(fragmentKeyFollowControl(id)){const auto j=size_t(id-fragmentKeyFollowBase);f.keyFixed[j]=v>.5f;f.keyAbsolute[j]=v>1.5f;return;}
 if(fragmentFixedNoteControl(id)){f.fixedNote[size_t(id-fragmentFixedNoteBase)]=std::round(std::clamp(v,0.f,127.f));return;}
 if(fragmentNoiseFollowControl(id)){f.noiseFixed[size_t(id-fragmentNoiseFollowBase)]=v>.5f;return;}
 if(fragmentLfoControl(id)){const size_t j=size_t(id-fragmentLfoBase);f.modulation[j/fragmentLfoChipStride].values[j%fragmentLfoChipStride]=v;return;}
 if(fragmentEnvControl(id)){const unsigned j=unsigned(id-fragmentEnvBase);fragmentEnvField(f.envelopes[j/fragmentEnvStride],j%fragmentEnvStride)=v;return;}
 if(fragmentCrossControl(id)){const size_t j=size_t(id-fragmentCrossBase);f.modulation[j/fragmentCrossStride].cross[j%fragmentCrossStride]=v;return;}
 f.mix[size_t(id-fragmentMixBase)]=v;
}
// A local automation replaces the global value only within its half-open region.
// This is also used by the native C64 importer before quantizing registers.
template<class Clip> inline bool fragmentApplyRegionSound(Clip& clip,const SidFragmentSubslice& region,double position)noexcept{
 if(!(region.end>region.start))return false;
 const double t=std::clamp((position-region.start)/(region.end-region.start),0.,1.);bool ramp=false;
 for(const auto& lane:region.lanes){FragmentLaneSpec spec;if(!fragmentLaneSpec(lane.id,spec))continue;
  const bool smooth=!spec.discrete&&lane.curve!=0&&lane.start!=lane.end;ramp|=smooth;
  fragmentLaneAssign(clip,lane.id,smooth?fragmentSubsliceLaneValue(lane,t):lane.start);
 }return ramp;
}
inline float fragmentLaneClamp(float v,const FragmentLaneSpec& spec)noexcept{return spec.discrete?std::round(std::clamp(v,spec.low,spec.high)):std::clamp(v,spec.low,spec.high);}

}
