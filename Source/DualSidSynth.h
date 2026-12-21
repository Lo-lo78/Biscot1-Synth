#pragma once
#include "ParameterCatalog.h"
#include "SidIdleSleep.h"
#include <algorithm>
#include <array>
#include <cstdint>
namespace biscot {
// Append-only IDs, disjoint from native player and fragment editor IDs.
inline constexpr int dualConfig=3000, dualOutput=3001, dualChannel1=3002, dualChannel2=3003,
 dualMode1=3004, dualMode2=3005, dualPan1=3006, dualPan2=3007, dualChordMaster1=3008, dualChordMaster2=3009, dualChordPan1=3010, dualChordPan2=3011,
 soundTrackerPattern=3012,soundTrackerRoot=3013,soundTrackerTransposeId=3014, // 3015 retired; never reuse
 soundTrackerLoop=3016,soundTrackerSpeed=3017,soundTrackerSync=3018,soundTrackerBpm=3019,
 // 3020 and 3021 retired; never reuse.
 soundTrackerSingleMode=3022,soundTrackerDualMode=3023, soundTrackerDualMode2=3024,
 soundTrackerPattern2=3025,soundTrackerRoot2=3026,soundTrackerTranspose2=3027,soundTrackerLoop2=3028,
 soundTrackerSpeed2=3029,soundTrackerSync2=3030,soundTrackerBpm2=3031,soundTrackerExtraBase=3032,soundTrackerOwnerBase=3066,soundTrackerExtraEnd=3073,dualSecondBase=4000;
inline constexpr int trackerMidiMode=3;
inline constexpr std::array<ParameterDef,74> dualControls{{
 {dualConfig,"SID Configuration",0,1,1,0,"Single SID|Dual SID"},
 {dualOutput,"SID Audio Output",0,1,1,0,"Stereo Mix|Separate SID Outputs"},
 {dualChannel1,"SID 1 MIDI Channel",1,16,1,1,""},
 {dualChannel2,"SID 2 MIDI Channel",1,16,1,1,""},
 {dualMode1,"MIDI Mode",0,2,1,0,"Unison|Chord|Chord 6"},
 {dualMode2,"MIDI Mode",0,1,1,0,"Unison|Chord"},
 {dualPan1,"SID 1 Pan",-100,100,1,-100,""},
 {dualPan2,"SID 2 Pan",-100,100,1,100,""},
 {dualChordMaster1,"Chord Op1 Controls",0,1,1,1,"Independent|Op1 Master"},
 {dualChordMaster2,"Chord Op1 Controls",0,1,1,1,"Independent|Op1 Master"},
 {dualChordPan1,"SID 1 Pan",-100,100,1,0,""},
 {dualChordPan2,"SID 2 Pan",-100,100,1,0,""},
 {soundTrackerPattern,"Tracker Pattern",0,999,1,0,""},
 {soundTrackerRoot,"Tracker Root Note",0,127,1,60,""},
 {soundTrackerTransposeId,"Tracker Transpose",-48,48,0.01f,0,""},
 {3015,"",0,1,1,0,""},
 {soundTrackerLoop,"Tracker Loop",0,1,1,1,"Off|On"},
 {soundTrackerSpeed,"Tracker Speed",25,400,1,100,""},
 {soundTrackerSync,"Tracker Tempo Sync",0,1,1,1,"Free|Host"},
 {soundTrackerBpm,"Tracker BPM",20,240,1,120,""},
 {3020,"",0,1,1,0,""},
 {3021,"",0,1,1,0,""},
 // The grid displays Tracker as the final MIDI Mode, but old VST3 mode
 // IDs keep their original 3 choices / normalization for host automation.
 {soundTrackerSingleMode,"Single SID Tracker Mode",0,1,1,0,"Off|On"},
 {soundTrackerDualMode,"Dual SID Tracker Mode",0,1,1,0,"Off|On"},
 {soundTrackerDualMode2,"SID 2 Tracker Mode",0,1,1,0,"Off|On"},
 {soundTrackerPattern2,"Tracker Pattern",0,999,1,0,""},
 {soundTrackerRoot2,"Tracker Root Note",0,127,1,60,""},
 {soundTrackerTranspose2,"Tracker Transpose",-48,48,0.01f,0,""},
 {soundTrackerLoop2,"Tracker Loop",0,1,1,1,"Off|On"},
 {soundTrackerSpeed2,"Tracker Speed",25,400,1,100,""},
 {soundTrackerSync2,"Tracker Tempo Sync",0,1,1,1,"Free|Host"},
 {soundTrackerBpm2,"Tracker BPM",20,240,1,120,""},
 {3032,"Tracker Pattern",0,999,1,0,""},
 {3033,"Tracker Root Note",0,127,1,60,""},
 {3034,"Tracker Transpose",-48,48,0.01f,0,""},
 {3035,"Tracker Loop",0,1,1,1,"Off|On"},
 {3036,"Tracker Speed",25,400,1,100,""},
 {3037,"Tracker Tempo Sync",0,1,1,1,"Free|Host"},
 {3038,"Tracker BPM",20,240,1,120,""},
 {3039,"Tracker Pattern",0,999,1,0,""},
 {3040,"Tracker Root Note",0,127,1,60,""},
 {3041,"Tracker Transpose",-48,48,0.01f,0,""},
 {3042,"Tracker Loop",0,1,1,1,"Off|On"},
 {3043,"Tracker Speed",25,400,1,100,""},
 {3044,"Tracker Tempo Sync",0,1,1,1,"Free|Host"},
 {3045,"Tracker BPM",20,240,1,120,""},
 {3046,"Tracker Pattern",0,999,1,0,""},
 {3047,"Tracker Root Note",0,127,1,60,""},
 {3048,"Tracker Transpose",-48,48,0.01f,0,""},
 {3049,"Tracker Loop",0,1,1,1,"Off|On"},
 {3050,"Tracker Speed",25,400,1,100,""},
 {3051,"Tracker Tempo Sync",0,1,1,1,"Free|Host"},
 {3052,"Tracker BPM",20,240,1,120,""},
 {3053,"Tracker Pattern",0,999,1,0,""},
 {3054,"Tracker Root Note",0,127,1,60,""},
 {3055,"Tracker Transpose",-48,48,0.01f,0,""},
 {3056,"Tracker Loop",0,1,1,1,"Off|On"},
 {3057,"Tracker Speed",25,400,1,100,""},
 {3058,"Tracker Tempo Sync",0,1,1,1,"Free|Host"},
 {3059,"Tracker BPM",20,240,1,120,""},
 {3060,"Tracker Pattern Enable",0,1,1,1,"Off|On"},
 {3061,"Tracker Pattern Enable",0,1,1,0,"Off|On"},
 {3062,"Tracker Pattern Enable",0,1,1,0,"Off|On"},
 {3063,"Tracker Pattern Enable",0,1,1,1,"Off|On"},
 {3064,"Tracker Pattern Enable",0,1,1,0,"Off|On"},
 {3065,"Tracker Pattern Enable",0,1,1,0,"Off|On"},
 {3066,"Filter Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3067,"LFO1 Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3068,"LFO2 Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3069,"LFO3 Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3070,"Filter Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3071,"LFO1 Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3072,"LFO2 Owner",0,2,1,0,"Op1|Op2|Op3"},
 {3073,"LFO3 Owner",0,2,1,0,"Op1|Op2|Op3"}
}};
// Empty slots keep the indexed lookup and the remaining stable parameter IDs.
inline constexpr bool retiredSoundTrackerControl(int id) noexcept {return id==3015||id==3020||id==3021;}
inline constexpr bool dualLocalControl(int id) noexcept {return id>=dualConfig&&id<=soundTrackerExtraEnd&&!retiredSoundTrackerControl(id);}
inline constexpr bool dualSecondParameter(int id) noexcept {return id>=dualSecondBase+2&&id<=dualSecondBase+369;}
inline constexpr bool dualCopiesParameter(int id) noexcept {
 return id>=4&&id<=369&&!isDigiLocalParameter(id)&&!(id>=265&&id<=268)&&id!=273&&id!=274;
}
// Normal dual modes retain shared allocation; Tracker can run independently.
inline constexpr int dualSharedMode(int mode) noexcept {return std::clamp(mode,0,2);}
inline constexpr std::array<int,7> soundTrackerIds{{soundTrackerPattern,soundTrackerRoot,soundTrackerTransposeId,soundTrackerLoop,soundTrackerSpeed,soundTrackerSync,soundTrackerBpm}};
inline constexpr int soundTrackerOpId(int id,bool second,int op) noexcept {
 if(op<0||op>2)return id;
 for(size_t n=0;n<soundTrackerIds.size();++n)if(soundTrackerIds[n]==id){
  if(op==0)return second?soundTrackerPattern2+int(n):id;
  return soundTrackerExtraBase+(int(second)*2+op-1)*7+int(n);
 }
 return id;
}
inline constexpr int soundTrackerChipId(int id,bool second) noexcept {return soundTrackerOpId(id,second,0);}
inline constexpr int soundTrackerEnableId(bool second,int op) noexcept {return 3060+int(second)*3+op;}
inline constexpr bool soundTrackerPatternId(int id) noexcept {
 return id==soundTrackerPattern||id==soundTrackerPattern2||(id>=3032&&id<3060&&(id-3032)%7==0);
}
inline constexpr int soundTrackerOwnerId(bool second,int resource) noexcept {return soundTrackerOwnerBase+int(second)*4+resource;}
inline constexpr bool soundTrackerOwnerControl(int id) noexcept {return id>=soundTrackerOwnerBase&&id<=soundTrackerExtraEnd;}
inline constexpr int soundTrackerCorrespondingChip(int id,bool second) noexcept {
 if(soundTrackerOwnerControl(id))return soundTrackerOwnerId(second,(id-soundTrackerOwnerBase)%4);
 for(int op=0;op<3;++op){
  if(id==soundTrackerEnableId(false,op)||id==soundTrackerEnableId(true,op))return soundTrackerEnableId(second,op);
  for(int base:soundTrackerIds)if(id==soundTrackerOpId(base,false,op)||id==soundTrackerOpId(base,true,op))return soundTrackerOpId(base,second,op);
 }
 return id;
}
inline constexpr int soundTrackerControlOp(int id) noexcept {
 for(int op=0;op<3;++op){if(id==soundTrackerEnableId(false,op)||id==soundTrackerEnableId(true,op))return op;
  for(int base:soundTrackerIds)if(id==soundTrackerOpId(base,false,op)||id==soundTrackerOpId(base,true,op))return op;}
 return -1;
}
inline constexpr std::array<int,2> dualPerformanceModes(int shared,int second,bool tracker1,bool tracker2) noexcept {
 if(!tracker1&&!tracker2)return {dualSharedMode(shared),dualSharedMode(shared)};
 return {tracker1?trackerMidiMode:std::clamp(shared,0,1),tracker2?trackerMidiMode:(tracker1?std::clamp(second,0,1):std::clamp(shared,0,1))};
}
// Preserve every legacy seed, but decorrelate the second engine from its very
// first note. Also used for Full Reset, so the streams never re-lock there.
inline constexpr uint32_t liveSynthVoiceSeed(int op,bool second) noexcept {
 return 0x12345678u ^ (uint32_t(op)*0x9e3779b9u) ^ (second?0xa511e9b3u:0u);
}
// Internal MIDI mode 2 is Chord 6 ONLY in the live Dual render context.
// Legacy MIDI Channels 1-3 must retain independent controls and unity mix.
inline constexpr bool dualChordSharing(int mode,bool master) noexcept {
 return (mode==1||mode==2)&&master;
}
inline constexpr bool synthChordNormalization(int mode,bool liveDual) noexcept {
 return mode==1||(liveDual&&mode==2);
}
// Use the very same parameter IDs in the grid and mixer; Chord 6 has its own centered default bank.
inline constexpr int dualPanParameter(int mode,int chip) noexcept {return (mode==2?dualChordPan1:dualPan1)+chip;}
inline constexpr bool dualPanControl(int id) noexcept {return id==dualPan1||id==dualPan2||id==dualChordPan1||id==dualChordPan2;}
// Integer percentage controls use only meaningful steps, not fractional increments.
inline constexpr std::array<double,5> dualPanSteps{{1.,2.,5.,10.,20.}};
inline constexpr int nextDualPanStep(int index,int direction) noexcept {
 return std::clamp(index+direction,0,int(dualPanSteps.size())-1);
}
// Stereo field translation: no source channel is discarded at hard pan.
// The two-channel sum is unchanged; center is exactly identity.
inline std::array<float,2> dualSidPan(float l,float r,float percent) noexcept {
 const float p=std::clamp(percent*.01f,-1.f,1.f);
 if(p<0.f)return {l-r*p,r*(1.f+p)};
 if(p>0.f)return {l*(1.f-p),r+l*p};
 return {l,r};
}
// Pan is already a block snapshot in renderDualSynth. Prepare its pure
// coefficients once, keeping the original arithmetic and channel sum.
struct DualSidPanCoefficients {
 float p=0.f,scale=1.f;
 static DualSidPanCoefficients prepare(float percent) noexcept {
  const float p=std::clamp(percent*.01f,-1.f,1.f);
  return {p,p<0.f?1.f+p:1.f-p};
 }
 std::array<float,2> apply(float l,float r) const noexcept {
  if(p<0.f)return {l-r*p,r*scale};
  if(p>0.f)return {l*scale,r+l*p};
  return {l,r};
 }
};
// A held physical key, gate or pedal latch prevents sleep regardless of
// output level or envelope stage. Do not scan other voices or compute peak
// until all such blockers are absent. The exact quiet counter is unchanged.
template<class Voices>
inline bool observeDualSidIdle(SidIdleSleep& idle,bool held,const Voices& voices,float l,float r) noexcept {
 if(held)return idle.observe(false,false,0.f);
 for(const auto& v:voices)if(v.gate||v.pedalLatched)return idle.observe(false,false,0.f);
 for(const auto& v:voices)if(v.amp.stage!=0||!(v.amp.level<=.0001f))return idle.observe(true,false,0.f);
 return idle.observe(true,true,std::max(std::abs(l),std::abs(r)));
}
// Physical key allocation for Chord 6. Alternate chip, then next operator.
// A stolen note is explicitly released before its slot is reused.
struct DualSidChord {
 struct Slot {int note=-1;std::uint64_t stamp=0;};
 std::array<Slot,6> slots{};
 std::uint64_t clock=0;
 struct Assignment{int slot=-1,stolen=-1;};
 static constexpr int chip(int slot) noexcept{return slot%2;}
 static constexpr int channel(int slot) noexcept{return slot/2+1;}
 void clear() noexcept{slots={};clock=0;}
 Assignment noteOn(int note) noexcept {
  int selected=-1;
  for(int i=0;i<6;++i)if(slots[i].note<0){selected=i;break;}
  if(selected<0){selected=0;for(int i=1;i<6;++i)if(slots[i].stamp<slots[selected].stamp)selected=i;}
  const int stolen=slots[selected].note;slots[selected]={note,++clock};return {selected,stolen};
 }
 int noteOff(int note) noexcept {
  int selected=-1;for(int i=0;i<6;++i)if(slots[i].note==note&&(selected<0||slots[i].stamp>slots[selected].stamp))selected=i;
  if(selected>=0)slots[selected]={};return selected;
 }
};
}
