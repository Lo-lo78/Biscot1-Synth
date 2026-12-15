// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <builders/residfp-builder/residfp.h>
#include <atomic>
#include <memory>
namespace biscot::c64tracker {
// Dedicated real 6510 + full reSIDfp session. No playlist or Biscot DSP.
class Session {
 std::vector<uint8_t> bytes;
 SidTune tune;
 ReSIDfpBuilder builder{"Biscot Tracker C64 reSIDfp"};
 sidplayfp player;
 unsigned chips=1,available=0,cursor=0;
 std::array<std::array<float,2>,1024> pending{};
 double rate=44100.,clock=985248.;
 unsigned nextRecord=0;
 bool seenStart=false;
 void observe()noexcept{
  const unsigned pointer=player.trackerRamByte(0xfb)|(unsigned(player.trackerRamByte(0xfc))<<8);
  const auto& addresses=program.recordAddresses;
  const unsigned n=unsigned(program.monitor.frameCycles.size());if(!n||nextRecord>=n)return;
  if(!seenStart){if(pointer==addresses[0]||pointer==addresses[1])seenStart=true;else return;}
  // Each short emulator burst is less than one raster frame. Only accept
  // the expected next pointer; ignore the transient low/high-byte update.
  if(pointer==addresses[nextRecord+1]){currentFrame.store(nextRecord,std::memory_order_relaxed);
   peakObserved.store(std::max(peakObserved.load(std::memory_order_relaxed),program.monitor.frameCycles[nextRecord]),std::memory_order_relaxed);
   if(++nextRecord==n){finished.store(true,std::memory_order_relaxed);if(program.config.loop)nextRecord=0;}
  }
 }
public:
 const Program program;
 const bool wholeSong;
 std::atomic<unsigned> currentFrame{unsigned(-1)},peakObserved{0};
 std::atomic<bool> failed{false},finished{false};
 Session(Program p,double sr,bool isSong=true):bytes(p.sid()),tune(bytes.data(),static_cast<uint_least32_t>(bytes.size())),chips(p.config.dual?2:1),rate(sr),clock(p.config.clock()),program(std::move(p)),wholeSong(isSong){
  if(!tune.getStatus())throw std::runtime_error(tune.statusString());
  if(sr<8000||sr>192000)throw std::invalid_argument("Unsupported preview rate");
  tune.selectSong(1);
  if(builder.create(chips)!=chips)throw std::runtime_error("Cannot create reSIDfp");
  auto cfg=player.config();cfg.sidEmulation=&builder;cfg.frequency=static_cast<unsigned>(std::lround(sr));cfg.playback=SidConfig::MONO;
  cfg.defaultC64Model=SidConfig::PAL;cfg.forceC64Model=false;cfg.defaultSidModel=SidConfig::MOS8580;cfg.forceSidModel=false;cfg.powerOnDelay=0x1000;cfg.samplingMethod=SidConfig::INTERPOLATE;
  if(!player.config(cfg)||!player.load(&tune)||player.installedSIDs()!=chips)throw std::runtime_error(player.error());
 }
 bool render(float* l,float* r,int n)noexcept{
  for(int i=0;i<n;++i){
   if(cursor==available){int count=0;cursor=available=0;
    for(int tries=0;tries<8&&count==0;++tries){count=player.play(std::max(1u,unsigned(std::ceil(64.*clock/rate))));if(count<0){failed.store(true);return false;}}
    observe();
    if(count<=0||count>int(pending.size())){failed.store(true);return false;}
    std::array<short*,16> samples{};player.buffers(samples.data());if(!samples[0]||(chips==2&&!samples[1])){failed.store(true);return false;}
    for(int k=0;k<count;++k){const float a=samples[0][k]/32768.f,b=chips==2?samples[1][k]/32768.f:a;pending[size_t(k)]={a,b};}
    available=unsigned(count);
   }
   const auto& f=pending[cursor++];if(l)l[i]=f[0];if(r)r[i]=f[1];
  }
  return true;
 }
};
}
