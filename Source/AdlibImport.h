// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "AdlibMetadata.h"
#include <juce_core/juce_core.h>
#if defined(BISCOT_ADPLUG)
#include <adplug.h>
#endif
namespace biscot {
inline juce::String adlibFilePattern(){
 auto p=juce::String(adlibExtensions.data());
#if defined(BISCOT_ADPLUG)
 p+=";*.d00;*.rad;*.amd;*.hsc;*.cmf;*.rol;*.a2m;*.adl;*.agd;*.bam;*.bmf;*.cff;*.dfm;*.dmo;*.dtm;*.got;*.ha2;*.imf;*.jbm;*.ksm;*.laa;*.lds;*.m;*.mad;*.mdi;*.mid;*.mkj;*.msc;*.mus;*.plx;*.rix;*.s3m;*.sa2;*.sat;*.sci;*.sng;*.xad;*.xsm;*.xms";
#endif
 return p;
}
inline juce::String playerMusicPattern(){return "*.sid;"+adlibFilePattern();}
inline bool isPlayerMusicFile(const juce::File& f){return f.hasFileExtension(playerMusicPattern().replace("*",""));}
struct AdlibImportTrack {std::vector<uint8_t> bytes;int ms=0;juce::String author;AdlibMetadata metadata;};
inline std::vector<AdlibImportTrack> importAdlib(const juce::File& f,const juce::MemoryBlock& original){
 auto ext=f.getFileExtension().toLowerCase().toStdString();juce::MemoryBlock inflated;const auto* data=&original;
 if(ext==".vgz"){juce::MemoryInputStream input(original,false);juce::GZIPDecompressorInputStream gz(&input,false,juce::GZIPDecompressorInputStream::gzipFormat);char block[16384];for(;;){int n=gz.read(block,sizeof(block));if(n<=0)break;if(inflated.getSize()+size_t(n)>adlibMaxBytes)throw std::runtime_error("VGZ decompressed size limit");inflated.append(block,size_t(n));}data=&inflated;}
 try{const std::span<const uint8_t> bytes{static_cast<const uint8_t*>(data->getData()),data->getSize()};
  auto t=decodeAdlib(bytes,ext);auto meta=describeAdlib(bytes,ext);
  auto author=juce::String::fromUTF8(meta.author.c_str());
  return {{t.encode(),int(std::lround(t.seconds*1000.)),std::move(author),std::move(meta)}};}catch(...){
#if defined(BISCOT_ADPLUG)
  if(ext==".bopl"||ext==".vgm"||ext==".vgz")throw;
#else
  throw;
#endif
 }
#if defined(BISCOT_ADPLUG)
 struct RegisterSink final:Copl {AdlibTimeline t;void init() override{for(unsigned r=0;r<256;++r)t.write(r,0);}void write(int r,int v)override{if(currChip||r<0||r>255||v<0||v>255)throw std::runtime_error("AdLib file requires OPL3 or dual OPL2");t.write(unsigned(r),unsigned(v));}} sink;
 std::unique_ptr<CPlayer> player(CAdPlug::factory(f.getFullPathName().toStdString(),&sink));if(!player)throw std::runtime_error("AdPlug cannot load format or missing companion instrument bank");std::vector<AdlibImportTrack> tracks;auto count=player->getsubsongs();if(!count||count>256)throw std::runtime_error("Invalid AdPlug subsong count");size_t total=0;
 for(unsigned song=0;song<count;++song){sink.t={};player->rewind(int(song));for(unsigned tick=0;tick<2000000;++tick){if(!player->update())break;double hz=player->getrefresh();if(!std::isfinite(hz)||hz<=0||hz>100000.)throw std::runtime_error("Invalid AdPlug rate");sink.t.wait(1./hz);if(tick==1999999)throw std::runtime_error("AdPlug tick limit");}auto b=sink.t.encode();total+=b.size();if(total>adlibMaxBytes)throw std::runtime_error("AdPlug decoded size limit");tracks.push_back({std::move(b),int(std::lround(sink.t.seconds*1000.)),juce::String::fromUTF8(player->getauthor().c_str()),AdlibMetadata{"AdPlug / "+ext}});}return tracks;
#endif
}
}
