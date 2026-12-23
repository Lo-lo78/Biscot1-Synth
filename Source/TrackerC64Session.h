// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include "SidChipCapacity.h"
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <builders/residfp-builder/residfp.h>
#include <builders/residfp-builder/residfp-emu.h>
#include <thread>
#include <limits>
#include <builders/residfp-builder/residfp/FilterModelConfig.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <cstring>
#include <optional>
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
class TrackerReSIDBuilder final : public ReSIDfpBuilder {
public:
 TrackerReSIDBuilder():ReSIDfpBuilder("Biscot Tracker C64 reSIDfp"){}
 libsidplayfp::ReSIDfp* device(unsigned i) const {
  if(i>=sidobjs.size())return nullptr;auto it=sidobjs.begin();std::advance(it,i);return static_cast<libsidplayfp::ReSIDfp*>(*it);
 }
};
class Session {
 std::vector<uint8_t> bytes;
 SidTune tune;
 TrackerReSIDBuilder builder;
 sidplayfp player;
 unsigned chips=1,available=0,cursor=0,monitorMuteMask=0;
 std::atomic<bool> monitorHistory{false};
 std::array<std::array<float,2>,1024> pending{};
 double rate=44100.,clock=985248.;
 unsigned nextRecord=0,observedTick=0;
 unsigned tailSamples=0;
 uint64_t frameOrigin=std::numeric_limits<uint64_t>::max();
 int64_t frameAuditionRemaining=-1;
 unsigned frameAuditionTarget=unsigned(-1);bool frameAuditionPreparing=false;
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
 void observe(uint64_t batchStart)noexcept{
  const auto addr=program.tickAddress;
  const unsigned tick=player.trackerRamByte(addr)|(unsigned(player.trackerRamByte(addr+1))<<8);
  const unsigned n=unsigned(program.monitor.frameCycles.size());if(!n||nextRecord>=n)return;
  // The counter advances once per completed play call, regardless of record reuse.
  const unsigned expected=(program.arranged||program.config.bufferedWrites)?((observedTick+1)&65535u):nextRecord+1;
  if(tick==expected){observedTick=tick;if(nextRecord==0&&frameOrigin==std::numeric_limits<uint64_t>::max())frameOrigin=batchStart;currentFrame.store(nextRecord,std::memory_order_relaxed);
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
 // The C64 checkpoint API is the same one used by the SID Player.
 // Keep the entire reSIDfp chip state as well as the unconsumed audio burst.
 // Snapshots are RAM-only, reusable, and belong to this exact Program/rate.
 struct SeekState {
  std::vector<uint8_t> machine;
  std::vector<libsidplayfp::ReSIDfp::TrackerSeekState> devices;
  std::vector<std::array<float,2>> queue;
  uint64_t position=0,origin=0;
  unsigned nextRecord=0,observedTick=0,frame=unsigned(-1),peak=0,tail=0;
  int dither=0;bool finished=false,monitorFinished=false;
 };
 // Caller owns renderMutex (or an unpublished scanner).
 bool hasMonitorHistory()const noexcept{return monitorHistory.load(std::memory_order_acquire);}
 bool saveSeekState(SeekState& s) {
  if(micro||hasMonitorHistory()||failed.load()||!player.saveSeekState(s.machine))return false;
  s.devices.resize(chips);
  for(unsigned c=0;c<chips;++c)if(!builder.device(c)->saveTrackerSeekState(s.devices[c]))return false;
  s.queue.assign(pending.begin()+cursor,pending.begin()+available);
  s.position=samplePosition.load();s.origin=frameOrigin;s.nextRecord=nextRecord;s.observedTick=observedTick;s.frame=currentFrame.load();
  s.peak=peakObserved.load();s.tail=tailSamples;s.dither=ditherPhase;s.finished=finished.load();s.monitorFinished=monitorFinished.load();return true;
 }
 bool restoreSeekState(const SeekState& s) {
  if(micro||s.devices.size()!=chips||s.queue.size()>pending.size()||s.machine.empty()||!player.restoreSeekState(s.machine))return false;
  for(unsigned c=0;c<chips;++c)if(!builder.device(c)->restoreTrackerSeekState(s.devices[c]))return false;
  setMonitorMute(0);monitorHistory.store(false,std::memory_order_release);
  std::copy(s.queue.begin(),s.queue.end(),pending.begin());cursor=0;available=unsigned(s.queue.size());
  samplePosition.store(s.position);frameOrigin=s.origin;nextRecord=s.nextRecord;observedTick=s.observedTick;currentFrame.store(s.frame);
  peakObserved.store(s.peak);tailSamples=s.tail;ditherPhase=s.dither;finished.store(s.finished);monitorFinished.store(s.monitorFinished);failed.store(false);paused.store(false);return true;
 }
 uint64_t originSample() const noexcept {return frameOrigin;}
 // Prepare a one-engine-frame micro audition without resetting the SID at
 // that frame. Replay its preceding frames first, then expose the hardware
 // state for at most one engine tick. Observation is in small C64 bursts.
 bool prepareFrameAudition(unsigned target) {
  if(!micro||target>=program.monitor.frameCycles.size())return false;
  frameAuditionPreparing=true;
  const uint64_t guard=uint64_t((target+8.)*rate/program.config.frameRate())+uint64_t(rate);
  while(currentFrame.load()==unsigned(-1)||currentFrame.load()<target){
   if(samplePosition.load()>guard||!render(nullptr,nullptr,1))return false;
  }
  // Drop only queued audio from before/around the completed Play call.
  // Never generate a new gate or seed a noise oscillator to fake a preview.
  samplePosition.fetch_add(available-cursor);cursor=available;
  frameAuditionPreparing=false;frameAuditionTarget=target;frameAuditionRemaining=int64_t(std::llround(rate/program.config.frameRate()));return true;
 }
 void setMonitorMute(unsigned mask)noexcept{
  if(mask==monitorMuteMask)return;monitorMuteMask=mask;if(mask)monitorHistory.store(true,std::memory_order_release);
  for(unsigned c=0;c<chips;++c)builder.device(c)->setTrackerMonitorMute((mask>>(3*c))&7u);
 }
 bool renderMonitor(float* l,float* r,int n,unsigned mask=0)noexcept{
  std::unique_lock lock(renderMutex,std::try_to_lock);
  if(!lock.owns_lock()||paused.load(std::memory_order_acquire)){if(l)std::fill_n(l,n,0.f);if(r)std::fill_n(r,n,0.f);return true;}
  setMonitorMute(mask);
  if(frameAuditionRemaining>=0){
   const int count=int(std::min<int64_t>(n,frameAuditionRemaining));
   if(count&&!render(l,r,count,true))return false;
   frameAuditionRemaining=std::max<int64_t>(0,frameAuditionRemaining-count);
   if(l)std::fill(l+count,l+n,0.f);if(r)std::fill(r+count,r+n,0.f);
   if(!frameAuditionRemaining)monitorFinished.store(true,std::memory_order_release);
   return true;
  }
  return render(l,r,n,true);
 }
 bool render(float* l,float* r,int n,bool monitor=false)noexcept{
  if(!monitor&&monitorMuteMask)setMonitorMute(0);
  DitherScope dither(ditherPhase);
  const float a=monitor?monitorGain(program.config.model8580):1.f;
  const float b=monitor?monitorGain(program.config.dual?program.config.second8580:program.config.model8580):1.f;
  // Match the Player Original PSID v3 stereo matrix after per-chip calibration.
  // Raw render retains independent left/right hardware output.
  const bool stereoMix=monitor&&chips==2;

  for(int i=0;i<n;++i){
   if(frameAuditionRemaining==0){if(l)l[i]=0;if(r)r[i]=0;continue;}
   if(finished.load(std::memory_order_relaxed)&&!program.config.loop){
    // Allow the hardware release to decay. Micro previews are deliberately
    // bounded so cursor audition never leaves an expensive silent emulator.
    if((micro||monitor)&&tailSamples>=unsigned(rate*program.previewReleaseSeconds)){monitorFinished.store(true,std::memory_order_release);if(l)l[i]=0;if(r)r[i]=0;continue;}
    if(micro||monitor)++tailSamples;
   }
   if(cursor==available){int count=0;cursor=available=0;
    for(int tries=0;tries<8&&count==0;++tries){const unsigned batch=std::max(1u,std::min(unsigned(std::ceil((frameAuditionPreparing||frameAuditionRemaining>=0?1.:64.)*clock/rate)),program.config.cyclesPerFrame()/2));count=player.play(batch);if(count<0){failed.store(true);return false;}}
    observe(samplePosition.load(std::memory_order_relaxed)+uint64_t(i));
    if(frameAuditionRemaining>=0&&currentFrame.load()!=frameAuditionTarget){frameAuditionRemaining=0;if(l)l[i]=0;if(r)r[i]=0;continue;}
    if(count<=0||count>int(pending.size())){failed.store(true);return false;}
    std::array<short*,16> samples{};player.buffers(samples.data());if(!samples[0]||(chips==2&&!samples[1])){failed.store(true);return false;}
    if(!l&&!r&&!micro&&count<=n-i){i+=count-1;continue;}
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
// Player-style immutable page sharing. A restore reconstructs one complete
// machine directly, never replays a delta chain. Only the scanner inserts;
// a reader pins one Entry briefly and decompresses outside the mutex.
class SeekIndex {
 static constexpr size_t pageSize=4096;
 using Page=std::array<uint8_t,pageSize>;
 struct Entry {Session::SeekState state;std::vector<std::shared_ptr<const Page>> pages;size_t bytes=0;bool pinned=false;};
 mutable std::mutex mutex;
 std::vector<std::shared_ptr<const Entry>> points;
public:
 std::atomic<uint64_t> origin{std::numeric_limits<uint64_t>::max()};
 std::atomic<bool> complete{false};
 static constexpr size_t maxPoints=768;
 static constexpr size_t rowReserve=120;
 static uint64_t stride(uint64_t duration,double rate){
  return std::max<uint64_t>(1,std::max<uint64_t>(uint64_t(rate*.25),(duration+maxPoints-rowReserve-2)/(maxPoints-rowReserve-1)));
 }
 bool put(Session::SeekState s,bool pin=false) {
  if(s.machine.empty())return false;
  std::lock_guard lock(mutex);
  if(!points.empty()&&points.back()->state.position>=s.position)return false;
  // Reserve row boundaries and evict an ordinary periodic point if a burst
  // of urgent destinations fills the archive. Keep the start and every row.
  if(points.size()>=maxPoints){
   if(!pin)return false;
   auto it=std::find_if(points.begin(),points.end(),[](const auto& p){return !p->pinned;});
   if(it==points.end())return false;points.erase(it);
  }
  auto e=std::make_shared<Entry>();e->bytes=s.machine.size();e->pinned=pin;
  const auto count=(e->bytes+pageSize-1)/pageSize;e->pages.reserve(count);
  for(size_t i=0;i<count;++i){
   const auto off=i*pageSize,n=std::min(pageSize,e->bytes-off);const auto* data=s.machine.data()+off;
   if(!points.empty()&&i<points.back()->pages.size()&&std::memcmp(data,points.back()->pages[i]->data(),n)==0)e->pages.push_back(points.back()->pages[i]);
   else{auto page=std::make_shared<Page>();std::memcpy(page->data(),data,n);e->pages.push_back(std::move(page));}
  }
  std::vector<uint8_t>().swap(s.machine);e->state=std::move(s);points.push_back(std::move(e));return true;
 }
 uint64_t lastPosition()const{std::lock_guard lock(mutex);return points.empty()?0:points.back()->state.position;}
 std::optional<uint64_t> closestPosition(uint64_t target)const{
  std::lock_guard lock(mutex);
  const auto it=std::upper_bound(points.begin(),points.end(),target,[](uint64_t t,const auto& p){return t<p->state.position;});
  if(it==points.begin())return std::nullopt;return (*std::prev(it))->state.position;
 }
 std::shared_ptr<const Session::SeekState> closest(uint64_t target)const {
  std::shared_ptr<const Entry> e;
  {std::lock_guard lock(mutex);const auto it=std::upper_bound(points.begin(),points.end(),target,[](uint64_t t,const auto& p){return t<p->state.position;});if(it==points.begin())return {};e=*std::prev(it);}
  auto state=std::make_shared<Session::SeekState>(e->state);state->machine.resize(e->bytes);
  for(size_t i=0;i<e->pages.size();++i){const auto off=i*pageSize;std::memcpy(state->machine.data()+off,e->pages[i]->data(),std::min(pageSize,e->bytes-off));}
  return state;
 }
 size_t size()const{std::lock_guard lock(mutex);return points.size();}
};
}
