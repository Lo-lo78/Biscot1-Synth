// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include "SidChipCapacity.h"
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <builders/residfp-builder/residfp.h>
#include <builders/residfp-builder/residfp/FilterModelConfig.h>
#include <atomic>
#include <memory>
#include <mutex>
namespace biscot::c64tracker {
// Fixed gain fitted to the Player Original (F9) dry register playback, not live synth.
// Mean dB ratio for triangle/saw/pulse/noise at MIDI 48, 60, 72, full sustain.
// Monitor only: PSID/PRG and raw reSIDfp output are unchanged.
inline constexpr float monitorGain(bool model8580) noexcept{return model8580?2.96206f:2.57937f;}
inline constexpr std::array<float,2> monitorStereo(float left,float right,bool dual) noexcept {
 if(!dual)return {left,right};
 return {left*sidChipMixGain(2,0,false)+right*sidChipMixGain(2,1,false),
         left*sidChipMixGain(2,0,true)+right*sidChipMixGain(2,1,true)};
}
// Dedicated real 6510 + full reSIDfp session. No playlist or Biscot DSP.
class Session {
 std::vector<uint8_t> bytes;
 SidTune tune;
 ReSIDfpBuilder builder{"Biscot Tracker C64 reSIDfp"};
 sidplayfp player;
 unsigned chips=1,available=0,cursor=0;
 std::array<std::array<float,2>,1024> pending{};
 double rate=44100.,clock=985248.;
 unsigned nextRecord=0,observedTick=0;
 unsigned tailSamples=0;
 // reSIDfp's filter quantization dither advances a thread-local index. Keep
 // it with this emulator across worker/audio handoffs and parked sessions.
 int ditherPhase=0;
 struct DitherScope {
  int& phase;
  const int previous;
  explicit DitherScope(int& value) noexcept:phase(value),previous(reSIDfp::FilterModelConfig::biscotExchangeDitherPhase(value)){}
  ~DitherScope() noexcept {phase=reSIDfp::FilterModelConfig::biscotExchangeDitherPhase(previous);}
  DitherScope(const DitherScope&)=delete;
  DitherScope& operator=(const DitherScope&)=delete;
 };
 void observe()noexcept{
  const auto addr=program.tickAddress;
  const unsigned tick=player.trackerRamByte(addr)|(unsigned(player.trackerRamByte(addr+1))<<8);
  const unsigned n=unsigned(program.monitor.frameCycles.size());if(!n||nextRecord>=n)return;
  // The counter advances once per completed play call, regardless of record reuse.
  const unsigned expected=(program.arranged||program.config.bufferedWrites)?((observedTick+1)&65535u):nextRecord+1;
  if(tick==expected){observedTick=tick;currentFrame.store(nextRecord,std::memory_order_relaxed);
   peakObserved.store(std::max(peakObserved.load(std::memory_order_relaxed),program.monitor.frameCycles[nextRecord]),std::memory_order_relaxed);
   if(++nextRecord==n){if(program.config.loop){nextRecord=program.loopFrame;if(!program.arranged)finished.store(true,std::memory_order_relaxed);}else finished.store(true,std::memory_order_relaxed);}
  }
 }
public:
 std::mutex renderMutex;
 const Program program;
 const bool wholeSong,micro;
 std::atomic<unsigned> currentFrame{unsigned(-1)},peakObserved{0};
 std::atomic<bool> failed{false},finished{false},paused{false},monitorFinished{false};
 std::atomic<uint64_t> samplePosition{0};
 bool readRegisters(unsigned chip,std::array<uint8_t,32>& out){std::lock_guard lock(renderMutex);return player.getSidStatus(chip,out.data());}
 double sampleRate()const noexcept{return rate;}
 uint64_t durationSamples()const noexcept{return uint64_t(std::ceil(program.monitor.frameCycles.size()*rate/program.config.frameRate()));}
 Session(Program p,double sr,bool isSong=true,bool isMicro=false):bytes(p.sid()),tune(bytes.data(),static_cast<uint_least32_t>(bytes.size())),chips(p.config.dual?2:1),rate(sr),clock(p.config.clock()),program(std::move(p)),wholeSong(isSong),micro(isMicro){
  if(!tune.getStatus())throw std::runtime_error(tune.statusString());
  if(sr<8000||sr>192000)throw std::invalid_argument("Unsupported preview rate");
  DitherScope dither(ditherPhase);
  tune.selectSong(1);
  if(builder.create(chips)!=chips)throw std::runtime_error("Cannot create reSIDfp");
  auto cfg=player.config();cfg.sidEmulation=&builder;cfg.frequency=static_cast<unsigned>(std::lround(sr));cfg.playback=SidConfig::MONO;
  cfg.defaultC64Model=SidConfig::PAL;cfg.forceC64Model=false;cfg.defaultSidModel=SidConfig::MOS8580;cfg.forceSidModel=false;cfg.powerOnDelay=0x1000;cfg.samplingMethod=SidConfig::INTERPOLATE;
  if(!player.config(cfg)||!player.load(&tune)||player.installedSIDs()!=chips)throw std::runtime_error(player.error());
 }
 bool renderMonitor(float* l,float* r,int n)noexcept{
  std::unique_lock lock(renderMutex,std::try_to_lock);
  if(!lock.owns_lock()||paused.load(std::memory_order_acquire)){if(l)std::fill_n(l,n,0.f);if(r)std::fill_n(r,n,0.f);return true;}
  return render(l,r,n,true);
 }
 bool render(float* l,float* r,int n,bool monitor=false)noexcept{
  DitherScope dither(ditherPhase);
  const float a=monitor?monitorGain(program.config.model8580):1.f;
  const float b=monitor?monitorGain(program.config.dual?program.config.second8580:program.config.model8580):1.f;
  // Match the Player Original PSID v3 stereo matrix after per-chip calibration.
  // Raw render retains independent left/right hardware output.
  const bool stereoMix=monitor&&chips==2;

  for(int i=0;i<n;++i){
   if(finished.load(std::memory_order_relaxed)&&!program.config.loop){
    // Allow the hardware release to decay. Micro previews are deliberately
    // bounded so cursor audition never leaves an expensive silent emulator.
    if((micro||monitor)&&tailSamples>=unsigned(rate*program.previewReleaseSeconds)){monitorFinished.store(true,std::memory_order_release);if(l)l[i]=0;if(r)r[i]=0;continue;}
    if(micro||monitor)++tailSamples;
   }
   if(cursor==available){int count=0;cursor=available=0;
    for(int tries=0;tries<8&&count==0;++tries){const unsigned batch=std::max(1u,std::min(unsigned(std::ceil(64.*clock/rate)),program.config.cyclesPerFrame()/2));count=player.play(batch);if(count<0){failed.store(true);return false;}}
    observe();
    if(count<=0||count>int(pending.size())){failed.store(true);return false;}
    std::array<short*,16> samples{};player.buffers(samples.data());if(!samples[0]||(chips==2&&!samples[1])){failed.store(true);return false;}
    for(int k=0;k<count;++k){const float a=samples[0][k]/32768.f,b=chips==2?samples[1][k]/32768.f:a;pending[size_t(k)]={a,b};}
    available=unsigned(count);
   }
   if(!l&&!r&&!micro){const int skip=std::min(n-i,int(available-cursor));cursor+=unsigned(skip);i+=skip-1;continue;}
   const auto& f=pending[cursor++];const double tailEnd=rate*program.previewReleaseSeconds;const float fade=(micro||monitor)&&tailSamples>tailEnd-rate*.02?std::max(0.f,float((tailEnd-tailSamples)/(rate*.02))):1.f;const auto mix=monitorStereo(f[0]*a,f[1]*b,stereoMix);
   if(l)l[i]=mix[0]*fade;
   if(r)r[i]=mix[1]*fade;
  }
  samplePosition.fetch_add(uint64_t(n),std::memory_order_relaxed);
  return true;
 }
};
}
