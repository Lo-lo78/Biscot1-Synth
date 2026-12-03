// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "SidOfflineRender.h"
#include "SidWavWriter.h"
#include <juce_audio_utils/juce_audio_utils.h>
namespace biscot {
enum class SidExportMode { both, stereo, multitrack };
// Owned by the panel; the worker uses a snapshot only, never the live processor.
class SidWavExportJob final:public juce::Thread {
 std::vector<std::uint8_t> data;
 juce::File source;
 double rate,bpm;
 unsigned song;
 int duration,startMs;
 SidMixSnapshot params;
 SidExportMode mode;
 juce::String name;
 static std::filesystem::path nativePath(const juce::File& path){return std::filesystem::u8path(path.getFullPathName().toStdString());}
 void writeWavs(const juce::File& target,const juce::String& base,bool split,double offset,double span){
  if(target.createDirectory().failed())throw std::runtime_error("Cannot create WAV subfolder");
  auto render=std::make_unique<SidOfflineRender>(data,rate,song,params,bpm,split);
  const auto startFrames=std::int64_t(std::ceil(startMs*rate/(1000.*render->playbackRate())));
  const auto frames=std::int64_t(std::ceil(duration*rate/(1000.*render->playbackRate())))-startFrames;
  if(frames<=0)throw std::runtime_error("End must be after Start");
  SidOfflineRender::AudioBlock discarded{};
  for(std::int64_t pos=0;pos<startFrames;){if(threadShouldExit())throw std::runtime_error("Export cancelled");const int n=int(std::min<std::int64_t>(SidOfflineRender::blockSize,startFrames-pos));if(!render->renderBuses(discarded,n))throw std::runtime_error("SID rendering failed");pos+=n;}
  std::array<std::unique_ptr<SidWavWriter>,6> writers;
  constexpr const char* labels[]{"01 Delay","02 Op1","03 Op2","04 Op3","05 Filter","06 Digi"};
  const unsigned count=split?6:1;
  constexpr unsigned trackBuses[]{6,1,2,3,4,5};
  for(unsigned j=0;j<count;++j){const auto label=split?" - "+juce::String(labels[j]):juce::String();
   writers[j]=std::make_unique<SidWavWriter>(nativePath(target.getChildFile(base+label+".wav")),unsigned(std::lround(rate)),frames);}
  SidOfflineRender::AudioBlock audio{};std::array<float,SidOfflineRender::blockSize> l{},r{};
  for(std::int64_t pos=0;pos<frames;){
   if(threadShouldExit())throw std::runtime_error("Export cancelled");
   const int n=int(std::min<std::int64_t>(l.size(),frames-pos));
   if(split){if(!render->renderBuses(audio,n))throw std::runtime_error("SID rendering failed");for(unsigned j=0;j<6;++j)writers[j]->write(audio[2*trackBuses[j]].data(),audio[2*trackBuses[j]+1].data(),n);}
   else{if(!render->render(l.data(),r.data(),n))throw std::runtime_error("SID rendering failed");writers[0]->write(l.data(),r.data(),n);}
   pos+=n;progress.store(float(offset+span*double(pos)/frames));
  }
  for(unsigned j=0;j<count;++j)writers[j]->finish();
 }
public:
 std::atomic<float> progress{0.f};juce::String error;juce::File folder;
 SidWavExportJob(std::vector<std::uint8_t> bytes,juce::File file,double sr,double tempo,unsigned sub,int ms,SidMixSnapshot p,SidExportMode m,juce::String renderName,int start=0):juce::Thread("Biscot1 WAV export"),data(std::move(bytes)),source(file),rate(sr),bpm(tempo),song(sub),duration(ms),startMs(start),params(p),mode(m),name(std::move(renderName)){}
 ~SidWavExportJob()override{signalThreadShouldExit();stopThread(-1);}
 void run()override{
  try{
   const auto root=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Biscot1-Synth").getChildFile("Audio Export").getChildFile(source.getFileNameWithoutExtension());
   if(root.createDirectory().failed())throw std::runtime_error("Cannot create Audio Export folder");
   // Reserve a new named directory atomically, even across instances.
   for(int i=1;i<100000;++i){auto candidate=root.getChildFile(i==1?name:name+" ("+juce::String(i)+")");std::error_code ec;if(std::filesystem::create_directory(nativePath(candidate),ec)){folder=candidate;break;}if(ec&&!candidate.exists())throw std::runtime_error("Cannot create render folder");}
   if(!folder.isDirectory())throw std::runtime_error("No available render folder");
   const auto base=folder.getFileName();
   if(mode!=SidExportMode::multitrack)writeWavs(folder.getChildFile("Stereo"),base,false,0.,mode==SidExportMode::both?.5:1.);
   if(mode!=SidExportMode::stereo)writeWavs(folder.getChildFile("Multitrack"),base,true,mode==SidExportMode::both?.5:0.,mode==SidExportMode::both?.5:1.);
  }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());if(folder.isDirectory())folder.deleteRecursively();}
 }
};
}
