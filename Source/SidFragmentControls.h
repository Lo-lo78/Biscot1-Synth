#pragma once
#include "SidPlayerParameters.h"
namespace biscot {
// Editor-only IDs: disjoint from synth, Tracker, and Dual SID host IDs.
inline constexpr int fragmentMixBase=10000, fragmentSelectId=1014,fragmentRootId=1015,fragmentMidiMode=4;
inline constexpr bool fragmentLocalId(int id) noexcept{return (id>=1000&&id<=fragmentRootId)||(id>=fragmentMixBase&&id<fragmentMixBase+int(sidPlayerParameters.size()));}
inline constexpr bool fragmentBaseMix(size_t i) noexcept {
 if(i<sidSingleParameterCount)return sidIsMixParameter(i);
 return i==sidFilterEngineIndex||(i>=sidDelaySendFirst&&i<sidDelaySendFirst+4)||(i>=sidEventPanFirst&&i<sidEventPanFirst+sidEventPanPerChip)||i==sidNoiseCharacterIndex||(i>=sidNoisePitchIndex&&i<sidNoisePitchIndex+3)||i==sidStereoPositionIndex||(i>=sidShapeFirst&&i<sidShapeFirst+sidShapeStride)||(i>=sidCombinedWaveFirst&&i<sidCombinedWaveFirst+sidCombinedWaveStride)||(i>=sidNoiseSynthesisFirst&&i<sidNoiseSynthesisFirst+sidNoiseSynthesisStride);
}
inline constexpr bool fragmentNoiseVolumeId(int id) noexcept {return id>=fragmentMixBase+int(sidNoiseSynthesisFirst)&&id<fragmentMixBase+int(sidPlayerParameters.size())&&(sidBaseParameter(size_t(id-fragmentMixBase))-sidNoiseSynthesisFirst)%sidNoiseFieldCount==0;}
inline constexpr int fragmentGroup(size_t i) noexcept {const int page=sidPlayerParameters[i].page;return page>=2&&page<=4?page-1:page==6?5:0;}
}
