#pragma once
#include <array>
#include <algorithm>
#include <string_view>
namespace biscot {
// IDs appended after the established synth and tracker parameters.
struct SidPlayerParameter { const char* id; const char* name; int page; float min,max,step,initial; };
inline constexpr std::array<SidPlayerParameter,47> sidPlayerParameters{{
 SidPlayerParameter{"sidTrigger","SID Trigger",1,0,1,1,0},
 SidPlayerParameter{"sidV1Gain","Voice 1 Volume",2,0,200,1,100}, {"sidV1Mute","Voice 1 Mute",2,0,1,1,0}, {"sidV1Solo","Voice 1 Solo",2,0,1,1,0}, {"sidV1Pan","Voice 1 Pan",2,-100,100,1,0}, {"sidV1Oct","Voice 1 Octave",2,-3,3,1,0}, {"sidV1Pitch","Voice 1 Transpose",2,-12,12,1,0}, {"sidV1Fine","Voice 1 Fine Tune",2,-100,100,1,0}, {"sidV1Wave","Voice 1 Waveform",2,0,15,1,0}, {"sidV1PW","Voice 1 Pulse Width Offset",2,-100,100,1,0},
 SidPlayerParameter{"sidV2Gain","Voice 2 Volume",3,0,200,1,100}, {"sidV2Mute","Voice 2 Mute",3,0,1,1,0}, {"sidV2Solo","Voice 2 Solo",3,0,1,1,0}, {"sidV2Pan","Voice 2 Pan",3,-100,100,1,0}, {"sidV2Oct","Voice 2 Octave",3,-3,3,1,0}, {"sidV2Pitch","Voice 2 Transpose",3,-12,12,1,0}, {"sidV2Fine","Voice 2 Fine Tune",3,-100,100,1,0}, {"sidV2Wave","Voice 2 Waveform",3,0,15,1,0}, {"sidV2PW","Voice 2 Pulse Width Offset",3,-100,100,1,0},
 SidPlayerParameter{"sidV3Gain","Voice 3 Volume",4,0,200,1,100}, {"sidV3Mute","Voice 3 Mute",4,0,1,1,0}, {"sidV3Solo","Voice 3 Solo",4,0,1,1,0}, {"sidV3Pan","Voice 3 Pan",4,-100,100,1,0}, {"sidV3Oct","Voice 3 Octave",4,-3,3,1,0}, {"sidV3Pitch","Voice 3 Transpose",4,-12,12,1,0}, {"sidV3Fine","Voice 3 Fine Tune",4,-100,100,1,0}, {"sidV3Wave","Voice 3 Waveform",4,0,15,1,0}, {"sidV3PW","Voice 3 Pulse Width Offset",4,-100,100,1,0},
 SidPlayerParameter{"sidDigiGain","Digi Volume",5,0,400,1,100}, {"sidDigiMute","Digi Mute",5,0,1,1,0}, {"sidDigiSolo","Digi Solo",5,0,1,1,0}, {"sidDigiPan","Digi Pan",5,-100,100,1,0}, {"sidDigiBoost","8580 Digi Boost",5,0,1,1,1},
 SidPlayerParameter{"sidCutoff","SID Cutoff Offset",6,-100,100,1,0}, {"sidResonance","SID Resonance Offset",6,-100,100,1,0}, {"sidFilterMode","SID Filter Mode",6,0,8,1,0}, {"sidFilterRoute","SID Filter Routing",6,0,8,1,0}, {"sidModel","SID Model",6,0,2,1,0}, {"sidBypass","SID Filter Bypass",6,0,1,1,0},
 SidPlayerParameter{"sidDelayTime","SID Delay Time (ms)",7,10,2000,1,350}, {"sidDelayFeedback","SID Delay Feedback",7,0,95,1,30}, {"sidDelayMix","SID Delay Mix",7,0,100,1,0}, {"sidDelaySync","SID Delay Sync",7,0,1,1,0}, {"sidDelayDivision","SID Delay Division",7,0,5,1,2}, {"sidDelayPingPong","SID Delay Ping Pong",7,0,1,1,0},
 SidPlayerParameter{"sidMaster","SID Master Volume",8,0,200,1,100}, {"sidWidth","SID Stereo Width",8,0,200,1,100}
}};
inline constexpr const char* sidPlayerChoices(const SidPlayerParameter& d) noexcept {
 const std::string_view id=d.id;
 if(d.min==0&&d.max==1)return "Off|On";
 if(id.ends_with("Wave"))return "Original SID|Triangle|Saw|Triangle + Saw|Pulse|Triangle + Pulse|Saw + Pulse|Triangle + Saw + Pulse|Noise|Noise + Triangle|Noise + Saw|Noise + Triangle + Saw|Noise + Pulse|Noise + Triangle + Pulse|Noise + Saw + Pulse|All";
 if(id=="sidModel")return "Original SID|6581|8580";
 if(id=="sidFilterMode")return "Original SID|None|Low Pass|Band Pass|Low + Band|High Pass|Low + High|Band + High|Low + Band + High";
 if(id=="sidFilterRoute")return "Original SID|None|Voice 1|Voice 2|Voices 1 + 2|Voice 3|Voices 1 + 3|Voices 2 + 3|All voices";
 if(id=="sidDelayDivision")return "1/1|1/2|1/4|1/8|1/16|1/32";
 return nullptr;
}
inline constexpr int sidTriggerIndex=0;
inline constexpr int sidVoiceIndex(unsigned i){return 1+int(i)*9;}
}
