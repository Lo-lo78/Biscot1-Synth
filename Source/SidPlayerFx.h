// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "SidFxDelta.h"
#include "SidFxLatency.h"
#include "SidFxPlaylistMemory.h"
#include "SidFxSendRouting.h"
#include <optional>
#include <array>
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <limits>
#include <cstdint>
#include <memory>
#include <cmath>
#include <algorithm>
namespace biscot {
// Player-only serial stereo insert rack; playlist owns topology and song states.
class SidPlayerFx {
public:
 static constexpr int slots=4;
 struct Saved {juce::PluginDescription description;juce::String identity;juce::MemoryBlock state;bool bypass=false;bool occupied=false;};
 struct Slot {Saved saved;std::unique_ptr<juce::AudioPluginInstance> instance;juce::String error;int cursor=0,step=0;bool delta=false;SidFxDelta deltaHistory,sendHistory;std::array<std::vector<float>,2> sendScratch;};
 struct Param {juce::String name,text;float value=0,initial=0;int steps=0;bool discrete=false;};
 using Snapshot=std::array<Saved,slots>;
private:
 juce::AudioPluginFormatManager formats;
 std::array<Slot,slots> rack;
 mutable std::shared_mutex mutex;
 std::mutex configuration;
 double rate=44100.;int block=256;bool offline=false,prepared=false;
 std::optional<Snapshot> pending;std::atomic<std::uint64_t> editRevision{0},songRevision{0};SidFxStartGate startGate;
 std::atomic<int> latencySamples{0},processingError{0};std::atomic<bool> needsReset{true},ready{false},active{false};
 juce::MidiBuffer emptyMidi;
 void updateLatencyLocked(){std::int64_t total=0;bool enabled=false;for(auto& s:rack)if(s.saved.occupied&&!s.saved.bypass){enabled=true;if(s.instance)total+=std::max(0,s.instance->getLatencySamples());}latencySamples.store(int(std::min<std::int64_t>(total,(std::numeric_limits<int>::max)())));active.store(enabled);}
 static juce::AudioProcessorParameter* param(Slot& s,int i){if(!s.instance)return nullptr;const auto& p=s.instance->getParameters();return juce::isPositiveAndBelow(i,p.size())?p[i]:nullptr;}
 bool configure(juce::AudioPluginInstance& p,juce::String& error){
  p.disableNonMainBuses();auto layout=p.getBusesLayout();
  if(layout.inputBuses.isEmpty()||layout.outputBuses.isEmpty()){error="Effect must have stereo audio input and output";return false;}
  layout.inputBuses.getReference(0)=juce::AudioChannelSet::stereo();layout.outputBuses.getReference(0)=juce::AudioChannelSet::stereo();
  if(!p.setBusesLayout(layout)||p.getTotalNumInputChannels()!=2||p.getTotalNumOutputChannels()!=2){error="Stereo insert layout unsupported";return false;}
  p.setRateAndBufferSizeDetails(rate,block);p.setNonRealtime(offline);return true;
 }
 std::unique_ptr<juce::AudioPluginInstance> instantiate(const Saved& saved,juce::String& error){
  auto p=formats.createPluginInstance(saved.description,rate,block,error);if(!p)return {};
  if(!configure(*p,error))return {};
  if(saved.state.getSize())p->setStateInformation(saved.state.getData(),int(saved.state.getSize()));
  if(!configure(*p,error))return {};
  p->prepareToPlay(rate,block);return p;
 }
 Snapshot snapshotLocked(){Snapshot out;for(int i=0;i<slots;++i){auto& s=rack[size_t(i)];if(s.instance)s.instance->getStateInformation(s.saved.state);out[size_t(i)]=s.saved;}return out;}
 juce::String changed(){editRevision.fetch_add(1);return {};}
 void prepareHistories(Slot& s){if(!s.instance)return;const int own=std::max(0,s.instance->getLatencySamples());s.deltaHistory.prepare(block,offline?own:std::max(own,SidFxDelta::reserveLatency));s.sendHistory.prepare(block,offline?0:3*SidFxDelta::reserveLatency);for(auto& channel:s.sendScratch)channel.resize(size_t(block));}
 void replace(int i,Slot s){prepareHistories(s);std::unique_ptr<juce::AudioPluginInstance> old;{std::lock_guard<std::shared_mutex> l(mutex);auto& at=rack[size_t(i)];old=std::move(at.instance);at=std::move(s);updateLatencyLocked();needsReset.store(true);}if(old)old->releaseResources();}
public:
 explicit SidPlayerFx(bool render=false):offline(render){formats.addFormat(std::make_unique<juce::VST3PluginFormat>());}
 ~SidPlayerFx(){for(auto& s:rack)if(s.instance)s.instance->releaseResources();}
 // Called from host prepareToPlay; no filesystem or plugin discovery here.
 void prepare(double sr,int n){std::lock_guard<std::mutex> config(configuration);std::lock_guard<std::shared_mutex> l(mutex);rate=sr>0?sr:44100.;block=std::max(256,n);for(auto& s:rack)if(s.instance){s.instance->releaseResources();s.instance->setRateAndBufferSizeDetails(rate,block);s.instance->prepareToPlay(rate,block);prepareHistories(s);}prepared=true;needsReset.store(true);updateLatencyLocked();ready.store(!pending.has_value());}
 // The serialized topology and per-song state use stable insert IDs, so a
 // moved insert keeps its settings, while a replaced insert starts afresh.
 static juce::String encode(const Snapshot& copy){juce::XmlElement xml("BiscotSIDPlayerFX");xml.setAttribute("version",2);
  for(int i=0;i<slots;++i){const auto& s=copy[size_t(i)];if(!s.occupied)continue;auto* e=xml.createNewChildElement("Slot");e->setAttribute("index",i);e->setAttribute("id",s.identity);e->setAttribute("bypass",s.bypass);e->setAttribute("state",s.state.toBase64Encoding());e->addChildElement(s.description.createXml().release());}return xml.toString();}
 static Snapshot decode(const juce::String& text){Snapshot copy{};if(text.isEmpty())return copy;auto xml=juce::XmlDocument::parse(text);if(!xml||!xml->hasTagName("BiscotSIDPlayerFX"))return copy;
  for(auto* e:xml->getChildIterator()){const int i=e->getIntAttribute("index",-1);if(!e->hasTagName("Slot")||i<0||i>=slots)continue;auto* d=e->getChildByName("PLUGIN");Saved s;if(!d||!s.description.loadFromXml(*d))continue;s.identity=e->getStringAttribute("id");if(s.identity.isEmpty())continue;s.occupied=true;s.bypass=e->getBoolAttribute("bypass");s.state.fromBase64Encoding(e->getStringAttribute("state"));copy[size_t(i)]=std::move(s);}return copy;}
 static Snapshot withSong(const Snapshot& topology,const Snapshot& song){return sidFxWithSong(topology,song);}
 static Snapshot withDefaults(const Snapshot& current,const Snapshot& previous){return withSong(current,previous);}
 std::uint64_t revision()const noexcept{return editRevision.load();}
 bool isReady()const noexcept{return ready.load();}
 std::uint64_t songGeneration()const noexcept{return songRevision.load();}
 void setSnapshot(Snapshot copy){ {std::lock_guard<std::mutex> config(configuration);std::lock_guard<std::shared_mutex> l(mutex);pending=std::move(copy);ready.store(false);needsReset.store(true);}if(auto* mm=juce::MessageManager::getInstanceWithoutCreating();mm&&mm->isThisTheMessageThread())restore();}
 // Only instantiate live VST3s on the message thread. No global file is read.
 void restore(){if(offline)return;std::lock_guard<std::mutex> config(configuration);if(!prepared||!pending)return;auto copy=std::move(*pending);pending.reset();
  std::array<int,slots> cursors{},steps{};{std::shared_lock<std::shared_mutex> l(mutex);for(int i=0;i<slots;++i)if(copy[size_t(i)].occupied)for(const auto& old:rack)if(old.saved.occupied&&old.saved.identity==copy[size_t(i)].identity){cursors[size_t(i)]=old.cursor;steps[size_t(i)]=old.step;break;}}
  for(int i=0;i<slots;++i){Slot s;s.cursor=cursors[size_t(i)];s.step=steps[size_t(i)];s.saved=std::move(copy[size_t(i)]);if(s.saved.occupied){s.instance=instantiate(s.saved,s.error);if(!s.instance&&s.error.isEmpty())s.error="Cannot restore VST3";}replace(i,std::move(s));}songRevision.fetch_add(1);ready.store(true);
 }
 Snapshot snapshot(){std::lock_guard<std::shared_mutex> l(mutex);return snapshotLocked();}
 // Offline instances are created on the message thread before the job starts.
 static std::unique_ptr<SidPlayerFx> cloneForExport(const Snapshot& copy,double sr,juce::String& error){auto result=std::make_unique<SidPlayerFx>(true);result->prepare(sr,256);for(int i=0;i<slots;++i){Slot s;s.saved=copy[size_t(i)];if(!s.saved.occupied||s.saved.bypass)continue;s.instance=result->instantiate(s.saved,error);if(!s.instance){error="Cannot export with "+s.saved.description.name+": "+error;return {};}result->replace(i,std::move(s));}int prefix=0;for(auto& s:result->rack)if(s.instance){s.sendHistory.prepare(result->block,prefix);prefix+=std::max(0,s.instance->getLatencySamples());}return result;}
 juce::StringArray discover(const juce::File& file,juce::OwnedArray<juce::PluginDescription>& descriptions){juce::StringArray names;if(formats.getNumFormats()==0)return names;formats.getFormat(0)->findAllTypesForFile(descriptions,file.getFullPathName());for(int i=descriptions.size();--i>=0;){auto* d=descriptions[i];if(d->isInstrument||d->name.containsIgnoreCase("Biscot1"))descriptions.remove(i);}for(auto* d:descriptions)names.add(d->name);return names;}
 juce::String load(int i,const juce::PluginDescription& d){restore();std::lock_guard<std::mutex> config(configuration);if(!ready.load())return "Player FX not prepared yet. Try again after the host prepares audio";Slot s;s.saved.description=d;s.saved.identity=juce::Uuid().toString();s.saved.occupied=true;s.instance=instantiate(s.saved,s.error);if(!s.instance)return s.error.isNotEmpty()?s.error:juce::String("Cannot load VST3");replace(i,std::move(s));return changed();}
 juce::String remove(int i){restore();if(!ready.load())return "Player FX not ready";replace(i,Slot{});return changed();}
 juce::String move(int from,int to){if(!ready.load())return "Player FX not ready";if(to<0||to>=slots||from==to)return {};{std::lock_guard<std::shared_mutex> l(mutex);if(!rack[size_t(from)].saved.occupied)return {};std::swap(rack[size_t(from)],rack[size_t(to)]);needsReset.store(true);}return changed();}
 juce::String bypass(int i){if(!ready.load())return "Player FX not ready"; {std::lock_guard<std::shared_mutex> l(mutex);auto& s=rack[size_t(i)];if(!s.saved.occupied)return {};s.saved.bypass=!s.saved.bypass;if(s.saved.bypass)s.delta=false;updateLatencyLocked();needsReset.store(true);}return changed();}
 // Delta is deliberately not in Saved: audition state never persists or exports.
 juce::String toggleDelta(int i){if(!ready.load())return "Player FX not ready";std::lock_guard<std::shared_mutex> l(mutex);auto& s=rack[size_t(i)];
  if(s.delta){s.delta=false;return "Delta Solo off";}
  if(!s.instance||s.saved.bypass)return "Delta Solo requires an active FX";
  if(!s.deltaHistory.supports(std::max(0,s.instance->getLatencySamples())))return "Delta Solo unavailable: FX latency exceeds dry history";
  s.delta=true;return "Delta Solo on";
 }
 void clearDelta(){std::lock_guard<std::shared_mutex> l(mutex);for(auto& s:rack)s.delta=false;}
 juce::String name(int i){std::shared_lock<std::shared_mutex> l(mutex);const auto& s=rack[size_t(i)];auto text="FX "+juce::String(i+1)+": ";if(!s.saved.occupied)return text+"Empty";return text+s.saved.description.name+(s.saved.bypass?". Bypassed":"")+(s.delta?(s.instance&&s.deltaHistory.supports(std::max(0,s.instance->getLatencySamples()))?". Delta Solo on":". Delta Solo suspended: latency exceeds dry history"):"")+(s.error.isNotEmpty()?". Unavailable: "+s.error:juce::String());}
 int count(int i){std::shared_lock<std::shared_mutex> l(mutex);auto& s=rack[size_t(i)];return s.instance?s.instance->getParameters().size():0;}
 int cursor(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].cursor;}
 void cursor(int i,int p){std::lock_guard<std::shared_mutex> l(mutex);rack[size_t(i)].cursor=p;}
 int step(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].step;}
 void step(int i,int n){std::lock_guard<std::shared_mutex> l(mutex);rack[size_t(i)].step=std::clamp(n,-10,10);}
 Param info(int i,int p){std::shared_lock<std::shared_mutex> l(mutex);Param out;if(auto* a=param(rack[size_t(i)],p)){out.name=a->getName(256);out.value=a->getValue();out.text=a->getText(out.value,256);if(out.text.isEmpty())out.text=juce::String(out.value,5);const auto unit=a->getLabel();if(unit.isNotEmpty()&&!out.text.containsIgnoreCase(unit))out.text+=" "+unit;out.initial=a->getDefaultValue();out.steps=a->getNumSteps();out.discrete=a->isDiscrete()||a->isBoolean();}return out;}
 juce::String format(int i,int p,float v){std::shared_lock<std::shared_mutex> l(mutex);if(auto* a=param(rack[size_t(i)],p)){auto t=a->getText(v,256);if(t.isNotEmpty())return t;}return juce::String(v,5);}
 juce::String set(int i,int p,float v){if(!ready.load())return "Player FX not ready";if(!std::isfinite(v))return "Invalid parameter value";{std::lock_guard<std::shared_mutex> l(mutex);if(auto* a=param(rack[size_t(i)],p)){a->beginChangeGesture();a->setValueNotifyingHost(std::clamp(v,0.f,1.f));a->endChangeGesture();updateLatencyLocked();}}return changed();}
 juce::String setText(int i,int p,const juce::String& text){float v=0;{std::shared_lock<std::shared_mutex> l(mutex);auto* a=param(rack[size_t(i)],p);if(!a)return "No parameter";v=a->getValueForText(text);}return set(i,p,v);}
 bool occupied(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].saved.occupied;}
 juce::String unavailable(){if(!ready.load())return "Player FX loading";std::shared_lock<std::shared_mutex> l(mutex);for(auto& s:rack)if(s.saved.occupied&&!s.saved.bypass&&!s.instance)return "Player FX unavailable: "+s.saved.description.name+". Open Player FX to bypass or replace it";return {};}
 int latency()const noexcept{return latencySamples.load();}
 bool hasActiveFx()const noexcept{return active.load();}
 juce::String processingErrorText()const{switch(processingError.load()){case 1:return "Player FX send latency exceeds the allocated history";case 2:return "Player FX latency changed while processing a send";case 3:return "Player FX not ready or unavailable";default:return {};}}
 void requestReset()noexcept{needsReset.store(true);}
 // Acquire before rendering the SID, not after: a busy rack must never
 // consume source samples which cannot be delivered to the lookahead.
 using AudioGuard=std::unique_lock<std::shared_mutex>;
 AudioGuard beginBlock(){return AudioGuard(mutex,std::try_to_lock);}
 bool process(juce::AudioBuffer<float>& audio,const SidFxRoutingBlock* routing=nullptr){auto l=beginBlock();if(!l.owns_lock()){audio.clear();return false;}return processLocked(audio,routing);}
 bool processLocked(juce::AudioBuffer<float>& audio,const SidFxRoutingBlock* routing=nullptr){processingError.store(0);if(!ready.load()){audio.clear();processingError.store(3);return false;}if(audio.getNumChannels()!=2)return false;
  if(needsReset.exchange(false)){for(auto& s:rack){s.deltaHistory.reset();s.sendHistory.reset();if(s.instance)s.instance->reset();}updateLatencyLocked();startGate.reset(latency());}
  if(!active.load())return true;
  int prefix=0;
  for(size_t slot=0;slot<rack.size();++slot){auto& s=rack[slot];if(s.saved.bypass||!s.saved.occupied)continue;if(!s.instance){audio.clear();processingError.store(3);return false;}
   const bool sendMode=routing&&routing->send[slot];
   for(int off=0;off<audio.getNumSamples();off+=block){const int n=std::min(block,audio.getNumSamples()-off);juce::AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,off,n);
    const int delay=std::max(0,s.instance->getLatencySamples());const bool audition=!offline&&s.delta;
    const bool aligned=s.deltaHistory.capture(view.getReadPointer(0),view.getReadPointer(1),n,delay,sendMode||audition);
    if(routing){ // keep sends warm in Insert mode too, for mode automation
     const bool valid=off+n<=sidFxSendBlockSize;
     for(int c=0;c<2;++c){auto* dest=s.sendScratch[size_t(c)].data();if(valid)std::copy_n(routing->input[slot][size_t(c)].data()+off,n,dest);else std::fill_n(dest,n,0.f);}
     const bool inputAligned=s.sendHistory.capture(s.sendScratch[0].data(),s.sendScratch[1].data(),n,prefix,sendMode);
     if(sendMode){if(!aligned||!inputAligned||!valid){audio.clear();processingError.store(1);return false;}s.sendHistory.copyAligned(view.getWritePointer(0),view.getWritePointer(1),n);}
    }
    emptyMidi.clear();s.instance->processBlock(view,emptyMidi);
    const bool stable=delay==std::max(0,s.instance->getLatencySamples());
    if(sendMode){if(!stable){audio.clear();updateLatencyLocked();needsReset.store(true);processingError.store(2);return false;}if(audition){for(int c=0;c<2;++c)view.applyGain(c,0,n,-1.f);}else s.deltaHistory.addAligned(view.getWritePointer(0),view.getWritePointer(1),n);}
    else if(audition&&aligned&&stable)s.deltaHistory.subtract(view.getWritePointer(0),view.getWritePointer(1),n);
   }
   prefix+=std::max(0,s.instance->getLatencySamples());
  }updateLatencyLocked();
  // Suppress stale output while the new input is filling the lookahead.
  // Never skip source frames: the first real input emerges after L samples.
  const int mute=startGate.consume(audio.getNumSamples());if(mute>0)audio.clear(0,mute);return true;
 }
};
}
