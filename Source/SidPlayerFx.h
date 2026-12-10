// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PlayerPortablePaths.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "SidFxDelta.h"
#include "SidFxLatency.h"
#include "SidFxPlaylistMemory.h"
#include "SidFxSendRouting.h"
#include "SidSliceContent.h"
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
#include <vector>
namespace biscot {
// Player-only serial stereo insert rack; each song owns its full topology and state.
class SidPlayerFx {
public:
 static constexpr int slots=4;
 struct Saved {juce::PluginDescription description;juce::String identity;juce::MemoryBlock state;std::vector<float> parameters;bool bypass=false;bool occupied=false;int gridRows=10,gridCursor=0,gridStep=0;};
 struct Slot {Saved saved;std::unique_ptr<juce::AudioPluginInstance> instance;juce::String error;bool delta=false;SidFxDelta deltaHistory,sendHistory;std::array<std::vector<float>,2> sendScratch;};
 struct Param {juce::String name,text;float value=0,initial=0;int steps=0;bool discrete=false;};
 using Snapshot=std::array<Saved,slots>;
private:
 juce::AudioPluginFormatManager formats;
 std::array<Slot,slots> rack;
 mutable std::shared_mutex mutex;
 std::mutex configuration;
 double rate=44100.;int block=256;bool offline=false,prepared=false;
 std::optional<Snapshot> pending;std::atomic<std::uint64_t> editRevision{0},songRevision{0};SidFxStartGate startGate;SidContentGate contentGate;SidFxDelta originalHistory;
 std::atomic<int> latencySamples{0},processingError{0};std::atomic<bool> needsReset{true},ready{false},active{false},recallPending{false},readOnly{false};
 juce::MidiBuffer emptyMidi;
 std::array<bool,slots> lastSendModes{}; // audio-lock protected; silence keeps the last routing
 void updateLatencyLocked(){std::int64_t total=0;bool enabled=false;for(auto& s:rack)if(s.saved.occupied){enabled=true;if(s.instance&&!s.saved.bypass)total+=std::max(0,s.instance->getLatencySamples());}latencySamples.store(int(std::min<std::int64_t>(total,(std::numeric_limits<int>::max)())));active.store(enabled);}
 static juce::AudioProcessorParameter* param(Slot& s,int i){if(!s.instance)return nullptr;const auto& p=s.instance->getParameters();return juce::isPositiveAndBelow(i,p.size())?p[i]:nullptr;}
 bool configure(juce::AudioPluginInstance& p,juce::String& error){
  p.disableNonMainBuses();auto layout=p.getBusesLayout();
  if(layout.inputBuses.isEmpty()||layout.outputBuses.isEmpty()){error="Effect must have stereo audio input and output";return false;}
  layout.inputBuses.getReference(0)=juce::AudioChannelSet::stereo();layout.outputBuses.getReference(0)=juce::AudioChannelSet::stereo();
  if(!p.setBusesLayout(layout)||p.getTotalNumInputChannels()!=2||p.getTotalNumOutputChannels()!=2){error="Stereo insert layout unsupported";return false;}
  p.setRateAndBufferSizeDetails(rate,block);p.setNonRealtime(offline);return true;
 }
 std::unique_ptr<juce::AudioPluginInstance> instantiate(const Saved& saved,juce::String& error){
  #if defined(BISCOT_PORTABLE_PLAYER)
  auto descriptor=saved.description;descriptor.fileOrIdentifier=portablePluginPath(descriptor.fileOrIdentifier);auto p=formats.createPluginInstance(descriptor,rate,block,error);
#else
  auto p=formats.createPluginInstance(saved.description,rate,block,error);
#endif
  if(!p)return {};
  if(!configure(*p,error))return {};
  if(saved.state.getSize())p->setStateInformation(saved.state.getData(),int(saved.state.getSize()));
  if(!configure(*p,error))return {};
  p->prepareToPlay(rate,block);return p;
 }
 static std::vector<float> readParameters(juce::AudioPluginInstance& p){std::vector<float> values;values.reserve(size_t(p.getParameters().size()));for(auto* a:p.getParameters())values.push_back(a->getValue());return values;}
 static bool applyParameters(juce::AudioPluginInstance& p,const std::vector<float>& values){const auto& parameters=p.getParameters();if(values.size()!=size_t(parameters.size()))return false;for(int i=0;i<parameters.size();++i){auto* a=parameters[i];const float v=values[size_t(i)];if(std::isfinite(v)&&a->getValue()!=v)a->setValueNotifyingHost(std::clamp(v,0.f,1.f));}return true;}
 Snapshot snapshotLocked(){Snapshot out;for(int i=0;i<slots;++i){auto& s=rack[size_t(i)];if(s.instance){s.instance->getStateInformation(s.saved.state);s.saved.parameters=readParameters(*s.instance);}out[size_t(i)]=s.saved;}return out;}
 juce::String changed(){editRevision.fetch_add(1);return {};}
 void prepareHistories(Slot& s){if(!s.instance)return;const int own=std::max(0,s.instance->getLatencySamples());s.deltaHistory.prepare(block,offline?own:std::max(own,SidFxDelta::reserveLatency));s.sendHistory.prepare(block,offline?0:3*SidFxDelta::reserveLatency);for(auto& channel:s.sendScratch)channel.resize(size_t(block));}
 void replace(int i,Slot s){prepareHistories(s);std::unique_ptr<juce::AudioPluginInstance> old;{std::lock_guard<std::shared_mutex> l(mutex);auto& at=rack[size_t(i)];const bool hadRack=active.load();old=std::move(at.instance);at=std::move(s);lastSendModes[size_t(i)]=false;updateLatencyLocked();if(!hadRack&&active.load())needsReset.store(true);}if(old)old->releaseResources();}
public:
 explicit SidPlayerFx(bool render=false):offline(render){formats.addFormat(std::make_unique<juce::VST3PluginFormat>());}
 ~SidPlayerFx(){for(auto& s:rack)if(s.instance)s.instance->releaseResources();}
 // Called from host prepareToPlay; no filesystem or plugin discovery here.
 void prepare(double sr,int n){std::lock_guard<std::mutex> config(configuration);std::lock_guard<std::shared_mutex> l(mutex);const double newRate=sr>0?sr:44100.;const int newBlock=std::max(256,n);if(prepared&&rate==newRate&&block>=newBlock)return;rate=newRate;block=newBlock;for(auto& s:rack)if(s.instance){s.instance->releaseResources();s.instance->setRateAndBufferSizeDetails(rate,block);s.instance->prepareToPlay(rate,block);prepareHistories(s);}contentGate.prepare(4*SidFxDelta::reserveLatency);if(!offline)originalHistory.prepare(block,4*SidFxDelta::reserveLatency);prepared=true;needsReset.store(true);updateLatencyLocked();ready.store(!pending.has_value());}
 // The serialized topology and per-song state use stable insert IDs, so a
 // moved insert keeps its settings, while a replaced insert starts afresh.
 static juce::String encode(const Snapshot& copy){juce::XmlElement xml("BiscotSIDPlayerFX");xml.setAttribute("version",3);
  for(int i=0;i<slots;++i){const auto& s=copy[size_t(i)];if(!s.occupied)continue;auto* e=xml.createNewChildElement("Slot");e->setAttribute("index",i);e->setAttribute("id",s.identity);e->setAttribute("bypass",s.bypass);e->setAttribute("gridRows",s.gridRows);e->setAttribute("gridCursor",s.gridCursor);e->setAttribute("gridStep",s.gridStep);e->setAttribute("state",s.state.toBase64Encoding());if(!s.parameters.empty()){juce::StringArray values;for(float v:s.parameters)values.add(juce::String(double(v),9));e->setAttribute("parameters",values.joinIntoString(" "));}
#if defined(BISCOT_PORTABLE_PLAYER)
  if(juce::File::isAbsolutePath(s.description.fileOrIdentifier)){const juce::File module(s.description.fileOrIdentifier);if(module.isAChildOf(biscotDataRoot()))e->setAttribute("portableModule",module.getRelativePathFrom(biscotDataRoot()));}
#endif
  e->addChildElement(s.description.createXml().release());}return xml.toString();}
 static Snapshot decode(const juce::String& text){Snapshot copy{};if(text.isEmpty())return copy;auto xml=juce::XmlDocument::parse(text);if(!xml||!xml->hasTagName("BiscotSIDPlayerFX"))return copy;
  for(auto* e:xml->getChildIterator()){const int i=e->getIntAttribute("index",-1);if(!e->hasTagName("Slot")||i<0||i>=slots)continue;auto* d=e->getChildByName("PLUGIN");Saved s;if(!d||!s.description.loadFromXml(*d))continue;
#if defined(BISCOT_PORTABLE_PLAYER)
  const auto relative=e->getStringAttribute("portableModule");if(relative.isNotEmpty()&&!juce::File::isAbsolutePath(relative)){const auto local=biscotDataRoot().getChildFile(relative);if(local.isAChildOf(biscotDataRoot())&&local.exists())s.description.fileOrIdentifier=local.getFullPathName();}
#endif
  s.identity=e->getStringAttribute("id");if(s.identity.isEmpty())continue;s.occupied=true;s.bypass=e->getBoolAttribute("bypass");s.gridRows=std::clamp(e->getIntAttribute("gridRows",10),1,36);s.gridCursor=std::max(0,e->getIntAttribute("gridCursor",0));s.gridStep=std::clamp(e->getIntAttribute("gridStep",0),-10,10);s.state.fromBase64Encoding(e->getStringAttribute("state"));for(const auto& v:juce::StringArray::fromTokens(e->getStringAttribute("parameters")," ",""))if(v.isNotEmpty())s.parameters.push_back(v.getFloatValue());copy[size_t(i)]=std::move(s);}return copy;}
 static Snapshot withSong(const Snapshot& topology,const Snapshot& song){auto result=sidFxWithSong(topology,song);for(auto& slot:result)if(slot.occupied)for(const auto& old:song)if(old.occupied&&old.identity==slot.identity){slot.parameters=old.parameters;break;}return result;}
 static Snapshot withDefaults(const Snapshot& current,const Snapshot& previous){return withSong(current,previous);}
 void setReadOnly(bool locked){readOnly.store(locked);if(locked)clearDelta();}
 std::uint64_t revision()const noexcept{return editRevision.load();}
 bool isReady()const noexcept{return ready.load()&&!recallPending.load();}
 std::uint64_t songGeneration()const noexcept{return songRevision.load();}
 void setSnapshot(Snapshot copy){ {std::lock_guard<std::mutex> config(configuration);std::lock_guard<std::shared_mutex> l(mutex);pending=std::move(copy);recallPending.store(true);if(!prepared)ready.store(false);}if(auto* mm=juce::MessageManager::getInstanceWithoutCreating();mm&&mm->isThisTheMessageThread())restore();}
 // Only instantiate new identities on the message thread. A song change
 // recalls exposed parameters on the existing instance, never its DSP state.
 void restore(){if(offline)return;std::lock_guard<std::mutex> config(configuration);if(!prepared||!pending)return;auto copy=std::move(*pending);pending.reset();bool changedTopology=false;
  for(int i=0;i<slots;++i){auto& target=copy[size_t(i)];bool same=false;int count=0;juce::MemoryBlock previous;
   {std::shared_lock<std::shared_mutex> l(mutex);const auto& old=rack[size_t(i)];same=target.occupied&&old.saved.occupied&&old.saved.identity==target.identity&&old.instance!=nullptr;if(same){count=old.instance->getParameters().size();previous=old.saved.state;}else if(!target.occupied&&!old.saved.occupied)continue;}
   if(same){
    // Legacy playlists carry only the opaque VST3 state. Decode it in a
    // temporary instance, not in the live reverb/limiter with an active tail.
    if(target.parameters.size()!=size_t(count)&&target.state!=previous){juce::String error;auto decoder=instantiate(target,error);if(decoder){target.parameters=readParameters(*decoder);decoder->releaseResources();}}
    std::lock_guard<std::shared_mutex> l(mutex);auto& old=rack[size_t(i)];
    if(target.parameters.size()==size_t(count)){applyParameters(*old.instance,target.parameters);old.error.clear();}
    else if(target.state!=previous){old.error="Cannot recall legacy FX parameters without resetting its tail";continue;}
    else if(old.saved.parameters.size()==size_t(count)){target.parameters=old.saved.parameters;applyParameters(*old.instance,target.parameters);old.error.clear();}
    else{target.parameters=readParameters(*old.instance);old.error.clear();}
    old.saved=std::move(target);if(old.saved.bypass)old.delta=false;updateLatencyLocked();continue;
   }
   changedTopology=true;Slot s;s.saved=std::move(target);if(s.saved.occupied){s.instance=instantiate(s.saved,s.error);if(!s.instance&&s.error.isEmpty())s.error="Cannot restore VST3";}replace(i,std::move(s));
  }if(changedTopology)needsReset.store(true);songRevision.fetch_add(1);recallPending.store(false);ready.store(true);
 }
 Snapshot snapshot(){std::lock_guard<std::shared_mutex> l(mutex);return snapshotLocked();}
 // Offline instances are created on the message thread before the job starts.
 static std::unique_ptr<SidPlayerFx> cloneForExport(const Snapshot& copy,double sr,juce::String& error){auto result=std::make_unique<SidPlayerFx>(true);result->prepare(sr,256);for(int i=0;i<slots;++i){Slot s;s.saved=copy[size_t(i)];if(!s.saved.occupied||s.saved.bypass)continue;s.instance=result->instantiate(s.saved,error);if(!s.instance){error="Cannot export with "+s.saved.description.name+": "+error;return {};}result->replace(i,std::move(s));}int prefix=0;for(auto& s:result->rack)if(s.instance){s.sendHistory.prepare(result->block,prefix);prefix+=std::max(0,s.instance->getLatencySamples());}result->contentGate.prepare(result->latency());return result;}
 juce::StringArray discover(const juce::File& file,juce::OwnedArray<juce::PluginDescription>& descriptions){juce::StringArray names;if(formats.getNumFormats()==0)return names;formats.getFormat(0)->findAllTypesForFile(descriptions,file.getFullPathName());for(int i=descriptions.size();--i>=0;){auto* d=descriptions[i];if(d->isInstrument||d->name.containsIgnoreCase("Biscot1"))descriptions.remove(i);}for(auto* d:descriptions)names.add(d->name);return names;}
 juce::String load(int i,const juce::PluginDescription& d){if(readOnly.load())return "SID locked";restore();std::lock_guard<std::mutex> config(configuration);if(!ready.load())return "Player FX not prepared yet. Try again after the host prepares audio";Slot s;s.saved.description=d;s.saved.identity=juce::Uuid().toString();s.saved.occupied=true;s.instance=instantiate(s.saved,s.error);if(!s.instance)return s.error.isNotEmpty()?s.error:juce::String("Cannot load VST3");replace(i,std::move(s));return changed();}
 juce::String paste(int i,Saved saved){if(readOnly.load())return "SID locked";restore();std::lock_guard<std::mutex> config(configuration);if(!isReady())return "Player FX not ready";if(!saved.occupied)return "No copied FX";Slot s;s.saved=std::move(saved);s.saved.identity=juce::Uuid().toString();s.instance=instantiate(s.saved,s.error);if(!s.instance)return s.error.isNotEmpty()?s.error:juce::String("Cannot load copied VST3");applyParameters(*s.instance,s.saved.parameters);replace(i,std::move(s));return changed();}
 juce::String remove(int i){if(readOnly.load())return "SID locked";restore();if(!ready.load())return "Player FX not ready";replace(i,Slot{});return changed();}
 juce::String move(int from,int to){if(readOnly.load())return "SID locked";if(!ready.load())return "Player FX not ready";if(to<0||to>=slots||from==to)return {};{std::lock_guard<std::shared_mutex> l(mutex);if(!rack[size_t(from)].saved.occupied)return {};std::swap(rack[size_t(from)],rack[size_t(to)]);std::swap(lastSendModes[size_t(from)],lastSendModes[size_t(to)]);updateLatencyLocked();}return changed();}
 juce::String bypass(int i){if(readOnly.load())return "SID locked";if(!ready.load())return "Player FX not ready"; {std::lock_guard<std::shared_mutex> l(mutex);auto& s=rack[size_t(i)];if(!s.saved.occupied)return {};s.saved.bypass=!s.saved.bypass;if(s.saved.bypass)s.delta=false;updateLatencyLocked();}return changed();}
 // Delta is deliberately not in Saved: audition state never persists or exports.
 juce::String toggleDelta(int i){if(readOnly.load())return "SID locked";if(!ready.load())return "Player FX not ready";std::lock_guard<std::shared_mutex> l(mutex);auto& s=rack[size_t(i)];
  if(s.delta){s.delta=false;return "Delta Solo off";}
  if(!s.instance||s.saved.bypass)return "Delta Solo requires an active FX";
  if(!s.deltaHistory.supports(std::max(0,s.instance->getLatencySamples())))return "Delta Solo unavailable: FX latency exceeds dry history";
  s.delta=true;return "Delta Solo on";
 }
 void clearDelta(){std::lock_guard<std::shared_mutex> l(mutex);for(auto& s:rack)s.delta=false;}
 juce::String name(int i){std::shared_lock<std::shared_mutex> l(mutex);const auto& s=rack[size_t(i)];auto text="FX "+juce::String(i+1)+": ";if(!s.saved.occupied)return text+"Empty";return text+s.saved.description.name+(s.saved.bypass?". Bypassed":"")+(s.delta?(s.instance&&s.deltaHistory.supports(std::max(0,s.instance->getLatencySamples()))?". Delta Solo on":". Delta Solo suspended: latency exceeds dry history"):"")+(s.error.isNotEmpty()?". Unavailable: "+s.error:juce::String());}
 int count(int i){std::shared_lock<std::shared_mutex> l(mutex);auto& s=rack[size_t(i)];return s.instance?s.instance->getParameters().size():0;}
 int cursor(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].saved.gridCursor;}
 void cursor(int i,int p){if(readOnly.load())return;std::lock_guard<std::shared_mutex> l(mutex);auto& v=rack[size_t(i)].saved.gridCursor;if(v!=p){v=p;++editRevision;}}
 int step(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].saved.gridStep;}
 void step(int i,int n){if(readOnly.load())return;std::lock_guard<std::shared_mutex> l(mutex);auto& v=rack[size_t(i)].saved.gridStep;n=std::clamp(n,-10,10);if(v!=n){v=n;++editRevision;}}
 Param info(int i,int p){std::shared_lock<std::shared_mutex> l(mutex);Param out;if(auto* a=param(rack[size_t(i)],p)){out.name=a->getName(256);out.value=a->getValue();out.text=a->getText(out.value,256);if(out.text.isEmpty())out.text=juce::String(out.value,5);const auto unit=a->getLabel();if(unit.isNotEmpty()&&!out.text.containsIgnoreCase(unit))out.text+=" "+unit;out.initial=a->getDefaultValue();out.steps=a->getNumSteps();out.discrete=a->isDiscrete()||a->isBoolean();}return out;}
 juce::String format(int i,int p,float v){std::shared_lock<std::shared_mutex> l(mutex);if(auto* a=param(rack[size_t(i)],p)){auto t=a->getText(v,256);if(t.isNotEmpty())return t;}return juce::String(v,5);}
 juce::String set(int i,int p,float v){if(readOnly.load())return "SID locked";if(!ready.load())return "Player FX not ready";if(!std::isfinite(v))return "Invalid parameter value";{std::lock_guard<std::shared_mutex> l(mutex);if(auto* a=param(rack[size_t(i)],p)){a->beginChangeGesture();a->setValueNotifyingHost(std::clamp(v,0.f,1.f));a->endChangeGesture();updateLatencyLocked();}}return changed();}
 juce::String setText(int i,int p,const juce::String& text){if(readOnly.load())return "SID locked";float v=0;{std::shared_lock<std::shared_mutex> l(mutex);auto* a=param(rack[size_t(i)],p);if(!a)return "No parameter";v=a->getValueForText(text);}return set(i,p,v);}
 int rows(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].saved.gridRows;}
 void rows(int i,int n){if(readOnly.load())return;std::lock_guard<std::shared_mutex> l(mutex);auto& v=rack[size_t(i)].saved.gridRows;n=std::clamp(n,1,36);if(v!=n){v=n;++editRevision;}}
 bool occupied(int i){std::shared_lock<std::shared_mutex> l(mutex);return rack[size_t(i)].saved.occupied;}
 juce::String unavailable(){if(!ready.load())return "Player FX loading";std::shared_lock<std::shared_mutex> l(mutex);for(auto& s:rack)if(s.saved.occupied&&!s.saved.bypass&&!s.instance)return "Player FX unavailable: "+s.saved.description.name+". Open Player FX to bypass or replace it";return {};}
 int latency()const noexcept{return latencySamples.load();}
 bool hasActiveFx()const noexcept{return active.load();}
 juce::String processingErrorText()const{switch(processingError.load()){case 1:return "Player FX send latency exceeds the allocated history";case 2:return "Player FX latency changed while processing a send";case 3:return "Player FX not ready or unavailable";case 4:return "Player FX latency exceeds slice silence history";default:return {};}}
 // Explicit F9 audition transition only, called by the editor via the processor.
 // Reset third-party DSP on the message thread, never in the audio callback.
 // Keep the rack topology, stored parameters, bypass and Delta flags intact.
 void cutAuditionTails(){if(offline)return;std::lock_guard<std::shared_mutex> l(mutex);
  for(auto& s:rack){s.deltaHistory.reset();s.sendHistory.reset();if(s.instance)s.instance->reset();}
  // Old dry history may contain the previous audition's mixer/delay output.
  // Flush it, but keep the reported rack latency: the new dry/FX path fills
  // its lookahead with the new source, not a fragment of the preceding mix.
  originalHistory.reset();contentGate.reset();updateLatencyLocked();startGate.reset(latency());
 }
 void requestReset()noexcept{if(offline)needsReset.store(true);}
 // Acquire before rendering the SID, not after: a busy rack must never
 // consume source samples which cannot be delivered to the lookahead.
 using AudioGuard=std::unique_lock<std::shared_mutex>;
 AudioGuard beginBlock(){return AudioGuard(mutex,std::try_to_lock);}
 bool process(juce::AudioBuffer<float>& audio,const SidFxRoutingBlock* routing=nullptr,bool silence=false){auto l=beginBlock();if(!l.owns_lock()){audio.clear();return false;}return processLocked(audio,routing,silence);}
 bool processLocked(juce::AudioBuffer<float>& audio,const SidFxRoutingBlock* routing=nullptr,bool silence=false,bool original=false){processingError.store(0);if(!ready.load()||recallPending.load()){audio.clear();processingError.store(3);return false;}if(audio.getNumChannels()!=2)return false;
  if(needsReset.exchange(false)){for(auto& s:rack){s.deltaHistory.reset();s.sendHistory.reset();if(offline&&s.instance)s.instance->reset();}updateLatencyLocked();startGate.reset(latency());contentGate.reset();originalHistory.reset();}
  if(!active.load()){if(silence)audio.clear();return true;}
  // One dry history at the rack input, not a series of per-insert dry taps:
  // Original must never expose wet samples left in a downstream delay line.
  const bool dryAudition=original&&!offline;
  if(!offline){const bool aligned=originalHistory.capture(audio.getReadPointer(0),audio.getReadPointer(1),audio.getNumSamples(),latency(),dryAudition);if(dryAudition&&!aligned){audio.clear();processingError.store(1);return false;}}
  if(routing)lastSendModes=routing->send;
  int prefix=0;
  for(size_t slot=0;slot<rack.size();++slot){auto& s=rack[slot];if(!s.saved.occupied)continue;if(s.saved.bypass||dryAudition){ // explicit bypass and Original clock every instance with independent silence
    if(s.instance)for(int off=0;off<audio.getNumSamples();off+=block){const int n=std::min(block,audio.getNumSamples()-off);for(auto& c:s.sendScratch)std::fill_n(c.data(),n,0.f);float* channels[]{s.sendScratch[0].data(),s.sendScratch[1].data()};juce::AudioBuffer<float> silent(channels,2,n);s.deltaHistory.capture(channels[0],channels[1],n,0,false);s.sendHistory.capture(channels[0],channels[1],n,prefix,false);emptyMidi.clear();s.instance->processBlock(silent,emptyMidi);}continue;}
   if(!s.instance){audio.clear();processingError.store(3);return false;}
   const bool sendMode=!dryAudition&&routing&&routing->send[slot];
   for(int off=0;off<audio.getNumSamples();off+=block){const int n=std::min(block,audio.getNumSamples()-off);juce::AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,off,n);
    const int delay=std::max(0,s.instance->getLatencySamples());const bool audition=!offline&&!dryAudition&&s.delta;
    const bool aligned=s.deltaHistory.capture(view.getReadPointer(0),view.getReadPointer(1),n,delay,sendMode||audition);
    if(routing){ // keep sends warm in Insert mode too, for mode automation
     const bool valid=off+n<=sidFxSendBlockSize;
     for(int c=0;c<2;++c){auto* dest=s.sendScratch[size_t(c)].data();if(valid)std::copy_n(routing->input[slot][size_t(c)].data()+off,n,dest);else std::fill_n(dest,n,0.f);}
     const bool inputAligned=s.sendHistory.capture(s.sendScratch[0].data(),s.sendScratch[1].data(),n,prefix,sendMode);
     if(sendMode){if(!aligned||!inputAligned||!valid){audio.clear();processingError.store(1);return false;}s.sendHistory.copyAligned(view.getWritePointer(0),view.getWritePointer(1),n);}
    }
    emptyMidi.clear();s.instance->processBlock(view,emptyMidi);
    const bool stable=delay==std::max(0,s.instance->getLatencySamples());
    if(sendMode){if(!stable){audio.clear();updateLatencyLocked();if(offline)needsReset.store(true);processingError.store(2);return false;}if(audition){for(int c=0;c<2;++c)view.applyGain(c,0,n,-1.f);}else s.deltaHistory.addAligned(view.getWritePointer(0),view.getWritePointer(1),n);}
    else if(audition&&aligned&&stable)s.deltaHistory.subtract(view.getWritePointer(0),view.getWritePointer(1),n);
   }
   prefix+=std::max(0,s.instance->getLatencySamples());
  }updateLatencyLocked();
  // Original clocks each FX with silence, discards its output, and never forwards
  // dry source, sends or upstream wet tails into any instance.
  if(dryAudition)originalHistory.copyAligned(audio.getWritePointer(0),audio.getWritePointer(1),audio.getNumSamples());
  // Suppress stale output while the new input is filling the lookahead.
  // Never skip source frames: the first real input emerges after L samples.
  const int mute=startGate.consume(audio.getNumSamples());if(mute>0)audio.clear(0,mute);
  if(!contentGate.apply(audio.getWritePointer(0),audio.getWritePointer(1),audio.getNumSamples(),latency(),silence)){audio.clear();processingError.store(4);return false;}return true;
 }
 // Zero source sends during transport silence; keep the last mode (including
 // slice automation). The audio buffer may contain the built-in delay tail.
 bool processIdleLocked(juce::AudioBuffer<float>& audio,bool original=false){SidFxRoutingBlock routing{};routing.send=lastSendModes;for(int off=0;off<audio.getNumSamples();off+=sidFxSendBlockSize){const int n=std::min(sidFxSendBlockSize,audio.getNumSamples()-off);juce::AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,off,n);if(!processLocked(view,&routing,false,original))return false;}return true;}
};
}
