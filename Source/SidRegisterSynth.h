// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidWaveVolume.h"
#include "SidChipCapacity.h"
#include "SidWaveCore.h"
#include "SidFragmentEnvelope.h"
#include "SidLiveFilterCore.h"
#include "SidResidFilter.h"
#include <bit>
#include "SidOutputStage.h"
#include "SidEventPan.h"
#include "SidPlayerShape.h"
#include "SidPlayerControlMemo.h"
#include <array>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include <memory>
namespace biscot {
// Register-driven mode: SID digital timing, Biscot1's own audio DSP.
// Independent from MIDI, AHDSR, LFO, tracker and the preset parameter tree.
struct SidRegisterEnvelope {
 static constexpr std::array<unsigned,16> periods{9,32,63,95,149,220,267,313,392,977,1954,3126,3907,11720,19532,31251};
 unsigned rateCounter=0, exponentialCounter=0, divider=1, level=0;
 enum State { attack, decay, release } state=release;
 bool gate=false;
 void setGate(bool g) noexcept {if(g!=gate){gate=g;state=g?attack:release;}}
 void tick(unsigned ad,unsigned sr) noexcept {
  const unsigned index=state==attack?ad>>4:state==decay?ad&15:sr&15;
  // Comparator, not >=: changing to a shorter rate can miss the match.
  if(++rateCounter==32768)rateCounter=1;
  if(rateCounter!=periods[index])return;
  rateCounter=0;
  if(state==attack){exponentialCounter=0;if(level<255)++level;if(level==255)state=decay;}
  else {
   if(++exponentialCounter<divider)return;
   exponentialCounter=0;
   if(level && (state==release || level!=((sr>>4)*17)))--level;
  }
  switch(level){case 255:divider=1;break;case 93:divider=2;break;case 54:divider=4;break;case 26:divider=8;break;case 14:divider=16;break;case 6:divider=30;break;case 0:divider=1;break;default:break;}
 }
 void advance(unsigned cycles,unsigned ad,unsigned sr) noexcept {
  while(cycles){
   const unsigned target=periods[state==attack?ad>>4:state==decay?ad&15:sr&15];
   const unsigned distance=target>rateCounter?target-rateCounter:32767u-rateCounter+target;
   if(cycles<distance){rateCounter+=cycles;if(rateCounter>32767u)rateCounter-=32767u;return;}
   cycles-=distance;rateCounter=target-1;tick(ad,sr);
  }
 }
};
// Seven stereo pairs. In legacy diagnostic mode: Mix, Op1, Op2, Op3, Filter, Digi.
// In routed mode: seven exclusive destination buses.
using SidBusRouting = std::array<unsigned,5>; // dry Op1..3, shared Filter, Digi
inline constexpr unsigned sidFxTapFirst=16, sidAudioFrameChannels=sidFxTapFirst+sidRegisterFxTapChannels;
using SidAudioFrame = std::array<double,sidAudioFrameChannels>;
class SidRegisterSynth {
 friend struct SidPlayerOscillatorTestAccess;
 // Pure render caches; the digital clock and all saved states remain unchanged.
 struct AudioIncrement {std::uint64_t scaled=UINT64_MAX;double speed=0.,value=0.;};
 mutable std::array<AudioIncrement,3> audioIncrements{};
 mutable std::array<SidResidPulseTables::LiveCache,3> audioPulseCorrection{};
 struct Voice {std::uint32_t phase=0,noise=0x7ffff8,rawPhase=0,rawNoise=0x7ffff8,phaseFraction=0;SidRegisterEnvelope env;unsigned digiStage=0,digiAge=0;bool digiHeld=false;double digiSample=0.;};
 std::array<Voice,3> voice{};
 SidFragmentEnvelopeBank fragmentEnvelope{};
 std::array<SidFragmentEnvelopeState,3> fragmentVoiceEnv{};
 SidFragmentEnvelopeState fragmentFilterEnv{};
 bool fragmentEnvelopeActive=false;
 unsigned audioControl(unsigned i)const noexcept {return fragmentEnvelopeActive?fragmentAudioControl(control(i),fragmentEnvelope.voice[i]):control(i);}
 bool anyRawGate()const noexcept {return voice[0].env.gate||voice[1].env.gate||voice[2].env.gate;}
 void resetFragmentEnvelope()noexcept {if(!fragmentEnvelopeActive)return;for(unsigned i=0;i<3;++i)fragmentVoiceEnv[i].reset(voice[i].env.gate,fragmentEnvelope.voice[i].env,sampleRate);fragmentFilterEnv.reset(anyRawGate(),fragmentEnvelope.filter,sampleRate);}
 double fragmentAmplitude(unsigned i)noexcept {
  const double original=voice[i].env.level/255.;const auto& cfg=fragmentEnvelope.voice[i].env;
  if(!fragmentEnvelopeActive||cfg.mode==0)return original;
  const double e=fragmentVoiceEnv[i].tick(cfg,sampleRate);
  if(voice[i].digiHeld||(control(i)&8)||!(control(i)&0xf0))return original;
  return cfg.mode==1?original*e:e;
 }
 double fragmentCutoff()noexcept {return fragmentEnvelopeActive&&fragmentEnvelope.filter.mode!=0&&fragmentEnvelope.filterDepth!=0?fragmentFilterEnv.tick(fragmentEnvelope.filter,sampleRate)*fragmentEnvelope.filterDepth*.01*2047.:0.;}

 struct NoiseClock {std::uint64_t phase=0;std::uint32_t sid=0x7ffff8,clean=1234567;};
 std::array<NoiseClock,3> noiseClocks{};
 std::array<std::uint64_t,3> noiseIncrements{};
 std::array<SidNoiseSynthesis,3> noiseSynthesis{};
 std::array<SidWaveVolumeGains,3> waveVolumes{unityWaveVolumeGains,unityWaveVolumeGains,unityWaveVolumeGains};
 bool legacyNoiseFusion=true;
 std::array<bool,3> noiseFixed{};
 std::array<double,3> noiseKeyRatio{{1.,1.,1.}},fragmentFixedHz{};
 bool noiseIndependent(unsigned i) const noexcept{return noiseFixed[i]||noisePitchRatio[i]!=1.||noiseKeyRatio[i]!=1.||fragmentFixedHz[i]>0.;}
 double shapedNoise(unsigned i,double noise) const noexcept {const auto& n=noiseClocks[i];return noiseSynthesis[i].transform(noise,(!noiseIndependent(i)?voice[i].noise:n.sid)^n.clean,double(n.phase&((UINT64_C(1)<<36)-1))/double(UINT64_C(1)<<36));}
 double noiseCharacter=1.;std::array<double,3> noisePitchRatio{{1.,1.,1.}};
 std::array<SidExactMemo<double,1>,3> noiseRatioMemo{};
 void advanceNoise(unsigned i,unsigned cycles)noexcept{
  auto& n=noiseClocks[i];constexpr std::uint64_t mask=(UINT64_C(1)<<40)-1;
  const auto start=n.phase,end=start+noiseIncrements[i]*cycles;
  auto cleanEdges=(end>>38)-(start>>38);
  while(cleanEdges--)n.clean=std::uint32_t((std::uint64_t(n.clean)*1103515245ULL+12345ULL)%2147483647ULL);
  if(noiseIndependent(i)){constexpr auto half=UINT64_C(1)<<35;auto edges=((end+half)>>36)-((start+half)>>36);while(edges--)n.sid=((n.sid<<1)|(((n.sid>>22)^(n.sid>>17))&1))&0x7fffff;}
  n.phase=end&mask;
 }

 struct PanEvent {std::uint64_t start=0,heldAge=0;float direction=1.f;unsigned gatePitch=0,heldPitch=0;};
 struct PanSettings {float amount=0,curve=0,envAmount=0,envCurve=0;};
 std::array<PanEvent,3> panEvents{};
 std::array<PanSettings,3> panSettings{};
 struct VoiceShape {double depth=1.,panScale=0.;unsigned panMode=0;SidWaveReplacementMap replace{};bool remap=false;std::array<unsigned,16> waveMap{};};
 std::array<VoiceShape,3> shape{};
 double cutoffDepth=1.;
 mutable std::array<unsigned,3> panPitchMemo{{UINT32_MAX,UINT32_MAX,UINT32_MAX}};
 mutable std::array<double,3> panPitchValue{};
 unsigned audioWaveMask(unsigned i)const noexcept {const unsigned original=control(i)>>4;if(mixer[i].wave)return mixer[i].wave;return shape[i].remap&&(control(i)&0xf9u)!=0x49u?shape[i].waveMap[original]:original;}
 double audioPulseWidth(unsigned i)const noexcept {return std::clamp(sidScaleRegister(pulse(i)/4096.,.5,shape[i].depth)+mixer[i].pw,0.,1.);}
 double pitchPan(unsigned i)const noexcept {
  const auto& sh=shape[i];if(sh.panScale==0.)return 0.;
  const unsigned f=sh.panMode==0?panEvents[i].gatePitch:sh.panMode==1?frequency(i):panEvents[i].heldPitch;
  if(panPitchMemo[i]!=f){panPitchMemo[i]=f;panPitchValue[i]=sidPitchPan(f,clockHz);}
  return sh.panScale*panPitchValue[i];
 }
 std::uint64_t panClock=0;
 float nextPanDirection=1.f;
 std::uint64_t panAge(unsigned i)const noexcept {return voice[i].env.gate?panClock-panEvents[i].start:panEvents[i].heldAge;}
 double voicePan(unsigned i)const noexcept {
  const auto& p=panSettings[i];if(p.amount==0.f&&p.envAmount==0.f)return shape[i].panScale==0.?mixer[i].pan:std::clamp(mixer[i].pan+pitchPan(i),-1.,1.);
  SidEventPan event;event.direction=panEvents[i].direction;
  if(p.amount!=0.f&&p.curve>0.f){const double f=p.curve*.01;const double speed=.1+19.9*f*f;const double cycles=double(panAge(i));event.phase=std::fmod(cycles*speed/clockHz,1.);}
  return std::clamp((shape[i].panScale==0.?mixer[i].pan:mixer[i].pan+pitchPan(i))+event.tick(p.amount,p.curve,p.envAmount,p.envCurve,float(voice[i].env.level)/255.f,false,sampleRate),-1.,1.);
 }
 std::array<std::uint64_t,3> scaledFrequency{};
 std::array<std::uint8_t,32> regs{};
 static const SidWaveCore& waveCore(){static const auto w=[](){auto q=std::make_unique<SidWaveCore>();q->prepare();return q;}();return *w;}
 std::array<SidLiveFilterCore,2> filters;
 SidLiveFilterCore::CoefficientCache playerFilterCoefficients{};
 std::array<SidResidFilter,2> residFilters;
 unsigned filterEngine=0;
 std::array<SidOutputStage,2> outputs;
 std::array<SidOutputStage,12> stemOutputs;
 SidBusRouting busRouting{};
 bool exclusiveRouting=false;
 SidOutputStage& busStage(unsigned bus,unsigned ch) noexcept {return bus==0?outputs[ch]:stemOutputs[(bus-1)*2+ch];}
 double digiSum=0.; unsigned digiCycles=0;
 struct MixVoice {double gain=1.,pan=0.,ratio=1.,pw=0.;bool mute=false;unsigned wave=0;};
 std::array<MixVoice,4> mixer{};
 double cutoffOffset=0.,resonanceOffset=0.;unsigned filterMode=0,filterRoute=0,modelOverride=0;
 bool filterBypass=false,digiBoost=true;
 double filterInputGain=1.,filterOutputGain=1.;
 SidExactMemo<double,1> filterInputMemo{},filterOutputMemo{};
 std::array<double,3> filterGains{1.,1.5,1.25};
 double clockHz=985248.0, sampleRate=44100.0, samplePhase=0, playbackRate=1., tempoCompensation=1.;
 bool model6581=true, ready=false;
 std::uint8_t bus=0;
 unsigned busAge=0;
 unsigned frequency(unsigned i)const noexcept {auto b=7*i;return regs[b]|(unsigned(regs[b+1])<<8);}
 unsigned pulse(unsigned i)const noexcept {auto b=7*i;return regs[b+2]|((unsigned(regs[b+3])&15)<<8);}
 double effectiveFrequency(unsigned i)const noexcept {return double(scaledFrequency[i])/65536.;}
 void updateFrequency(unsigned i)noexcept{const double original=std::round(frequency(i)*mixer[i].ratio);const double base=fragmentFixedHz[i]>0.&&frequency(i)>0?std::round(fragmentFixedHz[i]*16777216./clockHz*mixer[i].ratio):original;scaledFrequency[i]=std::uint64_t(std::llround(std::clamp(base/tempoCompensation,0.,16777215.)*65536.));const double noiseBase=noiseFixed[i]?261.6255653005986*16777216.*65536./(clockHz*tempoCompensation):(fragmentFixedHz[i]>0.?std::clamp(original/tempoCompensation,0.,16777215.)*65536.:double(scaledFrequency[i]));noiseIncrements[i]=std::uint64_t(std::llround(std::min(noiseBase*noisePitchRatio[i]*(noiseFixed[i]?1.:noiseKeyRatio[i]),double((UINT64_C(1)<<35)-1))));}
 bool audioModel()const noexcept{return modelOverride==0?model6581:modelOverride==1;}
 unsigned control(unsigned i)const noexcept {return regs[7*i+4];}
 static unsigned noiseDac(std::uint32_t n) noexcept {
  constexpr unsigned taps[]{22,20,16,13,11,7,4,2};unsigned v=0;
  for(auto t:taps)v=(v<<1)|((n>>t)&1);
  return v;
 }
 static void advanceDigi(Voice& v,unsigned cycles)noexcept{
  if(v.digiStage||v.digiHeld){v.digiAge+=std::min(cycles,1024u);if(v.digiAge>1024){v.digiAge=0;v.digiStage=0;v.digiHeld=false;}}
 }
 template<bool Sync=true> void advanceCycle() noexcept {
  std::array<bool,3> rise{},rawRise{};
  for(unsigned i=0;i<3;++i){auto& v=voice[i];const auto c=control(i);advanceDigi(v,1);v.env.tick(regs[7*i+5],regs[7*i+6]);
   if(c&8){v.phase=v.rawPhase=v.phaseFraction=0;continue;}
   advanceNoise(i,1);auto old=v.phase;const auto increment=scaledFrequency[i]+v.phaseFraction;v.phaseFraction=std::uint32_t(increment&0xffff);v.phase=(v.phase+std::uint32_t(increment>>16))&0xffffff;
   if constexpr(Sync)rise[i]=!(old&0x800000)&&(v.phase&0x800000);
   if(!(old&0x080000)&&(v.phase&0x080000))v.noise=((v.noise<<1)|(((v.noise>>22)^(v.noise>>17))&1))&0x7fffff;
   const auto rawOld=v.rawPhase;v.rawPhase=(rawOld+frequency(i))&0xffffff;
   if constexpr(Sync)rawRise[i]=!(rawOld&0x800000)&&(v.rawPhase&0x800000);
   if(!(rawOld&0x080000)&&(v.rawPhase&0x080000))v.rawNoise=((v.rawNoise<<1)|(((v.rawNoise>>22)^(v.rawNoise>>17))&1))&0x7fffff;
  }
  if constexpr(Sync)for(unsigned i=0;i<3;++i){auto src=(i+2)%3;auto srcSrc=(src+2)%3;
   if((audioControl(i)&2)&&rise[src]&&!((audioControl(src)&2)&&rise[srcSrc]))voice[i].phase=voice[i].phaseFraction=0;
   if((control(i)&2)&&rawRise[src]&&!((control(src)&2)&&rawRise[srcSrc]))voice[i].rawPhase=0;
  }
  if(busAge<1000000)++busAge;
 }
 // Exact oscillator/noise/envelope jumps between register writes. For hard
 // sync, stop at each MSB rising edge, then apply the same simultaneous
 // reset/suppression rules as advanceCycle. No approximation of SID state.
 template<bool FastClock=true> void advanceSilent(unsigned cycles) noexcept {
  if(cycles<8){
   if constexpr(FastClock){
    if(((regs[4]|regs[11]|regs[18])&2)==0&&(!fragmentEnvelopeActive||((audioControl(0)|audioControl(1)|audioControl(2))&2)==0)){for(unsigned c=0;c<cycles;++c)advanceCycle<false>();return;}
   }
   for(unsigned c=0;c<cycles;++c)advanceCycle();return;
  }
  constexpr std::uint64_t half=std::uint64_t(1)<<35,period=half*2;
  constexpr std::uint64_t syncHalf=std::uint64_t(1)<<39,syncPeriod=syncHalf*2;
  bool sync=false;
  for(unsigned i=0;i<3;++i){sync|=(control(i)&2)!=0||(fragmentEnvelopeActive&&(audioControl(i)&2)!=0);if(scaledFrequency[i]>=half){for(unsigned c=0;c<cycles;++c)advanceCycle();return;}}
  const auto advancePhase=[&](std::uint32_t& phase,std::uint32_t& noise,std::uint32_t& fraction,std::uint64_t increment,unsigned count){
   const auto start=(std::uint64_t(phase)<<16)|fraction;
   const auto end=start+increment*count;
   auto edges=(end+half)/period-(start+half)/period;
   while(edges--)noise=((noise<<1)|(((noise>>22)^(noise>>17))&1))&0x7fffff;
   phase=std::uint32_t(end>>16)&0xffffff;fraction=std::uint32_t(end&65535);
  };
  // The common case needs no event calculations or division for sync.
  if(!sync){
   for(unsigned i=0;i<3;++i){auto& v=voice[i];
    if(v.digiStage||v.digiHeld){if(cycles>1024u-v.digiAge){v.digiAge=0;v.digiStage=0;v.digiHeld=false;}else v.digiAge+=cycles;}
    v.env.advance(cycles,regs[7*i+5],regs[7*i+6]);
    if(control(i)&8){v.phase=v.rawPhase=v.phaseFraction=0;continue;}
    advanceNoise(i,cycles);advancePhase(v.phase,v.noise,v.phaseFraction,scaledFrequency[i],cycles);
    std::uint32_t rawFraction=0;advancePhase(v.rawPhase,v.rawNoise,rawFraction,std::uint64_t(frequency(i))<<16,cycles);
   }
   busAge+=std::min(cycles,1000000u-busAge);return;
  }
  if(cycles<32){for(unsigned c=0;c<cycles;++c)advanceCycle();return;}
  const auto untilRise=[&](std::uint64_t phase,std::uint64_t increment,unsigned bound){
   if(!increment)return bound;
   const auto distance=phase<syncHalf?syncHalf-phase:syncPeriod+syncHalf-phase;
   return unsigned(std::min<std::uint64_t>(bound,(distance+increment-1)/increment));
  };
  const auto isRise=[&](std::uint64_t phase,std::uint64_t increment,unsigned count){
   if(!increment)return false;
   const auto last=phase+increment*(count-1);
   return !(last&syncHalf)&&((last+increment)&syncHalf)!=0;
  };
  while(cycles){
   unsigned count=cycles;
   for(unsigned i=0;i<3;++i){if(control(i)&8)continue;const auto& v=voice[i];
    count=untilRise((std::uint64_t(v.phase)<<16)|v.phaseFraction,scaledFrequency[i],count);
    count=untilRise(std::uint64_t(v.rawPhase)<<16,std::uint64_t(frequency(i))<<16,count);
   }
   std::array<bool,3> rise{},rawRise{};
   for(unsigned i=0;i<3;++i){auto& v=voice[i];
    // Same timeout as repeated advanceDigi(v,1), including long intervals.
    if(v.digiStage||v.digiHeld){if(count>1024u-v.digiAge){v.digiAge=0;v.digiStage=0;v.digiHeld=false;}else v.digiAge+=count;}
    v.env.advance(count,regs[7*i+5],regs[7*i+6]);
    if(control(i)&8){v.phase=v.rawPhase=v.phaseFraction=0;continue;}
    const auto rawIncrement=std::uint64_t(frequency(i))<<16;
    {rise[i]=isRise((std::uint64_t(v.phase)<<16)|v.phaseFraction,scaledFrequency[i],count);rawRise[i]=isRise(std::uint64_t(v.rawPhase)<<16,rawIncrement,count);}
    advanceNoise(i,count);advancePhase(v.phase,v.noise,v.phaseFraction,scaledFrequency[i],count);
    std::uint32_t rawFraction=0;advancePhase(v.rawPhase,v.rawNoise,rawFraction,rawIncrement,count);
   }
   for(unsigned i=0;i<3;++i){const auto src=(i+2)%3,srcSrc=(src+2)%3;
    if((audioControl(i)&2)&&rise[src]&&!((audioControl(src)&2)&&rise[srcSrc]))voice[i].phase=voice[i].phaseFraction=0;
    if((control(i)&2)&&rawRise[src]&&!((control(src)&2)&&rawRise[srcSrc]))voice[i].rawPhase=0;
   }
   busAge+=std::min(count,1000000u-busAge);cycles-=count;
  }
 }
 double oscillatorReference(unsigned i,bool original=false)const noexcept {
  const auto& v=voice[i];const auto c=original?control(i):audioControl(i);const unsigned mask=original?c>>4:audioWaveMask(i);
  if(mask==16)return 0.; // explicit waveform replacement: None
  // THCM toggles triangle for a few CPU cycles, then holds the DAC with no waveform.
  if(v.digiHeld&&((original&&!mask)||(!original&&!mixer[i].wave)))return v.digiSample;
  if(!mask)return 0;
  const double phase=(original?v.rawPhase:v.phase)/16777216., inc=(original?frequency(i):effectiveFrequency(i))*clockHz/(16777216.*sampleRate)*(original?1.:playbackRate);
  const auto src=(i+2)%3;const double srcPhase=(original?voice[src].rawPhase:voice[src].phase)/16777216.;
  const double srcInc=(original?frequency(src):effectiveFrequency(src))*clockHz/(16777216.*sampleRate)*(original?1.:playbackRate);
  const double sidNoise=noiseDac(original?v.rawNoise:!noiseIndependent(i)?v.noise:noiseClocks[i].sid)/127.5-1.;
  const double noise=original?sidNoise:noiseCharacter*sidNoise+(1.-noiseCharacter)*(double(noiseClocks[i].clean)/1073741823.5-1.);const double width=original?pulse(i)/4096.:audioPulseWidth(i);
  constexpr int map[]{-1,0,1,4,2,5,6,7};
  if(mask==8)return original||legacyNoiseFusion?noise:shapedNoise(i,noise)*noiseSynthesis[i].gain();
  // CPU-visible reads retain the historic hardware approximation.
  const unsigned tonal=mask&7;
  double value=0;
  if(tonal==4&&(c&8))value=1.;
  else if(tonal==4&&(width==0))value=1.;
  else if(tonal==4)value=-waveCore().render(2,phase,inc,width,noise,original?model6581:audioModel());
  else if(tonal)value=waveCore().render(map[tonal],phase,inc,(c&8)&&(tonal&4)?0.:width,noise,original?model6581:audioModel(),(c&4)!=0&&(original||tonal!=6),(c&2)!=0,srcPhase,srcInc,!original&&(tonal&4)!=0);
  if(!original&&(mask&8))value=legacyNoiseFusion?SidWaveCore::combineNoise(map[tonal],value,noise,width):noiseSynthesis[i].fuse(value,shapedNoise(i,noise));
  else if(mask&8)value=SidWaveCore::and2(std::clamp(value,-1.,1.),noise);
  return original?value:value*waveVolumes[i][tonal];
 }
 // The original arithmetic is retained for CPU-visible reads and regression.
 double audioIncrement(unsigned i) const noexcept {
  auto& cache=audioIncrements[i];
  if(cache.scaled!=scaledFrequency[i]||cache.speed!=playbackRate){
   cache.value=effectiveFrequency(i)*clockHz/(16777216.*sampleRate)*playbackRate;
   cache.scaled=scaledFrequency[i];cache.speed=playbackRate;
  }
  return cache.value;
 }
 double oscillator(unsigned i,bool original=false)const noexcept {
  if(original)return oscillatorReference(i,true);
  const auto& v=voice[i];const auto c=audioControl(i);const unsigned mask=audioWaveMask(i);
  if(mask==16)return 0.;
  if(v.digiHeld&&!mixer[i].wave)return v.digiSample;
  if(!mask)return 0;
  double noise=0.;
  if(mask&8){
   const double sidNoise=noiseDac(!noiseIndependent(i)?v.noise:noiseClocks[i].sid)/127.5-1.;
   noise=noiseCharacter*sidNoise+(1.-noiseCharacter)*(double(noiseClocks[i].clean)/1073741823.5-1.);
   if(mask==8)return legacyNoiseFusion?noise:shapedNoise(i,noise)*noiseSynthesis[i].gain();
  }
  constexpr int map[]{-1,0,1,4,2,5,6,7};
  const unsigned tonal=mask&7;
  const double width=(tonal&4)?audioPulseWidth(i):0.;
  double value=0.;
  if(tonal==4&&((c&8)||width==0.))value=1.;
  else if(tonal){
   const double phase=v.phase/16777216.,inc=audioIncrement(i);
   const auto& waves=waveCore();const bool model=audioModel();
   const bool ring=(c&4)!=0&&tonal!=6,sync=(c&2)!=0;
   if(tonal==4)value=-waves.render1x(2,phase,inc,width,noise,model,audioPulseCorrection[i]);
   else if(!ring&&!sync)value=waves.render1x(map[tonal],phase,inc,(c&8)&&(tonal&4)?0.:width,noise,model,audioPulseCorrection[i]);
   else{
    const auto src=(i+2)%3;
    // Only the triangle Ring path consumes the source increment; the
    // combined pulse table needs the phase for its half-period flip.
    const bool ringTriangle=ring&&(tonal==1||tonal==3);
    const bool ringPulse=ring&&tonal==5;
    const double srcPhase=(ringTriangle||ringPulse)?voice[src].phase/16777216.:0.;
    const double srcInc=ringTriangle?audioIncrement(src):0.;
    value=waves.render(map[tonal],phase,inc,(c&8)&&(tonal&4)?0.:width,noise,model,ring,sync,srcPhase,srcInc,(tonal&4)!=0);
   }
  }
  if(mask&8)value=legacyNoiseFusion?SidWaveCore::combineNoise(map[tonal],value,noise,width):noiseSynthesis[i].fuse(value,shapedNoise(i,noise));
  return value*waveVolumes[i][tonal];
 }
 template<bool SharedFilter=true,bool FastRouting=true,bool FastFilter=true> SidAudioFrame synthesize() noexcept {
  const bool model=audioModel();
  const unsigned routing=filterRoute?filterRoute-1:regs[23]&7;
  const unsigned originalMode=regs[24]>>4,mode=filterMode?filterMode-1:originalMode&7;
  const double cutoff=std::clamp(sidScaleRegister(double((regs[21]&7)|(unsigned(regs[22])<<3)),1023.5,cutoffDepth)+cutoffOffset*2047.+fragmentCutoff(),0.,2047.);
  const double resonance=double(regs[23]>>4);
  std::array<double,2> dry{},wet{},send{};SidAudioFrame result{},routedFrame{};
  for(unsigned i=0;i<3;++i){const auto& m=mixer[i];const double amplitude=fragmentEnvelopeActive?fragmentAmplitude(i):voice[i].env.level/255.;const double x=m.mute?0.:oscillator(i)*amplitude*m.gain;
   const double pan=voicePan(i);
   for(unsigned c=0;c<2;++c){const double p=c==0?1.-std::max(0.,pan):1.+std::min(0.,pan);
    if(!filterBypass&&(routing&(1u<<i))){wet[c]+=x*p;send[c]+=x*p*delaySends[i];result[sidFxTapFirst+2*i+c]=x*p;}else if(i!=2||!(originalMode&8)||(routing&4)){dry[c]+=x*p;result[2+2*i+c]=x*p;send[c]+=x*p*delaySends[i];result[sidFxTapFirst+2*i+c]=x*p;}
   }
  }
  const double lastVolume=(regs[24]&15)/15.;
  // Pollytracker-style 4-bit PCM uses TEST-held pulse outputs as a DC bias.
  // These constant voices must see the cycle-averaged D418 value as well as
  // the volume DAC; sampling the final nibble alone introduces extra aliasing.
  bool heldPulse=false;for(unsigned i=0;i<3;++i)heldPulse|=(control(i)&0xf9u)==0x49u;
  const double volume=heldPulse&&digiCycles?std::clamp(1.+digiSum/digiCycles,0.,1.):lastVolume;
  // Average the volume DAC over all C64 cycles in this host sample, not just its last write.
  const auto& d=mixer[3];const double dac=digiCycles?digiSum/digiCycles:volume-1.;
  digiSum=0.;digiCycles=0;
  const double digi=d.mute?0.:dac*(model||digiBoost?.08:.005)*d.gain;
  const auto routed=filterBypass?0u:unsigned(std::popcount(routing&7u));
  const auto filter=[&](unsigned c){
   if(sidUsesResidFilter(filterEngine))return residFilters[c].process(wet[c]*filterInputGain,cutoff,resonance,sampleRate,clockHz,model,filterEngine,routed,mode&1,mode&2,mode&4,filterGains[0],filterGains[1],filterGains[2],resonanceOffset,FastFilter)*filterOutputGain;
   if constexpr(FastFilter)return filters[c].process(wet[c]*filterInputGain,cutoff,resonance,sampleRate,model,mode&1,mode&2,mode&4,filterGains[0],filterGains[1],filterGains[2],resonanceOffset,filterEngine==sidBiscotWarm8580,&playerFilterCoefficients)*filterOutputGain;
   else return static_cast<SidFilterCore&>(filters[c]).process(wet[c]*filterInputGain,cutoff,resonance,sampleRate,model,mode&1,mode&2,mode&4,filterGains[0],filterGains[1],filterGains[2],resonanceOffset,filterEngine==sidBiscotWarm8580)*filterOutputGain;
  };
  bool identical=false;
  if constexpr(SharedFilter){if(wet[0]==wet[1]){
   if(sidUsesResidFilter(filterEngine))identical=residFilters[0].sameState(residFilters[1]);
   else identical=filters[0].lp==filters[1].lp&&filters[0].bp==filters[1].bp&&filters[0].hp==filters[1].hp&&filters[0].body==filters[1].body;
  }}
  const double leftFiltered=filter(0);
  double rightFiltered;
  if(identical){ // Keep BOTH channel histories exact for future pan and snapshots.
   if(sidUsesResidFilter(filterEngine))residFilters[1].copyStateFrom(residFilters[0]);else filters[1]=filters[0];
   rightFiltered=leftFiltered;
  }else rightFiltered=filter(1);
  for(unsigned c=0;c<2;++c){
   const double filtered=c?rightFiltered:leftFiltered;
   const double p=c==0?1.-std::max(0.,d.pan):1.+std::min(0.,d.pan);
   result[14+c]=routedFrame[14+c]=send[c]*volume/3.+digi*p*delaySends[3];
   for(unsigned i=0;i<3;++i){auto& tap=result[sidFxTapFirst+2*i+c];tap*=volume/3.;routedFrame[sidFxTapFirst+2*i+c]=tap;}
   result[sidFxTapFirst+6+c]=routedFrame[sidFxTapFirst+6+c]=digi*p;
   result[sidFxTapFirst+8+c]=routedFrame[sidFxTapFirst+8+c]=((mode&7)?filtered:0.)*volume/3.;
   if(exclusiveRouting){
    if constexpr(FastRouting){if(mainOnlyRouting()){
     // Preserve the exact summation order of the routed mixer, including
     // the initial zero and the filter/digi assignment. Auxiliary states
     // remain untouched, just as for unassigned buses in the general path.
     double dryMain=0.;for(unsigned i=0;i<3;++i)dryMain+=result[2+2*i+c];
     double mix=(dryMain*(model?1.122018454:1.)+((mode&7)?filtered:0.))/3.;
     if(model)mix=.88*mix+.12*SidOutputStage::softclip(mix*1.006)/1.006;
     routedFrame[c]=outputs[c].process(mix*volume+digi*p,model);
     continue;
    }}
    // Sum BEFORE the shared destination amplifier, not after five independent
    // nonlinear amplifiers. With all sources on Main this is the old mix.
    std::array<double,7> dryBus{},filterBus{},digiBus{};
    std::array<bool,7> assigned{};
    for(unsigned i=0;i<3;++i){dryBus[busRouting[i]]+=result[2+2*i+c];assigned[busRouting[i]]=true;}
    filterBus[busRouting[3]]=(mode&7)?filtered:0.;assigned[busRouting[3]]=true;
    digiBus[busRouting[4]]=digi*p;assigned[busRouting[4]]=true;
    for(unsigned bus=0;bus<7;++bus){
     double mix=(dryBus[bus]*(model?1.122018454:1.)+filterBus[bus])/3.;
     if(model)mix=.88*mix+.12*SidOutputStage::softclip(mix*1.006)/1.006;
     // A destination with no assigned source must be truly silent, including DC history.
     routedFrame[2*bus+c]=assigned[bus]?busStage(bus,c).process(mix*volume+digiBus[bus],model):0.;
    }
    continue;
   }
   double mix=(dry[c]*(model?1.122018454:1.)+((mode&7)?filtered:0.))/3.;
   if(model)mix=.88*mix+.12*SidOutputStage::softclip(mix*1.006)/1.006;
   result[c]=outputs[c].process(mix*volume+digi*p,model);
   for(unsigned i=0;i<3;++i)result[2+2*i+c]=stemOutputs[2*i+c].process(result[2+2*i+c]*volume/3.,model);
   result[8+c]=stemOutputs[6+c].process(((mode&7)?filtered:0.)*volume/3.,model);
   result[10+c]=stemOutputs[8+c].process(digi*p,model);
  }
  return exclusiveRouting?routedFrame:result;
 }
public:
 // Portable, small state of the digital chip, independent of the C64 CPU.
 struct Snapshot {
  std::array<std::uint32_t,33> voices{};
  std::array<std::uint8_t,32> registers{};
  std::array<std::uint32_t,9> digiHold{};
  std::array<double,3> digiSample{};
  std::array<double,8> filter{};
  std::array<SidResidFilter::State,2> residFilter{};
  std::array<double,42> output{};
  double clock=985248.,rate=44100.,phase=0.,digi=0.;
  std::uint32_t digiCount=0;
  bool model=true;
  unsigned filterEngine=0;
  std::array<std::uint64_t,3> panAges{};
  std::array<float,3> panDirections{1.f,1.f,1.f};
  float nextPan=1.f;
  std::array<std::uint64_t,3> noisePhase{};
  std::array<std::uint32_t,3> shiftedNoise{},cleanNoise{};
  bool hasNoiseState=false;
  bool hasPanPitchState=false;std::array<unsigned,3> gatePitch{},heldPitch{};
 };
 // Native seek archive: exact digital state, including the SID open bus.
 // Unlike fragment snapshots this is private to the current in-memory machine.
 struct NativeSeekState {
  std::array<bool,3> fixedNoise{};
  std::array<Voice,3> voices{};std::array<NoiseClock,3> noise{};std::array<PanEvent,3> pan{};
  std::array<std::uint8_t,32> registers{};std::array<double,3> ratios{},noiseRatios{},keyRatios{{1.,1.,1.}},fixedHz{};
  std::uint64_t panTime=0;float nextPan=1.;std::uint8_t busValue=0;unsigned busTime=0;
  double phase=0.,digi=0.,tempo=1.;unsigned digiCount=0;bool model=true;
  std::array<SidFilterCore,2> filters{};std::array<SidResidFilter::State,2> resid{};
  std::array<SidOutputStage,2> output{};std::array<SidOutputStage,12> stems{};
  SidBusRouting routing{};unsigned engine=0;bool exclusive=false;
 };
 NativeSeekState nativeSeekState()const noexcept {
  NativeSeekState s;s.voices=voice;s.noise=noiseClocks;s.pan=panEvents;s.registers=regs;
  for(unsigned i=0;i<3;++i)s.ratios[i]=mixer[i].ratio;s.noiseRatios=noisePitchRatio;s.fixedNoise=noiseFixed;s.keyRatios=noiseKeyRatio;s.fixedHz=fragmentFixedHz;
  s.panTime=panClock;s.nextPan=nextPanDirection;s.busValue=bus;s.busTime=busAge;s.phase=samplePhase;s.digi=digiSum;s.digiCount=digiCycles;s.tempo=tempoCompensation;s.model=model6581;
  for(unsigned i=0;i<2;++i)s.filters[i]=static_cast<const SidFilterCore&>(filters[i]);for(unsigned i=0;i<2;++i)s.resid[i]=residFilters[i].snapshot();s.output=outputs;s.stems=stemOutputs;s.routing=busRouting;s.engine=filterEngine;s.exclusive=exclusiveRouting;return s;
 }
 void restoreNativeSeekState(const NativeSeekState& s)noexcept {
  voice=s.voices;noiseClocks=s.noise;panEvents=s.pan;regs=s.registers;noisePitchRatio=s.noiseRatios;noiseFixed=s.fixedNoise;noiseKeyRatio=s.keyRatios;fragmentFixedHz=s.fixedHz;
  panClock=s.panTime;nextPanDirection=s.nextPan;bus=s.busValue;busAge=s.busTime;samplePhase=s.phase;digiSum=s.digi;digiCycles=s.digiCount;tempoCompensation=s.tempo;model6581=s.model;
  for(unsigned i=0;i<3;++i){mixer[i].ratio=s.ratios[i];updateFrequency(i);}
  // Include power-on analogue history, which is not zero even in a
  // silent scanner. The live controls are reapplied before normal warm-up.
  for(unsigned i=0;i<2;++i)static_cast<SidFilterCore&>(filters[i])=s.filters[i];filterEngine=s.engine;for(unsigned i=0;i<2;++i)residFilters[i].restore(s.resid[i]);outputs=s.output;stemOutputs=s.stems;busRouting=s.routing;exclusiveRouting=s.exclusive;
 }
 Snapshot snapshot() const noexcept {
  Snapshot s; s.registers=regs;s.clock=clockHz;s.rate=sampleRate;s.phase=samplePhase;s.digi=digiSum;s.digiCount=digiCycles;s.model=model6581;s.filterEngine=filterEngine;
  for(unsigned i=0;i<3;++i){const auto& v=voice[i];const auto& e=v.env;auto* d=s.voices.data()+11*i;d[0]=v.phase;d[1]=v.noise;d[2]=v.rawPhase;d[3]=v.rawNoise;d[4]=v.phaseFraction;d[5]=e.rateCounter;d[6]=e.exponentialCounter;d[7]=e.divider;d[8]=e.level;d[9]=unsigned(e.state);d[10]=e.gate;s.digiHold[i*3]=v.digiStage;s.digiHold[i*3+1]=v.digiAge;s.digiHold[i*3+2]=v.digiHeld;s.digiSample[i]=v.digiSample;}
  for(unsigned i=0;i<3;++i){s.panAges[i]=panAge(i);s.panDirections[i]=panEvents[i].direction;}s.nextPan=nextPanDirection;
  s.hasPanPitchState=true;for(unsigned i=0;i<3;++i){s.gatePitch[i]=panEvents[i].gatePitch;s.heldPitch[i]=panEvents[i].heldPitch;}
  for(unsigned i=0;i<2;++i){const auto& f=filters[i];s.filter[4*i]=f.lp;s.filter[4*i+1]=f.bp;s.filter[4*i+2]=f.hp;s.filter[4*i+3]=f.body;}
  for(unsigned i=0;i<2;++i)s.residFilter[i]=residFilters[i].snapshot();
  for(unsigned i=0;i<14;++i){const auto& o=i<2?outputs[i]:stemOutputs[i-2];s.output[3*i]=o.lowpass;s.output[3*i+1]=o.previousLowpass;s.output[3*i+2]=o.previousHighpass;}
  s.hasNoiseState=true;for(unsigned i=0;i<3;++i){s.noisePhase[i]=noiseClocks[i].phase;s.shiftedNoise[i]=!noiseIndependent(i)?voice[i].noise:noiseClocks[i].sid;s.cleanNoise[i]=noiseClocks[i].clean;}
  return s;
 }
 void restoreSnapshot(const Snapshot& s) noexcept {
  regs=s.registers;model6581=s.model;samplePhase=std::clamp(s.phase,0.,std::nextafter(clockHz,0.));digiSum=s.digi;digiCycles=s.digiCount;
  for(unsigned i=0;i<3;++i){auto& v=voice[i];auto& e=v.env;const auto* d=s.voices.data()+11*i;v.phase=d[0]&0xffffff;v.noise=d[1]&0x7fffff;v.rawPhase=d[2]&0xffffff;v.rawNoise=d[3]&0x7fffff;v.phaseFraction=d[4]&65535;e.rateCounter=d[5]&32767;e.exponentialCounter=d[6];e.divider=std::clamp(d[7],1u,30u);e.level=std::min(d[8],255u);e.state=SidRegisterEnvelope::State(std::min(d[9],2u));e.gate=d[10]!=0;v.digiStage=std::min(s.digiHold[i*3],4u);v.digiAge=std::min(s.digiHold[i*3+1],1024u);v.digiHeld=s.digiHold[i*3+2]!=0;v.digiSample=std::clamp(s.digiSample[i],-1.,1.);updateFrequency(i);}
  for(unsigned i=0;i<3;++i){auto& n=noiseClocks[i];n.phase=s.hasNoiseState?s.noisePhase[i]&((UINT64_C(1)<<40)-1):((std::uint64_t(voice[i].phase)<<16)|voice[i].phaseFraction);n.sid=s.hasNoiseState?s.shiftedNoise[i]&0x7fffff:voice[i].noise;n.clean=s.hasNoiseState?s.cleanNoise[i]%2147483647u:1234567u;}
  panClock=*std::max_element(s.panAges.begin(),s.panAges.end());nextPanDirection=s.nextPan<0?-1.f:1.f;
  for(unsigned i=0;i<3;++i)panEvents[i]={panClock-s.panAges[i],s.panAges[i],s.panDirections[i]<0?-1.f:1.f,s.hasPanPitchState?s.gatePitch[i]:frequency(i),s.hasPanPitchState?s.heldPitch[i]:frequency(i)};
  // Do not reinterpret TPT state as Euler state (or vice versa) when
  // auditioning a saved fragment with a different filter engine.
  for(unsigned i=0;i<2;++i){auto& f=filters[i];if(s.filterEngine==filterEngine){f.lp=s.filter[4*i];f.bp=s.filter[4*i+1];f.hp=s.filter[4*i+2];f.body=s.filter[4*i+3];residFilters[i].restore(s.residFilter[i]);}else{f.reset();residFilters[i].reset();}}
  for(unsigned i=0;i<14;++i){auto& o=i<2?outputs[i]:stemOutputs[i-2];o.lowpass=s.output[3*i];o.previousLowpass=s.output[3*i+1];o.previousHighpass=s.output[3*i+2];}
 }
 void restoreSpliceSnapshot(const Snapshot& s) noexcept {
  const double phase=samplePhase;restoreSnapshot(s);samplePhase=phase;resetFragmentEnvelope();
 }
 unsigned cyclesUntilFrame()const noexcept {return std::max(1u,unsigned(std::ceil((clockHz-samplePhase)*playbackRate/sampleRate)));}
 bool mainOnlyRouting() const noexcept {return exclusiveRouting&&busRouting==SidBusRouting{};}
 bool setOutputRouting(SidBusRouting routes) noexcept {
  for(auto& route:routes)route=std::min(route,6u);
  if(exclusiveRouting&&routes==busRouting)return false;
  if(!exclusiveRouting){for(auto& o:outputs)o.reset();for(auto& o:stemOutputs)o.reset();}
  else for(unsigned i=0;i<routes.size();++i)if(routes[i]!=busRouting[i])for(unsigned c=0;c<2;++c){busStage(routes[i],c).reset();busStage(busRouting[i],c).reset();}
  busRouting=routes;exclusiveRouting=true;return true;
 }
 void prepare(double systemClock,double rate){clockHz=std::max(1.,systemClock);sampleRate=std::max(1.,rate);if(!ready){(void)waveCore();ready=true;}for(auto& f:residFilters)f.prepare();for(auto& o:outputs)o.prepare(sampleRate);for(auto& o:stemOutputs)o.prepare(sampleRate);reset(0);}
 void reset(std::uint8_t volume=0) noexcept {audioIncrements={};panPitchMemo.fill(UINT32_MAX);voice={};noiseClocks={};noiseIncrements={};panEvents={};panClock=0;nextPanDirection=1.f;regs={};scaledFrequency={};regs[24]=volume&15;for(auto& f:filters)f.reset();for(auto& f:residFilters)f.reset();for(auto& o:outputs)o.reset();for(auto& o:stemOutputs)o.reset();digiSum=0.;digiCycles=0;samplePhase=0;bus=0;busAge=0;resetFragmentEnvelope();}
 void setModel(bool m)noexcept{const bool before=audioModel();model6581=m;if(filterEngine==sidBiscotWarm8580&&before!=audioModel())for(auto& f:filters)f.reset();}
 template<bool Memo=true> void setVoice(unsigned i,double level,bool mute,double pan=0.,double ratio=1.,unsigned waveform=0,double pw=0.)noexcept{
  if(i<4){const double previousRatio=mixer[i].ratio;
   mixer[i]={std::clamp(level,0.,i==3?2000.:4.),std::clamp(pan,-1.,1.),std::clamp(ratio,.0625,16.),std::clamp(pw,-1.,1.),mute,std::min(waveform,15u)};
   // Register writes, tempo edits and both restore paths already update the
   // derived frequency. Reset clears the registers and derived increments.
   if(i<3&&(!Memo||previousRatio!=mixer[i].ratio))updateFrequency(i);
  }
 }
 template<bool Memo=true> void setNoise(double character,double p1,double p2,double p3)noexcept{
  noiseCharacter=std::clamp(character,0.,1.);const double pitches[]{p1,p2,p3};
  for(unsigned i=0;i<3;++i){const auto ratio=Memo?sidPlayerNoiseRatio(noiseRatioMemo[i],pitches[i]):std::exp2(std::clamp(pitches[i],-24.,24.)/12.);if(ratio==noisePitchRatio[i])continue;
   if(!noiseIndependent(i))noiseClocks[i].sid=voice[i].noise;
   noisePitchRatio[i]=ratio;updateFrequency(i);}
 }
 void setNoise(double character,double semitones)noexcept{setNoise(character,semitones,semitones,semitones);}
 void setNoiseKeyRatio(unsigned i,double ratio) noexcept {if(i>=3||noiseKeyRatio[i]==ratio)return;if(!noiseIndependent(i))noiseClocks[i].sid=voice[i].noise;noiseKeyRatio[i]=ratio;updateFrequency(i);}
 void setFragmentFixedHz(unsigned i,double hz)noexcept{if(i>=3||fragmentFixedHz[i]==hz)return;if(!noiseIndependent(i))noiseClocks[i].sid=voice[i].noise;fragmentFixedHz[i]=hz;updateFrequency(i);}
 void setNoiseFixed(unsigned i,bool fixed) noexcept {if(i>=3||noiseFixed[i]==fixed)return;if(!noiseIndependent(i))noiseClocks[i].sid=voice[i].noise;noiseFixed[i]=fixed;updateFrequency(i);}
 void setFragmentEnvelope(const SidFragmentEnvelopeBank& cfg)noexcept {
  if(cfg==fragmentEnvelope)return;
  for(unsigned i=0;i<3;++i)if(cfg.voice[i].env.mode!=fragmentEnvelope.voice[i].env.mode)fragmentVoiceEnv[i].reset(voice[i].env.gate,cfg.voice[i].env,sampleRate);
  if(cfg.filter.mode!=fragmentEnvelope.filter.mode||(!fragmentEnvelope.filterDepth&&cfg.filterDepth))fragmentFilterEnv.reset(anyRawGate(),cfg.filter,sampleRate);
  fragmentEnvelope=cfg;fragmentEnvelopeActive=cfg.used();
 }
 void restartFragmentEnvelope()noexcept{resetFragmentEnvelope();}
 void setWaveVolumes(unsigned i,const SidWaveVolumeGains& g) noexcept {if(i<3)waveVolumes[i]=g;}
 void setNoiseSynthesis(unsigned i,SidNoiseSynthesis settings,bool legacy=false) noexcept {if(i<3)noiseSynthesis[i]=settings;legacyNoiseFusion=legacy;}
 void setVoiceShape(unsigned i,double depth,double pan,unsigned mode,SidWaveReplacementMap replace) noexcept {
  if(i>=3)return;for(auto& x:replace)x=std::min(x,16u);auto& sh=shape[i];
  sh.depth=std::clamp(depth,-2.,2.);sh.panScale=std::clamp(pan,-1.,1.);sh.panMode=std::min(mode,2u);
  if(sh.replace!=replace){sh.replace=replace;sh.remap=replace!=SidWaveReplacementMap{};if(sh.remap)for(unsigned mask=0;mask<16;++mask)sh.waveMap[mask]=sidReplaceWave(mask,replace);}
 }
 void setCutoffDepth(double depth)noexcept{cutoffDepth=std::clamp(depth,-2.,2.);}
 void setEventPan(unsigned i,float amount,float curve,float envAmount,float envCurve)noexcept{if(i<3)panSettings[i]={std::clamp(amount,-100.f,100.f),std::clamp(curve,0.f,100.f),std::clamp(envAmount,-100.f,100.f),std::clamp(envCurve,0.f,100.f)};}
 void setFilter(double cutoff,double resonance,unsigned mode,unsigned routing,unsigned model,bool bypass)noexcept{const bool before=audioModel();cutoffOffset=cutoff;resonanceOffset=resonance;filterMode=mode;filterRoute=routing;modelOverride=model;filterBypass=bypass;if(filterEngine==sidBiscotWarm8580&&before!=audioModel())for(auto& f:filters)f.reset();}
 void setFilterEngine(unsigned e)noexcept{e=std::min(e,sidBiscotWarm8580);if(e==filterEngine)return;filterEngine=e;for(auto& f:residFilters)f.reset();for(auto& f:filters)f.reset();}
 template<bool Memo=true> void setFilterIO(double inputDb,double outputDb)noexcept{
  if constexpr(Memo){filterInputGain=sidPlayerFilterGain(filterInputMemo,inputDb);filterOutputGain=sidPlayerFilterGain(filterOutputMemo,outputDb);}
  else{filterInputGain=std::pow(10.,std::clamp(inputDb,-36.,36.)/20.);filterOutputGain=std::pow(10.,std::clamp(outputDb,-36.,36.)/20.);}
 }
 void setFilterGains(double lp,double bp,double hp)noexcept{filterGains={std::clamp(lp,0.,4.),std::clamp(bp,0.,4.),std::clamp(hp,0.,4.)};}
 std::array<double,4> delaySends{};
 void setDelaySends(double a,double b,double c,double d=0.)noexcept{delaySends={std::clamp(a,0.,1.),std::clamp(b,0.,1.),std::clamp(c,0.,1.),std::clamp(d,0.,1.)};}
 void setDigiBoost(bool on)noexcept{digiBoost=on;}
 int thcmDacWrite(unsigned addr,std::uint8_t value) const noexcept {
  addr&=31;if(addr>=21||addr%7!=4||value!=0x09||regs[addr]!=0x11||voice[addr/7].digiStage!=4)return -1;
  const auto phase=voice[addr/7].rawPhase&0xffffffu;const auto tri=(phase&0x800000u)?(0xffffffu-phase):phase;return int((tri*std::uint64_t(255)+4194303)/8388607);
 }
 void write(unsigned addr,std::uint8_t value) noexcept {
  addr&=31;bus=value;busAge=0;
  if(addr>=25)return;
  if(addr<21&&addr%7==1){auto& v=voice[addr/7];if(v.digiStage==1&&control(addr/7)==0x09){v.digiStage=2;v.digiAge=0;}}
  if(addr<21&&addr%7==4){auto& v=voice[addr/7];const auto previous=regs[addr];
   if(value==0x09&&previous==0x11){
    if(v.digiStage==4){const auto phase=v.rawPhase&0xffffffu;const auto tri=(phase&0x800000u)?(0xffffffu-phase):phase;v.digiSample=double(tri)/4194303.5-1.;v.digiHeld=true;}
    v.digiStage=1;v.digiAge=0;
   }else if(value==0x01&&previous==0x09&&v.digiStage==2){v.digiStage=3;v.digiAge=0;}
   else if(value==0x11&&previous==0x01&&v.digiStage==3){v.digiStage=4;v.digiAge=0;}
   else if(value!=previous){v.digiStage=0;v.digiAge=0;v.digiHeld=false;}
   if(bool(value&1)!=v.env.gate){const unsigned i=addr/7;if(value&1){panEvents[i]={panClock,0,nextPanDirection,frequency(i),frequency(i)};nextPanDirection=-nextPanDirection;}else panEvents[i].heldAge=panAge(i);}
   v.env.setGate(value&1);if(fragmentEnvelopeActive){const unsigned i=addr/7;const auto& cfg=fragmentEnvelope.voice[i].env;if(cfg.mode!=0)fragmentVoiceEnv[i].setGate(v.env.gate,cfg,sampleRate);if(fragmentEnvelope.filter.mode!=0)fragmentFilterEnv.setGate(anyRawGate(),fragmentEnvelope.filter,sampleRate);}if(value&8){v.phase=v.rawPhase=v.phaseFraction=0;noiseClocks[addr/7].phase=0;}if((regs[addr]&8)&&!(value&8)){v.noise=v.rawNoise=0x7ffff8;noiseClocks[addr/7].sid=0x7ffff8;}}
  regs[addr]=value;if(addr<21&&addr%7<2){const auto i=addr/7;updateFrequency(i);if(voice[i].env.gate)panEvents[i].heldPitch=frequency(i); }
 }
 std::uint8_t read(unsigned addr) noexcept {
  addr&=31;
  if(addr==25||addr==26)return 255;
  if(addr==27){
   // OSC3 is the digital waveform register, not the bandlimited audio output.
   // PollyTracker polls voice 3 as a sequencer clock: interpolated pulse values
   // cause false edges. Preserve the raw 12-bit comparator and TEST override.
   // The comparator is evaluated at the current cycle (no extra latch delay).
   if((control(2)>>4)==4)return ((control(2)&8)||(voice[2].rawPhase>>12)>=pulse(2))?255:0;
   return static_cast<std::uint8_t>(std::clamp(oscillator(2,true)*127.5+127.5,0.,255.));
  }
  if(addr==28)return static_cast<std::uint8_t>(voice[2].env.level);
  return busAge<(model6581?0x2000u:0xa2000u)?bus:0;
 }
 unsigned envelope(unsigned i)const noexcept{return voice[i].env.level;}
 std::uint32_t phase(unsigned i)const noexcept{return voice[i].phase;}
 double systemClock()const noexcept{return clockHz;}
 void setPlaybackRate(double r,double tempo=1.) noexcept {
  playbackRate=std::clamp(r,.0625,64.);tempo=std::clamp(tempo,.25,2.);
  if(tempo!=tempoCompensation){tempoCompensation=tempo;for(unsigned i=0;i<3;++i)updateFrequency(i);}
 }
 // Silent seeking advances digital SID state without generating analogue frames.
 // The seek worker warms the analogue path at normal sample rate before resuming.
 void clockSilent(unsigned cycles) noexcept {advanceSilent(cycles);panClock+=cycles;samplePhase=0.;digiSum=0.;digiCycles=0;}
 // Every write occurs between clock() calls, including multiple writes within one sample.
 // Audio is evaluated at sample boundaries; high-rate volume DAC is approximate.
 template<bool Batch=true,bool FastRouting=true,bool FastClock=true,bool FastFilter=true,class Emit> void clockFrame(unsigned cycles,Emit&& emit) noexcept {
  if constexpr(!Batch){ // cycle-by-cycle reference for numerical regression tests
   for(unsigned c=0;c<cycles;++c){advanceCycle();++panClock;digiSum+=(regs[24]&15)/15.-1.;++digiCycles;samplePhase+=sampleRate/playbackRate;
    while(samplePhase>=clockHz){samplePhase-=clockHz;auto x=synthesize<false,FastRouting,FastFilter>();emit(x);}
   }
  }else{
   const double step=sampleRate/playbackRate,dac=(regs[24]&15)/15.-1.;
   // Integral clocks/rates below 2^32 have exactly representable sums in
   // binary64. The final addition can overshoot by at most one step.
   // Fractional restored phases or speed changes use the original loop.
   const bool integralPhase=FastClock&&cycles>=8&&step>=1.&&step<=4294967296.&&clockHz<=4294967296.&&
    samplePhase>=0.&&samplePhase<clockHz&&std::floor(step)==step&&std::floor(samplePhase)==samplePhase&&std::floor(clockHz)==clockHz;
   while(cycles){
    unsigned n=0;
    if(integralPhase){
      if(cycles==1||samplePhase+step*cycles<clockHz)n=cycles;
      else {
       const auto remaining=std::uint64_t(clockHz-samplePhase),stride=std::uint64_t(step);
       n=unsigned(std::min<std::uint64_t>(cycles,(remaining+stride-1)/stride));
       n=std::max(1u,n);
      }
      samplePhase+=step*n;
      // DAC values other than zero retain the exact original addition order.
      // Adding +0 to a negative zero must still canonicalize it.
      if(dac==0.)digiSum+=0.;else for(unsigned c=0;c<n;++c)digiSum+=dac;
    }
    if(!n){do{++n;samplePhase+=step;digiSum+=dac;}while(n<cycles&&samplePhase<clockHz);}
    advanceSilent<FastClock>(n);panClock+=n;digiCycles+=n;cycles-=n;
    while(samplePhase>=clockHz){samplePhase-=clockHz;auto x=synthesize<true,FastRouting,FastFilter>();emit(x);}
   }
  }
 }
 template<class Emit> void clockStereo(unsigned cycles,Emit&& emit) noexcept {clockFrame(cycles,[&](const SidAudioFrame& x){emit(x[0],x[1]);});}
 template<class Emit> void clock(unsigned cycles,Emit&& emit) noexcept {clockStereo(cycles,[&](double l,double r){emit((l+r)*.5);});}
};
}
