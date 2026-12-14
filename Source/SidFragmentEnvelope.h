#pragma once
#include "SidAmpEnvelope.h"
#include <array>
namespace biscot {
// Fragment-only audio overrides. Raw SID registers and envelope readback remain intact.
struct SidFragmentEnvelopeConfig {
 float mode=0,attack=.005f,hold=0,decay=.1f,sustain=100,release=.1f;
 bool operator==(const SidFragmentEnvelopeConfig&)const noexcept=default;
};
struct SidFragmentVoiceConfig {
 SidFragmentEnvelopeConfig env{};
 float ring=0,sync=0; // 0 Original, 1 Off, 2 On
 bool operator==(const SidFragmentVoiceConfig&)const noexcept=default;
};
struct SidFragmentEnvelopeBank {
 std::array<SidFragmentVoiceConfig,3> voice{};
 SidFragmentEnvelopeConfig filter{};
 float filterDepth=0;
 bool operator==(const SidFragmentEnvelopeBank&)const noexcept=default;
 bool used()const noexcept {if(filter.mode!=0&&filterDepth!=0)return true;for(const auto& v:voice)if(v.env.mode!=0||v.ring!=0||v.sync!=0)return true;return false;}
};
struct SidFragmentEnvelopeState {
 SidAmpEnvelope env{};
 bool gate=false;
 void setGate(bool next,const SidFragmentEnvelopeConfig& cfg,double rate) noexcept {
  if(next==gate)return;gate=next;if(next)env.noteOn(true);else env.noteOff(cfg.release,rate);
 }
 void reset(bool initial,const SidFragmentEnvelopeConfig& cfg,double rate)noexcept {env={};gate=false;setGate(initial,cfg,rate);}
 float tick(const SidFragmentEnvelopeConfig& cfg,double rate) noexcept {return env.tick(cfg.attack,cfg.hold,cfg.decay,cfg.sustain*.01f,cfg.release,rate);}
};
inline unsigned fragmentAudioControl(unsigned raw,const SidFragmentVoiceConfig& v)noexcept {
 // Preserve TEST-held DAC and waveform-free digital sequences.
 if((raw&8)||!(raw&0xf0))return raw;
 if(v.ring!=0)raw=(raw&~4u)|(v.ring==2?4u:0u);
 if(v.sync!=0)raw=(raw&~2u)|(v.sync==2?2u:0u);
 return raw;
}
}
