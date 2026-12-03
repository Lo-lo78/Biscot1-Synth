// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidOfflineRender.h"
#include <cstdint>
#include <limits>
#include <functional>
#include <memory>
#include <vector>
#include <algorithm>
namespace biscot {
// No PCM stored. This self-contained descriptor embeds the original SID program
// plus its non-destructive mix settings and an interval on the original timeline.
using SidFragmentBytes=std::vector<std::uint8_t>;
using SidFragmentSource=std::shared_ptr<const SidFragmentBytes>;
// One immutable program per distinct SID, regardless of how many slices refer to it.
class SidFragmentSourcePool {
 std::vector<SidFragmentSource> sources;
 size_t total=0;
public:
 static constexpr size_t maxBytes=16*1024*1024;
 SidFragmentSource intern(SidFragmentSource data){
  if(!data||data->empty())return {};
  for(const auto& s:sources)if(s==data||*s==*data)return s;
  if(data->size()>maxBytes-total)return {};
  total+=data->size();sources.push_back(data);return data;
 }
 size_t bytes()const noexcept{return total;}
};
struct SidFragment {
 std::string name;
 SidFragmentSource sid;
 unsigned subsong=0;
 double startSeconds=0., endSeconds=1., referenceHostBpm=120.;
 SidMixSnapshot mix{};
 bool mapped=false, loop=true;
 float attack=0,hold=0,decay=0,sustain=100,release=.1f;
 float transpose=0,fine=0,pan=0,velocitySensitivity=0;
 bool oneShot=false;
 unsigned originalKey=60,lowKey=60,highKey=60;
 SidFragment(){for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;}
 bool matches(unsigned note)const noexcept {return mapped&&lowKey<=note&&note<=highKey&&note<=127;}
 bool setMapping(unsigned original,unsigned low,unsigned high)noexcept{
  if(original>127||low>127||high>127||low>high)return false;
  originalKey=original;lowKey=low;highKey=high;mapped=true;return true;
 }
};
// Experimental, independent voice. Construct/prepare off the audio thread:
// pre-roll executes the C64 and DSP from time zero (including shared filter
// and delay history). A prepared voice can then start without a seek on note-on.
// Processor prepares on a cancellable worker; one voice in the first integration.
class PreparedSidFragment {
 std::unique_ptr<SidOfflineRender> engine;
 double sourcePosition=0.,sourceEnd=0.;
 int midiNote=-1;
 double sampleRate=48000.;
 static std::uint64_t frameAt(double seconds,double rate,double speed){
  const double n=seconds*rate/speed;
  if(!std::isfinite(n)||n<0||n>double(std::numeric_limits<std::int64_t>::max()/2))throw std::invalid_argument("Invalid fragment position");
  return std::uint64_t(std::llround(n));
 }
public:
 PreparedSidFragment(const SidFragment& clip,double rate,int note=-1,std::function<bool()> cancelled={}){
  if(!std::isfinite(clip.startSeconds)||!std::isfinite(clip.endSeconds)||clip.startSeconds<0||clip.endSeconds<=clip.startSeconds||!std::isfinite(clip.referenceHostBpm)||clip.referenceHostBpm<=0)throw std::invalid_argument("Invalid fragment interval or BPM");
  if(!clip.sid||clip.sid->empty())throw std::invalid_argument("Missing SID source");
  engine=std::make_unique<SidOfflineRender>(*clip.sid,rate,clip.subsong,clip.mix,clip.referenceHostBpm,false,std::exp2(((note<0?0:note-int(clip.originalKey))+clip.transpose+clip.fine/100.)/12.));
  const auto start=frameAt(clip.startSeconds,rate,engine->playbackRate()),end=frameAt(clip.endSeconds,rate,engine->playbackRate());
  if(end<=start)throw std::invalid_argument("Fragment shorter than one sample");
  SidOfflineRender::AudioBlock discard{};
  for(std::uint64_t pos=0;pos<start;){if(cancelled&&cancelled())throw std::runtime_error("Cancelled");const int n=int(std::min<std::uint64_t>(start-pos,SidOfflineRender::blockSize));if(!engine->renderBuses(discard,n))throw std::runtime_error("Cannot prepare SID fragment");pos+=n;}
  sampleRate=rate;midiNote=note;sourcePosition=start*engine->playbackRate();sourceEnd=clip.endSeconds*rate;
 }
 std::uint64_t remaining()const noexcept{return engine->framesUntil(sourceEnd-sourcePosition);}
 double positionSeconds()const noexcept{return sourcePosition/sampleRate;}
 // Update live controls on the existing C64 state. Timing stays in original
 // SID seconds, not output frames, even if Tempo/Varispeed changes mid-phrase.
 void updateControls(const SidFragment& clip)noexcept{
  const double pitch=std::exp2(((midiNote<0?0:midiNote-int(clip.originalKey))+clip.transpose+clip.fine/100.)/12.);
  engine->applyMix(clip.mix,clip.referenceHostBpm,pitch);
  updateEnd(clip.endSeconds);
 }
 void updateEnd(double seconds)noexcept{
  const double n=seconds*sampleRate;
  if(!std::isfinite(n)||n<0||n>double(std::numeric_limits<std::int64_t>::max()/2))return;
  sourceEnd=n;
 }
 // Returns actual frames generated. Any unused frames are zeroed.
 // All six stereo buses are retained, following the captured routing.
 int render(SidOfflineRender::AudioBlock& out,int requested)noexcept{
  if(requested<0||requested>SidOfflineRender::blockSize)return -1;
  const int count=int(std::min<std::uint64_t>(remaining(),requested));
  double advanced=0.;
  if(count&&!engine->renderBuses(out,count,&advanced)){sourceEnd=sourcePosition;for(auto& channel:out)channel.fill(0);return -1;}
  for(auto& channel:out)std::fill(channel.begin()+count,channel.end(),0.f);
  sourcePosition+=advanced;return count;
 }
};
}
