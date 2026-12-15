// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFragment.h"
#include "../Source/SidFragmentArrangement.h"
#include "../Source/SidFragmentControls.h"
#include "../Source/SidFragmentTempoContinuity.h"
#include "../Source/SidFragmentBpm.h"
#include "../Source/DualSidSynth.h"
#include "../Source/SidCaptureRegions.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
using namespace biscot;
int main(int argc,char** argv)try{
 if(argc!=2){std::cerr<<"Usage: SidFragmentTest <SID file>\n";return 1;}
 // Keep the large prepared voices off the thread stack, just as in the plugin.
 // MSVC executables normally start with only 1 MiB of reserved stack.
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
 for(unsigned chip=0;chip<sidMaxChips;++chip)for(unsigned op=0;op<3;++op){const int id=fragmentNoiseFollowId(op,chip);if(!fragmentNoiseFollowControl(id)||!fragmentLocalId(id)||dualLocalControl(id)||dualSecondParameter(id)||id<fragmentMixBase+int(sidPlayerParameters.size()))return 80;}
 std::array<unsigned,3> rows{};for(size_t i=0;i<sidPlayerParameters.size();++i)if(fragmentBaseMix(i)){const auto group=fragmentGroup(i);if(group>=1&&group<=3)++rows[size_t(group-1)];}if(rows[0]!=rows[1]||rows[1]!=rows[2])return 81;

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
  auto fragmentStorage=std::make_unique<PreparedSidFragment>(clip,sr);auto& fragment=*fragmentStorage;if(fragment.remaining()!=end-start)return 5;
  double energy=0;
  while(fragment.remaining()){
   const int n=int(std::min<std::uint64_t>(fragment.remaining(),256));if(fragment.render(actual,256)!=n||!reference->renderBuses(expected,n))return 6;
   for(int c=0;c<14;++c){for(int i=0;i<n;++i){if(actual[c][i]!=expected[c][i])return 7;energy+=double(actual[c][i])*actual[c][i];}for(int i=n;i<256;++i)if(actual[c][i]!=0)return 8;}
  }
  if(energy<.001||fragment.render(actual,256)!=0||clip.mix!=saved)return 9;
  std::cout<<sr<<" Hz, tempo "<<tempo<<": exact six-bus excerpt, no mutation, no stored PCM\n";
 }
 // Cancellation during pre-roll and independent pitch transposition.
 bool cancelled=false;try{auto c=std::make_unique<PreparedSidFragment>(clip,48000.,-1,[]{return true;});}catch(const std::runtime_error&){cancelled=true;}
 if(!cancelled)return 11;
 clip.mix[sidTempoIndex]=0;clip.mix[sidSpeedIndex]=0;clip.transpose=0;
 auto baseStorage=std::make_unique<PreparedSidFragment>(clip,48000.,60);auto& base=*baseStorage; auto transposedStorage=std::make_unique<PreparedSidFragment>(clip,48000.,72);auto& transposed=*transposedStorage;
 SidOfflineRender::AudioBlock a{},b{};if(base.remaining()!=transposed.remaining()||base.render(a,256)!=256||transposed.render(b,256)!=256)return 12;
 if(a==b)return 13;
 auto editStorage=std::make_unique<PreparedSidFragment>(clip,48000.);auto& edit=*editStorage;
 if(edit.render(a,256)!=256)return 32;
 edit.updateEnd(.5);if(edit.remaining()!=std::llround((.5-clip.startSeconds)*48000.)-256)return 33;
 edit.updateEnd(.13);if(edit.remaining()!=0)return 34;
 edit.updateEnd(.375);if(edit.remaining()!=std::llround((.375-clip.startSeconds)*48000.)-256)return 35;
 std::cout<<"Cancellation and MIDI pitch without duration change: OK\n";
 // Live edits must change the active voice without a new preparation, and
 // preserve its source-time position even when tempo and routing change.
 for(double sr:{44100.,48000.,96000.}){
  SidFragment liveClip;liveClip.sid=clip.sid;liveClip.startSeconds=.125;liveClip.endSeconds=1.5;
  auto voiceStorage=std::make_unique<PreparedSidFragment>(liveClip,sr,60);auto& voice=*voiceStorage; auto controlStorage=std::make_unique<PreparedSidFragment>(liveClip,sr,60);auto& control=*controlStorage;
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
 auto voiceStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& voice=*voiceStorage; auto referenceStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& reference=*referenceStorage;
 if(voice.render(a,256)!=256||reference.render(b,256)!=256||a!=b)return 76;
 const double start=voice.positionSeconds();voice.setMidiPitch(72.5);voice.updateControls(chromatic);
 if(voice.positionSeconds()!=start||voice.render(a,256)!=256||reference.render(b,256)!=256||a==b||std::abs(voice.positionSeconds()-reference.positionSeconds())>1e-10)return 77;
 voice.setMidiPitch(60);if(!voice.rewindCaptured(chromatic))return 78;
 auto freshStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& fresh=*freshStorage;
 if(voice.render(a,256)!=256||fresh.render(b,256)!=256||a!=b)return 79;
 std::cout<<"Captured chromatic pitch, fractional pitch and prepared retrigger: OK\n";
 // Fragment-local LFO parameters use disjoint IDs and are neutral by default.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned l=0;l<3;++l)for(unsigned f=0;f<fragmentLfoFields;++f){const int id=fragmentLfoId(l,f,c);if(!fragmentLocalId(id)||dualLocalControl(id)||dualSecondParameter(id)||fragmentLfoPage(id)!=l||fragmentLfoForChip(fragmentLfoId(l,f),c)!=id||fragmentLfoDefs[size_t(id-fragmentLfoBase)].index!=id)return 82;}
 for(const auto& cfg:chromatic.modulation)if(cfg.used())return 83;
 SidFragment mod=chromatic;mod.modulation[0].values[0]=1;mod.modulation[0].values[1]=32;mod.modulation[0].values[2]=0;mod.modulation[0].values[11]=12;
 auto modVoiceStorage=std::make_unique<PreparedSidFragment>(mod,48000.,60);auto& modVoice=*modVoiceStorage; auto plainStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& plain=*plainStorage; auto splitStorage=std::make_unique<PreparedSidFragment>(mod,48000.,60);auto& split=*splitStorage;
 if(modVoice.render(a,256)!=256||plain.render(b,256)!=256||a==b||std::abs(modVoice.positionSeconds()-plain.positionSeconds())>1e-10)return 84;
 // A varying host block size does not restart the LFO clock.
 for(int off=0;off<256;){const int n=std::min(23,256-off);if(split.render(b,n)!=n)return 85;for(size_t c=0;c<a.size();++c)for(int j=0;j<n;++j)if(a[c][off+j]!=b[c][j])return 86;off+=n;}
 // Modulation is non-destructive and edits never rewind the source.
 const auto savedMix=mod.mix;const auto before=modVoice.positionSeconds();mod.modulation[0].values[11]=0;modVoice.updateControls(mod);if(modVoice.positionSeconds()!=before||mod.mix!=savedMix||modVoice.render(a,256)!=256)return 87;
 // Each destination is independent; two chips and three operators do not share LFO state.
 SidFragmentLfoConfig cfg;cfg.values[0]=1;cfg.values[1]=32;cfg.values[2]=0;cfg.values[31]=12;cfg.values[32]=.5f;cfg.values[33]=.7f;cfg.values[34]=.8f;cfg.values[35]=40;cfg.values[36]=-20;
 SidFragmentLfoState one,two;one.trigger(cfg);one.advance(cfg,120,48000,16);const auto m=one.modulation(cfg),z=two.modulation(cfg);
 if(m.noisePitch[0]==0||m.density[0]==0||m.shape[0]==0||m.periodicity[0]==0||m.duty[0]==0||m.noiseVolume[0]==0||m.noisePitch[1]!=0||z.noisePitch[0]!=0)return 88;
 std::cout<<"Fragment LFO IDs, audio pitch modulation, block partition invariance and independent noise depths: OK\n";
 // The new virtual controls are independently persisted per chip and remain neutral.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned j=0;j<fragmentEnvStride;++j){const int id=fragmentEnvId(j,c);const auto& d=fragmentEnvDefs[size_t(id-fragmentEnvBase)];if(!fragmentLocalId(id)||fragmentLfoControl(id)||dualLocalControl(id)||dualSecondParameter(id)||fragmentEnvForChip(fragmentEnvId(j),c)!=id||fragmentEnvField(chromatic.envelopes[c],j)!=d.initial)return 89;}
 for(const auto& e:chromatic.envelopes)if(e.used())return 90;
 SidFragment articulated=chromatic;articulated.envelopes[0].voice[0].env.mode=2;articulated.envelopes[0].voice[0].env.attack=.1f;
 auto shapedStorage=std::make_unique<PreparedSidFragment>(articulated,48000.,60);auto& shaped=*shapedStorage; auto unchangedStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& unchanged=*unchangedStorage; auto partitionedStorage=std::make_unique<PreparedSidFragment>(articulated,48000.,60);auto& partitioned=*partitionedStorage;
 if(shaped.render(a,256)!=256||unchanged.render(b,256)!=256||a==b||shaped.positionSeconds()!=unchanged.positionSeconds())return 91;
 for(int off=0;off<256;){const int n=std::min(23,256-off);if(partitioned.render(b,n)!=n)return 92;for(size_t c=0;c<a.size();++c)for(int j=0;j<n;++j)if(a[c][off+j]!=b[c][j])return 93;off+=n;}
 if(!shaped.rewindCaptured(articulated)||shaped.render(b,256)!=256||a!=b)return 94;
 std::cout<<"Fragment AHDSR IDs, live audio, block partition and deterministic rewind: OK\n";
 // Cross routes are per chip and use a separate append-only bank.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned j=0;j<fragmentCrossStride;++j){const int id=fragmentCrossId(j,c);if(!fragmentLocalId(id)||fragmentLfoControl(id)||fragmentEnvControl(id)||dualSecondParameter(id)||fragmentCrossDefs[size_t(id-fragmentCrossBase)].index!=id)return 95;}
 SidFragment cross=chromatic;cross.modulation[0].cross={1,2,.8f,1,11,.7f,0,0,0};cross.modulation[0].values[1]=32;
 auto crossVoiceStorage=std::make_unique<PreparedSidFragment>(cross,48000.,60);auto& crossVoice=*crossVoiceStorage; auto noCrossStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& noCross=*noCrossStorage;
 if(crossVoice.render(a,256)!=256||noCross.render(b,256)!=256||a==b||crossVoice.positionSeconds()!=noCross.positionSeconds())return 96;
 SidFragmentLfoState routes;routes.lfos[0].output=.5;const auto route=routes.modulation(cross.modulation[0]);if(std::abs(route.pitch[0]-9.6)>1e-5||std::abs(route.resonance-.35)>1e-5||route.pitch[1]!=0)return 97;
 // Compare musical clock output with uneven block partitions and modes.
 for(int mode=1;mode<=5;++mode){SidFragmentArpConfig cfg;cfg.values[0]=float(mode);SidFragmentArp arp;arp.keys.add(67);arp.keys.add(60);arp.keys.add(64);std::vector<int> notes;
  for(int n=0;n<24000;){int k=arp.begin(cfg,120,48000,std::min(333,24000-n),60);if(k<=0)return 98;if(notes.empty()||notes.back()!=int(arp.pitch))notes.push_back(int(arp.pitch));arp.advance(cfg,48000,k);n+=k;}
  if(mode==1&&notes!=std::vector<int>{60,64,67,60})return 99;
  if(mode==2&&notes!=std::vector<int>{67,64,60,67})return 100;
  if(mode==3&&notes!=std::vector<int>{60,64,67,64})return 101;
  if(mode==4&&notes!=std::vector<int>{67,60,64,67})return 102;
 }
 std::cout<<"Fragment cross LFO audio, isolated targets and arp clock: OK\n";
 // Completed subslices are adjacent, non-overlapping and remember selection.
 auto bank=std::make_shared<SidFragmentSubslices>();const double begin=chromatic.startSeconds;
 if(!bank->begin(begin,begin,chromatic.endSeconds)||!bank->finish(begin+.08,begin,chromatic.endSeconds)||!bank->begin(begin+.08,begin,chromatic.endSeconds)||!bank->finish(begin+.16,begin,chromatic.endSeconds))return 103;
 if(bank->begin(begin+.04,begin,chromatic.endSeconds)||!bank->navigate(-1)||bank->navigate(-1)||!bank->recall()||bank->selected!=0)return 104;
 if(bank->boundary(true,begin+.10,begin,chromatic.endSeconds))return 105;
 SidFragment markerOnly=chromatic;markerOnly.subslices=bank;auto neutralStorage=std::make_unique<PreparedSidFragment>(markerOnly,48000.,60);auto& neutral=*neutralStorage; auto neutralRefStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& neutralRef=*neutralRefStorage;
 if(neutral.render(a,256)!=256||neutralRef.render(b,256)!=256||a!=b)return 106;
 // A new local pitch lane changes the generated audio, not the trace, and
 // the result stays independent of audio callback partitioning.
 auto lanes=std::make_shared<SidFragmentSubslices>(*bank);fragmentPutLane(*lanes->current(),{1009,12.f,0.f,1});SidFragment local=chromatic;local.subslices=lanes;
 auto localVoiceStorage=std::make_unique<PreparedSidFragment>(local,48000.,60);auto& localVoice=*localVoiceStorage; auto localSplitStorage=std::make_unique<PreparedSidFragment>(local,48000.,60);auto& localSplit=*localSplitStorage; auto localPlainStorage=std::make_unique<PreparedSidFragment>(chromatic,48000.,60);auto& localPlain=*localPlainStorage;
 if(localVoice.render(a,256)!=256||localPlain.render(b,256)!=256||a==b||bank->hasLanes())return 107;
 for(int off=0;off<256;){const int n=std::min(23,256-off);if(localSplit.render(b,n)!=n)return 108;for(size_t c=0;c<a.size();++c)for(int j=0;j<n;++j)if(a[c][off+j]!=b[c][j])return 109;off+=n;}
 if(!localVoice.rewindCaptured(local)||localVoice.render(b,256)!=256||a!=b)return 110;
 std::cout<<"Subslice boundary/recall, neutral markers, local pitch audio, partition and rewind: OK\n";
 // DAW tempo changes are live even without LFOs; never reset source position.
 auto sync=std::make_unique<SidFragment>(chromatic);sync->mix[sidTempoSyncIndex]=1;sync->mix[sidSourceBpmIndex]=120;
 auto tempoVoice=std::make_unique<PreparedSidFragment>(*sync,48000.,60);
 if(tempoVoice->render(a,256)!=256)return 111;
 double anchor=tempoVoice->positionSeconds();tempoVoice->setModulationTempo(180);tempoVoice->updateControls(*sync);
 if(tempoVoice->positionSeconds()!=anchor||tempoVoice->render(a,256)!=256||std::abs((tempoVoice->positionSeconds()-anchor)*48000.-384)>8)return 112;
 if(!tempoVoice->rewindCaptured(*sync))return 113;
 anchor=tempoVoice->positionSeconds();if(tempoVoice->render(a,256)!=256||std::abs((tempoVoice->positionSeconds()-anchor)*48000.-384)>8)return 114;
 sync->mix[sidTempoSyncIndex]=0;tempoVoice->setModulationTempo(90);tempoVoice->updateControls(*sync);anchor=tempoVoice->positionSeconds();
 if(tempoVoice->render(a,256)!=256||std::abs((tempoVoice->positionSeconds()-anchor)*48000.-256)>8)return 115;
 // Dense, irregular host BPM ramp: integrate the existing source cursor,
 // never restart it, and obtain identical sound for different render sizes.
 {
  auto ramp=std::make_unique<SidFragment>(chromatic);ramp->mix[sidTempoSyncIndex]=1;ramp->mix[sidSourceBpmIndex]=120;
  auto continuous=std::make_unique<PreparedSidFragment>(*ramp,48000.,60),partitioned=std::make_unique<PreparedSidFragment>(*ramp,48000.,60);
  double expected=continuous->positionSeconds()*48000.;
  for(int block=0;block<96;++block){
   const double bpm=block<48?70.+block*2.7:200.-(block-48)*2.1;
   const int n=31+(block%5)*7;const double before=continuous->positionSeconds();
   continuous->setModulationTempo(bpm);continuous->updateControls(*ramp);
   partitioned->setModulationTempo(bpm);partitioned->updateControls(*ramp);
   if(continuous->positionSeconds()!=before||continuous->render(a,n)!=n)return 145;
   expected+=n*sidPlaybackRates(ramp->mix[sidSpeedIndex],ramp->mix[sidTempoIndex],true,bpm,120.).clock;
   if(continuous->positionSeconds()<=before||std::abs(continuous->positionSeconds()*48000.-expected)>4.)return 146;
   for(int off=0;off<n;){const int part=std::min(n-off,13);if(partitioned->render(b,part)!=part)return 147;for(size_t c=0;c<a.size();++c)for(int j=0;j<part;++j)if(a[c][off+j]!=b[c][j])return 148;off+=part;}
  }
  SidFragmentTempoBoundary matched;matched.noteOff(true);matched.noteOn(true);if(!matched.continuation())return 149;
  SidFragmentTempoBoundary other;other.noteOff(true);other.noteOn(false);if(other.continuation())return 150;
  SidFragmentTempoBoundary single;single.noteOn(true);if(single.continuation())return 151;
  SidFragmentTempoBoundary panic;panic.noteOff(true);panic.invalidate();panic.noteOn(true);if(panic.continuation())return 152;
  SidFragmentTempoBoundary extra;extra.noteOff(true);extra.noteOn(true);extra.noteOn(true);if(extra.continuation())return 153;
 }
 std::cout<<"96 BPM changes: continuous source cursor, partition-identical audio, conservative MIDI chase policy: OK\n";
 // Key Follow remains independent for each chip and automatable locally.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op){const int id=fragmentKeyFollowId(op,c);FragmentLaneSpec lane;if(!fragmentLocalId(id)||fragmentNoiseFollowControl(id)||!fragmentLaneSpec(id,lane)||!lane.discrete)return 116;fragmentLaneAssign(*sync,id,1);if(fragmentLaneGlobal(*sync,id)!=1)return 117;}
 sync->mix[29]=1; // disable the separate Digi output for this tonal comparison
 auto fixedA=std::make_unique<PreparedSidFragment>(*sync,48000.,60);auto fixedB=std::make_unique<PreparedSidFragment>(*sync,48000.,72);
 if(fixedA->render(a,256)!=256||fixedB->render(b,256)!=256||a!=b)return 118;
 // None is an additional choice without changing stored Original/other indices.
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op){const size_t index=sidChipParameter(sidVoiceIndex(op)+7,c);FragmentLaneSpec lane;if(!fragmentLaneSpec(fragmentMixBase+int(index),lane)||lane.low!=-1||!lane.discrete)return 119;sync->mix[index]=-1;}
 auto none=std::make_unique<PreparedSidFragment>(*sync,48000.,60);if(none->render(a,256)!=256)return 120;
 auto muted=std::make_unique<SidFragment>(*sync);for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op){muted->mix[sidChipParameter(sidVoiceIndex(op)+7,c)]=0;muted->mix[sidChipParameter(sidVoiceIndex(op)+1,c)]=1;}
 auto muteVoice=std::make_unique<PreparedSidFragment>(*muted,48000.,60);if(muteVoice->render(b,256)!=256||a!=b)return 121;
 // A replacement may suppress the selected original mask without silencing other masks.
 SidWaveReplacementMap replace{};replace[1]=16;if(sidReplaceWave(1,replace)!=16||sidReplaceWave(2,replace)!=2)return 122;
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op)for(unsigned mask=1;mask<16;++mask){const auto index=sidChipParameter(sidWaveReplaceIndex(op,mask),c);FragmentLaneSpec lane;if(!fragmentLaneSpec(fragmentMixBase+int(index),lane)||lane.low!=-1||!lane.discrete)return 123;}
 // Noise can still track MIDI while the tonal oscillator stays fixed.
 auto noise=std::make_unique<SidFragment>(chromatic);noise->keyFixed[0]=true;noise->mix[8]=8;noise->mix[11]=noise->mix[20]=noise->mix[29]=1;
 auto noiseA=std::make_unique<PreparedSidFragment>(*noise,48000.,60);auto noiseB=std::make_unique<PreparedSidFragment>(*noise,48000.,72);
 if(noiseA->render(a,256)!=256||noiseB->render(b,256)!=256||a==b)return 124;
 noise->noiseFixed[0]=true;noiseA=std::make_unique<PreparedSidFragment>(*noise,48000.,60);noiseB=std::make_unique<PreparedSidFragment>(*noise,48000.,72);
 if(noiseA->render(a,256)!=256||noiseB->render(b,256)!=256||a!=b)return 125;
 std::cout<<"DAW BPM live, loop rewind, per-operator key follow and waveform None: OK\n";
 // A third Key Follow mode fixes the actual oscillator note, not just MIDI transpose.
 auto absolute=std::make_unique<SidFragment>(chromatic);absolute->mix[29]=1;
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned op=0;op<3;++op){const int id=fragmentFixedNoteId(op,c);FragmentLaneSpec lane;if(!fragmentLocalId(id)||!fragmentLaneSpec(id,lane)||!lane.discrete||lane.low!=0||lane.high!=127||dualLocalControl(id)||dualSecondParameter(id))return 126;fragmentLaneAssign(*absolute,id,69);fragmentLaneAssign(*absolute,fragmentKeyFollowId(op,c),2);if(fragmentLaneGlobal(*absolute,id)!=69||fragmentLaneGlobal(*absolute,fragmentKeyFollowId(op,c))!=2||absolute->fixedFrequencies()[c*3+op]!=440.)return 127;}
 absolute->noiseFixed.fill(true);
 auto absoluteA=std::make_unique<PreparedSidFragment>(*absolute,48000.,60),absoluteB=std::make_unique<PreparedSidFragment>(*absolute,48000.,72);
 if(absoluteA->render(a,256)!=256||absoluteB->render(b,256)!=256||a!=b)return 128;
 absolute->fixedNote[0]=81;absoluteB=std::make_unique<PreparedSidFragment>(*absolute,48000.,60);
 if(absoluteB->render(b,256)!=256||a==b)return 129;
 auto looped=std::make_unique<SidFragment>(chromatic);looped->loopStart=looped->startSeconds+.050;looped->loopEnd=looped->startSeconds+.100;
 auto loopVoice=std::make_unique<PreparedSidFragment>(*looped,48000.,60);loopVoice->setLooping(true);
 auto untilEnd=[&](PreparedSidFragment& v){int count=0;while(v.remaining()){const int n=v.render(a,256);if(n<=0||count>48000)return -1;count+=n;}return count;};
 if(untilEnd(*loopVoice)!=4800||!loopVoice->rewindSustain(*looped,looped->startSeconds,looped->endSeconds)||std::abs(loopVoice->positionSeconds()-looped->loopStart)>1./48000.||untilEnd(*loopVoice)!=2400)return 130;
 if(!loopVoice->rewindCaptured(*looped)||std::abs(loopVoice->positionSeconds()-looped->startSeconds)>1./48000.)return 131;
 loopVoice->setLooping(false);if(untilEnd(*loopVoice)<11000)return 132;
 auto bounds=fragmentLoopBounds(1.,2.,-1.,-1.);if(bounds[0]!=1.||bounds[1]!=2.)return 133;
 double ls=-1.,le=-1.;if(!editFragmentLoop(1.,2.,ls,le,false,1.3)||!editFragmentLoop(1.,2.,ls,le,true,1.1)||le<ls+.001-1.e-9)return 134;
 std::cout<<"Absolute note, separate intro/sustain loop, release tail and boundary clamp: OK\n";

 // Rearrangement must preserve the digital source snapshot, curve and loops.
 auto arrangement=std::make_unique<SidFragment>(chromatic);
 const auto originalTrace=arrangement->trace;const double originalLength=arrangement->endSeconds-arrangement->startSeconds;
 if(!fragmentSelectDivision(*arrangement,2)||arrangement->subslices->regions.size()!=4)return 140;
 auto markers2=std::make_shared<SidFragmentSubslices>(*arrangement->subslices);
 auto& region=markers2->regions[0];region.loopStart=region.start+(region.end-region.start)*.25;region.loopEnd=region.end;
 fragmentPutLane(region,{1009,0,12,2});arrangement->subslices=markers2;
 if(!fragmentSelectDivision(*arrangement,16)||arrangement->subslices->regions.size()!=32||!fragmentSelectDivision(*arrangement,2)||arrangement->subslices!=markers2)return 141;
 const auto subClip=fragmentCopySubslice(*arrangement);const auto a0=region.start,b0=region.end;
 if(!fragmentReplaceRange(*arrangement,a0,b0,nullptr,true)||arrangement->trace->cycles!=originalTrace->cycles||arrangement->trace->resets.empty())return 142;
 if(!fragmentReplaceRange(*arrangement,a0,b0,&subClip,false)||arrangement->subslices->regions.size()!=4||arrangement->subslices->current()->lanes.size()!=1)return 143;
 if(std::abs(arrangement->subslices->current()->loopStart-region.loopStart)>2.e-6)return 144;
 auto joined=arrangement->trace;auto encoded=encodeSidTrace(*joined);const auto decoded=decodeSidTrace(encoded.data(),encoded.size());
 if(!decoded||encodeSidTrace(*decoded)!=encoded||decoded->resets.size()!=joined->resets.size())return 145;
 auto fast=std::make_unique<SidTraceSession>(joined,48000.,0),slow=std::make_unique<SidTraceSession>(decoded,48000.,0);fast->resetTrace();slow->resetTrace();
 std::vector<float> aa(48000),bb(48000);fast->render(aa.data(),nullptr,int(aa.size()),1.f);slow->render<false>(bb.data(),nullptr,int(bb.size()),1.f);if(aa!=bb)return 146;
 if(!fragmentReplaceRange(*arrangement,a0,a0,&subClip,false)||std::abs(arrangement->endSeconds-arrangement->startSeconds-originalLength-subClip.seconds)>2.e-6)return 147;
 const auto inserted=arrangement->subslices->current();if(!inserted)return 148;const double ca=inserted->start,cb=inserted->end;
 if(!fragmentReplaceRange(*arrangement,ca,cb,nullptr,false)||std::abs(arrangement->endSeconds-arrangement->startSeconds-originalLength)>2.e-6)return 149;
 if(!fragmentSelectDivision(*arrangement,16)||arrangement->trace!=originalTrace||!fragmentSelectDivision(*arrangement,2)||arrangement->trace==originalTrace)return 150;
 auto odd=std::make_unique<SidFragment>(chromatic);if(!fragmentSelectDivision(*odd,3))return 151;
 if(!fragmentMoveSubslice(*odd,1)||odd->subslices->selected!=1||!fragmentMoveSubslice(*odd,-1)||odd->subslices->selected!=0)return 152;
 for(size_t i=1;i<odd->subslices->regions.size();++i)if(odd->subslices->regions[i].start<odd->subslices->regions[i-1].end-1.e-9)return 153;
 if(std::abs(odd->endSeconds-chromatic.endSeconds)>2.e-6)return 154;
 std::cout<<"Subslice division banks, cut/insert/overwrite/move, loops, serialized state and fast/reference trace render: OK\n";
 // The order selector is editor-only, never a subslice automation lane.
 FragmentLaneSpec orderLane;if(!fragmentLocalId(fragmentOrderId)||fragmentLaneSpec(fragmentOrderId,orderLane)||dualLocalControl(fragmentOrderId)||dualSecondParameter(fragmentOrderId))return 155;
 FragmentOrderSequence seq;seq.begin(FragmentOrder::reverse,4);for(int i=3;i>=0;--i)if(seq.next()!=i)return 156;if(seq.hasNext())return 157;
 seq.begin(FragmentOrder::pendulum,4);for(int i:{0,1,2,3,2,1})if(seq.next()!=i)return 158;if(seq.hasNext())return 159;
 int last=-1;for(int pass=0;pass<40;++pass){seq.begin(FragmentOrder::randomNoRepeat,4);unsigned seen=0;for(int j=0;j<4;++j){int k=seq.next();if(k<0||k>3||(seen&(1u<<k))||k==last)return 160;seen|=1u<<k;last=k;}if(seen!=15||seq.hasNext())return 161;}
 bool repeated=false;for(int pass=0;pass<40;++pass){seq.begin(FragmentOrder::random,4);unsigned seen=0;for(int j=0;j<4;++j){int k=seq.next();if(k<0||k>3)return 162;repeated|=(seen&(1u<<k))!=0;seen|=1u<<k;}}if(!repeated)return 163;
 auto orderedClip=std::make_unique<SidFragment>(chromatic);if(!fragmentSelectDivision(*orderedClip,2))return 164;
 auto orderedLanes=std::make_shared<SidFragmentSubslices>(*orderedClip->subslices);for(auto& r:orderedLanes->regions)fragmentPutLane(r,{1009,12,24,1});orderedClip->subslices=orderedLanes;
 auto withoutLanes=std::make_unique<SidFragment>(*orderedClip);auto emptyLanes=std::make_shared<SidFragmentSubslices>(*orderedLanes);for(auto& r:emptyLanes->regions)r.lanes.clear();withoutLanes->subslices=emptyLanes;
 for(auto mode:{FragmentOrder::reverse,FragmentOrder::pendulum,FragmentOrder::random,FragmentOrder::randomNoRepeat}){
  orderedClip->playbackOrder=withoutLanes->playbackOrder=mode;
  auto first=std::make_unique<PreparedSidFragment>(*orderedClip,48000.,60),second=std::make_unique<PreparedSidFragment>(*withoutLanes,48000.,60);
  if(mode==FragmentOrder::reverse&&std::abs(first->positionSeconds()-orderedLanes->regions.back().start)>1.e-8)return 165;
  int count=0;while(first->remaining()){const int n=first->render(a,256);if(n<=0||count>24000)return 166;count+=n;for(int off=0;off<n;){const int part=std::min(n-off,13);if(second->render(b,part)!=part)return 167;for(size_t c=0;c<a.size();++c)for(int j=0;j<part;++j)if(a[c][off+j]!=b[c][j])return 168;off+=part;}}
  const int expected=mode==FragmentOrder::pendulum?18000:12000;if(std::abs(count-expected)>8||second->remaining())return 169;
  if(!first->rewindCaptured(*orderedClip)||!first->remaining()||!first->advanceTo(orderedLanes->regions[1].start+.01)||std::abs(first->positionSeconds()-(orderedLanes->regions[1].start+.01))>2./48000.)return 170;
 }
 orderedClip->playbackOrder=withoutLanes->playbackOrder=FragmentOrder::forward;
 auto localOn=std::make_unique<PreparedSidFragment>(*orderedClip,48000.,60),localOff=std::make_unique<PreparedSidFragment>(*withoutLanes,48000.,60);
 if(localOn->render(a,256)!=256||localOff->render(b,256)!=256||a==b)return 171;
 std::cout<<"Subslice orders, shuffle bag, local automation bypass and return to Forward, block partition and seek: OK\n";
 // TEST32.35: no host-dependent recalc after calibration; exact beat
 // count and gate-based auto on a deterministic synthetic trace.
 auto calibration=std::make_unique<SidFragment>();auto pulse=std::make_shared<SidTrace>();pulse->initial.clock=1000000.;pulse->cycles=3840000;
 for(int beat=0;beat<8;++beat){pulse->events.push_back({std::uint64_t(beat)*480000,4,0x21});pulse->events.push_back({std::uint64_t(beat)*480000+100000,4,0x20});}
 calibration->trace=pulse;calibration->startSeconds=0.;calibration->endSeconds=3.84;calibration->bpmDetection=2;calibration->beats=8.;
 if(!calibrateFragmentBpm(*calibration,120.)||std::abs(calibration->mix[sidSourceBpmIndex]-125.)>.0001)return 172;
 calibration->bpmDetection=1;if(!calibrateFragmentBpm(*calibration,120.)||calibration->beats!=8.||std::abs(calibration->mix[sidSourceBpmIndex]-125.)>.0001)return 173;
 if(!fragmentSelectDivision(*calibration,256)||calibration->subslices->regions.size()!=512)return 174;
 for(size_t i=1;i<calibration->subslices->regions.size();++i)if(std::abs(calibration->subslices->regions[i].start-calibration->subslices->regions[i-1].end)>1.e-12)return 175;
 auto saved=calibration->subslices;if(!fragmentSelectDivision(*calibration,2)||!fragmentSelectDivision(*calibration,256)||calibration->subslices!=saved)return 176;
 calibration->playbackOrder=FragmentOrder::reverse;auto ready=std::make_unique<PreparedSidFragment>(*calibration,48000.,60);if(!ready->rewindCaptured(*calibration)||std::abs(ready->positionSeconds()-saved->regions.back().start)>1.e-8||ready->render(a,32)!=32)return 177;
 std::cout<<"512 subdivisions, calibration 125 BPM and preprepared reverse restart: OK\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 10;}
