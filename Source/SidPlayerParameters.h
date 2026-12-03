#pragma once
#include <array>
#include <cstddef>
#include <algorithm>
#include <string_view>
namespace biscot {
// IDs appended after the established synth and tracker parameters.
struct SidPlayerParameter { const char* id; const char* name; int page; float min,max,step,initial; };
inline constexpr std::array<SidPlayerParameter,69> sidPlayerParameters{{
 SidPlayerParameter{"sidTrigger","SID Transport",1,0,1,0.5f,0},
 SidPlayerParameter{"sidV1Gain","Op1 Volume",2,0,200,1,100}, {"sidV1Mute","Op1 Mute",2,0,1,1,0}, {"sidV1Solo","Op1 Solo",2,0,1,1,0}, {"sidV1Pan","Op1 Pan",2,-100,100,1,0}, {"sidV1Oct","Op1 Octave",2,-3,3,1,0}, {"sidV1Pitch","Op1 Transpose",2,-12,12,1,0}, {"sidV1Fine","Op1 Fine Tune",2,-100,100,1,0}, {"sidV1Wave","Op1 Waveform",2,0,15,1,0}, {"sidV1PW","Op1 Pulse Width Offset",2,-100,100,1,0},
 SidPlayerParameter{"sidV2Gain","Op2 Volume",3,0,200,1,100}, {"sidV2Mute","Op2 Mute",3,0,1,1,0}, {"sidV2Solo","Op2 Solo",3,0,1,1,0}, {"sidV2Pan","Op2 Pan",3,-100,100,1,0}, {"sidV2Oct","Op2 Octave",3,-3,3,1,0}, {"sidV2Pitch","Op2 Transpose",3,-12,12,1,0}, {"sidV2Fine","Op2 Fine Tune",3,-100,100,1,0}, {"sidV2Wave","Op2 Waveform",3,0,15,1,0}, {"sidV2PW","Op2 Pulse Width Offset",3,-100,100,1,0},
 SidPlayerParameter{"sidV3Gain","Op3 Volume",4,0,200,1,100}, {"sidV3Mute","Op3 Mute",4,0,1,1,0}, {"sidV3Solo","Op3 Solo",4,0,1,1,0}, {"sidV3Pan","Op3 Pan",4,-100,100,1,0}, {"sidV3Oct","Op3 Octave",4,-3,3,1,0}, {"sidV3Pitch","Op3 Transpose",4,-12,12,1,0}, {"sidV3Fine","Op3 Fine Tune",4,-100,100,1,0}, {"sidV3Wave","Op3 Waveform",4,0,15,1,0}, {"sidV3PW","Op3 Pulse Width Offset",4,-100,100,1,0},
 SidPlayerParameter{"sidDigiGain","Digi Volume",5,0,10000,1,100}, {"sidDigiMute","Digi Mute",5,0,1,1,0}, {"sidDigiSolo","Digi Solo",5,0,1,1,0}, {"sidDigiPan","Digi Pan",5,-100,100,1,0}, {"sidDigiBoost","8580 Digi Boost",5,0,1,1,1},
 SidPlayerParameter{"sidCutoff","SID Cutoff Offset",6,-100,100,0.01f,0}, {"sidResonance","SID Resonance Offset",6,-100,100,1,0}, {"sidFilterMode","SID Filter Mode",6,0,8,1,0}, {"sidFilterRoute","SID Filter Routing",6,0,8,1,0}, {"sidModel","SID Model",6,0,2,1,0}, {"sidBypass","SID Filter Bypass",6,0,1,1,0},
 SidPlayerParameter{"sidDelayTime","SID Delay Time (ms)",7,10,2000,1,350}, {"sidDelayFeedback","SID Delay Feedback",7,0,95,1,30}, {"sidDelayMix","SID Delay Mix",7,0,100,1,0}, {"sidDelaySync","SID Delay Sync",7,0,1,1,0}, {"sidDelayDivision","SID Delay Division",7,0,5,1,2}, {"sidDelayPingPong","SID Delay Ping Pong",7,0,1,1,0},
 SidPlayerParameter{"sidMaster","SID Master Volume",8,0,200,1,100}, {"sidWidth","SID Stereo Width",8,0,200,1,100},
 SidPlayerParameter{"sidLPGain","Filter Low Pass Volume",6,0,400,1,100}, {"sidBPGain","Filter Band Pass Volume",6,0,400,1,150}, {"sidHPGain","Filter High Pass Volume",6,0,400,1,125},
 SidPlayerParameter{"sidOp1Output","Op1 Output",2,0,6,1,0}, {"sidOp2Output","Op2 Output",3,0,6,1,0}, {"sidOp3Output","Op3 Output",4,0,6,1,0}, {"sidFilterOutput","Filter Output Routing",6,0,6,1,0}, {"sidDigiOutput","Digi Output",5,0,6,1,0}, {"sidDelayOutput","Delay Output",7,0,6,1,0},
 {"sidSongStep","Song",1,0,2,1,1}, {"sidSubsongStep","Subsong",1,0,2,1,1}, {"sidSeekStep","Seek",1,0,2,1,1}, {"sidSpeed","SID Varispeed",1,-75,100,1,0}, {"sidTempoSync","SID BPM Sync",1,0,1,1,0}, {"sidSourceBpm","SID Original BPM",1,20,300,0.1f,120}, {"sidTempo","SID Tempo",1,-75,100,1,0}, {"sidSeekSpeed","Seek Speed",1,1,64,1,32}, {"sidSeekSeconds","Seek Step",1,1,60,1,5},
 {"sidFilterInputGain","Filter Input",6,-24,24,0.1f,0}, {"sidFilterOutputGain","Filter Output",6,-24,24,0.01f,0},
 {"sidPlaylistMidiChannel","SID Playlist MIDI Channel",1,1,16,1,6}, {"sidPlaylistMidiExclusive","SID Player MIDI Exclusive",1,0,1,1,0}
}};
inline constexpr const char* sidPlayerChoices(const SidPlayerParameter& d) noexcept {
 const std::string_view id=d.id;
 if(id=="sidTrigger")return nullptr;
 if(id=="sidSongStep"||id=="sidSubsongStep")return "Previous|Idle|Next";
 if(id=="sidSeekStep")return "Backward|Idle|Forward";
 if(d.min==0&&d.max==1)return "Off|On";
 if(id.ends_with("Wave"))return "Original SID|Triangle|Saw|Triangle + Saw|Pulse|Triangle + Pulse|Saw + Pulse|Triangle + Saw + Pulse|Noise|Noise + Triangle|Noise + Saw|Noise + Triangle + Saw|Noise + Pulse|Noise + Triangle + Pulse|Noise + Saw + Pulse|All";
 if(id=="sidModel")return "Original SID|6581|8580";
 if(id=="sidFilterMode")return "Original SID|None|Low Pass|Band Pass|Low + Band|High Pass|Low + High|Band + High|Low + Band + High";
 if(id=="sidFilterRoute")return "Original SID|None|Op1|Op2|Op1 + Op2|Op3|Op1 + Op3|Op2 + Op3|All operators";
 if(id.ends_with("Output"))return "1/2|3/4|5/6|7/8|9/10|11/12|13/14";
 if(id=="sidDelayDivision")return "1/1|1/2|1/4|1/8|1/16|1/32";
 return nullptr;
}
inline constexpr int sidTriggerIndex=0;
inline constexpr size_t sidLegacyCount=56, sidSongStepIndex=56, sidSubsongStepIndex=57, sidSeekStepIndex=58, sidSpeedIndex=59, sidTempoSyncIndex=60, sidSourceBpmIndex=61, sidTempoIndex=62, sidSeekSpeedIndex=63, sidSeekSecondsIndex=64;
inline constexpr size_t sidFilterInputGainIndex=65, sidFilterOutputGainIndex=66;
inline constexpr size_t sidPlaylistMidiChannelIndex=67, sidPlaylistMidiExclusiveIndex=68;
inline constexpr bool sidIsMixParameter(size_t i){return i>0&&(i<sidSongStepIndex||(i>=sidSpeedIndex&&i<=sidTempoIndex)||i==sidFilterInputGainIndex||i==sidFilterOutputGainIndex);}
// Grid and host agree: Off, Pause, Play. Existing normalized host values are unchanged.
inline constexpr double sidTransportGridValue(double v){return v<.25?0.:v<.75?.5:1.;}
inline constexpr int sidSeekStepMs(int seconds){return std::clamp(seconds,1,60)*1000;}
inline double sidScanRate(double remaining,double sampleRate,double maximum){return std::min(std::clamp(maximum,1.,64.),remaining>sampleRate?64.:remaining>sampleRate*.25?16.:1.);}
inline double sidPlaybackRate(double speed,bool sync,double hostBpm,double originalBpm){return std::clamp((1.+speed/100.)*(sync?hostBpm/std::max(1.,originalBpm):1.),.25,2.);}

// Tempo drives the C64 timeline; its reciprocal compensates the audible oscillators only.
struct SidPlaybackRates { double clock, tempo; };
inline SidPlaybackRates sidPlaybackRates(double varispeed,double tempo,bool sync,double hostBpm,double originalBpm){
 const double t=sidPlaybackRate(tempo,sync,hostBpm,originalBpm);
 return {sidPlaybackRate(varispeed,false,hostBpm,originalBpm)*t,t};
}
inline constexpr std::size_t sidOutputFirst=50;
inline constexpr std::size_t sidDelayOutputIndex=55;
inline constexpr int sidVoiceIndex(unsigned i){return 1+int(i)*9;}
}
