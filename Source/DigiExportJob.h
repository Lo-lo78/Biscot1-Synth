// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "DigiInstrumentExport.h"
#include <juce_audio_utils/juce_audio_utils.h>
namespace biscot {
enum class DigiExportFormat {sf2=1,sfz,lsfx,wav};
class DigiExportJob final:public juce::Thread {
 std::shared_ptr<const DigiBank> bank;float master;DigiExportFormat format;juce::File destination;int bankNumber,program;
 static std::filesystem::path path(const juce::File& f){return std::filesystem::u8path(f.getFullPathName().toStdString());}
 void check(){if(threadShouldExit())throw std::runtime_error("Digi export cancelled");}
public:
 juce::File folder;juce::String error;
 DigiExportJob(std::shared_ptr<const DigiBank> b,float m,DigiExportFormat f,juce::File target,int bn,int pn):juce::Thread("Biscot Digi export"),bank(std::move(b)),master(m),format(f),destination(target),bankNumber(bn),program(pn){}
 ~DigiExportJob()override{signalThreadShouldExit();stopThread(-1);}
 void run()override{using namespace digiexport;try{
  const auto prefix=format==DigiExportFormat::sf2?"Digi Bank "+juce::String(bankNumber)+" Program "+juce::String(program):juce::String("Digi Export");
  for(int n=1;n<100000;++n){const auto f=destination.getChildFile(n==1?prefix:prefix+" ("+juce::String(n)+")");std::error_code ec;if(std::filesystem::create_directory(path(f),ec)){folder=f;break;}if(ec&&!f.exists())throw std::runtime_error("Cannot create Digi export folder");}
  if(!folder.isDirectory())throw std::runtime_error("Cannot reserve Digi export folder");check();
  if(format==DigiExportFormat::wav){size_t i=0;for(const auto& sample:*bank){check();if(!sample.pcm||sample.pcm->empty())continue;++i;auto stem=juce::File::createLegalFileName(juce::String::fromUTF8(sample.name.c_str())).substring(0,100);if(stem.isEmpty())stem="Sample";write(path(folder.getChildFile(juce::String(int(i)).paddedLeft('0',4)+" - "+stem+".wav")),wave(*sample.pcm));}if(!i)throw std::runtime_error("No Digi samples");}
  else{auto instrument=prepare(*bank,master);check();if(format==DigiExportFormat::sf2)write(path(folder.getChildFile("Biscot Digi.sf2")),sf2(instrument,bankNumber,program));
   else if(format==DigiExportFormat::lsfx)lsfx(path(folder.getChildFile("Biscot Digi.lsfx-instrument")),instrument);
   else {auto samples=folder.getChildFile("Samples");if(samples.createDirectory().failed())throw std::runtime_error("Cannot create Samples folder");for(size_t i=0;i<instrument.pcm.size();++i){check();write(path(samples.getChildFile(juce::String(filename(i)))),wave(instrument.pcm[i]));}if(!folder.getChildFile("Biscot Digi.sfz").replaceWithText(juce::String(sfz(instrument))))throw std::runtime_error("Cannot write SFZ");}}
  check();
 }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());if(folder.isDirectory())folder.deleteRecursively();}}
};
}
