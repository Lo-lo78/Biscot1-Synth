// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ParameterCatalog.h"
#include "SidPlayerParameters.h"
#include "OplMidiSynth.h"
namespace biscot {
inline constexpr int oplSynthBase=60000,oplSynthEnable=oplSynthBase+int(oplCount),oplSynthLayout=oplSynthEnable+1,oplSynthModeFirst=oplSynthLayout+1,oplSynthSizeFirst=oplSynthModeFirst+9,oplSynthEnd=oplSynthSizeFirst+9;
inline constexpr bool oplSynthParameter(int id){return id>=oplSynthBase&&id<oplSynthEnd;}
inline constexpr auto oplSynthDefs=[]{
 std::array<ParameterDef,oplSynthEnd-oplSynthBase> a{};
 for(unsigned i=0;i<oplCount;++i){
  const auto& d=sidPlayerParameters[sidOplFirst+i];auto& p=a[i];p={oplSynthBase+int(i),d.name,d.min,d.max,d.step,d.initial,""};
  if(i>=2&&i<6){p.low=0;p.initial=i==5?1.f:0.f;p.choices="Off|On";}
  if(i>=oplGlobalCount){const unsigned f=(i-oplGlobalCount)%oplVoiceStride;
   if(f==oplMute||f==oplSolo)p.choices="Off|On";
   if(f==oplAlgorithm){p.low=0;p.initial=0;p.choices="FM|Additive";}
   if(f==oplFeedback){p.low=0;p.initial=0;}
   if(f>=oplOp1){const auto op=(f-oplOp1)/12,k=(f-oplOp1)%12;p.low=0;switch(k){case oplMultiplier:p.initial=1;break;case oplLevel:p.initial=op?0:24;break;case oplAttack:p.initial=15;break;case oplDecay:p.initial=5;break;case oplSustain:p.initial=4;break;case oplRelease:p.initial=8;break;case oplWaveform:p.choices="Sine|Half sine|Absolute sine|Quarter sine";p.initial=0;break;case oplSustainMode:p.choices="Off|On";p.initial=1;break;case oplKsr:case oplVibrato:case oplTremolo:p.choices="Off|On";p.initial=0;break;default:p.initial=0;break;}}
  }
 }
 a[oplSynthEnable-oplSynthBase]={oplSynthEnable,"YM3812 Synth",0,1,1,0,"Off|On"};
 a[oplSynthLayout-oplSynthBase]={oplSynthLayout,"MIDI Voice Groups",0,5,1,0,"9|5+4|3+3+3|2+2+2+2+1|1+1+1+1+1+1+1+1+1|Custom"};
 constexpr const char* modeNames[]{"MIDI 7 Mode","MIDI 8 Mode","MIDI 9 Mode","MIDI 10 Mode","MIDI 11 Mode","MIDI 12 Mode","MIDI 13 Mode","MIDI 14 Mode","MIDI 15 Mode"};
 constexpr const char* sizeNames[]{"MIDI 7 Voices","MIDI 8 Voices","MIDI 9 Voices","MIDI 10 Voices","MIDI 11 Voices","MIDI 12 Voices","MIDI 13 Voices","MIDI 14 Voices","MIDI 15 Voices"};
 for(int i=0;i<9;++i){a[oplSynthModeFirst+i-oplSynthBase]={oplSynthModeFirst+i,modeNames[i],0,2,1,0,"Poly|Unison|Layer"};a[oplSynthSizeFirst+i-oplSynthBase]={oplSynthSizeFirst+i,sizeNames[i],0,9,1,i==0?9.f:0.f,""};}
 return a;
}();
}
