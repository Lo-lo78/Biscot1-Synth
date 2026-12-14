#pragma once
#include "SidPlayerParameters.h"
#include "SidFragmentLfo.h"
#include "SidFragmentEnvelope.h"
#include "SidFragmentArp.h"
namespace biscot {
// Editor-only IDs: disjoint from synth, Tracker, and Dual SID host IDs.
inline constexpr int fragmentMixBase=10000, fragmentSelectId=1014,fragmentRootId=1015,fragmentMidiMode=4;
inline constexpr int fragmentNoiseFollowBase=13000;
inline constexpr int fragmentNoiseFollowId(unsigned op,unsigned chip=0) noexcept {return fragmentNoiseFollowBase+int(chip*3+op);}
inline constexpr bool fragmentNoiseFollowControl(int id) noexcept{return id>=fragmentNoiseFollowBase&&id<fragmentNoiseFollowBase+int(sidMaxChips*3);}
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
inline constexpr bool fragmentLocalId(int id) noexcept{return fragmentArpControl(id)||fragmentCrossControl(id)||fragmentEnvControl(id)||fragmentLfoControl(id)||fragmentNoiseFollowControl(id)|| (id>=1000&&id<=fragmentRootId)||(id>=fragmentMixBase&&id<fragmentMixBase+int(sidPlayerParameters.size()));}
inline constexpr bool fragmentBaseMix(size_t i) noexcept {
 if(i<sidSingleParameterCount)return sidIsMixParameter(i);
 return i==sidFilterEngineIndex||(i>=sidDelaySendFirst&&i<sidDelaySendFirst+4)||(i>=sidEventPanFirst&&i<sidEventPanFirst+sidEventPanPerChip)||i==sidNoiseCharacterIndex||(i>=sidNoisePitchIndex&&i<sidNoisePitchIndex+3)||i==sidStereoPositionIndex||(i>=sidShapeFirst&&i<sidShapeFirst+sidShapeStride)||(i>=sidCombinedWaveFirst&&i<sidCombinedWaveFirst+sidCombinedWaveStride)||(i>=sidNoiseSynthesisFirst&&i<sidNoiseSynthesisFirst+sidNoiseSynthesisStride);
}
inline constexpr bool fragmentNoiseVolumeId(int id) noexcept {return !fragmentEnvControl(id)&&!fragmentLfoControl(id)&&!fragmentNoiseFollowControl(id)&&id>=fragmentMixBase+int(sidNoiseSynthesisFirst)&&id<fragmentMixBase+int(sidPlayerParameters.size())&&(sidBaseParameter(size_t(id-fragmentMixBase))-sidNoiseSynthesisFirst)%sidNoiseFieldCount==0;}
inline constexpr int fragmentGroup(size_t i) noexcept {const int page=sidPlayerParameters[i].page;return page>=2&&page<=4?page-1:page==6?5:0;}
}
