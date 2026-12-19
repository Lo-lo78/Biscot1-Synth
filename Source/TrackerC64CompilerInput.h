// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "TrackerC64Program.h"
#include <span>

namespace biscot::c64tracker {
// Offline source observations. All spans are borrowed only for the duration
// of their synchronous callback. Local tick excludes Hard Restart preroll.
// chip/operator/LFO are zero-based; resolved owners are zero-based too.
// This is pre-boundary semantic data, NOT the authoritative ordered bus trace.
struct NativeVoiceObservation {
 int songSlot=-1, patternSlot=-1, songRow=-1, patternStep=-1;
 unsigned tick=0,chip=0,op=0,releaseUntil=0,triggerMode=0;
 int note=-1, overlayLane=-1;
 bool gate=false,retrigger=false,fragment=false;
 double pitch=0,age=0,modEnvelope=0;
 std::span<const double> params;
 std::array<uint8_t,7> registers{};
};
struct NativeLfoObservation {
 int songSlot=-1;
 unsigned tick=0,chip=0,lfo=0,owner=0,cutoffOwner=0;
 double phase=0,output=0,rateModulation=0,cutoffDepth=0;
 bool retrigger=false;
 std::span<const double> ownerParams;
};
struct NativeFilterObservation {
 int songSlot=-1;
 unsigned tick=0,chip=0,owner=0;
 double envelope=0,cutoffModulation=0;
 std::span<const double> ownerParams;
 std::array<uint8_t,4> registers{};
};
struct NativeResolutionObserver {
 std::function<void(const NativeVoiceObservation&)> voice;
 std::function<void(const NativeLfoObservation&)> lfo;
 std::function<void(const NativeFilterObservation&)> filter;
};

// Owned boundary between musical resolution and code generation. Frames
// retain every write, including duplicates. Section repeats and loop targets
// are NOT flattened and must be honoured by the backend. A single Song has
// no explicit sections. Its cfg.loop retains the original meaning.
// Mapping of stored frame spans to the local observation clock. Preparation
// occupies negative local ticks. A body can contain boundary-HR edits: its
// register sequence, not the pre-boundary observations, is authoritative.
enum class NativeSpanKind { wholeSong, preparation, body, tail };
struct NativeSourceSpan {
 int songSlot=-1;
 unsigned begin=0,end=0;
 int sourceTickOffset=0;
 NativeSpanKind kind=NativeSpanKind::wholeSong;
};
// Musical operands for the Research 10 kernel. Captured only for eligible
// single-SID finite Songs. The general stream backend remains independent.
struct NativeMathVoice {
 int note=-1,pattern=-1,step=-1,row=-1;
 double pitch=0,pwmBase=0,pwmDepth=0,vibratoDepth=0,glide=0;
 uint16_t frequency=0,pwm=0;
 bool present=false,fragment=false;
};
struct NativeMathTick {
 std::array<NativeMathVoice,3> voice;
 std::array<double,3> phase{},lfo{},cutoffDepth{};
 std::array<bool,3> lfoPresent{};
 double cutoffBase=0;
 uint16_t cutoff=0;
 bool filterPresent=false;
};
struct NativeResolvedInput {
 Config config;
 std::vector<Frame> frames;
 std::vector<Section> sections;
 int loopSection=-1;
 NativeMusicHints music;
 std::vector<NativeMathTick> mathTicks;
 std::vector<NativeSourceSpan> sourceSpans;
 std::array<std::vector<double>,6> rowFrames,patternFrames;
 std::vector<double> orderFrames;
 bool compiledTail=false;

 size_t playCalls()const {
  if(sections.empty())return frames.size();
  size_t n=0,begin=0;for(auto s:sections){n+=(s.end-begin)*size_t(s.repeats);begin=s.end;}return n;
 }
 // Only for the host verifier/diagnostics; do not expand repeats for emitters.
 template<class Visit> void eachPlayFrame(Visit&& visit)const {
  if(sections.empty()){for(const auto& frame:frames)visit(frame);return;}
  unsigned begin=0;
  for(auto s:sections){
   for(unsigned rep=0;rep<s.repeats;++rep)for(unsigned t=begin;t<s.end;++t)visit(frames.at(t));
   begin=s.end;
  }
 }
};
// Independent, explicit entry to the unchanged TEST32.60 compiler.
// No automatic Legacy fallback is provided for future native profiles.
inline Program compileResolvedLegacy(const NativeResolvedInput& in,const DeepCompileOptions* deep=nullptr){
 auto p=compile(in.config,in.frames,in.sections,in.loopSection,deep,deep&&deep->verify?&in.music:nullptr);
 if(in.compiledTail)p.previewReleaseSeconds=.02;
 p.rowFrames=in.rowFrames;p.patternFrames=in.patternFrames;p.orderFrames=in.orderFrames;
 return p;
}
} // namespace biscot::c64tracker
