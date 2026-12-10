#pragma once
#include "SidChipCapacity.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <algorithm>
#include <string_view>
#include "SidResidFilter.h"
namespace biscot {
// IDs appended after the established synth and tracker parameters.
struct SidPlayerParameter { const char* id; const char* name; int page; float min,max,step,initial; };
// Snap to the parameter's own range and step, including fractional and signed values.
inline double sidGridQuantize(const SidPlayerParameter& d,double value) noexcept {
 const double lo=d.min,hi=d.max,step=std::round(double(d.step)*1000000.)/1000000.;
 if(value<=lo)return lo;if(value>=hi)return hi;
 const auto snapped=std::clamp(lo+std::round((value-lo)/step)*step,lo,hi);
 if(snapped-lo<step*.1)return lo;if(hi-snapped<step*.1)return hi;return snapped;
}
inline bool sidGridSame(const SidPlayerParameter& d,double a,double b) noexcept {return std::abs(a-b)<double(d.step)*.1;}
inline constexpr std::array<SidPlayerParameter,310> sidPlayerParameters{{
 SidPlayerParameter{"sidTrigger","SID Transport",1,0,1,0.5f,0},
 SidPlayerParameter{"sidV1Gain","Op1 Volume",2,0,400,1,100}, {"sidV1Mute","Op1 Mute",2,0,1,1,0}, {"sidV1Solo","Op1 Solo",2,0,1,1,0}, {"sidV1Pan","Op1 Pan",2,-100,100,1,0}, {"sidV1Oct","Op1 Octave",2,-3,3,1,0}, {"sidV1Pitch","Op1 Transpose",2,-12,12,1,0}, {"sidV1Fine","Op1 Fine Tune",2,-100,100,1,0}, {"sidV1Wave","Op1 Waveform",2,0,15,1,0}, {"sidV1PW","Op1 Pulse Width Offset",2,-100,100,1,0},
 SidPlayerParameter{"sidV2Gain","Op2 Volume",3,0,400,1,100}, {"sidV2Mute","Op2 Mute",3,0,1,1,0}, {"sidV2Solo","Op2 Solo",3,0,1,1,0}, {"sidV2Pan","Op2 Pan",3,-100,100,1,0}, {"sidV2Oct","Op2 Octave",3,-3,3,1,0}, {"sidV2Pitch","Op2 Transpose",3,-12,12,1,0}, {"sidV2Fine","Op2 Fine Tune",3,-100,100,1,0}, {"sidV2Wave","Op2 Waveform",3,0,15,1,0}, {"sidV2PW","Op2 Pulse Width Offset",3,-100,100,1,0},
 SidPlayerParameter{"sidV3Gain","Op3 Volume",4,0,400,1,100}, {"sidV3Mute","Op3 Mute",4,0,1,1,0}, {"sidV3Solo","Op3 Solo",4,0,1,1,0}, {"sidV3Pan","Op3 Pan",4,-100,100,1,0}, {"sidV3Oct","Op3 Octave",4,-3,3,1,0}, {"sidV3Pitch","Op3 Transpose",4,-12,12,1,0}, {"sidV3Fine","Op3 Fine Tune",4,-100,100,1,0}, {"sidV3Wave","Op3 Waveform",4,0,15,1,0}, {"sidV3PW","Op3 Pulse Width Offset",4,-100,100,1,0},
 SidPlayerParameter{"sidDigiGain","Digi Volume",5,0,10000,1,100}, {"sidDigiMute","Digi Mute",5,0,1,1,0}, {"sidDigiSolo","Digi Solo",5,0,1,1,0}, {"sidDigiPan","Digi Pan",5,-100,100,1,0}, {"sidDigiBoost","8580 Digi Boost",5,0,1,1,1},
 SidPlayerParameter{"sidCutoff","SID Cutoff Offset",6,-100,100,0.01f,0}, {"sidResonance","SID Resonance Offset",6,-100,100,1,0}, {"sidFilterMode","SID Filter Mode",6,0,8,1,0}, {"sidFilterRoute","SID Filter Routing",6,0,8,1,0}, {"sidModel","SID Model",6,0,2,1,0}, {"sidBypass","SID Filter Bypass",6,0,1,1,0},
 SidPlayerParameter{"sidDelayTime","SID Delay Time (ms)",7,10,2000,1,350}, {"sidDelayFeedback","SID Delay Feedback",7,0,95,1,30}, {"sidDelayMix","SID Delay Mix",7,0,100,1,0}, {"sidDelaySync","SID Delay Sync",7,0,1,1,0}, {"sidDelayDivision","SID Delay Division",7,0,5,1,2}, {"sidDelayPingPong","SID Delay Ping Pong",7,0,1,1,0},
 SidPlayerParameter{"sidMaster","SID Master Volume",8,0,200,1,100}, {"sidWidth","SID Stereo Width",8,0,200,1,100},
 SidPlayerParameter{"sidLPGain","Filter Low Pass Volume",6,0,400,1,100}, {"sidBPGain","Filter Band Pass Volume",6,0,400,1,150}, {"sidHPGain","Filter High Pass Volume",6,0,400,1,125},
 SidPlayerParameter{"sidOp1Output","Op1 Output",2,0,6,1,0}, {"sidOp2Output","Op2 Output",3,0,6,1,0}, {"sidOp3Output","Op3 Output",4,0,6,1,0}, {"sidFilterOutput","Filter Output Routing",6,0,6,1,0}, {"sidDigiOutput","Digi Output",5,0,6,1,0}, {"sidDelayOutput","Delay Output",7,0,6,1,0},
 {"sidSongStep","Song",1,0,2,1,1}, {"sidSubsongStep","Subsong",1,0,2,1,1}, {"sidSeekStep","Seek",1,0,2,1,1}, {"sidSpeed","SID Varispeed",1,-75,100,1,0}, {"sidTempoSync","SID BPM Sync",1,0,1,1,0}, {"sidSourceBpm","SID Original BPM",1,20,300,0.1f,120}, {"sidTempo","SID Tempo",1,-75,100,1,0}, {"sidSeekSpeed","Seek Speed",1,1,64,1,32}, {"sidSeekSeconds","Seek Step",1,1,60,1,5},
 {"sidFilterInputGain","Filter Input",6,-24,24,0.1f,0}, {"sidFilterOutputGain","Filter Output",6,-24,24,0.01f,0},
 {"sidPlaylistMidiChannel","Legacy SID Playlist MIDI Channel (unused)",1,1,16,1,6}, {"sidPlaylistMidiExclusive","Legacy SID Player MIDI Exclusive (unused)",1,0,1,1,0},
 {"sidV1Gain_sid2", "SID 2 Op1 Volume", 2,0,400,1,100},
 {"sidV1Mute_sid2", "SID 2 Op1 Mute", 2,0,1,1,0},
 {"sidV1Solo_sid2", "SID 2 Op1 Solo", 2,0,1,1,0},
 {"sidV1Pan_sid2", "SID 2 Op1 Pan", 2,-100,100,1,0},
 {"sidV1Oct_sid2", "SID 2 Op1 Octave", 2,-3,3,1,0},
 {"sidV1Pitch_sid2", "SID 2 Op1 Transpose", 2,-12,12,1,0},
 {"sidV1Fine_sid2", "SID 2 Op1 Fine Tune", 2,-100,100,1,0},
 {"sidV1Wave_sid2", "SID 2 Op1 Waveform", 2,0,15,1,0},
 {"sidV1PW_sid2", "SID 2 Op1 Pulse Width Offset", 2,-100,100,1,0},
 {"sidV2Gain_sid2", "SID 2 Op2 Volume", 3,0,400,1,100},
 {"sidV2Mute_sid2", "SID 2 Op2 Mute", 3,0,1,1,0},
 {"sidV2Solo_sid2", "SID 2 Op2 Solo", 3,0,1,1,0},
 {"sidV2Pan_sid2", "SID 2 Op2 Pan", 3,-100,100,1,0},
 {"sidV2Oct_sid2", "SID 2 Op2 Octave", 3,-3,3,1,0},
 {"sidV2Pitch_sid2", "SID 2 Op2 Transpose", 3,-12,12,1,0},
 {"sidV2Fine_sid2", "SID 2 Op2 Fine Tune", 3,-100,100,1,0},
 {"sidV2Wave_sid2", "SID 2 Op2 Waveform", 3,0,15,1,0},
 {"sidV2PW_sid2", "SID 2 Op2 Pulse Width Offset", 3,-100,100,1,0},
 {"sidV3Gain_sid2", "SID 2 Op3 Volume", 4,0,400,1,100},
 {"sidV3Mute_sid2", "SID 2 Op3 Mute", 4,0,1,1,0},
 {"sidV3Solo_sid2", "SID 2 Op3 Solo", 4,0,1,1,0},
 {"sidV3Pan_sid2", "SID 2 Op3 Pan", 4,-100,100,1,0},
 {"sidV3Oct_sid2", "SID 2 Op3 Octave", 4,-3,3,1,0},
 {"sidV3Pitch_sid2", "SID 2 Op3 Transpose", 4,-12,12,1,0},
 {"sidV3Fine_sid2", "SID 2 Op3 Fine Tune", 4,-100,100,1,0},
 {"sidV3Wave_sid2", "SID 2 Op3 Waveform", 4,0,15,1,0},
 {"sidV3PW_sid2", "SID 2 Op3 Pulse Width Offset", 4,-100,100,1,0},
 {"sidDigiGain_sid2", "SID 2 Digi Volume", 5,0,10000,1,100},
 {"sidDigiMute_sid2", "SID 2 Digi Mute", 5,0,1,1,0},
 {"sidDigiSolo_sid2", "SID 2 Digi Solo", 5,0,1,1,0},
 {"sidDigiPan_sid2", "SID 2 Digi Pan", 5,-100,100,1,0},
 {"sidDigiBoost_sid2", "SID 2 8580 Digi Boost", 5,0,1,1,1},
 {"sidCutoff_sid2", "SID 2 Cutoff Offset", 6,-100,100,0.01f,0},
 {"sidResonance_sid2", "SID 2 Resonance Offset", 6,-100,100,1,0},
 {"sidFilterMode_sid2", "SID 2 Filter Mode", 6,0,8,1,0},
 {"sidFilterRoute_sid2", "SID 2 Filter Routing", 6,0,8,1,0},
 {"sidModel_sid2", "SID 2 Model", 6,0,2,1,0},
 {"sidBypass_sid2", "SID 2 Filter Bypass", 6,0,1,1,0},
 {"sidLPGain_sid2", "SID 2 Filter Low Pass Volume", 6,0,400,1,100},
 {"sidBPGain_sid2", "SID 2 Filter Band Pass Volume", 6,0,400,1,150},
 {"sidHPGain_sid2", "SID 2 Filter High Pass Volume", 6,0,400,1,125},
 {"sidOp1Output_sid2", "SID 2 Op1 Output", 2,0,6,1,0},
 {"sidOp2Output_sid2", "SID 2 Op2 Output", 3,0,6,1,0},
 {"sidOp3Output_sid2", "SID 2 Op3 Output", 4,0,6,1,0},
 {"sidFilterOutput_sid2", "SID 2 Filter Output Routing", 6,0,6,1,0},
 {"sidDigiOutput_sid2", "SID 2 Digi Output", 5,0,6,1,0},
 {"sidFilterInputGain_sid2", "SID 2 Filter Input", 6,-24,24,0.1f,0},
 {"sidFilterOutputGain_sid2", "SID 2 Filter Output", 6,-24,24,0.01f,0},
 {"sidV1Gain_sid3", "SID 3 Op1 Volume", 2,0,400,1,100},
 {"sidV1Mute_sid3", "SID 3 Op1 Mute", 2,0,1,1,0},
 {"sidV1Solo_sid3", "SID 3 Op1 Solo", 2,0,1,1,0},
 {"sidV1Pan_sid3", "SID 3 Op1 Pan", 2,-100,100,1,0},
 {"sidV1Oct_sid3", "SID 3 Op1 Octave", 2,-3,3,1,0},
 {"sidV1Pitch_sid3", "SID 3 Op1 Transpose", 2,-12,12,1,0},
 {"sidV1Fine_sid3", "SID 3 Op1 Fine Tune", 2,-100,100,1,0},
 {"sidV1Wave_sid3", "SID 3 Op1 Waveform", 2,0,15,1,0},
 {"sidV1PW_sid3", "SID 3 Op1 Pulse Width Offset", 2,-100,100,1,0},
 {"sidV2Gain_sid3", "SID 3 Op2 Volume", 3,0,400,1,100},
 {"sidV2Mute_sid3", "SID 3 Op2 Mute", 3,0,1,1,0},
 {"sidV2Solo_sid3", "SID 3 Op2 Solo", 3,0,1,1,0},
 {"sidV2Pan_sid3", "SID 3 Op2 Pan", 3,-100,100,1,0},
 {"sidV2Oct_sid3", "SID 3 Op2 Octave", 3,-3,3,1,0},
 {"sidV2Pitch_sid3", "SID 3 Op2 Transpose", 3,-12,12,1,0},
 {"sidV2Fine_sid3", "SID 3 Op2 Fine Tune", 3,-100,100,1,0},
 {"sidV2Wave_sid3", "SID 3 Op2 Waveform", 3,0,15,1,0},
 {"sidV2PW_sid3", "SID 3 Op2 Pulse Width Offset", 3,-100,100,1,0},
 {"sidV3Gain_sid3", "SID 3 Op3 Volume", 4,0,400,1,100},
 {"sidV3Mute_sid3", "SID 3 Op3 Mute", 4,0,1,1,0},
 {"sidV3Solo_sid3", "SID 3 Op3 Solo", 4,0,1,1,0},
 {"sidV3Pan_sid3", "SID 3 Op3 Pan", 4,-100,100,1,0},
 {"sidV3Oct_sid3", "SID 3 Op3 Octave", 4,-3,3,1,0},
 {"sidV3Pitch_sid3", "SID 3 Op3 Transpose", 4,-12,12,1,0},
 {"sidV3Fine_sid3", "SID 3 Op3 Fine Tune", 4,-100,100,1,0},
 {"sidV3Wave_sid3", "SID 3 Op3 Waveform", 4,0,15,1,0},
 {"sidV3PW_sid3", "SID 3 Op3 Pulse Width Offset", 4,-100,100,1,0},
 {"sidDigiGain_sid3", "SID 3 Digi Volume", 5,0,10000,1,100},
 {"sidDigiMute_sid3", "SID 3 Digi Mute", 5,0,1,1,0},
 {"sidDigiSolo_sid3", "SID 3 Digi Solo", 5,0,1,1,0},
 {"sidDigiPan_sid3", "SID 3 Digi Pan", 5,-100,100,1,0},
 {"sidDigiBoost_sid3", "SID 3 8580 Digi Boost", 5,0,1,1,1},
 {"sidCutoff_sid3", "SID 3 Cutoff Offset", 6,-100,100,0.01f,0},
 {"sidResonance_sid3", "SID 3 Resonance Offset", 6,-100,100,1,0},
 {"sidFilterMode_sid3", "SID 3 Filter Mode", 6,0,8,1,0},
 {"sidFilterRoute_sid3", "SID 3 Filter Routing", 6,0,8,1,0},
 {"sidModel_sid3", "SID 3 Model", 6,0,2,1,0},
 {"sidBypass_sid3", "SID 3 Filter Bypass", 6,0,1,1,0},
 {"sidLPGain_sid3", "SID 3 Filter Low Pass Volume", 6,0,400,1,100},
 {"sidBPGain_sid3", "SID 3 Filter Band Pass Volume", 6,0,400,1,150},
 {"sidHPGain_sid3", "SID 3 Filter High Pass Volume", 6,0,400,1,125},
 {"sidOp1Output_sid3", "SID 3 Op1 Output", 2,0,6,1,0},
 {"sidOp2Output_sid3", "SID 3 Op2 Output", 3,0,6,1,0},
 {"sidOp3Output_sid3", "SID 3 Op3 Output", 4,0,6,1,0},
 {"sidFilterOutput_sid3", "SID 3 Filter Output Routing", 6,0,6,1,0},
 {"sidDigiOutput_sid3", "SID 3 Digi Output", 5,0,6,1,0},
 {"sidFilterInputGain_sid3", "SID 3 Filter Input", 6,-24,24,0.1f,0},
 {"sidFilterOutputGain_sid3", "SID 3 Filter Output", 6,-24,24,0.01f,0},
 {"sidFilterEngine","SID Filter Engine",6,0,6,1,1},
 {"sidFilterEngine_sid2","SID 2 Filter Engine",6,0,6,1,1},
 {"sidFilterEngine_sid3","SID 3 Filter Engine",6,0,6,1,1},
 {"sidOp1DelaySend","Op1 Delay Send",7,0,100,1,100}, {"sidOp2DelaySend","Op2 Delay Send",7,0,100,1,100}, {"sidOp3DelaySend","Op3 Delay Send",7,0,100,1,100}, {"sidDigiDelaySend","Digi Tune Delay Send",7,0,100,1,0},
 {"sidV1AutoPingPongPan", "Op1 Auto Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1AutoPanCurve", "Op1 Auto Pan Curve", 2,0,100,1,0},
 {"sidV1EnvelopePingPongPan", "Op1 Envelope Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1EnvelopePanCurve", "Op1 Envelope Pan Curve", 2,0,100,1,0},
 {"sidV2AutoPingPongPan", "Op2 Auto Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2AutoPanCurve", "Op2 Auto Pan Curve", 3,0,100,1,0},
 {"sidV2EnvelopePingPongPan", "Op2 Envelope Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2EnvelopePanCurve", "Op2 Envelope Pan Curve", 3,0,100,1,0},
 {"sidV3AutoPingPongPan", "Op3 Auto Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3AutoPanCurve", "Op3 Auto Pan Curve", 4,0,100,1,0},
 {"sidV3EnvelopePingPongPan", "Op3 Envelope Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3EnvelopePanCurve", "Op3 Envelope Pan Curve", 4,0,100,1,0},
 {"sidV1AutoPingPongPan_sid2", "SID 2 Op1 Auto Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1AutoPanCurve_sid2", "SID 2 Op1 Auto Pan Curve", 2,0,100,1,0},
 {"sidV1EnvelopePingPongPan_sid2", "SID 2 Op1 Envelope Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1EnvelopePanCurve_sid2", "SID 2 Op1 Envelope Pan Curve", 2,0,100,1,0},
 {"sidV2AutoPingPongPan_sid2", "SID 2 Op2 Auto Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2AutoPanCurve_sid2", "SID 2 Op2 Auto Pan Curve", 3,0,100,1,0},
 {"sidV2EnvelopePingPongPan_sid2", "SID 2 Op2 Envelope Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2EnvelopePanCurve_sid2", "SID 2 Op2 Envelope Pan Curve", 3,0,100,1,0},
 {"sidV3AutoPingPongPan_sid2", "SID 2 Op3 Auto Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3AutoPanCurve_sid2", "SID 2 Op3 Auto Pan Curve", 4,0,100,1,0},
 {"sidV3EnvelopePingPongPan_sid2", "SID 2 Op3 Envelope Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3EnvelopePanCurve_sid2", "SID 2 Op3 Envelope Pan Curve", 4,0,100,1,0},
 {"sidV1AutoPingPongPan_sid3", "SID 3 Op1 Auto Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1AutoPanCurve_sid3", "SID 3 Op1 Auto Pan Curve", 2,0,100,1,0},
 {"sidV1EnvelopePingPongPan_sid3", "SID 3 Op1 Envelope Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1EnvelopePanCurve_sid3", "SID 3 Op1 Envelope Pan Curve", 2,0,100,1,0},
 {"sidV2AutoPingPongPan_sid3", "SID 3 Op2 Auto Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2AutoPanCurve_sid3", "SID 3 Op2 Auto Pan Curve", 3,0,100,1,0},
 {"sidV2EnvelopePingPongPan_sid3", "SID 3 Op2 Envelope Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2EnvelopePanCurve_sid3", "SID 3 Op2 Envelope Pan Curve", 3,0,100,1,0},
 {"sidV3AutoPingPongPan_sid3", "SID 3 Op3 Auto Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3AutoPanCurve_sid3", "SID 3 Op3 Auto Pan Curve", 4,0,100,1,0},
 {"sidV3EnvelopePingPongPan_sid3", "SID 3 Op3 Envelope Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3EnvelopePanCurve_sid3", "SID 3 Op3 Envelope Pan Curve", 4,0,100,1,0},
 {"sidFx1Mode", "FX 1 Send Mode", 7,0,1,1,0},
 {"sidFx1Op1Send", "FX 1 Op1 Send", 7,0,200,1,100},
 {"sidFx1Op2Send", "FX 1 Op2 Send", 7,0,200,1,100},
 {"sidFx1Op3Send", "FX 1 Op3 Send", 7,0,200,1,100},
 {"sidFx1DigiSend", "FX 1 Digi Tune Send", 7,0,200,1,100},
 {"sidFx1FilterSend", "FX 1 Filter Send", 7,0,200,1,100},
 {"sidFx2Mode", "FX 2 Send Mode", 7,0,1,1,0},
 {"sidFx2Op1Send", "FX 2 Op1 Send", 7,0,200,1,100},
 {"sidFx2Op2Send", "FX 2 Op2 Send", 7,0,200,1,100},
 {"sidFx2Op3Send", "FX 2 Op3 Send", 7,0,200,1,100},
 {"sidFx2DigiSend", "FX 2 Digi Tune Send", 7,0,200,1,100},
 {"sidFx2FilterSend", "FX 2 Filter Send", 7,0,200,1,100},
 {"sidFx3Mode", "FX 3 Send Mode", 7,0,1,1,0},
 {"sidFx3Op1Send", "FX 3 Op1 Send", 7,0,200,1,100},
 {"sidFx3Op2Send", "FX 3 Op2 Send", 7,0,200,1,100},
 {"sidFx3Op3Send", "FX 3 Op3 Send", 7,0,200,1,100},
 {"sidFx3DigiSend", "FX 3 Digi Tune Send", 7,0,200,1,100},
 {"sidFx3FilterSend", "FX 3 Filter Send", 7,0,200,1,100},
 {"sidFx4Mode", "FX 4 Send Mode", 7,0,1,1,0},
 {"sidFx4Op1Send", "FX 4 Op1 Send", 7,0,200,1,100},
 {"sidFx4Op2Send", "FX 4 Op2 Send", 7,0,200,1,100},
 {"sidFx4Op3Send", "FX 4 Op3 Send", 7,0,200,1,100},
 {"sidFx4DigiSend", "FX 4 Digi Tune Send", 7,0,200,1,100},
 {"sidFx4FilterSend", "FX 4 Filter Send", 7,0,200,1,100},
 {"sidNoiseCharacter", "Noise Character", 1,0,1,0.001f,1},
 {"sidNoisePitch", "Noise Pitch", 2,-24,24,0.1f,0},
 {"sidNoisePitchOp2", "Noise Pitch", 3,-24,24,0.1f,0},
 {"sidNoisePitchOp3", "Noise Pitch", 4,-24,24,0.1f,0},
 {"sidNoisePitchOp1_sid2", "Noise Pitch", 2,-24,24,0.1f,0},
 {"sidNoisePitchOp2_sid2", "Noise Pitch", 3,-24,24,0.1f,0},
 {"sidNoisePitchOp3_sid2", "Noise Pitch", 4,-24,24,0.1f,0},
 {"sidNoisePitchOp1_sid3", "Noise Pitch", 2,-24,24,0.1f,0},
 {"sidNoisePitchOp2_sid3", "Noise Pitch", 3,-24,24,0.1f,0},
 {"sidNoisePitchOp3_sid3", "Noise Pitch", 4,-24,24,0.1f,0} ,
 {"sidV1Gain_sid4","Op1 Volume",2,0,400,1,100},
 {"sidV1Mute_sid4","Op1 Mute",2,0,1,1,0},
 {"sidV1Solo_sid4","Op1 Solo",2,0,1,1,0},
 {"sidV1Pan_sid4","Op1 Pan",2,-100,100,1,0},
 {"sidV1Oct_sid4","Op1 Octave",2,-3,3,1,0},
 {"sidV1Pitch_sid4","Op1 Transpose",2,-12,12,1,0},
 {"sidV1Fine_sid4","Op1 Fine Tune",2,-100,100,1,0},
 {"sidV1Wave_sid4","Op1 Waveform",2,0,15,1,0},
 {"sidV1PW_sid4","Op1 Pulse Width Offset",2,-100,100,1,0},
 {"sidV2Gain_sid4","Op2 Volume",3,0,400,1,100},
 {"sidV2Mute_sid4","Op2 Mute",3,0,1,1,0},
 {"sidV2Solo_sid4","Op2 Solo",3,0,1,1,0},
 {"sidV2Pan_sid4","Op2 Pan",3,-100,100,1,0},
 {"sidV2Oct_sid4","Op2 Octave",3,-3,3,1,0},
 {"sidV2Pitch_sid4","Op2 Transpose",3,-12,12,1,0},
 {"sidV2Fine_sid4","Op2 Fine Tune",3,-100,100,1,0},
 {"sidV2Wave_sid4","Op2 Waveform",3,0,15,1,0},
 {"sidV2PW_sid4","Op2 Pulse Width Offset",3,-100,100,1,0},
 {"sidV3Gain_sid4","Op3 Volume",4,0,400,1,100},
 {"sidV3Mute_sid4","Op3 Mute",4,0,1,1,0},
 {"sidV3Solo_sid4","Op3 Solo",4,0,1,1,0},
 {"sidV3Pan_sid4","Op3 Pan",4,-100,100,1,0},
 {"sidV3Oct_sid4","Op3 Octave",4,-3,3,1,0},
 {"sidV3Pitch_sid4","Op3 Transpose",4,-12,12,1,0},
 {"sidV3Fine_sid4","Op3 Fine Tune",4,-100,100,1,0},
 {"sidV3Wave_sid4","Op3 Waveform",4,0,15,1,0},
 {"sidV3PW_sid4","Op3 Pulse Width Offset",4,-100,100,1,0},
 {"sidDigiGain_sid4","Digi Volume",5,0,10000,1,100},
 {"sidDigiMute_sid4","Digi Mute",5,0,1,1,0},
 {"sidDigiSolo_sid4","Digi Solo",5,0,1,1,0},
 {"sidDigiPan_sid4","Digi Pan",5,-100,100,1,0},
 {"sidDigiBoost_sid4","8580 Digi Boost",5,0,1,1,1},
 {"sidCutoff_sid4","SID Cutoff Offset",6,-100,100,0.01f,0},
 {"sidResonance_sid4","SID Resonance Offset",6,-100,100,1,0},
 {"sidFilterMode_sid4","SID Filter Mode",6,0,8,1,0},
 {"sidFilterRoute_sid4","SID Filter Routing",6,0,8,1,0},
 {"sidModel_sid4","SID Model",6,0,2,1,0},
 {"sidBypass_sid4","SID Filter Bypass",6,0,1,1,0},
 {"sidLPGain_sid4","Filter Low Pass Volume",6,0,400,1,100},
 {"sidBPGain_sid4","Filter Band Pass Volume",6,0,400,1,150},
 {"sidHPGain_sid4","Filter High Pass Volume",6,0,400,1,125},
 {"sidOp1Output_sid4","Op1 Output",2,0,6,1,0},
 {"sidOp2Output_sid4","Op2 Output",3,0,6,1,0},
 {"sidOp3Output_sid4","Op3 Output",4,0,6,1,0},
 {"sidFilterOutput_sid4","Filter Output Routing",6,0,6,1,0},
 {"sidDigiOutput_sid4","Digi Output",5,0,6,1,0},
 {"sidFilterInputGain_sid4","Filter Input",6,-24,24,0.1f,0},
 {"sidFilterOutputGain_sid4","Filter Output",6,-24,24,0.01f,0},
 {"sidFilterEngine_sid4","SID Filter Engine",6,0,6,1,1},
 {"sidV1AutoPingPongPan_sid4", "Op1 Auto Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1AutoPanCurve_sid4", "Op1 Auto Pan Curve", 2,0,100,1,0},
 {"sidV1EnvelopePingPongPan_sid4", "Op1 Envelope Ping Pong Pan", 2,-100,100,1,0},
 {"sidV1EnvelopePanCurve_sid4", "Op1 Envelope Pan Curve", 2,0,100,1,0},
 {"sidV2AutoPingPongPan_sid4", "Op2 Auto Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2AutoPanCurve_sid4", "Op2 Auto Pan Curve", 3,0,100,1,0},
 {"sidV2EnvelopePingPongPan_sid4", "Op2 Envelope Ping Pong Pan", 3,-100,100,1,0},
 {"sidV2EnvelopePanCurve_sid4", "Op2 Envelope Pan Curve", 3,0,100,1,0},
 {"sidV3AutoPingPongPan_sid4", "Op3 Auto Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3AutoPanCurve_sid4", "Op3 Auto Pan Curve", 4,0,100,1,0},
 {"sidV3EnvelopePingPongPan_sid4", "Op3 Envelope Ping Pong Pan", 4,-100,100,1,0},
 {"sidV3EnvelopePanCurve_sid4", "Op3 Envelope Pan Curve", 4,0,100,1,0},
 {"sidNoisePitch_sid4", "Noise Pitch", 2,-24,24,0.1f,0},
 {"sidNoisePitchOp2_sid4", "Noise Pitch", 3,-24,24,0.1f,0},
 {"sidNoisePitchOp3_sid4", "Noise Pitch", 4,-24,24,0.1f,0},
 {"sidStereoPosition", "SID Stereo Position", 8,0,3,1,0},
 {"sidStereoPosition_sid2", "SID Stereo Position", 8,0,3,1,0},
 {"sidStereoPosition_sid3", "SID Stereo Position", 8,0,3,1,0},
 {"sidStereoPosition_sid4", "SID Stereo Position", 8,0,3,1,0}
}};
inline constexpr const char* sidPlayerChoices(const SidPlayerParameter& d) noexcept {
 std::string_view id=d.id;
 if(id.ends_with("_sid2")||id.ends_with("_sid3")||id.ends_with("_sid4"))id.remove_suffix(5);
 if(id=="sidTrigger"||id=="sidNoiseCharacter")return nullptr;
 if(id=="sidSongStep"||id=="sidSubsongStep")return "Previous|Idle|Next";
 if(id=="sidSeekStep")return "Backward|Idle|Forward";
 if(id.starts_with("sidFx")&&id.ends_with("Mode"))return "Off (Insert)|Send";
 if(d.min==0&&d.max==1)return "Off|On";
 if(id.ends_with("Wave"))return "Original SID|Triangle|Saw|Triangle + Saw|Pulse|Triangle + Pulse|Saw + Pulse|Triangle + Saw + Pulse|Noise|Noise + Triangle|Noise + Saw|Noise + Triangle + Saw|Noise + Pulse|Noise + Triangle + Pulse|Noise + Saw + Pulse|All";
 if(id=="sidFilterEngine")return sidFilterEngineChoices;
 if(id=="sidStereoPosition")return "Original SID|Left|Center|Right";
 if(id=="sidModel")return "Original SID|6581|8580";
 if(id=="sidFilterMode")return "Original SID|None|Low Pass|Band Pass|Low + Band|High Pass|Low + High|Band + High|Low + Band + High";
 if(id=="sidFilterRoute")return "Original SID|None|Op1|Op2|Op1 + Op2|Op3|Op1 + Op3|Op2 + Op3|All operators";
 if(id.ends_with("Output"))return "1/2|3/4|5/6|7/8|9/10|11/12|13/14";
 if(id=="sidDelayDivision")return "1/1|1/2|1/4|1/8|1/16|1/32";
 return nullptr;
}
inline constexpr int sidTriggerIndex=0;
inline constexpr size_t sidMasterVolumeIndex=45;
static_assert(std::string_view(sidPlayerParameters[sidMasterVolumeIndex].id)=="sidMaster");
inline constexpr size_t sidLegacyCount=56, sidSongStepIndex=56, sidSubsongStepIndex=57, sidSeekStepIndex=58, sidSpeedIndex=59, sidTempoSyncIndex=60, sidSourceBpmIndex=61, sidTempoIndex=62, sidSeekSpeedIndex=63, sidSeekSecondsIndex=64;
inline constexpr size_t sidFilterInputGainIndex=65, sidFilterOutputGainIndex=66;
inline constexpr size_t sidPlaylistMidiChannelIndex=67, sidPlaylistMidiExclusiveIndex=68;
inline constexpr size_t sidSingleParameterCount=69, sidChipParameterCount=48;
inline constexpr size_t sidFilterEngineIndex=165;
// Playlist calibration: 100 on Biscot equals the previous 2000. reSIDfp
// remains at unity. Keep raw parameter IDs and units for song/slice storage.
inline constexpr double sidPlayerDigiLevel(double percent,unsigned engine) noexcept {
 return std::clamp(percent,0.,10000.)/100.*(sidUsesResidFilter(engine)?1.:20.);
}
inline constexpr size_t sidDelaySendFirst=168, sidEventPanFirst=172, sidEventPanPerChip=12;
inline constexpr size_t sidFxRoutingFirst=208, sidFxRoutingStride=6, sidFxRoutingSlots=4;
inline constexpr size_t sidNoiseCharacterIndex=232, sidNoisePitchIndex=233;
inline constexpr size_t sidStereoPositionIndex=306;
inline constexpr size_t sid4ParameterFirst=242,sid4FilterEngine=290,sid4EventPanFirst=291,sid4NoisePitchFirst=303;
inline constexpr size_t sidNoisePitchFor(unsigned op,unsigned chip=0){return (chip==3?sid4NoisePitchFirst:sidNoisePitchIndex+3*std::min(chip,2u))+std::min(op,2u);}
inline constexpr bool sidIsNoisePitch(size_t i){return (i>=sidNoisePitchIndex&&i<sidNoisePitchIndex+9)||(i>=sid4NoisePitchFirst&&i<sid4NoisePitchFirst+3);}
inline constexpr size_t sidFxRoutingEnd=sidFxRoutingFirst+sidFxRoutingStride*sidFxRoutingSlots;
inline constexpr bool sidIsFxRouting(size_t i){return i>=sidFxRoutingFirst&&i<sidFxRoutingEnd;}
inline constexpr bool sidIsFxSendLevel(size_t i){return sidIsFxRouting(i)&&(i-sidFxRoutingFirst)%sidFxRoutingStride!=0;}
inline constexpr size_t sidFxModeIndex(size_t slot){return sidFxRoutingFirst+slot*sidFxRoutingStride;}
inline constexpr size_t sidFxModeForLevel(size_t i){return sidFxModeIndex((i-sidFxRoutingFirst)/sidFxRoutingStride);}
inline constexpr size_t sidEventPanIndex(unsigned op,unsigned field=0){return sidEventPanFirst+op*4+field;}
inline constexpr bool sidIsFilterEngine(size_t i){return (i>=sidFilterEngineIndex&&i<sidDelaySendFirst)||i==sid4FilterEngine;}
inline constexpr float sidStoredFilterDefault(size_t i,bool legacyLocked){return sidIsFilterEngine(i)&&legacyLocked?0.f:sidPlayerParameters[i].initial;}
inline constexpr std::array<size_t,sidChipParameterCount> sidChipBaseParameters{{1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,47,48,49,50,51,52,53,54,65,66}};
inline constexpr size_t sidChipParameter(size_t base,unsigned chip){
 if(base==sidStereoPositionIndex)return sidStereoPositionIndex+chip;
 if(chip==0)return base;
 if(chip==3){
  if(base>=sidNoisePitchIndex&&base<sidNoisePitchIndex+3)return sid4NoisePitchFirst+base-sidNoisePitchIndex;
  if(base>=sidEventPanFirst&&base<sidEventPanFirst+sidEventPanPerChip)return sid4EventPanFirst+base-sidEventPanFirst;
  if(base==sidFilterEngineIndex)return sid4FilterEngine;
  for(size_t n=0;n<sidChipBaseParameters.size();++n)if(sidChipBaseParameters[n]==base)return sid4ParameterFirst+n;
  return base;
 }
 if(sidIsNoisePitch(base))return sidNoisePitchFor(unsigned((base-sidNoisePitchIndex)%3),chip);
 if(base>=sidEventPanFirst&&base<sidEventPanFirst+sidEventPanPerChip)return base+std::min(chip,2u)*sidEventPanPerChip;
 if(base==sidFilterEngineIndex)return sidFilterEngineIndex+std::min(chip,2u);
 for(size_t n=0;n<sidChipBaseParameters.size();++n)if(sidChipBaseParameters[n]==base)return sidSingleParameterCount+(chip-1)*sidChipParameterCount+n;
 return base;
}
inline constexpr size_t sidBaseParameter(size_t i){
 if(i>=sidPlayerParameters.size())return i;
 if(i>=sidStereoPositionIndex)return sidStereoPositionIndex;
 if(i>=sid4NoisePitchFirst)return sidNoisePitchIndex+i-sid4NoisePitchFirst;
 if(i>=sid4EventPanFirst)return sidEventPanFirst+i-sid4EventPanFirst;
 if(i==sid4FilterEngine)return sidFilterEngineIndex;
 if(i>=sid4ParameterFirst)return sidChipBaseParameters[i-sid4ParameterFirst];
 return sidIsNoisePitch(i)?sidNoisePitchFor(unsigned((i-sidNoisePitchIndex)%3)):(i>=sidFxRoutingFirst)?i:i>=sidEventPanFirst?sidEventPanFirst+(i-sidEventPanFirst)%sidEventPanPerChip:sidIsFilterEngine(i)?sidFilterEngineIndex:(i<sidSingleParameterCount||i>=sidDelaySendFirst)?i:sidChipBaseParameters[(i-sidSingleParameterCount)%sidChipParameterCount];}
inline constexpr bool sidIsMixParameter(size_t i){return i>=sidSingleParameterCount||(i>0&&(i<sidSongStepIndex||(i>=sidSpeedIndex&&i<=sidTempoIndex)||i==sidFilterInputGainIndex||i==sidFilterOutputGainIndex));}
inline constexpr bool sidIsSongSetting(size_t i){return i<sidPlayerParameters.size()&&(sidIsMixParameter(i)||i==sidSeekSecondsIndex);}
inline constexpr float sidAuditionValue(size_t i,float working,bool original) noexcept {return original&&sidIsMixParameter(i)?sidPlayerParameters[i].initial:working;}
// Grid and host agree: Off, Pause, Play. Existing normalized host values are unchanged.
inline constexpr double sidTransportGridValue(double v){return v<.25?0.:v<.75?.5:1.;}
inline constexpr int sidSeekStepMs(int seconds){return std::clamp(seconds,1,60)*1000;}
inline constexpr double sidSeekWarmupSeconds=0.04; // normal DSP just before the target
inline constexpr bool sidIsLegacySeekSpeed(size_t i){return i==sidSeekSpeedIndex;}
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
