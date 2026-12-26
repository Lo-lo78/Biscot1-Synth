// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PlayerPortablePaths.h"
#include "SidOfflineRender.h"
#include "SidPlaylistTiming.h"
#include "SidWavWriter.h"
#include "SidAiffWriter.h"
#include "SidExportPlan.h"
#include "SidExportSelection.h"
#include "SidPlayerFx.h"
#include "SidFxLatency.h"
#include <juce_audio_utils/juce_audio_utils.h>
namespace biscot {
enum class SidAudioExportFormat { wav=1,aiff,flac,mp3,aac };
// Owned by the panel; one worker with immutable mix/playlist snapshots, never the live processor.
class SidWavExportJob final:public juce::Thread {
 std::vector<SidExportTrack> tracks;double rate,bpm;SidExportMode mode;SidAudioExportFormat format;juce::String name;bool whole;std::vector<std::unique_ptr<SidPlayerFx>> chains;
 static std::filesystem::path nativePath(const juce::File& path){return std::filesystem::u8path(path.getFullPathName().toStdString());}
 struct Writer {juce::File path;std::unique_ptr<SidWavWriter> wav;std::unique_ptr<SidAiffWriter> aiff;
  void write(const float* l,const float* r,int n){if(wav)wav->write(l,r,n);else aiff->write(l,r,n);}
  void finish(){if(wav)wav->finish();else aiff->finish();wav.reset();aiff.reset();}
 };
 void check(){if(threadShouldExit())throw std::runtime_error("Export cancelled");}
 bool external()const{return format==SidAudioExportFormat::flac||format==SidAudioExportFormat::mp3||format==SidAudioExportFormat::aac;}
 static juce::String encoder(){
#if defined(BISCOT_PORTABLE_PLAYER)
  auto exe=portableFfmpegFile();if(!exe.existsAsFile())throw std::runtime_error("Portable FFmpeg not ready. Wait for setup or restart the Player to retry. WAV and AIFF are available.");return exe.getFullPathName();
#else
  auto path=juce::SystemStats::getEnvironmentVariable("BISCOT_FFMPEG",{});if(path.isNotEmpty())return path;
 #if JUCE_WINDOWS
  auto local=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Biscot1-Synth").getChildFile("Tools").getChildFile("ffmpeg.exe");if(local.existsAsFile())return local.getFullPathName();return "ffmpeg.exe";
 #else
  return "ffmpeg";
 #endif
#endif
 }
 void process(juce::StringArray args,const juce::File& progressFile={},double base=0.,double span=0.,double seconds=0.){juce::ChildProcess child;if(!child.start(args,0))throw std::runtime_error("FFmpeg unavailable. Install FFmpeg or set BISCOT_FFMPEG to its executable path");while(!child.waitForProcessToFinish(100)){if(threadShouldExit()){child.kill();child.waitForProcessToFinish(1000);throw std::runtime_error("Export cancelled");}
  if(seconds>0&&progressFile.existsAsFile()){const auto status=progressFile.loadFileAsString();const int i=status.lastIndexOf("out_time_us=");if(i>=0){const auto value=status.substring(i+12).upToFirstOccurrenceOf("\n",false,false).trim().getLargeIntValue();const float p=float(base+span*std::clamp(double(value)/(seconds*1000000.),0.,1.));progress.store(std::max(progress.load(),p));}}
 }if(child.getExitCode()!=0)throw std::runtime_error("FFmpeg encoding failed (check codec and sample rate)");}
 struct Frames {int64_t start,end;};
 Frames frames(const SidExportTrack& t)const{auto rates=sidPlaybackRates(t.mix[sidSpeedIndex],t.mix[sidTempoIndex],t.mix[sidTempoSyncIndex]>.5f,bpm,t.mix[sidSourceBpmIndex]);double end=t.endMs/1000.;if(!t.traces.empty()){const double seconds=double(t.traces.front()->cycles)/t.traces.front()->initial.clock;if(t.endMs==int(std::llround(seconds*1000.)))end=seconds;}return {int64_t(std::ceil(t.startMs*rate/(1000.*rates.clock))),int64_t(std::ceil(end*rate/rates.clock))};}
 void encode(const juce::File& wav,double base,double span,double seconds){const char* ext=format==SidAudioExportFormat::flac?".flac":format==SidAudioExportFormat::mp3?".mp3":".m4a";
  const auto target=wav.withFileExtension(ext);juce::StringArray args{encoder(),"-nostdin","-hide_banner","-loglevel","error","-n","-i",wav.getFullPathName()};
  if(format==SidAudioExportFormat::flac){args.add("-c:a");args.add("flac");args.add("-sample_fmt");args.add("s32");args.add("-bits_per_raw_sample");args.add("24");}
  else if(format==SidAudioExportFormat::mp3){args.add("-c:a");args.add("libmp3lame");args.add("-b:a");args.add("320k");args.add("-ar");args.add(juce::String(int(std::lround(rate))));}
  else{args.add("-c:a");args.add("aac");args.add("-b:a");args.add("256k");args.add("-ar");args.add(juce::String(int(std::lround(rate))));}
  const auto progressFile=wav.getSiblingFile(wav.getFileName()+".progress");args.add("-nostats");args.add("-progress");args.add(progressFile.getFullPathName());args.add(target.getFullPathName());process(args,progressFile,base,span,seconds);progressFile.deleteFile();if(!target.existsAsFile()||target.getSize()<=0)throw std::runtime_error("Encoded audio missing");if(!wav.deleteFile())throw std::runtime_error("Cannot remove temporary WAV");
 }
 void renderAll(){
  int64_t work=0;for(const auto& t:tracks){auto f=frames(t);if(f.end<=f.start)throw std::runtime_error("End must be after Start");const auto pause=sidPauseFrameCount(t.pauseMs,rate);const auto intro=sidPauseFrameCount(t.introMs,rate);if(f.end>INT64_MAX-pause||intro>INT64_MAX-f.end-pause||work>INT64_MAX-f.end-pause-intro)throw std::runtime_error("Playlist export duration overflow");work+=f.end+pause+intro;}
  const bool stereo=mode!=SidExportMode::multitrack,split=mode!=SidExportMode::stereo;
  const auto audioFolder=folder.getChildFile("audio"),sidFolder=folder.getChildFile("sid");
  if(audioFolder.createDirectory().failed()||sidFolder.createDirectory().failed())throw std::runtime_error("Cannot create audio or SID export folder");
  int64_t done=0;const double renderSpan=external()?.9:1.;SidOfflineRender::AudioBlock audio{};std::array<float,SidOfflineRender::blockSize> l{},r{};
  struct EncodedFile {juce::File path;double seconds;};std::vector<EncodedFile> toEncode;
  for(size_t track=0;track<tracks.size();++track){
   check();const auto& t=tracks[track];currentTrack.store(int(track+1));const auto f=frames(t);const auto pause=sidPauseFrameCount(t.pauseMs,rate);const auto intro=sidPauseFrameCount(t.introMs,rate);const auto rates=sidPlaybackRates(t.mix[sidSpeedIndex],t.mix[sidTempoIndex],t.mix[sidTempoSyncIndex]>.5f,bpm,t.mix[sidSourceBpmIndex]);
   const auto cuts=sidContentFrameRanges(t.slices,rate/rates.clock,f.end);
   const auto keptStart=f.start-sidRippleFrames(cuts,0,f.start),keptEnd=f.end-sidRippleFrames(cuts,0,f.end);
   const auto total=keptEnd-keptStart+pause+intro;const double fadeStart=t.startMs-1000.*sidRippleSeconds(t.slices,0.,t.startMs/1000.),fadeEnd=t.endMs-1000.*sidRippleSeconds(t.slices,0.,t.endMs/1000.);if(total<=0)throw std::runtime_error("Nothing to export after ripple delete");
   auto title=t.title;if(title.endsWithIgnoreCase(".sid"))title=title.dropLastCharacters(4);
   title=juce::File::createLegalFileName(title).trim().substring(0,100).trimCharactersAtEnd(". ");
   if(title.isEmpty())title=juce::File::createLegalFileName(t.source.getFileNameWithoutExtension()).substring(0,100).trimCharactersAtEnd(". ");if(title.isEmpty())title="Track";
   const auto base=juce::String(t.positionPrefix.c_str())+title;
   const auto stereoFolder=sidExportStereoFolder(audioFolder,mode);
   const auto stemFolder=sidExportStemFolder(audioFolder,mode,base);
   if(stereo&&stereoFolder.createDirectory().failed())throw std::runtime_error("Cannot create stereo export folder");
   if(split&&stemFolder.createDirectory().failed())throw std::runtime_error("Cannot create multitrack song folder");
   std::vector<Writer> writers;
   const auto add=[&](const juce::File& destination,juce::String suffix){Writer w;w.path=destination.getChildFile(base+suffix+(format==SidAudioExportFormat::aiff?".aiff":".wav"));if(format==SidAudioExportFormat::aiff)w.aiff=std::make_unique<SidAiffWriter>(nativePath(w.path),unsigned(std::lround(rate)),total);else w.wav=std::make_unique<SidWavWriter>(nativePath(w.path),unsigned(std::lround(rate)),total);writers.push_back(std::move(w));};
   if(stereo)add(stereoFolder,{});
   if(split)for(unsigned j=0;j<7;++j)add(stemFolder," - Output "+juce::String(int(j*2+1))+"-"+juce::String(int(j*2+2)));
   // Intro is literal silence before the latency-cropped musical output, for every bus.
   std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);
   for(int64_t remaining=intro;remaining>0;){check();const int n=int(std::min<int64_t>(remaining,SidOfflineRender::blockSize));for(auto& writer:writers)writer.write(l.data(),r.data(),n);remaining-=n;done+=n;progress.store(float(renderSpan*double(done)/work));}
   auto* effects=track<chains.size()?chains[track].get():nullptr;
   if(effects)effects->requestReset();const int latency=effects?effects->latency():0;
   SidFxTapBlock fxTaps{};SidMixSnapshot fxMix=t.mix;
   int64_t processed=0;const auto write=[&](int n,bool stems,bool zeros=false,bool silence=false){
    if(stereo){for(int i=0;i<n;++i){float a=0,b=0;if(!zeros)for(unsigned j=0;j<14;j+=2){a+=audio[j][i];b+=audio[j+1][i];}l[i]=a;r[i]=b;}
     if(effects&&effects->hasActiveFx()){float* channels[]{l.data(),r.data()};juce::AudioBuffer<float> block(channels,2,n);SidFxRoutingBlock routing{};sidBuildFxRouting(routing,fxTaps,n,fxMix);if(!effects->process(block,&routing,silence))throw std::runtime_error((juce::String("Player FX processing failed. ")+effects->processingErrorText()).toStdString());if(effects->latency()!=latency)throw std::runtime_error("Player FX latency changed during export. Set a fixed latency and retry");}
     if(silence&&(!effects||!effects->hasActiveFx())){std::fill_n(l.data(),n,0.f);std::fill_n(r.data(),n,0.f);}
     const auto crop=sidFxCrop(processed,n,keptStart,keptEnd+pause,latency);if(crop.count)writers[0].write(l.data()+crop.offset,r.data()+crop.offset,crop.count);
    }
    if(split&&stems){if(silence)for(auto& channel:audio)std::fill_n(channel.data(),n,0.f);unsigned k=stereo?1:0;for(unsigned j=0;j<7;++j)writers[k++].write(audio[2*j].data(),audio[2*j+1].data(),n);}processed+=n;
   };
   std::unique_ptr<SidOfflineRender> render;if(!t.sequence.empty())render=std::make_unique<SidOfflineRender>(t.sequence,rate,t.song,t.mix,bpm,false,1.,true);else if(!t.traces.empty())render=std::make_unique<SidOfflineRender>(t.traces,rate,t.song,t.mix,bpm,false,1.,true);else{juce::MemoryBlock data;if(t.source.getSize()<4||t.source.getSize()>(t.source.hasFileExtension("bopl")?adlibMaxBytes:1024*1024)||!t.source.loadFileAsData(data))throw std::runtime_error("Cannot read SID: "+t.source.getFileName().toStdString());// Only genuine imported SID programs have original C64 bytes to copy.
   // Captured clips and Mix sequences are not executable SID files.
   if(!sidFolder.getChildFile(base+t.source.getFileExtension()).replaceWithData(data.getData(),data.getSize()))throw std::runtime_error("Cannot copy original SID: "+t.source.getFileName().toStdString());
   const auto* bytes=static_cast<const uint8_t*>(data.getData());
   render=std::make_unique<SidOfflineRender>(std::vector<uint8_t>(bytes,bytes+data.getSize()),rate,t.song,t.mix,bpm,false,1.,true); }
   const auto* sliceFades=sidHasSliceFades(t.slices)?&t.slices:nullptr;
   double sourcePosition=0.;for(int64_t pos=0;pos<f.end;){check();const auto boundary=pos<f.start?f.start:f.end;int n=int(std::min<int64_t>(SidOfflineRender::blockSize,boundary-pos));const auto content=sidContentBlock(cuts,pos,n);if(!t.slices.empty()){const double seconds=sourcePosition/rate;n=sidSliceBlock(t.slices,seconds,render->playbackRate()/rate,n);auto mix=t.mix;sidApplySlice(t.slices,seconds,mix);if(content!=SidSliceContent::ripple)fxMix=mix;render->applyMix(mix,bpm);}double advanced=0.;if(content==SidSliceContent::ripple){if(!render->discardSource(n,&advanced))throw std::runtime_error("SID skip failed");}
    else{const bool silence=content==SidSliceContent::silence||fxMix[sidMasterVolumeIndex]<=0.f;if(!render->renderBuses(audio,n,&advanced,&fxTaps,&t.fade,sourcePosition-rate*sidRippleSeconds(t.slices,0.,sourcePosition/rate),fadeStart,fadeEnd,silence,sliceFades,sourcePosition))throw std::runtime_error("SID rendering failed");write(n,pos>=f.start,false,silence);}
    sourcePosition+=advanced;pos+=n;done+=n;progress.store(float(renderSpan*double(done)/work));}
   // Keep the last effective mix and FX send/insert routing through the tail.
   // Stop the SID source, not its delay or hosted effect returns.
   fxTaps={};render->applyMix(fxMix,bpm);
   for(int64_t remaining=pause;remaining>0;){check();const int n=int(std::min<int64_t>(remaining,SidOfflineRender::blockSize));render->renderTail(audio,n);write(n,true);remaining-=n;done+=n;progress.store(float(renderSpan*double(done)/work));}
   if(stereo)for(int remaining=latency;remaining>0;){check();const int n=std::min(remaining,SidOfflineRender::blockSize);write(n,false,true);remaining-=n;}
   for(auto& w:writers){w.finish();if(external())toEncode.push_back({w.path,double(total)/rate});}
  }
  if(external()){encoding.store(true);for(size_t i=0;i<toEncode.size();++i){check();encode(toEncode[i].path,.9+.1*double(i)/toEncode.size(),.1/toEncode.size(),toEncode[i].seconds);progress.store(float(.9+.1*double(i+1)/toEncode.size()));}}check();progress.store(1.f);
 }

public:
 std::atomic<float> progress{0.f};std::atomic<int> currentTrack{0};std::atomic<bool> encoding{false};juce::String error;juce::File folder;
 SidWavExportJob(std::vector<SidExportTrack> list,double sr,double tempo,SidExportMode m,SidAudioExportFormat f,juce::String renderName,bool playlist,std::vector<std::unique_ptr<SidPlayerFx>> chain={}):juce::Thread("Biscot1 audio export"),tracks(std::move(list)),rate(sr),bpm(tempo),mode(m),format(f),name(std::move(renderName)),whole(playlist),chains(std::move(chain)){}
 ~SidWavExportJob()override{signalThreadShouldExit();stopThread(-1);}
 void run()override{try{
  if(tracks.empty())throw std::runtime_error("No tracks to export");if(!sidExportRateValid(int(format),int(std::lround(rate))))throw std::runtime_error("Unsupported export sample rate");if(external())process({encoder(),"-version"});check();
  const auto root=biscotDataRoot().getChildFile("Audio Export").getChildFile(whole?juce::String("Playlist"):tracks.front().source.getFileNameWithoutExtension());
  if(root.createDirectory().failed())throw std::runtime_error("Cannot create Audio Export folder");
  for(int i=1;i<100000;++i){auto candidate=root.getChildFile(i==1?name:name+" ("+juce::String(i)+")");std::error_code ec;if(std::filesystem::create_directory(nativePath(candidate),ec)){folder=candidate;break;}if(ec&&!candidate.exists())throw std::runtime_error("Cannot create render folder");}
  if(!folder.isDirectory())throw std::runtime_error("No available render folder");renderAll();
 }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());if(folder.isDirectory())folder.deleteRecursively();}}
};
}
