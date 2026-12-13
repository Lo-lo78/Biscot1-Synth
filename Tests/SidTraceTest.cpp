// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../Source/SidFragment.h"
#include "../Source/SidLoopPreparation.h"
#include "../Source/SidTraceScrubCache.h"
#include "../Source/SidPlaylistClip.h"
#include <fstream>
#include <iostream>
#include <chrono>
using namespace biscot;
int main(int argc,char** argv) try{
 if(argc!=2)return 1;std::ifstream in(argv[1],std::ios::binary);SidFragmentBytes source((std::istreambuf_iterator<char>(in)),{});if(source.empty())return 2;
 SidFragment clip;clip.startSeconds=30.;clip.endSeconds=30.25;clip.traceStart=clip.startSeconds;
 const auto captured=captureSidTraces(source,48000.,0,clip.mix,120.,{{.125,.375},{30.,30.25}});
 if(captured.size()!=2)return 3;
 auto data=encodeSidTrace(*captured[1]);clip.trace=decodeSidTrace(data.data(),data.size());if(!clip.trace||clip.sid||clip.trace->cycles!=captured[1]->cycles)return 4;
 // A trace for the late slice has no program and no events from the first 30 s.
 if(clip.trace->cycles>250000||encodeSidTrace(*clip.trace)!=data)return 5;
 auto old=data;constexpr size_t holdOffset=4+8+33*4+32+8*8+42*8+4*8+4+1;constexpr size_t noiseOffset=holdOffset+60+2*10*8+28+1;if(old[3]=='9')old.erase(old.begin()+noiseOffset+49,old.begin()+noiseOffset+49+13);old[3]='6';old.erase(old.begin()+noiseOffset,old.begin()+noiseOffset+49);if(!decodeSidTrace(old.data(),old.size()))return 59;old[3]='5';old.erase(old.begin()+holdOffset+60+2*10*8+28);if(!decodeSidTrace(old.data(),old.size()))return 58;old[3]='4';old.erase(old.begin()+holdOffset+60+2*10*8,old.begin()+holdOffset+60+2*10*8+28);if(!decodeSidTrace(old.data(),old.size()))return 34;old[3]='3';old.erase(old.begin()+holdOffset+60,old.begin()+holdOffset+60+2*10*8);if(!decodeSidTrace(old.data(),old.size()))return 33;old[3]='2';old.erase(old.begin()+holdOffset,old.begin()+holdOffset+60);auto v2=decodeSidTrace(old.data(),old.size());if(!v2||v2->cycles!=clip.trace->cycles||v2->events.size()!=clip.trace->events.size())return 32;old[3]='1';constexpr size_t oldOutputEnd=4+8+33*4+32+8*8+36*8;old.erase(old.begin()+oldOutputEnd,old.begin()+oldOutputEnd+6*8);auto legacy=decodeSidTrace(old.data(),old.size());if(!legacy||legacy->cycles!=clip.trace->cycles||legacy->events.size()!=clip.trace->events.size())return 31;
 data.pop_back();if(decodeSidTrace(data.data(),data.size()))return 6;
 std::cout<<"Late capture at 30 s: "<<clip.trace->events.size()<<" events, "<<data.size()+1<<" bytes, no original SID\n";
 for(double sr:{44100.,48000.,96000.}){
  const auto t=std::chrono::steady_clock::now();PreparedSidFragment f(clip,sr,60);const auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
  if(f.remaining()!=std::llround(.25*sr))return 7;
  SidOfflineRender::AudioBlock first{},next{};if(f.render(first,256)!=256)return 8;double energy=0;for(auto v:first[0])energy+=v*v;if(energy<.001)return 9;
  if(!f.rewindCaptured(clip)||f.render(next,256)!=256||first!=next)return 10;
  clip.mix[45]=0;f.updateControls(clip);if(f.render(next,256)!=256)return 11;for(const auto& ch:next)for(auto v:ch)if(v!=0)return 12;
  clip.mix[45]=100;clip.mix[sidTempoIndex]=100;f.updateControls(clip);auto before=f.positionSeconds();if(f.render(next,256)!=256||std::abs((f.positionSeconds()-before)*sr-512)>2)return 13;
  clip.mix[sidTempoIndex]=0;std::cout<<sr<<" Hz: autonomous replay, loop and live edits OK, preparation "<<ms<<" ms\n";
 }
 // Trim within the captured region and rewind to the new loop point.
 clip.startSeconds=30.1;PreparedSidFragment trimmed(clip,48000.);SidOfflineRender::AudioBlock aa{},bb{};
 if(trimmed.render(aa,256)!=256||!trimmed.rewindCaptured(clip)||trimmed.render(bb,256)!=256||aa!=bb)return 21;
 bool cancelled=false;try{(void)captureSidTraces(source,48000.,0,clip.mix,120.,{{30.,30.25}},[]{return true;});}catch(const std::runtime_error&){cancelled=true;}if(!cancelled)return 22;
 // Verify actual time-stamped writes including fast volume DAC writes and gaps.
 auto chip=std::make_unique<SidRegisterSynth>();chip->prepare(985248.,48000.);SidTraceRecorder rec({{.01,.02},{.03,.04}},985248.);
 auto discard=[](const SidAudioFrame&){};rec.clock(*chip,9852,discard);
 for(unsigned i=0;i<64;++i){rec.write(*chip,24,std::uint8_t(i&15));chip->write(24,std::uint8_t(i&15));rec.clock(*chip,100,discard);}
 rec.clock(*chip,30000,discard);auto traces=rec.result();if(traces[0]->events.size()!=64||!traces[1]->events.empty())return 14;
 if(traces[0]->events[1].cycle!=100)return 15;
 std::cout<<"Cycle-timed Digi writes and excluded gaps OK\n";
 // A real 6510 program streams D418 at cycle rate every PAL frame.
 SidFragmentBytes sid(124,0);sid[0]='P';sid[1]='S';sid[2]='I';sid[3]='D';sid[5]=2;sid[7]=124;sid[8]=0x10;sid[10]=0x10;sid[12]=0x10;sid[13]=1;sid[15]=1;sid[17]=1;sid[119]=0x14;
 SidFragmentBytes code{0x60,0xa2,0x00,0xbd,0x20,0x10,0x8d,0x18,0xd4,0xa0,0x10,0x88,0xd0,0xfd,0xe8,0xe0,0x40,0xd0,0xf0,0x60};
 code.resize(32,0);for(int i=0;i<64;++i)code.push_back(std::uint8_t(std::lround(7.5+7.5*std::sin(i*.28))));sid.insert(sid.end(),code.begin(),code.end());
 SidFragment digi;digi.startSeconds=2.;digi.endSeconds=2.2;digi.traceStart=2.;digi.mix[28]=1000.;for(unsigned i=0;i<5;++i)digi.mix[sidOutputFirst+i]=5;
 auto ds=captureSidTraces(sid,48000.,0,digi.mix,120.,{{2.,2.2}});digi.trace=ds[0];if(digi.trace->events.size()<100)return 16;
 PreparedSidFragment voice(digi,48000.);SidOfflineRender::AudioBlock audio{};double energy=0;while(voice.remaining()){auto n=voice.render(audio,256);if(n<=0)return 17;for(int i=0;i<n;++i){for(unsigned c=0;c<10;++c)if(audio[c][i]!=0)return 18;energy+=audio[10][i]*audio[10][i];}}if(energy<.001)return 19;
 std::cout<<"Actual C64 volume-DAC program: "<<digi.trace->events.size()<<" events, autonomous Digi routing OK\n";
 // Temporary loop source must retain actual cycle-timed Digi events.
 for(double sr:{44100.,48000.,96000.}){
  const double start=2.,end=2.2;SidLoopPreparation prep(sid,1,{1,sr,start,end},digi.mix,120.);int steps=0;while(!prep.step())if(++steps>1000000)return 35;
  auto traces=prep.finish();if(traces.size()!=1||traces[0]->events.size()<100||std::abs(double(traces[0]->cycles)/traces[0]->initial.clock-(end-start))>2.e-6)return 36;
  auto reference=captureSidTraces(sid,sr,0,digi.mix,120.,{{start,end}});if(reference.size()!=1||reference[0]->events.size()!=traces[0]->events.size())return 37;
  for(size_t i=0;i<reference[0]->events.size();++i){const auto a=reference[0]->events[i],b=traces[0]->events[i];if(a.cycle!=b.cycle||a.address!=b.address||a.value!=b.value)return 38;}
  MultiSidTraceSession replay(traces,sr,1);replay.setVoice(3,10,false);replay.setDigiBoost(true);replay.setOutputRouting({0,0,0,0,0});replay.resetTrace();
  std::vector<float> first(size_t(std::llround((end-start)*sr))),second(first.size());for(size_t pos=0;pos<first.size();){const int n=int(std::min<size_t>(137,first.size()-pos));if(!replay.render(first.data()+pos,nullptr,n,1.f))return 39;pos+=n;}replay.resetTrace();for(size_t pos=0;pos<second.size();){const int n=int(std::min<size_t>(251,second.size()-pos));if(!replay.render(second.data()+pos,nullptr,n,1.f))return 40;pos+=n;}if(first!=second)return 41;
  double energy=0;for(auto v:first)energy+=v*v;if(energy<.001)return 42;
  std::cout<<sr<<" Hz: temporary Digi loop matches all "<<traces[0]->events.size()<<" native events, identical repeat across different block sizes\n";
 }
 // Record from an already running device, immediately replay and rewind.
 for(double sr:{44100.,48000.,96000.}){
  auto liveNative=std::make_unique<SidNativeSession>(sid,sr);liveNative->setVoice(3,10,false);liveNative->setDigiBoost(true);liveNative->setOutputRouting({0,0,0,0,0});
  for(int n=0;n<64;++n)if(!liveNative->render(nullptr,nullptr,256,1.f))return 23;
  liveNative->discardPendingAudio();SidTraceRecorder live(65536);liveNative->setTraceRecorder(&live);
  for(int n=0;n<32;++n)if(!liveNative->render(nullptr,nullptr,256,1.f))return 24;
  liveNative->discardPendingAudio();liveNative->setTraceRecorder(nullptr);auto trace=live.finishLive();if(!trace||trace->events.size()<100||trace->cycles>std::uint64_t(liveNative->systemClock()*.5))return 25;
  auto encoded=encodeSidTrace(*trace);if(!decodeSidTrace(encoded.data(),encoded.size()))return 26;
  SidTraceSession replay(trace,sr,1);replay.setVoice(3,10,false);replay.setDigiBoost(true);replay.setOutputRouting({0,0,0,0,0});replay.resetTrace();
  std::array<float,256> a{},b{};if(!replay.render(a.data(),nullptr,256,1.f))return 27;double energy=0;for(auto x:a)energy+=x*x;if(energy<.001)return 28;
  replay.resetTrace();if(!replay.render(b.data(),nullptr,256,1.f)||a!=b)return 29;
  replay.setVoice(3,0,true);replay.render(b.data(),nullptr,256,1.f); // live edit, no C64 reset
  std::cout<<sr<<" Hz: live capture of "<<trace->events.size()<<" events and immediate deterministic rewind OK\n";
 }
 // Restore all chips and invalidate old points after a mix/rate change.
 for(double sr:{44100.,48000.,96000.})for(unsigned chips:{1u,2u,3u}){
  MultiSidTraceSession replay(SidTraceSet(chips,digi.trace),sr,1);
  SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidPlayerParameters[i].initial;
  for(unsigned c=0;c<chips;++c){replay.selectChip(c);replay.setVoice(3,10,false);replay.setDigiBoost(true);replay.setOutputRouting({0,0,0,0,0});}replay.selectChip(0);replay.resetTrace();
  auto cache=std::make_unique<SidTraceScrubCache>();const SidLoopKey key{1,sr,2.,2.2};
  if(!cache->prepare(key,mix,1.,1.))return 50;
  const auto frame=2.*sr+128.;if(!replay.render(nullptr,nullptr,128,1.f))return 51;cache->put(frame,mix,replay);
  std::array<float,256> a{},b{},ar{},br{};if(!replay.render(a.data(),ar.data(),256,1.f))return 52;
  const auto* point=cache->closest(frame+200.);if(!point||point->frame!=frame||cache->closest(frame-1.))return 53;
  replay.restoreScrubPoint(point->state);if(!replay.render(b.data(),br.data(),256,1.f)||a!=b||ar!=br)return 54;
  if(!cache->prepare(key,mix,1.,1.)||!cache->closest(frame))return 55;
  mix[45]=50.f;if(!cache->prepare(key,mix,1.,1.)||cache->closest(frame))return 56;
  cache->put(frame,mix,replay);if(cache->prepare(key,mix,2.,1.)||cache->closest(frame))return 57;
 }
 std::cout<<"Scrub checkpoint restore: 9 rate/chip configurations, identical continuation and invalidation OK\n";
 // Bounded live capture must fail closed instead of reallocating on the audio thread.
 SidTraceRecorder limited(1);limited.clock(*chip,1,discard);limited.write(*chip,24,1);limited.write(*chip,24,2);if(!limited.failed()||limited.finishLive())return 30;

 // Independent playlist fragments: cut the native song, then recut the
 // captured register source without the original executable.
 SidMixSnapshot playlistMix{};for(size_t i=0;i<playlistMix.size();++i)playlistMix[i]=sidPlayerParameters[i].initial;
 const auto initial=captureSidPlaylistClip(source,48000.,0,playlistMix,120.,.125,.375,{});
 if(!sidPlaylistTraceMatches(initial,.25,1))return 60;
 for(unsigned count:{1u,2u,3u}){
  SidTraceSet set(count,initial.front());SidNativeSession session(set,48000.,1);
  if(!session.isCaptured()||!session.sourceBytes().empty()||session.chipCount()!=count)return 61;
  std::array<float,256> a{},b{},ar{},br{};double advance=0.;
  if(!session.render(a.data(),ar.data(),256,1.f,{},&advance)||advance!=256.)return 62;
  if(!session.restart()||!session.render(b.data(),br.data(),256,1.f)||a!=b||ar!=br)return 63;
  auto nested=captureSidPlaylistClip(set,48000.,1,playlistMix,120.,.05,.15,{});
  if(!sidPlaylistTraceMatches(nested,.1,count))return 64;
  for(const auto& chip:nested){auto bytes=encodeSidTrace(*chip);auto decoded=decodeSidTrace(bytes.data(),bytes.size());if(!decoded||encodeSidTrace(*decoded)!=bytes)return 65;}
  SidOfflineRender offline(nested,48000.,1,playlistMix,120.,false,1.,true);SidOfflineRender::AudioBlock audio{};if(!offline.renderBuses(audio,256))return 66;
  std::cout<<count<<" SID playlist source: standalone replay, deterministic restart and recapture OK\n";
 }
 // Independent child engines, different clocks and 1/2/3 SID counts.
 auto makeTrace=[](double clock,int ms,unsigned note){auto chip=std::make_unique<SidRegisterSynth>();chip->prepare(clock,48000.);chip->write(0,uint8_t(note));chip->write(1,32);chip->write(5,0);chip->write(6,0xf0);chip->write(24,15);chip->write(4,0x21);auto t=std::make_shared<SidTrace>();t->initial=chip->snapshot();t->cycles=uint64_t(std::llround(clock*ms/1000.));return SidTracePtr(t);};
 auto p1=makeTrace(985248.,80,40),p2=makeTrace(1022727.,90,91),p3=makeTrace(985248.,60,121);
 SidMixTraceSequence sequence{{{p1},80},{{p2,p2},90},{{p3,p3,p3},60}};
 for(double sr:{44100.,48000.,96000.}){
  MultiSidTraceSession mixed(sequence,sr,1);if(mixed.chipCount()!=3||!mixed.isMix())return 67;
  std::vector<float> actual(size_t(std::llround(.23*sr))),reference(actual.size());size_t cursor=0;
  for(const auto& part:sequence){MultiSidTraceSession child(part.traces,sr,1);child.resetTrace();const size_t end=cursor+size_t(std::llround(part.milliseconds*sr/1000.));for(;cursor<end;){int n=int(std::min<size_t>(137,end-cursor));if(!child.render(reference.data()+cursor,nullptr,n,1.f))return 68;cursor+=n;}}
  mixed.resetTrace();for(size_t i=0;i<actual.size();){int n=int(std::min<size_t>(251,actual.size()-i));double step=0.;if(!mixed.render(actual.data()+i,nullptr,n,1.f,{},&step)||step!=n)return 69;i+=n;}
  if(actual!=reference)return 70;
  const auto boundary=std::llround(.08*sr);if(mixed.seekMixBoundary(double(boundary)+17.)!=boundary)return 71;std::array<float,256>a{},b{};if(!mixed.render(a.data(),nullptr,256,1.f)||!std::equal(a.begin(),a.end(),reference.begin()+boundary))return 72;
  mixed.seekMixBoundary(double(boundary)-1.);size_t pos=0;while(pos<size_t(boundary)-100){int n=int(std::min<size_t>(256,size_t(boundary)-100-pos));if(!mixed.render(nullptr,nullptr,n,1.f))return 73;pos+=n;}MultiSidTraceSession::ScrubPoint point;mixed.captureScrubPoint(point);if(!mixed.render(a.data(),nullptr,256,1.f))return 74;mixed.restoreScrubPoint(point);if(!mixed.render(b.data(),nullptr,256,1.f)||a!=b)return 75;
  std::cout<<sr<<" Hz: 1/2/3 SID Mix, PAL/NTSC, exact concatenation, boundary seek and rewind OK\n";
 }
 for(int curve=0;curve<sidSliceCurveCount;++curve){SidSliceLane lane{sidMasterVolumeIndex,12,120,curve};auto part=sidCropSliceLane(lane,.23,.81);for(int i=0;i<=100;++i){double t=i/100.;if(std::abs(sidSliceLaneValue(part,t)-sidSliceLaneValue(lane,.23+.58*t))>.001)return 76;}}
 std::vector<SidCaptureMarker> markers;std::vector<SidCaptureMarker> oldMarkers{{0.,.23,false,{{sidMasterVolumeIndex,12,120,4}}}};sidMixAppendMarkers(markers,oldMarkers,0.,.08,0.,&playlistMix);sidMixAppendMarkers(markers,oldMarkers,.08,.23,.17,&playlistMix);if(markers.size()!=2||std::abs(markers[1].start-.17)>1.e-9||std::abs(markers[1].end-.32)>1.e-9)return 77;
 // Legacy Mix rows with a single spanning automation or a gap are
 // normalized to a contiguous slice timeline without changing their curve.
 const auto covered=sidMixCoverMarkers(sequence,oldMarkers,playlistMix);
 if(covered.size()!=3||covered[0].start!=0.||covered[0].end!=.08||covered[1].start!=.08||covered[1].end!=.17||covered[2].start!=.17||covered[2].end!=.23)return 78;
 for(double at:{.0,.04,.08,.12,.17,.22}){auto a=playlistMix,b=playlistMix;sidApplySlice(oldMarkers,at,a);sidApplySlice(covered,at,b);if(std::abs(a[sidMasterVolumeIndex]-b[sidMasterVolumeIndex])>.001)return 79;}
 const auto filled=sidMixCoverMarkers(sequence,{},playlistMix);if(filled.size()!=3)return 80;
 for(const auto& r:filled)for(const auto& lane:r.lanes)if(sidIsFxRouting(lane.parameter))return 81;
 SidCaptureRegions edit;edit.restoreMarkers(filled,-1,-1.);edit.selectMixPosition(.08);if(edit.selected!=1||edit.editMode!=1||edit.loop)return 82;edit.selectMixPosition(.23);if(edit.selected!=2||edit.editMode!=1||edit.loop)return 83;
 if(sidMixPartAt(sequence,.08).index!=1||sidMixPartAt(sequence,.17).index!=2)return 84;
 if(sidSliceBlock(filled,.01,1./48000.,256)!=256)return 85;
 std::cout<<"Mix slice coverage, chip boundaries, local edit selection and static automation blocks OK\n";
 // Removing a Mix slice removes its actual trace and closes the timeline.
 const auto crop=[&](const SidMixTraceSegment& part,int a,int b,const std::vector<SidCaptureMarker>& local){return captureSidPlaylistClip(part.traces,48000.,1,playlistMix,120.,a/1000.,b==part.milliseconds?double(part.traces.front()->cycles)/part.traces.front()->initial.clock:b/1000.,local);};
 auto removed=sidMixDeleteRange(sequence,filled,playlistMix,.08,.17,crop);
 if(removed.sequence.size()!=2||removed.sequence[0].traces.front()!=p1||removed.sequence[1].traces.front()!=p3||removed.milliseconds!=140||removed.cursorMs!=80||removed.markers.size()!=2||removed.markers[1].start!=.08||removed.markers[1].end!=.14)return 86;
 auto firstRemoved=sidMixDeleteRange(removed.sequence,removed.markers,playlistMix,0.,.08,crop);
 if(firstRemoved.sequence.size()!=1||firstRemoved.sequence.front().traces.size()!=3||firstRemoved.milliseconds!=60||firstRemoved.markers.front().start!=0.)return 87;
 auto allRemoved=sidMixDeleteRange(firstRemoved.sequence,firstRemoved.markers,playlistMix,0.,.06,crop);
 if(!allRemoved.sequence.empty()||!allRemoved.markers.empty()||allRemoved.milliseconds!=0)return 88;
 auto legacyMarkers=filled;legacyMarkers[0].content=SidSliceContent::ripple;legacyMarkers[2].content=SidSliceContent::ripple;
 auto legacyRemoved=sidMixDeleteRange(sequence,legacyMarkers,playlistMix,.08,.17,crop);if(!legacyRemoved.sequence.empty()||!legacyRemoved.markers.empty())return 89;
 auto subdivided=filled;auto split=subdivided.front();subdivided.front().end=.03;split.start=.03;subdivided.insert(subdivided.begin()+1,split);
 auto partial=sidMixDeleteRange(sequence,subdivided,playlistMix,.03,.08,crop);if(partial.sequence.size()!=3||partial.sequence[0].milliseconds!=30||!sidPlaylistTraceMatches(partial.sequence[0].traces,.03,1)||partial.milliseconds!=180||partial.markers[1].start!=.03)return 90;
 auto lastRemoved=sidMixDeleteRange(sequence,filled,playlistMix,.17,.23,crop);if(lastRemoved.sequence.size()!=2||lastRemoved.cursorMs!=170||lastRemoved.milliseconds!=170)return 91;
 std::cout<<"Mix physical deletion: first/middle/last, empty Mix, legacy ripple markers and partial trace OK\n";
 std::cout<<"Mix insertion automation and curve cropping OK\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 20;}
