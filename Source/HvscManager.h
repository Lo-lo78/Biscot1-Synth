// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include "HvscArchive.h"
#include <array>
#include <atomic>
#include <mutex>
namespace biscot {
inline std::filesystem::path hvscPath(const juce::File& f){return std::filesystem::u8path(f.getFullPathName().toStdString());}
class HvscJob final:public juce::Thread {
 juce::File directory;bool installRequested;hvsc::Release requested;
 void check(){if(threadShouldExit())throw std::runtime_error("HVSC cancelled");}
 std::unique_ptr<juce::InputStream> connect(const juce::String& url){
  check();int status=0;auto in=juce::URL(url).createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs(12000).withNumRedirectsToFollow(4).withStatusCode(&status));
  hvsc::require(in!=nullptr&&status==200,"HVSC server unavailable");return in;
 }
 hvsc::Release fetch(){
  auto in=connect("https://hvsc.de/api/v1/version");std::string body;std::array<char,4096> buf{};
  for(;;){check();const auto n=in->read(buf.data(),int(buf.size()));if(n<=0)break;body.append(buf.data(),size_t(n));hvsc::require(body.size()<=1024*1024,"HVSC version response too large");}
  auto r=hvsc::findRelease(body);hvsc::require(r.version>0,"HVSC version response has no supported full 7z URL");return r;
 }
 void download(const hvsc::Release& release,const juce::File& file){
  auto in=connect(juce::String(release.url));auto expected=in->getTotalLength();constexpr juce::int64 limit=256ll*1024*1024;
  hvsc::require(expected<=limit,"HVSC archive exceeds size limit");juce::FileOutputStream out(file);hvsc::require(out.openedOk(),"Cannot create HVSC download");
  std::array<char,65536> buf{};juce::int64 total=0;
  for(;;){check();const auto n=in->read(buf.data(),int(buf.size()));if(n<=0)break;total+=n;hvsc::require(total<=limit&&out.write(buf.data(),size_t(n)),"Cannot write HVSC archive");if(expected>0)progress.store(int(std::min<juce::int64>(99,total*100/expected)));}
  out.flush();hvsc::require(out.getStatus().wasOk()&&total>0&&(expected<0||expected==total),"Incomplete HVSC download");
 }
public:
 std::atomic<bool> completed{false};std::atomic<int> progress{-1},extractedEntries{0};int localVersion=0;hvsc::Release remote;juce::String error;bool installedNow=false;
 HvscJob(juce::File root,bool install=false,hvsc::Release release={}):juce::Thread("HVSC collection"),directory(std::move(root)),installRequested(install),requested(std::move(release)){}
 ~HvscJob() override{signalThreadShouldExit();stopThread(-1);}
 void run() override{
  try{
   const auto root=hvscPath(directory.getChildFile("HVSC"));
   static std::mutex processMutex;std::unique_lock<std::mutex> processLock(processMutex,std::try_to_lock);hvsc::require(processLock.owns_lock(),"HVSC operation already running");
   const auto lockName=directory.getFullPathName().toLowerCase().toStdString();juce::InterProcessLock lock("BiscotHVSC-"+juce::SHA256(lockName.data(),lockName.size()).toHexString());
   hvsc::require(lock.enter(0),"HVSC operation already running");struct Unlock{juce::InterProcessLock& l;~Unlock(){l.exit();}} unlock{lock};
   hvsc::recover(root);localVersion=hvsc::installed(root);
   remote=requested.version>0?requested:fetch();
   if(installRequested&&remote.version>localVersion){
    hvsc::require(!std::filesystem::exists(root)||localVersion>0,"Existing HVSC folder is not managed by Biscot; move it before installing");
    hvsc::require(directory.createDirectory().wasOk(),"Cannot create SIDPlayer folder");
    const auto stage=directory.getNonexistentChildFile(".hvsc-download","",false);hvsc::require(stage.createDirectory().wasOk(),"Cannot create HVSC staging directory");
    struct Cleanup{std::filesystem::path p;~Cleanup(){hvsc::removeStage(p);}} cleanup{hvscPath(stage)};
    const auto archive=stage.getChildFile("collection.7z");download(remote,archive);progress.store(100);
    const auto source=hvsc::unpack(hvscPath(archive),hvscPath(stage.getChildFile("extracted")),[this]{check();},[this](int entries){extractedEntries.store(entries,std::memory_order_relaxed);});
    check();progress.store(101);hvsc::publish(source,root,remote.version);localVersion=remote.version;installedNow=true;
   }
  }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());}
  completed.store(true,std::memory_order_release);
 }
};
}
