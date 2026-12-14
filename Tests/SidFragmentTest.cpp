// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFragment.h"
#include "../Source/SidFragmentControls.h"
#include "../Source/DualSidSynth.h"
#include "../Source/SidCaptureRegions.h"
#include <fstream>
#include <iostream>
#include <iterator>
using namespace biscot;
int main(int argc,char** argv)try{
 if(argc!=2)return 1;
 // All 405 digital noise controls remain independently addressable in both
 // grids and must never overlap a live Dual SID/Tracker host parameter.
 std::array<bool,sidPlayerParameters.size()> seenNoise{};
 for(unsigned chip=0;chip<sidMaxChips;++chip)for(unsigned op=0;op<3;++op)for(unsigned field=0;field<sidNoiseFieldCount;++field){
  const auto base=sidNoiseSynthesisIndex(op,field),idx=sidChipParameter(base,chip);
  const int id=fragmentMixBase+int(idx);
  if(!fragmentBaseMix(base)||fragmentGroup(base)!=int(op+1)||sidBaseParameter(idx)!=base||seenNoise[idx]||!fragmentLocalId(id)||dualLocalControl(id)||dualSecondParameter(id))return 75;
  seenNoise[idx]=true;
 }
 std::cout<<"405 independent fragment noise controls, 15 chip banks: OK\n";
 SidCaptureRegions markers;
 if(!markers.begin(10)||!markers.finish(12)||!markers.loop||markers.selected!=0)return 20;
 if(markers.begin(11))return 21;
 markers.seek(20);if(markers.loop||!markers.begin(20)||!markers.finish(25)||markers.selected!=1)return 22;
 if(!markers.begin(5)||markers.finish(11)||!markers.finish(10)||markers.selected!=0)return 23;
 if(markers.regions.size()!=3||!markers.move(1)||!markers.move(1)||markers.move(1)||!markers.pending())return 24;
 markers.markSaved();if(markers.pending())return 25;
 if(!markers.begin(25)||!markers.finish(26)||!markers.pending()||markers.regions.size()!=4)return 26;
 markers.seek(10.5);if(markers.selected!=1||!markers.loop)return 27;
 markers.seek(30);if(markers.loop)return 28;
 double startEdit=10.123456,endEdit=12.234567;
 if(!editSidFragmentBoundary(startEdit,endEdit,true,13.001)||std::abs(endEdit-13.001)>1e-8)return 29;
 if(!editSidFragmentBoundary(startEdit,endEdit,true,0.)||endEdit<=startEdit)return 30;
 if(!editSidFragmentBoundary(startEdit,endEdit,false,0.)||startEdit!=0.)return 31;
 // Independent trim step on an already captured interval, including decimal
 // edits, two directions and a rejected crossing of the opposite edge.
 double trimStart=120.123456,trimEnd=124.234567;
 if(!editSidFragmentBoundary(trimStart,trimEnd,false,trimStart+.1)||std::abs(trimStart-120.223)>1e-8)return 36;
 if(!editSidFragmentBoundary(trimStart,trimEnd,true,trimEnd-.1)||std::abs(trimEnd-124.135)>1e-8)return 37;
 if(!editSidFragmentBoundary(trimStart,trimEnd,true,125.501)||std::abs(trimEnd-125.501)>1e-8)return 38;
 if(!editSidFragmentBoundary(trimStart,trimEnd,false,126)||std::abs(trimStart-125.5)>1e-8)return 39;
 if(editSidFragmentBoundary(trimStart,trimEnd,false,126))return 40;
 SidCaptureRegions batch;
 for(int i=0;i<16;++i)if(!batch.begin(i*4.)||!batch.finish(i*4.+3.))return 41;
 if(batch.regions.size()!=16||batch.selected!=15)return 42;
 for(int i=15;i>0;--i)if(!batch.move(-1)||batch.selected!=i-1)return 43;
 if(batch.move(-1)||!batch.pending())return 44;
 batch.markSaved();if(batch.pending()||batch.regions.size()!=16)return 45;
 if(!batch.begin(63)||!batch.finish(64)||!batch.pending())return 46;
 int unsaved=0;for(auto& r:batch.regions)if(!r.saved)++unsaved;if(unsaved!=1)return 47;
 std::cout<<"Multiple capture regions, overlap rejection, marker navigation, batch commit and editable End: OK\n";
 // 1000 independent intervals, with nearest navigation from gaps and silent edges.
 SidCaptureRegions many;
 for(int i=0;i<1000;++i)if(!many.begin(i*3.)||!many.finish(i*3.+1.))return 48;
 if(many.regions.size()!=1000||many.moveNearest(0,-1)||many.moveNearest(2999,1))return 49;
 if(!many.moveNearest(301.5,-1)||many.selected!=100||!many.moveNearest(301.5,1)||many.selected!=101)return 50;
 if(!many.moveNearest(303.5,-1)||many.selected!=100||!many.moveNearest(303.5,1)||many.selected!=102)return 51;
 if(!many.moveNearest(303.,1)||many.selected!=102||!many.move(-1)||many.selected!=101)return 52;
 many.markSaved();if(many.pending())return 53;
 SidFragment clip;std::ifstream in(argv[1],std::ios::binary);
 clip.sid=std::make_shared<const SidFragmentBytes>(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());if(clip.sid->empty())return 2;
 SidFragmentSourcePool pool;auto source=pool.intern(clip.sid);if(!source)return 54;
 std::vector<SidFragment> clips(1000,clip);
 for(auto& f:clips){f.sid=pool.intern(std::make_shared<const SidFragmentBytes>(*clip.sid));if(f.sid!=source)return 55;}
 if(pool.bytes()!=clip.sid->size())return 56;
 // A 32 KiB program repeated 1000 times exceeds the former 16 MiB budget.
 SidFragmentSourcePool largePool;const auto large=std::make_shared<const SidFragmentBytes>(32768,42);
 for(int i=0;i<1000;++i)if(largePool.intern(std::make_shared<const SidFragmentBytes>(*large))==nullptr)return 57;
 if(largePool.bytes()!=32768)return 58;
 std::cout<<"1000 slices, nearest navigation and shared SID source: OK\n";
 clip.name="Test phrase";clip.startSeconds=.125;clip.endSeconds=.375;
 if(clip.matches(60)||!clip.setMapping(60,0,127)||!clip.matches(0)||!clip.matches(127)||clip.setMapping(60,100,10))return 3;
 for(double sr:{44100.,48000.,96000.})for(float tempo:{0.f,50.f}){
  clip.mix[sidTempoIndex]=tempo;clip.mix[4]=-35;clip.mix[11]=1;clip.mix[33]=4.25f;clip.mix[34]=10;clip.mix[39]=20;clip.mix[41]=35;clip.mix[44]=1;clip.mix[45]=70;clip.mix[46]=120;clip.mix[sidOutputFirst]=2;clip.mix[sidDelayOutputIndex]=3;
  const auto saved=clip.mix;
  auto reference=std::make_unique<SidOfflineRender>(*clip.sid,sr,clip.subsong,clip.mix,clip.referenceHostBpm);
  const auto start=std::uint64_t(std::llround(clip.startSeconds*sr/reference->playbackRate()));
  const auto end=std::uint64_t(std::llround(clip.endSeconds*sr/reference->playbackRate()));
  SidOfflineRender::AudioBlock expected{},actual{};
  for(std::uint64_t pos=0;pos<start;){const int n=int(std::min<std::uint64_t>(start-pos,256));if(!reference->renderBuses(expected,n))return 4;pos+=n;}
  PreparedSidFragment fragment(clip,sr);if(fragment.remaining()!=end-start)return 5;
  double energy=0;
  while(fragment.remaining()){
   const int n=int(std::min<std::uint64_t>(fragment.remaining(),256));if(fragment.render(actual,256)!=n||!reference->renderBuses(expected,n))return 6;
   for(int c=0;c<14;++c){for(int i=0;i<n;++i){if(actual[c][i]!=expected[c][i])return 7;energy+=double(actual[c][i])*actual[c][i];}for(int i=n;i<256;++i)if(actual[c][i]!=0)return 8;}
  }
  if(energy<.001||fragment.render(actual,256)!=0||clip.mix!=saved)return 9;
  std::cout<<sr<<" Hz, tempo "<<tempo<<": exact six-bus excerpt, no mutation, no stored PCM\n";
 }
 // Cancellation during pre-roll and independent pitch transposition.
 bool cancelled=false;try{PreparedSidFragment c(clip,48000.,-1,[]{return true;});}catch(const std::runtime_error&){cancelled=true;}
 if(!cancelled)return 11;
 clip.mix[sidTempoIndex]=0;clip.mix[sidSpeedIndex]=0;clip.transpose=0;
 PreparedSidFragment base(clip,48000.,60),transposed(clip,48000.,72);
 SidOfflineRender::AudioBlock a{},b{};if(base.remaining()!=transposed.remaining()||base.render(a,256)!=256||transposed.render(b,256)!=256)return 12;
 if(a==b)return 13;
 PreparedSidFragment edit(clip,48000.);
 if(edit.render(a,256)!=256)return 32;
 edit.updateEnd(.5);if(edit.remaining()!=std::llround((.5-clip.startSeconds)*48000.)-256)return 33;
 edit.updateEnd(.13);if(edit.remaining()!=0)return 34;
 edit.updateEnd(.375);if(edit.remaining()!=std::llround((.375-clip.startSeconds)*48000.)-256)return 35;
 std::cout<<"Cancellation and MIDI pitch without duration change: OK\n";
 // Live edits must change the active voice without a new preparation, and
 // preserve its source-time position even when tempo and routing change.
 for(double sr:{44100.,48000.,96000.}){
  SidFragment liveClip;liveClip.sid=clip.sid;liveClip.startSeconds=.125;liveClip.endSeconds=1.5;
  PreparedSidFragment voice(liveClip,sr,60),control(liveClip,sr,60);
  SidOfflineRender::AudioBlock x{},y{};
  if(voice.render(x,256)!=256||control.render(y,256)!=256||x!=y)return 60;
  const double pos=voice.positionSeconds();
  liveClip.mix[45]=0;voice.updateControls(liveClip);
  if(voice.positionSeconds()!=pos||voice.render(x,256)!=256)return 61;
  for(const auto& ch:x)for(float v:ch)if(v!=0)return 62;
  if(control.render(y,256)!=256)return 63;
  liveClip.mix[45]=100;voice.updateControls(liveClip);
  if(voice.render(x,256)!=256||control.render(y,256)!=256||x!=y)return 64;
  // Pitch changes the waveform without changing source time or resetting phase.
  const double beforePitch=voice.positionSeconds();liveClip.transpose=12;voice.updateControls(liveClip);
  if(voice.positionSeconds()!=beforePitch||voice.render(x,256)!=256||control.render(y,256)!=256||x==y)return 65;
  if(std::abs(voice.positionSeconds()-control.positionSeconds())>1e-10)return 66;
  liveClip.mix[sidTempoIndex]=100;voice.updateControls(liveClip);
  const double beforeRate=voice.positionSeconds();
  for(int j=0;j<4;++j)if(voice.render(x,256)!=256)return 67;
  const double advance=(voice.positionSeconds()-beforeRate)*sr;
  if(advance<1960||advance>2048.01)return 68; // short old-rate queue is retained
  // All dry sources move together. Drain any queued samples at old routing.
  for(unsigned j=0;j<5;++j)liveClip.mix[sidOutputFirst+j]=5;
  const double beforeRoute=voice.positionSeconds();voice.updateControls(liveClip);
  if(voice.positionSeconds()!=beforeRoute||voice.render(x,256)!=256||voice.render(x,256)!=256)return 69;
  double routedEnergy=0.;for(int i=0;i<256;++i){for(int c=0;c<10;++c)if(x[c][i]!=0)return 70;routedEnergy+=x[10][i]*x[10][i]+x[11][i]*x[11][i];}
  if(routedEnergy<.001)return 71;
  liveClip.endSeconds=voice.positionSeconds()+.025;voice.updateControls(liveClip);
  auto remaining=voice.remaining();if(std::abs(double(remaining)-sr*.025/2.)>1)return 72;
  while(voice.remaining())if(voice.render(x,256)<=0)return 73;
  if(std::abs(voice.positionSeconds()-liveClip.endSeconds)>2./sr)return 74;
  std::cout<<sr<<" Hz: live master, pitch, tempo, routing and End without retrigger: OK\n";
 }
 // Live MIDI pitch changes on a prepared register trace without re-running
 // the C64 or changing time. Rewind restores the capture for another note.
 SidFragment chromatic;chromatic.trace=captureSidTraces(*clip.sid,48000.,clip.subsong,chromatic.mix,120.,{{.125,.375}}).front();
 chromatic.traceStart=chromatic.startSeconds=.125;chromatic.endSeconds=.125+double(chromatic.trace->cycles)/chromatic.trace->initial.clock;
 PreparedSidFragment voice(chromatic,48000.,60),reference(chromatic,48000.,60);
 if(voice.render(a,256)!=256||reference.render(b,256)!=256||a!=b)return 76;
 const double start=voice.positionSeconds();voice.setMidiPitch(72.5);voice.updateControls(chromatic);
 if(voice.positionSeconds()!=start||voice.render(a,256)!=256||reference.render(b,256)!=256||a==b||std::abs(voice.positionSeconds()-reference.positionSeconds())>1e-10)return 77;
 voice.setMidiPitch(60);if(!voice.rewindCaptured(chromatic))return 78;
 PreparedSidFragment fresh(chromatic,48000.,60);
 if(voice.render(a,256)!=256||fresh.render(b,256)!=256||a!=b)return 79;
 std::cout<<"Captured chromatic pitch, fractional pitch and prepared retrigger: OK\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 10;}
