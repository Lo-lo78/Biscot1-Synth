#include "TrackerC64FrameCells.h"
#include <juce_cryptography/juce_cryptography.h>
#include "SidV5Metadata.h"
#include "PlayerPortablePaths.h"
#include "SynthOutputRouting.h"
#include "SidHostTransport.h"
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "SidEmbeddedDigi.h"
#include "AdlibImport.h"
#include "SidMetadata.h"
#include "SidPlaylistSourceRecovery.h"
#include "SidAudioLock.h"
#include "SidSeekParallel.h"
#include "SidFragmentTempoContinuity.h"
#include "SidFragmentBpm.h"
#include "TrackerC64CycleMeasure.h"
#include "TrackerC64NativeCompiler.h"
#endif
#include <cstring>
#include "TrackerSongParameters.h"
#include "SidLfoLace.h"
#include "SidLiveOscillator1x.h"
#include "PluginProcessor.h"
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "SidPlaylistContent.h"
#endif
#include "SidWaveVolume.h"
#include "SidExportSelection.h"
#include "SidPlaylistTypeAhead.h"
#if !defined(BISCOT_PORTABLE_PLAYER)
#include "PluginEditor.h"
#endif
#include "PitchBendRouting.h"
#include "SidArpReleasePool.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <unordered_map>
#include <string_view>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <Windows.h>
#endif
// REAPER VST3 extension, kept identical to the verified LR-608 / LSampler behavior.
#if !defined(BISCOT_PORTABLE_PLAYER)
JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE("-Wnon-virtual-dtor")
#include <pluginterfaces/base/funknown.h>
#include <pluginterfaces/vst/ivsthostapplication.h>
JUCE_END_IGNORE_WARNINGS_GCC_LIKE
#endif

namespace biscot {
#if defined(BISCOT_NATIVE_SID_PLAYER)
// Installed collection wins; previously imported standalone documents remain
// usable offline if no HVSC collection is installed.
static juce::File sidHvscDocument(const char* name){
 auto base=BiscotProcessor::sidRoot();auto f=base.getChildFile("HVSC/DOCUMENTS").getChildFile(name);
 return f.existsAsFile()?f:base.getChildFile(name);
}
// Only the information panel uses this cache, on the message thread. No
// metadata parsing, disk reads, or signature matching in the audio callback.
struct BiscotProcessor::SidMetadataCache {
 std::map<std::string,std::vector<SidIdMatch>> matches;
 SidHvscPaths paths;
 SidStilIndex stil,bugs;
 std::string musicians;
 struct Stamp {juce::Time modified;juce::int64 size=-2;juce::File source;};
 Stamp pathsStamp,stilStamp,bugsStamp,musiciansStamp;
 static bool changed(const juce::File& file,Stamp& old){
  Stamp now{file.getLastModificationTime(),file.existsAsFile()?file.getSize():-1,file};
  if(now.modified==old.modified&&now.size==old.size&&now.source==old.source)return false;
  old=now;return true;
 }
 static std::string read(const juce::File& file){
  if(!file.existsAsFile()||file.getSize()>64*1024*1024)return {};
  juce::MemoryBlock data;if(!file.loadFileAsData(data)||data.getSize()==0)return {};
  return sidMetaUtf8(std::string_view(static_cast<const char*>(data.getData()),data.getSize()));
 }
 bool cached(const std::string& hash)const{return matches.find(hash)!=matches.end();}
 juce::String describe(const std::string& hash,unsigned song,const std::vector<std::uint8_t>& bytes,const std::string& author){
  auto it=matches.find(hash);
  if(it==matches.end()){
   if(matches.size()>=512)matches.clear();
   it=matches.emplace(hash,SidIdDatabase::bundled().identify(bytes)).first;
  }
  std::string result;
  const auto& found=it->second;
  if(found.empty())result="Music Player / Tracker (SIDId): Unidentified";
  else{
   result="Music Player / Tracker (SIDId): "+found.front().name;
   if(!found.front().information.empty())sidMetaAppend(result,found.front().information);
   for(size_t i=1;i<found.size();++i){sidMetaAppend(result,"Additional SIDId match: "+found[i].name);if(!found[i].information.empty())sidMetaAppend(result,found[i].information);}
  }
  const auto lengths=sidHvscDocument("Songlengths.md5"), comments=sidHvscDocument("STIL.txt"), bugFile=sidHvscDocument("BUGlist.txt"), musicianFile=sidHvscDocument("Musicians.txt");
  if(changed(lengths,pathsStamp))paths=parseSidHvscPaths(read(lengths));
  if(changed(comments,stilStamp))stil=parseSidStil(read(comments));
  if(changed(bugFile,bugsStamp))bugs=parseSidStil(read(bugFile));
  if(changed(musicianFile,musiciansStamp))musicians=read(musicianFile);
  const auto path=paths.find(sidMetaLower(hash));
  if(path!=paths.end()){
   sidMetaAppend(result,"HVSC Path: "+path->second);
   const auto notes=sidStilNotes(stil,path->second,song);
   if(!notes.empty())sidMetaAppend(result,"STIL Information:\n"+notes);
   else if(stilStamp.size<0)sidMetaAppend(result,"STIL Information: HVSC document unavailable");
   const auto bug=sidStilNotes(bugs,path->second,song);if(!bug.empty())sidMetaAppend(result,"HVSC BUGlist:\n"+bug);
   const auto musician=sidHvscMusicianRecord(musicians,path->second,author);if(!musician.empty())sidMetaAppend(result,"HVSC Musicians: "+musician);
  }else if(pathsStamp.size<0)sidMetaAppend(result,"HVSC Information: install HVSC to obtain official documents");
  return juce::String::fromUTF8(result.c_str());
 }
};
#endif

#if !defined(BISCOT_PORTABLE_PLAYER)
namespace biscot_reaper
{
using namespace Steinberg;
class IReaperHostApplication : public FUnknown
{
public:
    virtual void* PLUGIN_API getReaperApi(CStringA name) = 0;
    virtual void* PLUGIN_API getReaperParent(uint32 type) = 0;
    virtual void* PLUGIN_API reaperExtended(uint32 call, void*, void*, void*) = 0;
    static const FUID iid;
};
DECLARE_CLASS_IID(IReaperHostApplication, 0x79655E36, 0x77EE4267, 0xA573FEF7, 0x4912C27C)
DEF_CLASS_IID(IReaperHostApplication)
}

class BiscotReaperHostExtension final : public juce::VST3ClientExtensions
{
public:
    ~BiscotReaperHostExtension() override
    {
        if (host != nullptr) host->release();
    }
    void setIHostApplication(Steinberg::FUnknown* application) override
    {
        if (host != nullptr) { host->release(); host = nullptr; }
        if (application == nullptr) return;
        void* result = nullptr;
        if (application->queryInterface(biscot_reaper::IReaperHostApplication::iid, &result)
            == Steinberg::kResultOk)
            host = static_cast<biscot_reaper::IReaperHostApplication*>(result);
    }
    bool available() const noexcept { return host != nullptr; }
    bool forwardUndoKey(void* nativeMessage) const
    {
#if JUCE_WINDOWS
        auto* msg = static_cast<MSG*>(nativeMessage);
        if (!msg || msg->message != WM_KEYDOWN || msg->wParam != 'Z'
            || !(GetKeyState(VK_CONTROL)&0x8000) || (GetKeyState(VK_MENU)&0x8000)
            || (GetKeyState(VK_LWIN)&0x8000) || (GetKeyState(VK_RWIN)&0x8000)) return false;
        const auto getMain = getApi<HWND (*)()>("GetMainHwnd");
        const auto section = getApi<void* (*)(int)>("SectionFromUniqueID");
        const auto translate = getApi<int (*)(HWND, MSG*, void*)>("kbd_translateAccelerator");
        if (!getMain || !section || !translate) return false;
        const auto hwnd = getMain(); auto* mainSection = section(0);
        if (!hwnd || !IsWindow(hwnd) || !mainSection) return false;
        MSG forwarded = *msg; forwarded.hwnd = hwnd;
        translate(hwnd, &forwarded, mainSection);
        // The chord belongs exclusively to the host, even if unassigned.
        return true;
#else
        juce::ignoreUnused(nativeMessage);return false;
#endif
    }
    bool toggleTransport() const {
        if(const auto command=getApi<void (*)(int,int)>("Main_OnCommand")){command(40044,0);return true;}
        return false;
    }
    int getActive(const BiscotProcessor& processor, juce::AudioProcessorParameter* param) const
    {
        const auto fx = findFocusedFx(processor, param);
        if (!fx) return -1;
        const auto getEnvelope = getApi<void* (*)(void*, int, int, bool)>("GetFXEnvelope");
        const auto attribute = getApi<bool (*)(void*, const char*, char*, bool)>("GetSetEnvelopeInfo_String");
        if (!getEnvelope || !attribute) return -1;
        auto* env = getEnvelope(fx.track, fx.index, fx.parameter, false);
        if (env == nullptr) return 0;
        char text[32] = {};
        if (!attribute(env, "ACTIVE", text, false)) return -1;
        return text[0] == '1' ? 1 : text[0] == '0' ? 0 : -1;
    }
    bool toggle(BiscotProcessor& processor, juce::AudioProcessorParameter* param) const
    {
        const auto fx = findFocusedFx(processor, param);
        if (!fx) return false;
        const auto getEnvelope = getApi<void* (*)(void*, int, int, bool)>("GetFXEnvelope");
        const auto attribute = getApi<bool (*)(void*, const char*, char*, bool)>("GetSetEnvelopeInfo_String");
        if (!getEnvelope || !attribute) return false;
        void* env = getEnvelope(fx.track, fx.index, fx.parameter, false);
        bool wasActive = false;
        if (env != nullptr)
        {
            char active[32] = {};
            if (!attribute(env, "ACTIVE", active, false)
                || (active[0] != '0' && active[0] != '1')) return false;
            wasActive = active[0] == '1';
        }
        if (!wasActive && env == nullptr)
            env = getEnvelope(fx.track, fx.index, fx.parameter, true);
        if (env == nullptr) return false;
        auto set = [attribute, env](const char* name, const char* value)
        {
            char text[2] { value[0], 0 };
            return attribute(env, name, text, true);
        };
        if (!set("ACTIVE", wasActive ? "0" : "1")) return false;
        if (wasActive)
        {
            set("ARM", "0");
            set("VISIBLE", "0");
        }
        else
        {
            set("VISIBLE", "1");
            set("ARM", "1");
        }
        if (const auto adjust = getApi<void (*)(bool)>("TrackList_AdjustWindows")) adjust(false);
        if (const auto update = getApi<void (*)()>("UpdateArrange")) update();
        return true;
    }
private:
    template <class T> T getApi(const char* name) const
    {
        return host != nullptr ? reinterpret_cast<T>(host->getReaperApi(name)) : nullptr;
    }
    struct FocusedFx
    {
        void* track = nullptr;
        int index = -1, parameter = -1;
        explicit operator bool() const { return track != nullptr && index >= 0 && parameter >= 0; }
    };
    FocusedFx findFocusedFx(const BiscotProcessor& processor, juce::AudioProcessorParameter* param) const
    {
        if (host == nullptr || param == nullptr) return {};
        // Guard against touching another instance, project, take, or track.
        auto* owner = host->getReaperParent(1);
        if (owner == nullptr) return {};
        const auto focused = getApi<bool (*)(int, int*, int*, int*, int*, int*)>("GetTouchedOrFocusedFX");
        const auto getTrack = getApi<void* (*)(void*, int)>("GetTrack");
        const auto getMaster = getApi<void* (*)(void*)>("GetMasterTrack");
        const auto getParamName = getApi<bool (*)(void*, int, int, char*, int)>("TrackFX_GetParamName");
        if (!focused || !getTrack || !getMaster || !getParamName) return {};
        int trackIdx = -2, itemIdx = -2, takeIdx = -2, fxIdx = -1, ignored = -1;
        if (!focused(1, &trackIdx, &itemIdx, &takeIdx, &fxIdx, &ignored)
            || itemIdx != -1 || fxIdx < 0) return {};
        void* focusedTrack = trackIdx == -1 ? getMaster(nullptr) : getTrack(nullptr, trackIdx);
        if (focusedTrack == nullptr || focusedTrack != owner) return {};
        const int parameter = processor.getParameters().indexOf(param);
        if (parameter < 0) return {};
        char name[512] = {};
        if (!getParamName(owner, fxIdx, parameter, name, int(sizeof(name)))) return {};
        if (!juce::String::fromUTF8(name).trim().equalsIgnoreCase(param->getName(512).trim())) return {};
        return { owner, fxIdx, parameter };
    }
    biscot_reaper::IReaperHostApplication* host = nullptr;
};

juce::VST3ClientExtensions* BiscotProcessor::getVST3ClientExtensions()
{
    return reaperHostExtension.get();
}
bool BiscotProcessor::forwardReaperUndoKey(void* message) const {return reaperHostExtension&&reaperHostExtension->forwardUndoKey(message);}
bool BiscotProcessor::toggleReaperTransport() const{return reaperHostExtension&&reaperHostExtension->toggleTransport();}
bool BiscotProcessor::hasReaperEnvelopeApi() const noexcept
{
    return reaperHostExtension != nullptr && reaperHostExtension->available();
}
int BiscotProcessor::getReaperEnvelopeActive(juce::AudioProcessorParameter* p) const
{
    return reaperHostExtension != nullptr ? reaperHostExtension->getActive(*this, p) : -1;
}
bool BiscotProcessor::toggleReaperEnvelopeActive(juce::AudioProcessorParameter* p)
{
    return reaperHostExtension != nullptr && reaperHostExtension->toggle(*this, p);
}

#else
class BiscotReaperHostExtension {};
juce::VST3ClientExtensions* BiscotProcessor::getVST3ClientExtensions(){return nullptr;}
bool BiscotProcessor::forwardReaperUndoKey(void*) const{return false;}
bool BiscotProcessor::toggleReaperTransport() const{return false;}
bool BiscotProcessor::hasReaperEnvelopeApi() const noexcept{return false;}
int BiscotProcessor::getReaperEnvelopeActive(juce::AudioProcessorParameter*) const{return -1;}
bool BiscotProcessor::toggleReaperEnvelopeActive(juce::AudioProcessorParameter*){return false;}
#endif

namespace {
constexpr double pi=3.14159265358979323846;
float limit(float x,float low,float high){return juce::jlimit(low,high,x);}
int integer(float value){return juce::roundToInt(value);}
float gain(float db){return std::pow(10.f,db/20.f);}
float randomUnit(uint32_t& s){s^=s<<13;s^=s>>17;s^=s<<5;return (float)(s&0xffffffu)/8388607.5f-1.f;}
}
juce::AudioProcessorValueTreeState::ParameterLayout BiscotProcessor::createLayout(bool synthOnly){
 juce::AudioProcessorValueTreeState::ParameterLayout layout;
 if(synthOnly)return layout; // DSP-only child reads the parent's second host bank.
 auto addCatalogParameter=[&layout](const ParameterDef& d,const juce::String& prefix=juce::String{}){
  const auto pid=juce::ParameterID{BiscotProcessor::id(d.index),1};const auto name=prefix+juce::String(d.name);
  if(d.choices && d.choices[0]){
   juce::StringArray options;options.addTokens(juce::String(d.choices),"|","");
   layout.add(std::make_unique<juce::AudioParameterChoice>(pid,name,options,integer(d.initial)));
  }else if(d.step>=1.f){
   layout.add(std::make_unique<juce::AudioParameterInt>(pid,name,integer(d.low),integer(d.high),integer(d.initial)));
  }else{
   auto range=juce::NormalisableRange<float>(d.low,d.high,d.step>0?d.step:0.001f);
   layout.add(std::make_unique<juce::AudioParameterFloat>(pid,name,range,d.initial));
  }
 };
 // Preserve the existing index of Song Select and Song Transport in REAPER:
 // the new operator switches are appended AFTER those two host parameters.
 for(const auto& d:catalog)if(d.index<256)addCatalogParameter(d);
 // The old Song Trigger ID is retained so saved host automation remains mapped,
 // but choosing a song no longer starts it. Transport is a distinct parameter.
 layout.add(std::make_unique<juce::AudioParameterInt>(
  juce::ParameterID{"trackerSongTrigger",1},"Song Select",0,99,0));
 layout.add(std::make_unique<juce::AudioParameterChoice>(
  juce::ParameterID{"trackerSongTransport",1},"Song Transport",
  juce::StringArray{"Stop","Pause","Play"},0));
 for(const auto& d:catalog)if(d.index>=256&&d.index<=261)addCatalogParameter(d);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 auto addSidParameter=[&layout](const SidPlayerParameter& d){
  const juce::String label=d.name;const auto name=label.startsWith("SID ")?label:"SID "+label;
  if(std::string_view(d.id)=="sidTrigger")layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{d.id,1},name,juce::NormalisableRange<float>(0.f,1.f,.5f),0.f,juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v,int){return juce::String(v<.25f?"Off":v<.75f?"Pause":"Play");})));
  else if(sidIsWaveChoice(d)){
   // AudioParameterChoice stores zero-based indices, so use a signed integer
   // parameter with labels to retain the old APVTS and playlist raw values.
   auto attributes=juce::AudioParameterIntAttributes()
    .withStringFromValueFunction([](int v,int){return juce::String(sidWaveChoiceName(v));})
    .withValueFromStringFunction([](const juce::String& text){for(int v=-1;v<=15;++v)if(text.equalsIgnoreCase(sidWaveChoiceName(v)))return v;return std::clamp(text.getIntValue(),-1,15);});
   layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{d.id,1},name,-1,8,0,attributes));
  }
  else if(const auto* values=sidPlayerChoices(d)){juce::StringArray choices;choices.addTokens(juce::String(values),"|","");layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{d.id,1},name,choices,int(d.initial)));}
  else if(d.step<1.f){
   juce::NormalisableRange<float> range(d.min,d.max,d.step);
   if(sidIsFineCutoff(size_t(&d-sidPlayerParameters.data()))){
    // Float interval multiplication from the negative minimum can move zero
    // by a few ULPs. Use the same decimal snap as the player grid, retaining
    // the advertised VST3 interval and exact neutral values for both controls.
    range=juce::NormalisableRange<float>(d.min,d.max,{},{},[d](float,float,float v){return float(sidGridQuantize(d,v));});range.interval=d.step;
   }
   layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{d.id,1},name,range,d.initial));
  }
  else layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{d.id,1},name,int(d.min),int(d.max),int(d.initial)));
 };
 for(size_t i=0;i<sidOutputFirst;++i)addSidParameter(sidPlayerParameters[i]);
#endif
 // Keep every prior host position; new synth gains follow the original SID parameters.
 for(const auto& d:catalog)if(d.index>=262&&d.index<=264)addCatalogParameter(d);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 // TEST10: append routing AFTER all previously exposed host parameters.
 for(size_t i=sidOutputFirst;i<sidLegacyCount;++i)addSidParameter(sidPlayerParameters[i]);
#endif
 // TEST11: preserve the position of all TEST10 host parameters.
 for(const auto& d:catalog)if(d.index>=265&&d.index<=268)addCatalogParameter(d);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 for(size_t i=sidLegacyCount;i<sidFilterInputGainIndex;++i)addSidParameter(sidPlayerParameters[i]);
#endif
 // TEST18: append after all existing SID and synth host parameters.
 for(const auto& d:catalog)if(d.index>=269&&d.index<=274)addCatalogParameter(d); // per-note Digi edits are local, not host proxies
 #if defined(BISCOT_NATIVE_SID_PLAYER)
 for(size_t i=sidFilterInputGainIndex;i<sidDelaySendFirst;++i)addSidParameter(sidPlayerParameters[i]);
 // Append only: existing host parameter indices and normalized values remain stable.
 // Channel retains its TEST05 position; exclusive mode is appended next.
 #endif
 for(const auto& d:catalog)if(d.index>=295&&d.index<=312&&!isDigiLocalParameter(d.index))addCatalogParameter(d); // preserve prior host indices
#if defined(BISCOT_NATIVE_SID_PLAYER)
 for(size_t i=sidDelaySendFirst;i<sidShapeFirst;++i)addSidParameter(sidPlayerParameters[i]);
#endif
 if(!synthOnly){
  for(const auto& d:dualControls)if(d.index<=dualPan2)addCatalogParameter(d,d.index==dualMode1?juce::String("Dual SID "):d.index==dualMode2?juce::String("Legacy SID 2 "):juce::String{});
  for(auto d:catalog)if(d.index<=312&&dualCopiesParameter(d.index)){d.index+=dualSecondBase;addCatalogParameter(d,"SID 2 ");}
  // Append after the complete TEST31.78 bank, preserving host parameter positions.
  for(const auto& d:dualControls)if(d.index>dualPan2&&d.index<=dualChordMaster2)addCatalogParameter(d,d.index==dualChordMaster1?"SID 1 ":"SID 2 ");
  for(const auto& d:dualControls)if(d.index>=dualChordPan1&&d.index<=dualChordPan2)addCatalogParameter(d,"Chord 6 ");
  for(const auto& d:dualControls)if(d.index>=soundTrackerPattern&&dualLocalControl(d.index)){
   const int op=soundTrackerControlOp(d.index);
   // Preserve the established Op1 host names and parameter indices.
   const auto prefix=soundTrackerOwnerControl(d.index)?juce::String(d.index>=soundTrackerOwnerId(true,0)?"SID 2 ":"SID 1 "):d.index<=soundTrackerBpm2?(d.index>=soundTrackerPattern2?juce::String("SID 2 "):juce::String{}):
    juce::String(soundTrackerCorrespondingChip(d.index,true)==d.index?"SID 2 ":"SID 1 ")+"Op"+juce::String(op+1)+" ";
   addCatalogParameter(d,prefix);
  }
 }
#if defined(BISCOT_NATIVE_SID_PLAYER)
 for(size_t i=sidShapeFirst;i<sidNoiseSynthesisFirst;++i)addSidParameter(sidPlayerParameters[i]);
#endif
 // TEST32.17: append both banks after every pre-existing host parameter.
 for(const auto& d:catalog)if(d.index>=313&&d.index<319)addCatalogParameter(d);
 if(!synthOnly)for(auto d:catalog)if(d.index>=313&&d.index<319&&dualCopiesParameter(d.index)){d.index+=dualSecondBase;addCatalogParameter(d,"SID 2 ");}
 for(const auto& d:catalog)if(d.index>=319&&d.index<=345)addCatalogParameter(d);
 if(!synthOnly)for(auto d:catalog)if(d.index>=319&&d.index<=345&&dualCopiesParameter(d.index)){d.index+=dualSecondBase;addCatalogParameter(d,"SID 2 ");}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 for(size_t i=sidNoiseSynthesisFirst;i<sidWaveVolumeFirst;++i)addSidParameter(sidPlayerParameters[i]);
 if(!synthOnly)layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"sidFragmentSynthMode",1},"Single SID Fragments Mode",false));
#endif
 for(const auto& d:catalog)if(d.index>=346&&d.index<349)addCatalogParameter(d);
 if(!synthOnly)for(auto d:catalog)if(d.index>=346&&d.index<349&&dualCopiesParameter(d.index)){d.index+=dualSecondBase;addCatalogParameter(d,"SID 2 ");}
 for(const auto& d:catalog)if(d.index>=349)addCatalogParameter(d);
 if(!synthOnly)for(auto d:catalog)if(d.index>=349&&dualCopiesParameter(d.index)){d.index+=dualSecondBase;addCatalogParameter(d,"SID 2 ");}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 for(size_t i=sidWaveVolumeFirst;i<sidChipVolumeFirst;++i)addSidParameter(sidPlayerParameters[i]);
 #if !defined(BISCOT_PORTABLE_PLAYER)
 if(!synthOnly)for(const auto& d:oplSynthDefs){const unsigned f=unsigned(d.index-oplSynthBase);addCatalogParameter(d,f>=oplGlobalCount&&f<oplCount?"YM3812 Voice "+juce::String((f-oplGlobalCount)/oplVoiceStride+1)+" ":juce::String("YM3812 "));}
 if(!synthOnly)addCatalogParameter(dawTransportTargetDef); // append after the complete 0.99.93 host bank
 #endif
 // Keep every existing VST parameter ordinal, including the FM synth and DAW target.
 for(size_t i=sidChipVolumeFirst;i<sidPlayerParameters.size();++i)addSidParameter(sidPlayerParameters[i]);
#endif
 return layout;
}
namespace {
 juce::File globalVolumeFile(){
#if defined(BISCOT_PORTABLE_PLAYER)
  return portableSettings().getChildFile("GlobalVolume.txt");
#else
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Lo-lo78").getChildFile("Biscot1 Synth").getChildFile("GlobalVolume.txt");
#endif
 }
 int readGlobalVolume(){const auto text=globalVolumeFile().loadFileAsString().trim();if(text.isEmpty()||text.length()>3||!text.containsOnly("0123456789"))return monitorVolumeDefault;const int value=text.getIntValue();return value>=0&&value<=100?value:monitorVolumeDefault;}
 // Shared by all instances of this binary in the same process, initialized off the audio thread.
 std::atomic<int>& globalVolumePreference(){static std::atomic<int> level{readGlobalVolume()};return level;}
}
int BiscotProcessor::globalVolume()const noexcept{return globalVolumePreference().load(std::memory_order_relaxed);}
void BiscotProcessor::setGlobalVolume(int level){
 level=monitorVolumeClamp(level);if(globalVolumePreference().exchange(level,std::memory_order_relaxed)==level)return;
 const auto path=globalVolumeFile();if(path.getParentDirectory().createDirectory().wasOk())path.replaceWithText(juce::String(level));
}
void BiscotProcessor::applyMonitorVolume(juce::AudioBuffer<float>& buffer)noexcept{
 // The host always receives the final output gain, including offline bounces.
 // Biscot internal SID exports use the independent offline renderer.
 monitorRamp.setTarget(globalVolume());
 if(monitorRamp.settled()){const auto gain=monitorRamp.gain();if(gain!=1.f)buffer.applyGain(gain);return;}
 for(int i=0;i<buffer.getNumSamples();++i){const float gain=monitorRamp.next();for(int c=0;c<buffer.getNumChannels();++c)buffer.getWritePointer(c)[i]*=gain;}
}
BiscotProcessor::BiscotProcessor():BiscotProcessor(false){}
BiscotProcessor::BiscotProcessor(bool synthOnly):AudioProcessor(BusesProperties().withOutput("Mix",juce::AudioChannelSet::stereo(),true)
 .withOutput("Output 3/4",juce::AudioChannelSet::stereo(),false)
 .withOutput("Output 5/6",juce::AudioChannelSet::stereo(),false)
 .withOutput("Output 7/8",juce::AudioChannelSet::stereo(),false)
 .withOutput("Output 9/10",juce::AudioChannelSet::stereo(),false)
 .withOutput("Output 11/12",juce::AudioChannelSet::stereo(),false)
 .withOutput("Output 13/14",juce::AudioChannelSet::stereo(),false)),
 state(*this,nullptr,"BISCOT1",createLayout(synthOnly)),synthOnlyEngine(synthOnly){
 if(synthOnlyEngine)return; // no host/player/tracker infrastructure in the second DSP engine
 (void)globalVolumePreference(); // load once before audio callbacks
#if !defined(BISCOT_PORTABLE_PLAYER)
 if(!synthOnlyEngine)reaperHostExtension=std::make_unique<BiscotReaperHostExtension>();
#endif
 for(const auto& d:catalog)parameters[(size_t)d.index]=state.getRawParameterValue(id(d.index));
 if(!synthOnlyEngine){
  for(const auto& d:dualControls)if(dualLocalControl(d.index))dualControlValues[size_t(d.index-dualConfig)]=state.getRawParameterValue(id(d.index));
  for(const auto& d:catalog)if(dualCopiesParameter(d.index))dualSecondValues[size_t(d.index)]=state.getRawParameterValue(id(dualSecondBase+d.index));
 }
 hostSongTriggerParameter=state.getRawParameterValue("trackerSongTrigger");
 hostSongTransportParameter=state.getRawParameterValue("trackerSongTransport");
#if defined(BISCOT_NATIVE_SID_PLAYER)
 fragmentSynthModeParam=state.getRawParameterValue("sidFragmentSynthMode");
 for(size_t i=0;i<sidParams.size();++i)sidParams[i]=state.getRawParameterValue(sidPlayerParameters[i].id);
 #if !defined(BISCOT_PORTABLE_PLAYER)
 for(size_t i=0;i<oplSynthValues.size();++i)oplSynthValues[i]=state.getRawParameterValue(id(oplSynthBase+int(i)));
 dawTransportParameter=state.getRawParameterValue(id(dawTransportTargetId));
 #endif
#endif
 for(auto& a:trackerOverrideMask)a.store(false,std::memory_order_relaxed);
 trackerPlayable.store(std::make_shared<const TrackerPlayablePattern>(compileTrackerPattern(trackerPatterns.at(0))));
 soundTrackerBank.store(std::make_shared<const SoundTrackerBank>(compileSoundTrackerBank(trackerPatterns)));
 trackerMidiMap.store(std::make_shared<const TrackerMidiMap>(compileTrackerMidiMap(trackerPatterns)));
 songPlayable.store(std::make_shared<const TrackerPlayableSong>(compileTrackerSong(trackerSongs.at(0),0,trackerPatterns)));
 songMidiMap.store(std::make_shared<const TrackerSongMidiMap>(compileTrackerSongMidiMap(trackerSongs,trackerPatterns)));
 songChainMap.store(std::make_shared<const TrackerSongChainMap>(compileTrackerSongChainMap(trackerSongs,trackerPatterns)));
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(!synthOnlyEngine){startTimerHz(30);
 sidSeekWorker=std::thread([this]{sidSeekLoop();});
 digiWorker=std::thread([this]{digiWorkerLoop();});
 fragmentWorker=std::thread([this]{fragmentWorkerLoop();});
 #if !defined(BISCOT_PORTABLE_PLAYER)
 fragmentSynthWorker=std::thread([this]{fragmentSynthWorkerLoop();});
 #endif
 }
#endif
 }
BiscotProcessor::~BiscotProcessor(){
 if(synthOnlyEngine)return;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 stopTimer();
 stopNativeTracker();clearNativeTrackerSongArchives();
 sidSliceCopyExit.store(true);if(sidSliceCopyWorker.joinable())sidSliceCopyWorker.join();
 fragmentCaptureExit.store(true);if(fragmentCaptureWorker.joinable())fragmentCaptureWorker.join();
 fragmentExit.store(true);if(fragmentSynthWorker.joinable())fragmentSynthWorker.join();stopFragment();if(fragmentWorker.joinable())fragmentWorker.join();
 digiExit.store(true);digiJobWake.notify_all();if(digiWorker.joinable())digiWorker.join();
 {std::lock_guard<std::mutex> lock(sidMutex);sidSeekExit=true;sidSeekWake.notify_all();}
 if(sidSeekWorker.joinable())sidSeekWorker.join();
 {std::lock_guard<std::mutex> lock(sidMutex);cancelLiveCaptureLocked();dropPlayerTraceLocked();}
 {std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);storeSidRegions();captureSidMix();}
#endif
}
bool BiscotProcessor::isBusesLayoutSupported(const BusesLayout& l)const{
 if(l.outputBuses.size()!=7 || !l.inputBuses.isEmpty())return false;
 for(int i=0;i<7;++i){const auto a=l.outputBuses[(size_t)i];
  if(i==0 && a!=juce::AudioChannelSet::stereo())return false;
  if(i>0 && a!=juce::AudioChannelSet::stereo() && !a.isDisabled())return false;
 }
 return true;
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
juce::File BiscotProcessor::sidRoot(){
#if defined(BISCOT_PORTABLE_PLAYER)
 return biscotDataRoot().getChildFile("SIDPlayer");
#else
 return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Biscot1-Synth").getChildFile("SIDPlayer");
#endif
}
juce::File BiscotProcessor::sidBrowseFolder() const{
 auto text=sidRoot().getChildFile("LastSIDFolder.txt").loadFileAsString().trim();
 auto folder=juce::File::isAbsolutePath(text)?juce::File(text):juce::File();
#if defined(BISCOT_PORTABLE_PLAYER)
 if(text.isNotEmpty()&&!juce::File::isAbsolutePath(text))folder=biscotDataRoot().getChildFile(text);
#endif
 #if defined(BISCOT_PORTABLE_PLAYER)
 return folder.isDirectory()?folder:sidLibrary();
#else
 return folder.isDirectory()?folder:juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
#endif
}
void BiscotProcessor::rememberSidBrowseFolder(const juce::File& folder){if(folder.isDirectory()&&sidRoot().createDirectory().wasOk()){
#if defined(BISCOT_PORTABLE_PLAYER)
 sidRoot().getChildFile("LastSIDFolder.txt").replaceWithText(folder.isAChildOf(biscotDataRoot())?folder.getRelativePathFrom(biscotDataRoot()):folder.getFullPathName());
#else
 sidRoot().getChildFile("LastSIDFolder.txt").replaceWithText(folder.getFullPathName());
#endif
 }}
juce::ValueTree BiscotProcessor::sidPlaylistTree() const{
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);return state.state.getChildWithName("SIDPlaylist");}
static double sidStoredRippleSeconds(const juce::ValueTree& entry,double start,double end){
 double removed=0.;auto markers=entry.getChildWithName("SIDRegions");for(int i=0;i<markers.getNumChildren();++i){auto n=markers.getChild(i);if(n.hasType("Region")&&sidSliceContent(int(n.getProperty("content",0)))==SidSliceContent::ripple){const double a=double(n.getProperty("start",-1.)),b=double(n.getProperty("end",-1.));if(std::isfinite(a)&&std::isfinite(b)&&a>=0&&b>a)removed+=std::max(0.,std::min(end,b)-std::max(start,a));}}return removed;
}
static SidTraceSet readSidClip(const juce::ValueTree& entry){
 SidTraceSet traces;auto node=entry.getChildWithName("SIDTraceSource");
 if(!node.isValid()||int(node.getProperty("version",0))!=1||node.getNumChildren()<1||node.getNumChildren()>int(sidMaxChips))return {};
 size_t total=0;for(int i=0;i<node.getNumChildren();++i){auto c=node.getChild(i);auto str=c.getProperty("data").toString();if(!c.hasType("Chip")||size_t(str.length())>(SidTrace::maxBytes-total)*4/3+8)return {};juce::MemoryOutputStream bin;if(!juce::Base64::convertFromBase64(bin,str)||bin.getDataSize()>SidTrace::maxBytes-total)return {};total+=bin.getDataSize();auto trace=decodeSidTrace(static_cast<const std::uint8_t*>(bin.getData()),bin.getDataSize());if(!trace)return {};traces.push_back(std::move(trace));}
 if(!sidPlaylistTraceValid(traces)||int(entry.getProperty("capturedMs",0))!=std::max(1,int(std::llround(1000.*double(traces.front()->cycles)/traces.front()->initial.clock))))return {};return traces;
}
static bool sidIsMix(const juce::ValueTree& e){return e.getChildWithName("SIDMixSource").isValid();}
static SidMixTraceSequence readSidMix(const juce::ValueTree& e){
 SidMixTraceSequence result;auto node=e.getChildWithName("SIDMixSource");if(!node.isValid()||int(node.getProperty("version",0))!=1||node.getNumChildren()<1||node.getNumChildren()>128)return {};
 size_t bytes=0;int total=0;for(int i=0;i<node.getNumChildren();++i){auto part=node.getChild(i);if(!part.hasType("Part"))return {};auto traces=readSidClip(part);const int ms=int(part.getProperty("capturedMs",0));if(traces.empty()||ms<1||ms>3600000-total)return {};for(auto& t:traces){const size_t n=1024+t->events.size()*10;if(n>SidTrace::maxBytes-bytes)return {};bytes+=n;}total+=ms;result.push_back({std::move(traces),ms});}
 return total==int(e.getProperty("capturedMs",0))?std::move(result):SidMixTraceSequence{};
}
static juce::ValueTree writeSidMix(const SidMixTraceSequence& sequence){
 juce::ValueTree source("SIDMixSource");source.setProperty("version",1,nullptr);size_t total=0;if(sequence.empty()||sequence.size()>128)return {};
 for(const auto& item:sequence){if(!sidPlaylistTraceValid(item.traces)||item.milliseconds<1||item.milliseconds!=int(std::llround(1000.*double(item.traces.front()->cycles)/item.traces.front()->initial.clock)))return {};juce::ValueTree part("Part"),trace("SIDTraceSource");part.setProperty("capturedMs",item.milliseconds,nullptr);trace.setProperty("version",1,nullptr);
  for(const auto& t:item.traces){const auto bytes=encodeSidTrace(*t);if(bytes.empty()||bytes.size()>SidTrace::maxBytes-total)return {};total+=bytes.size();juce::ValueTree chip("Chip");chip.setProperty("data",juce::Base64::toBase64(bytes.data(),bytes.size()),nullptr);trace.addChild(chip,-1,nullptr);}part.addChild(trace,-1,nullptr);source.addChild(part,-1,nullptr);
 }return source;
}
static bool sidIsClip(const juce::ValueTree& e){return e.getProperty("file").toString().endsWithIgnoreCase(".sidclip");}
static bool sidValidLink(const juce::ValueTree& e){auto name=e.getProperty("file").toString();return e.hasType("SID")&&name==juce::File::createLegalFileName(name)&&(sidIsClip(e)?(sidIsMix(e)?!readSidMix(e).empty():!readSidClip(e).empty()):(name.endsWithIgnoreCase(".sid")||name.endsWithIgnoreCase(".bopl")));}
static int sidEntryEnd(const juce::ValueTree& entry,const SidPersonalLengths& db,const std::string& hash,unsigned song,SidLengthMode mode){
 const int end=int(entry.getProperty("trimEnd",-1));
 if(sidIsClip(entry)){const int length=int(entry.getProperty("capturedMs",0));return end>0?std::min(end,length):length;}
 const int manual=int(entry.getProperty("manualLengthMs",-1));
 return sidTrackEnd(mode==SidLengthMode::manual&&manual>0?manual:effectiveSidLength(db,hash,song,mode),end);
}
static juce::String sidTime(int ms){return ms==0?juce::String("0.00"):juce::String(sidLengthLabel(ms,true));}
static SidLengthMode sidRowMode(const juce::ValueTree& row,const juce::ValueTree& tree){
 return static_cast<SidLengthMode>(std::clamp(int(row.getProperty("lengthMode",tree.getProperty("lengthMode",0))),0,2));
}
static void sidStoreHeaderFields(juce::ValueTree entry,const SidTuneInfo& info){
 const auto field=[&](unsigned i){const char* p=i<info.numberOfInfoStrings()?info.infoString(i):nullptr;return p?juce::String::createStringFromData(p,int(std::strlen(p))).trim():juce::String();};
 entry.setProperty("author",field(1),nullptr);entry.setProperty("released",field(2),nullptr);
}
std::vector<juce::StringArray> BiscotProcessor::sidEntryColumns(juce::StringArray* shortNames) const{
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 std::vector<juce::StringArray> out;auto tree=sidPlaylistTree();out.reserve(size_t(tree.getNumChildren()));
 if(shortNames)shortNames->clear();
 for(int i=0;i<tree.getNumChildren();++i){auto e=tree.getChild(i);auto title=e.getProperty("title",e.getProperty("file")).toString();
  if(title.endsWithIgnoreCase(".sid"))title=title.dropLastCharacters(4);
  auto hash=e.getProperty("md5").toString().toStdString();auto song=unsigned(std::max(1,int(e.getProperty("song",e.getProperty("startSong",1)))));
  if(int(e.getProperty("song",0))==0)song=unsigned(std::max(1,int(e.getProperty("startSong",1))));
  const auto mode=sidRowMode(e,tree);const auto length=sidEntryEnd(e,personalSidLengths,hash,song,mode);
  const int start=std::max(0,int(e.getProperty("trimStart",0))), end=int(e.getProperty("trimEnd",-1));
  const auto duration=length>0?sidTime(std::max(0,sidTrackDuration(start,length)-int(std::llround(std::min(double(sidTrackDuration(start,length))/1000.,sidStoredRippleSeconds(e,start/1000.,length/1000.))*1000.)))):mode==SidLengthMode::infinite?juce::String("Infinite"):juce::String("Length unknown");
  const int count=int(e.getProperty("songs",0));
  juce::StringArray fields;const auto author=e.getProperty("author").toString(),released=e.getProperty("released").toString();
  fields.add(author.isEmpty()?juce::String("Unknown author"):author);fields.add(released.isEmpty()?juce::String("Unknown company"):released);
  fields.add(title);if(count>1)fields.add("Subsong "+juce::String(song)+" of "+juce::String(count));
  if(e.hasProperty("trimStart"))fields.add("Start "+sidTime(start));if(end>0)fields.add("End "+sidTime(end));
  fields.add(duration);if(mode==SidLengthMode::manual&&!sidIsClip(e))fields.add("Manual");if(bool(e.getProperty("locked",false)))fields.add("Locked");
  // Keep the spoken row concise; optional metadata remains available by number.
  if(shortNames){auto label=title;if(count>1)label+=", Subsong "+juce::String(song)+" of "+juce::String(count);shortNames->add(label+", "+duration+(mode==SidLengthMode::manual&&!sidIsClip(e)?", Manual":""));}
  out.push_back(std::move(fields));
 }return out;
}
juce::StringArray BiscotProcessor::sidEntries() const{juce::StringArray out;for(const auto& fields:sidEntryColumns())out.add(fields.joinIntoString(", "));return out;}
juce::String BiscotProcessor::nativeSidInformation(){return nativeSidInformation(true);}
juce::String BiscotProcessor::nativeSidInformation(bool includeMetadata){
 std::unique_lock<std::recursive_mutex> libraryLock(sidLibraryMutex);
 std::unique_lock<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load())return "No SID loaded";
 if(sidSession->isCaptured())return "Captured SID fragment\nSlices: "+juce::String(int(captureRegions.regions.size()))+"\nChips: "+juce::String(int(sidSession->chipCount()))+"\nLength: "+sidTime(int(std::llround(sidCapturedSeconds.load()*1000.)))+"\nIndependent register trace; no original SID file required";
 if(sidSession->isAdlib()){
  const auto row=sidPlaylistTree().getChild(currentSidEntry());
  const auto source=row.getProperty("adlibSource",row.getProperty("title")).toString();
  juce::String text="File: "+source+"\nManaged stream: "+state.state.getProperty("nativeSidPath").toString();
  text+="\nFormat: "+row.getProperty("adlibFormat","AdLib / BOPL register stream").toString();
  const auto add=[&](const char* label,const char* property){const auto v=row.getProperty(property).toString();if(v.isNotEmpty())text+="\n"+juce::String(label)+": "+v;};
  const auto title=row.getProperty("adlibTitle").toString();text+="\nTitle: "+(title.isNotEmpty()?title:row.getProperty("title").toString());add("Author","author");add("Released","released");add("Game / album","adlibGame");add("System","adlibSystem");add("VGM creator","adlibCreator");add("Comment","adlibNotes");
  const int version=int(row.getProperty("adlibVersion",0));if(version>0){const auto format=row.getProperty("adlibFormat").toString();text+="\nFormat version: "+(format.containsIgnoreCase("VGM")?juce::String::toHexString(version>>8)+"."+juce::String::toHexString(version&255).paddedLeft('0',2):juce::String::toHexString(version).toUpperCase());}
  const int clock=int(row.getProperty("adlibClock",0));if(clock>0)text+="\nDeclared chip clock: "+juce::String(clock)+" Hz";
  if(row.hasProperty("adlibLoop")){const bool loop=bool(row.getProperty("adlibLoop",false));text+="\nSource loop: "+juce::String(loop?"Yes (one linear pass imported)":"No");if(loop)text+="\nLoop samples at 44100 Hz: "+row.getProperty("adlibLoopSamples").toString();}
  add("Source samples at 44100 Hz","adlibTotalSamples");
  text+="\nChip: Yamaha YM3812 (OPL2), 9 FM voices, 18 FM operators\nRenderer clock: 3579545 Hz\nMusic Player / Tracker: Not encoded in the register stream";
  text+="\nSubsong: "+juce::String(sidSong.load())+" / "+juce::String(sidSongs.load())+"\nLength: "+sidTime(int(sidDurationMs.load()))+"\nAudition: "+juce::String(sidComparingOriginal()?"Original":"Compare")+"\nMD5 (managed stream): "+juce::String(sidCurrentHash);
  return text;
 }
 const auto& info=sidSession->info();
 auto path=state.state.getProperty("nativeSidPath").toString();
 juce::String text="File: "+juce::File(path).getFileName()+"\nPath: "+path;
 const auto decode=[](const char* p){return p?juce::String::createStringFromData(p,int(std::strlen(p))):juce::String();};
 const char* labels[]{"Title", "Author", "Released"};
 for(unsigned i=0;i<info.numberOfInfoStrings();++i)text+="\n"+juce::String(i<3?labels[i]:"Information")+": "+decode(info.infoString(i));
 for(unsigned i=0;i<info.numberOfCommentStrings();++i)text+="\nComment: "+decode(info.commentString(i));
 const int metadataPosition=text.length();
 auto hex=[](unsigned n){return "$"+juce::String::toHexString(int(n)).paddedLeft('0',4).toUpperCase();};
 text+="\nFormat: "+decode(info.formatString())+"\nHeader version: "+juce::String(sidSession->headerVersion())+"\nHeader flags: "+hex(sidSession->headerFlags());
 text+="\nSubsong: "+juce::String(info.currentSong())+" / "+juce::String(info.songs())+"\nDefault subsong: "+juce::String(info.startSong());
 const auto trim=sidTrim();if(trim[0]>=0)text+="\nStart: "+sidTime(trim[0]);if(trim[1]>0)text+="\nEnd: "+sidTime(trim[1]);
 text+="\nLength: "+(sidDurationMs.load()>0?sidTime(std::max(0,sidDurationMs.load()-sidStartMs.load())):sidLengthMode()==SidLengthMode::infinite?juce::String("Infinite"):juce::String("Length unknown"));
 text+="\nSlices: "+juce::String(int(captureRegions.regions.size()));
 text+="\nAudition: "+juce::String(sidComparingOriginal()?"Original":"Compare");
 text+="\nClock: "+juce::String(info.clockSpeed()==SidTuneInfo::CLOCK_PAL?"PAL":info.clockSpeed()==SidTuneInfo::CLOCK_NTSC?"NTSC":info.clockSpeed()==SidTuneInfo::CLOCK_ANY?"PAL / NTSC":"Unknown");
 text+="\nSID chips: "+juce::String(info.sidChips());if(sidSession->hasOpl())text+="\nFM-YAM: Yamaha YM3812 (OPL2), 9 FM voices, 18 FM operators\nYM3812 clock: 3579545 Hz\nFM address port: $DF40, data: $DF50, status: $DF60\nFM sequencer: not separately identified by SIDId";
 for(int i=0;i<info.sidChips();++i){auto model=info.sidModel(unsigned(i));text+="\nSID "+juce::String(i+1)+": "+juce::String(model==SidTuneInfo::SIDMODEL_6581?"6581":model==SidTuneInfo::SIDMODEL_8580?"8580":model==SidTuneInfo::SIDMODEL_ANY?"6581 / 8580":"Unknown")+", base "+hex(info.sidChipBase(unsigned(i)));}
 text+="\nTiming: "+juce::String(info.songSpeed()==SidTuneInfo::SPEED_VBI?"VBI":"CIA 1 Timer A");
 text+="\nLoad: "+hex(info.loadAddr())+"\nInit: "+hex(info.initAddr())+"\nPlay: "+hex(info.playAddr());
 text+="\nFile bytes: "+juce::String(info.dataFileLen())+"\nC64 data bytes: "+juce::String(info.c64dataLen())+"\nMD5: "+juce::String(sidCurrentHash);
 const char* compatibility[]{"C64","PSID","Real C64","BASIC"};text+="\nCompatibility: "+juce::String(compatibility[std::clamp(int(info.compatibility()),0,3)]);
 text+="\nRelocation start page: "+hex(info.relocStartPage())+"\nRelocation pages: "+juce::String(int(info.relocPages()));
 if(!includeMetadata)return text;
 const auto hash=sidCurrentHash;const unsigned song=info.currentSong();
 const auto author=(info.numberOfInfoStrings()>1?decode(info.infoString(1)):juce::String()).toStdString();
 // Snapshot the file bytes only on a cache miss. Never hold the audio or
 // library lock while parsing the large HVSC databases or scanning signatures.
 std::vector<std::uint8_t> bytes;
 if(!sidMetadataCache||!sidMetadataCache->cached(hash))bytes=sidSession->sourceBytes();
 lock.unlock();libraryLock.unlock();
 try{
  if(!sidMetadataCache)sidMetadataCache=std::make_unique<SidMetadataCache>();
  text=text.substring(0,metadataPosition)+"\n\n"+sidMetadataCache->describe(hash,song,bytes,author)+"\n"+text.substring(metadataPosition);
 }catch(const std::exception&){text+="\nMetadata unavailable";}
 return text;
}
juce::String BiscotProcessor::toggleSidRememberPosition(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto entry=sidPlaylistTree().getChild(currentSidEntry());if(!entry.isValid()||!sidActive.load())return "No SID selected";
 // This shortcut is metadata only. Do not serialize every automation lane,
 // flush captured traces or touch the playback/seek machine on the key press.
 if(sidEntryLocked())return "SID locked";
 const bool enabled=!bool(entry.getProperty("rememberPosition",false));
 double cursor=-1.;
 if(enabled){std::lock_guard<std::mutex> audio(sidMutex);cursor=sidCursorSecondsLocked();}
 entry.setProperty("rememberPosition",enabled,nullptr);
 if(enabled&&std::isfinite(cursor)&&cursor>=0.)entry.setProperty("resumeSeconds",cursor,nullptr);
 // The normal timer/explicit save still persists changed regions and recall.
 sidRegionsRecallDirty.store(true);
 return enabled?"Remember position On":"Remember position Off";
}
juce::String BiscotProcessor::sidCueMarker(int number,bool replace){
 if(number<1||number>sidCueBankCount*sidCueBankSize)return {};std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto entry=sidPlaylistTree().getChild(currentSidEntry());if(!entry.isValid()||!sidActive.load())return "No SID selected";
 const juce::Identifier key("cuePosition"+juce::String(number));const double value=double(entry.getProperty(key,-1.));
 if(replace){if(sidEntryLocked())return "SID locked";const double position=sidTransportPosition();if(position<0.)return "No SID selected";entry.setProperty(key,std::round(position*1000.)/1000.,nullptr);return "Marker "+juce::String(number)+" set, "+juce::String(position,3)+" seconds";}
 if(!sidCuePositionValid(value))return "Marker "+juce::String(number)+" not set";
 return "Marker "+juce::String(number)+", "+jumpNativeSid(value);
}
juce::String BiscotProcessor::sidNumberedInfo(int number){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);auto entry=sidPlaylistTree().getChild(currentSidEntry());if(!entry.isValid()||!sidActive.load())return "No SID selected";
 const auto label=[&](const char* key,const char* fallback){auto value=entry.getProperty(key).toString();return value.isEmpty()?juce::String(fallback):value;};
 switch(number){
  case 1:return entry.getProperty("title",entry.getProperty("file")).toString();
  case 2:return label("author","Unknown author");
  case 3:return label("released","Unknown company");
  case 4:return "Subsong "+juce::String(sidSong.load())+" of "+juce::String(sidSongs.load());
  case 5:{const auto start=sidStartMs.load(),end=sidDurationMs.load();if(end<=0)return sidLengthMode()==SidLengthMode::infinite?juce::String("Infinite"):juce::String("Length unknown");const auto duration=std::max(0,end-start);return sidTime(std::max(0,duration-int(std::llround(std::min(double(duration)/1000.,sidStoredRippleSeconds(entry,start/1000.,end/1000.))*1000.))));}
  case 6:case 7:{const auto intro=std::max<juce::int64>(0,juce::int64(entry.getProperty("introMs",0))),tail=std::max<juce::int64>(0,juce::int64(entry.getProperty("pauseAfterMs",entry.getProperty("pauseBeforeMs",0))));const int kind=sidPauseInfoKind(number,intro,tail);if(kind==1)return "Intro, "+juce::String(double(intro)/1000.,3)+" seconds";if(kind==2)return "Tail, "+juce::String(double(tail)/1000.,3)+" seconds";return {};}
  case 8:{if(sidIsClip(entry)||sidIsMix(entry))return "Captured SID trace, no tracker metadata";
   const auto text=nativeSidInformation(true);juce::String message;
   for(auto line:juce::StringArray::fromLines(text))if(line.startsWith("Music Player / Tracker")){message=line;break;}
   if(message.isEmpty())message="Tracker unidentified";
   if(text.contains("FM-YAM:"))message+=". FM-YAM: YM3812, FM tracker not separately identified";
   else if(text.contains("Chip: Yamaha YM3812"))message+=". "+entry.getProperty("adlibFormat","AdLib register stream").toString();
   return message;}
  case 9:{std::lock_guard<std::mutex> audio(sidMutex);if(!sidSession)return "No SID selected";if(sidSession->isAdlib())return "YM3812, 9 FM voices";juce::StringArray models;const auto add=[&](bool model){models.add(model?"6581":"8580");};if(sidSession->isMix()){const auto& seq=sidSession->sourceMix();if(!seq.empty()){const auto position=sidCursorSecondsLocked();const auto part=sidMixPartAt(seq,std::max(0.,position));for(const auto& trace:seq[part.index].traces)add(trace->initial.model);}}else if(sidSession->isCaptured()){for(const auto& trace:sidSession->sourceTraces())add(trace->initial.model);}else{const auto& info=sidSession->info();for(int i=0;i<info.sidChips();++i){const auto model=info.sidModel(unsigned(i));models.add(model==SidTuneInfo::SIDMODEL_6581?"6581":model==SidTuneInfo::SIDMODEL_8580?"8580":model==SidTuneInfo::SIDMODEL_ANY?"6581 / 8580":"Unknown");}}return juce::String(models.size())+" SID, "+models.joinIntoString(", ")+(sidSession->hasOpl()?juce::String(". Yamaha YM3812 (OPL2), 9 FM voices, 18 FM operators"):juce::String());}
 }
 return {};
}
int BiscotProcessor::currentSidEntry() const{
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);return int(sidPlaylistTree().getProperty("selected",-1));}
static juce::File copySidToPreparedFolder(const juce::File& folder,const juce::MemoryBlock& data,const juce::String& name){
 static std::mutex copyMutex;std::lock_guard<std::mutex> copyLock(copyMutex);
 auto file=folder.getChildFile(juce::File::createLegalFileName(name));
 if(file.existsAsFile()){juce::MemoryBlock old;if(file.getSize()==static_cast<juce::int64>(data.getSize())&&file.loadFileAsData(old)&&old==data)return file;file=folder.getNonexistentChildFile(file.getFileNameWithoutExtension(),file.getFileExtension(),false);}
 return file.replaceWithData(data.getData(),data.getSize())?file:juce::File();
}
juce::File BiscotProcessor::copySidToLibrary(const juce::MemoryBlock& data,const juce::String& name){
 auto folder=sidLibrary();if(folder.createDirectory().failed())return {};
 return copySidToPreparedFolder(folder,data,name);
}
// Only used for a missing/unreadable ordinary SID, never for a healthy row,
// captured trace or the bulk import path. A recovered source becomes a normal
// private library copy. Never overwrite an existing different file.
static juce::File recoverSidPlaylistFile(const juce::ValueTree& entry){
 const auto name=entry.getProperty("file").toString();
 if(!name.endsWithIgnoreCase(".sid")||name!=juce::File::createLegalFileName(name))return {};
 const auto root=BiscotProcessor::sidRoot();
 const auto data=sidRecoverPlaylistSource(sidRecoveryPath(root.getFullPathName().toStdString()),name.toStdString(),entry.getProperty("title",name).toString().toStdString(),entry.getProperty("md5").toString().toStdString(),unsigned(std::max(1,int(entry.getProperty("song",1)))));
 if(data.empty())return {};
 const auto folder=BiscotProcessor::sidLibrary();if(folder.createDirectory().failed())return {};
 return copySidToPreparedFolder(folder,juce::MemoryBlock(data.data(),data.size()),name);
}
// Save marker coordinates, not large trace/audio buffers, in each playlist row.
bool BiscotProcessor::flushCompletedSidRegions(){
 juce::ValueTree entry;std::vector<std::pair<double,double>> ranges;std::vector<SidTracePtr> traces;unsigned epoch=0;
  {std::lock_guard<std::mutex> lock(fragmentCaptureMessageMutex);entry=completedRegionEntry;completedRegionEntry=juce::ValueTree();ranges.swap(completedRegionRanges);traces.swap(completedRegionTraces);epoch=completedRegionEpoch;}
  if(entry.isValid()&&!bool(entry.getProperty("locked",false))&&entry.getParent()==sidPlaylistTree()&&epoch==fragmentCaptureEpoch.load()){
   auto markers=entry.getChildWithName("SIDRegions");for(int i=0;i<markers.getNumChildren();++i){auto marker=markers.getChild(i);for(const auto& range:ranges)if(double(marker.getProperty("start"))==range.first&&double(marker.getProperty("end"))==range.second){marker.setProperty("saved",true,nullptr);break;}}
   if(entry==sidPlaylistTree().getChild(sidLoadedRow.load())){std::lock_guard<std::mutex> audio(sidMutex);for(auto& region:captureRegions.regions)for(size_t i=0;i<ranges.size();++i)if(region.start==ranges[i].first&&region.end==ranges[i].second){region.saved=true;if(i<traces.size()&&traces[i])region.trace=traces[i];sidRegionsDirty.store(true);break;}}
   return true;
  }
 return false;
}
static SidSongFade readSidSongFade(const juce::ValueTree& entry);
static void writeSidSliceFade(juce::ValueTree node,const SidSongFade& fade){
 if(!sidFadeActive(fade)&&fade.inCurve==0&&fade.outCurve==0)return;
 node.setProperty("fadeInMs",juce::int64(fade.inMs),nullptr);node.setProperty("fadeOutMs",juce::int64(fade.outMs),nullptr);node.setProperty("fadeInCurve",fade.inCurve,nullptr);node.setProperty("fadeOutCurve",fade.outCurve,nullptr);
 if(fade.inOffsetMs>0.)node.setProperty("fadeInOffsetMs",fade.inOffsetMs,nullptr);if(fade.outOffsetMs>0.)node.setProperty("fadeOutOffsetMs",fade.outOffsetMs,nullptr);
}
static std::vector<SidCaptureMarker> readSidSliceMarkers(juce::ValueTree markers){
 std::vector<SidCaptureMarker> out;out.reserve(std::min(markers.getNumChildren(),65535));
 for(int i=0;i<markers.getNumChildren()&&i<65535;++i){auto n=markers.getChild(i);if(!n.hasType("Region"))continue;
  SidCaptureMarker m{double(n.getProperty("start",-1.)),double(n.getProperty("end",-1.)),bool(n.getProperty("saved",false)),{},sidSliceContent(int(n.getProperty("content",0))),readSidSongFade(n)};
  // Parameter IDs are immutable; resolve them once instead of performing
  // hundreds of string conversions for every lane of every loaded slice.
  static const auto indices=[] {std::unordered_map<std::string_view,size_t> map;map.reserve(sidPlayerParameters.size());for(size_t k=0;k<sidPlayerParameters.size();++k)map.emplace(sidPlayerParameters[k].id,k);return map;}();
  m.lanes.reserve(std::min(n.getNumChildren(),int(sidPlayerParameters.size())));
  for(int j=0;j<n.getNumChildren()&&j<int(sidPlayerParameters.size());++j){auto a=n.getChild(j);if(!a.hasType("Lane"))continue;const auto id=a.getProperty("id").toString();const auto found=indices.find(std::string_view(id.toRawUTF8()));if(found==indices.end())continue;const auto k=found->second;sidPutSliceLane(m.lanes,{k,float(a.getProperty("start",sidPlayerParameters[k].initial)),float(a.getProperty("end",sidPlayerParameters[k].initial)),int(a.getProperty("curve",1)),double(a.getProperty("curveFrom",0.)),double(a.getProperty("curveTo",1.))});}
  if(!bool(markers.getProperty("noisePitchPerOperator",false)))if(const auto* legacy=sidFindSliceLane(m.lanes,sidNoisePitchIndex)){
   const auto lane=*legacy;for(size_t k=sidNoisePitchIndex+1;k<sidPlayerParameters.size();++k)if(sidIsNoisePitch(k)&&!sidFindSliceLane(m.lanes,k)){auto copy=lane;copy.parameter=k;sidPutSliceLane(m.lanes,copy);}
  }
  if(m.content==SidSliceContent::silence){m.content=SidSliceContent::normal;sidPutSliceLane(m.lanes,{sidMasterVolumeIndex,0.f,0.f,0});}
  if(std::isfinite(m.start)&&std::isfinite(m.end)&&m.start>=0&&m.end<=sidCaptureMaxSeconds&&m.end-m.start>=sidCaptureMinSeconds-1.e-9&&(out.empty()||m.start>=out.back().end))out.push_back(std::move(m));
 }return out;
}
double BiscotProcessor::sidCursorSecondsLocked() const noexcept {
 const double rate=sidHostRate.load();
 if(!sidSession||!sidActive.load()||rate<=0.)return -1.;
 if(sidCommand.load()==3)return sidStartMs.load()/1000.;
 if(captureRegions.endCursor>=0&&!sidTransportPlaying())return captureRegions.endCursor;
 const auto pending=sidSeekTarget.load();const double position=(pending>=0?double(pending):sidRendered)/rate;
 // A stopped directional scrub exposes the editing cursor, not the short audible pre-roll.
 return !sidTransportPlaying()?captureRegions.scrubPosition(position):position;
}
bool BiscotProcessor::storeSidRegions(bool rememberSelection){
 const bool completed=flushCompletedSidRegions();
 // The timer only flushes changed marker data. Selection is captured on
 // explicit save/switch/close, without another audio lock at 30 Hz.
 if(!rememberSelection&&!sidRegionsDirty.load()&&!sidRegionsRecallDirty.load())return completed;
 auto tree=sidPlaylistTree();const int row=sidLoadedRow.load();
 if(!sidActive.load()||row<0||row>=tree.getNumChildren())return completed;
 auto entry=tree.getChild(row);
 if(int(entry.getProperty("song",0))!=int(sidSong.load())||state.state.getProperty("nativeSidPath").toString()!=sidLibrary().getChildFile(entry.getProperty("file").toString()).getFullPathName())return completed;
 if(bool(entry.getProperty("locked",false))){sidRegionsDirty.store(false);sidRegionsRecallDirty.store(false);if(rememberSelection&&bool(entry.getProperty("rememberPosition",false))){std::lock_guard<std::mutex> audio(sidMutex);const auto cursor=sidCursorSecondsLocked();if(std::isfinite(cursor)&&cursor>=0.)entry.setProperty("resumeSeconds",cursor,nullptr);}return completed;}
 std::vector<SidCaptureMarker> snapshot;int selected=-1;double draft=-1.;SidCaptureRegions::Recall recall;bool dirty=false;double cursor=-1.;
 {std::lock_guard<std::mutex> audio(sidMutex);
  dirty=sidRegionsDirty.exchange(false);sidRegionsRecallDirty.store(false);recall=captureRegions.recall();
  if(rememberSelection)cursor=sidCursorSecondsLocked();
  selected=captureRegions.selected;draft=captureRegions.draft;
  if(dirty){snapshot.reserve(captureRegions.regions.size());
   for(const auto& region:captureRegions.regions)snapshot.push_back({region.start,region.end,region.saved,region.lanes,region.content,region.fade});}
 }
 // Cursor recall is session/playlist metadata, not a musical edit. Store it
 // only on explicit save/switch/close (never on every timer/audio callback).
 if(rememberSelection&&std::isfinite(cursor)&&cursor>=0.)entry.setProperty("resumeSeconds",cursor,nullptr);
 auto remember=[&](juce::ValueTree markers){
  if(!markers.isValid())return;
  if(int(markers.getProperty("recallSlice",-1))!=recall.selection)markers.setProperty("recallSlice",recall.selection,nullptr);
  if(int(markers.getProperty("recallMode",0))!=recall.mode)markers.setProperty("recallMode",recall.mode,nullptr);
  if(bool(markers.getProperty("recallLoop",false))!=recall.loop)markers.setProperty("recallLoop",recall.loop,nullptr);
 };
 if(!dirty){auto markers=entry.getChildWithName("SIDRegions");remember(markers);if(markers.isValid()&&rememberSelection&&int(markers.getProperty("selected",-1))!=selected)markers.setProperty("selected",selected,nullptr);return completed;}
 juce::ValueTree markers("SIDRegions");markers.setProperty("noisePitchPerOperator",true,nullptr);markers.setProperty("selected",selected,nullptr);markers.setProperty("draft",draft,nullptr);remember(markers);
 for(const auto& [start,end,saved,lanes,content,fade]:snapshot){juce::ValueTree node("Region");node.setProperty("start",start,nullptr);node.setProperty("end",end,nullptr);node.setProperty("saved",saved,nullptr);writeSidSliceFade(node,fade);if(content!=SidSliceContent::normal)node.setProperty("content",int(content),nullptr);for(const auto& lane:lanes){juce::ValueTree a("Lane");a.setProperty("id",sidPlayerParameters[lane.parameter].id,nullptr);a.setProperty("start",lane.start,nullptr);a.setProperty("end",lane.end,nullptr);a.setProperty("curve",lane.curve,nullptr);if(lane.curveFrom!=0.||lane.curveTo!=1.){a.setProperty("curveFrom",lane.curveFrom,nullptr);a.setProperty("curveTo",lane.curveTo,nullptr);}node.addChild(a,-1,nullptr);}markers.addChild(node,-1,nullptr);}
 auto old=entry.getChildWithName("SIDRegions");if(old.isValid()&&old.isEquivalentTo(markers))return completed;
 auto rippleRanges=[](const juce::ValueTree& tree){std::vector<std::pair<double,double>> out;for(int i=0;i<tree.getNumChildren();++i){auto n=tree.getChild(i);if(n.hasType("Region")&&sidSliceContent(int(n.getProperty("content",0)))==SidSliceContent::ripple)out.emplace_back(double(n.getProperty("start",0.)),double(n.getProperty("end",0.)));}return out;};
 const bool lengthChanged=rippleRanges(old)!=rippleRanges(markers);
 if(old.isValid())entry.removeChild(old,nullptr);entry.addChild(markers,-1,nullptr);if(lengthChanged)sidPlaylistRevision.fetch_add(1);return true;
}
void BiscotProcessor::restoreSidRegionsLocked(juce::ValueTree entry){
 captureRegions.clear();sidRegionsDirty.store(false);sidRegionsRecallDirty.store(false);auto markers=entry.getChildWithName("SIDRegions");if(!markers.isValid()&&(!sidSession||!sidSession->isMix()))return;
 auto memory=readSidSliceMarkers(markers);
 const bool mix=sidSession&&sidSession->isMix();
 if(mix){SidMixSnapshot base{};for(size_t i=0;i<base.size();++i)base[i]=sidWorkingValue(i);memory=sidMixCoverMarkers(sidSession->sourceMix(),memory,base);sidRegionsDirty.store(true);}
 for(int i=0;i<markers.getNumChildren();++i)if(sidSliceContent(int(markers.getChild(i).getProperty("content",0)))==SidSliceContent::silence){sidRegionsDirty.store(true);break;}
 // Older files have no recall mode and open Global. New files remember the
 // active editing context (not merely the last marker in the song).
 captureRegions.restoreMarkers(memory,int(markers.getProperty("selected",-1)),double(markers.getProperty("draft",-1.)));
 captureRegions.restoreRecall({int(markers.getProperty("recallSlice",-1)),int(markers.getProperty("recallMode",0)),bool(markers.getProperty("recallLoop",false))});
 if(mix){captureRegions.selectMixPosition(0.);}
 if(sidSession&&!sidSession->isCaptured()){SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidValue(i);for(auto& r:captureRegions.regions){r.previewTraces=sidPreparedSliceBank.find(sidCurrentTraceHash,sidSong.load(),sidHostRate.load(),r.start,r.end,mix,sidCurrentBpm.load());if(!r.previewTraces.empty()){r.previewGeneration=sidCheckpointGeneration;r.previewRate=sidHostRate.load();}}}
}
// Legacy playlists shared topology; materialise it once, with distinct identities per song.
static void migrateSidSongFx(juce::ValueTree tree){
 if(!tree.isValid()||!tree.hasProperty("fxChain"))return;
 const auto topology=SidPlayerFx::decode(tree.getProperty("fxChain").toString());
 for(int i=0;i<tree.getNumChildren();++i){auto e=tree.getChild(i);auto fx=SidPlayerFx::withSong(topology,SidPlayerFx::decode(e.getProperty("fxState").toString()));
  for(auto& slot:fx)if(slot.occupied)slot.identity=juce::Uuid().toString();
  e.setProperty("fxState",SidPlayerFx::encode(fx),nullptr);
 }
 tree.removeProperty("fxChain",nullptr);
}
void BiscotProcessor::captureSidFx(){
 if(!sidPlayerFx.isReady()||sidPlayerFx.revision()==sidFxCapturedRevision)return;
 auto tree=sidPlaylistTree();migrateSidSongFx(tree);
 auto entry=tree.getChild(sidLoadedRow.load());
 if(entry.isValid()&&!bool(entry.getProperty("locked",false)))entry.setProperty("fxState",SidPlayerFx::encode(sidPlayerFx.snapshot()),nullptr);
 sidFxCapturedRevision=sidPlayerFx.revision();
}
// A topology edit is atomic with respect to the player. Song routing and
// slice lanes follow the stable insert identity, while host parameter IDs are
// intentionally fixed slot IDs (REAPER owns its external envelopes).
juce::String BiscotProcessor::editSidFxTopology(const std::function<juce::String()>& action){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 struct Switch {std::atomic<bool>& flag;bool old;explicit Switch(std::atomic<bool>& f):flag(f),old(f.exchange(true)){}~Switch(){flag.store(old);}} switching(sidMixSwitching);
 auto tree=sidPlaylistTree();if(!tree.getChild(sidLoadedRow.load()).isValid())return "No SID selected";
 if(sidEntryLocked())return "SID locked";
 storeSidRegions();captureSidMix();const auto before=sidPlayerFx.snapshot();
 const auto error=action();if(error.isNotEmpty())return error;
 const auto after=sidPlayerFx.snapshot();const auto map=sidFxSlotMap(before,after);
 auto remap=[&](size_t i)->int{if(sidIsOplFxSend(i)){const auto slot=(i-sidOplFxSendFirst)/oplVoices;return map[slot]<0?-1:int(sidOplFxSendIndex(size_t(map[slot]),(i-sidOplFxSendFirst)%oplVoices));}if(!sidIsFxRouting(i))return int(i);const auto slot=(i-sidFxRoutingFirst)/sidFxRoutingStride;return map[slot]<0?-1:int(sidFxModeIndex(size_t(map[slot]))+(i-sidFxRoutingFirst)%sidFxRoutingStride);};
 auto key=[](size_t i){return juce::Identifier(juce::String("mix_")+sidPlayerParameters[i].id);};
 {auto entry=tree.getChild(sidLoadedRow.load());
  std::array<float,sidFxRoutingEnd-sidFxRoutingFirst> old{};for(size_t i=sidFxRoutingFirst;i<sidFxRoutingEnd;++i){old[i-sidFxRoutingFirst]=float(entry.getProperty(key(i),sidPlayerParameters[i].initial));entry.removeProperty(key(i),nullptr);}
  for(size_t i=sidFxRoutingFirst;i<sidFxRoutingEnd;++i){const int dst=remap(i);if(dst>=0)entry.setProperty(key(size_t(dst)),old[i-sidFxRoutingFirst],nullptr);}
  std::array<float,4*oplVoices> oldOpl{};for(size_t i=sidOplFxSendFirst;i<sidPlayerParameters.size();++i){oldOpl[i-sidOplFxSendFirst]=float(entry.getProperty(key(i),sidPlayerParameters[i].initial));entry.removeProperty(key(i),nullptr);}
  for(size_t i=sidOplFxSendFirst;i<sidPlayerParameters.size();++i){const int dst=remap(i);if(dst>=0)entry.setProperty(key(size_t(dst)),oldOpl[i-sidOplFxSendFirst],nullptr);}
  auto markers=entry.getChildWithName("SIDRegions");for(int k=0;k<markers.getNumChildren();++k){auto region=markers.getChild(k);for(int j=region.getNumChildren();--j>=0;){auto lane=region.getChild(j);auto id=lane.getProperty("id").toString();for(size_t i=sidFxRoutingFirst;i<sidPlayerParameters.size();++i)if((sidIsFxRouting(i)||sidIsOplFxSend(i))&&id==sidPlayerParameters[i].id){const int dst=remap(i);if(dst<0)region.removeChild(lane,nullptr);else lane.setProperty("id",sidPlayerParameters[size_t(dst)].id,nullptr);break;}}}
 }
 auto entry=tree.getChild(sidLoadedRow.load());
 {std::lock_guard<std::mutex> audio(sidMutex);
  for(auto& region:captureRegions.regions){auto& lanes=region.lanes;for(auto it=lanes.begin();it!=lanes.end();){const int dst=remap(it->parameter);if(dst<0)it=lanes.erase(it);else{it->parameter=size_t(dst);++it;}}std::sort(lanes.begin(),lanes.end(),[](const auto& a,const auto& b){return a.parameter<b.parameter;});}
  // Read only the new slot settings. Do not reset other mixer values or slices.
  for(size_t i=sidFxRoutingFirst;i<sidPlayerParameters.size();++i){if(!sidIsFxRouting(i)&&!sidIsOplFxSend(i))continue;const auto& d=sidPlayerParameters[i];float v=entry.isValid()?float(entry.getProperty(key(i),d.initial)):d.initial;if(!std::isfinite(v))v=d.initial;v=std::clamp(v,d.min,d.max);sidLockedMix[i].store(v);if(auto* p=state.getParameter(d.id)){const float n=p->convertTo0to1(v);if(p->getValue()!=n)p->setValueNotifyingHost(n);}}
  sidRegionsDirty.store(entry.isValid());
 }
 captureSidFx();return {};
}
void BiscotProcessor::restoreSidFx(juce::ValueTree tree,juce::ValueTree entry){
 migrateSidSongFx(tree);
 sidPlayerFx.setSnapshot(SidPlayerFx::decode(entry.isValid()?entry.getProperty("fxState").toString():juce::String()));sidFxCapturedRevision=sidPlayerFx.revision();
 if(sidPlayerFx.isReady()&&(sidMode.load()||sidTransportEngaged.load())&&getLatencySamples()!=sidPlayerFx.latency())setLatencySamples(sidPlayerFx.latency());
}
bool BiscotProcessor::captureSidMix(bool includeFx){
 if(includeFx)captureSidFx();
 if(!sidActive.load())return false;
 auto tree=sidPlaylistTree();const auto row=int(tree.getProperty("selected",-1));
 if(row<0||row>=tree.getNumChildren()||sidLoadedRow.load()!=row)return false;
 auto entry=tree.getChild(row);
 if(state.state.getProperty("nativeSidPath").toString()!=sidLibrary().getChildFile(entry.getProperty("file").toString()).getFullPathName()||int(entry.getProperty("song",0))!=int(sidSong.load()))return false;
 if(bool(entry.getProperty("locked",false)))return false;
 bool changed=false;
 if(!bool(entry.getProperty("noisePitchPerOperator",false))){entry.setProperty("noisePitchPerOperator",true,nullptr);changed=true;}
 for(size_t i=1;i<sidPlayerParameters.size();++i){if(!sidIsSongSetting(i))continue;
  const auto key=juce::Identifier(juce::String("mix_")+sidPlayerParameters[i].id);const auto value=sidWorkingValue(i);
  if(!entry.hasProperty(key)||float(entry.getProperty(key))!=value){entry.setProperty(key,value,nullptr);changed=true;}
 }
 return changed;
}
void BiscotProcessor::restoreSidMix(juce::ValueTree entry){
 sidLocked.store(false);
 for(size_t i=1;i<sidPlayerParameters.size();++i){if(!sidIsSongSetting(i))continue;const auto& d=sidPlayerParameters[i];
  const auto key=juce::Identifier(juce::String("mix_")+d.id);
  const float fallback=sidEntryMixDefault(entry,i);
  float v=float(entry.getProperty(key,fallback));if(!std::isfinite(v))v=fallback;
  if(auto* p=state.getParameter(d.id)){const auto normalized=p->convertTo0to1(std::clamp(v,d.min,d.max));if(p->getValue()!=normalized)p->setValueNotifyingHost(normalized);}
 }
 applySidEntryLock(entry);
}
void BiscotProcessor::applySidEntryLock(juce::ValueTree entry){
 for(size_t i=0;i<sidPlayerParameters.size();++i)if(sidIsSongSetting(i)){const auto& d=sidPlayerParameters[i];float v=float(entry.getProperty(juce::Identifier(juce::String("mix_")+d.id),sidEntryMixDefault(entry,i)));sidLockedMix[i].store(std::isfinite(v)?std::clamp(v,d.min,d.max):d.initial);}
 sidLocked.store(bool(entry.getProperty("locked",false)));
 sidPlayerFx.setReadOnly(sidEntryLocked());
}
void BiscotProcessor::stripLegacySidMapping(){
 auto tree=sidPlaylistTree();
 for(int i=0;i<tree.getNumChildren();++i){auto e=tree.getChild(i);for(const char* key:{"mapped","root","low","high"})e.removeProperty(key,nullptr);}
}
juce::String BiscotProcessor::toggleSidEntryLock(){return toggleSidEntryLocks({currentSidEntry()});}
juce::String BiscotProcessor::toggleSidEntryLocks(std::vector<int> rows){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto tree=sidPlaylistTree();const int current=currentSidEntry();
 rows.erase(std::remove_if(rows.begin(),rows.end(),[&](int i){return i<0||i>=tree.getNumChildren();}),rows.end());
 std::sort(rows.begin(),rows.end());rows.erase(std::unique(rows.begin(),rows.end()),rows.end());if(rows.empty())return "No SID selected";
 const bool locking=std::any_of(rows.begin(),rows.end(),[&](int i){return !bool(tree.getChild(i).getProperty("locked",false));});
 for(int row:rows){auto e=tree.getChild(row);if(bool(e.getProperty("locked",false))==locking)continue;
  if(row==current){if(locking){
   if(sidComparingOriginal())toggleSidCompare();
   storeSidRegions();captureSidMix();if(sidActive.load())setSidSliceEditMode(0,true);setSidGridEditing(false);
  }else{sidOriginalAudition.store(false);restoreSidMix(e);}}
  // Materialise legacy fallback values before changing the lock bit: it must never change sound.
  for(size_t i=1;i<sidPlayerParameters.size();++i)if(sidIsSongSetting(i)){const auto key=juce::Identifier(juce::String("mix_")+sidPlayerParameters[i].id);if(!e.hasProperty(key))e.setProperty(key,sidEntryMixDefault(e,i),nullptr);}
  e.setProperty("locked",locking,nullptr);if(row==current)applySidEntryLock(e);
 }
 sidPlaylistRevision.fetch_add(1);return rows.size()==1?(locking?"SID locked":"SID unlocked"):(juce::String(int(rows.size()))+(locking?" SIDs locked":" SIDs unlocked"));
}
juce::String BiscotProcessor::toggleSidCompare(){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(!sidActive.load()||currentSidEntry()<0)return "No SID selected";
 if(sidEntryLocked())return "SID locked";
 // Audition changes no working parameters. The normal timer saves the mix.
 std::lock_guard<std::mutex> audio(sidMutex);
 if(!sidSession)return "No SID selected";
 const bool original=!sidComparingOriginal();
 const auto pending=sidSeekTarget.load();const double position=pending>=0?double(pending):sidRendered;
 const bool atStart=std::abs(position-double(sidStartMs.load())*sidHostRate.load()/1000.)<=.5;
 const bool idle=sidCommand.load()==3||(atStart&&(sidPreparingStart||(sidStopped&&pending<0&&!sidPlaying.load()&&!sidTransportEngaged.load())));
 const auto previousKey=sidCheckpointKey();
 const auto previousSpeed=sidValue(sidSpeedIndex);
 const bool pitchAutomation=std::any_of(captureRegions.regions.begin(),captureRegions.regions.end(),[](const auto& region){
  return std::any_of(region.lanes.begin(),region.lanes.end(),[](const auto& lane){const auto base=sidBaseParameter(lane.parameter);return sidIsNoisePitch(base)||(base>=1&&base<=27&&((base-1)%9>=4&&(base-1)%9<=6));});
 });
 const bool canReuse=!sidSession->isCaptured()&&!idle&&pending<0&&!sidStopped&&!playerTrace&&!captureRegions.loop&&!pitchAutomation;
 cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.loop=false;captureRegions.endCursor=-1;
 sidOriginalAudition.store(original);
 // F9 is an explicit hard audition boundary, unlike normal Stop/Pause/seek.
 sidPlayerFx.cutAuditionTails();sidDelay.clearDelay();
 updateSidDuration();sidAdvance.store(false);
 const auto nextKey=sidCheckpointKey();
 const auto rate=sidHostRate.load();const auto end=sidPlaybackEndFrames(rate);
 const double start=double(sidStartMs.load())*rate/1000.;
 if(canReuse&&previousKey==nextKey&&previousSpeed==sidValue(sidSpeedIndex)&&position>=start&&(end<0||position<double(end))){
  // Live mixer comparison: same C64 scheduler, same source position. The
  // next audio block applies the new controls; no seek or cache invalidation.
  // Preserve the short pending audio queue if dry routing changed.
  SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidValue(i);
  if(!original)sidApplySlice(captureRegions.regions,position/rate,mix);
  applySidRenderControls(&mix);
  return original?"Original":"Compare";
 }
 sidDelay.clearDelay();
 // Reconstruct source state at the same position, including when pitch or
 // tempo was modified. Do not put the old mix's live session into the new key.
 if(idle)prepareSidStartLocked();
 else{
  const auto rate=sidHostRate.load();const auto end=sidPlaybackEndFrames(rate);
  const auto maximum=end>=0?std::max<std::int64_t>(0,end-1):std::int64_t(rate*24*60*60);
  const auto minimum=std::min(maximum,std::int64_t(std::llround(sidStartMs.load()*rate/1000.)));
  const auto target=std::clamp<std::int64_t>(std::llround(position),minimum,maximum);
  sidStopped=true;sidPreparingStart=false;sidSeekTarget=target;sidSeekWake.notify_one();
 }
 return original?"Original":"Compare";
}
void BiscotProcessor::setSidGridEditing(bool editing) noexcept {
 editing=editing&&!sidEntryLocked();
 const bool was=sidGridEditing.exchange(editing);if(was==editing)return;
 // A finite end may have been reached just before focus entered the Grid.
 if(editing&&!sidSongRepeat.load()&&!sidPlaylistRepeat.load()&&sidAdvance.exchange(false)&&sidActive.load())setNativeSidPlaying(true);
}
juce::File BiscotProcessor::currentSidPlaylistFile() const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 auto tree=sidPlaylistTree();if(!tree.isValid())return {};auto path=tree.getProperty("libraryPath").toString();
  if(juce::File::isAbsolutePath(path))return juce::File(path);
 auto name=tree.getProperty("libraryFile").toString();
 return name.endsWithIgnoreCase(".biscot-sidplaylist")&&name==juce::File::createLegalFileName(name)?sidPlaylistFolder().getChildFile(name):juce::File();
}
juce::String BiscotProcessor::setSidPauseAfter(int row,std::int64_t ms){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto tree=sidPlaylistTree();
 if(row<0||row>=tree.getNumChildren())return "No SID selected";
 auto entry=tree.getChild(row);if(bool(entry.getProperty("locked",false)))return "SID locked";entry.removeProperty("pauseBeforeMs",nullptr);if(ms<0)entry.removeProperty("pauseAfterMs",nullptr);else entry.setProperty("pauseAfterMs",juce::int64(ms),nullptr);
 if(row==currentSidEntry())sidPauseAfterMs.store(std::max<std::int64_t>(0,ms));
 sidPlaylistRevision.fetch_add(1);return {};
}
juce::String BiscotProcessor::setSidIntro(int row,std::int64_t ms){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);auto tree=sidPlaylistTree();if(row<0||row>=tree.getNumChildren())return "No SID selected";
 auto entry=tree.getChild(row);if(bool(entry.getProperty("locked",false)))return "SID locked";
 entry.setProperty("introMs",juce::int64(std::max<std::int64_t>(0,ms)),nullptr);
 if(row==sidLoadedRow.load()){std::lock_guard<std::mutex> audio(sidMutex);const bool atStart=!sidTransportEngaged.load()||sidIntroFrames>0;sidIntroMs=std::max<std::int64_t>(0,ms);if(atStart)sidIntroFrames=sidRealtimePauseFrames(sidIntroMs,sidHostRate.load());}
 sidPlaylistRevision.fetch_add(1);return {};
}
static SidSongFade readSidSongFade(const juce::ValueTree& entry){return {std::max<std::int64_t>(0,juce::int64(entry.getProperty("fadeInMs",0))),std::max<std::int64_t>(0,juce::int64(entry.getProperty("fadeOutMs",0))),std::clamp(int(entry.getProperty("fadeInCurve",0)),0,4),std::clamp(int(entry.getProperty("fadeOutCurve",0)),0,4),std::clamp(double(entry.getProperty("fadeInOffsetMs",0.)),0.,3600000.),std::clamp(double(entry.getProperty("fadeOutOffsetMs",0.)),0.,3600000.)};}
juce::String BiscotProcessor::setSidSongFade(int row,const SidSongFade& fade){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);auto tree=sidPlaylistTree();if(row<0||row>=tree.getNumChildren())return "No SID selected";
 auto entry=tree.getChild(row);if(bool(entry.getProperty("locked",false)))return "SID locked";
 entry.setProperty("fadeInMs",juce::int64(fade.inMs),nullptr);entry.setProperty("fadeOutMs",juce::int64(fade.outMs),nullptr);entry.setProperty("fadeInCurve",fade.inCurve,nullptr);entry.setProperty("fadeOutCurve",fade.outCurve,nullptr);
 if(row==sidLoadedRow.load()){std::lock_guard<std::mutex> audio(sidMutex);sidSongFade=fade;}sidPlaylistRevision.fetch_add(1);return {};
}
juce::ValueTree BiscotProcessor::sidTabsTree(){
 auto tabs=state.state.getChildWithName("SIDPlaylistTabs");if(!tabs.isValid()){tabs=juce::ValueTree("SIDPlaylistTabs");tabs.setProperty("active",0,nullptr);state.state.addChild(tabs,-1,nullptr);}return tabs;
}
int BiscotProcessor::sidPlaylistTabCount() const{std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);return state.state.getChildWithName("SIDPlaylistTabs").getNumChildren()+1;}
int BiscotProcessor::sidPlaylistTabIndex() const{std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);const auto tabs=state.state.getChildWithName("SIDPlaylistTabs");return tabs.isValid()?std::clamp(int(tabs.getProperty("active",0)),0,sidPlaylistTabCount()-1):0;}
juce::ValueTree BiscotProcessor::sidPlaylistTabTree(int index) const{
 const int current=sidPlaylistTabIndex();if(index==current)return sidPlaylistTree();return state.state.getChildWithName("SIDPlaylistTabs").getChild(sidPlaylistInactiveIndex(current,index));
}
juce::StringArray BiscotProcessor::sidPlaylistTabNames() const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);juce::StringArray names;
 for(int i=0;i<sidPlaylistTabCount();++i){auto t=sidPlaylistTabTree(i);auto name=t.isValid()?t.getProperty("libraryFile").toString():juce::String();names.add(name.isEmpty()?(t.isValid()?t.getProperty("bundleTitle","Untitled").toString():juce::String("Untitled")):name.upToLastOccurrenceOf(".biscot-sidplaylist",false,true));}return names;
}
void BiscotProcessor::rememberSavedSidPlaylist(){auto tree=sidPlaylistTree();for(auto& item:sidSavedPlaylists)if(item.first==tree){item.second=sidPlaylistComparison(tree);return;}sidSavedPlaylists.emplace_back(tree,sidPlaylistComparison(tree));}
bool BiscotProcessor::sidPlaylistDirty(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();if(!tree.isValid())return false;
 for(const auto& item:sidSavedPlaylists)if(item.first==tree)return !item.second.isEquivalentTo(sidPlaylistComparison(tree));
 if(currentSidPlaylistFile()==juce::File())return tree.hasProperty("importCleanHash")?!sidImportUnchanged(tree):tree.getNumChildren()>0;
 // A project may have restored unsaved edits; compare with disk, never assume it is current.
 const auto file=currentSidPlaylistFile();if(file.getSize()>64*1024*1024)return true;
 auto xml=juce::XmlDocument::parse(file);if(!xml||!xml->hasTagName("SIDPlaylist"))return true;
 return !sidPlaylistComparison(juce::ValueTree::fromXml(*xml)).isEquivalentTo(sidPlaylistComparison(tree));
}
bool BiscotProcessor::sidAllPlaylistsDirty(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);storeSidRegions();captureSidMix();
 for(int i=0;i<sidPlaylistTabCount();++i){
  auto tree=sidPlaylistTabTree(i);if(!tree.isValid())continue;
  const auto content=sidPlaylistComparison(tree,true);
  const auto setHash=tree.getProperty("closeSetCleanHash").toString();
  if(setHash.isNotEmpty()){if(setHash!=sidCanonicalTreeFingerprint(content))return true;continue;}
  bool known=false;
  for(const auto& item:sidSavedPlaylists)if(item.first==tree){known=true;if(!content.isEquivalentTo(sidSavedContentComparison(item.second)))return true;break;}
  if(known)continue;
  const auto path=tree.getProperty("libraryPath").toString(),name=tree.getProperty("libraryFile").toString();
  const auto file=juce::File::isAbsolutePath(path)?juce::File(path):name.endsWithIgnoreCase(".biscot-sidplaylist")&&name==juce::File::createLegalFileName(name)?sidPlaylistFolder().getChildFile(name):juce::File();
  if(file!=juce::File()){if(file.getSize()>64*1024*1024)return true;auto xml=juce::XmlDocument::parse(file);if(!xml||!xml->hasTagName("SIDPlaylist")||!content.isEquivalentTo(sidPlaylistComparison(juce::ValueTree::fromXml(*xml),true)))return true;continue;}
  if(tree.hasProperty("importCleanHash")||tree.hasProperty("importContentHash")){if(!sidImportContentUnchanged(tree))return true;continue;}
  if(tree.getNumChildren()>0)return true; // no trustworthy baseline
 }
 return false;
}
bool BiscotProcessor::sidHasClosablePlaylist() const {
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);const auto tree=sidPlaylistTree();
 return sidPlaylistTabCount()>1||(tree.isValid()&&(tree.getNumChildren()>0||tree.hasProperty("bundleTitle")||tree.hasProperty("libraryFile")));
}
juce::String BiscotProcessor::toggleSidSongRepeat(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto entry=sidPlaylistTree().getChild(currentSidEntry());
 if(!entry.isValid()||!sidActive.load())return {};
 const bool on=!sidSongRepeat.load();sidRepeatEntry=on?entry:juce::ValueTree();sidSongRepeat.store(on);
 return on?(sidDurationMs.load()>0?"Song loop On":"Song loop On. Set a finite length to repeat"):"Song loop Off";
}
juce::String BiscotProcessor::toggleSidPlaylistRepeat(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto tree=sidPlaylistTree();if(!tree.isValid()||tree.getNumChildren()==0)return {};
 auto it=std::find(sidLoopPlaylists.begin(),sidLoopPlaylists.end(),tree);const bool on=it==sidLoopPlaylists.end();
 if(on)sidLoopPlaylists.push_back(tree);else sidLoopPlaylists.erase(it);sidPlaylistRepeat.store(on);
 return on?(sidDurationMs.load()>0?"Playlist loop On":"Playlist loop On. Set a finite song length to repeat"):"Playlist loop Off";
}
void BiscotProcessor::closeAllSidPlaylists(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 closeNativeSid();sidLoopPlaylists.clear();auto tabs=state.state.getChildWithName("SIDPlaylistTabs");if(tabs.isValid())state.state.removeChild(tabs,nullptr);sidSavedPlaylists.clear();
 juce::ValueTree tree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);
 state.state.addChild(tree,-1,nullptr);state.state.setProperty("sidLengthMode",0,nullptr);
 sidPlayerUi.pauseSelected=false;setSidValue(sidTriggerIndex,0.f);enterSidMode();sidPlaylistRevision.fetch_add(1);
}
void BiscotProcessor::parkSidPlaylist(){
 storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();auto tabs=sidTabsTree();const int index=sidPlaylistTabIndex();
 if(!tree.isValid()||(tree.getNumChildren()==0&&currentSidPlaylistFile()==juce::File()&&!tree.hasProperty("bundleTitle"))){closeNativeSid();return;}
 state.state.removeChild(tree,nullptr);closeNativeSid();tabs.addChild(tree,index,nullptr);tabs.setProperty("active",tabs.getNumChildren(),nullptr);
}
void BiscotProcessor::newSidPlaylist(){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 storeSidRegions();captureSidMix();auto previous=sidPlaylistTree();auto tabs=sidTabsTree();const int index=sidPlaylistTabIndex();
 if(!previous.isValid()){previous=juce::ValueTree("SIDPlaylist");previous.setProperty("selected",-1,nullptr);previous.setProperty("lengthMode",0,nullptr);}else state.state.removeChild(previous,nullptr);
 closeNativeSid();tabs.addChild(previous,index,nullptr);tabs.setProperty("active",tabs.getNumChildren(),nullptr);
 juce::ValueTree tree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);
 state.state.addChild(tree,-1,nullptr);state.state.setProperty("sidLengthMode",0,nullptr);
 sidPlayerUi.pauseSelected=false;setSidValue(sidTriggerIndex,0.f);enterSidMode();sidPlaylistRevision.fetch_add(1);
}
void BiscotProcessor::ensureExplorerSidPlaylist(){ensureAutomaticSidPlaylist(false);}
void BiscotProcessor::ensureTrackerSidPlaylist(){ensureAutomaticSidPlaylist(true);}
void BiscotProcessor::ensureAutomaticSidPlaylist(bool tracker){
 const char* key=tracker?"trackerOpenPlaylist":"explorerOpenPlaylist";const char* title=tracker?"Tracker":"Explorer";
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 for(int i=0;i<sidPlaylistTabCount();++i){
  auto tree=sidPlaylistTabTree(i);
  if(tree.isValid()&&bool(tree.getProperty(key,false))){
   if(i!=sidPlaylistTabIndex())switchSidPlaylistTab(i);
   auto active=sidPlaylistTree();active.removeProperty("libraryFile",nullptr);active.removeProperty("libraryPath",nullptr);active.setProperty("bundleTitle",title,nullptr);
   return;
  }
 }
 auto tree=sidPlaylistTree();
 // Reuse a pristine unnamed tab, but never replace a personal playlist.
 if(!tree.isValid()){tree=juce::ValueTree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);state.state.addChild(tree,-1,nullptr);}
 else if(tree.getNumChildren()!=0||tree.hasProperty("bundleTitle")||currentSidPlaylistFile()!=juce::File()){
  newSidPlaylist();tree=sidPlaylistTree();
 }
 if(tree.isValid()){tree.setProperty(key,true,nullptr);tree.setProperty("bundleTitle",title,nullptr);sidPlaylistRevision.fetch_add(1);}
}
juce::String BiscotProcessor::switchSidPlaylistTab(int index,bool discard){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);auto tabs=sidTabsTree();const int old=sidPlaylistTabIndex(),count=sidPlaylistTabCount();
 if(index<0||index>=count||(!discard&&index==old))return {};
 storeSidRegions();captureSidMix();auto current=sidPlaylistTree();auto next=index==old?juce::ValueTree():sidPlaylistTabTree(index);
 if(next.isValid())tabs.removeChild(next,nullptr);
 if(current.isValid())state.state.removeChild(current,nullptr);
 closeNativeSid();
 if(!discard){if(!current.isValid()){current=juce::ValueTree("SIDPlaylist");current.setProperty("selected",-1,nullptr);current.setProperty("lengthMode",0,nullptr);}tabs.addChild(current,sidPlaylistParkIndex(old,index),nullptr);}
 else {sidSavedPlaylists.erase(std::remove_if(sidSavedPlaylists.begin(),sidSavedPlaylists.end(),[&](const auto& p){return p.first==current;}),sidSavedPlaylists.end());sidLoopPlaylists.erase(std::remove(sidLoopPlaylists.begin(),sidLoopPlaylists.end(),current),sidLoopPlaylists.end());}
 if(!next.isValid()){next=juce::ValueTree("SIDPlaylist");next.setProperty("selected",-1,nullptr);next.setProperty("lengthMode",0,nullptr);}
 tabs.setProperty("active",discard?sidPlaylistAfterClose(old,index):index,nullptr);state.state.addChild(next,-1,nullptr);
 state.state.setProperty("sidLengthMode",std::clamp(int(next.getProperty("lengthMode",0)),0,2),nullptr);setSidValue(sidTriggerIndex,0.f);enterSidMode();refreshSidLengths();sidPlaylistRevision.fetch_add(1);
 if(!next.getNumChildren())return {};return selectSidEntry(std::clamp(int(next.getProperty("selected",0)),0,next.getNumChildren()-1));
}
juce::String BiscotProcessor::closeSidPlaylistTab(){std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);const int index=sidPlaylistTabIndex(),count=sidPlaylistTabCount();return switchSidPlaylistTab(index+1<count?index+1:std::max(0,index-1),true);}
juce::String BiscotProcessor::saveSidPlaylist(const juce::File& target){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 storeSidRegions();captureSidMix();stripLegacySidMapping();
 auto tree=sidPlaylistTree();if(!tree.isValid()){tree=juce::ValueTree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);state.state.addChild(tree,-1,nullptr);}
 auto dest=target.withFileExtension(".biscot-sidplaylist");
#if defined(BISCOT_PORTABLE_PLAYER)
 if(!dest.isAChildOf(sidPlaylistFolder()))return "Save the playlist inside the portable Playlists folder";
#endif
 for(int i=0;i<sidPlaylistTabCount();++i)if(i!=sidPlaylistTabIndex()){const auto stored=sidPlaylistTabTree(i).getProperty("libraryPath").toString();if(juce::File::isAbsolutePath(stored)&&juce::File(stored)==dest)return "Playlist already open in another tab";}

  if(dest!=target&&dest.existsAsFile())return "Choose the existing playlist with its extension to confirm overwrite";
 if(dest.getParentDirectory().createDirectory().failed())return "Cannot create playlist folder";
 auto copy=tree.createCopy();copy.removeProperty("importCleanHash",nullptr);copy.removeProperty("autosave",nullptr);copy.removeProperty("explorerOpenPlaylist",nullptr);copy.removeProperty("trackerOpenPlaylist",nullptr);copy.setProperty("libraryFile",dest.getFileName(),nullptr);copy.removeProperty("importContentHash",nullptr);copy.removeProperty("closeSetCleanHash",nullptr);copy.setProperty("libraryPath",dest.getFullPathName(),nullptr);
 auto xml=copy.createXml();if(xml&&xml->toString().getNumBytesAsUTF8()>64*1024*1024)return "Playlist too large";if(!xml||!dest.replaceWithText(xml->toString())){sidPlaylistSaveFailed.store(true);return "Cannot save playlist";}
 tree.removeProperty("importCleanHash",nullptr);tree.removeProperty("importContentHash",nullptr);tree.removeProperty("closeSetCleanHash",nullptr);tree.removeProperty("autosave",nullptr);if(!currentExplorerPlaylist()){tree.setProperty("libraryFile",dest.getFileName(),nullptr);tree.setProperty("libraryPath",dest.getFullPathName(),nullptr);}sidPlaylistRevision.fetch_add(1);sidPlaylistSaveFailed.store(false);rememberSavedSidPlaylist();return {};
}
static bool validSidPlaylistLinks(const juce::ValueTree& tree){
 if(!tree.hasType("SIDPlaylist"))return false;
 for(int i=0;i<tree.getNumChildren();++i){auto n=tree.getChild(i);auto name=n.getProperty("file").toString();if(!sidValidLink(n))return false;}return true;
}
// Both the VST3 and portable player use the same validated disk reader.
static juce::ValueTree readSidPlaylistFile(const juce::File& path,juce::String& error){
 if(path.getSize()>64*1024*1024){error="Playlist too large";return {};}
 auto xml=juce::XmlDocument::parse(path);if(!xml||!xml->hasTagName("SIDPlaylist")){error="Invalid playlist";return {};}
 auto tree=juce::ValueTree::fromXml(*xml);if(!validSidPlaylistLinks(tree)){error="Invalid SID link";return {};}
 tree.removeProperty("explorerOpenPlaylist",nullptr);tree.removeProperty("trackerOpenPlaylist",nullptr);error.clear();return tree;
}
static void detachSidPlaylistSetFile(juce::ValueTree tree){
 auto name=tree.getProperty("libraryFile").toString();if(name.isNotEmpty())tree.setProperty("bundleTitle",name.upToLastOccurrenceOf(".biscot-sidplaylist",false,true),nullptr);
 else if(!tree.hasProperty("bundleTitle"))tree.setProperty("bundleTitle","Untitled",nullptr);
 for(const auto* key:{"libraryFile","libraryPath","autosave","explorerOpenPlaylist","trackerOpenPlaylist","importCleanHash","importContentHash","closeSetCleanHash"})tree.removeProperty(key,nullptr);
}
juce::String BiscotProcessor::copySidPlaylistSong(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();migrateSidSongFx(tree);
 auto entry=tree.getChild(currentSidEntry());if(!entry.isValid())return "No SID selected";
 sidClipboardIsSlice=false;sidPlaylistSongClipboard=entry.createCopy();sidPlaylistSongClipboard.setProperty("lengthMode",int(sidRowMode(entry,tree)),nullptr);
 return "Song copied";
}
juce::String BiscotProcessor::cutSidPlaylistSong(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);const int row=currentSidEntry();
 const auto error=copySidPlaylistSong();if(error!="Song copied")return error;
 const auto removed=removeSidEntries({row},true);return removed.isEmpty()?juce::String("Song cut"):removed;
}
juce::String BiscotProcessor::pasteSidPlaylistSong(){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);if(sidClipboardIsSlice)return pasteSidSlice();if(!sidPlaylistSongClipboard.isValid())return "No copied song";
 storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();if(!tree.isValid()){tree=juce::ValueTree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);state.state.addChild(tree,-1,nullptr);}
 auto entry=sidPlaylistSongClipboard.createCopy();if(sidIsClip(entry))entry.setProperty("file","Slice-"+juce::Uuid().toString()+".sidclip",nullptr);auto fx=SidPlayerFx::decode(entry.getProperty("fxState").toString());for(auto& slot:fx)if(slot.occupied)slot.identity=juce::Uuid().toString();entry.setProperty("fxState",SidPlayerFx::encode(fx),nullptr);
 auto regions=entry.getChildWithName("SIDRegions");if(!bool(entry.getProperty("locked",false)))for(int i=0;i<regions.getNumChildren();++i)regions.getChild(i).setProperty("saved",false,nullptr);
 const int row=tree.getNumChildren();tree.addChild(entry,-1,nullptr);sidPlaylistRevision.fetch_add(1);return selectSidEntry(row);
}
bool BiscotProcessor::moveSidPlaylistSong(int direction){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 auto tree=sidPlaylistTree();const int row=currentSidEntry(),count=tree.getNumChildren();
 if(row<0||row>=count||!direction)return false;
 const int next=row+(direction>0?1:-1);if(next<0||next>=count)return false;
 // Capture the current row before changing its index; do not reload the SID or FX.
 storeSidRegions();captureSidMix();
 const int loaded=sidLoadedRow.load();
 tree.moveChild(row,next,nullptr);tree.setProperty("selected",next,nullptr);
 if(loaded==row)sidLoadedRow.store(next);else if(loaded==next)sidLoadedRow.store(row);
 sidPlaylistRevision.fetch_add(1);return true;
}
juce::File BiscotProcessor::currentSidPlaylistSetFile() const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 auto path=state.state.getChildWithName("SIDPlaylistTabs").getProperty("setPath").toString();
 return juce::File::isAbsolutePath(path)?juce::File(path):juce::File();
}
juce::String BiscotProcessor::saveSidPlaylistSet(const juce::File& target,bool overwrite){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);storeSidRegions();captureSidMix();
 const auto dest=target.withFileExtension(".biscot-sidmultiplaylist");if(dest.exists()&&(!overwrite||dest!=currentSidPlaylistSetFile()))return "Name already exists. Choose another name";
 juce::ValueTree set("SIDPlaylistSet");set.setProperty("version",1,nullptr);set.setProperty("active",sidPlaylistTabIndex(),nullptr);
 for(int i=0;i<sidPlaylistTabCount();++i){auto tree=sidPlaylistTabTree(i);auto copy=tree.isValid()?tree.createCopy():juce::ValueTree("SIDPlaylist");migrateSidSongFx(copy);detachSidPlaylistSetFile(copy);set.addChild(copy,-1,nullptr);}
 if(dest.getParentDirectory().createDirectory().failed())return "Cannot create playlist sets folder";
 auto xml=set.createXml();if(!xml)return "Cannot create playlist set";auto text=xml->toString();if(text.getNumBytesAsUTF8()>64*1024*1024)return "Playlist set too large";
 // Never change individual playlist filenames or saved baselines here.
 if(!dest.replaceWithText(text))return "Cannot save playlist set";sidTabsTree().setProperty("setPath",dest.getFullPathName(),nullptr);
 for(int i=0;i<sidPlaylistTabCount();++i){auto tree=sidPlaylistTabTree(i);if(tree.isValid())tree.setProperty("closeSetCleanHash",sidPlaylistContentFingerprint(tree),nullptr);}
 return {};
}
#if defined(BISCOT_PORTABLE_PLAYER)
void BiscotProcessor::flushPortableWorkspaceChanges(bool explicitBoundary){
 // The normal processor timer already flushes mixer and marker edits. Do not
 // acquire either playlist or audio locks just because the UI timer fired.
 if(!explicitBoundary&&sidPlayerFx.revision()==sidFxCapturedRevision)return;
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 if(explicitBoundary){storeSidRegions(false);captureSidMix();}
 else captureSidFx();
}
// Private session/undo snapshots retain named-file associations. Unlike a
// Multi Playlist export they never overwrite or detach a user playlist.
juce::ValueTree BiscotProcessor::snapshotSidWorkspace(bool forSession){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);storeSidRegions();captureSidMix();
 juce::ValueTree workspace("SIDWorkspace");workspace.setProperty("version",1,nullptr);workspace.setProperty("active",sidPlaylistTabIndex(),nullptr);
 const auto setFile=currentSidPlaylistSetFile();if(setFile.isAChildOf(sidPlaylistSetFolder()))workspace.setProperty("setPath",setFile.getRelativePathFrom(sidPlaylistSetFolder()),nullptr);
 for(int i=0;i<sidPlaylistTabCount();++i){auto tree=sidPlaylistTabTree(i);auto copy=tree.isValid()?tree.createCopy():juce::ValueTree("SIDPlaylist");
  const auto stored=copy.getProperty("libraryPath").toString();if(juce::File::isAbsolutePath(stored)){const juce::File path(stored);if(path.isAChildOf(sidPlaylistFolder())){
   if(forSession){const auto comparison=sidPlaylistComparison(tree);bool clean=false;bool known=false;
    for(const auto& item:sidSavedPlaylists)if(item.first==tree){known=true;clean=item.second.isEquivalentTo(comparison);break;}
    if(!known){juce::String error;const auto disk=readSidPlaylistFile(path,error);clean=disk.isValid()&&sidPlaylistComparison(disk).isEquivalentTo(comparison);}
    copy.setProperty("sessionDiskClean",clean,nullptr);
   }
   copy.setProperty("libraryPath",path.getRelativePathFrom(sidPlaylistFolder()),nullptr);
  }else copy.removeProperty("libraryPath",nullptr);}
  copy.removeProperty("autosave",nullptr);workspace.addChild(copy,-1,nullptr);
 }return workspace;
}
bool BiscotProcessor::sameSidWorkspaceEdits(const juce::ValueTree& a,const juce::ValueTree& b){
 if(!a.isValid()||!b.isValid()||a.getNumChildren()!=b.getNumChildren())return false;
 for(int i=0;i<a.getNumChildren();++i){const auto left=a.getChild(i),right=b.getChild(i);if(left.getNumChildren()!=right.getNumChildren())return false;if(left.isEquivalentTo(right))continue;if(!sidPlaylistComparison(left).isEquivalentTo(sidPlaylistComparison(right)))return false;}
 return true;
}
juce::String BiscotProcessor::restoreSidWorkspace(const juce::ValueTree& workspace,bool fromSession){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 const int count=workspace.getNumChildren(),active=int(workspace.getProperty("active",0));
 if(!workspace.hasType("SIDWorkspace")||int(workspace.getProperty("version",0))!=1||count<1||active<0||active>=count)return "Invalid player session";
 for(int i=0;i<count;++i)if(!validSidPlaylistLinks(workspace.getChild(i)))return "Invalid SID link in player session";
 closeNativeSid();auto oldTabs=state.state.getChildWithName("SIDPlaylistTabs");if(oldTabs.isValid())state.state.removeChild(oldTabs,nullptr);sidSavedPlaylists.clear();
 auto tabs=sidTabsTree();tabs.setProperty("active",active,nullptr);const auto relativeSet=workspace.getProperty("setPath").toString();if(relativeSet.isNotEmpty()&&!juce::File::isAbsolutePath(relativeSet)){auto f=sidPlaylistSetFolder().getChildFile(relativeSet);if(f.isAChildOf(sidPlaylistSetFolder()))tabs.setProperty("setPath",f.getFullPathName(),nullptr);}juce::ValueTree next;
 for(int i=0;i<count;++i){auto tree=workspace.getChild(i).createCopy();migrateSidSongFx(tree);tree.removeProperty("autosave",nullptr);
  const bool clean=bool(tree.getProperty("sessionDiskClean",false));tree.removeProperty("sessionDiskClean",nullptr);
  const auto relative=tree.getProperty("libraryPath").toString();tree.removeProperty("libraryPath",nullptr);
  if(relative.isNotEmpty()&&!juce::File::isAbsolutePath(relative)){const auto resolved=sidPlaylistFolder().getChildFile(relative);if(resolved.isAChildOf(sidPlaylistFolder())){
   // On startup only, refresh an externally changed file when the previous
   // session was clean. Undo/redo must always restore the actual snapshot.
   if(fromSession&&clean){juce::String error;auto disk=readSidPlaylistFile(resolved,error);if(disk.isValid()){
    const auto baseline=sidPlaylistComparison(disk);
    if(!baseline.isEquivalentTo(sidPlaylistComparison(tree))){const bool explorer=bool(tree.getProperty("explorerOpenPlaylist",false)),tracker=bool(tree.getProperty("trackerOpenPlaylist",false));tree=disk;migrateSidSongFx(tree);tree.removeProperty("autosave",nullptr);if(explorer)tree.setProperty("explorerOpenPlaylist",true,nullptr);if(tracker)tree.setProperty("trackerOpenPlaylist",true,nullptr);}
    tree.setProperty("libraryFile",resolved.getFileName(),nullptr);sidSavedPlaylists.emplace_back(tree,sidPlaylistComparison(tree));
   }}
   tree.setProperty("libraryPath",resolved.getFullPathName(),nullptr);
  }}
  if(bool(tree.getProperty("explorerOpenPlaylist",false))||bool(tree.getProperty("trackerOpenPlaylist",false))){tree.removeProperty("libraryPath",nullptr);tree.removeProperty("libraryFile",nullptr);tree.setProperty("bundleTitle",bool(tree.getProperty("trackerOpenPlaylist",false))?"Tracker":"Explorer",nullptr);}
  if(i==active)next=tree;else tabs.addChild(tree,-1,nullptr);
 }
 state.state.addChild(next,-1,nullptr);state.state.setProperty("sidLengthMode",std::clamp(int(next.getProperty("lengthMode",0)),0,2),nullptr);
 setSidValue(sidTriggerIndex,0.f);enterSidMode();refreshSidLengths();sidPlaylistRevision.fetch_add(1);
 if(next.getNumChildren())return selectSidEntry(std::clamp(int(next.getProperty("selected",0)),0,next.getNumChildren()-1),false,true,true);
 restoreSidFx(next);return {};
}
#endif
juce::String BiscotProcessor::openSidPlaylistSet(const juce::File& path){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 if(path.getSize()>64*1024*1024)return "Playlist set too large";
 auto xml=juce::XmlDocument::parse(path);if(!xml||!xml->hasTagName("SIDPlaylistSet"))return "Invalid playlist set";
 auto set=juce::ValueTree::fromXml(*xml);const int count=set.getNumChildren(),active=int(set.getProperty("active",0));
 if(int(set.getProperty("version",0))!=1||count<1||active<0||active>=count)return "Invalid playlist set";
 // Validate every member before changing the current workspace.
 for(int i=0;i<count;++i)if(!validSidPlaylistLinks(set.getChild(i)))return "Invalid SID link in playlist set";
 parkSidPlaylist();auto tabs=sidTabsTree();const int offset=tabs.getNumChildren();
 tabs.removeProperty("setPath",nullptr);if(offset==0)tabs.setProperty("setPath",path.getFullPathName(),nullptr);
 juce::ValueTree next;
 for(int i=0;i<count;++i){auto tree=set.getChild(i).createCopy();migrateSidSongFx(tree);detachSidPlaylistSetFile(tree);
  for(int j=0;j<tree.getNumChildren();++j){auto markers=tree.getChild(j).getChildWithName("SIDRegions");for(int k=0;k<markers.getNumChildren();++k)markers.getChild(k).setProperty("saved",false,nullptr);}
  tree.setProperty("closeSetCleanHash",sidPlaylistContentFingerprint(tree),nullptr);
  if(i==active)next=tree;else{tabs.addChild(tree,-1,nullptr);sidSavedPlaylists.emplace_back(tree,sidPlaylistComparison(tree));}}
 tabs.setProperty("active",offset+active,nullptr);state.state.addChild(next,-1,nullptr);
 state.state.setProperty("sidLengthMode",std::clamp(int(next.getProperty("lengthMode",0)),0,2),nullptr);setSidValue(sidTriggerIndex,0.f);enterSidMode();refreshSidLengths();sidPlaylistRevision.fetch_add(1);
 juce::String error;if(next.getNumChildren())error=selectSidEntry(std::clamp(int(next.getProperty("selected",0)),0,next.getNumChildren()-1));
 rememberSavedSidPlaylist();return error;
}
juce::String BiscotProcessor::openSidPlaylist(const juce::File& path){
 if(path.hasFileExtension("biscot-sidset")||path.hasFileExtension("biscot-sidmultiplaylist"))return openSidPlaylistSet(path);
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 storeSidRegions();captureSidMix();
 // An explicit Open is a disk read, not a tab-selection shortcut. In
 // particular the portable LastSession may hold an older version of this file.
 juce::String error;auto tree=readSidPlaylistFile(path,error);if(!tree.isValid())return error;
 auto diskComparison=sidPlaylistComparison(tree);
 for(int i=0;i<tree.getNumChildren();++i){auto markers=tree.getChild(i).getChildWithName("SIDRegions");for(int j=0;j<markers.getNumChildren();++j)markers.getChild(j).setProperty("saved",false,nullptr);}
 migrateSidSongFx(tree);tree.removeProperty("autosave",nullptr);tree.setProperty("libraryFile",path.getFileName(),nullptr);tree.setProperty("libraryPath",path.getFullPathName(),nullptr);
#if defined(BISCOT_PORTABLE_PLAYER)
 if(!path.isAChildOf(sidPlaylistFolder())){tree.setProperty("bundleTitle",path.getFileNameWithoutExtension(),nullptr);tree.removeProperty("libraryFile",nullptr);tree.removeProperty("libraryPath",nullptr);}
#endif
 bool replacedActive=false;
 for(int i=0;i<sidPlaylistTabCount();++i){auto previous=sidPlaylistTabTree(i);if(!previous.isValid())continue;
  const auto stored=previous.getProperty("libraryPath").toString();
  const auto name=previous.getProperty("libraryFile").toString();
  const auto existing=juce::File::isAbsolutePath(stored)?juce::File(stored):name.isNotEmpty()?sidPlaylistFolder().getChildFile(name):juce::File();
  if(existing!=path)continue;
  const auto comparison=sidPlaylistComparison(previous);
  bool clean=diskComparison.isEquivalentTo(comparison);
  for(const auto& item:sidSavedPlaylists)if(item.first==previous){clean=clean||item.second.isEquivalentTo(comparison);break;}
  // When the saved baseline is unknown (e.g. a legacy LastSession) preserve
  // the divergent copy. It is detached, so Ctrl+S cannot overwrite the new file.
  sidSavedPlaylists.erase(std::remove_if(sidSavedPlaylists.begin(),sidSavedPlaylists.end(),[&](const auto& item){return item.first==previous;}),sidSavedPlaylists.end());
  if(!clean){detachSidPlaylistSetFile(previous);previous.setProperty("bundleTitle",path.getFileNameWithoutExtension()+" (previous copy)",nullptr);break;}
  if(i==sidPlaylistTabIndex()){closeNativeSid();replacedActive=true;break;}
  auto tabs=sidTabsTree();const auto index=tabs.indexOf(previous);if(index>=0){tabs.removeChild(previous,nullptr);tabs.addChild(tree,index,nullptr);auto result=switchSidPlaylistTab(i);rememberSavedSidPlaylist();return result;}
 }
 if(!replacedActive)parkSidPlaylist();
 state.state.addChild(tree,-1,nullptr);state.state.setProperty("sidLengthMode",std::clamp(int(tree.getProperty("lengthMode",0)),0,2),nullptr);
 setSidValue(sidTriggerIndex,0.f);enterSidMode();refreshSidLengths();sidPlaylistRevision.fetch_add(1);
 if(tree.getNumChildren()==0){restoreSidFx(tree);rememberSavedSidPlaylist();return {};}
 error=selectSidEntry(std::clamp(int(tree.getProperty("selected",0)),0,tree.getNumChildren()-1));rememberSavedSidPlaylist();return error;
}
// File I/O and header parsing use a detached tree; never touch APVTS or the
// active SID session on the import worker. Publication is on the message thread.
BiscotProcessor::SidImportResult BiscotProcessor::prepareSidFiles(const juce::Array<juce::File>& files,const std::function<bool(int,int)>& progress){
 SidImportResult result;auto& rows=result.rows;auto& lastAdded=result.lastAdded;auto& failed=result.failed;auto& lastError=result.lastError;
 const auto folder=sidLibrary();if(folder.createDirectory().failed()){result.failed=files.size();result.lastError="Cannot create SID library";return result;}
 // A detached template contains the 15 fixed filter defaults, not 1025 repeated parameter scans.
 juce::ValueTree defaults("SID");
 for(size_t i=sidFilterEngineIndex;i<sidPlayerParameters.size();++i){if(!sidIsFilterEngine(i))continue;const auto& d=sidPlayerParameters[i];defaults.setProperty(juce::Identifier(juce::String("mix_")+d.id),d.initial,nullptr);}
 int processed=0;
 for(const auto& f:files){
  if(progress&&!progress(processed++,files.size()))break;
  if(!isPlayerMusicFile(f))continue;
  juce::MemoryBlock data;if(f.getSize()<4||f.getSize()>(f.hasFileExtension("sid")?1024*1024:adlibMaxBytes)||!f.loadFileAsData(data)){++failed;continue;}
  if(!f.hasFileExtension("sid")){try{auto tracks=importAdlib(f,data);int position=0;for(auto& track:tracks){++position;juce::MemoryBlock stream(track.bytes.data(),track.bytes.size());auto title=f.getFileName();if(tracks.size()>1)title+=" - Subsong "+juce::String(position);auto dest=copySidToPreparedFolder(folder,stream,title+".bopl");if(!dest.existsAsFile())throw std::runtime_error("Cannot save AdLib stream");auto e=defaults.createCopy();e.setProperty("file",dest.getFileName(),nullptr);e.setProperty("title",title,nullptr);e.setProperty("song",1,nullptr);e.setProperty("songs",1,nullptr);e.setProperty("startSong",1,nullptr);e.setProperty("md5",juce::MD5(stream).toHexString(),nullptr);e.setProperty("author",track.author,nullptr);const auto& m=track.metadata;const auto utf=[](const std::string& v){return juce::String::fromUTF8(v.c_str());};
   e.setProperty("released",utf(m.released),nullptr);e.setProperty("adlibSource",f.getFileName(),nullptr);e.setProperty("adlibFormat",utf(m.format),nullptr);
   e.setProperty("adlibTitle",utf(m.title),nullptr);e.setProperty("adlibGame",utf(m.game),nullptr);e.setProperty("adlibSystem",utf(m.system),nullptr);e.setProperty("adlibCreator",utf(m.creator),nullptr);e.setProperty("adlibNotes",utf(m.notes),nullptr);
   if(m.version)e.setProperty("adlibVersion",int(m.version),nullptr);if(m.clock)e.setProperty("adlibClock",int(m.clock),nullptr);
   if(m.format=="VGM"||m.format=="VGZ (compressed VGM)"){e.setProperty("adlibTotalSamples",juce::int64(m.totalSamples),nullptr);e.setProperty("adlibLoop",m.hasLoop,nullptr);e.setProperty("adlibLoopSamples",juce::int64(m.loopSamples),nullptr);}
   e.setProperty("adlibMs",track.ms,nullptr);e.setProperty("trackRow",true,nullptr);e.setProperty("lengthMode",0,nullptr);e.setProperty("mix_sidSeekSeconds",sidPlayerParameters[sidSeekSecondsIndex].initial,nullptr);e.setProperty("locked",true,nullptr);lastAdded=int(rows.size());rows.push_back(e);result.embeddedLengths.push_back(track.ms);}}catch(const std::exception& e){++failed;lastError=juce::String::fromUTF8(e.what());}continue;}
  int count=0,defaultSong=1;juce::String hash;juce::ValueTree header("Header");
  try {auto* bytes=static_cast<const std::uint8_t*>(data.getData());if(std::memcmp(bytes,"PSID",4)!=0&&std::memcmp(bytes,"RSID",4)!=0){++failed;continue;}SidTune tune(bytes,static_cast<uint_least32_t>(data.getSize()));if(!tune.getStatus()||(tune.getInfo()->sidChips()<1||tune.getInfo()->sidChips()>int(sidMaxChips))){++failed;lastError=!tune.getStatus()?juce::String::fromUTF8(tune.statusString()):juce::String("Unsupported SID count");continue;}count=int(tune.getInfo()->songs());defaultSong=int(tune.getInfo()->startSong());char key[SidTune::MD5_LENGTH+1]{};if(count<1||count>256||!tune.createMD5New(key)){++failed;continue;}hash=juce::String(key);sidStoreHeaderFields(header,*tune.getInfo());}
  catch(...){++failed;continue;}
  auto dest=copySidToPreparedFolder(folder,data,f.getFileName());if(!dest.existsAsFile()){++failed;lastError="Cannot copy SID";continue;}
  lastAdded=int(rows.size());
  for(int song=1;song<=count;++song){auto entry=defaults.createCopy();entry.setProperty("file",dest.getFileName(),nullptr);entry.setProperty("title",f.getFileName(),nullptr);entry.setProperty("song",song,nullptr);entry.setProperty("songs",count,nullptr);entry.setProperty("startSong",defaultSong,nullptr);entry.setProperty("md5",hash,nullptr);entry.setProperty("trackRow",true,nullptr);entry.setProperty("lengthMode",0,nullptr);entry.setProperty("mix_sidSeekSeconds",sidPlayerParameters[sidSeekSecondsIndex].initial,nullptr);entry.setProperty("author",header.getProperty("author"),nullptr);entry.setProperty("released",header.getProperty("released"),nullptr);
   // Lock only newly imported tracks, retaining the normal modern filter defaults.
   // Legacy locked rows without explicit filter settings intentionally keep their old sound.
   entry.setProperty("locked",true,nullptr);rows.push_back(std::move(entry));
   result.embeddedLengths.push_back(sidV5EmbeddedLengthMs(static_cast<const std::uint8_t*>(data.getData()),data.getSize(),unsigned(song)));}
 }
 if(progress)progress(processed,files.size());
 return result;
}
juce::String BiscotProcessor::commitSidFiles(SidImportResult result,bool appendAtEnd){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 if(result.lastAdded<0)return result.failed?juce::String(result.failed)+" SID files skipped. "+result.lastError:juce::String("No SID files selected");
 storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();migrateSidSongFx(tree);
 if(!tree.isValid()){tree=juce::ValueTree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);state.state.addChild(tree,-1,nullptr);}
 const int oldCount=tree.getNumChildren();
 const bool cleanImport=currentSidPlaylistFile()==juce::File()&&((oldCount==0&&!tree.hasProperty("importCleanHash"))||sidImportUnchanged(tree))&&std::none_of(sidSavedPlaylists.begin(),sidSavedPlaylists.end(),[&](const auto& saved){return saved.first==tree;});
 const bool contentCleanImport=!cleanImport&&currentSidPlaylistFile()==juce::File()&&!tree.hasProperty("closeSetCleanHash")&&sidImportContentUnchanged(tree);
 const int firstAdded=appendAtEnd?oldCount:(oldCount==0?0:std::clamp(currentSidEntry()+1,0,oldCount));
 for(size_t i=0;i<result.rows.size();++i)tree.addChild(result.rows[i],firstAdded+int(i),nullptr);
 // A middle insertion invalidates the append-only duration hint range.
 if(firstAdded==oldCount)refreshSidLengths(firstAdded,&result.embeddedLengths);
 else refreshSidLengths();
 auto error=selectSidEntry(firstAdded,false,false);if(cleanImport)rememberCleanSidImport(tree);else if(contentCleanImport)tree.setProperty("importContentHash",sidPlaylistContentFingerprint(tree),nullptr);if(error.isNotEmpty())return error;
 setSidValue(sidTriggerIndex,1.f);setNativeSidPlaying(true);
 return result.failed?juce::String(result.failed)+" SID files skipped. "+result.lastError:juce::String();
}
juce::String BiscotProcessor::commitSidFolders(std::vector<SidFolderImport> groups){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 std::vector<juce::ValueTree> ready;
 int failed=0;juce::String lastError;
 for(auto& group:groups){
  auto& result=group.result;failed+=result.failed;if(result.lastError.isNotEmpty())lastError=result.lastError;
  if(result.rows.empty())continue;
  juce::ValueTree tree("SIDPlaylist");tree.setProperty("bundleTitle",group.title,nullptr);tree.setProperty("selected",0,nullptr);
  for(auto& row:result.rows)tree.addChild(row,-1,nullptr);
  rememberCleanSidImport(tree);ready.push_back(tree);
 }
 if(ready.empty())return failed?juce::String(failed)+" files skipped. "+lastError:juce::String("No supported music files in folder");
 // Do not open/stop the player for every author. Park the old tab once,
 // attach detached playlists in order, and load only the first new track.
 parkSidPlaylist();auto tabs=sidTabsTree();const int offset=tabs.getNumChildren();
 tabs.setProperty("active",offset,nullptr);
 for(size_t i=1;i<ready.size();++i)tabs.addChild(ready[i],-1,nullptr);
 auto next=ready.front();state.state.addChild(next,-1,nullptr);state.state.setProperty("sidLengthMode",0,nullptr);
 setSidValue(sidTriggerIndex,0.f);enterSidMode();refreshSidLengths();
 auto error=selectSidEntry(0,false,false);rememberCleanSidImport(next);
 sidPlaylistRevision.fetch_add(1);if(error.isNotEmpty())return error;
 setSidValue(sidTriggerIndex,1.f);setNativeSidPlaying(true);
 return juce::String(int(ready.size()))+" playlists opened"+(failed?juce::String(". ")+juce::String(failed)+" files skipped. "+lastError:juce::String());
}
juce::String BiscotProcessor::appendSidFiles(const juce::Array<juce::File>& files){return commitSidFiles(prepareSidFiles(files));}
juce::String BiscotProcessor::selectSidEntry(int index,bool keepTransport,bool recallPosition,bool restoreSession){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 auto tree=sidPlaylistTree();if(index<0||index>=tree.getNumChildren())return "No SID selected";
 const bool wasPanelOpen=sidMode.load();storeSidRegions();captureSidMix();sidLoadedRow.store(-1);
 auto entry=tree.getChild(index);
 if(entry!=sidRepeatEntry){sidRepeatEntry={};sidSongRepeat.store(false);}
 // Discard loop identities which are no longer in this open workspace.
 sidLoopPlaylists.erase(std::remove_if(sidLoopPlaylists.begin(),sidLoopPlaylists.end(),[&](const auto& candidate){for(int i=0;i<sidPlaylistTabCount();++i)if(sidPlaylistTabTree(i)==candidate)return false;return true;}),sidLoopPlaylists.end());
 sidPlaylistRepeat.store(std::find(sidLoopPlaylists.begin(),sidLoopPlaylists.end(),tree)!=sidLoopPlaylists.end());
 recallPosition=sidRecallOnSelection(recallPosition,bool(entry.getProperty("rememberPosition",false)),restoreSession);sidPauseAfterMs.store(std::max<std::int64_t>(0,juce::int64(entry.getProperty("pauseAfterMs",entry.getProperty("pauseBeforeMs",0)))));auto name=entry.getProperty("file").toString();if(name!=juce::File::createLegalFileName(name)||(!sidIsClip(entry)&&!name.endsWithIgnoreCase(".sid")&&!name.endsWithIgnoreCase(".bopl")))return "Invalid SID link";
 // Do not render a new tune until its own parameter memory is restored.
 struct MixSwitch {std::atomic<bool>& flag;explicit MixSwitch(std::atomic<bool>& f):flag(f){flag.store(true);}~MixSwitch(){flag.store(false);}} switching(sidMixSwitching);
 juce::String err;
 if(sidIsMix(entry)){try{auto sequence=readSidMix(entry);if(sequence.empty())throw std::runtime_error("Invalid Mix source");const auto seconds=sidMixTraceSeconds(sequence),rate=sidHostRate.load();auto next=std::make_unique<SidNativeSession>(sequence,rate,1);err=installSidSession(std::move(next),sidLibrary().getChildFile(name).getFullPathName(),{},int(entry.getProperty("capturedMs")),seconds,rate,keepTransport);}catch(const std::exception& e){err=juce::String::fromUTF8(e.what());}}
 else if(sidIsClip(entry)){try{auto traces=readSidClip(entry);if(traces.empty())throw std::runtime_error("Invalid captured SID source");const double seconds=double(traces.front()->cycles)/traces.front()->initial.clock;const double rate=sidHostRate.load();auto next=std::make_unique<SidNativeSession>(std::move(traces),rate,1);err=installSidSession(std::move(next),sidLibrary().getChildFile(name).getFullPathName(),{},int(entry.getProperty("capturedMs")),seconds,rate,keepTransport);}catch(const std::exception& e){err=juce::String::fromUTF8(e.what());}}
 else {
  const auto song=unsigned(int(entry.getProperty("song",0)));
  err=loadNativeSid(sidLibrary().getChildFile(name),song,keepTransport);
  if(err==juce::String("Cannot read SID file")){
   const auto recovered=recoverSidPlaylistFile(entry);
   if(recovered.existsAsFile()){
    err=loadNativeSid(recovered,song,keepTransport);
    if(err.isEmpty())entry.setProperty("file",recovered.getFileName(),nullptr);
   }else err="Cannot read SID file: "+name+". Not found in this SID library or HVSC.";
  }
 }
 tree.setProperty("selected",index,nullptr);
 if(err.isEmpty()){restoreSidFx(tree,entry);restoreSidMix(entry);entry.setProperty("song",int(sidSong.load()),nullptr);entry.setProperty("md5",juce::String(sidCurrentHash),nullptr);entry.setProperty("songs",int(sidSongs.load()),nullptr);
  {std::lock_guard<std::mutex> audio(sidMutex);restoreSidRegionsLocked(entry);if(!recallPosition||sidEntryLocked()){captureRegions.leaveSlice();if(sidSession->isMix())captureRegions.selectMixPosition(0.);}sidSongFade=readSidSongFade(entry);sidIntroMs=std::max<std::int64_t>(0,juce::int64(entry.getProperty("introMs",0)));sidIntroFrames=sidRealtimePauseFrames(sidIntroMs,sidHostRate.load());updateSidDuration();const auto start=std::llround(sidStartMs.load()*sidHostRate.load()/1000.);
   const auto recall=captureRegions.recall();const auto* region=captureRegions.current();
   const auto rate=sidHostRate.load();const auto limit=sidPlaybackEndFrames(rate);
   auto saved=recallPosition?sidRecallFrame(double(entry.getProperty("resumeSeconds",-1.)),rate,sidStartMs.load(),limit):-1;
   // Selecting a previously completed row during playback must not skip it.
   if(sidPlaying.load()&&sidAtPlaybackEnd(double(saved),limit))saved=start;
   if(saved>=0){
    const double position=double(saved)/rate;
    if(sidSession->isMix()){captureRegions.selectMixPosition(position);}
    else if(captureRegions.loop&&(!region||position<region->start||position>=region->end||sidComparingOriginal()||sidEntryLocked()))captureRegions.leaveSlice();
    captureRegions.scrubAnchor=position;captureRegions.sliceScrubCursor=captureRegions.loop?position:-1.;
    if(saved>start)sidIntroFrames=0;
    // Keep an explicit End cursor for editing/paste, but Play will restart
    // rather than rendering a zero-length block at the exclusive End.
    if(sidAtPlaybackEnd(double(saved),limit)&&!sidPlaying.load())captureRegions.endCursor=position;
    if(!seekMixExactBoundaryLocked(double(saved))){sidSeekTarget=saved;sidSeekWake.notify_one();}
   }else if(recallPosition&&recall.mode>0&&region&&!sidComparingOriginal()&&!sidEntryLocked()&&region->content!=SidSliceContent::ripple&&region->start>=sidStartMs.load()/1000.&&(sidPlaybackEndMs()<0||region->end<=sidPlaybackEndMs()/1000.)){
    const auto frame=sidSliceRetainedFrame(region->start,region->end,region->start,sidHostRate.load());
    if(frame>=0){captureRegions.scrubAnchor=double(frame)/sidHostRate.load();captureRegions.sliceScrubCursor=captureRegions.loop?captureRegions.scrubAnchor:-1.;
     if(!seekMixExactBoundaryLocked(double(frame)))requestSidSliceSeekLocked(frame);if(!sidPlaying.load()&&!sidTransportEngaged.load()&&!captureRegions.loop)sidPreparingStart=true;
    }
   }else{captureRegions.loop=false;if(start>0){if(sidPlaying.load()||sidTransportEngaged.load()){sidSeekTarget=start;sidSeekWake.notify_one();}else prepareSidStartLocked();}}}
 }
 else {
  sidLocked.store(false);tree.setProperty("selected",-1,nullptr);leaveSidMode();{std::lock_guard<std::mutex> lock(sidMutex);sidSession.reset();sidCapturedSeconds.store(-1.);++sidCheckpointGeneration;captureRegions.clear();sidRegionsDirty.store(false);sidLoadedRow.store(-1);sidActive.store(false);sidPlaying.store(false);sidTransportEngaged.store(false);sidSeekTarget=-1;sidPreparingStart=false;sidDurationMs.store(-1);sidError.store(true);}
  state.state.removeProperty("nativeSidPath",nullptr);state.state.removeProperty("nativeSidSong",nullptr);tree.setProperty("selected",index,nullptr);if(wasPanelOpen)enterSidMode();
 }
 if(err.isEmpty()){sidLoadedRow.store(index);captureSidMix();}
 sidPlaylistRevision.fetch_add(1);return err;
}
std::vector<juce::ValueTree> BiscotProcessor::sidPlaylistRows() const{
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 const auto tree=sidPlaylistTree();std::vector<juce::ValueTree> rows;rows.reserve(tree.getNumChildren());
 for(int i=0;i<tree.getNumChildren();++i)rows.push_back(tree.getChild(i));return rows;
}
juce::String BiscotProcessor::makeSidExportPlan(const std::vector<int>& rows,std::vector<SidExportTrack>& tracks){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);captureSidFx();tracks.clear();const auto tree=sidPlaylistTree();migrateSidSongFx(tree);const int current=currentSidEntry();
 if(!tree.getNumChildren())return "Playlist empty";
 if(rows.empty())return "No songs selected";
 for(int i:rows){if(i<0||i>=tree.getNumChildren())return "Playlist selection changed";auto e=tree.getChild(i);const auto mode=sidRowMode(e,tree);SidExportTrack t;t.positionPrefix=sidExportPositionPrefix(i,tree.getNumChildren());auto file=e.getProperty("file").toString();
  if(!sidValidLink(e))return "Invalid SID link at row "+juce::String(i+1);
  if(sidIsMix(e)){t.sequence=readSidMix(e);if(t.sequence.empty())return "Invalid Mix source";}else if(sidIsClip(e))t.traces=readSidClip(e);
  t.source=sidLibrary().getChildFile(file);
  if(!sidIsClip(e)&&(!t.source.existsAsFile()||t.source.getSize()<4||t.source.getSize()>1024*1024)){
   const auto recovered=recoverSidPlaylistFile(e);
   if(!recovered.existsAsFile())return "Cannot read SID file: "+file+". Not found in this SID library or HVSC.";
   t.source=recovered;e.setProperty("file",recovered.getFileName(),nullptr);
  }
  t.title=e.getProperty("title",file).toString();t.song=unsigned(std::max(1,int(e.getProperty("song",e.getProperty("startSong",1)))));
  t.fade=readSidSongFade(e);t.introMs=std::max<std::int64_t>(0,juce::int64(e.getProperty("introMs",0)));t.pauseMs=std::max<std::int64_t>(0,juce::int64(e.getProperty("pauseAfterMs",e.getProperty("pauseBeforeMs",0))));
  t.startMs=std::max(0,int(e.getProperty("trimStart",0)));t.endMs=sidEntryEnd(e,personalSidLengths,e.getProperty("md5").toString().toStdString(),t.song,mode);
  const bool live=i==current&&sidActive.load()&&sidLoadedRow.load()==i&&sidSong.load()==t.song;
  // Export the stored trim and length, never the temporary Grid or Original audition.
  if(t.endMs<=t.startMs)return "Set a finite End for row "+juce::String(i+1)+", "+t.title+", Subsong "+juce::String(int(t.song));
  for(size_t j=0;j<t.mix.size();++j){const auto& d=sidPlayerParameters[j];float v=d.initial;
   if(sidIsSongSetting(j))v=live?sidWorkingValue(j):float(e.getProperty(juce::Identifier(juce::String("mix_")+d.id),sidEntryMixDefault(e,j)));
   t.mix[j]=std::isfinite(v)?std::clamp(v,d.min,d.max):d.initial;}
  if(live){std::lock_guard<std::mutex> audio(sidMutex);for(const auto& r:captureRegions.regions)t.slices.push_back({r.start,r.end,r.saved,r.lanes,r.content,r.fade});}else t.slices=readSidSliceMarkers(e.getChildWithName("SIDRegions"));
  t.effects=SidPlayerFx::decode(e.getProperty("fxState").toString());
  tracks.push_back(std::move(t));
 }
 return {};
}
juce::String BiscotProcessor::removeSidEntry(int index){return removeSidEntries({index});}
juce::String BiscotProcessor::removeSidEntries(std::vector<int> rows,bool explicitCut){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 auto tree=sidPlaylistTree();const int count=tree.getNumChildren();
 rows.erase(std::remove_if(rows.begin(),rows.end(),[count](int i){return i<0||i>=count;}),rows.end());
 std::sort(rows.begin(),rows.end());rows.erase(std::unique(rows.begin(),rows.end()),rows.end());if(rows.empty())return {};
 // Protect locked entries at the mutation boundary, not just in the UI.
 const auto requested=rows.size();
 if(!explicitCut)rows.erase(std::remove_if(rows.begin(),rows.end(),[&](int i){return bool(tree.getChild(i).getProperty("locked",false));}),rows.end());
 const auto protectedCount=requested-rows.size();
 const auto notice=protectedCount?juce::String(int(protectedCount))+" locked SID(s) protected from deletion":juce::String();
 if(rows.empty())return notice;
 // Keep the SID library files on disk. Never save implicitly.
 storeSidRegions();captureSidMix();const int current=currentSidEntry();
 const auto before=std::lower_bound(rows.begin(),rows.end(),current);
 const int shifted=current-int(before-rows.begin());
 const bool removingCurrent=before!=rows.end()&&*before==current;
 if(removingCurrent)tree.setProperty("selected",-1,nullptr);
 for(auto it=rows.rbegin();it!=rows.rend();++it)tree.removeChild(*it,nullptr);
 if(!tree.getNumChildren()||removingCurrent){
  sidLocked.store(false);
  {std::lock_guard<std::mutex> lock(sidMutex);cancelLiveCaptureLocked();dropPlayerTraceLocked();sidSession.reset();sidCapturedSeconds.store(-1.);++sidCheckpointGeneration;captureRegions.clear();sidRegionsDirty.store(false);sidLoadedRow.store(-1);sidActive.store(false);sidPlaying.store(false);sidTransportEngaged.store(false);sidAdvance.store(false);sidCommand.store(0);sidTriggerOwns=false;sidStopped=true;sidRendered=0;sidSeekTarget=-1;sidPreparingStart=false;sidDurationMs.store(-1);sidStartMs.store(0);sidChipCount.store(1);sidHasOpl.store(false);sidSong.store(1);sidSongs.store(1);sidDelay.clearDelay();}
  state.state.removeProperty("nativeSidPath",nullptr);state.state.removeProperty("nativeSidSong",nullptr);tree.setProperty("selected",-1,nullptr);
  sidPlaylistRevision.fetch_add(1);setSidValue(sidTriggerIndex,0.f);
  if(tree.getNumChildren()){auto error=selectSidEntry(std::clamp(shifted,0,tree.getNumChildren()-1));if(error.isNotEmpty())return error;}
  else restoreSidFx(tree);
  return notice;
 }
 if(current>=0){tree.setProperty("selected",shifted,nullptr);if(sidLoadedRow.load()==current)sidLoadedRow.store(shifted);}
 sidPlaylistRevision.fetch_add(1);return notice;
}
// The shared personal database uses sparse MD5/subsong rows, keeping imported
// and manual values separate. Serialize read-modify-write across instances.
static std::mutex sidPersonalDiskMutex;
void BiscotProcessor::readPersonalSidLengths(){
 auto text=sidRoot().getChildFile("Songlengths_User.tsv").loadFileAsString().toStdString();
 std::istringstream input(text);personalSidLengths=readSidPersonalLengths(input);
}
bool BiscotProcessor::writePersonalSidLengths(){
 return sidRoot().createDirectory().wasOk()&&sidRoot().getChildFile("Songlengths_User.tsv").replaceWithText(juce::String(writeSidPersonalLengths(personalSidLengths)));
}
SidLengthMode BiscotProcessor::sidLengthMode() const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 auto tree=sidPlaylistTree();auto row=tree.getChild(currentSidEntry());return sidIsClip(row)?SidLengthMode::manual:sidRowMode(row,tree);
}
void BiscotProcessor::setSidLengthMode(SidLengthMode mode){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 if(sidEntryLocked()||sidComparingOriginal())return;
 auto entry=sidPlaylistTree().getChild(currentSidEntry());if(!entry.isValid()||sidIsClip(entry)||sidLengthMode()==mode)return;
 entry.setProperty("lengthMode",int(mode),nullptr);
 {std::lock_guard<std::mutex> audio(sidMutex);updateSidDuration();}sidPlaylistRevision.fetch_add(1);
}
int BiscotProcessor::sidManualLength() const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);const auto entry=sidPlaylistTree().getChild(currentSidEntry());
 const int current=int(entry.getProperty("manualLengthMs",-1));if(current>0)return current;
 return effectiveSidLength(personalSidLengths,sidCurrentHash,sidSong.load(),SidLengthMode::manual);
}
juce::String BiscotProcessor::setSidManualLength(int ms){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);if(sidEntryLocked()||sidComparingOriginal())return "SID locked or Original";
 auto entry=sidPlaylistTree().getChild(currentSidEntry());if(!entry.isValid()||sidIsClip(entry)||ms<=0)return "Invalid manual length";
 if(ms<=int(entry.getProperty("trimStart",-1)))return "Manual length must follow Start";
 entry.setProperty("manualLengthMs",ms,nullptr);entry.setProperty("lengthMode",int(SidLengthMode::manual),nullptr);
 {std::lock_guard<std::mutex> audio(sidMutex);updateSidDuration();}sidPlaylistRevision.fetch_add(1);return {};
}
int BiscotProcessor::sidSubsongLength(unsigned song) const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 if(!sidActive.load())return -1;
 auto entry=sidPlaylistTree().getChild(currentSidEntry());
 if(sidIsClip(entry))return sidComparingOriginal()?int(entry.getProperty("capturedMs",0)):sidEntryEnd(entry,personalSidLengths,sidCurrentHash,song,sidLengthMode());
 if(sidComparingOriginal())return effectiveSidLength(personalSidLengths,sidCurrentHash,song,SidLengthMode::database);
 return song==sidSong.load()?sidEntryEnd(entry,personalSidLengths,sidCurrentHash,song,sidLengthMode()):effectiveSidLength(personalSidLengths,sidCurrentHash,song,sidLengthMode());
}
void BiscotProcessor::updateSidDuration(){if(sidActive.load()){auto e=sidPlaylistTree().getChild(currentSidEntry());sidStartMs.store(sidComparingOriginal()?0:std::max(0,int(e.getProperty("trimStart",0))));sidDurationMs.store(sidSubsongLength(sidSong.load()));}}
std::array<int,2> BiscotProcessor::sidTrim() const{
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);if(sidComparingOriginal())return {-1,-1};auto e=sidPlaylistTree().getChild(currentSidEntry());return {int(e.getProperty("trimStart",-1)),int(e.getProperty("trimEnd",-1))};
}
juce::String BiscotProcessor::setSidTrim(int start,int end){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);if(sidEntryLocked())return "SID locked";if(sidComparingOriginal())return "Original. Switch to Compare to edit";
 auto e=sidPlaylistTree().getChild(currentSidEntry());if(!sidActive.load()||!e.isValid())return "No SID selected";
 const int manual=int(e.getProperty("manualLengthMs",-1));
 if(!sidValidTrim(start,end,sidIsClip(e)?int(e.getProperty("capturedMs",0)):(sidLengthMode()==SidLengthMode::manual&&manual>0?manual:effectiveSidLength(personalSidLengths,sidCurrentHash,sidSong.load(),sidLengthMode())))||(sidIsClip(e)&&(start>=int(e.getProperty("capturedMs",0))||end>int(e.getProperty("capturedMs",0)))))return "End must be after Start";
 if(start>=0)e.setProperty("trimStart",start,nullptr);else e.removeProperty("trimStart",nullptr);
 if(end>0)e.setProperty("trimEnd",end,nullptr);else e.removeProperty("trimEnd",nullptr);
 {std::lock_guard<std::mutex> audio(sidMutex);updateSidDuration();const auto target=std::llround(sidStartMs.load()*sidHostRate.load()/1000.);if(!sidPlaying.load()&&!sidTransportEngaged.load()){cancelLiveCaptureLocked();dropPlayerTraceLocked();prepareSidStartLocked();}
  else if(sidRendered<target||sidStopped){captureRegions.endCursor=-1;cancelLiveCaptureLocked();dropPlayerTraceLocked();sidSeekTarget=target>0?target:-1;sidAdvance.store(false);if(sidSeekTarget>=0)sidSeekWake.notify_one();}}
 sidPlaylistRevision.fetch_add(1);return {};
}
bool BiscotProcessor::cacheSidEntryLengths(juce::ValueTree entry,bool refreshExisting,int embeddedHint){
 auto name=entry.getProperty("file").toString();if((!name.endsWithIgnoreCase(".sid")&&!name.endsWithIgnoreCase(".bopl"))||name!=juce::File::createLegalFileName(name))return false;
 if(name.endsWithIgnoreCase(".bopl")){auto hash=entry.getProperty("md5").toString().toStdString();int ms=int(entry.getProperty("adlibMs",-1));if(!validSidHash(hash)||ms<=0)return false;auto& length=personalSidLengths[{hash,1}];if(length.database==ms)return false;length.database=ms;return true;}
 auto hash=entry.getProperty("md5").toString().toStdString();int count=int(entry.getProperty("songs",0));
 if(!validSidHash(hash)||count<=0||count>256||!entry.hasProperty("startSong")||!entry.hasProperty("author")||!entry.hasProperty("released")){
  try {
  auto file=sidLibrary().getChildFile(name);juce::MemoryBlock data;
  if(file.getSize()<4||file.getSize()>1024*1024||!file.loadFileAsData(data))return false;
  SidTune tune(static_cast<const std::uint8_t*>(data.getData()),static_cast<uint_least32_t>(data.getSize()));if(!tune.getStatus()||(tune.getInfo()->sidChips()<1||tune.getInfo()->sidChips()>int(sidMaxChips)))return false;
  char key[SidTune::MD5_LENGTH+1]{};if(!tune.createMD5New(key))return false;hash=key;count=int(tune.getInfo()->songs());if(!validSidHash(hash)||count<=0||count>256)return false;
  entry.setProperty("md5",juce::String(hash),nullptr);entry.setProperty("songs",count,nullptr);entry.setProperty("startSong",int(tune.getInfo()->startSong()),nullptr);sidStoreHeaderFields(entry,*tune.getInfo());
  }catch(...){return false;}
 }
 const int first=bool(entry.getProperty("trackRow",false))?std::clamp(int(entry.getProperty("song",1)),1,count):1;
 const int last=bool(entry.getProperty("trackRow",false))?first:count;
 juce::MemoryBlock embeddedData;bool checkedEmbedded=false;
 bool changed=false;for(int i=first;i<=last;++i){auto key=SidLengthKey{hash,unsigned(i)};auto it=personalSidLengths.find(key);
  if(!refreshExisting&&it!=personalSidLengths.end()&&it->second.database>0)continue;
  auto ms=lookupHvscDuration(hash,unsigned(i));if(ms<=0&&embeddedHint!=-2)ms=embeddedHint;else if(ms<=0){if(!checkedEmbedded){checkedEmbedded=true;auto file=sidLibrary().getChildFile(name);if(file.getSize()>0&&file.getSize()<=1024*1024)file.loadFileAsData(embeddedData);}ms=sidV5EmbeddedLengthMs(static_cast<const std::uint8_t*>(embeddedData.getData()),embeddedData.getSize(),unsigned(i));}if(ms>0){auto& record=personalSidLengths[key];if(record.database!=ms){record.database=ms;changed=true;}}
 }return changed;
}
void BiscotProcessor::expandSidPlaylistRows(juce::ValueTree tree){
 if(!tree.isValid())return;
 const int selected=int(tree.getProperty("selected",-1));int newSelected=selected, original=0;
 for(int row=0;row<tree.getNumChildren();++original){
  auto entry=tree.getChild(row);const int count=int(entry.getProperty("songs",0));
  if(bool(entry.getProperty("trackRow",false))||count<1||count>256){if(original==selected)newSelected=row;++row;continue;}
  int old=int(entry.getProperty("song",0));if(old<1||old>count)old=std::clamp(int(entry.getProperty("startSong",1)),1,count);
  tree.removeChild(row,nullptr);
  for(int song=1;song<=count;++song){auto n=entry.createCopy();if(song!=old){n.removeProperty("resumeSeconds",nullptr);n.removeProperty("rememberPosition",nullptr);n.removeProperty("manualLengthMs",nullptr);for(int k=n.getNumProperties();--k>=0;)if(n.getPropertyName(k).toString().startsWith("cuePosition"))n.removeProperty(n.getPropertyName(k),nullptr);if(auto markers=n.getChildWithName("SIDRegions");markers.isValid())n.removeChild(markers,nullptr);for(int j=n.getNumProperties()-1;j>=0;--j){auto key=n.getPropertyName(j);if(key.toString().startsWith("mix_")||key.toString().startsWith("trim")||key.toString()=="locked"||key.toString()=="mapped"||key.toString()=="root"||key.toString()=="low"||key.toString()=="high")n.removeProperty(key,nullptr);}}
   if(song!=old&&n.hasProperty("fxState")){auto fx=SidPlayerFx::decode(n.getProperty("fxState").toString());for(auto& slot:fx)if(slot.occupied)slot.identity=juce::Uuid().toString();n.setProperty("fxState",SidPlayerFx::encode(fx),nullptr);}
   n.setProperty("song",song,nullptr);n.setProperty("trackRow",true,nullptr);tree.addChild(n,row+song-1,nullptr);}
  if(original==selected)newSelected=row+old-1;row+=count;
 }
 tree.setProperty("selected",newSelected,nullptr);stripLegacySidMapping();
}
void BiscotProcessor::refreshSidLengths(){refreshSidLengths(0,nullptr);}
void BiscotProcessor::refreshSidLengths(int firstAdded,const std::vector<int>* embeddedLengths){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);std::lock_guard<std::mutex> disk(sidPersonalDiskMutex);
 readPersonalSidLengths();bool changed=false;auto tree=sidPlaylistTree();
 const auto version=sidRoot().getChildFile("HVSC/.biscot-hvsc-version").loadFileAsString().trim();
 const bool newVersion=version.isNotEmpty()&&version!=sidHvscLengthVersion;
 if(newVersion){sidLengths.reset();sidLengthsModified=juce::Time();sidMetadataCache.reset();}
 prepareHvscDurationDatabase();
 if(newVersion){
  for(auto& [key,record]:personalSidLengths){const auto ms=lookupHvscDuration(key.first,key.second);if(ms>0&&record.database!=ms){record.database=ms;changed=true;}}
 }
 // Ordinary appends inspect only new rows. Explicit refresh/version changes still visit every existing row.
 const bool fullRefresh=!embeddedLengths||newVersion;
 const int first=fullRefresh?0:std::clamp(firstAdded,0,tree.getNumChildren());
 for(int i=first;i<tree.getNumChildren();++i){const int offset=i-firstAdded;const int hint=embeddedLengths&&offset>=0&&size_t(offset)<embeddedLengths->size()?(*embeddedLengths)[size_t(offset)]:-2;changed=cacheSidEntryLengths(tree.getChild(i),newVersion,hint)||changed;}
 sidHvscLengthVersion=version;
 if(changed&&!writePersonalSidLengths())sidError.store(true);
 if(fullRefresh){
  expandSidPlaylistRows(tree);
  // Migrate old shared settings exactly once. New rows get independent defaults.
  for(int i=0;i<tree.getNumChildren();++i){auto e=tree.getChild(i);if(!e.hasProperty("lengthMode"))e.setProperty("lengthMode",int(sidRowMode(e,tree)),nullptr);if(!e.hasProperty("mix_sidSeekSeconds"))e.setProperty("mix_sidSeekSeconds",tree.getProperty("sidSeekSeconds",sidPlayerParameters[sidSeekSecondsIndex].initial),nullptr);}
 }
 if(tree.isValid()){tree.removeProperty("sidSeekSeconds",nullptr);tree.removeProperty("lengthMode",nullptr);}
 updateSidDuration();sidPlaylistRevision.fetch_add(1);
}
juce::String BiscotProcessor::importSidLengths(const juce::File& file){
 std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);
 if(!file.existsAsFile()||file.getSize()>64*1024*1024||!file.loadFileAsString().contains("[Database]"))return "Invalid Songlengths database";
 auto dir=sidRoot();if(dir.createDirectory().failed())return "Cannot create SIDPlayer folder";
 auto dest=dir.getChildFile("Songlengths.md5");
 if(file!=dest){juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes)||!dest.replaceWithData(bytes.getData(),bytes.getSize()))return "Cannot copy Songlengths database";}
 sidLengths.reset();sidLengthsModified=juce::Time();prepareHvscDurationDatabase();
 if(sidMetadataCache)sidMetadataCache->pathsStamp.size=-2;
 std::lock_guard<std::mutex> disk(sidPersonalDiskMutex);readPersonalSidLengths();auto tree=sidPlaylistTree();bool changed=false;
 for(int i=0;i<tree.getNumChildren();++i)changed=cacheSidEntryLengths(tree.getChild(i),true)||changed;
 if(changed&&!writePersonalSidLengths())return "Cannot save personal song lengths";
 updateSidDuration();sidPlaylistRevision.fetch_add(1);return {};
}
juce::String BiscotProcessor::importSidStil(const juce::File& file){
 if(!file.existsAsFile()||file.getSize()<16||file.getSize()>64*1024*1024)return "Invalid STIL file";
 juce::MemoryBlock bytes;if(!file.loadFileAsData(bytes))return "Cannot read STIL file";
 const std::string_view header(static_cast<const char*>(bytes.getData()),std::min<size_t>(bytes.getSize(),4096));
 if(header.find("SID Tune Information List")==header.npos)return "Invalid STIL file";
 auto dir=sidRoot();if(dir.createDirectory().failed())return "Cannot create SIDPlayer folder";
 auto dest=dir.getChildFile("STIL.txt");
 if(file!=dest&&!dest.replaceWithData(bytes.getData(),bytes.getSize()))return "Cannot copy STIL file";
 if(sidMetadataCache)sidMetadataCache->stilStamp.size=-2;
 return {};
}
int BiscotProcessor::lookupSidDuration(const std::string& hash,unsigned song,int embeddedLength){
 std::lock_guard<std::mutex> disk(sidPersonalDiskMutex);readPersonalSidLengths();
 if(!validSidHash(hash)||song==0||song>256)return -1;
 auto it=personalSidLengths.find({hash,song});if(it==personalSidLengths.end()||it->second.database<=0){prepareHvscDurationDatabase();auto ms=lookupHvscDuration(hash,song);if(ms<=0)ms=embeddedLength;if(ms>0){personalSidLengths[{hash,song}].database=ms;if(!writePersonalSidLengths())sidError.store(true);}}
 return effectiveSidLength(personalSidLengths,hash,song,sidLengthMode());
}
void BiscotProcessor::prepareHvscDurationDatabase(){
 auto file=sidHvscDocument("Songlengths.md5");
 if(!file.existsAsFile()){sidLengths.reset();return;}
 if(!sidLengths||sidLengthsSource!=file||sidLengthsModified!=file.getLastModificationTime()){
  auto db=std::make_unique<SidDatabase>();
 #ifdef _WIN32
  const bool ok=db->open(file.getFullPathName().toWideCharPointer());
 #else
  const bool ok=db->open(file.getFullPathName().toRawUTF8());
 #endif
  sidLengthsSource=file;sidLengthsModified=file.getLastModificationTime();sidLengths=ok?std::move(db):nullptr;
 }
}
int BiscotProcessor::lookupHvscDuration(const std::string& hash,unsigned song){
 const int ms=sidLengths&&!hash.empty()?sidLengths->lengthMs(hash.c_str(),song):-1;
 return ms>0?ms:-1;
}
void BiscotProcessor::leaveSidMode(){
 {std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 storeSidRegions();captureSidMix();
 std::lock_guard<std::mutex> lock(sidMutex);sidMode.store(false);sidGridEditing.store(false);
#if !defined(BISCOT_PORTABLE_PLAYER)
 if(sidTriggerOwns&&sidHostWasPlaying&&dawTransportTarget(integer(param(dawTransportTargetId)))==DawTransportTarget::player){cancelLiveCaptureLocked();state.state.setProperty("nativeSidMode",false,nullptr);return;}
#endif
 const double position=sidCursorSecondsLocked();const bool hadTrace=bool(playerTrace),queuedStop=sidCommand.load()==3;
 const auto exactEnd=captureRegions.endCursor;
 cancelLiveCaptureLocked();dropPlayerTraceLocked();sidPlaying.store(false);sidTransportEngaged.store(false);sidAdvance.store(false);sidCommand.store(0);captureRegions.loop=false;captureRegions.sliceScrubCursor=-1;sidTriggerOwns=false;sidTriggerLast=std::clamp(int(std::lround(sidValue(0)*2.f)),0,2);for(auto& pending:sidNavigationPending)pending.store(0);
 // The synth must be free while the player is closed. Retain the native
 // session in place, or rebuild its cursor if a temporary loop trace owned it.
 if(position>=0.&&sidSession&&sidActive.load()&&!queuedStop){
  const auto rate=sidHostRate.load();const auto target=sidRecallFrame(position,rate,sidStartMs.load(),sidPlaybackEndFrames(rate));
  captureRegions.scrubAnchor=position;captureRegions.endCursor=exactEnd;
  if(hadTrace&&target>=0){if(!seekMixExactBoundaryLocked(double(target))){sidSeekTarget=target;sidSeekWake.notify_one();}}
  sidPreparingStart=sidSeekTarget>=0;
 }else if(!sidPreparingStart)prepareSidStartLocked();
 sidDelay.clearDelay();
 state.state.setProperty("nativeSidMode",false,nullptr);}
 if(getLatencySamples()!=0)setLatencySamples(0);
}
void BiscotProcessor::detachSidPanel(){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);if(!sidMode.load())return;
 {std::lock_guard<std::mutex> lock(sidMutex);if(sidTriggerOwns){sidMode.store(false);sidGridEditing.store(false);cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.loop=false;state.state.setProperty("nativeSidMode",false,nullptr);return;}}
 leaveSidMode();
}
void BiscotProcessor::cancelLiveCaptureLocked(){if(sidSession)sidSession->setTraceRecorder(nullptr);liveCapture.reset();}
SidLoopKey BiscotProcessor::sidLoopKeyLocked() const noexcept {
 if(sidSession&&sidSession->hasOpl())return {};
 if(!sidSession||sidSession->isMix()||!sidActive.load()||!sidMode.load()||!captureRegions.loop||sidComparingOriginal())return {};
 if(const auto* r=captureRegions.current();r&&r->content!=SidSliceContent::ripple)return {sidCheckpointGeneration,sidHostRate.load(),r->start,r->end};
 return {};
}
void BiscotProcessor::dropPlayerTraceLocked(){sidLoopRequestedKey={};if(playerTrace){sidRendered=sidNativePosition;sidStopped=sidNativeNeedsRestart;
 // A temporary source can be reused after a scrub or stop, without rescanning.
 if(sidActiveLoopKey&&sidActiveLoopKey.generation==sidCheckpointGeneration&&sidActiveLoopKey.rate==sidHostRate.load()){
  sidPreparedLoop=std::move(playerTrace);sidPreparedLoopKey=sidActiveLoopKey;
 }else playerTrace.reset();
 sidActiveLoopKey={};playerTraceData.reset();}}
void BiscotProcessor::resetPlayerLoopLocked(double start){
 // Configure the Start mix before restoring the chip state. Switching the
 // filter engine after restoration could otherwise clear the saved state.
 SidMixSnapshot mix{};for(size_t i=0;i<mix.size();++i)mix[i]=sidValue(i);
 if(!sidComparingOriginal())sidApplySlice(captureRegions.regions,start,mix);
 applySidRenderControls(&mix);playerTrace->resetTrace();
}
bool BiscotProcessor::activatePreparedLoopLocked(double nativePosition){
 const auto key=sidLoopKeyLocked();if(!key||!sidPreparedLoop||!(sidPreparedLoopKey==key))return false;
 sidNativePosition=nativePosition;sidNativeNeedsRestart=sidStopped;
 playerTrace=std::move(sidPreparedLoop);sidActiveLoopKey=key;sidPreparedLoopKey={};playerTraceData.reset();
 resetPlayerLoopLocked(key.start);sidStopped=false;sidSeekTarget=-1;sidAdvance.store(false);return true;
}
void BiscotProcessor::applySidRenderControls(const SidMixSnapshot* mix){
 auto apply=[&](auto& device,unsigned chip){
    const auto sidValue=[&](size_t i){const auto k=sidChipParameter(i,chip);return mix?(*mix)[k]:this->sidValue(k);};
    device.setChipGain(sidValue(sidChipVolumeFirst)/100.f);
    device.setChipStereoPosition(unsigned(sidValue(sidStereoPositionIndex)));
    const bool solo=sidValue(3)>0||sidValue(12)>0||sidValue(21)>0||sidValue(30)>0;
    for(unsigned i=0;i<3;++i){const auto j=sidVoiceIndex(i);const double semitones=sidValue(j+4)*12.+sidValue(j+5)+sidValue(j+6)/100.;
     device.setVoice(i,sidValue(j)/100.,sidValue(j+1)>0||(solo&&sidValue(j+2)==0)||sidValue(j+7)<0,sidValue(j+3)/100.,sidPlayerPitchRatio(sidPlayerPitchMemo,chip,i,semitones),unsigned(std::max(0.f,sidValue(j+7))),sidValue(j+8)/100.);const auto k=sidEventPanIndex(i);device.setEventPan(i,sidValue(k),sidValue(k+1),sidValue(k+2),sidValue(k+3));const auto sh=sidShapeIndex(i);device.setVoiceShape(i,sidValue(sh+2)/100.,sidValue(sh)/100.,unsigned(sidValue(sh+1)),sidVoiceWaveReplacements(i,sidValue));device.setNoiseSynthesis(i,sidPlayerNoiseSynthesis(i,sidValue),sidComparingOriginal());device.setWaveVolumes(i,sidPlayerWaveVolumes(i,sidValue));}
    device.setVoice(3,sidPlayerDigiLevel(sidValue(28),unsigned(sidValue(sidFilterEngineIndex))),sidValue(29)>0||(solo&&sidValue(30)==0),sidValue(31)/100.);
    device.setDigiBoost(sidValue(32)>0);device.setNoise(sidValue(sidNoiseCharacterIndex),sidValue(sidNoisePitchFor(0)),sidValue(sidNoisePitchFor(1)),sidValue(sidNoisePitchFor(2)));
    device.setDelaySends(sidValue(sidDelaySendFirst)/100.,sidValue(sidDelaySendFirst+1)/100.,sidValue(sidDelaySendFirst+2)/100.,sidValue(sidDelaySendFirst+3)/100.);
    device.setCutoffDepth(sidValue(sidCutoffDepthIndex)/100.);device.setFilter(sidValue(33)/100.,sidValue(34)/100.,unsigned(sidValue(35)),unsigned(sidValue(36)),unsigned(sidValue(37)),sidValue(38)>0);
    device.setFilterEngine(unsigned(sidValue(sidFilterEngineIndex)));
    device.setFilterGains(sidValue(47)/100.,sidValue(48)/100.,sidValue(49)/100.);
    device.setFilterIO(sidValue(sidFilterInputGainIndex),sidValue(sidFilterOutputGainIndex));
    SidBusRouting routing{};
    for(size_t i=0;i<routing.size();++i)routing[i]=unsigned(std::clamp(integer(sidValue(sidOutputFirst+i)),0,6));
    // Clear old echoes when dry routing changes so a moved source cannot leak into Main.
    if(device.setOutputRouting(routing,mix!=nullptr))sidDelay.clearDelay();
 };
 if(playerTrace){for(unsigned c=0;c<playerTrace->chipCount();++c){playerTrace->selectChip(c);apply(*playerTrace,c);}playerTrace->selectChip(0);}else if(sidSession){
  for(unsigned c=0;c<sidSession->chipCount();++c){sidSession->selectChip(c);apply(*sidSession,c);}sidSession->selectChip(0);
  if(sidSession->hasOpl()){OplControls c{};for(unsigned i=0;i<oplCount;++i)c[i]=mix?(*mix)[sidOplFirst+i]:sidValue(sidOplFirst+i);sidSession->setOplControls(c);sidSession->setOplDelaySend((mix?(*mix)[sidOplDelaySend]:sidValue(sidOplDelaySend))/100.f);}
 }
}
bool BiscotProcessor::seekMixExactBoundaryLocked(double frame) noexcept {
 if(!sidSession||!sidSession->isMix()||frame<0.)return false;
 const double boundary=sidSession->capturedSession()->mixBoundaryBefore(frame+.000001);
 // The exclusive last frame is not a playable boundary.
 if(std::abs(boundary-frame)>1.e-6||boundary>=std::ceil(sidCapturedSeconds.load()*sidHostRate.load()-1.e-9))return false;
 sidRendered=sidSession->seekMixBoundary(boundary);sidSeekTarget=-1;sidStopped=false;sidAdvance.store(false);sidPreparingStart=false;return true;
}
double BiscotProcessor::sidTransportPosition(){std::lock_guard<std::mutex> lock(sidMutex);return sidCursorSecondsLocked();}
juce::String BiscotProcessor::jumpNativeSid(double seconds){
 if(!std::isfinite(seconds)||seconds<0.||seconds>86400.)return "Invalid position";
 const int position=seekNativeSid(int(std::llround(seconds*1000.)),true,true);
 return position<0?juce::String("Open a SID first"):juce::String(double(position)/1000.,3)+" seconds";
}
int BiscotProcessor::seekNativeSid(int deltaMs,bool rememberScrub,bool absolute){
 if(songTransportBlocksSid())return -1;
 std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidActive.load()||!sidSession)return -1;
 const double rate=sidHostRate.load();const auto limit=sidPlaybackEndFrames(rate);
 const int cmd=sidCommand.load();
 const auto current=std::int64_t(std::llround(sidCursorSecondsLocked()*rate));
 const auto maxFrame=limit>=0?std::max<std::int64_t>(0,limit-1):std::int64_t(rate*24*60*60);
 const auto minimum=std::min(maxFrame,std::int64_t(std::llround(sidStartMs.load()*rate/1000.)));
 const auto target=std::clamp<std::int64_t>((absolute?0:current)+(absolute&&sidSession->isMix()?std::int64_t(std::ceil(deltaMs*rate/1000.-1.e-7)):std::llround(deltaMs*rate/1000.)),minimum,absolute&&sidSession->isMix()&&limit>=0?limit:maxFrame);
 if(target==current&&!absolute&&!captureRegions.loop&&!playerTrace&&(captureRegions.editMode<=0||sidSession->isMix()))return -1;
 // A seek made immediately after Stop must not be discarded by the queued Stop.
 if(cmd==3){sidCommand.store(0);sidTransportEngaged.store(false);sidPlaying.store(false);sidStopped=true;sidRendered=0;sidTriggerOwns=false;}
 if(cmd==1&&!songTransportBlocksSid()){sidCommand.store(0);sidTransportEngaged.store(true);sidPlaying.store(true);sidTriggerOwns=false;}
 cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.leaveSlice();sidRegionsRecallDirty.store(true);sidIntroFrames=0; // selection-only: do not rebuild all automation lanes
 if(sidSession->isMix()){captureRegions.selectMixPosition(double(target)/rate);if(limit>=0&&target==limit&&!sidTransportPlaying())captureRegions.endCursor=double(limit)/rate;}
 if(rememberScrub)captureRegions.scrubAnchor=double(target)/rate;
 sidPauseFrames=0;sidTailStarted=false;sidPreparingStart=false;sidAdvance.store(false);sidDelay.clearDelay();if(!seekMixExactBoundaryLocked(double(target))){sidSeekTarget=target;sidSeekWake.notify_one();}
 return int(std::llround(target*1000./rate));
}
void BiscotProcessor::requestSidSliceSeekLocked(std::int64_t target){
 sidIntroFrames=0;
 const auto key=sidLoopKeyLocked();
 if(playerTrace&&(!key||!(sidActiveLoopKey==key)))dropPlayerTraceLocked();
 const bool traceReady=(playerTrace&&sidActiveLoopKey==key)||(sidPreparedLoop&&sidPreparedLoopKey==key);
 sidLoopRequestedKey=key&&traceReady&&!(sidFailedLoopKey==key)?key:SidLoopKey{};sidTraceSeekFresh=true;
 sidPauseFrames=0;sidTailStarted=false;sidPreparingStart=false;sidAdvance.store(false);
 sidSeekTarget=target;sidDelay.clearDelay();sidSeekWake.notify_one();
}
int BiscotProcessor::seekSidSlice(int deltaMs){
 if(songTransportBlocksSid())return -1;
 std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidComparingOriginal()||sidEntryLocked())return -1;
 const double rate=sidHostRate.load();
 const bool exactEnd=captureRegions.endCursor>=0&&!sidTransportPlaying()&&sidCommand.load()!=3;
 double position=sidCursorSecondsLocked();
 // A fractional-frame Start may have rounded down in the existing Start seek.
 if(const auto* active=captureRegions.current();captureRegions.loop&&active&&position<active->start&&active->start-position<=.5/rate+1.e-10)position=active->start;
 // Keep the manual cursor independent of the audible loop. Otherwise a
 // loop wrap between two key presses moves the scrub back to its Start.
 position=captureRegions.scrubPosition(position);
 int i=captureRegions.containing(position);bool entering=i<0||(exactEnd&&deltaMs<0);
 if(i>=0&&captureRegions.regions[size_t(i)].content==SidSliceContent::ripple)entering=true;
 if(entering)i=captureRegions.scrubEntry(position,deltaMs);
 if(i<0)return -1;
 const auto& r=captureRegions.regions[size_t(i)];
 const auto first=std::int64_t(std::ceil(r.start*rate-1.e-7)),last=std::int64_t(std::ceil(r.end*rate-1.e-7))-1;
 if(first>last)return -1;
 const auto current=std::clamp<std::int64_t>(std::llround(position*rate),first,last);
 const auto target=entering?(deltaMs<0?last:first):sidSliceScrubFrame(r.start,r.end,current,deltaMs,rate);
 if(target<0)return -1;
 if(!entering&&target==current&&captureRegions.loop&&captureRegions.selected==i&&captureRegions.sliceScrubCursor>=0)return -1;
 // Explicit scrub wins over a queued Stop just like whole-song seek.
 if(sidCommand.load()==3){sidCommand.store(0);sidTransportEngaged.store(false);sidPlaying.store(false);sidStopped=true;sidRendered=0;sidTriggerOwns=false;}
 cancelLiveCaptureLocked();captureRegions.seek(std::max(r.start,double(target)/rate));captureRegions.loop=true;if(captureRegions.editMode<=0)captureRegions.editMode=1;captureRegions.editPinned=true;
 captureRegions.scrubAnchor=double(target)/rate;captureRegions.sliceScrubCursor=entering&&deltaMs>0&&captureRegions.draft>=0?r.start:double(target)/rate;
 sidRegionsRecallDirty.store(true);
 const auto audition=sidSliceAuditionFrame(first,last,target,deltaMs,rate);
 requestSidSliceSeekLocked(audition);
 return int(std::llround(target*1000./rate));
}
double BiscotProcessor::pauseSidPlayer(){
 std::lock_guard<std::mutex> lock(sidMutex);
 // Freeze synchronously: the next audio callback cannot advance the cursor
 // after the UI has acknowledged Pause. A pending seek remains authoritative.
 sidAdvance.store(false);sidPlaying.store(false);sidTransportEngaged.store(true);sidTriggerOwns=false;sidCommand.store(2);
 const double position=captureRegions.endCursor>=0?captureRegions.endCursor:(sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered)/sidHostRate.load();
 captureRegions.scrubAnchor=position;captureRegions.sliceScrubCursor=captureRegions.loop?position:-1.;return position;
}
bool BiscotProcessor::prepareSidTraceScrubLocked(const SidLoopKey& key,double clock,double tempo){
 SidMixSnapshot base{};for(size_t i=0;i<base.size();++i)if(sidIsMixParameter(i))base[i]=sidValue(i);
 return sidTraceScrubCache->prepare(key,base,clock,tempo);
}
void BiscotProcessor::serviceSidTraceSeekLocked(const SidLoopKey& key){
 if(sidSeekTarget<0)return;
 const auto target=sidSeekTarget.load();
 if(!playerTrace){if(!activatePreparedLoopLocked(sidRendered))return;sidRendered=key.start*key.rate;sidSeekTarget=target;sidLoopRequestedKey=key;}
 const auto rates=sidPlaybackRates(sidValue(sidSpeedIndex),sidValue(sidTempoIndex),sidValue(sidTempoSyncIndex)>0,sidCurrentBpm.load(),sidValue(sidSourceBpmIndex));
 // Restore a nearby complete sequencer state instead of replaying the
 // slice from Start on every backward key press. Varispeed keeps the
 // previous conservative reconstruction path.
 const bool rewind=target<sidRendered-.5||(rates.clock!=1.&&sidRendered!=key.start*key.rate&&sidTraceSeekFresh);
 const bool cached=prepareSidTraceScrubLocked(key,rates.clock,rates.tempo);
 const auto* point=cached?sidTraceScrubCache->closest(double(target),rewind?-1.:sidRendered):nullptr;
 if(point){applySidRenderControls(&point->mix);playerTrace->setPlaybackRate(1.,rates.tempo);playerTrace->restoreScrubPoint(point->state);sidRendered=point->frame;}
 else if(rewind){resetPlayerLoopLocked(key.start);sidRendered=key.start*key.rate;}
 sidTraceSeekFresh=false;
 playerTrace->setPlaybackRate(1.,rates.tempo);
 const auto started=std::chrono::steady_clock::now();
 SidMixSnapshot base{},previous{};for(size_t i=0;i<base.size();++i)base[i]=sidValue(i);
 const bool automated=captureRegions.hasAutomation();bool applied=false;
 while(target-sidRendered>.5){
  int count=int(std::clamp(std::llround(target-sidRendered),1LL,256LL));
  SidMixSnapshot mix=base;
  const double seconds=sidRendered/key.rate;if(automated)sidApplySlice(captureRegions.regions,seconds,mix);
  if(!applied||(automated&&mix!=previous)){applySidRenderControls(&mix);previous=mix;applied=true;}
  if(automated)count=sidSliceBlock(captureRegions.regions,seconds,1./key.rate,count);
  double advanced=0.;if(!playerTrace->render(nullptr,nullptr,count,1.f,{},&advanced)||advanced<=0.){dropPlayerTraceLocked();sidFailedLoopKey=key;return;}
  sidRendered+=advanced;
  if(cached)sidTraceScrubCache->put(sidRendered,mix,*playerTrace);
  if(std::chrono::steady_clock::now()-started>=std::chrono::milliseconds(3))break;
 }
 if(target-sidRendered<=.5){sidSeekTarget=-1;sidLoopRequestedKey={};playerTrace->setPlaybackRate(rates.clock,rates.tempo);}
}
bool BiscotProcessor::stopSidPlayer(){
 bool anchored=false;
 {
  std::lock_guard<std::mutex> lock(sidMutex);
  if(const auto* r=captureRegions.current();captureRegions.loop&&r&&(captureRegions.scrubAnchor<r->start||captureRegions.scrubAnchor>=r->end))captureRegions.scrubAnchor=r->start;
  if(sidSession&&sidActive.load()&&captureRegions.scrubAnchor>=0&&!sidError.load()){
   const auto rate=sidHostRate.load();const auto limit=sidPlaybackEndFrames(rate);
   const auto maximum=limit>=0?std::max<std::int64_t>(0,limit-1):std::int64_t(rate*24*60*60);
   const auto minimum=std::min(maximum,std::int64_t(std::llround(sidStartMs.load()*rate/1000.)));
   auto target=captureRegions.scrubReturnFrame(rate,minimum,maximum);
   const auto* region=captureRegions.current();const bool inLoop=captureRegions.loop&&region&&captureRegions.scrubAnchor>=region->start&&captureRegions.scrubAnchor<region->end;
   if(inLoop)target=std::clamp<std::int64_t>(target,std::int64_t(std::ceil(region->start*rate-1.e-7)),std::int64_t(std::ceil(region->end*rate-1.e-7))-1);
   cancelLiveCaptureLocked();if(!inLoop){dropPlayerTraceLocked();captureRegions.loop=false;}
   const int old=captureRegions.selected;const bool manualSlice=captureRegions.sliceScrubCursor>=0;if(inLoop){captureRegions.seek(std::max(region->start,double(target)/rate));if(manualSlice)captureRegions.sliceScrubCursor=double(target)/rate;}else if(captureRegions.editMode<=0)captureRegions.leaveSlice();if(old!=captureRegions.selected)sidRegionsDirty.store(true);
   sidPauseFrames=0;sidTailStarted=false;sidAdvance.store(false);sidPreparingStart=false;
   sidPlaying.store(false);sidTransportEngaged.store(true);sidTriggerOwns=false;sidCommand.store(2);
   if(inLoop)requestSidSliceSeekLocked(target);else{sidSeekTarget=target;sidDelay.clearDelay();sidSeekWake.notify_one();}anchored=true;
  }
 }
 // A scrub stop is a positioned pause internally. Host Off remains a real stop.
 if(anchored)setSidValue(sidTriggerIndex,.5f);else{setSidValue(sidTriggerIndex,0);stopNativeSid();}
 return anchored;
}
void BiscotProcessor::prepareSidStartLocked(){
 sidIntroFrames=sidRealtimePauseFrames(sidIntroMs,sidHostRate.load());
 captureRegions.scrubAnchor=-1;captureRegions.sliceScrubCursor=-1;captureRegions.endCursor=-1;
 // The same C64 instance is pre-positioned immediately after choosing a row,
 // editing Start or stopping. Play can reuse it without executing it twice.
 sidPauseFrames=0;sidTailStarted=false;sidPreparingStart=false;sidSeekTarget=-1;sidRendered=0;sidStopped=true;
 if(!sidSession||!sidActive.load()||sidStartMs.load()<=0)return;
 sidPreparingStart=true;sidSeekTarget=std::llround(sidStartMs.load()*sidHostRate.load()/1000.);
 if(sidSeekTarget>0)sidSeekWake.notify_one();else{sidPreparingStart=false;sidSeekTarget=-1;}
}
SidSeekKey BiscotProcessor::sidCheckpointKey() const noexcept {return sidCheckpointKey(sidComparingOriginal());}
SidSeekKey BiscotProcessor::sidCheckpointKey(bool original) const noexcept {
 const auto value=[&](size_t i){return sidAuditionValue(i,sidWorkingValue(i),original);};
 SidSeekKey key;key.generation=sidCheckpointGeneration;key.rate=sidHostRate.load();
 key.tempo=sidPlaybackRates(value(sidSpeedIndex),value(sidTempoIndex),value(sidTempoSyncIndex)>0,sidCurrentBpm.load(),value(sidSourceBpmIndex)).tempo;
 for(unsigned c=0;c<sidMaxChips;++c)for(unsigned i=0;i<3;++i){const auto j=sidVoiceIndex(i);key.noisePitch[c*3+i]=value(sidNoisePitchFor(i,c));key.pitch[c*3+i]=std::exp2((value(sidChipParameter(j+4,c))*12.+value(sidChipParameter(j+5,c))+value(sidChipParameter(j+6,c))/100.)/12.);}
 return key;
}
void BiscotProcessor::sidSeekLoop(){
 using Cache=SidSeekCache<SidNativeSession>;
 Cache alternateCheckpoints;SidSeekHistory<SidNativeSession> alternateHistory;double alternateStride=0.;SidSeekKey activeCacheKey{};
 auto selectCache=[&](const SidSeekKey& key){
  if(activeCacheKey==key)return;
  if(activeCacheKey.generation==key.generation&&activeCacheKey.rate==key.rate){std::swap(sidCheckpoints,alternateCheckpoints);std::swap(sidHistory,alternateHistory);std::swap(historyStride,alternateStride);}
  else{alternateCheckpoints.reset({});alternateHistory.reset({},0.);alternateStride=0.;}
  activeCacheKey=key;sidCheckpoints.reset(key);if(!sidHistory.matches(key)){const int duration=sidPlaybackEndMs();historyStride=sidHistoryStride(key.rate,duration>0?duration*key.rate/1000.:240.*key.rate);sidHistory.reset(key,historyStride);}
 };
 Cache::Point building;SidSeekParallel<SidNativeSession> archiveLane;SidSeekKey buildKey{};double buildTarget=0.;bool failed=false,buildingHistory=false;unsigned prefetchCount=0;
 std::vector<std::uint8_t> source;SidTraceSet sourceTraces;unsigned sourceSong=0;std::uint64_t sourceGeneration=0;
 std::unique_ptr<SidLoopPreparation> loopBuild;SidLoopKey loopBuildKey{};SidMixSnapshot loopBuildMix{};double loopBuildBpm=120.;
 // One scanner, one sequential pass. Its immutable states can be restored
 // indefinitely. No executable machine or audio buffer per archive point.
 std::unique_ptr<SidNativeSession> indexMachine;SidSeekKey indexKey{};double indexPosition=0.;
 // Keep two independent reusable timelines for the two audition keys.
 // Switching banks is O(1); no C64 state is reused under a different key.
 SidSnapshotIndex<SidNativeSession> alternateIndex;
 std::unique_ptr<SidNativeSession> alternateIndexMachine;
 SidSeekKey alternateIndexKey{},alternateFailedKey{};double alternateIndexPosition=0.;
 std::vector<std::uint8_t> indexSource,alternateIndexSource;unsigned indexSong=0,alternateIndexSong=0;
 // One additional RAM-only bank for the previously visited native SID. This
 // makes returning to a remembered position cheap without retaining the
 // whole playlist. Match complete file bytes, subsong and exact seek key.
 SidSnapshotIndex<SidNativeSession> parkedIndex;std::unique_ptr<SidNativeSession> parkedMachine;
 SidSeekKey parkedKey{},parkedFailedKey{};double parkedPosition=0.;std::vector<std::uint8_t> parkedSource;unsigned parkedSong=0;
 auto swapIndex=[&]{using std::swap;swap(sidSnapshotIndex,alternateIndex);swap(indexMachine,alternateIndexMachine);swap(indexKey,alternateIndexKey);swap(indexPosition,alternateIndexPosition);swap(sidSnapshotFailedKey,alternateFailedKey);swap(indexSource,alternateIndexSource);swap(indexSong,alternateIndexSong);};
 auto swapParked=[&]{using std::swap;swap(sidSnapshotIndex,parkedIndex);swap(indexMachine,parkedMachine);swap(indexKey,parkedKey);swap(indexPosition,parkedPosition);swap(sidSnapshotFailedKey,parkedFailedKey);swap(indexSource,parkedSource);swap(indexSong,parkedSong);};
 auto selectIndex=[&](const SidSeekKey& key){if(!(indexKey==key)&&alternateIndexKey==key)swapIndex();};
 auto clearActiveIndex=[&]{indexMachine.reset();sidSnapshotIndex.reset({});indexKey={};indexPosition=0.;sidSnapshotFailedKey={};indexSource.clear();indexSong=0;};
 auto clearAlternateIndex=[&]{swapIndex();clearActiveIndex();swapIndex();};
 auto clearIndexes=[&]{clearActiveIndex();clearAlternateIndex();swapParked();clearActiveIndex();swapParked();};
 // This is called only outside sidMutex: eviction may release many pages.
 auto adoptIndexSource=[&](const SidSeekKey& key){
  if(indexKey.generation==key.generation)return;
  if(indexKey.generation==0&&alternateIndexKey.generation!=0)swapIndex();
  if(indexKey.generation==key.generation)return;
  auto compatible=[&](const SidSeekKey& saved,const std::vector<std::uint8_t>& bytes,unsigned song){auto wanted=key;wanted.generation=saved.generation;return saved==wanted&&bytes==source&&song==sourceSong;};
  // Reopening the exact same SID/subsong can reuse either active audition.
  if(alternateIndexMachine&&alternateIndex.matches(alternateIndexKey)&&compatible(alternateIndexKey,alternateIndexSource,alternateIndexSong))swapIndex();
  if(indexMachine&&sidSnapshotIndex.matches(indexKey)&&compatible(indexKey,indexSource,indexSong)){indexKey=key;sidSnapshotIndex.rebindGeneration(key.generation);sidSnapshotFailedKey={};clearAlternateIndex();return;}
  const bool reuse=parkedMachine&&parkedIndex.matches(parkedKey)&&compatible(parkedKey,parkedSource,parkedSong);
  if(reuse){swapParked();indexKey=key;sidSnapshotIndex.rebindGeneration(key.generation);sidSnapshotFailedKey={};}
  else if(indexMachine&&sidSnapshotIndex.matches(indexKey)&&sidSnapshotIndex.size()>0){swapParked();clearActiveIndex();}
  else clearActiveIndex();
  clearAlternateIndex();
 };
 auto advanceIndex=[&](const SidSeekKey& key,double maximum,double goal,bool urgent,bool playing){
  adoptIndexSource(key);selectIndex(key);
  if(!(indexKey==key)&&indexKey.generation==key.generation&&indexKey.rate==key.rate)swapIndex();
  if(key==sidSnapshotFailedKey||key.rate<=0.||source.empty())return false;
  try{
   if(!(indexKey==key)||!indexMachine||!sidSnapshotIndex.matches(key)){
    indexMachine.reset();sidSnapshotIndex.reset(key,maximum);indexKey=key;indexPosition=0.;indexSource=source;indexSong=sourceSong;
    indexMachine=std::make_unique<SidNativeSession>(source,key.rate,sourceSong);
    for(unsigned c=0;c<indexMachine->chipCount();++c){indexMachine->selectChip(c);indexMachine->setNoise(1.,key.noisePitch[c*3],key.noisePitch[c*3+1],key.noisePitch[c*3+2]);for(unsigned i=0;i<3;++i)indexMachine->setVoice(i,1.,false,0.,key.pitch[c*3+i]);}indexMachine->selectChip(0);indexMachine->setPlaybackRate(1.,key.tempo);
    SidNativeSession::SeekState state;if(!indexMachine->saveSeekState(state)||!sidSnapshotIndex.put(0.,std::move(state)))throw std::runtime_error("C64 index initialization");
   }
   const auto started=std::chrono::steady_clock::now();const auto requested=sidSeekTarget.load();
   // Urgent requests get a continuous scan without artificial sleep. The
   // mutex is NOT held, so repeated keys and FX tails remain responsive.
   do{
    const double next=std::min(goal,sidSnapshotIndex.lastFrame()+sidSnapshotIndex.stride());
    if(indexPosition>=goal||next<=sidSnapshotIndex.lastFrame())break;
    double advanced=0.;if(!indexMachine->scanSilent(next-indexPosition,advanced)||advanced<0.)throw std::runtime_error("C64 index scan");indexPosition+=advanced;
    if(indexPosition>=next){SidNativeSession::SeekState state;if(!indexMachine->saveSeekState(state)||!sidSnapshotIndex.put(indexPosition,std::move(state)))throw std::runtime_error("C64 index snapshot");}
   }while(indexPosition<goal&&!sidSeekExit.load()&&sidSeekTarget.load()==requested&&std::chrono::steady_clock::now()-started<std::chrono::milliseconds(urgent?12:playing?6:25));
   return true;
  }catch(...){indexMachine.reset();sidSnapshotIndex.reset({});sidSnapshotFailedKey=key;return false;}
 };

 // During speculative prefetch, sleeping, cache eviction and C64 destruction
 // must never hold the audio/session mutex. Only this worker owns the cache.
 std::mutex sleepMutex;
 auto wait=[&](int ms){std::unique_lock<std::mutex> lock(sleepMutex);sidSeekWake.wait_for(lock,std::chrono::milliseconds(ms),[this]{return sidSeekExit.load()||sidSeekTarget.load()>=0;});};
 while(!sidSeekExit.load()){
  Cache::Point archived;
  if(archiveLane.collect(buildKey,archived)&&archived.session&&sidHistory.matches(buildKey))sidHistory.put(std::move(archived));
  bool loopSeek=false,urgentIndex=false;SidSeekKey urgentKey{};double urgentMax=0.,urgentGoal=0.;
  if(sidSeekTarget.load()>=0){
   {std::lock_guard<std::mutex> lock(sidMutex);
    if(sidSeekExit.load())return;
    if(sidSeekTarget>=0&&!sidMixSwitching.load()){
     const auto wanted=sidLoopKeyLocked();
     loopSeek=wanted&&sidLoopRequestedKey==wanted&&!(sidFailedLoopKey==wanted)&&sidCommand.load()!=3;
     const bool traceReady=loopSeek&&((playerTrace&&sidActiveLoopKey==wanted)||(sidPreparedLoop&&sidPreparedLoopKey==wanted));
     if(traceReady){serviceSidTraceSeekLocked(wanted);loopSeek=false;}
     if(!loopSeek&&sidSeekTarget>=0&&!traceReady){
      sidLoopRequestedKey={};const auto key=sidCheckpointKey();selectIndex(key);archiveLane.cancelIfDifferent(key);selectCache(key);sidHistory.reset(key,historyStride);
      if(building.session&&buildKey==key&&building.frame>0.&&building.frame<=sidSeekTarget-key.rate*sidSeekWarmupSeconds&&sidCheckpoints.canPut(building.frame,double(sidSeekTarget.load()))){
       sidCheckpoints.put(std::move(building),double(sidSeekTarget.load()));building={};
      }
      // When a distant destination is not indexed yet, build its path
      // once, outside sidMutex, instead of scanning the same history again.
      if(sidSession&&sidActive.load()&&!sidMixSwitching.load()&&!sidSession->isCaptured()&&key.rate>0.&&sidCommand.load()!=3&&key!=sidSnapshotFailedKey){
       const double goal=std::max(0.,double(sidSeekTarget.load())-key.rate*sidSeekWarmupSeconds);
       const double indexed=sidSnapshotIndex.matches(key)?sidSnapshotIndex.lastFrame():-1.;
       const double live=sidStopped||sidRendered>goal?0.:sidRendered;
       // If the live machine is already closer, retain the direct forward path.
       if(goal>indexed+key.rate*.25&&goal>key.rate*.25&&live<=std::max(0.,indexed)+key.rate*.25){
        urgentIndex=true;urgentKey=key;urgentGoal=goal;const int duration=sidPlaybackEndMs();urgentMax=duration>0?duration*key.rate/1000.:std::max(240.*key.rate,goal+30.*key.rate);
        if(sourceGeneration!=key.generation||source.empty()){source=sidSession->sourceBytes();sourceTraces.clear();sourceSong=sidSession->song();sourceGeneration=key.generation;}
       }
      }
      if(!urgentIndex)serviceSidSeek();
     }
    }
   }
   if(urgentIndex){archiveLane.cancel();if(!advanceIndex(urgentKey,urgentMax,urgentGoal,true,sidPlaying.load()))sidSnapshotFailedKey=urgentKey;continue;}
   if(!loopSeek){if(sidSeekTarget>=0){if(sidMixSwitching.load())std::this_thread::sleep_for(std::chrono::milliseconds(1));else std::this_thread::yield();}continue;}
  }
  SidSeekKey key{},otherKey{};double centre=0.,maximum=0.;double step=5.;bool eligible=false,playing=false,closed=false,locked=false;SidLoopKey loopKey{};SidMixSnapshot loopMix{};SidTraceSet cachedTraces;double loopBpm=120.;
 std::uint64_t currentGeneration=0;
  {std::unique_lock<std::mutex> lock(sidMutex,std::try_to_lock);
   if(lock.owns_lock()){
    locked=true;closed=!sidSession||!sidActive.load();currentGeneration=sidCheckpointGeneration;
    if(sidPreparedLoop&&(closed||sidPreparedLoopKey.generation!=currentGeneration||sidPreparedLoopKey.rate!=sidHostRate.load())){sidPreparedLoop.reset();sidPreparedLoopKey={};}
    eligible=!closed&&!sidMixSwitching.load()&&!sidSession->isMix()&&(sidMode.load()||sidPlaying.load())&&(loopSeek||!isNonRealtime());
    if(eligible){key=sidCheckpointKey();otherKey=sidCheckpointKey(!sidComparingOriginal());centre=sidRendered;step=sidUserSeekMs.load()/1000.;playing=sidPlaying.load();const int duration=sidPlaybackEndMs();maximum=duration>0?duration*key.rate/1000.:std::max(240.*key.rate,centre+30.*key.rate);
     // Copy source only on a key change, not for each new checkpoint.
     if(sourceGeneration!=key.generation||(source.empty()&&sourceTraces.empty())){source=sidSession->sourceBytes();sourceTraces=sidSession->sourceTraces();sourceSong=sidSession->song();sourceGeneration=key.generation;}
     const auto wanted=sidLoopKeyLocked();
     if(wanted&&!playerTrace&&!(sidPreparedLoop&&sidPreparedLoopKey==wanted)&&!(sidFailedLoopKey==wanted)){
      loopKey=wanted;loopBpm=sidCurrentBpm.load();
      if(!loopBuild||!(loopBuildKey==wanted)){for(size_t i=0;i<loopMix.size();++i)loopMix[i]=sidValue(i);if(const auto* r=captureRegions.current()){
        if(!sourceTraces.empty()&&r->start==0.&&std::abs(r->end-sidCapturedSeconds.load())<.001)cachedTraces=sourceTraces;
        else if(r->previewGeneration==wanted.generation&&r->previewRate==wanted.rate)cachedTraces=r->previewTraces;
        else if(r->trace&&sidSession->chipCount()==1&&std::abs(double(r->trace->cycles)/r->trace->initial.clock-(r->end-r->start))<1.e-5)cachedTraces={r->trace};
        if(cachedTraces.empty()&&!sidSession->isCaptured())cachedTraces=sidPreparedSliceBank.find(sidCurrentTraceHash,sourceSong,wanted.rate,r->start,r->end,loopMix,loopBpm);
       }}
     }
    }
   } // Audio owns the session on failure; retry without disturbing it.
  }
  if(closed)clearIndexes();
  if(closed||(!eligible&&currentGeneration!=0&&buildKey.generation!=currentGeneration)){archiveLane.cancel();building={};sidCheckpoints.reset({});sidHistory.reset({},0.);alternateCheckpoints.reset({});alternateHistory.reset({},0.);activeCacheKey={};alternateStride=0.;buildKey={};source.clear();sourceTraces.clear();sourceGeneration=0;failed=false;historyStride=0.;}
  if(!eligible){if(currentGeneration!=0)archiveLane.cancel();if(locked){loopBuild.reset();loopBuildKey={};}if(loopSeek)std::this_thread::sleep_for(std::chrono::milliseconds(1));else wait(2);continue;}
  if(sourceTraces.empty())adoptIndexSource(key);
  selectIndex(key);
  if(loopKey){
   try{
    selectCache(key);
    if(!(buildKey==key)){archiveLane.cancelIfDifferent(key);building={};buildKey=key;failed=false;prefetchCount=0;if(!sidHistory.matches(key)||historyStride<=0.)historyStride=sidHistoryStride(key.rate,maximum);}
    sidHistory.reset(key,historyStride);
    bool complete=!cachedTraces.empty();
    if(!complete){
     if(!loopBuild||!(loopBuildKey==loopKey)){
      // Reuse an earlier executable C64 state rather than scanning the entire
      // song. Prefer an in-progress speculative state, then nearest cache.
      const double before=std::max(0.,(loopKey.start-.08)*key.rate);Cache::Point seed;
      if(building.session&&buildKey==key&&building.frame<=before&&building.frame>=sidCheckpoints.closestFrame(before)&&building.frame>=sidHistory.closestFrame(before)){seed=std::move(building);building={};}
      else seed=sidHistory.closestFrame(before)>sidCheckpoints.closestFrame(before)?sidHistory.take(before):sidCheckpoints.take(before);
      if(sourceTraces.empty()&&sidSnapshotIndex.matches(key)&&sidSnapshotIndex.closestFrame(before,seed.session?seed.frame:-1.)>(seed.session?seed.frame:-1.)){
       auto candidate=std::make_unique<SidNativeSession>(source,key.rate,sourceSong);double frame=0.;
       if(sidSnapshotIndex.restore(*candidate,before,seed.session?seed.frame:-1.,frame))seed={frame,std::move(candidate)};
      }
      if(sourceTraces.empty())loopBuild=std::make_unique<SidLoopPreparation>(source,sourceSong,loopKey,loopMix,loopBpm,std::move(seed.session),seed.frame);else loopBuild=std::make_unique<SidLoopPreparation>(sourceTraces,sourceSong,loopKey,loopMix,loopBpm);loopBuildKey=loopKey;loopBuildMix=loopMix;loopBuildBpm=loopBpm;
     }
     const auto started=std::chrono::steady_clock::now();const auto requestedTarget=sidSeekTarget.load();
     do{complete=loopBuild->step();}while(!complete&&sidSeekTarget.load()==requestedTarget&&!sidSeekExit.load()&&std::chrono::steady_clock::now()-started<std::chrono::milliseconds(loopSeek?10:playing?5:12));
    }
    if(complete){const bool newlyCaptured=cachedTraces.empty();auto traces=newlyCaptured?loopBuild->finish():std::move(cachedTraces);auto prepared=std::make_unique<MultiSidTraceSession>(traces,loopKey.rate,sourceSong);loopBuild.reset();loopBuildKey={};
     std::lock_guard<std::mutex> lock(sidMutex);
     if(sidLoopKeyLocked()==loopKey&&!playerTrace){
      if(newlyCaptured&&!sidSession->isCaptured())sidPreparedSliceBank.put(sidCurrentTraceHash,sourceSong,loopKey.rate,loopKey.start,loopKey.end,loopBuildMix,traces,loopBuildBpm);
      // Keep reusable sources in the slices, bounded to 32 MiB for the song.
      const auto bytes=[](const SidTraceSet& set){size_t n=0;for(const auto& t:set)if(t)n+=700+t->events.capacity()*sizeof(SidTraceEvent);return n;};
      auto* region=captureRegions.current();const size_t own=bytes(traces);size_t total=own;
      for(auto& r:captureRegions.regions)if(&r!=region)total+=bytes(r.previewTraces);
      for(auto& r:captureRegions.regions)if(total>SidTrace::maxBytes&& &r!=region){total-=bytes(r.previewTraces);r.previewTraces.clear();r.previewGeneration=0;r.previewRate=0.;}
      if(region&&own<=SidTrace::maxBytes){region->previewTraces=std::move(traces);region->previewGeneration=loopKey.generation;region->previewRate=loopKey.rate;}
      sidPreparedLoop=std::move(prepared);sidPreparedLoopKey=loopKey;
      // The next worker iteration services the latest requested source frame, not only Start.
     }
    }
   }catch(...){loopBuild.reset();loopBuildKey={};std::lock_guard<std::mutex> lock(sidMutex);if(sidLoopKeyLocked()==loopKey){sidFailedLoopKey=loopKey;sidLoopRequestedKey={};}}
   if(loopSeek)std::this_thread::sleep_for(std::chrono::milliseconds(1));else wait(playing?2:1);continue;
  }
  if(loopSeek){std::this_thread::sleep_for(std::chrono::milliseconds(1));continue;}
  loopBuild.reset();loopBuildKey={};
  if(!sourceTraces.empty()){archiveLane.cancel();building={};if(indexMachine&&sidSnapshotIndex.size()>0){swapParked();clearActiveIndex();}clearAlternateIndex();wait(4);continue;}
  if(key!=sidSnapshotFailedKey){
   archiveLane.cancel();building={};
   // First cover the active cursor. Then cover the other audition near that
   // cursor before finishing both whole-song indexes. The original and
   // modified keys may be identical; in that case one bank is sufficient.
   const double warmupTargetFrame=std::min(maximum,std::max(2.*key.rate,centre+2.*key.rate));
   const bool activeNear=sidSnapshotIndex.matches(key)&&sidSnapshotIndex.lastFrame()>=warmupTargetFrame;
   const double otherCovered=alternateIndex.matches(otherKey)?alternateIndex.lastFrame():-1.;
   const bool canWarmOther=!(otherKey==key)&&otherKey!=alternateFailedKey;
   if(activeNear&&canWarmOther&&otherCovered<warmupTargetFrame&&sidSeekTarget.load()<0){
    advanceIndex(otherKey,maximum,warmupTargetFrame,false,playing);selectIndex(key);wait(playing?2:1);continue;
   }
   if(advanceIndex(key,maximum,maximum,false,playing)){
    if(indexPosition>=maximum&&canWarmOther&&otherCovered<maximum&&sidSeekTarget.load()<0){advanceIndex(otherKey,maximum,maximum,false,playing);selectIndex(key);}
    wait(indexPosition>=maximum?8:playing?2:1);continue;
   }
  }
  selectCache(key);
  if(!(buildKey==key)){archiveLane.cancelIfDifferent(key);building={};buildKey=key;failed=false;prefetchCount=0;if(!sidHistory.matches(key)||historyStride<=0.)historyStride=sidHistoryStride(key.rate,maximum);}
  sidHistory.reset(key,historyStride);
  if(failed||key.rate<=0.){wait(4);continue;}
  // An independent archive scanner fills the long-range rewind bank while
  // the primary worker concentrates on immediate Left/Right destinations.
  if(!archiveLane.busy()&&!(building.session&&buildingHistory)){
   const double anchor=sidHistory.candidate(centre,maximum);
   if(anchor>0.)archiveLane.start(key,anchor,source,sourceSong,sidPlaying,sidSeekTarget,sidSeekExit);
  }
  if(building.session&&!buildingHistory&&std::abs(buildTarget-centre)>std::max(45.,double(step)*5.+10.)*key.rate)building={};
  const double requested=std::max(0.,centre-step*key.rate);
  if(!building.session){
   double candidate=-1.;buildingHistory=false;
   const auto usable=[&](double pos,bool immediateReverse){
    if(pos<=0||pos>=maximum||!sidCheckpoints.canPut(pos,requested))return false;
    // While playing, accept an earlier anchor within 450 ms instead of
    // repeatedly rebuilding the same 125 ms bucket as the playhead moves.
    // A point AFTER the requested cut can never cover that cut.
    const double lower=pos-(playing?.25:.09)*key.rate;
    if(!immediateReverse&&archiveLane.busy()&&archiveLane.target()>=lower&&archiveLane.target()<=pos)return false;
    return sidCheckpoints.closestFrame(pos,lower)<=lower&&sidHistory.closestFrame(pos,lower)<=lower;
   };
   // On small systems or when another instance owns the extra lane,
   // retain the original one-worker history fallback.
   if(!archiveLane.busy()&&prefetchCount%4==3){candidate=sidHistory.candidate(centre,maximum);buildingHistory=candidate>0.;}
   if(candidate<=0.){const auto pos=sidPrefetchCandidate(centre,key.rate,step,0);if(usable(pos,true))candidate=pos;}
   if(candidate<=0.)for(int i=1;i<=4;++i){const auto pos=sidCheckpointCandidate(std::max(0.,centre-i*.2*key.rate),key.rate,step,0);if(usable(pos,true)){candidate=pos;break;}}
   if(candidate<=0.)for(int i=0;i<int(Cache::capacity);++i){const auto pos=sidPrefetchCandidate(centre,key.rate,step,i);if(usable(pos,i==0)){candidate=pos;break;}}
   if(candidate<=0.&&!archiveLane.busy()){candidate=sidHistory.candidate(centre,maximum);buildingHistory=candidate>0.;}
   if(candidate<=0.){wait(4);continue;}
   buildTarget=candidate;building=sidCheckpoints.recycleRedundant(buildTarget,requested,key.rate*.125);if(!building.session)building=sidCheckpoints.recycle(buildTarget,requested);

  }
  try{
   if(!building.session){building.session=std::make_unique<SidNativeSession>(source,buildKey.rate,sourceSong);building.frame=0.;
    for(unsigned c=0;c<building.session->chipCount();++c){building.session->selectChip(c);building.session->setNoise(1.,buildKey.noisePitch[c*3],buildKey.noisePitch[c*3+1],buildKey.noisePitch[c*3+2]);for(unsigned i=0;i<3;++i)building.session->setVoice(i,1.,false,0.,buildKey.pitch[c*3+i]);}building.session->selectChip(0);}
   building.session->setPlaybackRate(1.,buildKey.tempo);
   building.frame+=building.session->discardPendingAudio();
   const auto started=std::chrono::steady_clock::now();
   do{double advanced=0.;if(!building.session->scanSilent(buildTarget-building.frame,advanced)){failed=true;building={};break;}building.frame+=advanced;}
   while(building.frame<buildTarget&&sidSeekTarget.load()<0&&!sidSeekExit.load()&&std::chrono::steady_clock::now()-started<std::chrono::milliseconds(playing?6:25));
   if(building.session&&building.frame>=buildTarget){if(buildingHistory)sidHistory.put(std::move(building));else sidCheckpoints.put(std::move(building),requested);building={};++prefetchCount;}
  }catch(...){building={};failed=true;}
  // Prioritise continuous sound over speculative seek work while playing.
  wait(playing?3:1);
 }
}
void BiscotProcessor::serviceSidSeek(){
 // Called only by the seek worker with sidMutex held.
 if(sidSeekTarget<0)return;
 if(!sidSession||!sidActive.load()){sidSeekTarget=-1;sidPreparingStart=false;return;}
 cancelLiveCaptureLocked();dropPlayerTraceLocked();
 if(sidCommand.load()==3&&!sidPreparingStart){sidSeekTarget=-1;return;}
 const auto fail=[&]{captureRegions.endCursor=-1;sidPauseFrames=0;sidTailStarted=false;sidPreparingStart=false;sidSeekTarget=-1;sidRendered=0;sidStopped=true;sidError.store(true);sidPlaying.store(false);sidTransportEngaged.store(false);sidTriggerOwns=false;};
 if(sidSession->isCaptured()){
  const auto rate=sidHostRate.load();const auto started=juce::Time::getMillisecondCounter();
  const auto rates=sidPlaybackRates(sidValue(sidSpeedIndex),sidValue(sidTempoIndex),sidValue(sidTempoSyncIndex)>0,sidCurrentBpm.load(),sidValue(sidSourceBpmIndex));
  const SidLoopKey key{sidCheckpointGeneration,rate,0.,sidCapturedSeconds.load()};const bool cached=prepareSidTraceScrubLocked(key,rates.clock,rates.tempo);
  const bool rewind=sidStopped||sidSeekTarget<sidRendered;
  const auto* point=cached?sidTraceScrubCache->closest(double(sidSeekTarget.load()),rewind?-1.:sidRendered):nullptr;
  const double mixBoundary=sidSession->isMix()?sidSession->capturedSession()->mixBoundaryBefore(double(sidSeekTarget.load())):-1.;
  if(sidSession->isMix()&&(rewind||mixBoundary>sidRendered)&&(!point||mixBoundary>=point->frame)){sidRendered=sidSession->seekMixBoundary(double(sidSeekTarget.load()));sidStopped=false;}
  else if(point){applySidRenderControls(&point->mix);sidSession->setPlaybackRate(1.,rates.tempo);sidSession->restoreCapturedPoint(point->state);sidRendered=point->frame;sidStopped=false;}
  else if(rewind){if(!sidSession->restart()){fail();return;}sidRendered=0;sidStopped=false;}
  SidMixSnapshot base{},previous{};for(size_t j=0;j<base.size();++j)base[j]=sidValue(j);bool applied=false;
  for(int i=0;i<128&&sidRendered<sidSeekTarget;++i){auto mix=base;const double seconds=sidRendered/rate;int n=int(std::clamp(std::floor(sidSeekTarget-sidRendered),1.,256.));if(!sidComparingOriginal()){sidApplySlice(captureRegions.regions,seconds,mix);n=sidSliceBlock(captureRegions.regions,seconds,1./rate,n);}if(!applied||mix!=previous){applySidRenderControls(&mix);previous=mix;applied=true;}sidSession->setPlaybackRate(1.,rates.tempo);double advanced=0.;if(!sidSession->render(nullptr,nullptr,n,1.f,{},&advanced)||advanced<=0.){fail();return;}sidRendered+=advanced;if(cached)sidTraceScrubCache->put(sidRendered,mix,*sidSession->capturedSession());if(juce::Time::getMillisecondCounter()-started>=3u)break;}
  if(sidRendered>=sidSeekTarget){sidSeekTarget=-1;sidSession->setPlaybackRate(rates.clock,rates.tempo);}return;
 }
 const auto checkpointKey=sidCheckpointKey();sidCheckpoints.reset(checkpointKey);sidHistory.reset(checkpointKey,historyStride);
 // Restore the closest complete machine before the target, with room for
 // normal DSP warm-up. Never consume a checkpoint ahead of the target.
 const bool rewind=sidStopped||sidSeekTarget<sidRendered;
 const double limit=sidSeekTarget-checkpointKey.rate*sidSeekWarmupSeconds,after=rewind?-1.:sidRendered;
 const double legacyFrame=std::max(sidHistory.closestFrame(limit,after),sidCheckpoints.closestFrame(limit,after));
 bool restoredIndex=false,failedIndex=false;
 if(sidSnapshotIndex.matches(checkpointKey)&&sidSnapshotIndex.closestFrame(limit,after)>=legacyFrame&&sidSnapshotIndex.closestFrame(limit,after)>after){
  try{restoredIndex=sidSnapshotIndex.restore(*sidSession,limit,after,sidRendered);}catch(...){restoredIndex=false;}
  if(restoredIndex)sidStopped=false;else{sidSnapshotFailedKey=checkpointKey;sidSnapshotIndex.reset({});failedIndex=true;}
 }
 auto checkpoint=restoredIndex?SidSeekCache<SidNativeSession>::Point{}:sidHistory.closestFrame(limit,after)>sidCheckpoints.closestFrame(limit,after)?sidHistory.take(limit,after):sidCheckpoints.take(limit,after);
 if(restoredIndex){}else if(checkpoint.session){
  if(!sidStopped&&!failedIndex){const auto oldPosition=sidRendered+sidSession->discardPendingAudio();if(sidCheckpoints.canPut(oldPosition,double(sidSeekTarget.load())))sidCheckpoints.put({oldPosition,std::move(sidSession)},double(sidSeekTarget.load()));else sidHistory.put({oldPosition,std::move(sidSession)});}
  sidSession=std::move(checkpoint.session);sidRendered=checkpoint.frame;sidStopped=false;
 }else if(rewind||failedIndex){if(!sidSession->restart()){fail();return;}sidRendered=0;sidStopped=false;}
 applySidRenderControls();
 const auto started=juce::Time::getMillisecondCounter();
 // No artificial speed limit: execute the C64 without audio, then warm the
 // normal filter/output path for the final 40 ms of the source timeline.
 const auto rate=sidHostRate.load();
 const auto rates=sidPlaybackRates(sidValue(sidSpeedIndex),sidValue(sidTempoIndex),sidValue(sidTempoSyncIndex)>0,sidCurrentBpm.load(),sidValue(sidSourceBpmIndex));
 sidSession->setPlaybackRate(1.,rates.tempo);
 const bool automated=!sidComparingOriginal()&&captureRegions.hasAutomation();
 SidMixSnapshot base{},previous{};if(automated)for(size_t i=0;i<base.size();++i)base[i]=sidValue(i);bool applied=false;
 for(int chunks=0;chunks<128&&sidRendered<sidSeekTarget;++chunks){
  double left=sidSeekTarget-sidRendered;double advanced=0.;
  if(left>rate*sidSeekWarmupSeconds){
   sidRendered+=sidSession->discardPendingAudio();left=sidSeekTarget-sidRendered;
   if(left>rate*sidSeekWarmupSeconds&&!sidSession->scanSilent(left-rate*sidSeekWarmupSeconds,advanced)){fail();return;}
  }else{
   int count=int(std::clamp(std::floor(left),1.,256.));
   if(automated){auto mix=base;const double seconds=sidRendered/rate;sidApplySlice(captureRegions.regions,seconds,mix);if(!applied||mix!=previous){applySidRenderControls(&mix);previous=mix;applied=true;}count=sidSliceBlock(captureRegions.regions,seconds,1./rate,count);}
   if(!sidSession->render(nullptr,nullptr,count,1.f,{},&advanced)){fail();return;}
  }
  sidRendered+=advanced;
  if(juce::Time::getMillisecondCounter()-started>=3u)break;
 }
 if(sidRendered>=sidSeekTarget){sidSeekTarget=-1;
  const auto rates=sidPlaybackRates(sidValue(sidSpeedIndex),sidValue(sidTempoIndex),sidValue(sidTempoSyncIndex)>0,sidCurrentBpm.load(),sidValue(sidSourceBpmIndex));
  sidSession->setPlaybackRate(rates.clock,rates.tempo);
 }
}
#if !defined(BISCOT_PORTABLE_PLAYER)
void BiscotProcessor::serviceDawNativeTransport(){
 const bool project=bool(state.state.getProperty("c64TrackerProjectOpen",state.state.getProperty("c64TrackerLastMode",false)));
 dawNativeProject.store(project,std::memory_order_release);
 if(project&&dawTransportTarget(integer(param(dawTransportTargetId)))==DawTransportTarget::tracker&&!nativeTrackerSongWarmWanted)
  requestNativeTrackerSongWarm(false);
 const auto epoch=dawNativeEpoch.load(std::memory_order_acquire);
 if(epoch==dawNativeHandledEpoch.load(std::memory_order_acquire))return;
 const bool wanted=dawNativeWanted.load(std::memory_order_acquire);
 if(!wanted){if(dawNativeIssued.load())haltNativeTrackerPlayback();dawNativeIssued.store(false,std::memory_order_release);dawNativeHandledEpoch.store(epoch,std::memory_order_release);return;}
 dawNativeIssued.store(false,std::memory_order_release);
 // Stop previous player ownership on the message thread, retaining its
 // source/playlist and explicit SID Transport parameter for future host Play.
 {
  std::lock_guard<std::mutex> lock(sidMutex);
  sidPlaying.store(false);sidTransportEngaged.store(false);sidAdvance.store(false);sidCommand.store(0);
  sidTriggerOwns=false;sidHostWasPlaying=false;sidPauseFrames=0;sidTailStarted=false;sidDelay.clearDelay();
  if(sidSession&&!sidPreparingStart)prepareSidStartLocked();
 }
 haltNativeTrackerPlayback();
 // Schedule the complete F3 arrangement from the beginning, even with no
 // editor. The existing worker owns all expensive compile/seek work.
 const auto error=seekNativeTrackerSong(0.,true,true,0);
 if(error.isNotEmpty())nativeTrackerSeekFailed.store(true,std::memory_order_release);
 dawNativeIssued.store(true,std::memory_order_release);
 dawNativeHandledEpoch.store(epoch,std::memory_order_release);
}
#endif
void BiscotProcessor::timerCallback(){
#if !defined(BISCOT_PORTABLE_PLAYER)
 serviceDawNativeTransport();
#endif

 sidPlayerFx.restore();
 serviceNativeTrackerSongWarm();
 const int playerLatency=(sidMode.load()||sidTransportEngaged.load())?sidPlayerFx.latency():0;
 if(getLatencySamples()!=playerLatency)setLatencySamples(playerLatency);
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 // Reflect a rejected transport request on the message thread, never call
 // host parameter notifications from the real-time audio callback.
 const int rejectedSong=rejectedSongTransport.exchange(0);
 if(rejectedSong && sidTransportBlocksSong() && hostSongTransportParameter && integer(hostSongTransportParameter->load())==rejectedSong)
  if(auto* p=state.getParameter("trackerSongTransport"))p->setValueNotifyingHost(0.f);
 const int rejectedSid=rejectedSidTransport.exchange(0);
 if(rejectedSid && songTransportBlocksSid() && integer(sidValue(0)*2.f)==rejectedSid)setSidValue(0,0.f);
 storeSidRegions(false);captureSidMix(false);
 if(sidActive.load()){
  const int fileStep=sidNavigationPending[0].exchange(0), songStep=sidNavigationPending[1].exchange(0), seekStep=sidNavigationPending[2].exchange(0);
  if(fileStep){auto tree=sidPlaylistTree();const int row=currentSidEntry()+fileStep;if(row>=0&&row<tree.getNumChildren())selectSidEntry(row,true);}
  if(songStep&&!fileStep){auto tree=sidPlaylistTree();const int row=currentSidEntry()+songStep;if(row>=0&&row<tree.getNumChildren())selectSidEntry(row,true);}
  if(seekStep)seekNativeSid(seekStep*sidUserSeekMs.load(),false);
 }else for(auto& pending:sidNavigationPending)pending.store(0);
 if(!sidAdvance.exchange(false)||!sidActive.load()||sidCommand.load()!=0)return;
 if(sidGridIsEditing()&&!sidSongRepeat.load()&&!sidPlaylistRepeat.load()){setNativeSidPlaying(true);return;}
 if(songTransportBlocksSid()){sidTransportEngaged.store(false);return;}
 const bool owned=sidAdvanceOwned.load();const int current=currentSidEntry();auto tree=sidPlaylistTree();const int count=tree.getNumChildren();
 const bool repeatSong=sidSongRepeat.load()&&current>=0&&current<count;
 const bool repeatList=sidPlaylistRepeat.load()&&count>0;
 if(repeatSong||(repeatList&&count==1&&current==0)){setNativeSidPlaying(true);return;}
 const int next=current+1;
 if(count<=0||next<0||(!repeatList&&!repeatSong&&next>=count)){
  {std::lock_guard<std::mutex> lock(sidMutex);sidTriggerOwns=false;sidTransportEngaged.store(false);}
  setSidValue(0,0.f);return;
 }
 const int attempts=repeatList?count:count-next;
 for(int attempt=0;attempt<attempts;++attempt){const int i=repeatList?(next+attempt)%count:next+attempt;if(selectSidEntry(i,false,false).isEmpty()){
  if(owned){std::lock_guard<std::mutex> lock(sidMutex);sidPauseFrames=0;sidTailStarted=false;sidTriggerLast=std::clamp(integer(sidValue(0)*2.f),0,2);sidTriggerOwns=true;sidHostWasPlaying=true;sidPlaying.store(true);sidTransportEngaged.store(true);if(sidPreparingStart)sidPreparingStart=false;else sidStopped=false;}
  else {{std::lock_guard<std::mutex> lock(sidMutex);sidPauseFrames=0;sidTailStarted=false;}setNativeSidPlaying(true);}return;
 }}
 {std::lock_guard<std::mutex> lock(sidMutex);sidTriggerOwns=false;sidTransportEngaged.store(false);}
 setSidValue(0,0.f);sidError.store(true);
}
void BiscotProcessor::restoreSidPlaylist(){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);sidLoopPlaylists.clear();sidRepeatEntry={};sidSongRepeat.store(false);sidPlaylistRepeat.store(false);
 sidLoadedRow.store(-1);auto tree=sidPlaylistTree();const bool mode=sidMode.load();migrateSidSongFx(tree);if(tree.isValid()){
  if(!tree.hasProperty("lengthMode")&&state.state.hasProperty("sidLengthMode"))tree.setProperty("lengthMode",state.state.getProperty("sidLengthMode"),nullptr);
  tree.removeProperty("autosave",nullptr);
 }refreshSidLengths();
 if(tree.isValid()&&tree.getNumChildren()==0)restoreSidFx(tree);
 if(tree.isValid()&&tree.getNumChildren()>0){const auto row=std::clamp(currentSidEntry(),0,tree.getNumChildren()-1);auto entry=tree.getChild(row);
  if(!entry.hasProperty("mix_sidV1Gain")){for(size_t i=1;i<sidPlayerParameters.size();++i)if(sidIsMixParameter(i))entry.setProperty(juce::Identifier(juce::String("mix_")+sidPlayerParameters[i].id),sidWorkingValue(i),nullptr);}
  auto error=selectSidEntry(row,false,true,true);if(error.isNotEmpty())sidError.store(true);}
 else if(state.state.hasProperty("nativeSidData")){
  juce::MemoryBlock data;auto path=state.state.getProperty("nativeSidPath").toString();auto name=juce::File::isAbsolutePath(path)?juce::File(path).getFileName():juce::String("Recovered.sid");
  if(data.fromBase64Encoding(state.state.getProperty("nativeSidData").toString())){auto dest=copySidToLibrary(data,name);if(dest.existsAsFile()){
    tree=juce::ValueTree("SIDPlaylist");juce::ValueTree entry("SID");entry.setProperty("file",dest.getFileName(),nullptr);entry.setProperty("song",int(state.state.getProperty("nativeSidSong",0)),nullptr);for(size_t i=1;i<sidPlayerParameters.size();++i)if(sidIsSongSetting(i))entry.setProperty(juce::Identifier(juce::String("mix_")+sidPlayerParameters[i].id),sidWorkingValue(i),nullptr);tree.addChild(entry,-1,nullptr);tree.setProperty("selected",0,nullptr);state.state.addChild(tree,-1,nullptr);refreshSidLengths();if(selectSidEntry(std::max(0,currentSidEntry())).isNotEmpty())sidError.store(true);
  }}
 }
 sidMode.store(mode);state.state.setProperty("nativeSidMode",mode,nullptr);
 sidPlaylistRevision.fetch_add(1);
}

juce::String BiscotProcessor::loadNativeSid(const juce::File& file,unsigned song,bool keepTransport){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 juce::MemoryBlock data;
 if(file.getSize()<4||file.getSize()>(file.hasFileExtension("bopl")?adlibMaxBytes:1024*1024)||!file.loadFileAsData(data))return "Cannot read SID file";
 return loadNativeSidData(data,file.getFullPathName(),song,keepTransport);
}
juce::String BiscotProcessor::loadNativeSidData(const juce::MemoryBlock& data,const juce::String& name,unsigned song,bool keepTransport){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 try {
  if(data.getSize()<4||data.getSize()>adlibMaxBytes)return "Invalid SID size";
  auto* p=static_cast<const std::uint8_t*>(data.getData());
  const bool adlib=isAdlibTimeline({p,data.getSize()});if(!adlib&&(data.getSize()>1024*1024||(std::memcmp(p,"PSID",4)!=0&&std::memcmp(p,"RSID",4)!=0)))return "Expected PSID, RSID or AdLib stream";
  const auto sr=sidHostRate.load();
  auto next=std::make_unique<SidNativeSession>(std::vector<std::uint8_t>(p,p+data.getSize()),sr,song);
  const auto hash=adlib?juce::MD5(data).toHexString().toStdString():next->md5();const int duration=lookupSidDuration(hash,next->song(),adlib?int(std::lround(next->adlibDuration()*1000.)):sidV5EmbeddedLengthMs(p,data.getSize(),next->song()));
  return installSidSession(std::move(next),name,hash,duration,-1.,sr,keepTransport);
 }catch(const std::exception& e){return juce::String::fromUTF8(e.what());}
}
juce::String BiscotProcessor::installSidSession(std::unique_ptr<SidNativeSession> next,const juce::String& name,const std::string& hash,int duration,double seconds,double sr,bool keepTransport){
 try{
  const auto& raw=next->sourceBytes();const auto traceHash=raw.empty()?std::string{}:juce::SHA256(raw.data(),raw.size()).toHexString().toStdString();
  {std::lock_guard<std::mutex> lock(sidMutex);
   if(sidHostRate.load()!=sr)return "Host sample rate changed; reopen SID";
   const int oldCommand=sidCommand.load();const bool resume=keepTransport&&sidTransportPlaying();const bool engaged=keepTransport&&sidTransportEngaged.load();
   const bool owned=keepTransport&&oldCommand==0&&sidTriggerOwns, hostWasPlaying=keepTransport&&sidHostWasPlaying;const int triggerLast=keepTransport?sidTriggerLast:0;
   cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.clear();
   sidSongFade={};sidIntroMs=0;sidIntroFrames=0;sidPreparingStart=false;sidCurrentHash=hash;sidCurrentTraceHash=traceHash;sidCapturedSeconds.store(seconds);sidStartMs.store(0);sidDurationMs.store(duration);sidRendered=0;sidSeekTarget=-1;sidAdvance.store(false);sidSong.store(next->song());sidSongs.store(next->songs());sidChipCount.store(next->chipCount());sidHasOpl.store(next->hasOpl());sidSession.swap(next);++sidCheckpointGeneration;sidError.store(false);sidPlaying.store(resume);sidActive.store(true);
   sidTriggerLast=triggerLast;sidHostWasPlaying=hostWasPlaying;sidTriggerOwns=owned;sidTransportEngaged.store(engaged||resume);sidStopped=!resume;sidPauseFrames=0;sidTailStarted=false;sidCommand.store(0);sidDelay.clearDelay();}
  // The playlist references the managed copy, not embedded SID data.
  state.state.removeProperty("nativeSidData",nullptr);
  state.state.setProperty("nativeSidMode",sidMode.load(),nullptr);
  state.state.setProperty("nativeSidPath",name,nullptr);
  state.state.setProperty("nativeSidSong",int(sidSong.load()),nullptr);
  return {};
 }catch(const std::exception& e){return juce::String::fromUTF8(e.what());}
}
void BiscotProcessor::closeNativeSid(){
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 sidSongRepeat.store(false);sidPlaylistRepeat.store(false);sidRepeatEntry={};
 sidLocked.store(false);sidOriginalAudition.store(false);sidGridEditing.store(false);sidLoadedRow.store(-1);
 std::unique_ptr<SidNativeSession> old;
 {std::lock_guard<std::mutex> lock(sidMutex);sidPlaying.store(false);sidTransportEngaged.store(false);sidActive.store(false);sidMode.store(false);sidAdvance.store(false);sidPlaylistSaveFailed.store(false);cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.clear();sidRegionsDirty.store(false);sidDurationMs.store(-1);sidRendered=0;sidSeekTarget=-1;sidPreparingStart=false;old.swap(sidSession);sidCapturedSeconds.store(-1.);++sidCheckpointGeneration;sidCommand.store(0);for(auto& pending:sidNavigationPending)pending.store(0);sidNavigationLast={1,1,1};sidTriggerLast=0;sidHostWasPlaying=false;sidTriggerOwns=false;sidStopped=true;sidDelay.clearDelay();}
 state.state.removeProperty("nativeSidData",nullptr);state.state.removeProperty("nativeSidPath",nullptr);state.state.removeProperty("nativeSidSong",nullptr);state.state.removeProperty("nativeSidMode",nullptr);for(auto tree=sidPlaylistTree();tree.isValid();tree=sidPlaylistTree())state.state.removeChild(tree,nullptr);sidPauseAfterMs.store(0);sidPlayerFx.setSnapshot({});sidFxCapturedRevision=sidPlayerFx.revision();sidPlaylistRevision.fetch_add(1);
}
#endif
void BiscotProcessor::prepareToPlay(double sr,int maxBlock){
 stopNativeTracker();
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 dawNativeWanted.store(false);dawNativeIssued.store(false);dawNativeEpoch.store(0);dawNativeHandledEpoch.store(0);
#endif
 monitorRamp.prepare(sr>0?sr:44100.,globalVolume());
 digiSampler.reset();
#if defined(BISCOT_NATIVE_SID_PLAYER)
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 sidMetronome.reset();
#if !defined(BISCOT_PORTABLE_PLAYER)
 sidMetronomeBpm.store(0.);
#endif
 captureSidFx();sidPlayerFx.prepare(sr,maxBlock);
 const double newRate=sr>0?sr:44100.;
 #if !defined(BISCOT_PORTABLE_PLAYER)
 oplSynth.prepare(newRate);oplMidiBuffer.ensureSize(32768);oplOtherMidi.ensureSize(32768);
 #endif
 // Host position is only queried in processBlock; the next callback
 // cancels preservation if the host actually stopped.
 const bool preserveFragment=newRate==sidHostRate.load()&&fragmentHostWasPlaying&&!sidMode.load()&&!sidTransportEngaged.load()&&
  ((fragmentSynthMode()&&(fragmentSynthRunning||fragmentSynthStart))||(fragmentStatus.load()>0&&fragmentPlayingNote.load()>=0));
 fragmentHostReprepared=preserveFragment;fragmentHostTempoChase=false;
 storeSidRegions();
 if(!preserveFragment){stopFragment();resetFragmentSynth();fragmentHostWasPlaying=false;fragmentHostSampleKnown=false;}
 sidHostRate.store(newRate);sidWasActive=false;sidTransportEngaged.store(false);songTransportLock.store(false);rejectedSongTransport.store(0);rejectedSidTransport.store(0);sidDelay.prepare(sidHostRate.load());
 if(!preserveFragment&&(sidPlaylistTree().isValid()||state.state.hasProperty("nativeSidData")))restoreSidPlaylist();
#endif
 prepareSynthEngine(sr);
#if !defined(BISCOT_PORTABLE_PLAYER)
 if(!synthOnlyEngine){
  if(!dualEngine){dualEngine=std::make_unique<BiscotProcessor>(true);for(const auto& d:catalog)if(dualCopiesParameter(d.index))dualEngine->parameters[size_t(d.index)]=dualSecondValues[size_t(d.index)];}
  dualEngine->soundTrackerParent=this;
  dualEngine->liveWaveTables=liveWaveTables;
  dualEngine->prepareSynthEngine(sr);dualRuntimeActive=false;dualLastRouting.fill(-1);dualChord.clear();
 }
#endif
}
void BiscotProcessor::prepareSynthEngine(double sr){
 sampleRateHz=sr>0?sr:44100.;for(auto& f:residFilters)f.prepare();if(!synthOnlyEngine)for(auto& fx:songFx)fx.prepare(sampleRateHz);songFxModeActive=false;voices={};nextEventPanDirection=1.f;noiseCharacterLast=-1.f;lfos={};filters={};pressed={};pressedCounts={};arpPoolCounts={};nextPress=0;heldNotes.clear();filterKeyNote=60;
 for(auto& seq:sidSeq)seq.clearAll();
 for(auto& s:outputStages)s.prepare(sampleRateHz);
 if(!synthOnlyEngine)liveWaveTables=SidWaveCore::makeLiveTables();
 for(int i=0;i<3;++i){voices[(size_t)i].noiseSeed=liveSynthVoiceSeed(i,synthOnlyEngine);
  voices[(size_t)i].cleanNoiseSeed=1234567ULL+(uint64_t)i*1111111ULL;
  voices[(size_t)i].sidNoiseSeed=i==0?5930003ULL:i==1?3592873ULL:7281093ULL;
  lfos[(size_t)i].reset(i);
  voices[(size_t)i].pingPongPan.prepare(sampleRateHz);}

 filterEnvelope={};pedalDown.fill(false);sustainedArp.clear();arpReleaseCounts.fill(0);lastPlaying=false;idleSleep.reset();arpPoolCache.invalidate();
 soundTrackerLanes={};soundPolyMask=soundPolySources=0;soundPolyOwner.fill(-1);soundPolyParamMask.fill(false);soundPolyDirty=soundPolyBypass=false;soundPolyClock=0;
 soundTrackerOverrideOwner.fill(-1);soundTrackerActiveMode=0;soundTrackerVoice=false;soundTrackerKeepOverrides=false;soundTrackerPitchSmooth.fill(0.f);
 trackerPolyPreview={};trackerPolyPreviewNotes.fill(-1);trackerPolyPreviewMask.store(0);
 trackerTransport.stop();trackerPlaybackSnapshot.reset();trackerAudibleStep.store(-1);trackerPlaybackStatus.store(0);
 trackerRequested.store(0);trackerClearOverrides();
 trackerReleaseArpActive=false;trackerMidiTriggerNote=-1;
 songTransport.stop();songPlaybackSnapshot.reset();songChainSnapshot.reset();songPlayingNumber.store(-1);songRequested.store(0);songPlaybackStatus.store(0);songMidiTriggerNote=-1;
 hostSongLastSelection=-1;hostSongLastTransport=-1;hostSongPlaying=false;hostSongPaused=false;hostSongPending=-1;hostTransportLastPlaying=false;
 songMixActive=false; songMixer={1.f,1.f,1.f};songFilterOwner=1;songFilterPreference=1;songFilterMask=7;songLfoOwners={1,1,1};songLfoPreferences={1,1,1};songActiveNotes.fill(-1);songActiveSubCount.fill(0);
 for(auto& x:songAudibleRows)x.store(-1);
}
// The JSFX has a separate 16-event held-note stack for each operator, plus
// separate global filter and chord stacks. The caller has already updated those
// stacks so wasHeld reflects physical MIDI gates, not the envelope release tail.
void BiscotProcessor::noteOn(int i,int note,int channel,bool wasHeld,bool pedalPhrase){
 idleSleep.wake();
 auto& v=voices[(size_t)i];
 const int mode=integer(param(3));
 const bool arpOn=integer(param(76+i))>0;
 const bool opLegato=param((mode==1||(dualRenderOwner==this&&mode==2&&chordMaster()))?10:10+i)>0.5f;
 const bool soundingAlready=wasHeld || v.pedalLatched || (arpOn && pedalPhrase);
 const bool retrigger=sidShouldRetrigger(arpOn,soundingAlready,opLegato);
 const bool resetAmp=retrigger && (integer(param(4))>=2 || (!arpOn && !opLegato && v.amp.stage!=0));
 const float portamento=opSharedParam(46,i);
 // In ARP mode, adding a held key must not retune the oscillator immediately.
 if(!arpOn || !soundingAlready){
  v.trackerFine=0.;
  if(v.note<0 || portamento<=0)v.noteSmooth=note;
  v.note=note;
 }
 // With Arp Off, each physical Note On is an audible new pitch event.
 // With Arp On, the grid steps (not the number of held MIDI keys) decide
 // stereo alternation. Otherwise even-size chords cancel the ping-pong.
 if(!arpOn){
  // A genuine new AHDSR Attack must start on the new stereo side. Only
  // legato/non-retriggered notes use the old de-click slew on live audio.
  // Tie the L/R transition to the SAME portamento trajectory as noteSmooth.
  // With no moving pitch the side jumps on the Note On, not 3 ms later.
  const bool noteGlides=portamento>0.f && v.noteSmooth>=0.
       && std::abs(v.noteSmooth-(double)note)>1.e-7;
  if(noteGlides)v.pingPongPan.advance();
  else v.pingPongPan.advanceAtAttack(param(259+i));
 }
 v.channel=channel;v.gate=true;v.pedalLatched=false;
 v.vel=limit(v.vel,0.f,1.f);
 if(!arpOn || !soundingAlready)v.drift=randomUnit(v.noiseSeed); // Store the random draw, not a frozen Drift amount.
 if(retrigger){
  // First note of an arpeggio starts the ADSR once. Subsequent Trigger
  // notes restart only the arp SEQUENCE (scheduled at the next clock edge).
  v.amp.noteOn(resetAmp);
  v.mod.noteOn(resetAmp);
  if(param(4)>=1){v.phase=0;v.oldPhase=0;}
  if(param(4)>=3){v.noiseSeed=liveSynthVoiceSeed(i,synthOnlyEngine);v.noise=0.f;}
  // JSFX restarts the arp clock only on the first key of a phrase.
  if(!soundingAlready){v.arpStep=0;v.arpPhase=0;v.arpPitch=0;
   v.quantizedArp.reset();sidSeq[(size_t)i].resetClock();}
 }
}
void BiscotProcessor::triggerFilterAndLfos(int note,bool retrigger,int channel){
 // In a Song, three independent note streams share one physical filter and
 // three physical LFOs. Only each resource's owning lane may retrigger it.
 const bool songContext=songTransport.running && songPlaybackSnapshot!=nullptr;
 const bool soundContext=soundTrackerRenderOwner==this&&soundTrackerActiveMode!=0;
 if((!songContext || songFilterOwner==channel)&&(!soundContext||soundTrackerOwners[0]==channel-1)){
  filterKeyNote=note;
  if(retrigger)filterEnvelope.noteOn(false);
 }
 if(!retrigger)return;
 for(int j=0;j<3;++j){
  if(songContext && songLfoOwners[(size_t)j]!=channel)continue;
  if(soundContext&&soundTrackerOwners[size_t(j+1)]!=channel-1)continue;
  auto& l=lfos[(size_t)j];
  l.noteTrigger(param(122+j*23)>0.5f,param(129+j*23)>0.5f,param(131+j*23));
 }
}
void BiscotProcessor::noteOff(int channel,int note){
 // In Chord Allocate SID Seq uses the current live chord root.  If the last
 // physically held key is released under CC64, keep that exact root for the
 // sustained phrase and subsequent release.  Switching back to the older
 // per-voice latch root would cause an instantaneous pitch discontinuity.
 const int midiMode=integer(param(3));
 const int lastLiveChordRoot=heldNotes.chord.top();
 const auto result=heldNotes.noteOff(midiMode,channel,note);
 if(result.filterTop>=0&&soundTrackerRenderOwner!=this)filterKeyNote=result.filterTop;
 for(int i=0;i<3;++i){
  if(!result.affected[(size_t)i])continue;
  auto& v=voices[(size_t)i];const int next=result.voiceTop[(size_t)i];
  if(next>=0){
   v.gate=true;
   // Return to the prior held note without restarting the VCA or Mod ENV.
   // While an arpeggio is active, retain its pitch base until the arp engine
   // determines the next step (as in the JSFX release latch logic).
   if(integer(param(76+i))<=0)v.note=next;
  }else{
   // MIDI CC64 is only active when this operator's Sustain Pedal is On.
   // The envelope continues normally while the pedal holds its last note;
   // no oscillator mute or artificial infinite/zero release is introduced.
   const bool sustainEnabled=opPedalEnabled(i);
   if(sustainEnabled && (pedalDown[(size_t)(channel-1)] || sustainedArp.any(i))){
    // An earlier pedal-held key on another MIDI channel may still be in
    // this mono operator's sustain pool.
    v.gate=true;v.pedalLatched=true;v.pedalChannel=channel;
   }else{
    v.gate=false;v.pedalLatched=false;
    if(sidSeq[(size_t)i].latch.count>0)
     sidSeq[(size_t)i].releaseRoot=sidSeq[(size_t)i].latchRoot;
    v.amp.noteOff(opSharedParam(43,i),sampleRateHz);
    v.mod.noteOff(param(73+i),sampleRateHz);
   }
  }
 }
 if(midiMode==1 && heldNotes.chord.empty() && lastLiveChordRoot>=0){
  for(int i=0;i<3;++i){
   if(voices[(size_t)i].pedalLatched && integer(param(76+i))==1)
    sidSeq[(size_t)i].latchCurrentChordRootForRelease(lastLiveChordRoot);
  }
 }
 if(result.filterReleased){
  bool pedalHolding=false;
  for(const auto& v:voices)pedalHolding|=v.pedalLatched;
  // While a backing Note Off is processed in the logical voice bank,
  // the temporarily substituted physical chord may still hold the filter.
  bool polyHolding=false;
  if(soundPolyBypass)for(int op=0;op<3;++op)if(soundPolyMask&(1u<<op))polyHolding|=soundPolyBaseVoice[size_t(op)].gate;
  if(!pedalHolding&&!polyHolding)filterEnvelope.noteOff(param(121),sampleRateHz);
 }
}
// Called on CC64 release, also at block start when a user disables a pedal
// switch while a note is latched. It does not interfere with physical notes.
void BiscotProcessor::releasePedalLatches(){
 bool wasHolding=false;
 for(int i=0;i<3;++i){
  auto& v=voices[(size_t)i];
  if(!v.pedalLatched)continue;
  const bool enabled=opPedalEnabled(i);
  // A pedal on another MIDI channel may still be holding material for
  // this operator. Releasing one channel must not cut the other channel.
  if(enabled && (pedalDown[(size_t)(v.pedalChannel-1)] || sustainedArp.any(i)))continue;
  wasHolding=true;v.pedalLatched=false;
  if(heldNotes.voices[(size_t)i].empty()){
   v.gate=false;
   // No change to SID Seq releaseRoot here. CC64-up is an ADSR gate
   // transition, NOT a note event: re-basing the sequencer here would
   // cause a small pitch jump/click unique to pedal release.
   v.amp.noteOff(opSharedParam(43,i),sampleRateHz);
   v.mod.noteOff(param(73+i),sampleRateHz);
  }
 }
 if(wasHolding && heldNotes.filter.empty()){
  bool anyLatched=false;
  for(const auto& v:voices)anyLatched|=v.pedalLatched;
  if(!anyLatched)filterEnvelope.noteOff(param(121),sampleRateHz);
 }
}
SidArpPoolSettings BiscotProcessor::currentArpPoolSettings() const noexcept {
 SidArpPoolSettings settings;
 settings.midiMode=soundTrackerRenderOwner==this?2:integer(param(3));
 for(int i=0;i<3;++i){
  settings.arpMode[(size_t)i]=integer(param(76+i));
  settings.octaveUp[(size_t)i]=integer(param(82+i));
  settings.octaveDown[(size_t)i]=integer(param(85+i));
  settings.pedalEnabled[(size_t)i]=opPedalEnabled(i);
 }
 return settings;
}
void BiscotProcessor::refreshArpPoolsIfNeeded(){
 // APVTS automation of MIDI mode, octaves, arp mode and pedal enable must
 // still take effect at the next block, without rebuilding on every block.
 const auto settings=currentArpPoolSettings();
 if(arpPoolCache.needsRefresh(settings))rebuildArpPools(true);
}
void BiscotProcessor::rebuildArpPools(bool captureRelease){
 const auto settings=currentArpPoolSettings();
 const int mode=settings.midiMode;
 for(int i=0;i<3;++i){
  // SID Seq (mode 1) has its own 128-step memory. With Arp Off (mode 0)
  // this pool is not read either. Preserve any previously latched release
  // pool; an automated mode change will cause a fresh rebuild next block.
  if(settings.arpMode[(size_t)i]<=1){arpPoolCounts[(size_t)i]=0;continue;}
  auto& pool=arpPools[(size_t)i];int count=0;
  std::array<std::pair<std::uint64_t,int>,640> ordered{};
  for(int ch=0;ch<16;++ch){
   if(mode==2 && ch!=i)continue;
   for(int note=0;note<128;++note){
    const auto sequence=std::max(pressed[(size_t)ch][(size_t)note],
      settings.pedalEnabled[(size_t)i] && pedalDown[(size_t)ch]
       ? sustainedArp.timestamp(i,ch+1,note) : std::uint64_t{0});
    if(sequence==0)continue;
    const int low=settings.octaveDown[(size_t)i],high=settings.octaveUp[(size_t)i];
    for(int oct=low;oct<=high && count<(int)pool.size();++oct){
     const int n=note+oct*12;
     if(n>=0 && n<=127)ordered[(size_t)count++]={sequence,n};
    }
   }
  }
  const int arpMode=settings.arpMode[(size_t)i];
  if(arpMode==5 || arpMode==1){
   std::sort(ordered.begin(),ordered.begin()+count,[](const auto& a,const auto& b){
    return a.first==b.first?a.second<b.second:a.first<b.first;
   });
  }else{
   std::sort(ordered.begin(),ordered.begin()+count,[](const auto& a,const auto& b){return a.second<b.second;});
  }
  for(int n=0;n<count;++n)pool[(size_t)n]=ordered[(size_t)n].second;
  arpPoolCounts[(size_t)i]=count;
  sidLatchArpReleasePool(pool,count,arpReleasePools[(size_t)i],
                         arpReleaseCounts[(size_t)i],captureRelease);
 }
 arpPoolCache.didRefresh(settings);
}
void BiscotProcessor::onMidi(const juce::MidiMessage& m){
 if(soundTrackerRenderOwner==this&&soundPolyMask&&!soundPolyBypass){
  // Ordinary MIDI updates the masked logical voices, never the active chord.
  const unsigned mask=soundPolyMask;soundPolyBypass=true;
  for(int op=0;op<3;++op)if(mask&(1u<<op)){std::swap(voices[size_t(op)],soundPolyBaseVoice[size_t(op)]);std::swap(sidSeq[size_t(op)],soundPolyBaseSeq[size_t(op)]);std::swap(arpReleaseCounts[size_t(op)],soundPolyBaseReleaseCount[size_t(op)]);}
  onMidiBase(m);
  if(m.isPitchWheel())for(int op=0;op<3;++op)if(mask&(1u<<op))soundPolyBaseVoice[size_t(op)].bend=voices[size_t(op)].bend;
  for(int op=0;op<3;++op)if(mask&(1u<<op)){std::swap(voices[size_t(op)],soundPolyBaseVoice[size_t(op)]);std::swap(sidSeq[size_t(op)],soundPolyBaseSeq[size_t(op)]);std::swap(arpReleaseCounts[size_t(op)],soundPolyBaseReleaseCount[size_t(op)]);}
  soundPolyBypass=false;return;
 }
 onMidiBase(m);
}
void BiscotProcessor::onMidiBase(const juce::MidiMessage& m){
 const int ch=m.getChannel(), mode=integer(param(3));
 if(m.isAllNotesOff()||m.isAllSoundOff()){
  for(auto& row:pressed)row.fill(0);
  for(auto& row:pressedCounts)row.fill(0);
  heldNotes.clear();pedalDown.fill(false);sustainedArp.clear();arpReleaseCounts.fill(0);
  for(auto& seq:sidSeq)seq.clearAll();
  rebuildArpPools();
  for(int i=0;i<3;++i){auto& v=voices[(size_t)i];v.gate=false;v.pedalLatched=false;
   v.amp.noteOff(opSharedParam(43,i),sampleRateHz);v.mod.noteOff(param(73+i),sampleRateHz);}
  filterEnvelope.noteOff(param(121),sampleRateHz);return;
 }
 if(m.isPitchWheel()){
  const float bend=limit(((float)m.getPitchWheelValue()-8192.f)/8192.f,-1.f,1.f);
  // Multi (default): keep the original channels 1-3 bend routing.
  // Omni: a pitch wheel from ANY MIDI channel bends all three SID voices.
  // Each voice still uses its own Op1/2/3 Pitch Bend range in renderOne().
  routePitchBend(ch,bend,mode,integer(param(226)),
                 [this](int voice,float amount){voices[(size_t)voice].bend=amount;});
  return;
 }
 if(m.isController()){
  if(m.getControllerNumber()==64){
   const bool down=m.getControllerValue()>=64;
   // The full release chord was latched during Note On. CC64-up changes
   // the amplitude gate only; never replace its note memory here.
   pedalDown[(size_t)(ch-1)]=down;
   if(!down)sustainedArp.clearChannel(ch);
   releasePedalLatches(); // same ADSR noteOff transition as a manual key release
   rebuildArpPools();
  }
  if(m.getControllerNumber()==123)onMidi(juce::MidiMessage::allNotesOff(ch));
  return;
 }
 if(m.isNoteOn()){
  const int note=m.getNoteNumber();
  auto& count=pressedCounts[(size_t)(ch-1)][(size_t)note];
  if(count<0xffffffffu)++count;
  pressed[(size_t)(ch-1)][(size_t)note]=++nextPress;
  const bool chordWasHeld=!heldNotes.chord.empty();
  std::array<bool,3> clockRunningBefore{};
  for(int i=0;i<3;++i){
   const auto& v=voices[(size_t)i];
   clockRunningBefore[(size_t)i]=v.gate &&
      (integer(param(76+i))==1 ? sidSeq[(size_t)i].step>=0 : v.quantizedArp.started);
  }
  std::array<bool,3> arpPhraseActive{};
  for(int i=0;i<3;++i)
   arpPhraseActive[(size_t)i]=sustainedArp.any(i) && opPedalEnabled(i);
  const bool filterWasPedalLatched=std::any_of(voices.begin(),voices.end(),
      [](const Voice& v){return v.pedalLatched;});
  const bool filterLegato=param(10)>0.5f;
  const auto event=heldNotes.noteOn(mode,ch,note,filterLegato);
  // Chord Allocate feeds every enabled SID Seq with the entire chord,
  // not just the note allocated to that operator (JSFX chord_note_on).
  if(mode==1){
   for(int i=0;i<3;++i)if(integer(param(76+i))==1){
    auto& seq=sidSeq[(size_t)i];
    if(!chordWasHeld && !arpPhraseActive[(size_t)i]){
     seq.clearSequence(note);seq.releaseRoot=note;
    }else seq.record(note); // continue the held CC64 phrase
   }
  }
  // All Operators / MIDI Channels: each operator owns its SID Seq and latch.
  for(int i=0;i<3;++i)if(event.trigger[(size_t)i]){
   auto& seq=sidSeq[(size_t)i];
   seq.snapshot(heldNotes.voices[(size_t)i]);
   if(mode!=1 && !event.wasHeld[(size_t)i] && !arpPhraseActive[(size_t)i])
    seq.releaseRoot=seq.latchRoot;
   if(mode!=1 && integer(param(76+i))==1){
    if(!event.wasHeld[(size_t)i] && !arpPhraseActive[(size_t)i])seq.clearSequence(note);
    else seq.record(note);
   }
  }
  // Sustain pedal counts as an uninterrupted phrase for filter/LFO Legato.
  // Arpeggio Trigger is musical transport only: no VCA reattack per step.
  bool onlyContinuingArps=true,anyRouted=false;
  for(int i=0;i<3;++i)if(event.trigger[(size_t)i]){
   anyRouted=true;
   const bool continuing=event.wasHeld[(size_t)i] || voices[(size_t)i].pedalLatched ||
                         arpPhraseActive[(size_t)i];
   if(integer(param(76+i))==0 || !continuing)onlyContinuingArps=false;
  }
  const bool suppressArpKeyTrigger=anyRouted && onlyContinuingArps;
  // The cutoff key-follow base tracks EVERY physical Note On, independently
  // of whether the current arp phrase suppresses an envelope retrigger.
  triggerFilterAndLfos(note,sidFilterLfoShouldTrigger(event.filterRetrigger,
                        filterLegato,filterWasPedalLatched,suppressArpKeyTrigger),ch);
  const float velocity=m.getFloatVelocity();
  for(int i=0;i<3;++i)if(event.trigger[(size_t)i]&&integer(param(76+i))==0){voices[size_t(i)].eventPan.begin(nextEventPanDirection);nextEventPanDirection=-nextEventPanDirection;}
  for(int i=0;i<3;++i)if(event.trigger[(size_t)i]){
   voices[(size_t)i].vel=velocity;
   noteOn(i,note,ch,event.wasHeld[(size_t)i],arpPhraseActive[(size_t)i]);
  }
  // In Chord Allocate all enabled arpeggiators use the common chord material,
  // even when this Note On was assigned to only one of three oscillators.
  // Trigger starts its pattern at step 0 on the NEXT grid edge. Legato
  // preserves the existing step. Neither mode reattacks the envelope.
  for(int i=0;i<3;++i){
   const bool routed=(mode==1) || event.trigger[(size_t)i];
   const bool triggerMode=opSharedParam(10,i)<0.5f;
   if(integer(param(76+i))>0 &&
      sidArpRestartRequested(triggerMode,clockRunningBefore[(size_t)i],routed)){
    if(integer(param(76+i))==1)sidSeq[(size_t)i].requestRestart();
    else voices[(size_t)i].quantizedArp.requestRestart();
   }
  }
  rebuildArpPools(true);return;
 }
 if(m.isNoteOff()){
  const int note=m.getNoteNumber();
  auto& count=pressedCounts[(size_t)(ch-1)][(size_t)note];
  if(count>0)--count;
  if(count==0){
   const auto order=pressed[(size_t)(ch-1)][(size_t)note];
   if(order!=0 && pedalDown[(size_t)(ch-1)]){
    for(int i=0;i<3;++i){
     if(midiAddressesOperator(mode,i,ch) && opPedalEnabled(i))
      sustainedArp.hold(i,ch,note,order);
    }
   }
   pressed[(size_t)(ch-1)][(size_t)note]=0;
  }
  noteOff(ch,note);
  rebuildArpPools();return;
 }
}
float BiscotProcessor::polyBlep(double phase,double dt){
 dt=std::max(1.e-8,dt);
 if(phase<dt){const double p=phase/dt;return (float)(p+p-p*p-1.);}
 if(phase>1.-dt){const double p=(phase-1.)/dt;return (float)(p*p+p+p+1.);}
 return 0.f;
}
float BiscotProcessor::pulse(double phase,float pw,double dt)const{
 // Ends remain natural constant-level waveforms; DC blocker handles their bias.
 float out=phase<(double)pw?1.f:-1.f;
 if(pw>0.f && pw<1.f){
  out+=polyBlep(phase,dt);
  double p2=phase-pw;if(p2<0.)p2+=1.;
  out-=polyBlep(p2,dt);
 }
 return out;
}
float BiscotProcessor::saturate(float x){return x/(1.f+std::abs(x)*0.6f);}
template<SynthParamPath Path>
float BiscotProcessor::processLfo(int i,const std::array<float,3>& prev){
 const auto param=[this](int index){return renderParam<Path>(index);};
 auto& l=lfos[(size_t)i];const int b=122+i*23;
 double oct=0.;
 for(int k=0;k<3;++k)if(integer(param(58+k))==i+1)
  oct+=voices[(size_t)k].mod.level*param(61+k)*4.;
 const int source=integer(param(220+i*2));
 if(source>0 && source<=3)oct+=prev[(size_t)(source-1)]*param(221+i*2)*4.;
 const double inc=[&]{
  if constexpr(Path!=SynthParamPath::generic)return l.liveIncrement(tempoBpm,param(b+1),oct,sampleRateHz);
  else {
   const double hz=std::max(0.001,tempoBpm)/240. *
     std::max(0.125f,param(b+1))*std::pow(2.,juce::jlimit(-8.,8.,oct));
   return hz/sampleRateHz;
  }
 }();
 const int extra=234+i*5;
 const float baseWave=l.tick<Path!=SynthParamPath::generic>(inc,integer(param(b+2)),param(b+5),param(b+6),
               param(b+7)>0.5f,param(b+8),param(b+3),param(b+4),sampleRateHz,param(231+i),
               param(extra),integer(param(extra+1)));
 const int laceSource=integer(param(extra+2));
 const float laceMix=param(extra+4);
 // A deterministic interlace: alternate source and local LFO slots. Read
 // the previous sample to prevent circular LFO dependencies in audio rate.
 if(laceSource>0 && laceSource<=3 && laceMix>0.f &&
    l.active && l.delayAge>=param(b+5)){
  l.output=sidLfoLace(baseWave,prev[(size_t)(laceSource-1)],
                       l.phase,integer(param(extra+3)),laceMix);
   return l.output;
  }
 return baseWave;
}
template<SynthParamPath Path>
float BiscotProcessor::processFilter(float input,float registerCutoff,int channel,float resonanceMod){
 const auto param=[this](int index){return renderParam<Path>(index);};
 const unsigned selectedEngine=unsigned(std::clamp(integer(param(295)),0,int(sidBiscotWarm8580)));
 const unsigned engine=selectedEngine==sidBiscotWarm8580&&param(5)>.5f?0u:selectedEngine;
 auto& last=lastFilterEngine[size_t(channel)];
 if(last!=engine){filters[size_t(channel)].reset();residFilters[size_t(channel)].reset();last=engine;}
 if(sidUsesResidFilter(engine)){const unsigned routed=unsigned(param(114)>.5f)+unsigned(param(115)>.5f)+unsigned(param(116)>.5f);
  return float(residFilters[size_t(channel)].process(input,registerCutoff,param(109)+resonanceMod,sampleRateHz,1000000.,param(5)>.5f,engine,routed,param(110)>.5f,param(111)>.5f,param(112)>.5f,param(262)/100.,param(263)/100.,param(264)/100.,param(269)/100.));}
 // The engine-transition branch already reset the inactive reSID history.
 return (float)filters[(size_t)channel].process(input,registerCutoff,
   param(109)+resonanceMod,sampleRateHz,param(5)>0.5f,
   param(110)>0.5f,param(111)>0.5f,param(112)>0.5f,
   param(262)/100.,param(263)/100.,param(264)/100.,param(269)/100.,engine==sidBiscotWarm8580,&liveFilterCoefficients[Path==SynthParamPath::generic?size_t(channel):0u]);
}
template<SynthParamPath Path>
std::array<float,2> BiscotProcessor::processFilterPair(const float* input,float reg,float resonanceMod){
 // Share only identical histories and exact inputs. The second channel's
 // full state is copied, so subsequent pan automation can split immediately.
 const bool sameInput=sidExactKeys(std::array<double,1>{input[0]},std::array<double,1>{input[1]});
 const bool shared=sameInput&&lastFilterEngine[0]==lastFilterEngine[1]&&
  filters[0].sameState(filters[1])&&
  (!sidUsesResidFilter(lastFilterEngine[0])||residFilters[0].sameState(residFilters[1]));
 const float l=processFilter<Path>(input[0],reg,0,resonanceMod);
 if(shared){
  filters[1]=filters[0];
  if(sidUsesResidFilter(lastFilterEngine[0]))residFilters[1].copyStateFrom(residFilters[0]);
  else if(lastFilterEngine[0]!=lastFilterEngine[1])residFilters[1].reset();
  lastFilterEngine[1]=lastFilterEngine[0];return {l,l};
 }
 return {l,processFilter<Path>(input[1],reg,1,resonanceMod)};
}
bool BiscotProcessor::renderSynthSample(float& left,float& right,std::array<float,12>& stems){
 // Overrides can change at an individual tracker sample, including release.
 // Do not cache this choice across an audio block or change tracker precedence.
 if(soundTrackerVoice){
  advanceSoundTrackerPitch();
  // Reuse the proven live DSP specializations with the Pattern-aware reader.
  // The legacy Pattern/Song preview still uses the generic reference below.
  if(soundPolyMask)return renderOne<SynthParamPath::generic>(left,right,stems);
  if(dualRenderOwner==this)return renderOne<SynthParamPath::trackerDual>(left,right,stems);
  return renderOne<SynthParamPath::trackerSingle>(left,right,stems);
 }
 if(trackerOverridesEnabled.load(std::memory_order_relaxed)||trackerTransport.running||
    songTransport.running||trackerReleaseArpActive||songMixActive||songFxModeActive){
  return renderOne<SynthParamPath::generic>(left,right,stems);
 }
 if(dualRenderOwner==this)return renderOne<SynthParamPath::dual>(left,right,stems);
 return renderOne<SynthParamPath::single>(left,right,stems);
}
template<SynthParamPath Path>
bool BiscotProcessor::renderOne(float& left,float& right,std::array<float,12>& stems){
 const auto& waveCore=*liveWaveTables;
 // The generic specialization retains the original tracker/Digi-aware reads.
 const auto param=[this](int index){return renderParam<Path>(index);};
 const bool share=[this]{
  if constexpr(Path==SynthParamPath::generic)return false;
  else return liveSynthChordMaster<Path>(parameters,dualRenderMode,dualRenderMaster);
 }();
 const auto opSharedParam=[this,share](int base,int op){
  if constexpr(Path==SynthParamPath::generic)return this->opSharedParam(base,op);
  else return renderParam<Path>(base+(share?0:op));
 };
 const auto processLfo=[this](int op,const std::array<float,3>& prev){return this->processLfo<Path>(op,prev);};
 const auto processFilterPair=[this](const float* input,float reg,float res){return this->processFilterPair<Path>(input,reg,res);};
 // All parameter groups are used by this intermediate DSP. Exact JSFX parity,
 // JSFX-derived wavetable and filter core retained; SID Seq uses a native clocked memory.
 std::array<float,3> amp{},mod{},lfo{},previous{},pitchMod{},pwmMod{},levelMod{},panMod{},oscOut{};
 // At most one pan alternation per operator and sample: an AHDSR reattack
 // may coincide with an arpeggiator grid edge.
 std::array<bool,3> pingPongEvent{};
 std::array<SidPitchGlideMotion,3> panPitchMotion{};
 std::array<float,3> panPitchCoefficient{1.f,1.f,1.f};
 // Skip glide math entirely for legacy presets with Ping Pong Pan Off.
 std::array<bool,3> panPitchSyncActive{};
 for(int i=0;i<3;++i)panPitchSyncActive[(size_t)i]=
  param(259+i)!=0.f || voices[(size_t)i].pingPongPan.depth!=0.f;
 float cutoffMod=0,resMod=0;
 for(int i=0;i<3;++i){auto& v=voices[(size_t)i];
  const bool wasActive=v.amp.stage!=0;
  // A cyclic AHDSR reattack also requests a pan flip. Merge with any
  // simultaneous arp grid edge below instead of flipping twice.
  const bool ahdsrReattack=param(256+i)>0.5f && v.gate && v.amp.stage==0;
  pingPongEvent[(size_t)i]=ahdsrReattack;
  if constexpr(Path==SynthParamPath::generic){
  amp[(size_t)i]=v.amp.tickTrigger(param(256+i)>0.5f,v.gate,
      opSharedParam(34,i),opSharedParam(249,i),opSharedParam(37,i),
      opSharedParam(40,i),opSharedParam(43,i),sampleRateHz);
  mod[(size_t)i]=v.mod.tick(param(64+i),param(252+i),param(67+i),param(70+i),param(73+i),sampleRateHz);
  }else{
   const auto ampParam=[&](int slot){
    constexpr int bases[]{34,249,37,40,43};return opSharedParam(bases[slot],i);
   };
   const auto modParam=[&](int slot){
    constexpr int bases[]{64,252,67,70,73};return param(bases[slot]+i);
   };
   amp[(size_t)i]=v.amp.tickTriggerLive(param(256+i)>0.5f,v.gate,ampParam,sampleRateHz);
   mod[(size_t)i]=v.mod.tickLive(modParam,sampleRateHz);
  }
  // JSFX retains SID Seq during Release and clears it only after the VCA
  // has completed its release tail (not immediately on Note Off).
  if(wasActive && v.amp.stage==0 && !v.gate){
   sidSeq[(size_t)i].clearAll();
   arpReleaseCounts[(size_t)i]=0;
   v.note=-1;v.arpPitch=0.f;v.arpPhase=0.;v.arpStep=0;v.quantizedArp.reset();
  }
  v.noteSmooth=v.noteSmooth<0 && v.note>=0?v.note:v.noteSmooth;
 }
 const float filterEnv=[&]{
  if constexpr(Path==SynthParamPath::generic)return filterEnvelope.tick(param(118),param(255),param(119),param(120),param(121),sampleRateHz);
  else return filterEnvelope.tickLive([&](int slot){
   constexpr int ids[]{118,255,119,120,121};return param(ids[slot]);
  },sampleRateHz);
 }();
 for(int i=0;i<3;++i)previous[(size_t)i]=lfoUsedCached[(size_t)i]?lfos[(size_t)i].previous:0.f;
 for(int i=0;i<3;++i)lfo[(size_t)i]=lfoUsedCached[(size_t)i]?processLfo(i,previous):0.f;
 for(int i=0;i<3;++i)lfos[(size_t)i].previous=lfo[(size_t)i];
 for(int j=0;j<3;++j){if(!lfoUsedCached[size_t(j)])continue;const int base=122+j*23;
  cutoffMod+=lfo[(size_t)j]*param(base+10)*2047.f;
  for(int i=0;i<3;++i){
   pitchMod[(size_t)i]+=lfo[(size_t)j]*param(base+11+i);
   pwmMod[(size_t)i]+=lfo[(size_t)j]*param(base+14+i)*0.5f;
   levelMod[(size_t)i]+=lfo[(size_t)j]*param(base+17+i);
   panMod[(size_t)i]+=lfo[(size_t)j]*param(base+20+i);
  }
 }
 const auto route=[&](int target,float amount){
  switch(target){
   case 1:cutoffMod+=amount*2047.f;break;
   case 2:pitchMod[0]+=amount*24.f;break;
   case 3:pitchMod[1]+=amount*24.f;break;
   case 4:pwmMod[0]+=amount*0.5f;break;
   case 5:pwmMod[1]+=amount*0.5f;break;
   case 6:pitchMod[2]+=amount*24.f;break;
   case 7:pwmMod[2]+=amount*0.5f;break;
   case 8:levelMod[0]+=amount;break;
   case 9:levelMod[1]+=amount;break;
   case 10:levelMod[2]+=amount;break;
   case 11:resMod+=amount*15.f;break;
  }
 };
 for(int i=0;i<3;++i){
  const int oscTarget=i==0?203:i==1?205:104;
  const int envTarget=i==0?207:i==1?209:106;
  route(integer(param(oscTarget)),voices[(size_t)i].oscPrev*param(oscTarget+1));
  route(integer(param(envTarget)),(amp[(size_t)i]*2.f-1.f)*param(envTarget+1));
 }
 for(int i=0;i<3;++i){const int base=211+i*3,src=integer(param(base));
  if(src>=1 && src<=3)route(integer(param(base+1)),lfo[(size_t)(src-1)]*param(base+2));
 }
 // Extended Op2/Op3 event-linked envelope modulation.
 std::array<float,3> xfade{};
 const auto gateSource=[&](int src,int op)->float{
  if(src==0)return 0.f;
  if(src>=1&&src<=3)return 0.5f*(lfo[(size_t)(src-1)]+1.f);
  return mod[(size_t)op];
 };
 std::array<bool,3> ring{},sync{};
 for(int i=0;i<3;++i){
  const int ringSrc=integer(param(191+i)),syncSrc=integer(param(197+i));
  ring[(size_t)i]=ringSrc==0?param(94+i)>0.5f:gateSource(ringSrc,i)>=param(194+i)*0.01f;
  sync[(size_t)i]=syncSrc==0?param(97+i)>0.5f:gateSource(syncSrc,i)>=param(200+i)*0.01f;
 }
 // SID Seq is NOT an ordering of live notes. It is a 128-position
 // clock-inserted frequency memory independent for each operator. Other
 // arpeggio modes retain their existing routing and playback implementation.
 for(int i=0;i<3;++i){
  auto& v=voices[(size_t)i];const int arpMode=integer(param(76+i));
  if(arpMode==1){
   v.quantizedArp.reset(); // SID Seq has its own independent clock and memory
   auto& seq=sidSeq[(size_t)i];
   const bool chord=integer(param(3))==1;
   // JSFX parity: the SID Seq keeps changing frequency through the VCA
   // Release. The last recorded sequence/root remain latched even after
   // final Note Off or CC64-up; the clock sleeps only after ADSR idle.
   if(sidArpClockActive(v.gate,v.amp.stage) && seq.length>0){
    const int root=chord && heldNotes.chord.count>0
       ? heldNotes.chord.top() : seq.releaseRoot;
    seq.process(1,root,param(79+i),tempoBpm,sampleRateHz);
   }else seq.lastTick=false;
   if(seq.lastTick)pingPongEvent[(size_t)i]=true;
   const float target=seq.target;
   const float glide=std::max(0.f,param(88+i));
   const float coefficient=glide>0.f?1.f/(1.f+glide*glide*2000.f):1.f;
   const float arpBefore=v.arpPitch;
   v.arpPitch+=(target-v.arpPitch)*coefficient;
   if(std::abs(target-v.arpPitch)<0.00001f)v.arpPitch=target;
   if(panPitchSyncActive[(size_t)i])panPitchMotion[(size_t)i].add(arpBefore,target,v.arpPitch);
  }else if(arpMode>1 && v.note>=0 && sidArpClockActive(v.gate,v.amp.stage)){
   const bool live=arpPoolCounts[(size_t)i]>0;
   const auto& pool=live?arpPools[(size_t)i]:arpReleasePools[(size_t)i];
   const int count=live?arpPoolCounts[(size_t)i]:
      (v.amp.stage!=0 ? arpReleaseCounts[(size_t)i] : 0);
   const auto event=v.quantizedArp.process(pool,count,arpMode,param(79+i),
                                           tempoBpm,sampleRateHz,v.noiseSeed);
   if(event.edge && event.note>=0)pingPongEvent[(size_t)i]=true;
   if(event.note>=0){
    const float destination=(float)event.note-(float)v.note;
    const float glide=param(88+i);
    const float arpBefore=v.arpPitch;
    v.arpPitch+=(destination-v.arpPitch)*(glide<=0.f?1.f:limit(1.f/(float)(sampleRateHz*(0.002+glide*0.3)),0.0001f,1.f));
    if(panPitchSyncActive[(size_t)i])panPitchMotion[(size_t)i].add(arpBefore,destination,v.arpPitch);
   }
  }else if(arpMode<=0){
   v.quantizedArp.reset();v.arpPitch=0;
  } // Through Release, keep the clocked frequency arp; never retrigger the ADSR.
 }
 std::array<double,3> frequencies{},increments{},noiseIncrements{};
 for(int i=0;i<3;++i){auto& v=voices[(size_t)i];
  if(v.note<0 && v.amp.stage==0 && v.mod.stage==0){frequencies[(size_t)i]=0;continue;}
  if(v.note>=0){const float port=opSharedParam(46,i);
   const double smoothing=port<=0?1.:livePortamentoMemo[size_t(i)].get({port,sampleRateHz},[&]{return 1.-std::exp(-1./(sampleRateHz*port));});
   const double noteBefore=v.noteSmooth;
   const double targetNote=v.note+v.trackerFine;
   v.noteSmooth+=(targetNote-v.noteSmooth)*smoothing;
   // SID Seq uses its own latched root instead of noteSmooth; in all other
   // modes the oscillator's pitch includes both portamento and arpPitch.
   if(panPitchSyncActive[(size_t)i] && !(integer(param(76+i))==1 && sidSeq[(size_t)i].latch.count>0))
    panPitchMotion[(size_t)i].add(noteBefore,targetNote,v.noteSmooth);
  }
  float arpBase=(float)v.noteSmooth;
  if(integer(param(76+i))==1 && sidSeq[(size_t)i].latch.count>0){
   // In Chord Allocate the root is the top of the live chord while keys
   // are held. Other modes use the first note latched for this phrase.
   if(integer(param(3))==1 && !heldNotes.chord.empty())
    arpBase=(float)heldNotes.chord.top();
   else arpBase=(float)sidSeq[(size_t)i].releaseRoot;
   arpBase+=float(v.trackerFine);
  }
  const float chromaticPitch=arpBase+param(25+i)+param(28+i)/100.f+v.bend*param(91+i)
    +mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.arpPitch
    +v.drift*param(13+i)*0.50f;
  const bool fixedPitch=param(346+i)>.5f;
  const float pitch=fixedPitch?liveFixedTonalPitch(param(25+i),param(28+i),mod[(size_t)i]*param(52+i)+pitchMod[(size_t)i]+v.drift*param(13+i)*0.50f,soundTrackerVoice?soundTrackerPitchSmooth[size_t(i)]:0.f):chromaticPitch;
  const auto& tuning=sidLiveTuning(livePitchMemo[size_t(i)],pitch,sampleRateHz,[&]{
   return std::min(sampleRateHz*0.45,440.*std::pow(2.,juce::jlimit(-130.,130.,(double)(pitch-69.)/12.)));
  });
  frequencies[(size_t)i]=tuning[0];increments[(size_t)i]=tuning[1];
  noiseIncrements[(size_t)i]=liveNoiseIncrement(liveNoisePitchMemo[size_t(i)],chromaticPitch,increments[size_t(i)],sampleRateHz,param(313+i),param(316+i)>.5f,!fixedPitch);
  if(panPitchSyncActive[(size_t)i])panPitchCoefficient[(size_t)i]=panPitchMotion[(size_t)i].coefficient();
  if(pingPongEvent[(size_t)i]){
   v.eventPan.begin(nextEventPanDirection);nextEventPanDirection=-nextEventPanDirection;
   // One flip per audible arp grid or cyclical AHDSR Attack. When pitch
   // slides, the side will use the exact SAME glide rate on this sample.
   // When pitch jumps (or remains unchanged), switch immediately.
   if(panPitchMotion[(size_t)i].moving() && panPitchCoefficient[(size_t)i]<1.f)
    v.pingPongPan.advance();
   else v.pingPongPan.advanceAtAttack(param(259+i));
  }
 }

 // Advance all three SID phase accumulators together. This follows the JSFX
 // sub-sample order, including the source-oscillator MSB edges for Ring/Sync.
 const bool hot=ring[0]||ring[1]||ring[2]||sync[0]||sync[1]||sync[2];
 int oversample=1;
 if(hot){const double maxInc=std::max({frequencies[0],frequencies[1],frequencies[2]})/sampleRateHz;
         oversample=2;if(maxInc>0.032)oversample=4;
         if(maxInc>0.065)oversample=8;if(maxInc>0.105)oversample=16;}
 std::array<double,3> widths{};
 for(int i=0;i<3;++i)widths[(size_t)i]=limit(
     0.5f+opSharedParam(31,i)/128.f+pwmMod[(size_t)i]+mod[(size_t)i]*param(55+i),0.f,1.f);
 // Blend noise on the same sample the host changes its Character control,
 // even at low oscillator frequency when neither LFSR clock advances.
 const float noiseCharacter=limit(param(9),0.f,1.f);
 const bool noiseCharacterChanged=noiseCharacter!=noiseCharacterLast;
 noiseCharacterLast=noiseCharacter;
 std::array<double,3> accumulated{};
 const bool direct1x=Path!=SynthParamPath::generic && !hot;
 if(direct1x)accumulated=renderLiveOscillators1x(voices,waveCore,increments,widths,
     noiseCharacter,noiseCharacterChanged,param,[](float value){return integer(value);},livePulseCaches,noiseIncrements);
 else for(int sub=0;sub<oversample;++sub){
  std::array<bool,3> msb{};
  for(int i=0;i<3;++i){
   auto& v=voices[(size_t)i];
   const int next=(i+1)%3;
   const bool phaseActive=v.note>=0||v.amp.stage!=0||
       ((ring[(size_t)next]||sync[(size_t)next]) && voices[(size_t)next].note>=0);
   v.oldPhase=v.phase;
   if(param(100+i)>0.5f){v.phase=0.;continue;}
   if(phaseActive){
    v.phase+=increments[(size_t)i]/oversample;
    if(v.phase>=1.)v.phase-=std::floor(v.phase);
    // The clean noise retains its original 4 updates per oscillator cycle.
    // SID's 23-bit shift register is clocked at the rising edge of phase
    // accumulator bit 19: 16 rises per 24-bit oscillator cycle.
    const double clockDelta=noiseIncrements[(size_t)i]/oversample;
    v.cleanNoiseClock+=clockDelta*4.;
    v.noiseClock+=clockDelta*16.;
    bool updated=false;
    while(v.cleanNoiseClock>=1.){
     v.cleanNoiseClock-=1.;
     v.cleanNoiseSeed=(v.cleanNoiseSeed*1103515245ULL+12345ULL)%2147483647ULL;
     v.cleanNoiseValue=(float)((double)v.cleanNoiseSeed/1073741823.5-1.);
     updated=true;
    }
    // Always advance the SID register, even when Noise Character is zero:
    // automating the blend must never alter its phase or sequence.
    while(v.noiseClock>=1.){
     v.noiseClock-=1.;
     uint32_t sid=(uint32_t)(v.sidNoiseSeed&0x7fffffULL);
     if(sid==0)sid=0x7fffffU;
     const uint32_t feedback=((sid>>17)^(sid>>22))&1U;
     sid=((sid<<1)&0x7fffffU)|feedback;
     v.sidNoiseSeed=sid;
     const int dac=((sid>>22)&1U)*128+((sid>>20)&1U)*64+
       ((sid>>16)&1U)*32+((sid>>13)&1U)*16+
       ((sid>>11)&1U)*8+((sid>>7)&1U)*4+
       ((sid>>4)&1U)*2+((sid>>2)&1U);
     v.sidNoiseValue=(float)(dac/127.5-1.);
     updated=true;
    }
    if(updated || (noiseCharacterChanged && sub==0))
     v.noise=v.cleanNoiseValue*(1.f-noiseCharacter)+v.sidNoiseValue*noiseCharacter;
   }
   msb[(size_t)i]=(v.oldPhase<0.5 && v.phase>=0.5);
  }
  for(int i=0;i<3;++i)if(sync[(size_t)i] && msb[(size_t)((i+2)%3)])
    voices[(size_t)i].phase=0.;
  for(int i=0;i<3;++i){
   const auto& v=voices[(size_t)i];
   if((v.note<0 && v.amp.stage==0) || param(100+i)>0.5f)continue;
   const int source=(i+2)%3;
   int shape=integer(param(22+i));
   if(shape<8&&shape!=3&&param(270+i)>0.5f)shape=sidLiveNoiseWave(shape);
   const int base=SidWaveCore::noiseTonalWave(shape);
   double sample=waveCore.render(base,v.phase,
      increments[(size_t)i]/oversample,widths[(size_t)i],v.noise,
      param(5)>0.5f,ring[(size_t)i],sync[(size_t)i],
      voices[(size_t)source].phase,increments[(size_t)source]/oversample);
   if(shape==3||shape>=8){const auto settings=sidReadNoise([&](int f){return param(sidLiveNoiseFirst+3*f+i);});
    const double noise=settings.transform(v.noise,std::uint32_t(v.sidNoiseSeed)^std::uint32_t(v.cleanNoiseSeed),v.noiseClock);
    sample=shape==3?noise*settings.gain():settings.fuse(sample,noise);
   }
   accumulated[(size_t)i]+=sample;
  }
 }
 for(int i=0;i<3;++i){
  auto& v=voices[(size_t)i];
  double wave=direct1x?accumulated[(size_t)i]:accumulated[(size_t)i]/oversample;
  const int waveGainId=liveWaveVolumeIndex(i,SidWaveCore::noiseTonalWave(integer(param(22+i))));
  if(waveGainId>=0){const double db=param(waveGainId);if(db!=0.)wave*=waveVolumeGain(db);}
  if(hot && (v.note>=0||v.amp.stage!=0)){
   // Exact JSFX aa_energy_comp() coefficient for Ring/Sync / BLEP path.
   const double x=std::min(1.,std::max(0.,increments[(size_t)i]*14.));
   const int shape=SidWaveCore::noiseTonalWave(integer(param(22+i)));
   double bonus=(shape==1||shape==2||shape==6||shape==7)?0.16:0.;
   if(ring[(size_t)i])bonus+=0.28;
   if(sync[(size_t)i])bonus+=0.14;
   double compensation=1.+x*(0.16+bonus);
   if(oversample>=8)compensation*=1.035;
   if(oversample>=16)compensation*=1.025;
   wave*=std::min(1.85,compensation);
  }
  // JSFX uses oscillator * envelope as the previous-sample cross-mod source.
  v.oscPrev=(float)wave*amp[(size_t)i];
  const float level=limit(opSharedParam(16,i)*(1.f+levelMod[(size_t)i]),0.f,2.f);
  oscOut[(size_t)i]=(float)wave*amp[(size_t)i]*level;
  if(songMixActive)oscOut[(size_t)i]*=songMixer[(size_t)i];
  if(songFxModeActive && songFx[(size_t)i].sidechainSource>0){
   const int src=songFx[(size_t)i].sidechainSource-1;
   oscOut[(size_t)i]*=songFx[(size_t)i].duckGain(amp[(size_t)src]);
  }
  // Add a signed L/R alternating offset before the legacy pan clamp;
  // old presets are bit-exact because Ping Pong Pan defaults to zero.
  const float autoAmount=param(296+i),envAmount=param(302+i);
  const float legacyPan=param(19+i)+mod[(size_t)i]*param(49+i)+panMod[(size_t)i]+v.pingPongPan.tick(param(259+i),panPitchCoefficient[(size_t)i]);
  xfade[(size_t)i]=limit((autoAmount!=0.f||envAmount!=0.f)?v.eventPan.tick(autoAmount,param(299+i),envAmount,param(305+i),amp[size_t(i)],v.gate,sampleRateHz):legacyPan,-1.f,1.f);
 }
 float filterInput[2]{},dry[2]{};
 const float inputDb=param(6);
 const float filterInputGain=liveGainMemo[0].get({inputDb},[&]{return gain(inputDb);});
 for(int i=0;i<3;++i){
  const float x=oscOut[(size_t)i];
  // JSFX center pan is unity in BOTH channels. Previous equal-power pan
  // attenuated every centered voice by -3dB and changed the filter drive.
  const float pan=xfade[(size_t)i];
  float l=x*(1.f-std::max(0.f,pan));
  float r=x*(1.f+std::min(0.f,pan));
  if(songFxModeActive)songFx[(size_t)i].process(l,r,l,r,tempoBpm);
  if(param(114+i)>0.5f){filterInput[0]+=l*filterInputGain;filterInput[1]+=r*filterInputGain;}
  else if(i!=2 || param(103)<0.5f){
   dry[0]+=l;dry[1]+=r;
   if constexpr(Path!=SynthParamPath::dual){stems[(size_t)i*2]=l;stems[(size_t)i*2+1]=r;}
  }
 }
 const float keyFollow=(filterKeyNote-60.f)*param(113)*32.f;
 const float filterRegister=limit(param(108)+filterEnv*param(117)+cutoffMod+keyFollow,0.f,2047.f);
 const float filterDb=param(7),masterDb=param(8);
 const float filterGain=liveGainMemo[1].get({filterDb},[&]{return gain(filterDb);});
 const double masterGain=liveGainMemo[2].get({masterDb},[&]{return gain(masterDb);});
 const bool model6581=param(5)>0.5f;
 // JSFX 2.38 normalizes three automatically allocated chord voices, but not
 // single-note or separately addressed MIDI-channel modes.
 const double normTotal=0.0001+(synthChordNormalization(integer(param(3)),dualRenderOwner==this)?3.0:1.0);
 const bool multichannel=param(2)>0.5f;
 const SynthRoutes routes{{integer(param(265)),integer(param(266)),integer(param(267)),integer(param(268))}};
 if(lastSynthRoutes!=routes || lastSynthLegacy!=multichannel){
  if(lastSynthRoutes[0]>=0)for(auto& stage:outputStages)stage.reset();
  lastSynthRoutes=routes;lastSynthLegacy=multichannel;
 }
 const auto filterPair=processFilterPair(filterInput,filterRegister,resMod);
 if constexpr(Path!=SynthParamPath::generic){
  if(Path==SynthParamPath::dual || synthMainOnly(multichannel,routes)){
   left=synthMainOutput(dry[0],filterPair[0]*filterGain,normTotal,model6581,masterGain,outputStages[0]);
   right=synthMainOutput(dry[1],filterPair[1]*filterGain,normTotal,model6581,masterGain,outputStages[1]);
   return true; // buffer already cleared; stems are scratch, not auxiliary audio
  }
 }
 if(!multichannel){
  std::array<float,8> sources{};
  std::copy_n(stems.begin(),6,sources.begin());
  for(int ch=0;ch<2;++ch)sources[6+ch]=filterPair[size_t(ch)]*filterGain;
  const auto routed=synthBusMix(routes,sources);
  stems.fill(0.f);
  for(int bus=0;bus<7;++bus){
   if(!routed.assigned[bus])continue;
   for(int ch=0;ch<2;++ch){
    double mix=(routed.dry[bus][ch]*(model6581?1.122018454:1.0)+routed.filtered[bus][ch])/normTotal;
    if(model6581){const double dirty=SidOutputStage::softclip(mix*1.006)/1.006;mix=mix*0.88+dirty*0.12;}
    const float out=(float)(outputStages[(size_t)(2*bus+ch)].process(mix,model6581)*masterGain);
    if(bus==0){if(ch==0)left=out;else right=out;}
    else stems[(size_t)(2*(bus-1)+ch)]=out;
   }
  }
  return false;
 }
 // Explicit legacy mode preserves the original duplicated stem routing.
 for(int ch=0;ch<2;++ch){
  const float filtered=filterPair[size_t(ch)]*filterGain;
  double mix=(dry[ch]*(model6581?1.122018454:1.0)+filtered)/normTotal;
  // The JSFX post-mix 6581 parallel rounding precedes the analogue output amp.
  if(model6581){
   const double dirty=SidOutputStage::softclip(mix*1.006)/1.006;
   mix=mix*0.88+dirty*0.12;
  }
  const float out=(float)(outputStages[(size_t)ch].process(mix,model6581)*masterGain);
  if(ch==0)left=out;else right=out;
  if(multichannel){
   // Same independent analogue stages as JSFX v2.38 multichannel mode.
   for(int i=0;i<3;++i){
    const int slot=2+2*i+ch;
    const double stem=stems[(size_t)(2*i+ch)]/normTotal;
    stems[(size_t)(2*i+ch)]=(float)(outputStages[(size_t)slot].process(stem,model6581)*masterGain);
   }
   const double filterStem=filtered/normTotal;
   stems[(size_t)(6+ch)]=(float)(outputStages[(size_t)(8+ch)].process(filterStem,model6581)*masterGain);
  }
 }
 return false;
}
void BiscotProcessor::advanceIdleLfos(int samples) noexcept {
 for(int i=0;i<3;++i){
  const int b=122+i*23;
  // Only free, non-one-shot clocks advance during silence.
  if(param(b)<0.5f && !(param(b+7)>0.5f))
   SidIdleSleep::advanceFreeClock(lfos[(size_t)i],samples,tempoBpm,param(b+1),sampleRateHz,true,false);
 }
}
void BiscotProcessor::trackerSetOverride(int index,float value) noexcept {
 if(index<0 || index>=(int)trackerOverrideValues.size())return;
 trackerOverrideValues[(size_t)index].store(value,std::memory_order_relaxed);
 trackerOverrideMask[(size_t)index].store(true,std::memory_order_relaxed);
 trackerOverridesEnabled.store(true,std::memory_order_relaxed);
}
void BiscotProcessor::trackerClearOverrides() noexcept {
 trackerOverridesEnabled.store(false,std::memory_order_relaxed);
 for(auto& a:trackerOverrideMask)a.store(false,std::memory_order_relaxed);
}
void BiscotProcessor::requestTrackerStart(int step,bool audition) noexcept {
 trackerRequested.store((audition?2049:1)+juce::jlimit(0,1023,step),std::memory_order_release);
}
void BiscotProcessor::requestTrackerPause() noexcept {trackerRequested.store(-2,std::memory_order_release);}
void BiscotProcessor::requestTrackerStop() noexcept {trackerRequested.store(-1,std::memory_order_release);}
bool BiscotProcessor::requestLibraryPatternPreview(const TrackerPattern& source,int start,int count){
 // Never replace a complete user-started Pattern or Song transport.
 if(trackerPlaybackStatus.load(std::memory_order_acquire)==1 ||
    songPlaybackStatus.load(std::memory_order_acquire)==1)return false;
 auto snapshot=std::make_shared<const TrackerPlayablePattern>(compileTrackerPattern(source));
 start=juce::jlimit(0,snapshot->length-1,start);
 trackerLibraryPlayable.store(std::move(snapshot),std::memory_order_release);
 trackerLibraryPreviewSteps.store(juce::jlimit(0,1024,count),std::memory_order_release);
 trackerRequested.store(3073+start,std::memory_order_release);
 return true;
}
void BiscotProcessor::trackerReleaseMono() noexcept {
 for(int i=trackerTransport.activeSubCount-1;i>=0;--i)
  onMidi(juce::MidiMessage::noteOff(1,trackerTransport.activeSubNotes[(size_t)i]));
 trackerTransport.activeSubCount=0;
 if(trackerTransport.activeNote>=0){
  onMidi(juce::MidiMessage::noteOff(1,trackerTransport.activeNote));
  trackerTransport.activeNote=-1;
 }
}
void BiscotProcessor::trackerReleaseNote() noexcept {
 trackerReleaseMono();
 for(int op=0;op<3;++op){const int old=trackerPolyPreviewNotes[size_t(op)];if(old>=0)onMidi(juce::MidiMessage::noteOff(op+1,old));}
 trackerPolyPreview={};trackerPolyPreviewNotes.fill(-1);trackerPolyPreviewMask.store(0,std::memory_order_relaxed);
}
void BiscotProcessor::trackerSyncPolyPreview() noexcept {
 unsigned mask=0;for(int op=0;op<3;++op)if(trackerPolyPreview[size_t(op)].claimed)mask|=1u<<op;
 // Keep the old arp bypass for releasing the previous chord; activate the
 // new one before the first Note On, restore it once the gate is closed.
 trackerPolyPreviewMask.fetch_or(mask,std::memory_order_relaxed);
 for(int op=0;op<3;++op){auto& st=trackerPolyPreview[size_t(op)];auto& old=trackerPolyPreviewNotes[size_t(op)];
  st.expire();const int desired=st.gate?st.note:-1;
  if(old!=desired){
   if(old>=0&&desired>=0&&param(10+op)>.5f){onMidi(juce::MidiMessage::noteOn(op+1,desired,static_cast<uint8_t>(100)));onMidi(juce::MidiMessage::noteOff(op+1,old));}
   else{if(old>=0)onMidi(juce::MidiMessage::noteOff(op+1,old));if(desired>=0)onMidi(juce::MidiMessage::noteOn(op+1,desired,static_cast<uint8_t>(100)));}
   old=desired;
  }
  if(st.gate)voices[size_t(op)].trackerFine=st.fineTranspose;
  st.advance();
 }
 trackerPolyPreviewMask.store(mask,std::memory_order_relaxed);
}
void BiscotProcessor::trackerPreviewValue(const TrackerPlayableRow& row,int index,float value) noexcept {
 if(!row.poly){trackerSetOverride(index,value);return;}
 if(trackerSongSharedResource(index)>=0){trackerSetOverride(index,value);return;}
 for(int op=0;op<3;++op)if(row.polyVoices[size_t(op)].claims()){
  const int mapped=soundTrackerOperatorParameter(index,op);if(mapped>=0)trackerSetOverride(mapped,value);
 }
}
void BiscotProcessor::trackerApplyStep(const TrackerPlayableRow& row,double transpose,double samples){
 // Lua stores ordered commands: OP, then Filter, then LFO. These dynamic
 // overrides are private to the audio thread, never written into APVTS.
 for(const auto& a:row.automation){
  // A carried Curve must resume at its correct fractional value when a
  // Pattern starts in the middle (Space from the editing cursor).
  trackerPreviewValue(row,a.synthIndex,(float)trackerCurveAt(a,trackerTransport.currentStep,0.0));
 }
 // Preview Pattern's generic OP maps to Op1, as in the old Tracker JSFX.
 // Don't change the user's saved MIDI Mode or the sound outside playback.
 trackerSetOverride(3,2.f);
 if(row.poly){
  const int oldMono=trackerTransport.activeNote;
  if(row.polyVoices[0].claims())trackerReleaseMono();
  for(int op=0;op<3;++op)trackerPolyPreview[size_t(op)].begin(&row.polyVoices[size_t(op)],transpose,samples,op==0?oldMono:voices[size_t(op)].note);
  lfoUsedCached=determineUsedLfos([this](int index){return param(index);});return;
 }
 // Clear only the chord overlay, not the normal Pattern gate. Do it before
 // a new mono Note On so identical pitches never remove its fresh hold.
 for(auto& st:trackerPolyPreview)st.begin(nullptr,0,0);
 if(trackerPolyPreviewMask.load(std::memory_order_relaxed))trackerSyncPolyPreview();
 if(row.pause){trackerReleaseMono();return;}
 if(row.note>=0){
  trackerReleaseMono();
  const double pitch=std::clamp(row.note+transpose,0.,127.);const int note=int(std::lround(pitch));
  onMidi(juce::MidiMessage::noteOn(1,note,static_cast<uint8_t>(100)));
  trackerTransport.activeNote=note;trackerTransport.lastNote=note;
  // The JSFX adds Sub Notes to the SAME operator arp pool without reattacking
  // the envelope (arp mode is required in this step).
  for(int sub:row.subNotes){
   const int n=int(std::lround(std::clamp(sub+transpose,0.,127.)));
   onMidi(juce::MidiMessage::noteOn(1,n,static_cast<uint8_t>(100)));
   trackerTransport.activeSubNotes[(size_t)trackerTransport.activeSubCount++]=n;
  }
  voices[0].trackerFine=pitch-note;
 }
 // A blank step must not rearm the preceding note's gate. The original
 // JSFX only schedules a gate for Note, or an explicitly written Gate cell.
 if(trackerTransport.activeNote>=0 && (row.note>=0 || row.gateExplicit))
  trackerTransport.gateFor(samples*row.gate,row.holdIntoNext);
 // A newly reached step may activate an LFO that was previously unused.
 lfoUsedCached=determineUsedLfos([this](int index){return param(index);});
}
// Launch note mappings without touching the message-thread editable bank.
// A mapped Note Off ends the performance; the trigger itself never sounds.
bool BiscotProcessor::handleTrackerExternalMidi(const juce::MidiMessage& m) noexcept {
 if(trackerStepRecording.load(std::memory_order_acquire)){
  if(m.isAllNotesOff() || m.isAllSoundOff())return false;
  if(m.isNoteOn())trackerMidiQueue.push({0,m.getNoteNumber()});
  else if(m.isController() && m.getControllerNumber()==64)
   trackerMidiQueue.push({m.getControllerValue()>=64?1:2,0});
  return true; // isolate recording keyboard from live synth and from mapped triggers
 }
 if(!m.isNoteOn() && !m.isNoteOff())return false;
 const int note=m.getNoteNumber();
 if(note<0||note>=128)return false;
 // Lua priority: a Song MIDI note wins over a Pattern assigned to the same key.
 const auto songMap=songMidiMap.load(std::memory_order_acquire);
 if(m.isNoteOff() && songMidiTriggerNote==note){
  songStopAudio(false);songMidiTriggerNote=-1;return true;
 }
 if(songMap && songMap->atNote[(size_t)note]){
  if(m.isNoteOff())return true;
  trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;
  trackerPlaybackStatus.store(0,std::memory_order_relaxed);
  songStopAudio(false);
  hostSongPlaying=false; // direct MIDI trigger takes ownership
  trackerClearOverrides();
  songChainSnapshot=songChainMap.load(std::memory_order_acquire);
  for(auto& fx:songFx)fx.resetSidechain();
  songBegin(songMap->atNote[(size_t)note],0);
  songMidiTriggerNote=note;
  return true;
 }
 if(m.isNoteOff()){
  if(trackerMidiTriggerNote==note){
   trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;
   trackerClearOverrides();
   trackerPlaybackStatus.store(0,std::memory_order_relaxed);
   trackerMidiTriggerNote=-1;
   trackerOverrideMask[3].store(false,std::memory_order_relaxed);
   return true;
  }
  // The JSFX consumes Note Off messages for any assigned note, even when
  // that note is not the current trigger.
  const auto mapping=trackerMidiMap.load(std::memory_order_acquire);
  return songTransport.running || (mapping && bool(mapping->atNote[(size_t)note]));
 }
 const auto mapping=trackerMidiMap.load(std::memory_order_acquire);
 if(!mapping || !mapping->atNote[(size_t)note]){
  if(songTransport.running)return true; // the Song owns all three operator channels
  if(!trackerTransport.running){trackerReleaseArpActive=false;trackerClearOverrides();songMixActive=false;}
  return false;
 }
 if(songTransport.running)songStopAudio(false);
 songMixActive=false;
 songMidiTriggerNote=-1;
 trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;
 trackerClearOverrides();
 trackerPlaybackSnapshot=mapping->atNote[(size_t)note];
 trackerTransport.start(0,*trackerPlaybackSnapshot,false);
 trackerPlaybackStatus.store(1,std::memory_order_relaxed);
 trackerMidiTriggerNote=note;
 return true;
}
void BiscotProcessor::trackerReleaseArpTick() noexcept {
 if(!trackerReleaseArpActive || !trackerPlaybackSnapshot)return;
 // Stop as soon as Op1 VCA becomes silent: no hidden long-running work in idle.
 if(voices[0].amp.stage==0 || --trackerReleaseSamplesRemaining<=0){
  trackerReleaseArpActive=false;trackerClearOverrides();return;
 }
 if(--trackerReleaseStepRemain>0)return;
 const auto& p=*trackerPlaybackSnapshot;
 if(p.rows.empty()){trackerReleaseArpActive=false;return;}
 if(trackerReleaseStep >=p.length)trackerReleaseStep=0;
 trackerReleaseLastNote=trackerReleaseArpNote(p,trackerReleaseStep,trackerReleaseLastNote);
 ++trackerReleaseStep;
 trackerReleaseStepRemain=trackerReleaseStepSamples;
 if(trackerReleaseLastNote>=0){
  // Pitch-only legato: keep the VCA in Release. Never send Note On.
  auto& v=voices[0];
  const double pitch=std::clamp(trackerReleaseLastNote+trackerReleaseTranspose,0.,127.);v.note=int(std::lround(pitch));v.trackerFine=pitch-v.note;v.noteSmooth=pitch;
 }
}
void BiscotProcessor::trackerRunCurveEvents(const TrackerPlayableRow& row) noexcept {
 // Segment events are sample accurate, but when multiple events land on the
 // same sample only the final value matters. Collapse them to one atomic write
 // (important at high BPM / 1024-point Curve Resolution).
 const double elapsed=trackerTransport.stepLength-trackerTransport.stepRemaining-1.;
 bool anyChanged=false;
 for(const int index:row.curveIndices){
  const auto& a=row.automation[(size_t)index];
  int& next=trackerCurveNextSegments[(size_t)index];
  const int end=a.segments();
  const int due=trackerCurveDueSegment(trackerTransport.stepLength,elapsed,end);
  if(due<next)continue;
  trackerPreviewValue(row,a.synthIndex,(float)trackerCurveEventValue(a,trackerTransport.currentStep,due));
  next=due+1;
  anyChanged=true;
 }
 // Curves can activate previously unused LFO depth/routing at mid-step.
 if(anyChanged)lfoUsedCached=determineUsedLfos([this](int index){return param(index);});
}
void BiscotProcessor::requestSongStart(int row) noexcept {
 if(sidTransportBlocksSong())return;
 songRequested.store(1+juce::jlimit(0,4095,row),std::memory_order_release);
}
void BiscotProcessor::requestSongPause() noexcept {if(sidTransportBlocksSong())return;songRequested.store(-2,std::memory_order_release);}
void BiscotProcessor::requestSongStop() noexcept {songRequested.store(-1,std::memory_order_release);}
bool BiscotProcessor::requestLibrarySongPreview(const TrackerSong& song,int slot,
 const TrackerPatternBank& patterns,const TrackerSongBank& sourceSongs,int divisions){
 // No mutable library banks are accessed from the audio thread.
 if(sidTransportBlocksSong())return false;
 if(songPlaybackStatus.load(std::memory_order_acquire)==1 ||
    trackerPlaybackStatus.load(std::memory_order_acquire)==1)return false;
 auto chain=std::make_shared<const TrackerSongChainMap>(compileTrackerSongChainMap(sourceSongs,patterns));
 // For a single-Song file, the original slot has already been established by
 // the parser. For an all-Song file, every existing slot is in this graph.
 std::shared_ptr<const TrackerPlayableSong> playable;
 if(slot>=0 && slot<100)playable=chain->byNumber[(size_t)slot];
 if(!playable)playable=compileTrackerSongLibraryPreview(compileTrackerSong(song,slot,patterns),divisions);
 if(!playable)return false;
 songLibraryChainMap.store(std::move(chain),std::memory_order_release);
 songPreviewPlayable.store(std::move(playable),std::memory_order_release);
 songLibraryPreviewDivisions.store(juce::jlimit(0,1024,divisions),std::memory_order_release);
 songRequested.store(-4,std::memory_order_release);
 return true;
}
void BiscotProcessor::requestSongPreview(int lane,int row,int steps){
 // Never interrupt a full Song transport with a navigation preview.
 if(sidTransportBlocksSong())return;
 if(songPlaybackStatus.load(std::memory_order_acquire)==1)return;
 const auto live=songPlayable.load(std::memory_order_acquire);
 if(!live)return;
 const auto preview=compileTrackerSongRowPreview(*live,lane,row,steps);
 if(!preview)return;
 songPreviewPlayable.store(preview,std::memory_order_release);
 songRequested.store(-3,std::memory_order_release);
}
void BiscotProcessor::songBegin(const std::shared_ptr<const TrackerPlayableSong>& playable,int startRow) noexcept {
 if(!playable)return;
 songPlaybackSnapshot=playable;
 songPendingEndSong.store(-1,std::memory_order_release);
 songTransport.start(startRow,*playable);
 songMixer=playable->mixer;songMixActive=true;
 songMixerLastRevision=songMixerRevision.load(std::memory_order_acquire);
 songFilterPreference=playable->filterOwner;
 songLfoPreferences=playable->lfoOwners;
 songFilterOwner=songFilterPreference;songLfoOwners=songLfoPreferences;
 songFilterMask=playable->filterMask;
 for(int op=0;op<3;++op)trackerSetOverride(114+op,(songFilterMask&(1<<op))?1.f:0.f);
 songFxModeActive=true;
 songPlayingNumber.store(playable->songNumber,std::memory_order_relaxed);
 songPlaybackStatus.store(1,std::memory_order_relaxed);
 for(auto& x:songAudibleRows)x.store(-1,std::memory_order_relaxed);
 idleSleep.wake();
}
bool BiscotProcessor::songChainNext() noexcept {
 if(!songPlaybackSnapshot || !songChainSnapshot)return false;
 // F2 can change Song End while the Song is already sounding. An immutable
 // playback snapshot may therefore carry the old target; use the newest
 // message-thread publication at the chain boundary, never read the UI bank.
 const int current=songPlaybackSnapshot->songNumber;
 const int liveId=songPendingEndSong.load(std::memory_order_acquire);
 const int next=!songLibraryPreviewRunning && liveId==current
  ?songPendingEndValue.load(std::memory_order_relaxed):songPlaybackSnapshot->songEnd;
 if(next<0||next>=100)return false;
 // Preview chains refer ONLY to Songs from the previewed file. Never read a
 // newly edited live Song, or follow an absent link into the current project.
 if(!songLibraryPreviewRunning)
  if(auto newer=songChainMap.load(std::memory_order_acquire))songChainSnapshot=std::move(newer);
 const auto& target=songChainSnapshot->byNumber[(size_t)next];
 if(!target)return false; // deliberately never guess an absent Song's contents
 // End -> next Song is a timeline transition, not a full DSP reset.
 // Keep oscillator/filter/LFO state and any running delay tails.
 for(int lane=0;lane<3;++lane)songReleaseLane(lane);
 songBegin(target,0);
 if(songLibraryPreviewRunning)songPlaybackStatus.store(3,std::memory_order_relaxed);
 return true;
}
void BiscotProcessor::songApplyRowFx(int lane,const TrackerSongRowFx& fx) noexcept {
 const auto apply=[&](int id)->bool{return fx.present[(size_t)id];};
 if(apply(10))songFilterPreference=std::clamp((int)std::lround(fx.value[10]),1,3);
 if(apply(11))songFilterMask=std::clamp((int)std::lround(fx.value[11]),0,7);
 for(int j=0;j<3;++j)if(apply(12+j))
  songLfoPreferences[(size_t)j]=std::clamp((int)std::lround(fx.value[(size_t)(12+j)]),1,3);
 if(apply(11))for(int op=0;op<3;++op)
  trackerSetOverride(114+op,(songFilterMask&(1<<op))?1.f:0.f);
 // Sidechain and Delay are independent of the presence of a Pattern in the row.
 // Each explicitly written control updates that lane's persistent FX state.
 songFx[(size_t)lane].setRow(fx);
}
void BiscotProcessor::songResolveResources(const TrackerSongTick& tick) noexcept {
 std::array<int,4> claimantMask{};
 for(int lane=0;lane<3;++lane){
  const TrackerSongClip* clip=tick.lanes[(size_t)lane].clip;
  const auto& transport=songTransport.lanes[(size_t)lane];
  if(!clip && !transport.done && transport.currentPatternStep>=0 &&
      transport.audibleClipIndex>=0 && songPlaybackSnapshot &&
      transport.audibleClipIndex<(int)songPlaybackSnapshot->clips[(size_t)lane].size())
   clip=&songPlaybackSnapshot->clips[(size_t)lane][(size_t)transport.audibleClipIndex];
  if(!clip)continue;
  for(int resource=0;resource<4;++resource)
   if(clip->resourceFlags&(1<<resource))claimantMask[(size_t)resource]|=1<<lane;
 }
 songFilterOwner=trackerSongResolveOwner(claimantMask[0],songFilterPreference);
 for(int j=0;j<3;++j)
  songLfoOwners[(size_t)j]=trackerSongResolveOwner(claimantMask[(size_t)(j+1)],songLfoPreferences[(size_t)j]);
}
void BiscotProcessor::songReleaseLane(int lane) noexcept {
 const int channel=lane+1;
 for(int i=songActiveSubCount[(size_t)lane]-1;i>=0;--i)
  onMidi(juce::MidiMessage::noteOff(channel,songActiveSubs[(size_t)lane][(size_t)i]));
 songActiveSubCount[(size_t)lane]=0;
 if(songActiveNotes[(size_t)lane]>=0){
  onMidi(juce::MidiMessage::noteOff(channel,songActiveNotes[(size_t)lane]));
  songActiveNotes[(size_t)lane]=-1;
 }
}
void BiscotProcessor::songStopAudio(bool pause) noexcept {
 songLibraryPreviewRunning=false;
 songLibraryPreviewSamplesLeft=-1.;
 for(int lane=0;lane<3;++lane)songReleaseLane(lane);
 songTransport.stop();
 // Keep Song mixer and timbre throughout the natural VCA release tail.
 // Clearing either here creates an audible gain or filter discontinuity.
 songPlaybackStatus.store(pause?2:0,std::memory_order_relaxed);
 songPlayingNumber.store(-1,std::memory_order_relaxed);
}
int BiscotProcessor::songMapSlider(int idx,int lane,const TrackerSongClip&) const noexcept {
 if(idx>=349&&idx<370)return (idx-349)%3==0?idx+lane:-1;
 if(idx==313||idx==316||idx==346||(idx>=319&&idx<=345&&(idx-319)%3==0))return idx+lane;
 if(idx<0||idx>=262)return -1;
 // Song Patterns use the generic Op1 columns, never the stored live MIDI mode.
 if(idx>=10&&idx<=102){return ((idx-10)%3)==0?idx+lane:-1;}
 // Routing is controlled exclusively by Song Filter Operators, not the Pattern.
 if(idx>=114&&idx<=116)return -1;
 if(idx>=249&&idx<=251)return idx==249?idx+lane:-1; // VCA Hold follows OP lane
 if(idx>=252&&idx<=254)return idx==252?idx+lane:-1; // Mod Hold follows OP lane
 if(idx==255)return songFilterOwner==lane+1?idx:-1; // shared filter
 if(idx>=256&&idx<=258)return idx==256?idx+lane:-1; // per-OP AHDSR Trigger
 if(idx>=259&&idx<=261)return idx==259?idx+lane:-1; // per-OP Ping Pong Pan
 if(idx==6||idx==7||(idx>=108&&idx<=121))return songFilterOwner==lane+1?idx:-1;
 // The three LFO wave generators are shared; depths belong to individual OPs.
 for(int j=0;j<3;++j){
  const int base=122+j*23;
  if(idx>=base&&idx<=base+10)return songLfoOwners[(size_t)j]==lane+1?idx:-1;
  if(idx>=base+11&&idx<=base+22){
   const int offset=idx-(base+11);
   return offset%3==0?idx+lane:-1;
  }
 }
 if(idx>=231&&idx<=233)return songLfoOwners[(size_t)(idx-231)]==lane+1?idx:-1;
 if(idx>=234&&idx<=248)return songLfoOwners[(size_t)((idx-234)/5)]==lane+1?idx:-1;
 return idx;
}
void BiscotProcessor::songApplyStep(int lane,const TrackerSongLaneTick& e) noexcept {
 if(!e.clip||e.patternStep<0)return;
 const auto& clip=*e.clip;
 const auto& row=clip.pattern->rows[(size_t)e.patternStep];
 if(e.clipStarted){
  for(const auto& [index,value]:clip.initialParams){
   const int mapped=songMapSlider(index,lane,clip);
   if(mapped>=0)trackerSetOverride(mapped,value);
  }
 }
 songAudibleRows[(size_t)lane].store(e.songRow,std::memory_order_relaxed);
 trackerSetOverride(3,2.f); // MIDI channel 1/2/3 routes exactly to Op1/2/3
 trackerSetOverride(230,0.f); // independent OP controls even if preset uses chord master
 trackerSetOverride(10+lane,clip.legato?1.f:0.f);
 for(const auto& a:row.automation){
  const int slider=songMapSlider(a.synthIndex,lane,clip);
  if(slider>=0)trackerSetOverride(slider,(float)trackerCurveAt(a,e.patternStep,0.));
 }
 if(row.pause){songReleaseLane(lane);return;}
 if(row.note>=0){
  const double pitch=std::clamp(row.note+e.transpose,0.,127.);const int note=int(std::lround(pitch));
  if(clip.legato && songActiveNotes[(size_t)lane]==note){
   // Identical-pitch legato must not push a duplicate hidden MIDI hold.
   for(int i=songActiveSubCount[(size_t)lane]-1;i>=0;--i)
    onMidi(juce::MidiMessage::noteOff(lane+1,songActiveSubs[(size_t)lane][(size_t)i]));
   songActiveSubCount[(size_t)lane]=0;
  }else if(clip.legato && songActiveNotes[(size_t)lane]>=0){
   // New voice joins the held stack before the old one leaves: no ADSR reattack.
   onMidi(juce::MidiMessage::noteOn(lane+1,note,static_cast<uint8_t>(100)));
   songReleaseLane(lane);
   songActiveNotes[(size_t)lane]=note;
  }else{
   songReleaseLane(lane);
   onMidi(juce::MidiMessage::noteOn(lane+1,note,static_cast<uint8_t>(100)));
   songActiveNotes[(size_t)lane]=note;
  }
  for(int sub:row.subNotes){
   if(songActiveSubCount[(size_t)lane]>=15)break;
   const int n=int(std::lround(std::clamp(sub+e.transpose,0.,127.)));
   onMidi(juce::MidiMessage::noteOn(lane+1,n,static_cast<uint8_t>(100)));
   songActiveSubs[(size_t)lane][(size_t)songActiveSubCount[(size_t)lane]++]=n;
  }
  voices[size_t(lane)].trackerFine=pitch-note;
 }
 if(songActiveNotes[(size_t)lane]>=0&&(row.note>=0||row.gateExplicit)){
  auto& state=songTransport.lanes[(size_t)lane];
  state.gateRemaining=row.holdIntoNext?-1:std::max(1.,e.duration*row.gate);
 }
 songCurveNext[(size_t)lane].fill(1);
 lfoUsedCached=determineUsedLfos([this](int i){return param(i);});
}
void BiscotProcessor::songRunCurves(int lane,const TrackerSongClip& clip,int step) noexcept {
 const auto& row=clip.pattern->rows[(size_t)step];
 const auto& state=songTransport.lanes[(size_t)lane];
 const double elapsed=state.stepDuration-state.remaining-1.;
 bool changed=false;
 for(const int index:row.curveIndices){
  if(index<0||index>=(int)songCurveNext[(size_t)lane].size())continue;
  const auto& a=row.automation[(size_t)index];
  const int due=trackerCurveDueSegment(state.stepDuration,elapsed,a.segments());
  auto& next=songCurveNext[(size_t)lane][(size_t)index];
  if(due<next)continue;
  const int idx=songMapSlider(a.synthIndex,lane,clip);
  if(idx>=0){trackerSetOverride(idx,(float)trackerCurveEventValue(a,step,due));changed=true;}
  next=due+1;
 }
 if(changed)lfoUsedCached=determineUsedLfos([this](int i){return param(i);});
}
void BiscotProcessor::enterColdIdle() noexcept {
 // A transition occurs ONLY after the last VCA is idle and the output is
 // already below -100 dBFS. Clear histories once, never during the Release.
 for(auto& f:filters)f.reset();
 for(auto& f:residFilters)f.reset();
 for(auto& stage:outputStages)stage.reset();
 for(int i=0;i<3;++i){
  auto& v=voices[(size_t)i];
  v.note=-1;v.noteSmooth=-1;v.trackerFine=0.;v.phase=v.oldPhase=0.;
  v.noiseClock=0.;v.cleanNoiseClock=0.;v.noise=0.f;v.cleanNoiseValue=0.f;v.sidNoiseValue=0.f;v.oscPrev=0.f;v.arpPitch=0.f;
  v.arpPhase=0.;v.arpStep=0;v.gate=false;v.pedalLatched=false;
  v.amp={};v.mod={};v.quantizedArp.reset();
  sidSeq[(size_t)i].clearAll();
 }
 filterEnvelope={};
 arpReleaseCounts.fill(0);
 if(!trackerTransport.running&&!songTransport.running){
  if(!soundTrackerKeepOverrides){trackerClearOverrides();soundTrackerOverrideOwner.fill(-1);for(auto& lane:soundTrackerLanes)lane.overrideMask.fill(false);}songMixActive=false;
  songFxModeActive=false;
  for(auto& fx:songFx)fx.clearDelay();
 }
 // Never zero free LFO phases: restarting one would desynchronize BPM-based
 // modulations whenever a song inserts a rest.
}
int BiscotProcessor::requestedSoundTrackerMode() const noexcept{
 if(fragmentSynthMode())return 0;
 return dualSidEnabled()?((param(soundTrackerDualMode)>.5f?2:0)|(param(soundTrackerDualMode2)>.5f?4:0)):(param(soundTrackerSingleMode)>.5f?1:0);
}
void BiscotProcessor::prepareSoundTrackerMode(int mode){
 if(soundTrackerActiveMode==mode)return;
 if(soundTrackerActiveMode)clearSoundTrackerEngine();
 if(!mode)return;
 soundTrackerActiveMode=mode;clearSoundTrackerPoly();
 for(auto& lane:soundTrackerLanes){lane.keys.clear();lane.clock.stop();lane.direct=false;lane.pitchTarget=0.f;lane.subNotes.fill(false);lane.overrideMask.fill(false);lane.resourceFlags=0;}
 soundTrackerOverrideOwner.fill(-1);soundTrackerOwners.fill(0);
 withSoundTrackerContext([](BiscotProcessor& e){
  e.soundTrackerInternalMode=0;e.soundTrackerKeepOverrides=false;
  e.onMidi(juce::MidiMessage::allSoundOff(1));e.enterColdIdle();e.idleSleep.reset();e.arpPoolCache.invalidate();
  e.soundTrackerVoice=true;e.soundTrackerPitchSmooth.fill(0.f);
 });
}
void BiscotProcessor::clearSoundTracker() noexcept{
 clearSoundTrackerEngine();
 if(dualEngine)dualEngine->clearSoundTrackerEngine();
}
void BiscotProcessor::clearSoundTrackerEngine() noexcept{
 if(!soundTrackerActiveMode)return;
 clearSoundTrackerPoly();
 for(auto& lane:soundTrackerLanes){lane.clock.stop();lane.keys.clear();lane.direct=false;lane.pitchTarget=0.f;lane.subNotes.fill(false);lane.overrideMask.fill(false);lane.resourceFlags=0;}
 soundTrackerOverrideOwner.fill(-1);soundTrackerOwners.fill(0);
 withSoundTrackerContext([](BiscotProcessor& e){
  e.soundTrackerInternalMode=0;e.soundTrackerKeepOverrides=false;
  e.onMidi(juce::MidiMessage::allSoundOff(1));e.soundTrackerVoice=false;
  e.enterColdIdle();e.idleSleep.reset();e.arpPoolCache.invalidate();e.soundTrackerPitchSmooth.fill(0.f);
 });
 soundTrackerActiveMode=0;
}
void BiscotProcessor::releaseSoundTrackerNotes(int op) noexcept{
 auto& lane=soundTrackerLanes[size_t(op)];auto& t=lane.clock.transport;
 if(t.activeNote<0&&t.activeSubCount==0)return;
 withSoundTrackerContext([&](BiscotProcessor& e){
  e.soundTrackerInternalMode=2;
  for(int n=t.activeSubCount-1;n>=0;--n)if(lane.subNotes[size_t(n)])
   e.onMidi(juce::MidiMessage::noteOff(op+1,t.activeSubNotes[size_t(n)]));
  lane.subNotes.fill(false);
  if(t.activeNote>=0)e.onMidi(juce::MidiMessage::noteOff(op+1,t.activeNote));
  e.soundTrackerInternalMode=0;
 });
 t.activeSubCount=0;t.activeNote=-1;updateSoundTrackerFilterKey();
}
void BiscotProcessor::stopSoundTrackerPhrase(int op) noexcept{
 releaseSoundTrackerNotes(op);auto& stopped=soundTrackerLanes[size_t(op)];stopped.clock.stop();
 if(stopped.polyRow){stopped.polyRow=nullptr;stopped.poly={};soundPolySources&=~(1u<<op);soundPolyDirty=true;}
 soundTrackerKeepOverrides=soundTrackerRunning();
 resolveSoundTrackerResources();
 if(!soundTrackerKeepOverrides&&idleSleep.asleep){trackerClearOverrides();soundTrackerOverrideOwner.fill(-1);for(auto& lane:soundTrackerLanes)lane.overrideMask.fill(false);}
}
void BiscotProcessor::clearSoundTrackerLaneOverrides(int op) noexcept{
 // A retrigger must not clear another operator's active automation.
 auto& lane=soundTrackerLanes[size_t(op)];
 lane.overrideMask.fill(false);
 for(size_t i=0;i<soundTrackerOverrideOwner.size();++i)if(soundTrackerOverrideOwner[i]==op){
  soundTrackerOverrideOwner[i]=-1;
  const int resource=trackerSongSharedResource(int(i));
  for(int other=0;other<3;++other){if(resource>=0&&other!=soundTrackerOwners[size_t(resource)])continue;const auto& source=soundTrackerLanes[size_t(other)];
   if(source.overrideMask[i]){soundTrackerOverrideOwner[i]=other;trackerSetOverride(int(i),source.overrideValues[i]);break;}
  }
  if(soundTrackerOverrideOwner[i]<0)trackerOverrideMask[i].store(false,std::memory_order_relaxed);
 }
}
void BiscotProcessor::setSoundTrackerLanePitch(int op,bool immediate) noexcept{
 auto& lane=soundTrackerLanes[size_t(op)];
 if(lane.keys.pedal&&!opPedalEnabled(op)&&lane.keys.sustain(false)==SoundTrackerKeys::Action::stop){if(!lane.direct)stopSoundTrackerPhrase(op);return;}
 if(lane.direct)return;
 if(lane.keys.root<0)return;
 const float shift=float(soundTrackerTranspose(lane.keys.root,integer(soundTrackerControl(soundTrackerRoot,op)),soundTrackerControl(soundTrackerTransposeId,op)));
 lane.pitchTarget=shift;if(immediate)soundTrackerPitchSmooth[size_t(op)]=shift;
 updateSoundTrackerFilterKey();
}
void BiscotProcessor::updateSoundTrackerFilterKey() noexcept{
 // Match Song Filter Owner; sequenced notes include the chromatic shift.
 const int op=soundTrackerOwners[0];const auto& lane=soundTrackerLanes[size_t(op)];
 const int src=soundPolyOwner[size_t(op)];
 const int base=src>=0&&!soundPolyBypass?voices[size_t(op)].note:(lane.direct?heldNotes.voices[size_t(op)].top():lane.clock.transport.activeNote);
 if(base>=0)filterKeyNote=std::clamp(base+(src>=0&&!soundPolyBypass?int(soundTrackerLanes[size_t(src)].pitchTarget):(lane.direct?0:int(lane.pitchTarget))),0,127);
}
void BiscotProcessor::setSoundTrackerPitch(bool immediate) noexcept{
 withSoundTrackerContext([&](BiscotProcessor& e){for(int op=0;op<3;++op)e.setSoundTrackerLanePitch(op,immediate);});
}
void BiscotProcessor::advanceSoundTrackerPitch() noexcept{
 for(int op=0;op<3;++op){
  auto& value=soundTrackerPitchSmooth[size_t(op)];const int src=soundPolyOwner[size_t(op)];const float target=soundTrackerLanes[size_t(src>=0?src:op)].pitchTarget;
  if(value==target)continue;
  const float port=opSharedParam(46,op);
  if(port<=0.f)value=target;
  else{
   const double smoothing=livePortamentoMemo[size_t(op)].get({port,sampleRateHz},[&]{return 1.-std::exp(-1./(sampleRateHz*port));});
   value=float(value+(target-value)*smoothing);
   if(std::abs(value-target)<1.e-5f)value=target;
  }
 }
}
void BiscotProcessor::startSoundTrackerPhrase(int op){
 auto& lane=soundTrackerLanes[size_t(op)];const bool wasRunning=lane.clock.transport.running;
 stopSoundTrackerPhrase(op);clearSoundTrackerLaneOverrides(op);
 const auto bank=(soundTrackerParent?soundTrackerParent->soundTrackerBank:soundTrackerBank).load(std::memory_order_acquire);
 const int slot=std::clamp(integer(soundTrackerControl(soundTrackerPattern,op)),0,TrackerPatternBank::maxPatterns-1);
 lane.snapshot=bank?bank->slots[size_t(slot)]:nullptr;
 lane.resourceFlags=bank?bank->resourceFlags[size_t(slot)]:0;
 if(!lane.snapshot)return;
 soundTrackerKeepOverrides=true;setSoundTrackerLanePitch(op,!wasRunning);
 lane.clock.start(*lane.snapshot);lane.curves.fill(1);
 resolveSoundTrackerResources(false);
}
void BiscotProcessor::resolveSoundTrackerResources(bool preserveTail) noexcept{
 if(!soundTrackerActiveMode)return;
 const auto* host=soundTrackerParent?soundTrackerParent:this;
 std::array<int,3> flags{};std::array<int,4> preferred{};
 for(int op=0;op<3;++op){const auto& lane=soundTrackerLanes[size_t(op)];if(lane.clock.transport.running)flags[size_t(op)]=lane.resourceFlags;}
 for(int r=0;r<4;++r)preferred[size_t(r)]=1+integer(host->param(soundTrackerOwnerId(soundTrackerParent!=nullptr,r)));
 auto next=soundTrackerResourceOwners(flags,preferred);
 if(next==soundTrackerOwners)return;
 if(preserveTail&&!soundTrackerRunning()){
  // Retain the final shared settings through the natural release tail.
  bool any=false;for(const auto& lane:soundTrackerLanes)for(bool set:lane.overrideMask)if(set){any=true;break;}
  if(any)return;
 }
 const auto old=soundTrackerOwners;soundTrackerOwners=next;
 for(size_t i=0;i<soundTrackerOverrideOwner.size();++i){
  const int r=trackerSongSharedResource(int(i));if(r<0||next[size_t(r)]==old[size_t(r)])continue;
  const int op=next[size_t(r)];const auto& lane=soundTrackerLanes[size_t(op)];
  if(lane.clock.transport.running&&lane.overrideMask[i]){soundTrackerOverrideOwner[i]=op;trackerSetOverride(int(i),lane.overrideValues[i]);}
  else{soundTrackerOverrideOwner[i]=-1;trackerOverrideMask[i].store(false,std::memory_order_relaxed);}
 }
 withSoundTrackerContext([](BiscotProcessor& e){e.updateSoundTrackerFilterKey();e.lfoUsedCached=determineUsedLfos([&e](int i){return e.param(i);});});
}
void BiscotProcessor::applySoundTrackerValue(int op,int index,float value) noexcept{
 index=soundTrackerOperatorParameter(index,op);
 if(index<0||index>=int(soundTrackerOverrideOwner.size())||(index>=114&&index<=116))return;
 auto& owner=soundTrackerOverrideOwner[size_t(index)];
 auto& lane=soundTrackerLanes[size_t(op)];lane.overrideMask[size_t(index)]=true;lane.overrideValues[size_t(index)]=value;
 // Filter routing belongs to the existing synth Op1/2/3 To Filter controls,
 // just as Song routing is independent from Pattern cells.
 const int resource=trackerSongSharedResource(index);
 if(resource>=0){if(soundTrackerOwners[size_t(resource)]!=op)return;}
 else if(owner>=0&&owner<op)return;
 owner=op;trackerSetOverride(index,value);
}
void BiscotProcessor::clearSoundTrackerPoly() noexcept {
 for(int op=0;op<3;++op)if(soundPolyMask&(1u<<op)){
  voices[size_t(op)]=soundPolyBaseVoice[size_t(op)];sidSeq[size_t(op)]=soundPolyBaseSeq[size_t(op)];arpReleaseCounts[size_t(op)]=soundPolyBaseReleaseCount[size_t(op)];
 }
 soundPolyMask=soundPolySources=0;soundPolyOwner.fill(-1);soundPolyParamMask.fill(false);soundPolyDirty=soundPolyBypass=false;
 for(auto& lane:soundTrackerLanes){lane.polyRow=nullptr;lane.poly={};}
}
void BiscotProcessor::syncSoundTrackerPoly() noexcept {
 std::array<int,3> selected{-1,-1,-1};
 for(int src=0;src<3;++src)if(soundPolySources&(1u<<src)){
  auto& lane=soundTrackerLanes[size_t(src)];
  for(int op=0;op<3;++op){auto& st=lane.poly[size_t(op)];st.expire();
   if(st.claimed&&(selected[size_t(op)]<0||lane.polyOrder>soundTrackerLanes[size_t(selected[size_t(op)])].polyOrder))selected[size_t(op)]=src;
  }
 }
 const unsigned oldMask=soundPolyMask;unsigned mask=0;
 for(int op=0;op<3;++op){const unsigned bit=1u<<op;
  if(selected[size_t(op)]>=0){mask|=bit;if(!(oldMask&bit)){soundPolyBaseVoice[size_t(op)]=voices[size_t(op)];soundPolyBaseSeq[size_t(op)]=sidSeq[size_t(op)];soundPolyBaseReleaseCount[size_t(op)]=arpReleaseCounts[size_t(op)];}}
  else if(oldMask&bit){voices[size_t(op)]=soundPolyBaseVoice[size_t(op)];sidSeq[size_t(op)]=soundPolyBaseSeq[size_t(op)];arpReleaseCounts[size_t(op)]=soundPolyBaseReleaseCount[size_t(op)];}
 }
 const bool rebuild=soundPolyDirty||selected!=soundPolyOwner;
 soundPolyOwner=selected;soundPolyMask=mask;soundPolyDirty=false;
 if(rebuild){
  soundPolyParamMask.fill(false);
  for(int op=0;op<3;++op)if(selected[size_t(op)]>=0){const auto& lane=soundTrackerLanes[size_t(selected[size_t(op)])];
   for(int id=0;id<trackerSynthSlots;++id)if(lane.polyMask[size_t(id)]){
    const int mapped=soundTrackerOperatorParameter(id,op);if(mapped<0||mapped>=trackerSynthSlots||(mapped>=114&&mapped<=116))continue;
    const int resource=trackerSongSharedResource(mapped);if(resource>=0&&soundTrackerOwners[size_t(resource)]!=op)continue;
    soundPolyParamMask[size_t(mapped)]=true;soundPolyParamValues[size_t(mapped)]=lane.polyValues[size_t(id)];
   }
  }
  lfoUsedCached=determineUsedLfos([this](int index){return param(index);});
 }
 for(int op=0;op<3;++op)if(selected[size_t(op)]>=0){
  auto& lane=soundTrackerLanes[size_t(selected[size_t(op)])];const auto& st=lane.poly[size_t(op)];auto& v=voices[size_t(op)];
  if(st.gate){
   if(!v.gate||v.note!=st.note){const bool legato=v.gate&&param(10+op)>.5f;
    v.vel=float(lane.velocity)/127.f;v.eventPan.begin(nextEventPanDirection);nextEventPanDirection=-nextEventPanDirection;
    noteOn(op,st.note,op+1,legato,false);triggerFilterAndLfos(st.note,!legato,op+1);
   }
   v.trackerFine=st.fineTranspose;
  }else if(v.gate){v.gate=false;v.pedalLatched=false;v.amp.noteOff(opSharedParam(43,op),sampleRateHz);v.mod.noteOff(param(73+op),sampleRateHz);}
 }
 if(rebuild||mask)updateSoundTrackerFilterKey();
 // The underlying envelopes continue in time while a physical oscillator is
 // occupied. No hidden oscillator audio is generated or mixed.
 soundPolyBypass=true;
 for(int op=0;op<3;++op)if(mask&(1u<<op)){auto& v=soundPolyBaseVoice[size_t(op)];
  v.amp.tickTrigger(param(256+op)>.5f,v.gate,opSharedParam(34,op),opSharedParam(249,op),opSharedParam(37,op),opSharedParam(40,op),opSharedParam(43,op),sampleRateHz);
  v.mod.tick(param(64+op),param(252+op),param(67+op),param(70+op),param(73+op),sampleRateHz);
 }
 soundPolyBypass=false;
 for(int src=0;src<3;++src)if(soundPolySources&(1u<<src))for(auto& st:soundTrackerLanes[size_t(src)].poly)st.advance();
 if(mask&&std::none_of(voices.begin(),voices.end(),[](const Voice& v){return v.gate||v.pedalLatched;}))filterEnvelope.noteOff(param(121),sampleRateHz);
}
void BiscotProcessor::tickSoundTracker(double hostBpm){
 ++soundPolyClock;
 for(int op=0;op<3;++op)if(soundTrackerLanes[size_t(op)].clock.transport.running)tickSoundTrackerLane(op,hostBpm);
 if(soundPolyMask||soundPolySources||soundPolyDirty)syncSoundTrackerPoly();
}
void BiscotProcessor::tickSoundTrackerLane(int op,double hostBpm){
 auto& lane=soundTrackerLanes[size_t(op)];auto& t=lane.clock.transport;
 if(!t.running||!lane.snapshot)return;
 const auto& pattern=*lane.snapshot;
 const auto event=lane.clock.tickWithControls(pattern,sampleRateHz,[&]{
  return (soundTrackerControl(soundTrackerSync,op)>.5f?hostBpm:double(soundTrackerControl(soundTrackerBpm,op)))*double(soundTrackerControl(soundTrackerSpeed,op))*.01;
 },[&]{return soundTrackerControl(soundTrackerLoop,op)>.5f;});
 if(event.gateOff)releaseSoundTrackerNotes(op);
 if(event.finished){stopSoundTrackerPhrase(op);return;}
 bool changed=false;
 if(event.startStep>=0){
  const auto& row=pattern.rows[size_t(event.startStep)];
  lane.curves.fill(1);
  if(row.poly){
   lane.polyRow=&row;lane.polyOrder=soundPolyClock;lane.polyMask.fill(false);soundPolySources|=1u<<op;soundPolyDirty=true;
   for(int target=0;target<3;++target){const int fallback=(soundPolyMask&(1u<<target))?soundPolyBaseVoice[size_t(target)].note:voices[size_t(target)].note;
    lane.poly[size_t(target)].begin(&row.polyVoices[size_t(target)],lane.clock.transpose(pattern),t.stepLength,fallback);}
   for(const auto& a:row.automation)if(a.synthIndex>0&&a.synthIndex<trackerSynthSlots){lane.polyMask[size_t(a.synthIndex)]=true;lane.polyValues[size_t(a.synthIndex)]=float(trackerCurveAt(a,event.startStep,0.));}
  }else{
   if(lane.polyRow){lane.polyRow=nullptr;lane.poly={};soundPolySources&=~(1u<<op);soundPolyDirty=true;}
   for(const auto& a:row.automation){applySoundTrackerValue(op,a.synthIndex,float(trackerCurveAt(a,event.startStep,0.)));changed=true;}
  if(row.pause)releaseSoundTrackerNotes(op);
  else if(row.note>=0||(!pattern.hasNotes&&event.startStep==0)){
   releaseSoundTrackerNotes(op);
   const double pitch=std::clamp((row.note>=0?row.note:integer(soundTrackerControl(soundTrackerRoot,op)))+lane.clock.transpose(pattern),0.,127.);const int base=int(std::lround(pitch));
   t.activeNote=t.lastNote=base;
   for(int sub:row.subNotes)if(t.activeSubCount<15)t.activeSubNotes[size_t(t.activeSubCount++)]=int(std::lround(std::clamp(sub+lane.clock.transpose(pattern),0.,127.)));
   withSoundTrackerContext([&](BiscotProcessor& e){
    e.soundTrackerInternalMode=2;
    e.onMidi(juce::MidiMessage::noteOn(op+1,base,static_cast<uint8_t>(lane.velocity)));
    const bool bypass=e.soundPolyBypass;e.soundPolyBypass=true;const bool arpOn=integer(e.param(76+op))>0;e.soundPolyBypass=bypass;
    if(arpOn)for(int n=0;n<t.activeSubCount;++n){lane.subNotes[size_t(n)]=true;e.onMidi(juce::MidiMessage::noteOn(op+1,t.activeSubNotes[size_t(n)],static_cast<uint8_t>(lane.velocity)));}
    e.soundTrackerInternalMode=0;e.voices[size_t(op)].trackerFine=pitch-base;e.updateSoundTrackerFilterKey();
   });
  }
  if(t.activeNote>=0&&(row.note>=0||row.gateExplicit))t.gateFor(t.stepLength*row.gate,row.holdIntoNext);
  }
 }
 if(t.running&&t.currentStep>=0){
  const auto& row=pattern.rows[size_t(t.currentStep)];const double elapsed=t.stepLength-t.stepRemaining-1.;
  for(int index:row.curveIndices){
   const auto& a=row.automation[size_t(index)];const int segments=a.segments();
   int& next=lane.curves[size_t(index)];if(next>segments)continue;
   const int due=trackerCurveDueSegment(t.stepLength,elapsed,segments);if(due<next)continue;
   const float value=float(trackerCurveEventValue(a,t.currentStep,due));
   if(row.poly){if(a.synthIndex>0&&a.synthIndex<trackerSynthSlots){lane.polyMask[size_t(a.synthIndex)]=true;lane.polyValues[size_t(a.synthIndex)]=value;soundPolyDirty=true;}}
   else{applySoundTrackerValue(op,a.synthIndex,value);changed=true;}
   next=due+1;
  }
 }
 if(changed)withSoundTrackerContext([](BiscotProcessor& e){e.lfoUsedCached=determineUsedLfos([&e](int index){return e.param(index);});});
}
bool BiscotProcessor::handleSoundTrackerMidi(const juce::MidiMessage& m){
 if(!soundTrackerActiveMode)return false;
 const int channel=soundTrackerActiveMode==2?(soundTrackerParent?integer(soundTrackerParent->param(dualChannel2)):integer(param(dualChannel1))):1;
 if(m.isPitchWheel()){
  if(m.getChannel()==channel||integer(param(226))==1)withSoundTrackerContext([&](BiscotProcessor& e){auto event=m;event.setChannel(1);e.onMidi(event);});
  return true;
 }
 if(m.getChannel()!=channel)return true;
 if(m.isAllNotesOff()||m.isAllSoundOff()){
  for(int op=0;op<3;++op){soundTrackerLanes[size_t(op)].keys.clear();stopSoundTrackerPhrase(op);}
  clearSoundTrackerPoly();
  withSoundTrackerContext([&](BiscotProcessor& e){auto event=m;event.setChannel(1);e.onMidi(event);if(m.isAllSoundOff()){e.enterColdIdle();e.idleSleep.reset();}});
  return true;
 }
 std::array<bool,3> directNoteOn{};
 for(int op=0;op<3;++op){
  auto& lane=soundTrackerLanes[size_t(op)];auto action=SoundTrackerKeys::Action::none;
  if(m.isNoteOn()){
   // Assignment changes take effect at the next physical phrase. Do not
   // strand notes when a Pattern Enable switch is automated mid-phrase.
   if(lane.keys.root<0){
    const bool direct=!soundTrackerEnabled(op);
    // Remove a previous direct lane's hardware pedal before sequencing its
    // notes: the Pattern transport implements CC64 via its own held keys.
    if(lane.direct&&!direct){withSoundTrackerContext([&](BiscotProcessor& e){e.soundTrackerInternalMode=2;e.onMidi(juce::MidiMessage::controllerEvent(op+1,64,0));e.soundTrackerInternalMode=0;});}
    lane.direct=direct;
    if(lane.direct){clearSoundTrackerLaneOverrides(op);lane.pitchTarget=0.f;soundTrackerPitchSmooth[size_t(op)]=0.f;
     // A pedal can already be down before the first physical note.
     if(lane.keys.pedal&&!pedalDown[size_t(op)])withSoundTrackerContext([&](BiscotProcessor& e){e.soundTrackerInternalMode=2;e.onMidi(juce::MidiMessage::controllerEvent(op+1,64,127));e.soundTrackerInternalMode=0;});
    }
   }
   lane.velocity=m.getVelocity();action=lane.keys.noteOn(m.getNoteNumber(),param(10+op)<.5f,lane.clock.transport.running);
  }else if(m.isNoteOff())action=lane.keys.noteOff(m.getNoteNumber());
  else if(m.isController()&&m.getControllerNumber()==64)action=lane.keys.sustain(opPedalEnabled(op)&&m.getControllerValue()>=64);
  if(lane.direct){
   if(m.isNoteOn())directNoteOn[size_t(op)]=true;
   else if(m.isNoteOff()||(m.isController()&&m.getControllerNumber()==64))withSoundTrackerContext([&](BiscotProcessor& e){auto event=m;event.setChannel(op+1);e.soundTrackerInternalMode=2;e.onMidi(event);e.soundTrackerInternalMode=0;});
   updateSoundTrackerFilterKey();continue;
  }
  switch(action){
   case SoundTrackerKeys::Action::start:startSoundTrackerPhrase(op);break;
   case SoundTrackerKeys::Action::retune:setSoundTrackerLanePitch(op,false);break;
   case SoundTrackerKeys::Action::stop:stopSoundTrackerPhrase(op);break;
   default:break;
  }
 }
 // Resolve all Pattern claims before ordinary operators trigger the shared
 // filter or LFOs at this same MIDI timestamp (as in Song playback).
 for(int op=0;op<3;++op)if(directNoteOn[size_t(op)])withSoundTrackerContext([&](BiscotProcessor& e){auto event=m;event.setChannel(op+1);e.soundTrackerInternalMode=2;e.onMidi(event);e.soundTrackerInternalMode=0;e.updateSoundTrackerFilterKey();});
 return true;
}
// Two live engines share only the host clock and immutable sample resources.
// This context is thread-local: UI/host readers always see the stored legacy IDs.
bool BiscotProcessor::dualTrackerMidi(const juce::MidiBuffer& midi) const noexcept{
 if(midi.isEmpty()||requestedSoundTrackerMode()!=0)return false;
 const auto patterns=trackerMidiMap.load(std::memory_order_acquire);
 const auto songs=songMidiMap.load(std::memory_order_acquire);
 for(const auto meta:midi){const auto m=meta.getMessage();if(!m.isNoteOn()&&!m.isNoteOff())continue;
  const auto n=size_t(m.getNoteNumber());if(n<128&&((patterns&&patterns->atNote[n])||(songs&&songs->atNote[n])))return true;
 }
 return false;
}
void BiscotProcessor::resetDualRuntime() noexcept{
 if(anySoundTrackerActive())clearSoundTracker();
 const auto reset=[&](BiscotProcessor& e){
  dualRenderOwner=&e;e.onMidi(juce::MidiMessage::allSoundOff(1));e.enterColdIdle();e.idleSleep.reset();e.arpPoolCache.invalidate();dualRenderOwner=nullptr;
 };
 reset(*this);if(dualEngine)reset(*dualEngine);
 dualChord.clear();dualLastRouting.fill(-1);dualRuntimeActive=false;
}
void BiscotProcessor::renderDualSynth(juce::AudioBuffer<float>& buffer,const juce::MidiBuffer& midi,double bpm,bool playing){
 auto& second=*dualEngine;
 const auto modes=dualPerformanceModes(integer(param(dualMode1)),integer(param(dualMode2)),param(soundTrackerDualMode)>.5f,param(soundTrackerDualMode2)>.5f);
 const int mode1=modes[0],mode2=modes[1];
 const int ch1=std::clamp(integer(param(dualChannel1)),1,16),ch2=std::clamp(integer(param(dualChannel2)),1,16);
 const bool six=mode1==2;
 const std::array<int,4> routing{{ch1,six?ch1:ch2,mode1,mode2}};
 if(!dualRuntimeActive||dualLastRouting!=routing){resetDualRuntime();dualLastRouting=routing;dualRuntimeActive=true;}
 dualRenderMode=mode1;second.dualRenderMode=mode2;
 const bool trackerMode=mode1==trackerMidiMode,trackerMode2=mode2==trackerMidiMode;
 const auto prepareTracker=[&](BiscotProcessor& e,bool enabled){
  if(!enabled)return;
  e.prepareSoundTrackerMode(2);e.resolveSoundTrackerResources();
  dualRenderOwner=&e;soundTrackerRenderOwner=&e;e.setSoundTrackerPitch(false);
  dualRenderOwner=nullptr;soundTrackerRenderOwner=nullptr;
 };
 prepareTracker(*this,trackerMode);prepareTracker(second,trackerMode2);
 dualRenderMaster=param(dualChordMaster1)>.5f;second.dualRenderMaster=param(dualChordMaster2)>.5f;
 struct ContextReset{const BiscotProcessor*& p;const BiscotProcessor*& t;~ContextReset(){p=nullptr;t=nullptr;}} contextReset{dualRenderOwner,soundTrackerRenderOwner};
 const auto prepare=[&](BiscotProcessor& e){
  dualRenderOwner=&e;soundTrackerRenderOwner=e.soundTrackerVoice?&e:nullptr;e.tempoBpm=bpm;
  if(playing&&!e.lastPlaying)for(int i=0;i<3;++i)if(e.param(122+i*23)<.5f){e.lfos[size_t(i)].phase=e.param(131+i*23);e.lfos[size_t(i)].age=0;e.lfos[size_t(i)].cycles=0;}
  e.lastPlaying=playing;
  if(!e.idleSleep.asleep||!midi.isEmpty()){
   e.lfoUsedCached=determineUsedLfos([&e](int index){return e.param(index);});
   e.releasePedalLatches();for(int i=0;i<3;++i)if(!e.opPedalEnabled(i))e.sustainedArp.clearOperator(i);
   e.refreshArpPoolsIfNeeded();
  }
 };
 prepare(*this);prepare(second);dualRenderOwner=nullptr;soundTrackerRenderOwner=nullptr;
 // Shared Digi Tune and SID Fragments remain on SID 1. Fold any legacy
 // auxiliary routing into that chip, then apply its post-synth pan once.
 bool auxiliaryRenderNeeded=false;
 renderDigiBlock(buffer,midi,&auxiliaryRenderNeeded);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 renderFragmentBlock(buffer,midi,&auxiliaryRenderNeeded);
#endif
 // The parent buffer is already cleared. No source has entered its audio
 // renderer, so there is nothing to pan or mix, even in Separate mode.
 if(midi.isEmpty()&&idleSleep.asleep&&second.idleSleep.asleep&&!auxiliaryRenderNeeded&&!soundTrackerRunning()&&!second.soundTrackerRunning()){
  dualRenderOwner=this;soundTrackerRenderOwner=trackerMode?this:nullptr;advanceIdleLfos(buffer.getNumSamples());
  soundTrackerRenderOwner=trackerMode2?&second:nullptr;dualRenderOwner=&second;second.advanceIdleLfos(buffer.getNumSamples());
  return;
 }
 const auto send=[&](BiscotProcessor& e,juce::MidiMessage m,int channel){dualRenderOwner=&e;m.setChannel(channel);e.onMidi(m);};
 const auto sendSlot=[&](int slot,juce::MidiMessage m){send(DualSidChord::chip(slot)?second:*this,m,DualSidChord::channel(slot));};
 const auto dispatch=[&](const juce::MidiMessage& m){
  const int ch=m.getChannel();if(ch<1)return;
  dualRenderOwner=nullptr;
  if(digiConsumes(m)
#if defined(BISCOT_NATIVE_SID_PLAYER)
   ||fragmentConsumes(m)
#endif
   )return;
  if(six){
   if(ch!=ch1)return;
   if(m.isAllNotesOff()||m.isAllSoundOff()){send(*this,m,1);send(second,m,1);dualChord.clear();return;}
   if(m.isNoteOn()){
    const auto a=dualChord.noteOn(m.getNoteNumber());
    if(a.stolen>=0)sendSlot(a.slot,juce::MidiMessage::noteOff(1,a.stolen));
    sendSlot(a.slot,m);return;
   }
   if(m.isNoteOff()){const int slot=dualChord.noteOff(m.getNoteNumber());if(slot>=0)sendSlot(slot,m);return;}
   if(m.isPitchWheel()||m.isController())for(int i=1;i<=3;++i){send(*this,m,i);send(second,m,i);}
  }else{
   const auto dispatchChip=[&](BiscotProcessor& e,bool tracking,int channel){
    dualRenderOwner=&e;soundTrackerRenderOwner=tracking?&e:nullptr;
    if(tracking)e.handleSoundTrackerMidi(m);
    else if(ch==channel||(m.isPitchWheel()&&integer(e.param(226))==1))send(e,m,1);
    dualRenderOwner=nullptr;soundTrackerRenderOwner=nullptr;
   };
   dispatchChip(*this,trackerMode,ch1);dispatchChip(second,trackerMode2,ch2);
  }
 };
 const auto tick=[&]<bool Secondary>(BiscotProcessor& e){
  dualRenderOwner=&e;soundTrackerRenderOwner=e.soundTrackerVoice?&e:nullptr;float l=0.f,r=0.f;std::array<float,12> stems{};
  if(e.idleSleep.asleep){e.advanceIdleLfos(1);return std::array<float,2>{l,r};}
  // SID 2 uses the same Pattern interpreter only in Tracker mode.
  // The normal secondary DSP path remains the optimized dual path.
  if constexpr(Secondary){if(trackerMode2)e.renderSynthSample(l,r,stems);else e.renderOne<SynthParamPath::dual>(l,r,stems);}
  else e.renderSynthSample(l,r,stems);
  if(observeDualSidIdle(e.idleSleep,!e.heldNotes.filter.empty(),e.voices,l,r))e.enterColdIdle();
  return std::array<float,2>{l,r};
 };
 dualRenderOwner=nullptr;
 auto mainOut=getBusBuffer(buffer,false,0);auto aux=getBusBuffer(buffer,false,1);
 const bool separate=param(dualOutput)>.5f&&aux.getNumChannels()==2;
 const auto pan1=DualSidPanCoefficients::prepare(param(dualPanParameter(mode1,0)));
 const auto pan2=DualSidPanCoefficients::prepare(param(dualPanParameter(mode1,1)));
 if(buffer.getNumSamples()==0)return;
 auto* mainL=mainOut.getWritePointer(0);auto* mainR=mainOut.getWritePointer(1);
 auto* auxL=separate?aux.getWritePointer(0):nullptr;
 auto* auxR=separate?aux.getWritePointer(1):nullptr;
 juce::MidiBuffer::Iterator it(midi);juce::MidiMessage m;int pos=0;bool more=it.getNextEvent(m,pos);
 for(int i=0;i<buffer.getNumSamples();){
  while(more&&pos<=i){dispatch(m);more=it.getNextEvent(m,pos);}
  if(trackerMode){dualRenderOwner=this;soundTrackerRenderOwner=this;tickSoundTracker(bpm);}
  if(trackerMode2){dualRenderOwner=&second;soundTrackerRenderOwner=&second;second.tickSoundTracker(bpm);}
  if(idleSleep.asleep&&second.idleSleep.asleep&&!soundTrackerRunning()&&!second.soundTrackerRunning()){
   const int next=more?std::clamp(pos,i+1,buffer.getNumSamples()):buffer.getNumSamples();
   dualRenderOwner=this;soundTrackerRenderOwner=trackerMode?this:nullptr;advanceIdleLfos(next-i);soundTrackerRenderOwner=trackerMode2?&second:nullptr;dualRenderOwner=&second;second.advanceIdleLfos(next-i);
   for(;i<next;++i){const auto l=pan1.apply(mainL[i],mainR[i]);mainL[i]=l[0];mainR[i]=l[1];}
   continue;
  }
  const auto a=tick.template operator()<false>(*this),b=tick.template operator()<true>(second);
  const auto l=pan1.apply(a[0]+mainL[i],a[1]+mainR[i]);
  const auto r=pan2.apply(b[0],b[1]);
  mainL[i]=l[0]+(separate?0.f:r[0]);mainR[i]=l[1]+(separate?0.f:r[1]);
  if(separate){auxL[i]=r[0];auxR[i]=r[1];}
  ++i;
 }
}
void BiscotProcessor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi){
 juce::ScopedNoDenormals denormals;
 buffer.clear();
 if(anySoundTrackerActive()&&(requestedSoundTrackerMode()!=activeSoundTrackerModes()||trackerStepRecording.load()||trackerRequested.load()!=0||songRequested.load()!=0))clearSoundTracker();
 // One host clock snapshot per callback, shared by arbitration, both synth
 // engines, metronome and transport. No cached position across callbacks.
 auto* const blockPlayHead=getPlayHead();
 const auto hostPosition=blockPlayHead?blockPlayHead->getPosition():decltype(blockPlayHead->getPosition()){};
 const bool hostTimelineRunning=hostPosition&&hostPosition->getIsPlaying();
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 const auto dawRoute=dawTransportRoute(dawTransportTarget(integer(param(dawTransportTargetId))),hostTimelineRunning,
      trackerNativeMode.load(std::memory_order_acquire)||dawNativeProject.load(std::memory_order_acquire));
 if(dawNativeWanted.exchange(dawRoute.nativeTrackerHost,std::memory_order_acq_rel)!=dawRoute.nativeTrackerHost)
  dawNativeEpoch.fetch_add(1,std::memory_order_release);
#else
 const auto dawRoute=dawTransportRoute(DawTransportTarget::synth,hostTimelineRunning,false,true);
#endif

#if !defined(BISCOT_PORTABLE_PLAYER)
 // Declared before the SID metronome guard, so this is LAST on every return path.
 const auto monitorOutput=[&]{applyMonitorVolume(buffer);};
 struct MonitorOnExit {const decltype(monitorOutput)& apply;~MonitorOnExit(){apply();}} monitorOutputOnExit{monitorOutput};
 #if defined(BISCOT_NATIVE_SID_PLAYER)
 bool runOpl=false,oplSplit=false;
 const auto finishOpl=[&]{
  if(runOpl){
   auto main=getBusBuffer(buffer,false,0);
   auto it=oplMidiBuffer.begin(),end=oplMidiBuffer.end();
   for(int n=0;n<main.getNumSamples();++n){
    while(it!=end&&(*it).samplePosition<=n){const auto ev=*it;++it;if(ev.numBytes>=2){const auto* d=ev.data;oplSynth.midi((d[0]&15)+1,d[0]&0xf0,d[1],ev.numBytes>=3?d[2]:0);}}
    const auto frame=oplSynth.sample();for(int c=0;c<std::min(2,main.getNumChannels());++c)main.addSample(c,n,frame[size_t(c)]);
   }
  }else if(oplSynth.isEnabled())oplSynth.suspend();
  if(oplSplit){midi.swapWith(oplOtherMidi);oplOtherMidi.clear();oplMidiBuffer.clear();}
 };
 struct OplOnExit {const decltype(finishOpl)& apply;~OplOnExit(){apply();}} oplOnExit{finishOpl};
 #endif
#endif
#if defined(BISCOT_NATIVE_SID_PLAYER)
 // The C64 workspace owns MIDI even when no native session is playing.
 // Recording must still receive Note On / CC64 during a micro audition.
 const bool localNativeTracker=trackerNativeMode.load(std::memory_order_acquire)&&dawRoute.allowLocalTracker;
#if !defined(BISCOT_PORTABLE_PLAYER)
 const bool nativeHostOwns=dawRoute.nativeTrackerHost&&dawNativeIssued.load(std::memory_order_acquire)&&dawNativeEpoch.load(std::memory_order_acquire)==dawNativeHandledEpoch.load(std::memory_order_acquire);
 const bool nativeRun=(dawRoute.nativeTrackerHost || (localNativeTracker&&!dawNativeIssued.load(std::memory_order_acquire)&&!sidTransportEngaged.load()&&!sidPlaying.load()));
#else
 const bool nativeHostOwns=false,nativeRun=localNativeTracker;
#endif
 if(nativeRun){
  if(!trackerNativeAudioActive){
   trackerNativeAudioActive=true;clearSoundTracker();trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;trackerMidiTriggerNote=-1;trackerPlaybackStatus.store(0);trackerRequested.store(0);
   songStopAudio(false);songRequested.store(0);songTransportLock.store(false);songMidiTriggerNote=-1;hostSongPlaying=false;hostSongPaused=false;hostSongPending=-1;
   resetDualRuntime();digiSampler.reset();stopFragment();resetFragmentSynth();
  }
  if(trackerStepRecording.load(std::memory_order_acquire))for(const auto meta:midi)handleTrackerExternalMidi(meta.getMessage());
  if(!dawRoute.nativeTrackerHost||nativeHostOwns)if(auto native=nativeTrackerSession.load(std::memory_order_acquire)){
   auto main=getBusBuffer(buffer,false,0);const auto channels=main.getNumChannels();if(channels>0&&(native->micro||nativeTrackerRunRequested.load(std::memory_order_acquire)))native->renderMonitor(main.getWritePointer(0),channels>1?main.getWritePointer(1):nullptr,main.getNumSamples(),nativeTrackerMonitorMask.load(std::memory_order_acquire));
  }
  midi.clear();return;
 }
 trackerNativeAudioActive=false;
 // Read BPM and position once. A changed tempo alone only changes playback
 // rate. A discontinuous host position may also be accompanied by a MIDI chase.
 fragmentHostTempoChase=false;
 if(hostPosition){
  bool jumped=false;
  if(auto sample=hostPosition->getTimeInSamples()){
   jumped=fragmentHostSampleKnown&&*sample!=fragmentHostNextSample;
   fragmentHostNextSample=*sample+buffer.getNumSamples();fragmentHostSampleKnown=true;
  }else fragmentHostSampleKnown=false;
  if(auto bpm=hostPosition->getBpm();bpm&&std::isfinite(*bpm)&&*bpm>0.){
   fragmentHostTempoChase=hostTimelineRunning&&fragmentHostWasPlaying&&*bpm!=fragmentHostTempo&&(jumped||fragmentHostReprepared);
   fragmentHostTempo=*bpm;
  }
 }else fragmentHostSampleKnown=false;
 if(fragmentHostReprepared&&hostPosition&&!hostTimelineRunning){stopFragment();resetFragmentSynth();}
 fragmentHostReprepared=false;fragmentHostWasPlaying=hostTimelineRunning;
 // The click is mixed LAST into Main, outside SID mix, delay, hosted FX and export.
 // It follows host tempo, not the SID playback-rate controls or host transport.
 #if !defined(BISCOT_PORTABLE_PLAYER)
 if(hostPosition)if(auto bpm=hostPosition->getBpm())if(std::isfinite(*bpm)&&*bpm>0.)sidMetronomeBpm.store(*bpm);
#else
 midi.clear();
#endif
 bool monitorSidBlock=false;
 const auto mixMonitor=[&]{
  const double bpm=sidMetronomeBpm.load();
  if(!monitorSidBlock||!sidMode.load()||!sidMetronomeEnabled.load()||isNonRealtime()||!(bpm>0.)){sidMetronome.reset();return;}
  const auto settings=SidMetronomeSettings::unpack(sidMetronomeSettings.load());
  auto main=getBusBuffer(buffer,false,0);
  for(int i=0;i<main.getNumSamples();++i){const float click=sidMetronome.next(sampleRateHz,bpm,settings);for(int c=0;c<main.getNumChannels();++c)main.addSample(c,i,click);}
 };
 struct SidMonitorOnExit {const decltype(mixMonitor)& mix;~SidMonitorOnExit(){mix();}} monitorOnExit{mixMonitor};
 // A short two-note cue using Biscot's own band-limited pulse table. Separate
 // phase/envelope; never change a patch, SID register session, or offline export.
 const auto mixDownloadNotice=[&]{
  if(!downloadNotice.active()&&!downloadNoticeRequested.load(std::memory_order_relaxed))return;
  if(isNonRealtime()||!liveWaveTables)return;
  if(downloadNoticeRequested.load(std::memory_order_relaxed)&&downloadNoticeRequested.exchange(false,std::memory_order_acq_rel))downloadNotice.start();
  if(!downloadNotice.active())return;
  auto main=getBusBuffer(buffer,false,0);
  for(int i=0;i<main.getNumSamples()&&downloadNotice.active();++i){
   const float cue=downloadNotice.next(*liveWaveTables,sampleRateHz);
   for(int c=0;c<main.getNumChannels();++c)main.addSample(c,i,cue);
  }
 };
 struct DownloadNoticeOnExit {const decltype(mixDownloadNotice)& mix;~DownloadNoticeOnExit(){mix();}} downloadNoticeOnExit{mixDownloadNotice};
 const int auditionPage=(sidMode.load()||hostTimelineRunning)?0:samplerAuditionPage.load();
 if(anySoundTrackerActive()&&((sidMode.load()&&!hostTimelineRunning)||(dawRoute.allowLocalPlayer&&(sidTransportEngaged.load()||sidMixSwitching.load()))||auditionPage!=0))clearSoundTracker();
 if(dualRuntimeActive&&((sidMode.load()&&!hostTimelineRunning)||(dawRoute.allowLocalPlayer&&sidTransportEngaged.load())||auditionPage!=0||!dualSidEnabled()||trackerRequested.load()!=0||songRequested.load()!=0))resetDualRuntime();
 if(auditionPage!=samplerAudioPage){if(!trackerTransport.running&&!songTransport.running){onMidi(juce::MidiMessage::allSoundOff(1));enterColdIdle();}digiSampler.reset();stopFragment();samplerAudioPage=auditionPage;}
 if(!fragmentSynthMode()||auditionPage!=0||(sidMode.load()&&!hostTimelineRunning)||(dawRoute.allowLocalPlayer&&sidTransportEngaged.load()))resetFragmentSynth();
#if defined(BISCOT_PORTABLE_PLAYER)
 // The UI publishes the current C64 tempo before opening Fragment audition.
 if(auditionPage==2)tempoBpm=fragmentCalibrationBpm.load();
#endif
 if(hostPosition)if(auto bpm=hostPosition->getBpm())fragmentCalibrationBpm.store(std::clamp(*bpm,1.,999.));
#if !defined(BISCOT_PORTABLE_PLAYER)
 if(hostTimelineRunning&&!dawRoute.trackerHost){
  trackerStepRecording.store(false,std::memory_order_release);
  // The host may have a legacy Song Play envelope still held. It must not
  // block Synth or Player after changing the global route.
  if(hostSongPlaying||hostSongPaused||songPlaybackStatus.load()!=0){songStopAudio(false);hostSongPlaying=false;hostSongPaused=false;hostSongPending=-1;}
  songRequested.store(0,std::memory_order_release);
 }
 const bool arbitrationHostPlaying=dawRoute.trackerHost;
#else
 const bool arbitrationHostPlaying=hostTimelineRunning;
#endif
 const int rawSongTransport=hostSongTransportParameter?std::clamp(integer(hostSongTransportParameter->load()),0,2):0;
 const int queuedSong=songRequested.load();
 const bool songStopping=queuedSong==-1 || ((hostSongPlaying||hostSongPaused)&&(!arbitrationHostPlaying || (rawSongTransport==0&&rawSongTransport!=hostSongLastTransport)));
 const bool songActive=songPlaybackStatus.load()!=0 && !songStopping;
 const bool songRequestedNow=(queuedSong!=0&&queuedSong!=-1) ||
  (arbitrationHostPlaying && rawSongTransport!=0 && (rawSongTransport!=hostSongLastTransport || !hostTransportLastPlaying || hostSongPending>=0));
 const bool songPriority=songHasTransportPriority(songActive,songRequestedNow,sidTransportEngaged.load());
 songTransportLock.store(songPriority);
 if(songPriority){const int requested=std::clamp(integer(sidValue(0)*2.f),0,2);if(requested)rejectedSidTransport.store(requested);}
 // Keep the rack clocked independently of the source transport. Only the
 // player receives the wet output; the MIDI synth/tracker never feed the rack.
 const auto clockSidFx=[&](bool audible){if(!sidPlayerFx.hasActiveFx())return;auto guard=sidPlayerFx.beginBlock();if(!guard.owns_lock())return;
  auto main=getBusBuffer(buffer,false,0);std::array<std::array<float,sidFxSendBlockSize>,2> scratch{};float* channels[]{scratch[0].data(),scratch[1].data()};
  for(int off=0;off<buffer.getNumSamples();off+=sidFxSendBlockSize){const int n=std::min(sidFxSendBlockSize,buffer.getNumSamples()-off);juce::AudioBuffer<float> silent(channels,2,n);silent.clear();if(!sidPlayerFx.processIdleLocked(silent,sidComparingOriginal()))break;if(audible&&main.getNumChannels()==2)for(int c=0;c<2;++c)main.addFrom(c,off,channels[c],n);}
 };
 if(sidMixSwitching.load()&&!songPriority&&dawRoute.allowLocalPlayer){clockSidFx(false);midi.clear();return;}
 if((sidMode.load()&&!hostTimelineRunning)&&!sidActive.load()&&!songPriority){
  if(!sidWasActive||songPlaybackStatus.load()!=0){trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;trackerMidiTriggerNote=-1;trackerPlaybackStatus.store(0);trackerRequested.store(0);songStopAudio(false);hostSongPlaying=false;hostSongPaused=false;onMidi(juce::MidiMessage::allSoundOff(1));enterColdIdle();digiSampler.reset();stopFragment();sidWasActive=true;}
  clockSidFx(true);midi.clear();return;
 }
 if(sidActive.load()){
  auto lock=sidLockAudio(sidMutex,sidSeekTarget.load()>=0);
  if(lock.owns_lock()&&sidSession&&!sidMixSwitching.load()){
   bool hostPlaying=true;double bpm=120.;
   if(hostPosition){hostPlaying=hostPosition->getIsPlaying();if(auto tempo=hostPosition->getBpm())bpm=std::max(1.,*tempo);}
#if !defined(BISCOT_PORTABLE_PLAYER)
   hostPlaying=dawRoute.playerHost;
#endif
   #if defined(BISCOT_PORTABLE_PLAYER)
   hostPlaying=false;bpm=std::max(1.,sidMetronomeBpm.load());
#endif
   sidCurrentBpm.store(bpm);
   const int trigger=std::clamp(int(std::lround(sidValue(0)*2.f)),0,2);
   for(size_t j=0;j<3;++j){const int next=std::clamp(integer(sidValue(sidSongStepIndex+j)),0,2);if(next!=sidNavigationLast[j]&&next!=1)sidNavigationPending[j].store(next-1);sidNavigationLast[j]=next;}
   auto restart=[&]{sidPauseFrames=0;sidTailStarted=false;if(sidPreparingStart&&!sidError.load()&&!(sidMode.load()&&captureRegions.loop)){sidPreparingStart=false;sidAdvance.store(false);sidDelay.clearDelay();sidPlaying.store(true);return;}sidPreparingStart=false;if(captureRegions.draft!=0.)cancelLiveCaptureLocked();dropPlayerTraceLocked();sidRendered=0;sidSeekTarget=-1;sidAdvance.store(false);sidDelay.clearDelay();const bool ok=sidSession->restart();sidError.store(!ok);sidPlaying.store(ok);sidStopped=!ok;if(!ok)sidTransportEngaged.store(false);else if(sidMode.load()&&captureRegions.loop)seekCaptureStartLocked();else if(sidStartMs.load()>0){sidSeekTarget=std::llround(sidStartMs.load()*sidHostRate.load()/1000.);sidSeekWake.notify_one();}};
   // Observe host transport for every loaded SID, including with no editor.
   // Escape snapshots the old command, so a held Play does not undo a manual stop;
   // a fresh envelope edge or a new host playback pass can start it again.
   const auto stopSid=[&]{captureRegions.scrubAnchor=-1;captureRegions.sliceScrubCursor=-1;captureRegions.endCursor=-1;sidPauseFrames=0;sidTailStarted=false;cancelLiveCaptureLocked();dropPlayerTraceLocked();sidPlaying.store(false);sidAdvance.store(false);if(!sidPreparingStart)prepareSidStartLocked();sidDelay.clearDelay();sidTriggerOwns=false;sidTransportEngaged.store(false);};
   const auto startPlayback=[&]{
    sidAdvance.store(false);
    const auto pending=sidSeekTarget.load();const auto position=pending>=0?double(pending):sidRendered;
    const auto limit=sidPlaybackEndFrames(sidHostRate.load());
    const auto* region=captureRegions.current();
    const bool loop=sidMode.load()&&captureRegions.loop&&region&&region->content!=SidSliceContent::ripple;
    // A freshly pasted single-slice Mix can have its cursor exactly at End.
    // Starting there renders no samples and used to require another press.
    if(sidAtPlaybackEnd(position,limit)||(loop&&position>=region->end*sidHostRate.load())){
     captureRegions.endCursor=-1;sidPreparingStart=false;sidSeekTarget=-1;
     // A subsequent Stop must return to the new Start, not to the old End.
     captureRegions.scrubAnchor=loop?region->start:sidStartMs.load()/1000.;
     captureRegions.sliceScrubCursor=loop?captureRegions.scrubAnchor:-1.;
     if(!loop)sidIntroFrames=sidRealtimePauseFrames(sidIntroMs,sidHostRate.load());
     restart();return;
    }
    // Satisfy a queued seek at any exact Mix boundary immediately, including
    // the first frame; never wait for the background seek worker there.
    if(pending>=0&&sidSession->isMix()&&!sidError.load()&&seekMixExactBoundaryLocked(double(pending))){sidPlaying.store(true);return;}
    if(sidPreparingStart){
     if(!sidError.load()&&(pending>=0||!sidStopped)){sidPreparingStart=false;sidPlaying.store(true);return;}
     restart();return;
    }
    if(pending>=0){
     // A normal SID can play its native first pass while the synthetic loop
     // is being prepared; don't keep the Play command silently waiting for
     // the whole capture. The worker still prepares/reuses it for looping.
     if(loop&&sidLoopRequestedKey&& !playerTrace&&!(sidPreparedLoop&&sidPreparedLoopKey==sidLoopRequestedKey))sidLoopRequestedKey={};
     if(sidStopped){sidPauseFrames=0;sidTailStarted=false;}sidPlaying.store(true);sidSeekWake.notify_one();return;
    }
    // Zero is a real Mix boundary, just like every later fragment Start.
    // A prepared boundary can play on this callback without a worker roundtrip.
    if(sidStopped&&!sidError.load()&&sidSession->isMix()){
     const auto first=std::ceil((loop?region->start:sidStartMs.load()/1000.)*sidHostRate.load()-1.e-7);
     if(seekMixExactBoundaryLocked(first)){sidPauseFrames=0;sidTailStarted=false;sidPlaying.store(true);return;}
    }
    if(sidStopped||sidError.load())restart();else sidPlaying.store(true);
   };
   const int command=sidCommand.exchange(0);
   const bool suppressPlayer=!dawRoute.allowLocalPlayer;
   if(suppressPlayer&&(sidPlaying.load()||sidTriggerOwns||sidTransportEngaged.load()||command!=0||sidAdvance.load()))stopSid();
    // A manual command owns this block. Do not apply a second (possibly
    // opposite) host edge before it, which can discard the prepared Start.
    const auto action=suppressPlayer?SidHostAction::none:songPriority?SidHostAction::stop:
#if defined(BISCOT_PORTABLE_PLAYER)
     sidHostAction
#else
     sidDawHostAction
#endif
     (trigger,sidTriggerLast,hostPlaying,sidHostWasPlaying,sidTriggerOwns,command!=0);
    if(action==SidHostAction::play){startPlayback();sidTriggerOwns=sidPlaying.load();sidTransportEngaged.store(sidPlaying.load());}
    else if(action==SidHostAction::pause){sidPlaying.store(false);sidAdvance.store(false);sidTriggerOwns=true;sidTransportEngaged.store(true);}
    else if(action==SidHostAction::stop){stopSid();}
   sidTriggerLast=trigger;sidHostWasPlaying=hostPlaying;
   if(command&&!songPriority&&!suppressPlayer){sidTriggerOwns=hostPlaying&&command!=3;sidTransportEngaged.store(command!=3);
    if(command==1){startPlayback();}
    else if(command==3)stopSid();else{sidPlaying.store(false);sidAdvance.store(false);}
   }
   // A loaded but stopped SID must not block the normal MIDI synth when its panel is closed.
   if(!songPriority && !suppressPlayer && sidRenderRequested((sidMode.load()&&!hostTimelineRunning),sidPlaying.load(),sidTriggerOwns||sidTransportEngaged.load(),sidSeekTarget>=0&&!sidPreparingStart,sidAdvance.load())){
  if(anySoundTrackerActive())clearSoundTracker();
  // Consume competing Song requests before returning, including during Pause.
  // Track the raw envelope so a rejected held Play does not start on release.
  if(sidTransportEngaged.load()){
   if(rawSongTransport!=0)rejectedSongTransport.store(rawSongTransport);
   hostSongLastTransport=rawSongTransport;hostTransportLastPlaying=arbitrationHostPlaying;hostSongPending=-1;
   songRequested.exchange(0);
  }
  if(!sidWasActive || songPlaybackStatus.load()!=0){
   if(songStopping && queuedSong==-1){int expected=-1;songRequested.compare_exchange_strong(expected,0);}
   digiSampler.reset();stopFragment();
   trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;trackerMidiTriggerNote=-1;
   trackerPlaybackStatus.store(0);trackerRequested.store(0);
   songStopAudio(false);hostSongPlaying=false;hostSongPaused=false;hostSongPending=-1;
   onMidi(juce::MidiMessage::allSoundOff(1));enterColdIdle();sidWasActive=true;
  }
   // During a seek only the source is silent. Hosted FX tails stay audible.
   if(sidSeekTarget>=0){clockSidFx(true);midi.clear();return;}
   if(sidPlaying.load()){
    auto fxGuard=sidPlayerFx.beginBlock();if(!fxGuard.owns_lock()){midi.clear();return;}if(!sidPlayerFx.isReady()){auto idle=getBusBuffer(buffer,false,0);if(idle.getNumChannels()==2)sidPlayerFx.processIdleLocked(idle,sidComparingOriginal());midi.clear();return;}
    monitorSidBlock=true;
    captureRegions.endCursor=-1;
    // Consume leading silence in host frames without advancing the SID source.
    auto main=getBusBuffer(buffer,false,0);
    const int intro=sidConsumeIntroFrames(sidIntroFrames,main.getNumSamples());
    if(intro>0){if(sidPlayerFx.hasActiveFx()){juce::AudioBuffer<float> prefix(main.getArrayOfWritePointers(),2,0,intro);if(!sidPlayerFx.processIdleLocked(prefix,sidComparingOriginal())){buffer.clear();sidError.store(true);sidPlaying.store(false);sidTransportEngaged.store(false);midi.clear();return;}prefix.clear();}if(intro==main.getNumSamples()){midi.clear();return;}}
    const bool sliceAutomation=!sidComparingOriginal()&&captureRegions.hasAutomation();
    SidMixSnapshot automationBase{};if(sliceAutomation)for(size_t j=0;j<automationBase.size();++j)automationBase[j]=sidValue(j);
    const bool contentEdits=!sidComparingOriginal()&&captureRegions.hasContentEdits();
    const bool sliceFades=!sidComparingOriginal()&&sidHasSliceFades(captureRegions.regions);
    if(!sliceAutomation)applySidRenderControls();
    const unsigned delayOutput=unsigned(std::clamp(integer(sidValue(sidDelayOutputIndex)),0,6));
    const auto limit=sidPlaybackEndFrames(sidHostRate.load());
    const double fadeStart=sidStartMs.load(),fadeEnd=sidDurationMs.load();
    const double editedFadeStart=contentEdits?fadeStart-1000.*sidRippleSeconds(captureRegions.regions,0.,fadeStart/1000.):fadeStart;
    const double editedFadeEnd=contentEdits&&fadeEnd>0?fadeEnd-1000.*sidRippleSeconds(captureRegions.regions,0.,fadeEnd/1000.):fadeEnd;
    const auto rates=sidPlaybackRates(sidValue(sidSpeedIndex),sidValue(sidTempoIndex),sidValue(sidTempoSyncIndex)>0,bpm,sidValue(sidSourceBpmIndex));
    const double speed=rates.clock;if(playerTrace)playerTrace->setPlaybackRate(speed,rates.tempo);else sidSession->setPlaybackRate(speed,rates.tempo);
    const bool cacheWasLoop=bool(playerTrace);
    const bool cacheTrace=(playerTrace||sidSession->isCaptured())&&prepareSidTraceScrubLocked(playerTrace?sidActiveLoopKey:SidLoopKey{sidCheckpointGeneration,sidHostRate.load(),0.,sidCapturedSeconds.load()},speed,rates.tempo);
    SidMixSnapshot traceBase{};if(cacheTrace&&!sliceAutomation)for(size_t j=0;j<traceBase.size();++j)traceBase[j]=sidValue(j);
    const auto* region=captureRegions.current();
    const bool looping=sidMode.load()&&captureRegions.loop&&region&&region->content!=SidSliceContent::ripple;
    const double end=(looping||(playerTrace&&region))?std::min(region->end,sidSession->isCaptured()?sidCapturedSeconds.load():region->end)*sidHostRate.load():double(limit);
    // A prepared Mix boundary can rewind immediately in the same audio block.
    const auto rewindMixLoop=[&](double& pos){if(!looping||!sidSession->isMix())return false;const auto first=std::ceil(region->start*sidHostRate.load()-1.e-7);if(!seekMixExactBoundaryLocked(first))return false;pos=sidRendered;return true;};
    const int available=main.getNumSamples()-intro;
    int count=looping?available:end<0?available:int(std::clamp(std::ceil((end-sidRendered)/speed),0.,double(available)));
    // Render all logical destinations, including disabled host buses. Delay send
    // must not depend on host pin configuration. Fixed stack blocks, no allocation.
    std::array<float*,14> destinations{};
    for(int bus=0;bus<7;++bus){auto out=getBusBuffer(buffer,false,bus);for(int ch=0;ch<std::min(2,out.getNumChannels());++ch)destinations[2*bus+ch]=out.getWritePointer(ch)+intro;}
    constexpr double divisions[]{4.,2.,1.,.5,.25,.125};
    const double ms=sidValue(42)>0?60000./bpm*divisions[std::clamp(int(sidValue(43)),0,5)]:sidValue(39);
    sidDelay.delaySpeed=float(60000./(bpm*ms));sidDelay.feedback=sidValue(40)/100.;sidDelay.volume=sidValue(41)/100.;sidDelay.pingpong=sidValue(44)>0?1.f:0.f;
    const float master=sidValue(45)/100.f,width=sidValue(46)/100.f;
    if(sidDelay.volume<=0&&!sliceAutomation)sidDelay.clearDelay();
    double position=sidRendered;int renderedFrames=0,rippleBudget=128;bool rendered=true,rippleSeek=false;SidMixSnapshot previousMix{};bool appliedSliceMix=false;
    for(int offset=0;offset<count;){
     int n=std::min(count-offset,SidOfflineRender::blockSize);
     if(looping){n=sidLoopBlock(position,end,speed,n);if(n==0){if(rewindMixLoop(position)){appliedSliceMix=false;continue;}if(playerTrace){resetPlayerLoopLocked(region->start);position=region->start*sidHostRate.load();appliedSliceMix=false;continue;}if(activatePreparedLoopLocked(position)){playerTrace->setPlaybackRate(speed,rates.tempo);position=region->start*sidHostRate.load();appliedSliceMix=false;continue;}break;}}
     const double sourceSeconds=position/sidHostRate.load();const auto* content=contentEdits?sidContentAt(captureRegions.regions,sourceSeconds):nullptr;
     // A ripple marker is retained for editing, not played or looped.
     if(content&&content->content==SidSliceContent::ripple){
      const auto target=std::int64_t(std::ceil(content->end*sidHostRate.load()-1.e-7));
      const auto stop=limit>=0?std::min<std::int64_t>(limit,target):target;
      if(stop>position){
       // Very short edits can be joined in this very block. Larger skips go
       // through the existing C64 seek worker; never stall the audio thread.
       if(!playerTrace&&sidSession->isMix()&&rippleBudget>0&&seekMixExactBoundaryLocked(double(stop))){position=sidRendered;--rippleBudget;appliedSliceMix=false;if(end>=0)count=offset+int(std::clamp(std::ceil((end-position)/speed),0.,double(available-offset)));continue;}
       const auto skip=sidSession->framesUntil(double(stop)-position);
       if(!playerTrace&&!sliceAutomation&&skip>0&&skip<=std::uint64_t(rippleBudget)){
        double advanced=0.;rendered=sidSession->render(nullptr,nullptr,int(skip),1.f,{},&advanced);if(!rendered)break;
        position+=advanced;rippleBudget-=int(skip);
        if(end>=0)count=offset+int(std::clamp(std::ceil((end-position)/speed),0.,double(available-offset)));
        continue;
       }
       sidRendered=position;cancelLiveCaptureLocked();dropPlayerTraceLocked();sidSeekTarget=stop;sidSeekWake.notify_one();rippleSeek=true;break;
      }
     }
     bool silence=content&&content->content==SidSliceContent::silence;
     if(contentEdits)n=sidSliceBlock(captureRegions.regions,sourceSeconds,speed/sidHostRate.load(),n);
     SidMixSnapshot effective{};for(size_t j=sidFxRoutingFirst;j<sidFxRoutingEnd;++j)effective[j]=sidValue(j);for(size_t j=sidOplFxSendFirst;j<sidPlayerParameters.size();++j)effective[j]=sidValue(j);effective[45]=master*100.f;effective[46]=width*100.f;unsigned blockOutput=delayOutput;float blockMaster=master,blockWidth=width;
     if(sliceAutomation){
      const auto seconds=position/sidHostRate.load();n=sidSliceBlock(captureRegions.regions,seconds,speed/sidHostRate.load(),n);
      effective=automationBase;
      sidApplySlice(captureRegions.regions,seconds,effective);if(!appliedSliceMix||effective!=previousMix){applySidRenderControls(&effective);previousMix=effective;appliedSliceMix=true;}
      blockOutput=unsigned(std::clamp(integer(effective[sidDelayOutputIndex]),0,6));blockMaster=effective[45]/100.f;blockWidth=effective[46]/100.f;
      const double m=effective[42]>0?60000./bpm*divisions[std::clamp(int(effective[43]),0,5)]:effective[39];
      sidDelay.delaySpeed=float(60000./(bpm*m));sidDelay.feedback=effective[40]/100.;sidDelay.volume=effective[41]/100.;sidDelay.pingpong=effective[44]>0?1.f:0.f;
      if(sidDelay.volume<=0)sidDelay.clearDelay();
     }
     // Master automation is the single source of truth for a silent slice.
     silence=silence||(!sidComparingOriginal()&&blockMaster<=0.f);
     SidOfflineRender::AudioBlock audio{};std::array<float*,12> sidStems{};
     std::array<std::array<float,SidOfflineRender::blockSize>,2> sends{};const std::array<float*,2> sendPtrs{sends[0].data(),sends[1].data()};
     for(size_t c=0;c<sidStems.size();++c)sidStems[c]=audio[c+2].data();
     SidFxTapBlock fxTaps{};const auto fxTapPtrs=sidFxTapPointers(fxTaps);
     double step=0.;rendered=playerTrace?playerTrace->render(audio[0].data(),audio[1].data(),n,1.f,sidStems,&step,sendPtrs,fxTapPtrs):sidSession->render(audio[0].data(),audio[1].data(),n,1.f,sidStems,&step,sendPtrs,fxTapPtrs);
     if(!rendered)break;
     const double removedMs=contentEdits?1000.*sidRippleSeconds(captureRegions.regions,0.,sourceSeconds):0.;
     for(int i=0;i<n;++i){const auto gain=silence?0.f:sidComparingOriginal()?1.f:sidSongFadeGain(sidSongFade,(position+step*i/n)*1000./sidHostRate.load()-removedMs,editedFadeStart,editedFadeEnd)*(sliceFades?sidSliceFadeGain(captureRegions.regions,(position+step*i/n)/sidHostRate.load()):1.f);std::array<float,14> frame{};for(size_t c=0;c<frame.size();++c)frame[c]=audio[c][i]*gain;
      for(auto& tap:fxTaps)tap[i]*=gain;
      const std::array<float,2> send{sends[0][i]*gain,sends[1][i]*gain};
      sidProcessWet(frame,sidDelay,blockOutput,bpm,blockMaster,blockWidth,&send);
      for(size_t c=0;c<frame.size();++c)audio[c][i]=frame[c];
     }
     if(sidPlayerFx.hasActiveFx()){SidFxRoutingBlock fxRouting{};sidBuildFxRouting(fxRouting,fxTaps,n,effective);
     float* fxChannels[]{audio[0].data(),audio[1].data()};juce::AudioBuffer<float> fxView(fxChannels,2,n);if(!sidPlayerFx.processLocked(fxView,&fxRouting,silence,sidComparingOriginal())){rendered=false;break;}}
     if(silence){for(size_t c=sidPlayerFx.hasActiveFx()?2:0;c<audio.size();++c)std::fill_n(audio[c].data(),n,0.f);}
     for(size_t c=0;c<audio.size();++c)if(destinations[c])std::copy_n(audio[c].data(),n,destinations[c]+offset);
     position+=step;offset+=n;renderedFrames=offset;
     if(cacheTrace&&cacheWasLoop==bool(playerTrace)){auto* cacheSession=playerTrace?playerTrace.get():sidSession->capturedSession();if(cacheSession)sidTraceScrubCache->put(position,sliceAutomation?effective:traceBase,*cacheSession);}
     if(looping&&sidLoopAtEnd(position,end,speed)){
      if(rewindMixLoop(position)){appliedSliceMix=false;}else if(playerTrace){resetPlayerLoopLocked(region->start);position=region->start*sidHostRate.load();appliedSliceMix=false;}
      else if(activatePreparedLoopLocked(position)){playerTrace->setPlaybackRate(speed,rates.tempo);position=region->start*sidHostRate.load();appliedSliceMix=false;}
      else break; // first pass only, until the seek worker has prepared the source
     }
    }
    if(!rendered){buffer.clear();sidError.store(true);sidPlaying.store(false);sidStopped=true;sidTransportEngaged.store(false);sidTriggerOwns=false;}
    if(sidPlaying.load()&&!rippleSeek){sidRendered=position;if(looping&&sidLoopAtEnd(sidRendered,end,speed)){seekCaptureStartLocked();}else if(playerTrace&&sidRendered>=end){const auto target=std::llround(end);dropPlayerTraceLocked();if(sidStopped||std::abs(sidRendered-target)>1.){sidSeekTarget=target;sidSeekWake.notify_one();}}else if(!looping&&limit>=0&&sidRendered>=limit){
      if(sliceAutomation){sidDelay.delaySpeed=float(60000./(bpm*ms));sidDelay.feedback=sidValue(40)/100.;sidDelay.volume=sidValue(41)/100.;sidDelay.pingpong=sidValue(44)>0?1.f:0.f;}
      if(!sidTailStarted){sidTailStarted=true;sidFxDrainFrames=sidPlayerFx.latency();sidPauseFrames=sidRealtimePauseFrames(sidPauseAfterMs.load(),sidHostRate.load())+sidFxDrainFrames;}
      const int tail=int(std::min<std::int64_t>(sidPauseFrames,available-count));const std::array<float,2> noSend{};
      for(int i=0;i<tail;++i){std::array<float,14> frame{};if(sidPauseFrames-i>sidFxDrainFrames)sidProcessWet(frame,sidDelay,delayOutput,bpm,master,width,&noSend);for(size_t c=0;c<frame.size();++c)if(destinations[c])destinations[c][count+i]=frame[c];}
      // Source frames end here, not the hosted FX clock. Remaining samples
      // (including after the configured pause) are processed below.

      sidPauseFrames-=tail;if(sidPauseFrames<=0){sidTailStarted=false;sidPlaying.store(false);sidStopped=true;sidDelay.clearDelay();sidAdvanceOwned.store(sidTriggerOwns);sidAdvance.store(!isNonRealtime());if(isNonRealtime()){sidTransportEngaged.store(false);sidTriggerOwns=false;}}}}

    if(rendered&&renderedFrames<available&&sidPlayerFx.hasActiveFx()){juce::AudioBuffer<float> rest(main.getArrayOfWritePointers(),2,intro+renderedFrames,available-renderedFrames);if(!sidPlayerFx.processIdleLocked(rest,sidComparingOriginal())){buffer.clear();sidError.store(true);sidPlaying.store(false);sidStopped=true;sidTransportEngaged.store(false);sidTriggerOwns=false;sidAdvance.store(false);}}
   }else clockSidFx(true);
   midi.clear();return;
   }
  }else if(!songPriority&&dawRoute.allowLocalPlayer&&((sidMode.load()&&!hostTimelineRunning)||sidWasActive||sidTransportEngaged.load())){clockSidFx(true);midi.clear();return;}
 }
 // Run after the synth path (also on its early returns). Never feed MIDI
 // synth audio into the rack. A visible player can still emit its old tail.
 struct SidFxIdleClock {const decltype(clockSidFx)& tick;bool audible;~SidFxIdleClock(){tick(audible);}} fxIdleClock{clockSidFx,dawRoute.allowLocalPlayer&&sidMode.load()&&!songPriority};
 if(sidWasActive){sidWasActive=false;trackerRequested.store(0);}
#if !defined(BISCOT_PORTABLE_PLAYER)
 if(dawRoute.playerHost){midi.clear();return;}
#endif
#endif
 // UI -> audio command only; no locks and no reading the editable bank.
 // Apply F2 mixer edits without rebuilding the running Song or touching maps.
 const auto liveRevision=songMixerRevision.load(std::memory_order_acquire);
 if(liveRevision!=songMixerLastRevision){
  songMixerLastRevision=liveRevision;
  if(songTransport.running && songPlayingNumber.load(std::memory_order_relaxed)==songPendingMixerSong.load(std::memory_order_relaxed))
   for(int i=0;i<3;++i)songMixer[(size_t)i]=songPendingMixer[(size_t)i].load(std::memory_order_relaxed);
 }
 // Host song automation: selection does not trigger playback. The explicit
 // Stop/Pause/Play envelope owns transport only after Play is requested.
 // The host's Stop->Play edge restarts a held Play selection from row zero.
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 const bool hostPlaying=dawRoute.trackerHost;
#else
 const bool hostPlaying=hostPosition&&hostPosition->getIsPlaying();
#endif
 const bool transportStarted=hostPlaying&&!hostTransportLastPlaying;
 const bool transportStopped=!hostPlaying&&hostTransportLastPlaying;
 hostTransportLastPlaying=hostPlaying;
 const int hostSelection=hostSongTriggerParameter
  ?juce::jlimit(0,99,juce::roundToInt(hostSongTriggerParameter->load(std::memory_order_relaxed))):0;
 const int hostTransport=hostSongTransportParameter
  ?juce::jlimit(0,2,juce::roundToInt(hostSongTransportParameter->load(std::memory_order_relaxed))):0;
 const bool hostCommandChanged=hostTransport!=hostSongLastTransport;
 hostSongLastSelection=hostSelection;
 hostSongLastTransport=hostTransport;
 if(transportStopped){
  hostSongPending=-1;
  if(hostSongPlaying||hostSongPaused){songRequested.store(-1,std::memory_order_release);hostSongPlaying=false;}
  hostSongPaused=false;
 }
 if(hostCommandChanged){
  if(hostTransport==0){
   hostSongPending=-1;
   if(hostSongPlaying||hostSongPaused){songRequested.store(-1,std::memory_order_release);hostSongPlaying=false;}
   hostSongPaused=false;
  }else if(hostTransport==1){
   hostSongPending=-1;
   if(hostSongPlaying && songTransport.running && !hostSongPaused){
    for(int lane=0;lane<3;++lane)songReleaseLane(lane);
    hostSongPaused=true;
    songPlaybackStatus.store(2,std::memory_order_relaxed);
   }else if(hostPlaying&&!hostSongPlaying&&songPlaybackStatus.load()==0){hostSongPaused=true;songPlaybackStatus.store(2,std::memory_order_relaxed);}
  }else if(hostTransport==2){
   if(hostSongPlaying && hostSongPaused && songTransport.running){
    hostSongPaused=false;
    songPlaybackStatus.store(1,std::memory_order_relaxed);
   }else if(hostPlaying){
    hostSongPaused=false;hostSongPending=hostSelection;
   }
  }
 }
 if(transportStarted && hostTransport==1 && songPlaybackStatus.load()==0){hostSongPaused=true;songPlaybackStatus.store(2,std::memory_order_relaxed);}
 if(transportStarted && !hostSongPaused &&
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
  hostTransport!=1
#else
  hostTransport==2
#endif
 ) hostSongPending=hostSelection;
 // A song is not started while the DAW is stopped: a later Play edge will
 // initiate it. Selecting a different Song while running never restarts it.
 if(hostPlaying && hostSongPending>=0){
  const auto bank=songChainMap.load(std::memory_order_acquire);
  if(bank && bank->byNumber[(size_t)hostSongPending]){
   songRequested.store(5000+hostSongPending,std::memory_order_release);
   hostSongPending=-1;hostSongPlaying=true;hostSongPaused=false;
  }
 }
 if(dualRuntimeActive&&(songRequested.load()!=0||trackerRequested.load()!=0||dualTrackerMidi(midi)))resetDualRuntime();
 const int songCommand=songRequested.exchange(0,std::memory_order_acq_rel);
 if(songCommand!=0){
  if(anySoundTrackerActive())clearSoundTracker();
  if(songCommand<5000){hostSongPlaying=false;hostSongPaused=false;hostSongPending=-1;} // manual transport takes ownership
  const int patternStopped=trackerRequested.exchange(0,std::memory_order_acq_rel);
  (void)patternStopped;
  trackerReleaseNote();trackerTransport.stop();trackerReleaseArpActive=false;
  trackerMidiTriggerNote=-1;trackerPlaybackStatus.store(0,std::memory_order_relaxed);
  songStopAudio(songCommand==-2);
  if(songCommand>0){
   trackerClearOverrides();
   songMidiTriggerNote=-1;
   songChainSnapshot=songChainMap.load(std::memory_order_acquire);
   for(auto& fx:songFx)fx.resetSidechain();
   if(songCommand>=5000){
    const int selected=songCommand-5000;
    const auto bank=songChainSnapshot;
    if(bank && selected>=0 && selected<100 && bank->byNumber[(size_t)selected])
     songBegin(bank->byNumber[(size_t)selected],0);
   }else songBegin(songPlayable.load(std::memory_order_acquire),songCommand-1);
  }else if(songCommand==-3 || songCommand==-4){
   trackerClearOverrides();
   // -3 is the F2 row audition: no chaining. -4 is a faithful file playback
   // that may follow Song End only to another Song embedded in that file.
   const bool library=(songCommand==-4);
   songLibraryPreviewRunning=library;
   // Each preview starts from its own FX controls, never the previous Song's
   // feedback/ping-pong state. Clearing the logical history allocates nothing.
   for(auto& fx:songFx)fx.resetForAudition();
   songChainSnapshot=library?songLibraryChainMap.load(std::memory_order_acquire):nullptr;
   const int divisions=library?songLibraryPreviewDivisions.load(std::memory_order_acquire):0;
   songLibraryPreviewSamplesLeft=divisions>0
    ?(double)divisions*TrackerSongTransport::gridSamples(sampleRateHz,tempoBpm,1.): -1.;
   songBegin(songPreviewPlayable.load(std::memory_order_acquire),0);
   songPlaybackStatus.store(3,std::memory_order_relaxed);
  }
 }
 const int trackerCommand=trackerRequested.exchange(0,std::memory_order_acq_rel);
 if(trackerCommand!=0){
  if(anySoundTrackerActive())clearSoundTracker();
  if(songTransport.running) songStopAudio(false);
  songMixActive=false;
  trackerReleaseNote();trackerReleaseArpActive=false;trackerMidiTriggerNote=-1;
  if(trackerCommand>0)trackerClearOverrides();
  const int audible=trackerTransport.currentStep;
  trackerTransport.stop();
  if(trackerCommand>0){
   const bool fromLibrary=trackerCommand>=3073;
   trackerPlaybackSnapshot=fromLibrary?trackerLibraryPlayable.load(std::memory_order_acquire)
                                      :trackerPlayable.load(std::memory_order_acquire);
   if(trackerPlaybackSnapshot){
    const bool audition=!fromLibrary&&trackerCommand>=2049;
    const int wanted=fromLibrary?trackerCommand-3073:(audition?trackerCommand-2049:trackerCommand-1);
    trackerTransport.start(wanted,*trackerPlaybackSnapshot,audition,
     fromLibrary?trackerLibraryPreviewSteps.load(std::memory_order_acquire):0);
    trackerPlaybackStatus.store(fromLibrary||audition?3:1,std::memory_order_relaxed);
   }
  }else{
   // Tracker's temporary MIDI routing must not leak into live keyboard play.
   trackerOverrideMask[3].store(false,std::memory_order_relaxed);
   trackerPlaybackStatus.store(trackerCommand==-2?2:0,std::memory_order_relaxed);
   trackerAudibleStep.store(audible,std::memory_order_relaxed);
   trackerPlaybackSnapshot.reset();
   if(idleSleep.asleep)trackerClearOverrides();
  }
 }
 #if !defined(BISCOT_PORTABLE_PLAYER)
 #if defined(BISCOT_NATIVE_SID_PLAYER)
 runOpl=!synthOnlyEngine&&param(oplSynthEnable)>.5f&&!trackerTransport.running&&!songTransport.running&&!trackerReleaseArpActive&&!trackerStepRecording.load();
 if(runOpl){
  OplControls patch{};for(unsigned i=0;i<oplCount;++i)patch[i]=param(oplSynthBase+int(i));
  std::array<unsigned,9> modes{},sizes{};for(unsigned i=0;i<9;++i){modes[i]=unsigned(param(oplSynthModeFirst+int(i)));sizes[i]=unsigned(param(oplSynthSizeFirst+int(i)));}
  oplSynth.configure(true,patch,unsigned(param(oplSynthLayout)),modes,sizes);
  oplMidiBuffer.clear();oplOtherMidi.clear();
  for(const auto ev:midi){const auto* d=ev.data;const bool fm=ev.numBytes>=1&&d[0]>=0x80&&d[0]<0xf0&&oplSynth.channel((d[0]&15)+1);(fm?oplMidiBuffer:oplOtherMidi).addEvent(d,ev.numBytes,ev.samplePosition);}
  midi.swapWith(oplOtherMidi);oplSplit=true;
 }
 #endif
 const bool dualLive=dualEngine&&dualSidEnabled()&&!samplerAudioPage&&!trackerTransport.running&&!songTransport.running&&!trackerReleaseArpActive&&(!trackerOverridesEnabled.load(std::memory_order_relaxed)||(soundTrackerActiveMode==2))&&!trackerStepRecording.load()&&!dualTrackerMidi(midi);
 if(dualLive){
  double bpm=tempoBpm;bool playing=lastPlaying;
  if(hostPosition){if(auto b=hostPosition->getBpm())bpm=juce::jlimit(1.,999.,*b);playing=hostPosition->getIsPlaying();}
  renderDualSynth(buffer,midi,bpm,playing);return;
 }
 if(dualRuntimeActive)resetDualRuntime();
 #endif
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 if(fragmentSynthMode()&&!samplerAudioPage&&!trackerTransport.running&&!songTransport.running&&!trackerReleaseArpActive&&!trackerStepRecording.load()){
  if(anySoundTrackerActive())clearSoundTracker();
  if(!idleSleep.asleep){onMidi(juce::MidiMessage::allSoundOff(1));enterColdIdle();}
  if(hostPosition)if(auto bpm=hostPosition->getBpm())tempoBpm=juce::jlimit(1.,999.,*bpm);
  renderFragmentSynth(buffer,midi);renderDigiBlock(buffer,midi);renderFragmentBlock(buffer,midi);return;
 }
 resetFragmentSynth();
#endif
 const bool singleSoundTracker=requestedSoundTrackerMode()==1&&!samplerAudioPage&&!trackerTransport.running&&!songTransport.running&&!trackerReleaseArpActive&&!trackerStepRecording.load()&&(!trackerOverridesEnabled.load(std::memory_order_relaxed)||soundTrackerActiveMode==1);
 if(singleSoundTracker){prepareSoundTrackerMode(1);resolveSoundTrackerResources();setSoundTrackerPitch(false);}
 else if(anySoundTrackerActive())clearSoundTracker();
 struct SoundTrackerContextReset{const BiscotProcessor*& p;~SoundTrackerContextReset(){p=nullptr;}} soundContextReset{soundTrackerRenderOwner};
 soundTrackerRenderOwner=singleSoundTracker?this:nullptr;
 // The JSFX returns immediately for a cold idle block. In particular, the
 // 16-channel arp list must not be rebuilt 3 times per block in silence.
 // MIDI-bearing blocks still go through the original sample-offset loop.
 const bool coldIdleNoMidi=idleSleep.asleep && midi.isEmpty() && !trackerTransport.running && !songTransport.running && !trackerReleaseArpActive && !soundTrackerRunning();
 if(!coldIdleNoMidi){
  lfoUsedCached=determineUsedLfos([this](int index){return param(index);});
  releasePedalLatches(); // also honor changes to the Sustain Pedal switches
  for(int i=0;i<3;++i)if(!opPedalEnabled(i))sustainedArp.clearOperator(i);
  refreshArpPoolsIfNeeded();
 }
 if(const auto& position=hostPosition;position){
  if(auto bpm=position->getBpm())tempoBpm=juce::jlimit(1.,999.,*bpm);
  // JUCE 8 getIsPlaying() returns bool, not std::optional<bool>.
  // Restart free-running LFO phases only on the stopped -> playing edge.
  const bool running=position->getIsPlaying();
  if(!running && lastPlaying && songTransport.running){songStopAudio(false);songMidiTriggerNote=-1;}
  if(running && !lastPlaying){
   for(int i=0;i<3;++i)if(param(122+i*23)<0.5f){lfos[(size_t)i].phase=param(131+i*23);lfos[(size_t)i].age=0;lfos[(size_t)i].cycles=0;}
  }
  lastPlaying=running;
 }
 if(coldIdleNoMidi){
  // Outputs are already zero, no audio-view creation, MIDI iterator, oscillator,
  // filter, modulation, pool preparation or sample loop. Preserve Free clocks.
  advanceIdleLfos(buffer.getNumSamples());
  renderDigiBlock(buffer,midi);
#if defined(BISCOT_NATIVE_SID_PLAYER)
  renderFragmentBlock(buffer,midi);
#endif
  return;
 }
 // Resolve bus views once per block: never allocate/copy bus metadata in @sample.
 auto mix=getBusBuffer(buffer,false,0);
 auto op1=getBusBuffer(buffer,false,1);
 auto op2=getBusBuffer(buffer,false,2);
 auto op3=getBusBuffer(buffer,false,3);
 auto filterOut=getBusBuffer(buffer,false,4);
 auto extraOut=getBusBuffer(buffer,false,5);
 auto extraOut2=getBusBuffer(buffer,false,6);
 juce::MidiBuffer::Iterator it(midi);juce::MidiMessage message;int offset=0;bool more=it.getNextEvent(message,offset);
 // One immutable snapshot per block. The editor may publish newer rows,
 // but the sample loop never copies or allocates Pattern contents.
 const TrackerPlayablePattern* playback=trackerTransport.running?trackerPlaybackSnapshot.get():nullptr;
 // Zero-work idle: the output buffer was already cleared, so skip whole
 // silent spans rather than executing the SID DSP or writing zero samples.
 // MIDI is consumed at its exact sample offset, including inside these spans.
 for(int sample=0;sample<buffer.getNumSamples();){
  while(more && offset<=sample){
   if(!samplerAudioPage&&!digiConsumes(message)
#if defined(BISCOT_NATIVE_SID_PLAYER)
      &&!fragmentConsumes(message)
#endif
      &&!handleSoundTrackerMidi(message)&&!handleTrackerExternalMidi(message)&&(sidSynthAcceptsChannel(integer(param(3)),message.getChannel())||(message.isPitchWheel()&&integer(param(226))==1)))onMidi(message);
   playback=trackerTransport.running?trackerPlaybackSnapshot.get():nullptr;
   more=it.getNextEvent(message,offset);
  }
  if(songTransport.running && songPlaybackSnapshot && !hostSongPaused){
   const auto events=songTransport.tick(*songPlaybackSnapshot,sampleRateHz,tempoBpm);
   // Evaluate all three Song row control columns before any note-on.
   // This also processes effects on blank Song rows.
   for(int lane=0;lane<3;++lane)
    if(events.lanes[(size_t)lane].rowFx)
     songApplyRowFx(lane,*events.lanes[(size_t)lane].rowFx);
   bool resourceBoundary=false;
   for(const auto& laneEvent:events.lanes)
    if(laneEvent.rowStarted||laneEvent.clip||laneEvent.finished)
     {resourceBoundary=true;break;}
   if(resourceBoundary)songResolveResources(events);
   for(int lane=0;lane<3;++lane){
    const auto& e=events.lanes[(size_t)lane];
    if(e.release)songReleaseLane(lane);
    if(e.clip) songApplyStep(lane,e);
    if(e.finished)songReleaseLane(lane);
    const auto& current=songTransport.lanes[(size_t)lane];
    if(current.currentPatternStep>=0 && current.audibleClipIndex>=0 &&
       current.audibleClipIndex<(int)songPlaybackSnapshot->clips[(size_t)lane].size()){
     const auto& c=songPlaybackSnapshot->clips[(size_t)lane][(size_t)current.audibleClipIndex];
     if(current.currentPatternStep<(int)c.pattern->rows.size())
      songRunCurves(lane,c,current.currentPatternStep);
    }
   }
   if(events.finished && !songChainNext())songStopAudio(false);
   // Duration is a wall-clock audition window: the score itself is NEVER
   // truncated or shifted. This is the same output as a real Song from row 0.
   if(songLibraryPreviewRunning && songTransport.running &&
      songLibraryPreviewSamplesLeft>0 && --songLibraryPreviewSamplesLeft<=0)
    songStopAudio(false);
  }
  if(playback && trackerTransport.running){
   const auto event=trackerTransport.tick(*playback,sampleRateHz,tempoBpm);
   if(event.gateOff)trackerReleaseMono();
   if(event.startStep>=0){
    const int step=event.startStep;
    trackerAudibleStep.store(step,std::memory_order_relaxed);
    const int repeat=trackerTransport.repeatIndex;
    const double transpose=repeat<(int)playback->repeatTransposes.size()?
      playback->repeatTransposes[(size_t)repeat]:0;
    trackerApplyStep(playback->rows[(size_t)step],transpose,
                     trackerTransport.stepSamples(*playback,sampleRateHz,tempoBpm));
    trackerCurveNextSegments.fill(1);
   }
   if(trackerTransport.running && trackerTransport.currentStep>=0){
    const auto& row=playback->rows[(size_t)trackerTransport.currentStep];
    if(!row.curveIndices.empty())trackerRunCurveEvents(row);
   }
   if(!event.finished&&(trackerPolyPreviewMask.load(std::memory_order_relaxed)|| (event.startStep>=0&&playback->rows[size_t(event.startStep)].poly)))trackerSyncPolyPreview();
   if(event.finished){
    trackerReleaseNote();
    if(playback->releaseArp && !playback->rows.empty()){
     const float release=std::max(param(43),param(121));
     if(release>0.f && trackerTransport.lastNote>=0){
      trackerReleaseArpActive=true;trackerReleaseLastNote=trackerTransport.lastNote;
      trackerReleaseSamplesRemaining=std::max(1.,sampleRateHz*release);
      const int lastRepeat=juce::jmax(0,trackerTransport.repeatIndex-1);
      const double repeatSpeed=lastRepeat<(int)playback->repeatSpeeds.size()?playback->repeatSpeeds[(size_t)lastRepeat]:1.0;
      trackerReleaseStepSamples=std::max(1.,sampleRateHz/(std::max(1.,tempoBpm)/60.*4.*std::clamp(repeatSpeed,0.25,16.)));
      trackerReleaseStepRemain=0;trackerReleaseStep=0;
      trackerReleaseTranspose=lastRepeat<(int)playback->repeatTransposes.size()?playback->repeatTransposes[(size_t)lastRepeat]:0;
      // The JSFX release arp changes pitch only: the old ADSR continues
      // releasing without a new trigger, despite OP Arp Mode being enabled.
      trackerSetOverride(76,0.f);voices[0].arpPitch=0.f;
     }
    }
    trackerOverrideMask[3].store(false,std::memory_order_relaxed);
    trackerPlaybackStatus.store(0,std::memory_order_relaxed);
    if(idleSleep.asleep)trackerClearOverrides();
    // Keep the immutable snapshot until the next request.  Never destroy a
    // large Pattern while rendering a sample.
   }
  }
  if(trackerReleaseArpActive)trackerReleaseArpTick();
  if(singleSoundTracker)tickSoundTracker(tempoBpm);
  if(idleSleep.asleep){
   const int next=(trackerTransport.running||songTransport.running||soundTrackerRunning())?sample+1:(more?juce::jlimit(sample+1,buffer.getNumSamples(),offset):buffer.getNumSamples());
   advanceIdleLfos(next-sample);
   sample=next;
   continue;
  }
  float left=0,right=0;std::array<float,12> stems{};
  const bool mainOnly=renderSynthSample(left,right,stems);
  if(mix.getNumChannels()>0)mix.setSample(0,sample,left);
  if(mix.getNumChannels()>1)mix.setSample(1,sample,right);
  if(!mainOnly){
   auto put=[sample](juce::AudioBuffer<float>& out,float l,float r){
    if(out.getNumChannels()>0)out.setSample(0,sample,l);
    if(out.getNumChannels()>1)out.setSample(1,sample,r);
   };
   put(op1,stems[0],stems[1]);put(op2,stems[2],stems[3]);
   put(op3,stems[4],stems[5]);put(filterOut,stems[6],stems[7]);put(extraOut,stems[8],stems[9]);put(extraOut2,stems[10],stems[11]);
  }
  float peak=std::max(std::abs(left),std::abs(right));
  if(!mainOnly)for(const float x:stems)peak=std::max(peak,std::abs(x));
  bool noGate=heldNotes.filter.empty();
  bool vcaIdle=true;
  for(const auto& v:voices){
   noGate=noGate && !v.gate && !v.pedalLatched;
   vcaIdle=vcaIdle && v.amp.stage==0 && v.amp.level<=0.0001f;
  }
  bool fxTail=false;
  if(songFxModeActive)for(const auto& fx:songFx)fxTail=fxTail||fx.hasTail();
  if(idleSleep.observe(noGate&&!fxTail,vcaIdle&&!fxTail,peak))enterColdIdle();
  ++sample;
 }
 renderDigiBlock(buffer,midi);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 renderFragmentBlock(buffer,midi);
#endif
}
// TEST0.2.18: the Pattern bank lives in the VST3 state. This makes the bank
// self-contained in REAPER .RPP projects and in existing Alt+S .biscot presets.
// Nothing in this serializer is called from processBlock() or renderOne().
namespace {
const juce::Identifier trackerStateKey{"trackerPatternsV1"};
const juce::Identifier trackerSongStateKey{"trackerSongsV1"};
constexpr int trackerFineMagic=0x42545033,trackerFrameMagic=0x42545032,trackerMagic=0x42545031; // BTP1
void writeTrackerBank(const TrackerPatternBank& b,juce::MemoryOutputStream& o){
 bool hasFrames=false;for(const auto& [slot,p]:b.patterns)for(const auto& [st,row]:p.steps)if(!row.frames.empty())hasFrames=true;
 const bool fine=std::any_of(b.patterns.begin(),b.patterns.end(),[](const auto& entry){const auto& t=entry.second.repeatTransposes;return std::any_of(t.begin(),t.end(),[](double x){return x!=std::round(x);});});
 if(fine)hasFrames=true; // BTP3 uses the BTP2 frame layout; transpose ints are cents.
 o.writeInt(fine?trackerFineMagic:hasFrames?trackerFrameMagic:trackerMagic);o.writeInt(b.activePattern);o.writeInt((int)b.patterns.size());
 for(const auto& [slot,p]:b.patterns){
  o.writeInt(slot);o.writeString(juce::String::fromUTF8(p.name.c_str()));
  o.writeInt(p.length);o.writeInt(p.midiNote);o.writeInt(p.repeat);o.writeInt(p.releaseArp?1:0);
  for(int i=0;i<p.repeat;++i){
   o.writeDouble(i<(int)p.repeatSpeeds.size()?p.repeatSpeeds[(size_t)i]:1.0);
   o.writeInt(int(std::lround((i<(int)p.repeatTransposes.size()?p.repeatTransposes[(size_t)i]:0)*(fine?100.:1.))));
  }
  int nonempty=0;for(const auto& [st,row]:p.steps){
   if(st<0||st>=TrackerPatternBank::maxSteps)continue;
   if(!row.frames.empty()||std::any_of(row.tabs.begin(),row.tabs.end(),[](const auto& a){return !a.empty();}))++nonempty;
  }
  o.writeInt(nonempty);
  for(const auto& [st,row]:p.steps){
   if(st<0||st>=TrackerPatternBank::maxSteps)continue;
   bool any=!row.frames.empty();for(const auto& a:row.tabs)if(!a.empty())any=true;
   if(!any)continue;
   o.writeInt(st);
   for(const auto& a:row.tabs){
    o.writeInt((int)a.size());for(const auto& c:a){o.writeInt(c.id);o.writeDouble(c.value);}
   }
   if(hasFrames){o.writeInt(int(row.frames.size()));for(const auto& [f,cells]:row.frames){o.writeInt(f);o.writeInt(int(cells.size()));for(auto c:cells){o.writeInt(c.id);o.writeDouble(c.value);}}}
  }
 }
}
bool readTrackerBank(const juce::String& text,TrackerPatternBank& result){
 juce::MemoryBlock binary;
 if(text.isEmpty()||!binary.fromBase64Encoding(text)||binary.getSize()>16*1024*1024)return false;
 juce::MemoryInputStream in(binary,false);
 const auto available=[&](int64_t n){return n>=0&&in.getPosition()<=in.getDataSize()&&n<=int64_t(in.getDataSize()-in.getPosition());};
 if(!available(12))return false;
 const int magic=in.readInt();if(magic!=trackerMagic&&magic!=trackerFrameMagic&&magic!=trackerFineMagic)return false;const bool fine=magic==trackerFineMagic;const bool hasFrames=fine||magic==trackerFrameMagic;
 TrackerPatternBank fresh;fresh.patterns.clear();
 const int current=in.readInt(),count=in.readInt();
 if(current<0||current>=1000||count<0||count>1000)return false;
 for(int x=0;x<count;++x){
  if(!available(5))return false;
  const int slot=in.readInt();const auto name=in.readString();
  if(!available(16)||name.length()>1024)return false;
  const int length=in.readInt(),midi=in.readInt(),repeats=in.readInt(),release=in.readInt();
  if(slot<0||slot>=1000||length<1||length>1024||midi< -1||midi>127||repeats<1||repeats>1000)return false;
  TrackerPattern pat(false);pat.name=name.toStdString();pat.length=length;pat.midiNote=midi;pat.repeat=repeats;pat.releaseArp=release!=0;
  pat.repeatSpeeds.clear();pat.repeatTransposes.clear();
  if(!available(int64_t(repeats)*12+4))return false;
  for(int y=0;y<repeats;++y){
   const double speed=in.readDouble();const double transpose=in.readInt()/(fine?100.:1.);
   if(!std::isfinite(speed)||speed<0.25||speed>16||transpose< -96||transpose>96)return false;
   pat.repeatSpeeds.push_back(speed);pat.repeatTransposes.push_back(transpose);
  }
  const int rows=in.readInt();if(rows<0||rows>1024)return false;
  for(int y=0;y<rows;++y){
   if(!available(16))return false;const int step=in.readInt();if(step<0||step>=1024||pat.steps.count(step))return false;
   int total=0;
   for(int tab=0;tab<3;++tab){
    if(!available(4))return false;const int n=in.readInt();if(n<0||n>128-total||!available(int64_t(n)*12))return false;total+=n;
    auto& a=pat.steps[step].tabs[(size_t)tab];
    for(int z=0;z<n;++z){
     const int id=in.readInt();const double value=in.readDouble();
     if(id<0||id>10000||!std::isfinite(value))return false;
     a.push_back({id,value});
    }
   }
   if(hasFrames){
    if(!available(4))return false;const int count=in.readInt();if(count<0||count>trackerMaxStepFrames)return false;
    auto& frames=pat.steps[step].frames;
    for(int f=0;f<count;++f){if(!available(8))return false;const int index=in.readInt(),n=in.readInt();
     if(index<0||index>=trackerMaxStepFrames||n<1||n>trackerMaxFrameCells||frames.count(index)||!available(int64_t(n)*12))return false;
     auto& cells=frames[index];for(int c=0;c<n;++c){TrackerCell cell{in.readInt(),in.readDouble()};if(!c64tracker::validFrameCell(cell)||std::any_of(cells.begin(),cells.end(),[&](auto old){return old.id==cell.id;}))return false;cells.push_back(cell);}
    }
   }
  }
  if(!fresh.patterns.emplace(slot,std::move(pat)).second)return false;
 }
 fresh.activePattern=current;
 if(fresh.patterns.find(current)==fresh.patterns.end())fresh.patterns.try_emplace(current);
 if(!in.isExhausted())return false;result=std::move(fresh);return true;
}
}
// Song serialization is independent of Pattern V1. Old .biscot files remain
// readable; missing trackerSongsV1 means an empty Song bank. No audio thread IO.
namespace {
constexpr int trackerSongFineMagic=0x42545335,trackerSongTransposeMagic=0x42545334, trackerSongAutomationMagic=0x42545333, trackerSongMagic=0x42545332, trackerSongLegacyMagic=0x42545331; // BTS4 / BTS3 / BTS2 / BTS1
void writeSongBank(const TrackerSongBank& b,juce::MemoryOutputStream& out){
 bool hasAutomation=false;for(const auto& [slot,song]:b.songs)for(const auto& lane:song.lanes)for(const auto& [row,step]:lane)if(std::any_of(step.order.begin(),step.order.end(),[](int id){return c64tracker::songCell(id)!=nullptr;}))hasAutomation=true;
 const bool hasTranspose=std::any_of(b.songs.begin(),b.songs.end(),[](const auto& entry){for(const auto& lane:entry.second.laneTransposes)if(std::any_of(lane.begin(),lane.end(),[](double n){return n!=0;}))return true;return false;});
 const bool hasRepeat=hasTranspose||hasAutomation||std::any_of(b.songs.begin(),b.songs.end(),[](const auto& entry){return entry.second.songRepeat!=1;});
 const bool fine=std::any_of(b.songs.begin(),b.songs.end(),[](const auto& entry){for(const auto& lane:entry.second.laneTransposes)if(std::any_of(lane.begin(),lane.end(),[](double x){return x!=std::round(x);}))return true;return false;});
 out.writeInt(fine?trackerSongFineMagic:hasTranspose?trackerSongTransposeMagic:hasAutomation?trackerSongAutomationMagic:hasRepeat?trackerSongMagic:trackerSongLegacyMagic);out.writeInt(b.activeSong);out.writeInt((int)b.songs.size());
 for(const auto& [slot,s]:b.songs){
  out.writeInt(slot);out.writeString(juce::String::fromUTF8(s.name.c_str()));
  out.writeInt(s.midiNote);out.writeInt(s.songEnd);out.writeInt(s.loopTarget);out.writeInt(s.chainLoop?1:0);
  out.writeInt(s.filterOwner);out.writeInt(s.filterMask);
  for(int owner:s.lfoOwners)out.writeInt(owner);
  for(int volume:s.mixerVolumes)out.writeInt(volume);
  out.writeInt(s.mixerMuteMask);out.writeInt(s.mixerSoloLane);if(hasRepeat)out.writeInt(s.songRepeat);
  for(int lane=0;lane<3;++lane){
   out.writeInt(s.laneLengths[(size_t)lane]);
   const int repeats=s.laneRepeats[(size_t)lane];out.writeInt(repeats);
   for(int i=0;i<repeats;++i)
    out.writeDouble(i<(int)s.laneSpeeds[(size_t)lane].size()?s.laneSpeeds[(size_t)lane][(size_t)i]:1.0);
   if(hasTranspose)for(int i=0;i<repeats;++i)out.writeInt(int(std::lround((i<(int)s.laneTransposes[(size_t)lane].size()?s.laneTransposes[(size_t)lane][(size_t)i]:0)*(fine?100.:1.))));
   const auto& a=s.lanes[(size_t)lane];
   int count=0;for(const auto& [step,entry]:a)if(step>=0&&step<4096&&!entry.empty())++count;
   out.writeInt(count);
   for(const auto& [step,entry]:a){
    if(step<0||step>=4096||entry.empty())continue;
    out.writeInt(step);out.writeInt((int)entry.order.size());
    for(int id:entry.order){out.writeInt(id);out.writeDouble(entry.values[(size_t)id]);}
    // Pattern range Start and Play Length belong to the Pattern group.
    if(entry.contains(1)){
     out.writeDouble(entry.values[5]);out.writeDouble(entry.values[6]);
    }
   }
  }
 }
}
bool readSongBank(const juce::String& text,TrackerSongBank& result){
 juce::MemoryBlock binary;
 if(text.isEmpty()||!binary.fromBase64Encoding(text)||binary.getSize()>128u*1024u*1024u)return false;
 juce::MemoryInputStream in(binary,false);
 const auto available=[&](int64_t n){return n>=0 && in.getPosition()<=in.getDataSize() &&
    n<=(int64_t)(in.getDataSize()-in.getPosition());};
 if(!available(12))return false;const int magic=in.readInt();if(magic!=trackerSongFineMagic&&magic!=trackerSongTransposeMagic&&magic!=trackerSongAutomationMagic&&magic!=trackerSongMagic&&magic!=trackerSongLegacyMagic)return false;const bool hasSongRepeat=magic!=trackerSongLegacyMagic;const bool fine=magic==trackerSongFineMagic;const bool hasTranspose=fine||magic==trackerSongTransposeMagic;const bool hasAutomation=hasTranspose||magic==trackerSongAutomationMagic;
 TrackerSongBank fresh;fresh.songs.clear();
 const int current=in.readInt(),count=in.readInt();
 if(current<0||current>=100||count<0||count>100)return false;
 for(int x=0;x<count;++x){
  if(!available(4))return false;
  const int slot=in.readInt();
  if(slot<0||slot>=100||fresh.songs.count(slot))return false;
  const auto name=in.readString();
  if(name.length()>1024||!available(4*(hasSongRepeat?16:15)))return false;
  TrackerSong song;song.name=name.toStdString();
  song.midiNote=in.readInt();song.songEnd=in.readInt();song.loopTarget=in.readInt();song.chainLoop=in.readInt()!=0;
  song.filterOwner=in.readInt();song.filterMask=in.readInt();
  for(auto& v:song.lfoOwners)v=in.readInt();
  for(auto& v:song.mixerVolumes)v=in.readInt();
  song.mixerMuteMask=in.readInt();song.mixerSoloLane=in.readInt();if(hasSongRepeat)song.songRepeat=in.readInt();
  if(song.songRepeat<1||song.songRepeat>256||song.midiNote< -1||song.midiNote>127||song.songEnd< -1||song.songEnd>99||
     song.loopTarget< -1||song.loopTarget>99||song.filterOwner<1||song.filterOwner>3||
     song.filterMask<0||song.filterMask>7||song.mixerMuteMask<0||song.mixerMuteMask>7||
     song.mixerSoloLane<0||song.mixerSoloLane>3)return false;
  for(int v:song.lfoOwners)if(v<1||v>3)return false;
  for(int v:song.mixerVolumes)if(v<0||v>100)return false;
  for(int lane=0;lane<3;++lane){
   if(!available(8))return false;
   const int len=in.readInt(),repeats=in.readInt();
   if(len<1||len>4096||repeats<1||repeats>1000||!available((int64_t)repeats*(hasTranspose?12:8)+4))return false;
   song.laneLengths[(size_t)lane]=len;song.laneRepeats[(size_t)lane]=repeats;
   auto& speeds=song.laneSpeeds[(size_t)lane];speeds.clear();
   for(int i=0;i<repeats;++i){
    const double speed=in.readDouble();
    if(!std::isfinite(speed)||speed<0.25||speed>16.)return false;
    speeds.push_back(speed);
   }
   auto& trans=song.laneTransposes[(size_t)lane];trans.assign(size_t(repeats),0);if(hasTranspose)for(auto& n:trans){n=in.readInt()/(fine?100.:1.);if(n< -96||n>96)return false;}
   const int rows=in.readInt();if(rows<0||rows>4096)return false;
   auto& a=song.lanes[(size_t)lane];
   for(int r=0;r<rows;++r){
    if(!available(8))return false;
    const int step=in.readInt(),entries=in.readInt();
    if(step<0||step>=4096||entries<1||entries>(hasAutomation?int(maxSongStepCells):18)||a.count(step)||!available((int64_t)entries*12))return false;
    TrackerSongStep entry;
    for(int k=0;k<entries;++k){
     const int id=in.readInt();const double value=in.readDouble();
     if(!std::isfinite(value)||(id>24&&!hasAutomation)||!entry.insert(id))return false;
     if(const auto* def=songParam(id)){
      if(value<def->min-1.0e-7||value>def->max+1.0e-7)return false;
     }
     entry.values[(size_t)id]=value;
    }
    if(entry.contains(1)){
     if(!available(16))return false;
     entry.values[5]=in.readDouble();entry.values[6]=in.readDouble();
     if(!std::isfinite(entry.values[5])||!std::isfinite(entry.values[6])||
        entry.values[5]<0||entry.values[5]>1023||entry.values[6]<1||entry.values[6]>1024)return false;
    }
    a.emplace(step,std::move(entry));
   }
  }
  fresh.songs.emplace(slot,std::move(song));
 }
 if(!available(0)||in.getPosition()!=in.getDataSize())return false;
 fresh.activeSong=current;
 if(!fresh.songs.count(current))fresh.songs.try_emplace(current);
 result=std::move(fresh);return true;
}
}
void BiscotProcessor::commitSongState(){
 if(trackerNativeMode){commitNativeTrackerState();return;}
 // Song F2 Mute/Solo/Volume edits affect a currently playing Song next block.
 if(songPlayingNumber.load(std::memory_order_acquire)==trackerSongs.activeSong){
  if(const auto* live=trackerSongs.find(trackerSongs.activeSong)){
   songPendingEndValue.store(live->songEnd,std::memory_order_relaxed);
   songPendingEndSong.store(trackerSongs.activeSong,std::memory_order_release);
   for(int i=0;i<3;++i){
    const bool mute=(live->mixerMuteMask&(1<<i))!=0 || (live->mixerSoloLane>0&&live->mixerSoloLane!=i+1);
    songPendingMixer[(size_t)i].store(mute?0.f:(float)std::clamp(live->mixerVolumes[(size_t)i]/100.,0.,1.),std::memory_order_relaxed);
   }
   songPendingMixerSong.store(trackerSongs.activeSong,std::memory_order_relaxed);
   songMixerRevision.fetch_add(1,std::memory_order_release);
  }
 }
 songChainMap.store(std::make_shared<const TrackerSongChainMap>(compileTrackerSongChainMap(trackerSongs,trackerPatterns)),std::memory_order_release);
 songMidiMap.store(std::make_shared<const TrackerSongMidiMap>(compileTrackerSongMidiMap(trackerSongs,trackerPatterns)),std::memory_order_release);
 if(const auto* song=trackerSongs.find(trackerSongs.activeSong))
  songPlayable.store(std::make_shared<const TrackerPlayableSong>(compileTrackerSong(*song,trackerSongs.activeSong,trackerPatterns)),std::memory_order_release);
 juce::MemoryOutputStream stream;writeSongBank(trackerSongs,stream);
 state.state.setProperty(trackerSongStateKey,stream.getMemoryBlock().toBase64Encoding(),nullptr);
}
void BiscotProcessor::commitTrackerState(){
 if(trackerNativeMode){commitNativeTrackerState();return;}
 songChainMap.store(std::make_shared<const TrackerSongChainMap>(compileTrackerSongChainMap(trackerSongs,trackerPatterns)),std::memory_order_release);
 songMidiMap.store(std::make_shared<const TrackerSongMidiMap>(compileTrackerSongMidiMap(trackerSongs,trackerPatterns)),std::memory_order_release);
 if(const auto* song=trackerSongs.find(trackerSongs.activeSong))
  songPlayable.store(std::make_shared<const TrackerPlayableSong>(compileTrackerSong(*song,trackerSongs.activeSong,trackerPatterns)),std::memory_order_release);
 juce::MemoryOutputStream stream;writeTrackerBank(trackerPatterns,stream);
 trackerMidiMap.store(std::make_shared<const TrackerMidiMap>(compileTrackerMidiMap(trackerPatterns)),std::memory_order_release);
 state.state.setProperty(trackerStateKey,stream.getMemoryBlock().toBase64Encoding(),nullptr);
 soundTrackerBank.store(std::make_shared<const SoundTrackerBank>(compileSoundTrackerBank(trackerPatterns)),std::memory_order_release);
 const auto* pattern=trackerPatterns.find(trackerPatterns.activePattern);
 if(pattern)trackerPlayable.store(std::make_shared<const TrackerPlayablePattern>(compileTrackerPattern(*pattern)),
                                  std::memory_order_release);
}
void BiscotProcessor::setTrackerNativeMode(bool enabled){
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 if(dawNativeWanted.load()&&dawNativeIssued.load()){trackerNativeMode=enabled;trackerStepRecording.store(false);return;}
#endif
 clearNativeTrackerMonitorMix();
 nativeTrackerSongMode=false;stopNativeTracker();nativeTrackerCursorRow=-1;nativeTrackerCursorSlot=-1;nativeTrackerAnchorSeconds=-1.;requestTrackerStop();requestSongStop();trackerStepRecording.store(false);
 trackerNativeMode=enabled;trackerNativeChip=0;nativeTrackerReportDirty=true;++nativeTrackerExportRevision;
}
void BiscotProcessor::switchTrackerNativeChip(){
 if(!trackerNativeMode||!trackerNativeConfig.dual)return;
 stopNativeTracker();nativeTrackerCursorSlot=-1;nativeTrackerAnchorSeconds=-1.;
 const int slot=trackerEditSongs().activeSong;
 const int pattern=trackerEditPatterns().activePattern;
 trackerNativeChip=1-trackerNativeChip;state.state.setProperty("c64TrackerLastChip",int(trackerNativeChip),nullptr);
 trackerEditSongs().activeSong=slot;trackerEditSongs().at(slot);
 trackerEditPatterns().activePattern=pattern;
 auto& bank=trackerEditPatterns();
 if(!bank.find(pattern))bank.patterns.emplace(pattern,c64tracker::initialPattern());
}
void BiscotProcessor::setNativeTrackerTempo(unsigned frames){
 if(!trackerNativeConfig.validStepFrames(frames)||trackerNativeConfig.nativeStepFrames==frames)return;
 stopNativeTracker();
 trackerNativeConfig.setNativeStepFrames(frames);
 // A manual time anchor from the old tempo is no longer valid. Keep the
 // logical row/lane cursor, so the next Play uses the new frame grid.
 nativeTrackerAnchorSeconds=-1.;
 commitNativeTrackerState();
}

void BiscotProcessor::applyNativeTrackerProjectProperties(c64tracker::Config config){
 stopNativeTracker();
 // Only edit properties, never the number of banks or arrangement.
 auto& old=trackerNativeConfig;
 old.title=std::move(config.title);old.author=std::move(config.author);old.released=std::move(config.released);
 old.ntsc=config.ntsc;old.model8580=config.model8580;old.second8580=config.second8580;
 old.restoreTempo(config.bpm,int(config.nativeStepFrames));nativeTrackerAnchorSeconds=-1.;
 commitNativeTrackerState();
}
void BiscotProcessor::setNativeTrackerFixedGrid(bool fixed){
 if(trackerNativeConfig.fixedPatternGrid==fixed)return;
 stopNativeTracker();trackerNativeConfig.fixedPatternGrid=fixed;
 nativeTrackerAnchorSeconds=-1.;commitNativeTrackerState();
}
void BiscotProcessor::setNativeTrackerSongOrder(std::vector<c64tracker::SongOrderEntry> order,int loop){
 auto config=trackerNativeConfig;config.songOrder=std::move(order);config.songOrderLoop=loop;
 if(!config.songOrder.empty()){for(const auto& e:config.songOrder)if(e.pattern>=0&&e.pattern<100)for(auto& bank:trackerNativeSongs)bank.at(e.pattern);(void)c64tracker::planArrangement(config,trackerNativeSongs[0],trackerEditSongs().activeSong);}
 else config.songOrderLoop=-1;
 stopNativeTracker();trackerNativeConfig=std::move(config);nativeTrackerAnchorSeconds=-1.;commitNativeTrackerState();
}
void BiscotProcessor::commitNativeTrackerState(){
 stopNativeTracker();if(nativeTrackerSongMode)nativeTrackerAnchorSeconds=-1.;nativeTrackerPeak=0;nativeTrackerLastCycles=0;
 for(auto& b:trackerNativePatterns)c64tracker::sanitize(b);
 const int slot=trackerNativeSongs[trackerNativeChip].activeSong;
 for(auto& bank:trackerNativeSongs){bank.activeSong=slot;bank.at(slot);c64tracker::sanitize(bank);}
 // Global arrangement fields follow edits/undo/paste on either chip. Lane
 // contents and Pattern banks remain independent.
 const auto& edited=trackerNativeSongs[trackerNativeChip].at(slot);
 auto& other=trackerNativeSongs[1-trackerNativeChip].at(slot);
 other.songEnd=edited.songEnd;other.songRepeat=edited.songRepeat;
 if(edited.songEnd>=0)for(auto& bank:trackerNativeSongs)bank.at(edited.songEnd);
 juce::MemoryOutputStream p,p2,s1,s2;writeTrackerBank(trackerNativePatterns[0],p);writeTrackerBank(trackerNativePatterns[1],p2);writeSongBank(trackerNativeSongs[0],s1);writeSongBank(trackerNativeSongs[1],s2);
 auto& tree=state.state;tree.setProperty("c64TrackerPatterns",p.getMemoryBlock().toBase64Encoding(),nullptr);
 tree.setProperty("c64TrackerPatterns2",p2.getMemoryBlock().toBase64Encoding(),nullptr);
 tree.setProperty("c64TrackerSongs1",s1.getMemoryBlock().toBase64Encoding(),nullptr);tree.setProperty("c64TrackerSongs2",s2.getMemoryBlock().toBase64Encoding(),nullptr);
 const auto& c=trackerNativeConfig;
 tree.setProperty("c64TrackerDual",c.dual,nullptr);tree.setProperty("c64TrackerNTSC",c.ntsc,nullptr);
 tree.setProperty("c64Tracker8580",c.model8580,nullptr);tree.setProperty("c64TrackerSecond8580",c.second8580,nullptr);
 tree.setProperty("c64TrackerBPM",c.bpm,nullptr);tree.setProperty("c64TrackerFramesPerStep",int(c.nativeStepFrames),nullptr);tree.setProperty("c64TrackerEngineSpeed",int(c.engineMultiplier()),nullptr);tree.setProperty("c64TrackerProjectMode",int(c.effectiveProjectMode()),nullptr);tree.setProperty("c64TrackerFixedGrid",c.fixedPatternGrid,nullptr);tree.setProperty("c64TrackerSongOrder",juce::String::fromUTF8(c64tracker::songOrderText(c.songOrder).c_str()),nullptr);tree.setProperty("c64TrackerSongOrderLoop",c.songOrderLoop,nullptr);tree.setProperty("c64TrackerTitle",juce::String::fromUTF8(c.title.c_str()),nullptr);
 tree.setProperty("c64TrackerAuthor",juce::String::fromUTF8(c.author.c_str()),nullptr);tree.setProperty("c64TrackerReleased",juce::String::fromUTF8(c.released.c_str()),nullptr);
 nativeTrackerReportDirty=true;++nativeTrackerExportRevision;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(nativeTrackerSongWarmWanted)requestNativeTrackerSongWarm(false);
#endif
}
void BiscotProcessor::restoreNativeTrackerState(const juce::ValueTree& tree){
 clearNativeTrackerMonitorMix();
#if defined(BISCOT_NATIVE_SID_PLAYER)
 stopNativeTracker();clearNativeTrackerSongArchives();
#endif
 nativeTrackerSongMode=false;
 c64SavedProjectFile=juce::File{};c64SavedProjectSignature.clear();
 trackerHistoryEpoch.fetch_add(1);
 stopNativeTracker();nativeTrackerOrderRow=0;nativeTrackerCursorRow=-1;nativeTrackerCursorSlot=-1;nativeTrackerAnchorSeconds=-1.;nativeTrackerReport.reset();nativeTrackerReportError.clear();nativeTrackerReportDirty=true;++nativeTrackerExportRevision;nativeTrackerPeak=0;nativeTrackerLastCycles=0;
 trackerNativePatterns={c64tracker::initialBank(),c64tracker::initialBank()};trackerNativeSongs={};trackerNativeChip=0;trackerNativeConfig={};
 readTrackerBank(tree.getProperty("c64TrackerPatterns").toString(),trackerNativePatterns[0]);
 // TEST32.36 used a shared bank. Preserve both chips' existing references
 // by copying it once, never by aliasing the two independent banks.
 if(!tree.hasProperty("c64TrackerPatterns2"))trackerNativePatterns[1]=trackerNativePatterns[0];
 else readTrackerBank(tree.getProperty("c64TrackerPatterns2").toString(),trackerNativePatterns[1]);
 readSongBank(tree.getProperty("c64TrackerSongs1").toString(),trackerNativeSongs[0]);readSongBank(tree.getProperty("c64TrackerSongs2").toString(),trackerNativeSongs[1]);
 for(auto& b:trackerNativePatterns)c64tracker::sanitize(b);for(auto& b:trackerNativeSongs)c64tracker::sanitize(b);
 // Older presets have no repeat field; global chain comes from SID 1.
 for(const auto& [slot,song]:trackerNativeSongs[1].songs)if(!trackerNativeSongs[0].find(slot)){auto& target=trackerNativeSongs[0].at(slot);target.laneLengths={1,1,1};target.songEnd=song.songEnd;target.songRepeat=song.songRepeat;}
 for(const auto& [slot,song]:trackerNativeSongs[0].songs){auto& other=trackerNativeSongs[1].at(slot);other.songEnd=song.songEnd;other.songRepeat=song.songRepeat;}
 auto& c=trackerNativeConfig;c.dual=bool(tree.getProperty("c64TrackerDual",false));c.ntsc=bool(tree.getProperty("c64TrackerNTSC",false));
 c.model8580=bool(tree.getProperty("c64Tracker8580",true));c.second8580=bool(tree.getProperty("c64TrackerSecond8580",true));
 c.engineSpeed=unsigned(juce::jlimit(1,4,int(tree.getProperty("c64TrackerEngineSpeed",1))));
 const int mode=int(tree.getProperty("c64TrackerProjectMode",c.engineSpeed>1?2:1));c.configureProjectMode(mode==2?c64tracker::Config::ProjectMode::musicCia:c64tracker::Config::ProjectMode::gameRaster,c.engineSpeed);
 c.restoreTempo(double(tree.getProperty("c64TrackerBPM",120.)),int(tree.getProperty("c64TrackerFramesPerStep",0)));
 if(!tree.hasProperty("c64TrackerBPM"))c.setNativeStepFrames(c.nearestStepFrames(120.));
 c.fixedPatternGrid=bool(tree.getProperty("c64TrackerFixedGrid",true));
 if(!c64tracker::parseSongOrder(tree.getProperty("c64TrackerSongOrder").toString().toStdString(),c.songOrder))c.songOrder.clear();
 c.songOrderLoop=int(tree.getProperty("c64TrackerSongOrderLoop",-1));if(c.songOrderLoop< -1||c.songOrderLoop>=int(c.songOrder.size()))c.songOrderLoop=-1;
 c.title=tree.getProperty("c64TrackerTitle").toString().toStdString();c.author=tree.getProperty("c64TrackerAuthor").toString().toStdString();c.released=tree.getProperty("c64TrackerReleased").toString().toStdString();
}
namespace {
// Match the portable C64Tracker XML format, without copying the extended
// Synth Song bank (trackerSongsV1) into or out of a native project.
bool c64ProjectProperty(const juce::Identifier& id){
 const auto name=id.toString();
 return name.startsWith("c64Tracker")||name=="trackerLastMode"||name.startsWith("editorSampler1")||
  (name.startsWith("trackerSong")&&name!="trackerSongsV1");
}
}
void BiscotProcessor::resetC64TrackerProject(){
 // Only the C64 project is replaced: do not reset the synth, DAW preset,
 // MIDI routing or the SID Player playlists.
 stopNativeTracker();setTrackerNativeMode(false);
 auto& tree=state.state;
 for(int i=tree.getNumProperties()-1;i>=0;--i){
  const auto id=tree.getPropertyName(i);
  if(id.toString().startsWith("c64Tracker")||id.toString()=="trackerLastMode")
   tree.removeProperty(id,nullptr);
 }
 restoreNativeTrackerState(juce::ValueTree("C64Tracker"));
#if defined(BISCOT_NATIVE_SID_PLAYER)
 // The C64 project file owns its fragment pool, including referenced traces.
 // A new project must not retain fragments from the previous arrangement.
 restoreTrackerFragments({});
#endif
 commitNativeTrackerState();
 // A newly created project opens in the Steps region, not Length.
 tree.setProperty("c64TrackerPatternRow",0,nullptr);
 for(const auto* key:{"trackerSongLane","trackerSongLastOperator","trackerSongRow","trackerSongCell","trackerSongLogicalCell","trackerSongLastStep0","trackerSongLastStep1","trackerSongLastStep2"})tree.setProperty(key,0,nullptr);
 tree.setProperty("c64TrackerProjectOpen",false,nullptr);
 tree.setProperty("c64TrackerLastMode",false,nullptr);
 tree.setProperty("c64TrackerLastChip",0,nullptr);
 tree.setProperty("trackerLastMode",0,nullptr);
}
juce::String BiscotProcessor::c64ProjectSignature() const {
 juce::MemoryOutputStream out;
 for(auto bank:trackerNativePatterns){bank.activePattern=0;writeTrackerBank(bank,out);}
 for(auto bank:trackerNativeSongs){bank.activeSong=0;writeSongBank(bank,out);}
 const auto& c=trackerNativeConfig;
 out.writeBool(c.dual);out.writeBool(c.ntsc);out.writeBool(c.model8580);out.writeBool(c.second8580);out.writeDouble(c.bpm);out.writeInt(int(c.nativeStepFrames));out.writeInt(int(c.engineMultiplier()));out.writeInt(int(c.effectiveProjectMode()));out.writeBool(c.fixedPatternGrid);out.writeString(juce::String::fromUTF8(c64tracker::songOrderText(c.songOrder).c_str()));out.writeInt(c.songOrderLoop);
 out.writeString(juce::String::fromUTF8(c.title.c_str()));out.writeString(juce::String::fromUTF8(c.author.c_str()));out.writeString(juce::String::fromUTF8(c.released.c_str()));
 out.writeInt(fragmentRevision.load());
 return out.getMemoryBlock().toBase64Encoding();
}
bool BiscotProcessor::c64ProjectHasUnsavedChanges() const {
 return c64SavedProjectSignature.isEmpty()||c64SavedProjectSignature!=c64ProjectSignature();
}
bool BiscotProcessor::saveC64TrackerProject(const juce::File& file,bool remember){
 if(!bool(state.state.getProperty("c64TrackerProjectOpen",false)))return false;
 commitNativeTrackerState();
 juce::ValueTree tree("C64Tracker");
 for(int i=0;i<state.state.getNumProperties();++i){const auto id=state.state.getPropertyName(i);if(c64ProjectProperty(id))tree.setProperty(id,state.state.getProperty(id),nullptr);}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 tree.addChild(snapshotTrackerFragments(),-1,nullptr);
#endif
 auto xml=tree.createXml();const bool ok=xml&&file.getParentDirectory().createDirectory().wasOk()&&file.replaceWithText(xml->toString());
 if(ok&&remember){c64SavedProjectFile=file;c64SavedProjectSignature=c64ProjectSignature();}return ok;
}
bool BiscotProcessor::loadC64TrackerProject(const juce::File& file,bool remember){
 if(!file.existsAsFile()||file.getSize()>64LL*1024*1024)return false;
 auto xml=juce::XmlDocument::parse(file);if(!xml||!xml->hasTagName("C64Tracker"))return false;
 const auto tree=juce::ValueTree::fromXml(*xml);
 // Validate both banks before stopping or replacing the current project.
 TrackerPatternBank patterns;TrackerSongBank songs;
 if(!readTrackerBank(tree.getProperty("c64TrackerPatterns").toString(),patterns)||
    !readSongBank(tree.getProperty("c64TrackerSongs1").toString(),songs))return false;
 if(tree.hasProperty("c64TrackerPatterns2")&&!readTrackerBank(tree.getProperty("c64TrackerPatterns2").toString(),patterns))return false;
 if(tree.hasProperty("c64TrackerSongs2")&&!readSongBank(tree.getProperty("c64TrackerSongs2").toString(),songs))return false;
 stopNativeTracker();
 auto& target=state.state;
 for(int i=target.getNumProperties()-1;i>=0;--i){const auto id=target.getPropertyName(i);if(c64ProjectProperty(id))target.removeProperty(id,nullptr);}
 for(int i=0;i<tree.getNumProperties();++i){const auto id=tree.getPropertyName(i);if(c64ProjectProperty(id))target.setProperty(id,tree.getProperty(id),nullptr);}
 restoreNativeTrackerState(tree);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 restoreTrackerFragments(tree.getChildWithName("SIDFragments"));
#endif
 target.setProperty("c64TrackerProjectOpen",true,nullptr);if(remember){c64SavedProjectFile=file;c64SavedProjectSignature=c64ProjectSignature();}return true;
}
std::vector<int> BiscotProcessor::nativeFragmentChoices() const {
 std::vector<int> choices{-1};
#if defined(BISCOT_NATIVE_SID_PLAYER)
 const auto bank=fragmentBank.load();for(size_t i=0;i<bank->size();++i){const auto& f=*(*bank)[i];if(!f.trace)continue;for(unsigned op=0;op<f.chipCount()*3;++op)choices.push_back(int(i*45+op));}
#endif
 return choices;
}
juce::String BiscotProcessor::nativeFragmentLabel(int id) const {
 if(id<0)return "SID Fragment, Off";
#if defined(BISCOT_NATIVE_SID_PLAYER)
 const auto bank=fragmentBank.load();const unsigned slot=unsigned(id)/45,op=unsigned(id)%45;
 if(slot<bank->size()&&op<(*bank)[slot]->chipCount()*3){const auto& f=*(*bank)[slot];return "SID Fragment, "+juce::String(int(slot+1))+", "+juce::String::fromUTF8(f.name.c_str())+", SID "+juce::String(int(op/3+1))+", Operator "+juce::String(int(op%3+1));}
#endif
 return "SID Fragment, missing source";
}
c64tracker::Program BiscotProcessor::compileNativeTracker(bool pattern,int start,int limit,int lane,NativeTrackerExportWork* deferred,c64tracker::ExportProfile profile,bool playArrangement,int previewOrderRow){
 auto cfg=trackerNativeConfig;std::array<TrackerSong,2> local;
 const auto originalOrderSize=cfg.songOrder.size();
 if(previewOrderRow>=0)cfg=c64tracker::auditionOrderConfig(cfg,previewOrderRow);
 auto finishPreview=[&](c64tracker::Program p){c64tracker::remapAuditionOrderFrames(p.orderFrames,originalOrderSize,previewOrderRow);return p;};
 // A one-cell F1/row audition is not an F2 Pattern; play the requested Table window.
 if(pattern||limit>0)cfg.fixedPatternGrid=false;
 const bool arrangement=!pattern&&limit<=0&&start==0&&(!cfg.fixedPatternGrid||deferred||playArrangement);
 const int arrangementStart=trackerNativeSongs[trackerNativeChip].activeSong;
 std::vector<std::array<const TrackerSong*,2>> fragmentSources;
 std::array<const TrackerPatternBank*,2> banks{&trackerNativePatterns[0],&trackerNativePatterns[1]};
 TrackerPatternBank auditionBank;
 if(pattern){
  const auto& b=trackerNativePatterns[trackerNativeChip];const auto* p=b.find(b.activePattern);if(!p)throw std::runtime_error("Missing Pattern");
  for(auto& s:local)s.laneLengths={1,1,1};
  auto& s=local[trackerNativeChip];auto& row=s.atStep(0,0);row.insert(1);row.values[1]=b.activePattern;
  const int begin=std::clamp(start,0,p->length-1);row.values[5]=begin;row.values[6]=limit>0?std::min(limit,p->length-begin):p->length-begin;
  cfg.loop=false;
  if(limit>0){auditionBank.patterns.clear();auditionBank.patterns.emplace(b.activePattern,*p);auto& one=auditionBank.at(b.activePattern);one.repeat=1;one.repeatSpeeds.resize(1,1.);one.repeatTransposes.resize(1,0);banks[trackerNativeChip]=&auditionBank;}
 }else if(lane>=0&&lane<3&&limit>0){
  const auto& original=trackerNativeSongs[trackerNativeChip];const auto* song=original.find(original.activeSong);const auto* step=song?song->findStep(lane,start):nullptr;
  if(!step)throw std::runtime_error("Empty Song step");
  if(step->contains(24)&&step->values[24]>=0){for(auto& songLocal:local)songLocal.laneLengths={1,1,1};auto& preview=local[trackerNativeChip];preview.filterOwner=song->filterOwner;preview.filterMask=song->filterMask;preview.laneSpeeds[lane]=song->laneSpeeds[lane];preview.laneTransposes[lane]=song->laneTransposes[lane];preview.atStep(lane,0)=*step;preview.atStep(lane,0).values[4]=1;cfg.loop=false;}
  else {
  if(!step->contains(1)||step->values[1]<0)throw std::runtime_error("Empty Song step");
  const auto& b=trackerNativePatterns[trackerNativeChip];const int slot=int(step->values[1]);const auto* patternSource=b.find(slot);if(!patternSource)throw std::runtime_error("Missing Pattern");
  for(auto& songLocal:local)songLocal.laneLengths={1,1,1};
  auto& preview=local[trackerNativeChip];preview.filterOwner=song->filterOwner;preview.filterMask=song->filterMask;preview.lfoOwners=song->lfoOwners;preview.laneSpeeds[lane]=song->laneSpeeds[lane];preview.laneTransposes[lane]=song->laneTransposes[lane];
  auto& entry=preview.atStep(lane,0);entry=*step;entry.values[4]=1;entry.values[6]=std::clamp(limit,1,int(std::max(1.,step->values[6])));
  auditionBank.patterns.clear();auditionBank.patterns.emplace(slot,*patternSource);auto& one=auditionBank.at(slot);one.repeat=1;one.repeatSpeeds.resize(1,1.);one.repeatTransposes.resize(1,0);banks[trackerNativeChip]=&auditionBank;cfg.loop=false;
  }
 }else{
  const int slot=trackerNativeSongs[trackerNativeChip].activeSong;
  for(unsigned c=0;c<2;++c){if(const auto* song=trackerNativeSongs[c].find(slot))local[c]=*song;else local[c].laneLengths={1,1,1};
   if(start>0){for(unsigned lane=0;lane<3;++lane){std::map<int,TrackerSongStep> shifted;for(const auto& [row,step]:local[c].lanes[lane])if(row>=start)shifted.emplace(row-start,step);local[c].lanes[lane]=std::move(shifted);local[c].laneLengths[lane]=std::max(1,local[c].laneLengths[lane]-start);}}
  }
  if(cfg.title.empty())cfg.title=local[0].name;
 }
 if(arrangement){const auto plan=c64tracker::planArrangement(cfg,trackerNativeSongs[0],arrangementStart);
  for(int slot:plan.songs)fragmentSources.push_back({trackerNativeSongs[0].find(slot),trackerNativeSongs[1].find(slot)});
 }else{for(auto& song:local){song.songEnd=-1;song.songRepeat=1;song.chainLoop=false;}fragmentSources.push_back({&local[0],&local[1]});}
 c64tracker::NativeFragmentBank imported;size_t importedFrames=0;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 const auto fragments=fragmentBank.load();
 for(const auto& sources:fragmentSources)for(unsigned chip=0;chip<(cfg.dual?2u:1u);++chip)if(sources[chip])for(unsigned lane=0;lane<3;++lane)for(const auto& [row,entry]:sources[chip]->lanes[lane]){
  if(row<0||row>=sources[chip]->laneLengths[lane]||!entry.contains(24)||entry.values[24]<0)continue;const int id=int(entry.values[24]);if(double(id)!=entry.values[24])throw std::runtime_error("Invalid SID Fragment source");if(imported.count(id))continue;
  const unsigned slot=unsigned(id)/45,voice=unsigned(id)%45;
  if(slot>=fragments->size()||voice>=(*fragments)[slot]->chipCount()*3)throw std::runtime_error("Missing SID Fragment source");
  const auto& f=*(*fragments)[slot];const auto traces=f.traces();const auto trace=traces[voice/3];
  if(!trace||f.playbackOrder!=FragmentOrder::forward)throw std::runtime_error("SID Fragment requires a forward register trace");
  const double clock=trace->initial.clock,rate=cfg.frameRate();
  const double begin=std::max(0.,f.startSeconds-f.traceStart),end=std::min(double(trace->cycles)/clock,f.endSeconds-f.traceStart);
  if(end<=begin)throw std::runtime_error("Empty SID Fragment trace");
  const double frames=std::ceil((end-begin)*rate);
  if(frames>c64tracker::maxSongFrames||importedFrames+size_t(frames)>6u*c64tracker::maxSongFrames)throw std::runtime_error("SID Fragment exceeds C64 frame capacity");importedFrames+=size_t(frames);
  c64tracker::NativeFragmentVoice data;data.sourceOperator=voice%3;data.sourceClock=clock;data.frames.reserve(size_t(frames));
  data.originalBpm=f.mix[sidSourceBpmIndex];data.bpmSync=f.mix[sidTempoSyncIndex]>.5f;
  data.tempo=f.mix[sidTempoIndex];data.varispeed=f.mix[sidSpeedIndex];
  data.sourceFrames=(end-begin)*rate;
  if(limit>0&&!pattern)data.previewFrames=std::ceil(limit*cfg.stepFrames());
  std::array<uint8_t,25> regs{};std::copy_n(trace->initial.registers.begin(),25,regs.begin());size_t event=0,reset=0,regionIndex=0;
  // Avoid copying the large fragment control bank unless a subslice actually has automation.
  auto localSound=std::make_unique<SidFragment>(f);const auto& regions=f.subslices->regions;
  for(size_t frame=0;frame<size_t(frames);++frame){const auto until=uint64_t(std::min(end*clock,(begin+double(frame+1)/rate)*clock));
   while(true){const auto e=event<trace->events.size()?trace->events[event].cycle:UINT64_MAX;const auto z=reset<trace->resets.size()?trace->resets[reset].cycle:UINT64_MAX;if(std::min(e,z)>=until)break;
    if(z<=e){std::copy_n(trace->resets[reset++].state.registers.begin(),25,regs.begin());}else {const auto& w=trace->events[event++];if(w.address<25)regs[w.address]=w.value;}}
   const double position=f.traceStart+begin+double(frame)/rate;
   while(regionIndex<regions.size()&&position>=regions[regionIndex].end)++regionIndex;
   const SidFragment* sound=&f;
   if(regionIndex<regions.size()&&position>=regions[regionIndex].start&&!regions[regionIndex].lanes.empty()){
    *localSound=f;fragmentApplyRegionSound(*localSound,regions[regionIndex],position);sound=localSound.get();
   }
   const auto& clip=*sound;auto edited=regs;const unsigned op=voice%3,base=op*7,sourceChip=voice/3;const auto mix=[&](size_t k){return double(clip.mix[sidChipParameter(k,sourceChip)]);};const unsigned vi=sidVoiceIndex(op);
   const auto& env=clip.envelopes[sourceChip];data.addModulation(frame,{clip.modulation[sourceChip],env.filter,env.filterDepth});
   const unsigned raw=unsigned(regs[base])|(unsigned(regs[base+1])<<8);double hz=raw*clock/16777216.;
   if(raw&&clip.keyAbsolute[voice])hz=440.*std::exp2((clip.fixedNote[voice]-69.)/12.);
   hz*=std::exp2((clip.transpose+clip.fine/100.+mix(vi+4)*12.+mix(vi+5)+mix(vi+6)/100.)/12.);
   const unsigned pitch=c64tracker::quantize(hz*16777216./clock,65535);edited[base]=uint8_t(pitch);edited[base+1]=uint8_t(pitch>>8);
   const unsigned pw=c64tracker::quantize(sidScaleRegister(double(unsigned(regs[base+2])|(unsigned(regs[base+3]&15)<<8)),2048.,mix(sidShapeIndex(op,2))/100.)+mix(vi+8)*4096./100.,4095);edited[base+2]=uint8_t(pw);edited[base+3]=uint8_t(pw>>8);
   const auto replacements=sidVoiceWaveReplacements(op,mix);unsigned wave=unsigned(regs[base+4]>>4);if(mix(vi+7)>0.&&mix(vi+7)<=8.)wave=unsigned(mix(vi+7));else if(mix(vi+7)<0.)wave=0;else if(mix(vi+7)==0.){const auto replacement=sidReplaceWave(wave,replacements);if(replacement==16)wave=0;else if(replacement<=8)wave=replacement;}
   const bool solo=mix(3)>0||mix(12)>0||mix(21)>0||mix(30)>0;
   if(mix(vi)<=0||mix(vi+1)>0||(solo&&mix(vi+2)<=0))wave=0;
   // Hardware voice-3-off suppresses unfiltered source voice 3, even if mapped elsewhere.
   if(op==2&&(regs[24]&128)&&!(regs[23]&4))wave=0;
   edited[base+4]=uint8_t(fragmentAudioControl((regs[base+4]&15)|(wave<<4),env.voice[op]));
   const unsigned cutoff=c64tracker::quantize(sidScaleRegister(double((regs[21]&7)|(unsigned(regs[22])<<3)),1023.5,mix(sidCutoffDepthIndex)/100.)+mix(33)*2047./100.,2047);edited[21]=uint8_t(cutoff&7);edited[22]=uint8_t(cutoff>>3);
   const unsigned resonance=c64tracker::quantize(double(regs[23]>>4)+mix(34)*15./100.,15);const unsigned routing=mix(38)>0?0:mix(36)>0?unsigned(mix(36)-1):(regs[23]&7);edited[23]=uint8_t((resonance<<4)|(regs[23]&8)|routing);
   if(mix(35)>0)edited[24]=uint8_t((regs[24]&0x8f)|(unsigned(mix(35)-1)<<4));
   data.frames.push_back(edited);
  }
  imported.emplace(id,std::move(data));
 }
#endif
 if(deferred){
  if(!arrangement)throw std::logic_error("Offline export requires a complete arrangement");
  // Copy the editable banks and converted fragment inputs on the message
  // thread. The worker must not touch the processor, host or JUCE state.
  *deferred=[cfg,patternBanks=trackerNativePatterns,songBanks=trackerNativeSongs,arrangementStart,profile,
             playArrangement,previewOrderRow,originalOrderSize,fragments=std::move(imported)](const c64tracker::DeepCompileOptions& deep){
   if(playArrangement){
    auto p=c64tracker::compileArrangement(cfg,{&patternBanks[0],&patternBanks[1]},{&songBanks[0],&songBanks[1]},arrangementStart,&fragments,&deep);
#if defined(BISCOT_NATIVE_SID_PLAYER)
    if(cfg.usesCia()&&!p.fits()){
     auto input=c64tracker::resolveNativeArrangement(cfg,{&patternBanks[0],&patternBanks[1]},{&songBanks[0],&songBanks[1]},arrangementStart,&fragments,nullptr,&deep);
     p=c64tracker::compileGeneralNative(input,c64tracker::ExportProfile::fast,&deep);
    }
#endif
    c64tracker::remapAuditionOrderFrames(p.orderFrames,originalOrderSize,previewOrderRow);
    return p;
   }
   if(profile==c64tracker::ExportProfile::legacy){
    auto p=c64tracker::compileArrangement(cfg,{&patternBanks[0],&patternBanks[1]},{&songBanks[0],&songBanks[1]},arrangementStart,&fragments,&deep);
#if defined(BISCOT_NATIVE_SID_PLAYER)
    deep.update(99);
    auto m=c64tracker::measureNominalCycles(p,80000000,true);
    if(m.complete){p.zeroPageBytes=m.zeroPageBytes;p.monitor.nominalMeasurementAttempted=true;p.monitor.nominalFrameCycles=std::move(m.frames);p.monitor.nominalPeakCycles=m.peak;p.monitor.nominalMeanCycles=m.mean;}
#endif
    return p;
   }
#if defined(BISCOT_NATIVE_SID_PLAYER)
   auto input=c64tracker::resolveNativeArrangement(cfg,{&patternBanks[0],&patternBanks[1]},{&songBanks[0],&songBanks[1]},arrangementStart,&fragments,nullptr,&deep);
   return c64tracker::compileGeneralNative(input,profile,&deep,true);
#else
   throw std::runtime_error("Native C64 compiler unavailable in this build. Select Legacy explicitly.");
#endif
  };return {};
 }
 auto preview=arrangement?c64tracker::compileArrangement(cfg,banks,{&trackerNativeSongs[0],&trackerNativeSongs[1]},arrangementStart,&imported)
                         :c64tracker::compileSong(cfg,banks,{&local[0],&local[1]},&imported);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 // Keep the buffered audition at 1x and whenever it fits. If the
 // tighter multispeed budget requires a faster writer, verify the same
 // resolved timeline rather than lowering the engine speed or skipping ticks.
 if(cfg.usesCia()&&!preview.fits()){
  c64tracker::NativeResolvedInput input;
  if(arrangement)input=c64tracker::resolveNativeArrangement(cfg,banks,{&trackerNativeSongs[0],&trackerNativeSongs[1]},arrangementStart,&imported);
  else {auto metadata=c64tracker::compileSong(cfg,banks,{&local[0],&local[1]},&imported,nullptr,true,nullptr,nullptr,nullptr,nullptr,&input);
   input.rowFrames=std::move(metadata.rowFrames);input.patternFrames=std::move(metadata.patternFrames);input.orderFrames=std::move(metadata.orderFrames);}
  return finishPreview(c64tracker::compileGeneralNative(input,c64tracker::ExportProfile::fast));
 }
#endif
 return finishPreview(std::move(preview));
}
BiscotProcessor::NativeTrackerExportWork BiscotProcessor::prepareNativeTrackerExport(c64tracker::ExportProfile profile){
 NativeTrackerExportWork work;compileNativeTracker(false,0,0,-1,&work,profile);return work;
}
unsigned BiscotProcessor::verifyNativeTrackerExport(const c64tracker::Program& p){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 return c64tracker::verifiedNominalPeak(p);
#else
 (void)p;return 0;
#endif
}
BiscotProcessor::NativeTrackerExportStamp BiscotProcessor::nativeTrackerExportStamp()const noexcept{
 return {nativeTrackerExportRevision.load(),fragmentRevision.load(),trackerNativeSongs[trackerNativeChip].activeSong};
}
void BiscotProcessor::rememberNativeTrackerExportReport(NativeTrackerExportStamp stamp,const c64tracker::Program& p){
 if(stamp==nativeTrackerExportStamp())nativeTrackerLastCompiledReport=NativeTrackerCompiledReport{
  stamp,p.profile,p.sidFileSize(),p.image.size(),p.bssBytes,p.zeroPageBytes,p.monitor.nominalPeakCycles,
  p.monitor.nominalMeanCycles,double(p.config.cyclesPerFrame()),!p.monitor.nominalFrameCycles.empty(),p.changedWriteTiming,p.nativeMathKernel,p.nativePhraseKernel,p.nativeModulationKernel,p.nativeLaneKernel};
}
juce::String BiscotProcessor::startNativeTracker(bool pattern,int start,int limit,int lane,bool playArrangement,bool forceAudition,int previewFrame){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 try{const bool micro=limit>0;if(micro&&((!forceAudition&&nativeTrackerSongMode)||nativeTrackerPlaying()))return {};if(playArrangement&&!micro){setNativeTrackerPlaybackMode(true);requestTrackerStop();requestSongStop();return seekNativeTrackerSong(0.,true,true,-1);}if(micro)stopNativeTrackerAudition();else stopNativeTracker();auto program=compileNativeTracker(pattern,start,limit,lane,nullptr,c64tracker::ExportProfile::legacy,playArrangement);
  if(!program.fits()){if(!pattern&&!micro&&start==0&&(!trackerNativeConfig.fixedPatternGrid||playArrangement)){nativeTrackerReport=std::move(program);nativeTrackerReportDirty=false;}return "C64 RAM or CPU budget exceeded";}
  requestTrackerStop();requestSongStop();
  const double sr=getSampleRate()>0?getSampleRate():44100.;
  auto preview=std::make_shared<c64tracker::Session>(std::move(program),sr,!pattern&&!micro,micro);
  if(!pattern&&!micro&&start==0&&(!trackerNativeConfig.fixedPatternGrid||playArrangement)){nativeTrackerReport=preview->program;nativeTrackerReportError.clear();nativeTrackerReportDirty=false;nativeTrackerLastCycles=0;}
  if(previewFrame>=0){
   const auto& rows=preview->program.patternFrames[trackerNativeChip*3];
   if(start<0||size_t(start)>=rows.size()||rows[size_t(start)]<0.)return "Frame outside step duration";
   if(!preview->prepareFrameAudition(unsigned(rows[size_t(start)])+unsigned(previewFrame)))return "Cannot audition frame";
  }
  if(!micro){nativeTrackerSongPlayback=playArrangement;nativeTrackerRunRequested.store(true);nativeTrackerTransport.store(preview,std::memory_order_release);}
  nativeTrackerSession.store(std::move(preview),std::memory_order_release);return {};
 }catch(const std::exception& e){return juce::String(e.what());}
#else
 (void)pattern;(void)start;(void)limit;(void)lane;return "Native SID player unavailable";
#endif
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
void BiscotProcessor::retireNativeTrackerSongArchive(std::shared_ptr<c64tracker::SongSeekArchive>& bank){
 if(!bank)return;bank->cancel();nativeTrackerRetiredArchives.push_back(std::move(bank));
}
void BiscotProcessor::clearNativeTrackerSongArchives() noexcept{
 std::lock_guard lock(nativeTrackerSeekMutex);
 nativeTrackerSongWarmWanted=false;nativeTrackerSongScrubValid=false;nativeTrackerSongResolvedAnchorValid.store(false);nativeTrackerSongSignature.clear();
 nativeTrackerSongPreparedRevision=uint64_t(-1);nativeTrackerSongPreparedFragments=-1;nativeTrackerSongPreparedRate=0.;
 if(nativeTrackerSongArchive)nativeTrackerSongArchive->cancel();
 if(nativeTrackerSuffixArchive)nativeTrackerSuffixArchive->cancel();
 for(auto& bank:nativeTrackerRetiredArchives)bank->cancel();
 nativeTrackerActiveArchive.reset();nativeTrackerSongArchive.reset();nativeTrackerSuffixArchive.reset();nativeTrackerRetiredArchives.clear();
}
void BiscotProcessor::requestNativeTrackerSongWarm(bool immediate){
 nativeTrackerSongWarmWanted=true;
 nativeTrackerSongWarmAfter=juce::Time::getMillisecondCounter()+(immediate?0u:150u);
}
std::shared_ptr<c64tracker::SongSeekArchive> BiscotProcessor::ensureNativeTrackerSongArchive(double rate,int previewRow){
 // Caller owns seekMutex; all bank copying happens on the message thread.
 const auto revision=nativeTrackerExportRevision.load();const auto fragments=fragmentRevision.load();
 const int start=trackerNativeConfig.fixedPatternGrid&&!trackerNativeConfig.songOrder.empty()?-1:trackerNativeSongs[trackerNativeChip].activeSong;
 if(nativeTrackerSongPreparedRevision!=revision||nativeTrackerSongPreparedFragments!=fragments||nativeTrackerSongPreparedRate!=rate||nativeTrackerSongPreparedStart!=start){
  auto signature=c64ProjectSignature(); // normalises active Table/Pattern slots
  signature+=trackerNativeConfig.loop?"|loop":"|no-loop";
  signature+=trackerNativeConfig.bufferedWrites?"|buffered":"|direct";
  signature+=trackerNativeConfig.optimize?"|optimized":"|reference";
  if(signature!=nativeTrackerSongSignature||nativeTrackerSongPreparedRate!=rate||nativeTrackerSongPreparedStart!=start){
   retireNativeTrackerSongArchive(nativeTrackerSongArchive);retireNativeTrackerSongArchive(nativeTrackerSuffixArchive);
   nativeTrackerSongSignature=std::move(signature);
  }
  nativeTrackerSongPreparedRevision=revision;nativeTrackerSongPreparedFragments=fragments;nativeTrackerSongPreparedRate=rate;nativeTrackerSongPreparedStart=start;
 }
 auto& bank=previewRow<0?nativeTrackerSongArchive:nativeTrackerSuffixArchive;
 if(bank&&bank->previewRow!=previewRow)retireNativeTrackerSongArchive(bank);
 if(!bank){
  NativeTrackerExportWork work;
  compileNativeTracker(false,0,0,-1,&work,c64tracker::ExportProfile::legacy,true,previewRow);
  bank=std::make_shared<c64tracker::SongSeekArchive>(rate,previewRow,[work=std::move(work)](std::stop_token stop){
   c64tracker::DeepCompileOptions options;options.progress=[&](unsigned){if(stop.stop_requested())throw std::runtime_error("C64 preparation cancelled");};
   options.update(0);auto program=work(options);options.update(100);return program;
  });
 }
 bank->selectedRow.store(std::max(0,nativeTrackerOrderRow));return bank;
}
void BiscotProcessor::serviceNativeTrackerSongWarm(){
 // The timer is the debounced message-thread producer. The worker receives
 // immutable copies only. Never compile from the audio thread or on a cursor key.
 std::lock_guard lock(nativeTrackerSeekMutex);
 nativeTrackerRetiredArchives.erase(std::remove_if(nativeTrackerRetiredArchives.begin(),nativeTrackerRetiredArchives.end(),
  [](const auto& bank){return bank->done.load();}),nativeTrackerRetiredArchives.end());
 const bool warmTarget=trackerNativeMode.load()
#if !defined(BISCOT_PORTABLE_PLAYER)
  ||(dawNativeProject.load()&&dawTransportTarget(integer(param(dawTransportTargetId)))==DawTransportTarget::tracker)
#endif
  ;
 if(!nativeTrackerSongWarmWanted||!warmTarget||int32_t(juce::Time::getMillisecondCounter()-nativeTrackerSongWarmAfter)<0)return;
 const double rate=getSampleRate()>0?getSampleRate():44100.;
 // Limit overlapping cancelled jobs during rapid edits. A Play request may
 // start immediately, but speculative work waits until capacity is free.
 if(nativeTrackerRetiredArchives.size()>=2)return;
 const auto revision=nativeTrackerExportRevision.load();
 const auto fragments=fragmentRevision.load();
 const int start=trackerNativeConfig.fixedPatternGrid&&!trackerNativeConfig.songOrder.empty()?-1:trackerNativeSongs[trackerNativeChip].activeSong;
 try{
  auto bank=nativeTrackerSongArchive;
  if(!bank||nativeTrackerSongPreparedRevision!=revision||nativeTrackerSongPreparedFragments!=fragments||nativeTrackerSongPreparedRate!=rate||nativeTrackerSongPreparedStart!=start)
   bank=ensureNativeTrackerSongArchive(rate,-1);
  const int row=std::max(0,nativeTrackerOrderRow);bank->selectedRow.store(row);
  // Rows outside musical End/Loop have independent audition archives.
  // Wait for the stopped cursor to settle before starting another job.
  if(nativeTrackerSongMode&&!nativeTrackerPlaying()){
   if(auto program=bank->program.load();program&&size_t(row)<program->orderFrames.size()&&program->orderFrames[size_t(row)]<0.)
    ensureNativeTrackerSongArchive(rate,row);
  }
 }
 catch(...){nativeTrackerSongWarmAfter=juce::Time::getMillisecondCounter()+1000u;}
}
void BiscotProcessor::cancelNativeTrackerSeekLocked() noexcept{
 if(nativeTrackerSeekWorker.joinable()){nativeTrackerSeekWorker.request_stop();nativeTrackerSeekWorker.join();}
 nativeTrackerSeeking.store(false,std::memory_order_release);
}
#endif
void BiscotProcessor::stopNativeTrackerAudition() noexcept{
#if defined(BISCOT_NATIVE_SID_PLAYER)
 auto s=nativeTrackerSession.load(std::memory_order_acquire);if(s&&s->micro)nativeTrackerSession.compare_exchange_strong(s,{});
#endif
}
void BiscotProcessor::haltNativeTrackerPlayback() noexcept{
#if defined(BISCOT_NATIVE_SID_PLAYER)
 nativeTrackerRunRequested.store(false,std::memory_order_release);nativeTrackerPausedByUser=false;
 std::lock_guard lock(nativeTrackerSeekMutex);cancelNativeTrackerSeekLocked();
 if(auto s=nativeTrackerSession.exchange({},std::memory_order_acq_rel)){if(s->wholeSong&&!s->micro)nativeTrackerPeak=std::max(nativeTrackerPeak.load(),s->peakObserved.load());const auto f=s->currentFrame.load();if(!s->micro&&f<s->program.monitor.frameCycles.size())nativeTrackerLastCycles=s->program.monitor.frameCycles[f];}
 // Retain the exact complete emulator as a possible anchor for the next Play.
#endif
}
void BiscotProcessor::stopNativeTracker() noexcept{
 nativeTrackerSongPlayback=false;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 nativeTrackerRunRequested.store(false,std::memory_order_release);nativeTrackerPausedByUser=false;
 std::lock_guard lock(nativeTrackerSeekMutex);cancelNativeTrackerSeekLocked();nativeTrackerSeekFailed.store(false);nativeTrackerTransport.store({},std::memory_order_release);nativeTrackerParked.clear();
 nativeTrackerActiveArchive.reset();nativeTrackerSeekProgram.reset();nativeTrackerSeekProgramRate=0.;
 if(auto s=nativeTrackerSession.exchange({},std::memory_order_acq_rel)){if(s->wholeSong)nativeTrackerPeak=std::max(nativeTrackerPeak.load(),s->peakObserved.load());const auto f=s->currentFrame.load();if(!s->micro&&f<s->program.monitor.frameCycles.size())nativeTrackerLastCycles=s->program.monitor.frameCycles[f];}
#endif
}
bool BiscotProcessor::nativeTrackerPlaying() const noexcept{
#if defined(BISCOT_NATIVE_SID_PLAYER)
 const auto s=nativeTrackerTransport.load(std::memory_order_acquire);return nativeTrackerRunRequested.load(std::memory_order_acquire)&&(nativeTrackerSeeking.load()||(s&&!s->failed.load()&&!s->monitorFinished.load()));
#else
 return false;
#endif
}
bool BiscotProcessor::nativeTrackerAuditionPlaying() const noexcept{
#if defined(BISCOT_NATIVE_SID_PLAYER)
 const auto s=nativeTrackerSession.load(std::memory_order_acquire);
 return s&&s->micro&&!s->failed.load()&&!s->monitorFinished.load();
#else
 return false;
#endif
}
void BiscotProcessor::setNativeTrackerPlaybackMode(bool song){
 if(nativeTrackerSongMode==song)return;
 stopNativeTracker();nativeTrackerSongMode=song;
 nativeTrackerAnchorSeconds=-1.;nativeTrackerCursorSlot=-1;
 if(song)warmNativeTrackerSong();
}
void BiscotProcessor::warmNativeTrackerSong(){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(trackerNativeMode)requestNativeTrackerSongWarm(true);
#endif
}
juce::String BiscotProcessor::toggleNativeTrackerPlaybackMode(){
 setNativeTrackerPlaybackMode(!nativeTrackerSongMode);
 return nativeTrackerSongMode?"Song Mode":"Pattern Mode";
}
juce::String BiscotProcessor::toggleNativeTracker(bool pattern,int start,bool pauseOnly,int lane){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 // Same distinction as Alt+P: Space stops at the manual anchor, Ctrl+Space
 // pauses at the actual audio position. A pending Play can also be stopped.
 if(nativeTrackerPlaying()){
  if(!pauseOnly){haltNativeTrackerPlayback();return {};}
  nativeTrackerPausedByUser=true;nativeTrackerRunRequested.store(false,std::memory_order_release);return {};
 }
 if(nativeTrackerSongMode){pattern=false;start=0;lane=0;}
 const int slot=pattern?trackerEditPatterns().activePattern:trackerEditSongs().activeSong;
 const bool sameCursor=nativeTrackerCursorPattern==pattern&&nativeTrackerCursorChip==trackerNativeChip&&nativeTrackerCursorSlot==slot&&nativeTrackerCursorRow==start&&nativeTrackerCursorLane==lane;
 if(!nativeTrackerSongMode&&!sameCursor)followNativeTrackerStep(pattern,start,lane);
 if(nativeTrackerPausedByUser){
  nativeTrackerPausedByUser=false;
  std::lock_guard lock(nativeTrackerSeekMutex);
  if(nativeTrackerSeeking.load()){nativeTrackerRunRequested.store(true);return {};}
  if(auto session=nativeTrackerTransport.load();session&&nativeTrackerSongPlayback==nativeTrackerSongMode&&session->wholeSong!=pattern&&!session->finished.load()&&!session->failed.load()){
   stopNativeTrackerAudition();session->paused.store(false);nativeTrackerSession.store(session);nativeTrackerRunRequested.store(true);return {};
  }
 }
 if(nativeTrackerSongMode&&nativeTrackerSeeking.load(std::memory_order_acquire)){
  nativeTrackerRunRequested.store(true,std::memory_order_release);return {};
 }
 // Always play from the anchor, not from where a previous Play stopped.
 return seekNativeTracker(pattern,0.,false,-1,lane,true);
#else
 (void)pattern;(void)start;(void)pauseOnly;(void)lane;return "Native SID player unavailable";
#endif
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
juce::String BiscotProcessor::seekNativeTrackerSong(double seconds,bool rewind,bool startPlayback,int orderStep){
 try{
  if(!nativeTrackerSongPlayback)stopNativeTracker();
  std::unique_lock lock(nativeTrackerSeekMutex);
  const bool pending=nativeTrackerSeeking.load(),running=nativeTrackerPlaying();
  const bool play=startPlayback||running;
  auto old=nativeTrackerTransport.load();
  const double sr=getSampleRate()>0?getSampleRate():44100.;
  if(orderStep>=0){nativeTrackerOrderRow=orderStep;nativeTrackerAnchorSeconds=-1.;nativeTrackerSongScrubValid=false;}
  if(rewind){nativeTrackerOrderRow=0;nativeTrackerAnchorSeconds=0.;nativeTrackerSongScrubValid=false;}
  const int desiredRow=std::clamp(nativeTrackerOrderRow,0,std::max(0,int(trackerNativeConfig.songOrder.size())-1));
  c64tracker::SongSeekPosition position{desiredRow,0.};
  if(rewind)position={-1,0.};
  else if(orderStep<0){
   if(pending&&!startPlayback)position=nativeTrackerSongPendingPosition;
   else if(running&&old&&!startPlayback)position={-1,double(old->samplePosition.load())/sr};
   else if(nativeTrackerAnchorSeconds>=0.){
    if(nativeTrackerSongScrubValid&&nativeTrackerSongResolvedAnchorValid.load())position={-1,double(nativeTrackerSongResolvedAnchor.load())/sr};
    else position=nativeTrackerSongScrubValid?nativeTrackerSongScrubPosition:c64tracker::SongSeekPosition{-1,nativeTrackerAnchorSeconds};
   }
   position.delta+=seconds;
  }
  cancelNativeTrackerSeekLocked();old=nativeTrackerTransport.load();
  // Stopped row navigation changes the manual anchor immediately, without
  // loading or seeking an emulator for every Up/Down. The background scanner
  // proceeds independently and prioritises the most recently selected row.
  requestNativeTrackerSongWarm(orderStep<0||play);
  if(orderStep>=0&&!play){
   nativeTrackerPausedByUser=false;nativeTrackerRunRequested.store(false);
   nativeTrackerSession.store({});nativeTrackerSongPlayback=true;
   if(nativeTrackerSongArchive)nativeTrackerSongArchive->selectedRow.store(desiredRow);
   return {};
  }
  int previewRow=-1;
  if(!rewind&&position.row>=0&&size_t(position.row)<trackerNativeConfig.songOrder.size()){
   const auto plan=c64tracker::planArrangement(trackerNativeConfig,trackerNativeSongs[0],trackerEditSongs().activeSong);
   if(std::find(plan.orderRows.begin(),plan.orderRows.end(),position.row)==plan.orderRows.end())previewRow=position.row;
  }else if(!rewind&&position.row<0&&nativeTrackerActiveArchive&&nativeTrackerActiveArchive->previewRow>=0)
   previewRow=nativeTrackerActiveArchive->previewRow;
  auto bank=ensureNativeTrackerSongArchive(sr,previewRow);
  if(bank!=nativeTrackerActiveArchive)old.reset(); // never restore across compiled programs
  nativeTrackerActiveArchive=bank;
  nativeTrackerSession.store({});nativeTrackerTransport.store({});
  const bool saveAnchor=!startPlayback&&orderStep<0;
  if(saveAnchor){nativeTrackerSongScrubPosition=position;nativeTrackerSongScrubValid=true;nativeTrackerSongResolvedAnchorValid.store(false);nativeTrackerAnchorSeconds=0.;}
  nativeTrackerSongPendingPosition=position;
  nativeTrackerPausedByUser=false;nativeTrackerSongPlayback=true;nativeTrackerSeekFailed.store(false);
  nativeTrackerRunRequested.store(play);nativeTrackerSeeking.store(true,std::memory_order_release);
  nativeTrackerSeekWorker=std::jthread([this,bank,position,saveAnchor,old=std::move(old)](std::stop_token stop)mutable{
   try{
    if(!bank->waitForProgram(stop)){if(stop.stop_requested())return;throw std::runtime_error(bank->error());}
    auto program=bank->program.load();
    uint64_t origin=0;
    // A cold seek to row zero can restore Init immediately. All non-zero
    // positions must account for the actual driver's first Play origin.
    const bool atStart=(position.row==0||position.row==bank->previewRow)&&position.row>=0&&position.seconds==0.&&position.delta==0.;
    const bool atZero=position.row<0&&position.seconds==0.&&position.delta<=0.;
    if(!atStart&&!atZero){
     if(!bank->waitForOrigin(stop)){
      if(stop.stop_requested())return;
      // The archive is an optimization, not a prerequisite for correct playback.
      c64tracker::Session originScan(*program,bank->rate,true,false);
      while(!stop.stop_requested()&&originScan.originSample()==std::numeric_limits<uint64_t>::max()&&originScan.samplePosition.load()<uint64_t(bank->rate))
       if(!originScan.render(nullptr,nullptr,64))throw std::runtime_error("C64 seek origin failed");
      if(stop.stop_requested())return;
      if(originScan.originSample()==std::numeric_limits<uint64_t>::max())throw std::runtime_error("C64 seek origin unavailable");
      origin=originScan.originSample();
     }else origin=bank->index.origin.load();
    }
    const uint64_t wanted=songSeekSample(*program,position,bank->previewRow,bank->rate,origin);
    nativeTrackerSeekTarget.store(wanted);
    const auto nearestPosition=bank->index.closestPosition(wanted);
    const uint64_t oldPosition=old?old->samplePosition.load():0;
    const bool liveNear=old&&!old->hasMonitorHistory()&&!old->monitorFinished.load()&&oldPosition<=wanted&&wanted-oldPosition<=uint64_t(bank->rate*.25);
    // Urgent requests wait for the persistent single-pass scanner, not a
    // duplicate fast-forward from the beginning. A short forward move from
    // the live clean machine can be resolved immediately.
    if(!liveNear&&wanted>bank->scannedThrough.load()&&(!nearestPosition||wanted-*nearestPosition>uint64_t(bank->rate*.25)))bank->waitForTarget(wanted,stop);
    if(stop.stop_requested())return;
    const auto point=bank->index.closest(wanted);
    std::shared_ptr<c64tracker::Session> next;
    if(old&&!old->hasMonitorHistory()&&!old->monitorFinished.load()&&oldPosition<=wanted&&(!point||oldPosition>=point->position))next=old;
    else if(point){
     next=old?old:std::make_shared<c64tracker::Session>(*program,bank->rate,true,false);
     bool restored=false;{std::lock_guard restoreLock(next->renderMutex);restored=next->restoreSeekState(*point);}
     if(!restored)next.reset();
    }
    if(!next)next=std::make_shared<c64tracker::Session>(*program,bank->rate,true,false);
    std::unique_lock renderLock(next->renderMutex);
    if(next->hasMonitorHistory()||next->samplePosition.load()>wanted){
     // An in-flight audio block can finish after the initial position read.
     // Recover the cached state instead of replaying the entire prefix.
     if(!point||!next->restoreSeekState(*point)){
      renderLock.unlock();next=std::make_shared<c64tracker::Session>(*program,bank->rate,true,false);renderLock=std::unique_lock(next->renderMutex);
     }
    }
    uint64_t at=next->samplePosition.load();
    while(at<wanted&&!stop.stop_requested()){const int n=int(std::min<uint64_t>(wanted-at,1024));if(!next->render(nullptr,nullptr,n))throw std::runtime_error("C64 seek rendering failed");at+=uint64_t(n);}
    if(!stop.stop_requested()){
     if(saveAnchor){nativeTrackerSongResolvedAnchor.store(wanted);nativeTrackerSongResolvedAnchorValid.store(true,std::memory_order_release);}
     next->paused.store(false);nativeTrackerTransport.store(next,std::memory_order_release);nativeTrackerSession.store(std::move(next),std::memory_order_release);
    }
   }catch(...){if(!stop.stop_requested()){nativeTrackerSeekFailed.store(true);nativeTrackerRunRequested.store(false);nativeTrackerTransport.store({});nativeTrackerSession.store({});}}
   nativeTrackerSeeking.store(false,std::memory_order_release);
  });
  if(startPlayback||orderStep>=0)return {};
  if(rewind)return "Song start";
  return seconds<0?"Seek backward "+juce::String(-seconds,2)+" seconds":"Seek forward "+juce::String(seconds,2)+" seconds";
 }catch(const std::exception& e){nativeTrackerSeeking.store(false);nativeTrackerRunRequested.store(false);return juce::String(e.what());}
}
#endif
juce::String BiscotProcessor::seekNativeTracker(bool pattern,double seconds,bool rewind,int step,int lane,bool startPlayback,int orderStep){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(nativeTrackerSongMode)return seekNativeTrackerSong(seconds,rewind,startPlayback,orderStep);
 try{
  if(nativeTrackerSongPlayback)stopNativeTracker();
  std::unique_lock lock(nativeTrackerSeekMutex);
  auto old=nativeTrackerTransport.load(std::memory_order_acquire);
  const bool pending=nativeTrackerSeeking.load(std::memory_order_acquire);
  const bool running=nativeTrackerPlaying();
  const bool play=startPlayback||running;
  const bool same=old&&old->wholeSong!=pattern;
  uint64_t base=pending?nativeTrackerSeekTarget.load():same&&running?old->samplePosition.load():0;
  cancelNativeTrackerSeekLocked();old=nativeTrackerTransport.load(std::memory_order_acquire);
  const double sr=getSampleRate()>0?getSampleRate():44100.;
  if(!nativeTrackerSeekProgram||nativeTrackerSeekProgramPattern!=pattern||nativeTrackerSeekProgramRate!=sr||nativeTrackerSeekFragmentRevision!=fragmentRevision.load()){
   nativeTrackerParked.clear();nativeTrackerTransport.store({});nativeTrackerSession.store({});old.reset();base=0;
   auto compiled=compileNativeTracker(pattern,0,0,-1,nullptr,c64tracker::ExportProfile::legacy,false);
   if(!compiled.fits())return "C64 RAM or CPU budget exceeded";
   nativeTrackerSeekProgram=std::make_shared<const c64tracker::Program>(std::move(compiled));
   nativeTrackerSeekProgramPattern=pattern;nativeTrackerSeekProgramRate=sr;nativeTrackerSeekFragmentRevision=fragmentRevision.load();
  }
  auto program=nativeTrackerSeekProgram;
  const auto duration=uint64_t(std::ceil(program->monitor.frameCycles.size()*sr/program->config.frameRate()));
  const auto rowSample=[&](int row,int targetLane)->uint64_t{
   const unsigned ix=trackerNativeChip*3+unsigned(pattern?0:std::clamp(targetLane,0,2));const auto& rows=pattern?program->patternFrames[ix]:program->rowFrames[ix];
   return row>=0&&size_t(row)<rows.size()&&rows[size_t(row)]>=0.?uint64_t(rows[size_t(row)]*sr/program->config.frameRate()):0;
  };
  if(startPlayback||(!pending&&!running))base=nativeTrackerAnchorSeconds>=0.?uint64_t(nativeTrackerAnchorSeconds*sr+.5):rowSample(nativeTrackerCursorRow,nativeTrackerCursorLane);
  const uint64_t loopSample=uint64_t(program->loopFrame*sr/program->config.frameRate());
  if(program->arranged&&program->config.loop&&duration>loopSample&&base>=duration)base=loopSample+(base-loopSample)%(duration-loopSample);
  double absolute=double(base)+seconds*sr;if(step>=0)absolute=double(rowSample(step,lane));
  const uint64_t target=rewind?0:uint64_t(std::clamp(absolute,0.,double(duration?duration-1:0)));
  if(!startPlayback){nativeTrackerAnchorSeconds=double(target)/sr;nativeTrackerAnchorNeedsOrigin=false;nativeTrackerPausedByUser=false;}
  nativeTrackerSession.store({},std::memory_order_release);
  std::shared_ptr<c64tracker::Session> anchor;
  if(old&&old->wholeSong!=pattern&&!old->hasMonitorHistory()&&!old->monitorFinished.load()&&old->samplePosition.load()<=target)anchor=old;
  if(old&&old->wholeSong!=pattern&&!old->hasMonitorHistory()&&old->samplePosition.load()>target&&std::find(nativeTrackerParked.begin(),nativeTrackerParked.end(),old)==nativeTrackerParked.end())nativeTrackerParked.push_back(old);
  for(const auto& candidate:nativeTrackerParked)if(!candidate->hasMonitorHistory()&&!candidate->monitorFinished.load()&&candidate->samplePosition.load()<=target&&(!anchor||candidate->samplePosition.load()>anchor->samplePosition.load()))anchor=candidate;
  nativeTrackerParked.erase(std::remove(nativeTrackerParked.begin(),nativeTrackerParked.end(),anchor),nativeTrackerParked.end());
  while(nativeTrackerParked.size()>3)nativeTrackerParked.erase(nativeTrackerParked.begin());
  nativeTrackerSongPlayback=false;nativeTrackerSeekFailed.store(false);nativeTrackerSeekTarget.store(target);nativeTrackerRunRequested.store(play);nativeTrackerSeeking.store(true,std::memory_order_release);
  nativeTrackerSeekWorker=std::jthread([this,program,sr,pattern,target,anchor=std::move(anchor)](std::stop_token stop)mutable{
   try{
    auto next=anchor?anchor:std::make_shared<c64tracker::Session>(*program,sr,!pattern,false);
    std::unique_lock renderLock(next->renderMutex);
    if(next->hasMonitorHistory()||next->samplePosition.load()>target){renderLock.unlock();next=std::make_shared<c64tracker::Session>(*program,sr,!pattern,false);renderLock=std::unique_lock(next->renderMutex);}
    uint64_t position=next->samplePosition.load();while(position<target&&!stop.stop_requested()){
      const int n=int(std::min<uint64_t>(target-position,1024));if(!next->render(nullptr,nullptr,n))throw std::runtime_error("Seek rendering failed");position+=uint64_t(n);
    }
    if(!stop.stop_requested()){next->paused.store(false);nativeTrackerTransport.store(next,std::memory_order_release);nativeTrackerSession.store(std::move(next),std::memory_order_release);}
   }catch(...){if(!stop.stop_requested()){nativeTrackerSeekFailed.store(true);nativeTrackerRunRequested.store(false);nativeTrackerTransport.store({});nativeTrackerSession.store({});}}
   nativeTrackerSeeking.store(false,std::memory_order_release);
  });
  return startPlayback?juce::String{}:"Seek to "+juce::String(double(target)/sr,2)+" seconds";
 }catch(const std::exception& e){nativeTrackerSeeking.store(false);nativeTrackerRunRequested.store(false);return juce::String(e.what());}
#else
 (void)pattern;(void)seconds;(void)rewind;(void)step;(void)lane;(void)startPlayback;(void)orderStep;return "Native SID player unavailable";
#endif
}
juce::String BiscotProcessor::followNativeTrackerOrderStep(int step){
 if(step<0)return {};
 nativeTrackerOrderRow=step;nativeTrackerAnchorSeconds=-1.;nativeTrackerPausedByUser=false;
 if(nativeTrackerSongMode){
  const auto result=seekNativeTracker(false,0.,false,-1,0,false,step);
  return result;
 }
 return {};
}
void BiscotProcessor::followNativeTrackerStep(bool pattern,int step,int lane){
 if(nativeTrackerSongMode)return; // grid selection never moves the full Song transport
 // A grid move is NEVER a seek or a Play command. It only sets the next
 // manual Play origin. The panel separately auditions the selected cell.
 const int slot=pattern?trackerEditPatterns().activePattern:trackerEditSongs().activeSong;
 if(!nativeTrackerSongPlayback&&nativeTrackerCursorPattern==pattern&&nativeTrackerCursorChip==trackerNativeChip&&nativeTrackerCursorSlot==slot)haltNativeTrackerPlayback();else stopNativeTracker();
 nativeTrackerCursorRow=step;nativeTrackerCursorLane=lane;nativeTrackerCursorPattern=pattern;
 nativeTrackerCursorChip=trackerNativeChip;nativeTrackerCursorSlot=pattern?trackerEditPatterns().activePattern:trackerEditSongs().activeSong;
 nativeTrackerAnchorSeconds=-1.;
}
juce::String BiscotProcessor::nativeTrackerMonitor(unsigned field,bool refresh){
 if(refresh&&nativeTrackerReportFragmentRevision!=fragmentRevision.load()){nativeTrackerReportFragmentRevision=fragmentRevision.load();nativeTrackerReportDirty=true;}
 if(refresh&&nativeTrackerReportDirty){try{nativeTrackerReport=compileNativeTracker(false,0,0,-1,nullptr,c64tracker::ExportProfile::legacy,true);nativeTrackerReportError.clear();}catch(const std::exception& e){nativeTrackerReport.reset();nativeTrackerReportError=e.what();}nativeTrackerReportDirty=false;}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(refresh&&nativeTrackerReport&&!nativeTrackerReport->monitor.nominalMeasurementAttempted){
  auto& m=nativeTrackerReport->monitor;m.nominalMeasurementAttempted=true;
  try{auto measured=c64tracker::measureNominalCycles(*nativeTrackerReport);if(measured.complete){m.nominalFrameCycles=std::move(measured.frames);m.nominalPeakCycles=measured.peak;m.nominalMeanCycles=measured.mean;}}catch(...){/* retain the conservative estimate */}
 }
#endif
 const auto* report=nativeTrackerReport?&*nativeTrackerReport:nullptr;
 unsigned current=nativeTrackerLastCycles.load(),observed=nativeTrackerPeak.load();bool currentMeasured=false;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(auto s=nativeTrackerSession.load(std::memory_order_acquire)){const auto f=s->currentFrame.load();if(!s->micro&&f<s->program.monitor.frameCycles.size())current=s->program.monitor.frameCycles[f];if(s->wholeSong)observed=std::max(observed,s->peakObserved.load());
  if(s->wholeSong&&!s->micro&&report&&!nativeTrackerReportDirty&&f<report->monitor.nominalFrameCycles.size()&&report->image==s->program.image){current=report->monitor.nominalFrameCycles[f];currentMeasured=true;}}
#endif
 const c64tracker::Monitor empty;const auto& m=report?report->monitor:empty;
 const auto ramNote=report&&m.ramWarning()?juce::String(". Warning: RAM at or above 95 percent"):juce::String{};
 const auto cpuNote=report&&m.cpuWarning(report->config)?juce::String(". Warning: CPU peak at or above 95 percent"):juce::String{};
 const auto cpu=[&](double cycles){return juce::String(100.*cycles/trackerNativeConfig.cyclesPerFrame(),2)+" percent";};
 if(field>=5){
  const auto* exact=nativeTrackerLastCompiledReport&&nativeTrackerLastCompiledReport->stamp==nativeTrackerExportStamp()?&*nativeTrackerLastCompiledReport:nullptr;
  if(field==5){
   if(!exact&&!report)return "SID file size unavailable. "+nativeTrackerReportError;
   const auto bytes=exact?exact->sidBytes:report->sidFileSize();
   return juce::String(exact?"SID file size, compiled, ":"SID file size, Legacy estimate, ")+(exact?juce::String(c64tracker::exportProfileName(exact->profile))+", "+(exact->profile==c64tracker::ExportProfile::legacy?juce::String{}:exact->mathKernel?juce::String("mathematical kernel, "):exact->laneKernel?juce::String("native modulation and independent streams, "):exact->modulationKernel?juce::String("shared modulation phases, "):exact->phraseKernel?juce::String("shared phrases, "):juce::String("register streams, mathematical kernel unavailable, ")):juce::String{})+juce::String(double(bytes)/1024.,2)+" KB, "+juce::String(static_cast<unsigned>(bytes))+" bytes"+(!exact&&!report->fits()?juce::String(". Preview compile exceeds RAM or CPU budget"):juce::String{});
  }
  if(!exact)return "Compile an export for current project to measure "+juce::String(field==6?"loaded RAM":field==7?"BSS":field==8?"Zero Page":field==9?"mean CPU":field==10?"peak CPU":"write timing");
  const auto profileName=juce::String(c64tracker::exportProfileName(exact->profile))+", ";
  const auto measuredCpu=[&](double cycles){return juce::String(100.*cycles/exact->cyclesPerFrame,2)+" percent nominal";};
  switch(field){
   case 6:return profileName+"RAM loaded, "+juce::String(unsigned(exact->loadedBytes))+" bytes";
   case 7:return profileName+"BSS, "+juce::String(exact->bssBytes)+" bytes"+(exact->profile==c64tracker::ExportProfile::legacy?juce::String(", workspace included in loaded image"):juce::String(", total RAM ")+juce::String(unsigned(exact->loadedBytes)+exact->bssBytes)+" bytes");
   case 8:return profileName+"Zero Page, "+(!exact->measured?juce::String("not measured"):juce::String(exact->zeroPageBytes)+(exact->profile==c64tracker::ExportProfile::legacy?" distinct bytes accessed, nominal":" bytes verified"));
   case 9:return profileName+"CPU mean, "+(exact->measured?measuredCpu(exact->mean):juce::String("measurement unavailable"));
   case 10:return profileName+"CPU maximum, "+(exact->measured?measuredCpu(exact->peak):juce::String("measurement unavailable"));
   default:return profileName+(exact->profile==c64tracker::ExportProfile::legacy?juce::String("Legacy timing"):exact->changedTiming?juce::String("Direct writes, timing differs from Legacy, listening test recommended"):juce::String("Nominal ordered write timing matches Legacy"));
  }
 }
 if(!report&&field<3)return "RAM unavailable. "+nativeTrackerReportError;
 switch(field){case 0:return "Preview RAM Used, "+juce::String(m.used)+" bytes"+ramNote;case 1:return "Preview RAM Free, "+juce::String(m.free())+" bytes"+ramNote;case 2:return "Preview RAM Total, "+juce::String(m.total)+" bytes";case 3:return juce::String(currentMeasured?"CPU Current nominal, ":"CPU Current estimate, ")+cpu(current)+cpuNote;default:
  if(!m.nominalFrameCycles.empty())return "CPU Peak measured, "+cpu(m.nominalPeakCycles)+", mean "+cpu(m.nominalMeanCycles)+", nominal, estimate "+cpu(std::max(observed,m.peakCycles))+cpuNote;
  return "CPU Peak estimate, "+cpu(std::max(observed,m.peakCycles))+cpuNote;}
}
void BiscotProcessor::resetToFactoryState(){
 // Deliberately destructive: caller must have obtained explicit Yes.
 // Keep this on the message thread, not in the real-time audio callback.
 requestSongStop();requestTrackerStop();
 for(const auto& d:catalog){
  if(auto* parameter=state.getParameter(id(d.index)))
   parameter->setValueNotifyingHost(parameter->convertTo0to1(d.initial));
 }
 for(const auto& d:dualControls)if(dualLocalControl(d.index))if(auto* p=state.getParameter(id(d.index)))p->setValueNotifyingHost(p->convertTo0to1(d.initial));
 for(const auto& d:catalog)if(dualCopiesParameter(d.index))if(auto* p=state.getParameter(id(dualSecondBase+d.index)))p->setValueNotifyingHost(p->convertTo0to1(d.initial));
 if(auto* trigger=state.getParameter("trackerSongTrigger"))
  trigger->setValueNotifyingHost(trigger->convertTo0to1(0.f));
 if(auto* transport=state.getParameter("trackerSongTransport"))
  transport->setValueNotifyingHost(transport->convertTo0to1(0.f));
#if defined(BISCOT_NATIVE_SID_PLAYER)
 for(const auto& d:oplSynthDefs)if(auto* p=state.getParameter(id(d.index)))p->setValueNotifyingHost(p->convertTo0to1(d.initial));
 if(auto* p=state.getParameter("sidFragmentSynthMode"))p->setValueNotifyingHost(0.f);
 closeNativeSid();{auto tabs=state.state.getChildWithName("SIDPlaylistTabs");if(tabs.isValid())state.state.removeChild(tabs,nullptr);sidSavedPlaylists.clear();}for(size_t i=0;i<sidPlayerParameters.size();++i)setSidValue(i,sidPlayerParameters[i].initial);
#endif
 restoreDigiBank({});
#if defined(BISCOT_NATIVE_SID_PLAYER)
 restoreFragments({});
#endif
 trackerNativeMode=false;restoreNativeTrackerState(juce::ValueTree("C64Tracker"));commitNativeTrackerState();
 trackerPatterns.reset();trackerSongs.reset();
 // Discard the editor navigation and saved tracker metadata, too.
 // APVTS parameter values are stored in the child parameter nodes, not
 // in these root properties. Newly committed banks recreate their blobs.
 state.state.removeAllProperties(nullptr);
 trackerClearOverrides();
 commitTrackerState();commitSongState();
}
// Digi sampler: independent bank, immutable audio-thread snapshots, and no
// filesystem work in processBlock. Per-note edits cannot leak to other notes.
int BiscotProcessor::digiCount() const noexcept{
 auto bank=digiBank.load();int count=0;for(const auto& s:*bank)if(s.pcm)++count;return count;
}
bool BiscotProcessor::hasMappedDigi()const noexcept{auto bank=digiBank.load();return std::any_of(bank->begin(),bank->end(),[](const auto& s){return s.pcm&&s.low>=0&&s.low<=s.high;});}
bool BiscotProcessor::digiSampleExists(int slot) const {auto bank=digiBank.load();return slot>=0&&slot<int(bank->size())&&bool((*bank)[size_t(slot)].pcm);}
float BiscotProcessor::digiEditValue(int i) const noexcept{
 const int note=std::max(0,digiSelected.load());
 if(i==275)return float(note);
 if(!isDigiLocalParameter(i))return 0.f;
 auto bank=digiBank.load();return note<int(bank->size())?(*bank)[size_t(note)].edit[size_t(digiEditIndex(i))]:catalog[size_t(i-2)].initial;
}
void BiscotProcessor::setDigiEditValue(int i,float v){
 if(i==275){auto bank=digiBank.load();const int next=std::clamp(int(std::lround(v)),0,std::max(0,int(bank->size())-1));if(digiSelected.exchange(next)!=next)digiRevision.fetch_add(1);return;}
 if(!isDigiLocalParameter(i))return;
 const auto& d=catalog[size_t(i-2)];v=std::clamp(v,d.low,d.high);
 std::lock_guard<std::mutex> lock(digiBankMutex);auto bank=std::make_shared<DigiBank>(*digiBank.load());
 const int selected=digiSelected.load();if(selected<0||selected>=int(bank->size()))return;auto& slot=(*bank)[size_t(selected)];
 if(!slot.pcm)return;slot.edit[size_t(digiEditIndex(i))]=v;digiBank.store(std::move(bank));digiRevision.fetch_add(1);
}
juce::String BiscotProcessor::digiSampleLabel(int slot) const{
 auto bank=digiBank.load();if(slot<0||slot>=int(bank->size()))return "Empty";const auto& s=(*bank)[size_t(slot)];
 return juce::String(slot)+", "+(s.pcm?juce::String(s.name)+", "+juce::String(double(s.pcm->size())/digiSampleRate,2)+" seconds, "+(s.low<0?juce::String("Unmapped"):juce::String("Keys ")+juce::String(s.low)+" to "+juce::String(s.high)+", original "+juce::String(s.root)):juce::String("Empty"));
}
juce::String BiscotProcessor::digiNoteLabel() const{return digiSampleLabel(digiSelected.load());}
std::array<int,3> BiscotProcessor::digiMapping(int slot) const{auto bank=digiBank.load();if(slot<0||slot>=int(bank->size()))return {{60,60,60}};const auto& s=(*bank)[size_t(slot)];return {{s.root,s.low<0?s.root:s.low,s.high<0?s.root:s.high}};}
bool BiscotProcessor::setDigiMapping(int slot,int root,int low,int high){
 std::lock_guard<std::mutex> lock(digiBankMutex);auto bank=std::make_shared<DigiBank>(*digiBank.load());if(!digiMap(*bank,slot,root,low,high))return false;
 digiBank.store(std::move(bank));digiRevision.fetch_add(1);return true;
}
int BiscotProcessor::concatenateDigiSamples(const std::vector<int>& slots,int root,int low,int high){
 std::lock_guard<std::mutex> lock(digiBankMutex);auto bank=std::make_shared<DigiBank>(*digiBank.load());const int slot=digiConcatenate(*bank,slots,root,low,high);if(slot<0)return slot;
 digiBank.store(std::move(bank));digiSelected.store(slot);digiHasSamples.store(true);digiRevision.fetch_add(1);return slot;
}
juce::ValueTree BiscotProcessor::serializeDigiBank() const{
 juce::ValueTree tree("DigiBank");tree.setProperty("version",3,nullptr);tree.setProperty("selected",digiSelected.load(),nullptr);
 auto bank=digiBank.load();for(int i=0;i<int(bank->size());++i){const auto& s=(*bank)[size_t(i)];if(!s.pcm)continue;
  juce::ValueTree slot("Sample");slot.setProperty("note",i+digiFirstNote,nullptr);slot.setProperty("name",juce::String(s.name),nullptr);slot.setProperty("root",s.root,nullptr);slot.setProperty("low",s.low,nullptr);slot.setProperty("high",s.high,nullptr);
  juce::MemoryOutputStream bytes;for(auto v:*s.pcm)bytes.writeShort(v);
  slot.setProperty("pcm",juce::Base64::toBase64(bytes.getData(),bytes.getDataSize()),nullptr);
  for(int j=0;j<int(s.edit.size());++j)slot.setProperty(juce::Identifier("p"+juce::String(j)),s.edit[size_t(j)],nullptr);
  tree.addChild(slot,-1,nullptr);
 }return tree;
}
void BiscotProcessor::restoreDigiBank(juce::ValueTree tree){
 auto bank=std::make_shared<DigiBank>();bool any=false;size_t totalBytes=0;
 const int version=int(tree.getProperty("version",0));
 if(tree.isValid()&&(version==1||version==2||version==3)){for(int i=0;i<tree.getNumChildren()&&i<digiSlots;++i){auto n=tree.getChild(i);int note=int(n.getProperty("note",-1));if(!n.hasType("Sample")||note<digiFirstNote||note>=(version<3?128:digiSlots))continue;
  auto encoded=n.getProperty("pcm").toString();if(size_t(encoded.length())>((digiMaxBankBytes+2)/3)*4)continue;
  juce::MemoryOutputStream decoded;if(!juce::Base64::convertFromBase64(decoded,encoded))continue;
  const auto size=decoded.getDataSize();if(size<4||size%2||size>digiMaxBankBytes||totalBytes+size>digiMaxBankBytes)continue;totalBytes+=size;
  juce::MemoryInputStream in(decoded.getData(),size,false);DigiPCM pcm(size/2);for(auto& x:pcm)x=in.readShort();
  if(bank->size()<=size_t(note))bank->resize(size_t(note)+1);auto& slot=(*bank)[size_t(note)];slot.pcm=std::make_shared<const DigiPCM>(std::move(pcm));slot.name=n.getProperty("name").toString().substring(0,512).toStdString();any=true;
  slot.root=std::clamp(int(n.getProperty("root",note)),0,127);slot.low=std::clamp(int(n.getProperty("low",version==1?note:-1)),-1,127);slot.high=std::clamp(int(n.getProperty("high",version==1?note:-1)),-1,127);if(slot.low<0||slot.high<slot.low)slot.low=slot.high=-1;
  for(int j=0;j<int(slot.edit.size());++j){const auto& d=catalog[size_t(digiEditParameter(j)-2)];const float v=float(n.getProperty(juce::Identifier("p"+juce::String(j)),d.initial));slot.edit[size_t(j)]=std::isfinite(v)?std::clamp(v,d.low,d.high):d.initial;}
 }}
 std::lock_guard<std::mutex> lock(digiBankMutex);digiEpoch.fetch_add(1);const int last=std::max(0,int(bank->size())-1);digiBank.store(std::move(bank));digiHasSamples.store(any);digiSelected.store(std::clamp(int(tree.isValid()?tree.getProperty("selected",0):juce::var(0)),0,last));digiLearn.store(false);digiPreview.store(-1);digiRevision.fetch_add(1);
}
bool BiscotProcessor::digiConsumes(const juce::MidiMessage& m) const noexcept{
 // A populated Digi bank owns its configured MIDI channel. Internal tracker
 // notes still reach the original synth, and other channels remain unchanged.
 if(mappingListen.load()&&m.isNoteOn())return true;
 if(!m.isNoteOn()||m.getChannel()!=int(param(273)))return false;
 if(digiLearn.load())return true;
 // A library with unmapped samples must not swallow normal synth notes.
 // Note Off and controllers reach the synth too, avoiding stranded gates.
 if(!digiHasSamples.load())return false;auto bank=digiBank.load();return digiMappedSample(*bank,m.getNoteNumber())>=0;
}
void BiscotProcessor::renderDigiBlock(juce::AudioBuffer<float>& buffer,const juce::MidiBuffer& midi,bool* auxiliaryRenderNeeded){
 if(samplerAudioPage==2){if(mappingListen.load()){const int target=mappingTarget.load();if(target>=0&&target<3)for(const auto meta:midi)if(meta.getMessage().isNoteOn())mappingNotes[size_t(target)].store(meta.getMessage().getNoteNumber());}return;}
 if(mappingListen.load()){const int target=mappingTarget.load();if(target>=0&&target<3)for(const auto metadata:midi){const auto m=metadata.getMessage();if(m.isNoteOn())mappingNotes[size_t(target)].store(m.getNoteNumber());}}
 auto epoch=digiEpoch.load();if(epoch!=digiAudioEpoch){digiAudioEpoch=epoch;digiSampler.reset();}
 if(!digiHasSamples.load()&&!digiLearn.load()&&!digiSampler.active())return;
 // A loaded bank need not be traversed during MIDI-free silence. Epoch
 // resets above and a queued preview still take precedence over this exit.
 if(digiPreview.load()==-2){int stop=-2;if(digiPreview.compare_exchange_strong(stop,-1))digiSampler.stopPreview();}
 if(midi.isEmpty()&&digiPreview.load()<0&&!digiSampler.active())return;
 if(auxiliaryRenderNeeded)*auxiliaryRenderNeeded=true;
 auto bank=digiBank.load();const int preview=digiPreview.exchange(-1);if(preview>=0)digiSampler.preview(*bank,preview);else if(preview==-2)digiSampler.stopPreview();bool solo=false;for(const auto& s:*bank)solo=solo||(s.pcm&&s.edit[2]>.5f);
 const int ch=int(param(273));const float volume=float(std::pow(10.,param(8)/20.))*param(274)*.01f;
 std::array<float*,14> outputs{};for(int bus=0;bus<7;++bus){auto view=getBusBuffer(buffer,false,bus);for(int c=0;c<std::min(2,view.getNumChannels());++c)outputs[size_t(bus*2+c)]=view.getWritePointer(c);}
 juce::MidiBuffer::Iterator it(midi);juce::MidiMessage m;int pos=0;bool more=it.getNextEvent(m,pos);
 for(int i=0;i<buffer.getNumSamples();++i){
  while(more&&pos<=i){if(m.getChannel()==ch||(samplerAudioPage==1&&m.getChannel()>0)){if(m.isNoteOn()){
    const int note=m.getNoteNumber();if(mappingListen.load()){more=it.getNextEvent(m,pos);continue;}if(digiLearn.exchange(false)){const int slot=digiMappedSample(*bank,note);if(slot>=0){digiSelected.store(slot);digiLearned.store(slot);}else digiLearned.store(-2);}
    digiSampler.noteOn(*bank,note,ch,m.getFloatVelocity());
   }else if(m.isNoteOff())digiSampler.noteOff(*bank,m.getNoteNumber(),ch);else if(m.isAllNotesOff()||m.isAllSoundOff())digiSampler.allOff(ch);}
   else if(m.isNoteOff())digiSampler.noteOff(*bank,m.getNoteNumber(),m.getChannel());else if(m.isAllNotesOff()||m.isAllSoundOff())digiSampler.allOff(m.getChannel());
   more=it.getNextEvent(m,pos);
  }
  if(!digiSampler.active()){if(!more)break;i=std::max(i,pos-1);continue;}
  std::array<float,14> frame{};digiSampler.tick(*bank,sampleRateHz,volume,frame,solo);for(size_t c=0;c<outputs.size();++c){auto* out=dualRuntimeActive?outputs[c%2]:outputs[c];if(out)out[i]+=frame[c];}
 }
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
bool BiscotProcessor::importDigiFile(const juce::File& file){
 if(!file.existsAsFile()||!file.hasFileExtension("sid")||digiCount()>=digiSlots)return false;
 const unsigned song=0;const int seconds=300;
 std::lock_guard<std::mutex> lock(digiJobMutex);if(digiPendingJobs.load()>0)return false;
 const auto epoch=digiEpoch.load();for(const auto& job:digiJobs)if(job.file==file&&job.song==song&&job.epoch==epoch)return false;
 digiJobs.push_back({file,song,epoch,std::clamp(seconds,1,600)});digiPendingJobs.fetch_add(1);digiJobWake.notify_one();return true;
}
void BiscotProcessor::digiWorkerLoop(){
 while(!digiExit.load()){
  DigiJob job;{std::unique_lock<std::mutex> lock(digiJobMutex);digiJobWake.wait(lock,[this]{return digiExit.load()||!digiJobs.empty();});if(digiExit.load())return;job=digiJobs.front();digiJobs.erase(digiJobs.begin());}
  int result=-1;
  try{if(job.epoch==digiEpoch.load()&&digiCount()<digiSlots){juce::MemoryBlock data;
   if(job.file.getSize()>0&&job.file.getSize()<=1024*1024&&job.file.loadFileAsData(data)){
    auto* p=static_cast<const std::uint8_t*>(data.getData());const std::vector<std::uint8_t> source(p,p+data.getSize());
    std::vector<std::pair<juce::String,DigiPCM>> samples;size_t bytes=0;
    const auto embedded=extractEmbeddedDigi(source);const bool direct=bool(embedded);
    const auto cancelled=[&]{return digiExit.load()||job.epoch!=digiEpoch.load();};
    if(embedded){for(auto& sample:embedded->samples){if(cancelled())break;samples.emplace_back(job.file.getFileNameWithoutExtension()+" "+juce::String(embedded->format)+" Sample "+juce::String(sample.slot),sample.pcm);}}
    else{
    auto probe=std::make_unique<SidNativeSession>(source,8000.,job.song);const unsigned songs=probe->songs();probe.reset();
    for(unsigned song=1;song<=songs&&!cancelled()&&bytes<digiMaxBankBytes;++song){
     auto session=std::make_unique<SidNativeSession>(source,8000.,song);
     std::array<std::array<std::unique_ptr<SidDigiCapture>,4>,sidMaxChips> taps;
     for(unsigned c=0;c<session->chipCount();++c)for(unsigned v=0;v<4;++v){taps[c][v]=std::make_unique<SidDigiCapture>(session->systemClock(),v==0?15:255);if(v==0)session->setDigiCapture(taps[c][v].get(),c);else session->setThcmCapture(c,v-1,taps[c][v].get());}
     double elapsed=0.;const double target=job.seconds*8000.;
     while(elapsed+.01<target&&!cancelled()){double advanced=0.;if(!session->scanSilent(target-elapsed,advanced)||advanced<=0.)break;elapsed+=advanced;}
     for(unsigned c=0;c<session->chipCount();++c)for(unsigned v=0;v<4;++v){if(v==0)session->setDigiCapture(nullptr,c);else session->setThcmCapture(c,v-1,nullptr);auto captured=taps[c][v]->take();int n=0;for(auto& pcm:captured){++n;if(bytes+pcm.size()*2>digiMaxBankBytes)break;if(std::any_of(samples.begin(),samples.end(),[&](const auto& item){return digiSameSample(item.second,pcm);}))continue;bytes+=pcm.size()*2;samples.emplace_back(job.file.getFileNameWithoutExtension()+" S"+juce::String(song)+" SID "+juce::String(c+1)+(v==0?juce::String(" D418 "):juce::String(" THCM ")+juce::String(v)+" ")+juce::String(n),std::move(pcm));}}
    }}
    if(!digiExit.load()&&job.epoch==digiEpoch.load()){
     std::lock_guard<std::mutex> lock(digiBankMutex);if(job.epoch==digiEpoch.load()){
      auto bank=std::make_shared<DigiBank>(*digiBank.load());int added=0;bool limit=false;for(auto& item:samples){const int r=appendDigiSample(*bank,std::move(item.second),item.first.toStdString(),direct);if(r>=0)++added;else if(r==-2){limit=true;break;}}
      result=added?added:(limit?-3:samples.empty()?0:-2);
      if(added){digiBank.store(std::move(bank));digiHasSamples.store(true);digiRevision.fetch_add(1);}
     }
    }
   }
  }}catch(...){/* Malformed/unsupported SID must not affect live playback. */}
  digiImportResult.store(result);digiPendingJobs.fetch_sub(1);digiCompletedJobs.fetch_add(1);
 }
}
#endif

#if defined(BISCOT_NATIVE_SID_PLAYER)
// A capture stores a timed register trace, initial DSP state and mix, never PCM.
int BiscotProcessor::fragmentCount()const noexcept{return int(fragmentBank.load()->size());}
unsigned BiscotProcessor::fragmentChipCount()const noexcept{auto b=fragmentBank.load();const int i=fragmentSelected.load();return i>=0&&i<int(b->size())?(*b)[size_t(i)]->chipCount():1;}
bool BiscotProcessor::hasMappedFragments()const noexcept{auto b=fragmentBank.load();return std::any_of(b->begin(),b->end(),[](const auto& f){return f->mapped;});}
juce::String BiscotProcessor::fragmentLabel(int i)const{
 auto b=fragmentBank.load();if(i<0||i>=int(b->size()))return "Empty";const auto& f=*(*b)[size_t(i)];
 return juce::String(i)+", "+juce::String(f.name)+(f.chipCount()>1?juce::String(", ")+juce::String(f.chipCount())+" SIDs":juce::String())+", Start "+juce::String(f.startSeconds,3)+", End "+juce::String(f.endSeconds,3)+", "+juce::String(f.endSeconds-f.startSeconds,3)+" seconds, "+(f.mapped?juce::String("Keys ")+juce::String(int(f.lowKey))+" to "+juce::String(int(f.highKey))+", original "+juce::String(int(f.originalKey)):juce::String("Unmapped"));
}
std::array<int,3> BiscotProcessor::fragmentMapping(int i)const{
 auto b=fragmentBank.load();if(i<0||i>=int(b->size()))return {60,60,60};const auto& f=*(*b)[size_t(i)];return {int(f.originalKey),int(f.lowKey),int(f.highKey)};
}
bool BiscotProcessor::setFragmentMapping(int i,int root,int low,int high){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(i<0||i>=int(b->size())||root<0||low<0||high<0)return false;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(i)]);if(!f->setMapping(unsigned(root),unsigned(low),unsigned(high)))return false;(*b)[size_t(i)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
}
void BiscotProcessor::removeFragment(int i){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(i<0||i>=int(b->size()))return;stopFragment();fragmentCursorSlot.store(-1);b->erase(b->begin()+i);fragmentBank.store(b);
 // The native Song references a library row and exact source operator. A
 // deleted row must never silently become another fragment.
 bool changed=false;for(auto& bank:trackerNativeSongs)for(auto& [slot,song]:bank.songs)for(auto& lane:song.lanes)for(auto& [row,entry]:lane)if(entry.contains(24)&&entry.values[24]>=0){const int id=int(entry.values[24]);if(id/45==i){entry.values[24]=-1;changed=true;}else if(id/45>i){entry.values[24]=id-45;changed=true;}}
 if(changed)commitNativeTrackerState();fragmentSelected.store(std::clamp(i,0,std::max(0,int(b->size())-1)));fragmentRevision.fetch_add(1);
}
// Copy immutable source and controls, not the live DSP instance. Every edit
// publishes a new SidFragment, so the clipboard and original remain unchanged.
bool BiscotProcessor::copyFragment(int i){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=fragmentBank.load();
 if(i<0||i>=int(b->size()))return false;
 fragmentClipboard=(*b)[size_t(i)];return true;
}
int BiscotProcessor::pasteFragment(){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto current=fragmentBank.load();
 if(!fragmentClipboard||current->size()>=65535)return -1;
 // Presets still encode register traces per row. Enforce their existing
 // serialized memory budget, including the new copy, before publishing it.
 size_t bytes=0;auto count=[&](const SidFragment& f){if(f.trace)for(const auto& t:f.traces()){const auto n=encodeSidTrace(*t).size();if(n>SidTrace::maxBytes-bytes)return false;bytes+=n;}return true;};
 for(const auto& f:*current)if(!count(*f))return -2;
 if(!count(*fragmentClipboard))return -2;
 auto b=std::make_shared<FragmentBank>(*current);auto f=std::make_shared<SidFragment>(*fragmentClipboard);
 // The root stays intact, but a second overlapping MIDI assignment would
 // otherwise shadow the original. The new row can be mapped explicitly.
 f->mapped=false;f->name+=" - Copy";const int slot=int(b->size());b->push_back(f);
 stopFragment();fragmentBank.store(b);fragmentSelected.store(slot);fragmentRevision.fetch_add(1);return slot;
}
std::array<double,2> BiscotProcessor::fragmentBounds(int slot,bool sub)const noexcept{
 auto b=fragmentBank.load();if(slot<0||slot>=int(b->size()))return {0.,0.};const auto& f=*(*b)[size_t(slot)];
 if(sub)if(const auto* r=f.subslices->current())return {r->start,r->end};return {f.startSeconds,f.endSeconds};
}
std::array<double,2> BiscotProcessor::fragmentLoopRange(int slot,bool sub)const noexcept{
 auto b=fragmentBank.load();if(slot<0||slot>=int(b->size()))return {0.,0.};const auto& f=*(*b)[size_t(slot)];
 if(sub)if(const auto* r=f.subslices->current())return fragmentLoopBounds(r->start,r->end,r->loopStart,r->loopEnd);
 return fragmentLoopBounds(f.startSeconds,f.endSeconds,f.loopStart,f.loopEnd);
}
int BiscotProcessor::fragmentSubsliceNumber(int slot)const noexcept{auto b=fragmentBank.load();return slot>=0&&slot<int(b->size())?(*b)[size_t(slot)]->subslices->selected+1:0;}
int BiscotProcessor::fragmentSubsliceCount(int slot)const noexcept{auto b=fragmentBank.load();return slot>=0&&slot<int(b->size())?int((*b)[size_t(slot)]->subslices->regions.size()):0;}
bool BiscotProcessor::fragmentSubsliceMark(int slot,bool end,double at,bool edit){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(slot<0||slot>=int(b->size()))return false;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(slot)]);if(!f->trace)return false;
 const auto lo=f->startSeconds,hi=f->endSeconds;
 auto sub=std::make_shared<SidFragmentSubslices>(*f->subslices);const bool ok=edit?sub->boundary(end,at,lo,hi):end?sub->finish(at,lo,hi):sub->begin(at,lo,hi);if(!ok)return false;f->subslices=sub;
 (*b)[size_t(slot)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
}
bool BiscotProcessor::fragmentSubsliceNavigate(int slot,int direction){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(slot<0||slot>=int(b->size()))return false;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(slot)]);auto sub=std::make_shared<SidFragmentSubslices>(*f->subslices);if(!sub->navigate(direction))return false;f->subslices=sub;
 (*b)[size_t(slot)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
}
bool BiscotProcessor::fragmentSubsliceRecall(int slot){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(slot<0||slot>=int(b->size()))return false;
 if((*b)[size_t(slot)]->subslices->current())return true;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(slot)]);auto sub=std::make_shared<SidFragmentSubslices>(*f->subslices);if(!sub->recall())return false;f->subslices=sub;
 (*b)[size_t(slot)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
}
bool BiscotProcessor::fragmentSubsliceErase(int slot){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(slot<0||slot>=int(b->size()))return false;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(slot)]);auto sub=std::make_shared<SidFragmentSubslices>(*f->subslices);if(!sub->erase())return false;f->subslices=sub;
 (*b)[size_t(slot)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
}
// actions: 0 copy, 1 cut silence, 2 cut ripple, 3 insert, 4 overwrite,
// 5/6 move left/right, 7/8 delete silence/ripple (no clipboard change).
bool BiscotProcessor::fragmentSubsliceArrange(int slot,int action,double at){
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());if(slot<0||slot>=int(b->size()))return false;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(slot)]);if(!f->trace)return false;
 try{
  const auto* r=f->subslices->current();if(!r)return false;const double a=r->start,e=r->end;
  if(action==0){fragmentSubsliceClipboard=fragmentCopySubslice(*f);return true;}
  std::optional<FragmentSubsliceClip> copied;
  if(action==1||action==2){copied=fragmentCopySubslice(*f);if(!fragmentReplaceRange(*f,a,e,nullptr,action==1))return false;}
  else if(action==7||action==8){if(!fragmentReplaceRange(*f,a,e,nullptr,action==7))return false;}
  else if(action==3||action==4){if(!fragmentSubsliceClipboard)return false;const auto& clip=*fragmentSubsliceClipboard;
   at=std::clamp(at,f->startSeconds,f->endSeconds);const double end=action==3?at:std::min(f->endSeconds,at+clip.seconds);
   if(!fragmentReplaceRange(*f,at,end,&clip,false))return false;}
  else if(action==5||action==6){if(!fragmentMoveSubslice(*f,action==5?-1:1))return false;}
  else return false;
  size_t total=0;for(size_t i=0;i<b->size();++i){const auto& item=i==size_t(slot)?*f:*(*b)[i];if(item.trace)for(const auto& t:item.traces()){const auto n=encodeSidTrace(*t).size();if(n>SidTrace::maxBytes-total)return false;total+=n;}}
  if(!fragmentDivisionMemoryFits(*f))return false;
  if(f->bpmDetection&&(f->startSeconds!=(*b)[size_t(slot)]->startSeconds||f->endSeconds!=(*b)[size_t(slot)]->endSeconds))calibrateFragmentBpm(*f,fragmentCalibrationBpm.load());
  if(copied)fragmentSubsliceClipboard=std::move(copied);
  stopFragmentPreview();(*b)[size_t(slot)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
 }catch(...){return false;}
}
float BiscotProcessor::fragmentSubsliceValue(int id,int endpoint)const noexcept{
 auto b=fragmentBank.load();const int slot=fragmentSelected.load();if(slot<0||slot>=int(b->size()))return 0.f;
 const auto& f=*(*b)[size_t(slot)];const auto* r=f.subslices->current();if(!r)return 0.f;
 if(id==1007)return float(r->start);if(id==1008)return float(r->end);
 if(fragmentLoopBoundary(id))return float(fragmentLoopBounds(r->start,r->end,r->loopStart,r->loopEnd)[id==fragmentLoopEndId?1:0]);
 const bool curve=fragmentCurveId(id);if(curve)id-=fragmentCurveBase;
 if(!fragmentLaneEligible(id))return 0.f;
 if(const auto* lane=fragmentFindLane(*r,id))return curve?float(lane->curve):endpoint==2?lane->end:lane->start;
 return curve?0.f:fragmentLaneGlobal(f,id);
}
bool BiscotProcessor::setFragmentSubsliceValue(int id,double entered,int endpoint,bool clear){
 if(!std::isfinite(entered))return false;
 const bool curve=fragmentCurveId(id);if(curve)id-=fragmentCurveBase;
 FragmentLaneSpec spec;if(!fragmentLoopBoundary(id)&&!fragmentLaneSpec(id,spec))return false;
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());const int slot=fragmentSelected.load();if(slot<0||slot>=int(b->size()))return false;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(slot)]);auto sub=std::make_shared<SidFragmentSubslices>(*f->subslices);auto* r=sub->current();if(!r)return false;
 if(fragmentLoopBoundary(id)){if(clear){if(id==fragmentLoopEndId)r->loopEnd=-1.;else r->loopStart=-1.;}else if(!editFragmentLoop(r->start,r->end,r->loopStart,r->loopEnd,id==fragmentLoopEndId,entered))return false;}
 else if(clear){const auto it=std::lower_bound(r->lanes.begin(),r->lanes.end(),id,[](const auto& a,int v){return a.id<v;});if(it==r->lanes.end()||it->id!=id)return false;r->lanes.erase(it);}
 else{const float global=fragmentLaneGlobal(*f,id);SidFragmentSubsliceLane lane{id,global,global,0};if(const auto* old=fragmentFindLane(*r,id))lane=*old;
  if(curve){lane.curve=spec.discrete?0:std::clamp(int(entered),0,sidSliceCurveCount-1);lane.curveFrom=0.;lane.curveTo=1.;}
  else if(endpoint==2)lane.end=fragmentLaneClamp(float(entered),spec);else lane.start=fragmentLaneClamp(float(entered),spec);
  fragmentPutLane(*r,lane);
 }
 f->subslices=sub;(*b)[size_t(slot)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return true;
}
double BiscotProcessor::fragmentCursor(int slot)const noexcept{
 const auto bounds=fragmentBounds(slot,false);if(fragmentCursorSlot.load()!=slot)return bounds[0];
 const auto status=fragmentStatus.load();const bool preview=fragmentPlayingNote.load()<0&&int((fragmentRequest.load()&0xffffffffULL)>>8)-1==slot;
 if(status==1&&preview)return fragmentPreviewAt.load();
 const auto pos=status==2&&preview?fragmentCursorPosition.load():fragmentResumeAnchor.load();return pos>=0.?pos:bounds[0];
}
void BiscotProcessor::stopFragmentPreview()noexcept{if(fragmentStatus.load()>0&&fragmentPlayingNote.load()<0)stopFragment();}
void BiscotProcessor::seekFragmentPreview(int slot,double pos,double start,double end,double ls,double le){
 if(slot<0||slot>=fragmentCount()||!std::isfinite(pos))return;
 const auto b=fragmentBounds(slot,false);if(!(end>start&&start>=0.)){start=-1.;end=-1.;pos=std::clamp(pos,b[0],b[1]);}else pos=std::clamp(pos,start,end);
 const bool playing=fragmentStatus.load()>0&&fragmentPlayingNote.load()<0&&int((fragmentRequest.load()&0xffffffffULL)>>8)-1==slot;
 fragmentCursorSlot.store(slot);fragmentResumeAnchor.store(pos);fragmentPreviewAt.store(pos);fragmentCursorPosition.store(pos);fragmentPreviewRangeStart.store(start);fragmentPreviewRangeEnd.store(end);fragmentPreviewLoopStart.store(ls);fragmentPreviewLoopEnd.store(le);
 if(playing){if(pos>=(end>=0.?end:b[1])-1.e-9){stopFragment();fragmentCursorPosition.store(pos);}else requestFragment(slot,-1);}
}
float BiscotProcessor::fragmentValue(int id)const noexcept{
 if(id==1000)return float(fragmentChannel.load());
 if(id==fragmentSelectId)return float(fragmentSelected.load());
 auto b=fragmentBank.load();const int i=fragmentSelected.load();const SidFragment* f=i>=0&&i<int(b->size())?(*b)[size_t(i)].get():nullptr;
 if(id==fragmentDivisionId)return f?float(f->division):0.f;
 if(id==fragmentOrderId)return f?float(int(f->playbackOrder)):0.f;
 if(id==fragmentBpmDetectionId)return f?float(f->bpmDetection):0.f;
 if(id==fragmentBeatsId)return f?float(f->beats):4.f;
 switch(id){case 1001:return f?float(f->loop):1;case 1002:return f?f->attack:0;case 1003:return f?f->hold:0;case 1004:return f?f->decay:0;case 1005:return f?f->sustain:100;case 1006:return f?f->release:.1f;case 1007:return f?float(f->startSeconds):0;case 1008:return f?float(f->endSeconds):1;case 1009:return f?f->transpose:0;case 1010:return f?f->fine:0;case 1011:return f?f->pan:0;case 1012:return f?f->velocitySensitivity:0;case 1013:return f?float(f->oneShot):0;case fragmentRootId:return f?float(f->originalKey):60.f;}
 if(fragmentArpControl(id)){const size_t j=size_t(id-fragmentArpBase);return f?f->arp.values[j]:fragmentArpDefs[j].initial;}
 if(fragmentCrossControl(id)){const size_t j=size_t(id-fragmentCrossBase);return f?f->modulation[j/fragmentCrossStride].cross[j%fragmentCrossStride]:fragmentCrossDefs[j].initial;}
 if(fragmentEnvControl(id)){const unsigned j=unsigned(id-fragmentEnvBase);return f?fragmentEnvField(f->envelopes[j/fragmentEnvStride],j%fragmentEnvStride):fragmentEnvDefs[j].initial;}
 if(fragmentLfoControl(id)){const size_t j=size_t(id-fragmentLfoBase);return f?f->modulation[j/fragmentLfoChipStride].values[j%fragmentLfoChipStride]:fragmentLfoDefs[j].initial;}
 if(fragmentKeyFollowControl(id)||fragmentFixedNoteControl(id))return f?fragmentLaneGlobal(*f,id):fragmentFixedNoteControl(id)?60.f:0.f;
 if(fragmentLoopBoundary(id))return f?float(fragmentLoopBounds(f->startSeconds,f->endSeconds,f->loopStart,f->loopEnd)[id==fragmentLoopEndId?1:0]):0.f;
 if(fragmentNoiseFollowControl(id))return f?float(f->noiseFixed[size_t(id-fragmentNoiseFollowBase)]):0.f;
 const int j=id-fragmentMixBase;return j>=0&&j<int(sidPlayerParameters.size())?(f?f->mix[size_t(j)]:sidPlayerParameters[size_t(j)].initial):0;
}
void BiscotProcessor::setFragmentValue(int id,double entered){
 if(!std::isfinite(entered))return;
 const float v=float(entered);
 if(id==fragmentSelectId){const int next=std::clamp(int(v),0,std::max(0,fragmentCount()-1));if(fragmentSelected.exchange(next)!=next)fragmentRevision.fetch_add(1);return;}
 if(id==1000){const int next=std::clamp(int(v),1,16);if(fragmentChannel.load()==next)return;stopFragment();fragmentChannel.store(next);fragmentRevision.fetch_add(1);return;}
 std::lock_guard<std::mutex> lock(fragmentBankMutex);auto b=std::make_shared<FragmentBank>(*fragmentBank.load());const int i=fragmentSelected.load();if(i<0||i>=int(b->size()))return;
 auto f=std::make_shared<SidFragment>(*(*b)[size_t(i)]);
 if(id==fragmentBpmDetectionId||id==fragmentBeatsId){
  if(id==fragmentBpmDetectionId)f->bpmDetection=std::clamp(int(v),0,2);else{f->beats=std::clamp(double(v),.125,1024.);f->bpmDetection=2;}
  if(!calibrateFragmentBpm(*f,fragmentCalibrationBpm.load()))return;(*b)[size_t(i)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return;
 }
 if(id==fragmentOrderId){if(!f->trace)return;const auto mode=FragmentOrder(std::clamp(int(v),0,4));if(mode==f->playbackOrder)return;f->playbackOrder=mode;stopFragmentPreview();(*b)[size_t(i)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return;}
 if(id==fragmentDivisionId){if(!fragmentSelectDivision(*f,std::clamp(int(v),0,256))||!fragmentDivisionMemoryFits(*f))return;if(f->bpmDetection&&(f->startSeconds!=(*b)[size_t(i)]->startSeconds||f->endSeconds!=(*b)[size_t(i)]->endSeconds))calibrateFragmentBpm(*f,fragmentCalibrationBpm.load());stopFragmentPreview();(*b)[size_t(i)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);return;}
 switch(id){case 1001:f->loop=v>.5f;break;case 1002:f->attack=std::clamp(v,0.f,5.f);break;case 1003:f->hold=std::clamp(v,0.f,5.f);break;case 1004:f->decay=std::clamp(v,0.f,5.f);break;case 1005:f->sustain=std::clamp(v,0.f,100.f);break;case 1006:f->release=std::clamp(v,0.f,5.f);break;
 case 1007:case 1008:if(!editSidFragmentBoundary(f->startSeconds,f->endSeconds,id==1008,entered))return;
  if(f->trace){const double lo=f->traceStart,hi=f->traceEnd();if(id==1007)f->startSeconds=std::clamp(f->startSeconds,lo,std::max(lo,f->endSeconds-.001));else f->endSeconds=std::clamp(f->endSeconds,std::min(hi,f->startSeconds+.001),hi);if(f->endSeconds<=f->startSeconds)return;}break;
 case fragmentLoopStartId:case fragmentLoopEndId:if(!editFragmentLoop(f->startSeconds,f->endSeconds,f->loopStart,f->loopEnd,id==fragmentLoopEndId,entered))return;break;
 case 1009:f->transpose=std::clamp(v,-48.f,48.f);break;case 1010:f->fine=std::clamp(v,-100.f,100.f);break;case 1011:f->pan=std::clamp(v,-100.f,100.f);break;case 1012:f->velocitySensitivity=std::clamp(v,0.f,100.f);break;case 1013:f->oneShot=v>.5f;break;case fragmentRootId:f->originalKey=unsigned(std::clamp(int(v),0,127));break;
 default:{if(fragmentArpControl(id)){const size_t j=size_t(id-fragmentArpBase);const auto& d=fragmentArpDefs[j];f->arp.values[j]=std::clamp(v,d.low,d.high);break;}if(fragmentCrossControl(id)){const size_t j=size_t(id-fragmentCrossBase);const auto& d=fragmentCrossDefs[j];f->modulation[j/fragmentCrossStride].cross[j%fragmentCrossStride]=std::clamp(v,d.low,d.high);break;}if(fragmentEnvControl(id)){const unsigned j=unsigned(id-fragmentEnvBase);const auto& d=fragmentEnvDefs[j];fragmentEnvField(f->envelopes[j/fragmentEnvStride],j%fragmentEnvStride)=std::clamp(v,d.low,d.high);break;}if(fragmentLfoControl(id)){const size_t j=size_t(id-fragmentLfoBase);const auto& d=fragmentLfoDefs[j];f->modulation[j/fragmentLfoChipStride].values[j%fragmentLfoChipStride]=std::clamp(v,d.low,d.high);break;}if(fragmentKeyFollowControl(id)||fragmentFixedNoteControl(id)){fragmentLaneAssign(*f,id,v);break;}if(fragmentNoiseFollowControl(id)){f->noiseFixed[size_t(id-fragmentNoiseFollowBase)]=v>.5f;break;}const int j=id-fragmentMixBase;if(j<0||j>=int(sidPlayerParameters.size())||!sidIsMixParameter(size_t(j)))return;const auto& d=sidPlayerParameters[size_t(j)];f->mix[size_t(j)]=std::clamp(v,fragmentMixMinimum(size_t(j)),d.max);break;}}
 if(id==fragmentMixBase+int(sidSourceBpmIndex))f->bpmDetection=0;
 if((id==1007||id==1008||(id==fragmentMixBase+int(sidTempoSyncIndex)&&v>.5f))&&f->bpmDetection)if(!calibrateFragmentBpm(*f,fragmentCalibrationBpm.load()))return;
 const auto& old=*(*b)[size_t(i)];
 if(f->bpmDetection==old.bpmDetection&&f->beats==old.beats&&f->startSeconds==old.startSeconds&&f->endSeconds==old.endSeconds&&f->loop==old.loop&&f->attack==old.attack&&f->hold==old.hold&&f->decay==old.decay&&f->sustain==old.sustain&&f->release==old.release&&f->transpose==old.transpose&&f->fine==old.fine&&f->pan==old.pan&&f->velocitySensitivity==old.velocitySensitivity&&f->oneShot==old.oneShot&&f->originalKey==old.originalKey&&f->noiseFixed==old.noiseFixed&&f->keyFixed==old.keyFixed&&f->keyAbsolute==old.keyAbsolute&&f->fixedNote==old.fixedNote&&f->loopStart==old.loopStart&&f->loopEnd==old.loopEnd&&f->modulation==old.modulation&&f->arp==old.arp&&f->envelopes==old.envelopes&&f->mix==old.mix)return;
 (*b)[size_t(i)]=f;fragmentBank.store(b);fragmentRevision.fetch_add(1);
 // Start edits must be audible when previewing: prepare the new interval on
 // the existing worker. End is already read live by renderFragmentBlock.
 // Do not retrigger a note held by the MIDI performer.
 const auto req=fragmentRequest.load();
 if(fragmentTimeBoundary(id)&&fragmentPlayingNote.load()<0&&fragmentStatus.load()>0&&
    int((req&0xffffffffULL)>>8)-1==i&&(id==1007||fragmentStatus.load()==1||fragmentLoopBoundary(id)||(id==1008&&(f->loopStart>=0.||f->loopEnd>=0.))))
  seekFragmentPreview(i,fragmentCursor(i));
}
void BiscotProcessor::seekCaptureStartLocked(bool prepareTraceFirst){
 sidIntroFrames=0;sidPauseFrames=0;sidTailStarted=false;sidAdvance.store(false);
 captureRegions.endCursor=-1;
 if(const auto* r=captureRegions.current()){
  if(r->content==SidSliceContent::ripple)captureRegions.loop=false;
  sidPreparingStart=false;
  // Called with sidMutex held. A queued Stop must not cancel an explicit marker seek.
  const int cmd=sidCommand.load();
  if(cmd==3){sidCommand.store(0);sidTransportEngaged.store(false);sidPlaying.store(false);sidStopped=true;sidRendered=0;sidTriggerOwns=false;}
  const auto key=sidLoopKeyLocked();
  if(key&&playerTrace&&sidActiveLoopKey==key){resetPlayerLoopLocked(r->start);sidRendered=r->start*key.rate;sidSeekTarget=-1;sidAdvance.store(false);sidStopped=false;return;}
  if(playerTrace)dropPlayerTraceLocked();
  if(key&&activatePreparedLoopLocked(sidRendered)){sidRendered=r->start*key.rate;return;}
  cancelLiveCaptureLocked();dropPlayerTraceLocked();sidAdvance.store(false);
  if(sidSession&&sidSession->isMix()&&seekMixExactBoundaryLocked(std::ceil(r->start*sidHostRate.load()-1.e-7))){sidDelay.clearDelay();return;}
  // The first native frame does not require the entire slice to be captured.
  // Prepare the loop in the background while the first pass can start.
  if(r->start==0.&&sidRendered==0.&&sidSeekTarget<0&&!sidStopped&&!sidError.load()){sidSeekTarget=-1;sidLoopRequestedKey={};sidDelay.clearDelay();return;}
  if(prepareTraceFirst&&r->start>0.&&key&&!(sidFailedLoopKey==key))sidLoopRequestedKey=key;
  sidSeekTarget=std::llround(r->start*sidHostRate.load());sidDelay.clearDelay();sidSeekWake.notify_one();
 }
}
void BiscotProcessor::retainSidSlicePositionLocked(double anchor){
 const auto* r=captureRegions.current();if(!r)return;
 const double rate=sidHostRate.load();const auto target=sidSliceRetainedFrame(r->start,r->end,anchor,rate);if(target<0)return;
 captureRegions.endCursor=-1;captureRegions.scrubAnchor=double(target)/rate;
 captureRegions.loop=r->content!=SidSliceContent::ripple;
 captureRegions.sliceScrubCursor=captureRegions.loop?captureRegions.scrubAnchor:-1.;
 // As with explicit Start navigation, a queued Stop must not cancel the edit.
 if(sidCommand.load()==3){sidCommand.store(0);sidTransportEngaged.store(false);sidPlaying.store(false);sidStopped=true;sidRendered=0;sidTriggerOwns=false;}
 if(sidSeekTarget<0&&!sidStopped&&std::abs(sidRendered-double(target))<=.5){sidAdvance.store(false);return;}
 if(captureRegions.loop)requestSidSliceSeekLocked(target);
 else{sidPauseFrames=0;sidTailStarted=false;sidPreparingStart=false;sidAdvance.store(false);sidSeekTarget=target;sidDelay.clearDelay();sidSeekWake.notify_one();}
}
static juce::String captureRegionLabel(const SidCaptureRegions& regions){
 const auto* r=regions.current();if(!r)return "No capture regions";
 return "Slice "+juce::String(regions.selected+1)+" of "+juce::String(int(regions.regions.size()))+", Start "+juce::String(r->start,3)+", End "+juce::String(r->end,3)+", Loop "+(regions.loop?"On":"Off")+(r->content==SidSliceContent::ripple?", Ripple delete":r->content==SidSliceContent::silence?", Silence":"");
}
BiscotProcessor::SidSliceDeleteTarget BiscotProcessor::sidCommittedBoundaryTarget(double anchor){
 std::lock_guard<std::mutex> lock(sidMutex);
 const int i=captureRegions.markerBoundaryTarget(anchor,false);
 if(i==-2)return {-2,captureRegions.draft,std::max(captureRegions.draft+.001,anchor)};
 if(i>=0){const auto& r=captureRegions.regions[size_t(i)];return {i,r.start,r.end};}
 return {};
}
double BiscotProcessor::sidSliceMarkPosition(SidSliceDeleteTarget* target,bool end){
 std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return -1.;
 const double pos=captureRegions.scrubPosition(sidCursorSecondsLocked());
 if(target){*target={};const int i=captureRegions.markerBoundaryTarget(pos,end);if(i==-2)*target={-2,captureRegions.draft,std::max(captureRegions.draft+.001,pos)};else if(i>=0){const auto& r=captureRegions.regions[size_t(i)];*target={i,r.start,r.end};}}
 return pos;
}
juce::String BiscotProcessor::markFragment(bool end,double position){
 // Explicit markers use the position captured at the actual key press.
 if(position>=0)return setSidSliceBoundary(end,position,position);
 std::lock_guard<std::mutex> lock(sidMutex);if(!sidMode.load()||!sidSession||!sidActive.load())return "Open a SID first";
 if(sidSeekTarget>=0)return "Wait for seek to finish";
 if(sidEntryLocked())return "SID locked";
 if(!playerTrace&&!sidStopped)sidRendered+=sidSession->discardPendingAudio();
 const double pos=sidRendered/sidHostRate.load();if(pos>sidCaptureMaxSeconds)return "Capture position exceeds one hour";
 if(!end){if(!captureRegions.begin(pos))return "Start overlaps an existing capture or is out of range";sidRegionsDirty.store(true);cancelLiveCaptureLocked();if(!sidSession->hasOpl()&&!sidSession->isMix()&&sidSession->chipCount()==1&&!playerTrace&&(!sidStopped||pos==0.)){try{liveCapture=std::make_unique<SidTraceRecorder>(262144);sidSession->setTraceRecorder(liveCapture.get());}catch(...){liveCapture.reset();}}return "Capture Start "+juce::String(pos,3)+" seconds";}
 if(captureRegions.draft<0)return "Set Capture Start before End";
 if(!captureRegions.finish(pos))return "Invalid End or overlapping capture. Choose another Start or End";sidTraceScrubCache->clear();sidRegionsDirty.store(true);
 if(liveCapture){SidTracePtr t;try{t=liveCapture->finishLive();}catch(...){}cancelLiveCaptureLocked();if(t){auto& region=captureRegions.regions[size_t(captureRegions.selected)];size_t bytes=0;for(const auto& item:captureRegions.regions)if(item.trace)bytes+=700+item.trace->events.size()*10;if(double(t->cycles)/t->initial.clock>=sidCaptureMinSeconds&&bytes+700+t->events.size()*10<=SidTrace::maxBytes){region.trace=t;region.end=std::min(region.end,region.start+double(t->cycles)/t->initial.clock);}}}
 captureRegions.editMode=1;captureRegions.editPinned=true;retainSidSlicePositionLocked(pos);return captureRegionLabel(captureRegions)+". Edit Slice Start";
}
double BiscotProcessor::sidSliceBoundary(bool end,double anchor){std::lock_guard<std::mutex> lock(sidMutex);const int i=captureRegions.markerBoundaryTarget(anchor,end);if(i==-2)return end?std::max(captureRegions.draft+.001,anchor):captureRegions.draft;if(i>=0){const auto& r=captureRegions.regions[size_t(i)];return end?r.end:r.start;}return anchor;}
juce::String BiscotProcessor::setSidSliceBoundary(bool end,double seconds,double anchor,const SidSliceDeleteTarget* target){
 std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession||!sidActive.load())return "Open a SID first";if(sidEntryLocked()||sidComparingOriginal())return "SID locked or Original";
 if(sidSession->isMix())return "Mix slice boundaries are fixed. Insert at the cursor to split a slice";
 if(!std::isfinite(seconds)||seconds<0||seconds>sidCaptureMaxSeconds||!std::isfinite(anchor)||anchor<0||(sidSession->isCaptured()&&seconds>std::llround(sidCapturedSeconds.load()*1000.)/1000.+1.e-9))return "Invalid seconds";seconds=end?captureRegions.adjacentEnd(seconds):captureRegions.adjacentStart(seconds,anchor);
 const double oldPos=(sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered)/sidHostRate.load();const bool hadTrace=bool(playerTrace);
 const int inside=target?target->index:captureRegions.markerBoundaryTarget(anchor,end);const bool manualScrub=captureRegions.sliceScrubCursor>=0;bool completed=false;
 // A delayed keypress must never edit a different region after navigation.
 if(target){
  if(inside==-2){if(captureRegions.draft!=target->start)return "Slice changed. Nothing edited";}
  else if(inside==-1&&captureRegions.draft>=0)return "Slice changed. Nothing edited";
  else if(inside>=0){if(inside>=int(captureRegions.regions.size()))return "Slice changed. Nothing edited";const auto& r=captureRegions.regions[size_t(inside)];if(r.start!=target->start||r.end!=target->end)return "Slice changed. Nothing edited";}
 }
 if(inside==-2){if(!end){if(!captureRegions.begin(seconds))return "Invalid or overlapping Start";}else if(!captureRegions.finish(seconds))return "Invalid or overlapping End";else completed=true;}
 else if(inside>=0){const auto& r=captureRegions.regions[size_t(inside)];if(!captureRegions.editRange(inside,r.start,r.end,end?r.start:seconds,end?seconds:r.end))return "Invalid or overlapping slice boundary";captureRegions.editMode=end?2:1;}
 else {if(end)return "Set Slice Start first";if(!captureRegions.begin(seconds))return "Invalid or overlapping Start";}
 sidTraceScrubCache->clear();cancelLiveCaptureLocked();const auto newKey=sidLoopKeyLocked();if(!newKey||(playerTrace&&!(sidActiveLoopKey==newKey)))dropPlayerTraceLocked();sidRegionsDirty.store(true);
 if(inside<0&&!completed&&captureRegions.draft>=0){if(hadTrace){sidSeekTarget=std::llround(oldPos*sidHostRate.load());sidSeekWake.notify_one();}return "Slice Start "+juce::String(captureRegions.draft,3)+" seconds";}
 // Keep the position captured before opening the dialog, or at the key press.
 if(completed)captureRegions.editMode=1;captureRegions.editPinned=true;retainSidSlicePositionLocked(anchor);if(!manualScrub)captureRegions.sliceScrubCursor=-1;return captureRegionLabel(captureRegions)+(captureRegions.editMode==2?". Edit Slice End":". Edit Slice Start");
}
juce::String BiscotProcessor::toggleSidSliceContext(){return setSidSliceEditMode(-1,true);}
juce::String BiscotProcessor::setSidSliceEditMode(int mode,bool keepPosition){
 std::lock_guard<std::mutex> lock(sidMutex);
 captureRegions.clearMergeSelection();const bool contextToggle=mode<0;
 if(contextToggle){
  if(!sidSession||!sidActive.load())return "Open a SID first";
  if(sidComparingOriginal())return "Original";
  // Mix has only local source settings. Ctrl+L owns the loop command.
  if(sidSession->isMix())return "Mix. No Global settings";
  mode=captureRegions.editMode>0?0:1;
  if(mode>0&&(captureRegions.draft<0||sidEntryLocked())){const int at=captureRegions.containing(sidCursorSecondsLocked());if(at>=0)captureRegions.selected=at;else if(!captureRegions.current()&&!captureRegions.regions.empty())captureRegions.selected=0;}
 }
 if(mode==0){const auto position=std::max(0.,sidCursorSecondsLocked())*sidHostRate.load();const bool hadTrace=bool(playerTrace);const bool needsSeek=hadTrace||std::abs(position-(sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered))>.5;cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.leaveSlice();captureRegions.scrubAnchor=position/sidHostRate.load();if(sidSession&&sidSession->isMix())captureRegions.selectMixPosition(position/sidHostRate.load());if(needsSeek){sidPreparingStart=false;sidAdvance.store(false);sidSeekTarget=std::llround(position);sidSeekWake.notify_one();}sidRegionsRecallDirty.store(true);return sidSession&&sidSession->isMix()?juce::String("Mix. Slice ")+juce::String(captureRegions.selected+1)+". Loop Off":juce::String("Global song");}
 if((sidEntryLocked()&&!contextToggle)||sidComparingOriginal())return "SID locked or Original";
 if(!captureRegions.current()||(captureRegions.draft>=0&&!captureRegions.clipboardRegion()&&!sidEntryLocked()))return "Set Slice Start and End first";
 const bool entering=captureRegions.editMode<=0||(sidSession&&sidSession->isMix()&&!captureRegions.loop);captureRegions.editMode=mode;captureRegions.editPinned=true;
 if(entering&&contextToggle){
  // Selecting a listening context is independent of enabling a loop.
  const auto* region=captureRegions.current();const double pos=sidCursorSecondsLocked();
  captureRegions.loop=captureRegions.loop&&region->content!=SidSliceContent::ripple;
  if(keepPosition&&pos>=region->start&&pos<region->end){captureRegions.scrubAnchor=pos;if(captureRegions.loop)retainSidSlicePositionLocked(pos);}
  else{captureRegions.scrubAnchor=region->start;cancelLiveCaptureLocked();seekCaptureStartLocked(false);}
 }else if(entering){captureRegions.loop=captureRegions.current()->content!=SidSliceContent::ripple;captureRegions.scrubAnchor=captureRegions.current()->start;sidRegionsRecallDirty.store(true);cancelLiveCaptureLocked();const double pos=sidCursorSecondsLocked();if(keepPosition&&pos>=captureRegions.current()->start&&pos<captureRegions.current()->end)retainSidSlicePositionLocked(pos);else seekCaptureStartLocked(false);}
 sidRegionsRecallDirty.store(true);return "Slice "+juce::String(captureRegions.selected+1)+(mode==1?" Start":" End");
}
BiscotProcessor::SidSliceUiSnapshot BiscotProcessor::sidSliceUiSnapshot(){std::lock_guard<std::mutex> lock(sidMutex);SidSliceUiSnapshot snapshot;
 for(size_t i=0;i<snapshot.values.size();++i){snapshot.values[i]=sidValue(i);snapshot.curves[i]=sidSliceDefaultCurve;}
 snapshot.mix=sidSession&&sidSession->isMix();if(snapshot.mix){const auto& sequence=sidSession->sourceMix();const auto* region=captureRegions.current();const auto part=sidMixPartAt(sequence,region?region->start:0.);if(!sequence.empty())snapshot.chips=unsigned(sequence[part.index].traces.size());}
 if(sidComparingOriginal())return snapshot;

 if(captureRegions.draft>=0)snapshot.boundary={-2,captureRegions.draft,captureRegions.draft};
 if(const auto* r=captureRegions.clipboardRegion()){
  snapshot.number=captureRegions.selected+1;snapshot.mode=std::max(0,captureRegions.editMode);snapshot.boundary={captureRegions.selected,r->start,r->end};
  for(const auto& l:r->lanes)if(sidValidSliceLane(l)){snapshot.automated[l.parameter]=true;snapshot.curves[l.parameter]=l.curve;if(snapshot.mode>0)snapshot.values[l.parameter]=snapshot.mode==2?l.end:l.start;}
 }
 return snapshot;}
BiscotProcessor::SidSliceFadeTarget BiscotProcessor::sidSliceFadeTarget(){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);const auto row=currentSidEntry();
 std::lock_guard<std::mutex> lock(sidMutex);if(row<0||row!=sidLoadedRow.load())return {};
 if(!sidSession||!sidActive.load()||sidEntryLocked())return {};
 if(const auto* r=captureRegions.clipboardRegion())return {{captureRegions.selected,r->start,r->end},r->fade};
 return {};
}
juce::String BiscotProcessor::setSidSliceFade(int row,SidSliceDeleteTarget target,const SidSongFade& fade){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(row!=currentSidEntry()||row!=sidLoadedRow.load())return "Song changed. Fades not saved";
 if(sidEntryLocked())return "SID locked";
 if(sidComparingOriginal())return "Original. Switch to Compare to edit";
 {std::lock_guard<std::mutex> audio(sidMutex);
  if(!sidSession||!sidActive.load()||target.index<0||target.index>=int(captureRegions.regions.size()))return "Slice changed. Fades not saved";
  auto& r=captureRegions.regions[size_t(target.index)];
  if(r.start!=target.start||r.end!=target.end||r.content==SidSliceContent::ripple)return "Slice changed or deleted. Fades not saved";
  r.fade=fade;sidRegionsDirty.store(true);
 }
 storeSidRegions();return {};
}
bool BiscotProcessor::setSidSliceEditValue(size_t i,float value,bool curve){std::lock_guard<std::mutex> lock(sidMutex);auto* r=captureRegions.current();if(!captureRegions.clipboardRegion()||!r||!sidSliceCanEdit(captureRegions.selected+1,captureRegions.editMode,curve)||!sidSliceEligible(i)||sidEntryLocked()||sidComparingOriginal())return false;sidEditSliceLane(r->lanes,i,sidWorkingValue(i),value,captureRegions.editMode,curve);if(curve)captureRegions.editPinned=true;sidTraceScrubCache->clear();sidRegionsDirty.store(true);return true;}
bool BiscotProcessor::clearSidSliceLane(size_t i,bool curve){std::lock_guard<std::mutex> lock(sidMutex);auto* r=captureRegions.current();if(!captureRegions.clipboardRegion()||!r||!sidSliceCanEdit(captureRegions.selected+1,captureRegions.editMode,curve)||sidEntryLocked()||sidComparingOriginal())return false;if(sidSession&&sidSession->isMix()){auto lane=std::find_if(r->lanes.begin(),r->lanes.end(),[i](const auto& l){return l.parameter==i;});if(lane==r->lanes.end())return false;sidPutSliceLane(r->lanes,{i,lane->start,lane->start,0});sidTraceScrubCache->clear();sidRegionsDirty.store(true);return true;}const auto before=r->lanes.size();r->lanes.erase(std::remove_if(r->lanes.begin(),r->lanes.end(),[i](const auto& lane){return lane.parameter==i;}),r->lanes.end());if(before==r->lanes.size())return false;sidTraceScrubCache->clear();sidRegionsDirty.store(true);return true;}
juce::String BiscotProcessor::rewindSidSong(){if(songTransportBlocksSid())return "Song Tracker active";std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession||!sidActive.load())return "Open a SID first";cancelLiveCaptureLocked();dropPlayerTraceLocked();captureRegions.loop=false;captureRegions.sliceScrubCursor=-1;captureRegions.editMode=0;captureRegions.editPinned=false;if(!sidEntryLocked())captureRegions.draft=-1;captureRegions.scrubAnchor=-1;captureRegions.endCursor=-1;if(sidSession->isMix())captureRegions.selectMixPosition(sidStartMs.load()/1000.);sidRegionsDirty.store(true);if(sidCommand.load()==3){sidCommand.store(0);sidTransportEngaged.store(false);sidPlaying.store(false);sidStopped=true;sidTriggerOwns=false;}sidIntroFrames=sidRealtimePauseFrames(sidIntroMs,sidHostRate.load());sidPauseFrames=0;sidTailStarted=false;sidAdvance.store(false);sidPreparingStart=false;sidSeekTarget=std::llround(sidStartMs.load()*sidHostRate.load()/1000.);sidDelay.clearDelay();sidSeekWake.notify_one();return sidSession->isMix()?juce::String("Mix start. Slice 1"):juce::String("Song start. Global song settings");}
juce::String BiscotProcessor::jumpSidSliceBoundary(bool end){
 if(sidEntryLocked())return "SID locked";
 if(songTransportBlocksSid())return "Song Tracker active";
 std::unique_lock<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load())return "Open a SID first";
 if(!captureRegions.current())return "No capture regions";
 const int number=captureRegions.selected+1;
 if(!end){const double start=captureRegions.current()->start;captureRegions.scrubAnchor=start;captureRegions.sliceScrubCursor=captureRegions.draft>=0?start:-1.;captureRegions.editMode=1;seekCaptureStartLocked();return "Slice "+juce::String(number)+" Start "+juce::String(start,3)+" seconds";}
 const double position=captureRegions.jumpEnd();if(sidSession->isMix()){captureRegions.selectMixPosition(position);captureRegions.endCursor=position;}
 // Freeze the transport at the exclusive End. The exact marker is retained
 // independently of sample-frame rounding and of the seek worker's warm-up.
 const bool wasEngaged=sidTransportEngaged.load()||sidTransportPlaying();
 sidCommand.store(0);sidPlaying.store(false);sidTransportEngaged.store(wasEngaged);sidTriggerOwns=false;sidTriggerLast=std::clamp(int(std::lround(sidValue(0)*2.f)),0,2);
 cancelLiveCaptureLocked();dropPlayerTraceLocked();sidPauseFrames=0;sidTailStarted=false;sidAdvance.store(false);sidPreparingStart=false;
 const double rate=sidHostRate.load();sidSeekTarget=std::int64_t(std::ceil(position*rate));captureRegions.scrubAnchor=double(sidSeekTarget.load())/rate;sidDelay.clearDelay();sidSeekWake.notify_one();
 const bool mix=sidSession&&sidSession->isMix();lock.unlock();if(wasEngaged)setSidValue(sidTriggerIndex,.5f);
 return "Slice "+juce::String(number)+" End "+juce::String(position,3)+" seconds. Loop Off. Paused."+(mix?juce::String(" Mix"):juce::String(" Global song settings"));
}
BiscotProcessor::SidSliceDeleteTarget BiscotProcessor::sidSliceDeleteTarget(bool atPlayhead){
 std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal()||captureRegions.draft>=0)return {};
 if(atPlayhead&&captureRegions.editMode<=0&&!captureRegions.loop){const double rate=sidHostRate.load();const double pos=captureRegions.endCursor>=0&&!sidTransportPlaying()?captureRegions.endCursor:(sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered)/rate;int i=captureRegions.containing(pos);if(i<0){const auto* current=captureRegions.current();if(current&&sidSeekTarget>=0&&std::abs(pos-current->start)<=.5/rate+1.e-10)i=captureRegions.selected;}if(i<0)return {};const auto& r=captureRegions.regions[size_t(i)];return {i,r.start,r.end};}
 if(const auto* r=captureRegions.current();r&&captureRegions.editMode>0)return {captureRegions.selected,r->start,r->end};
 return {};
}
BiscotProcessor::SidSliceDeleteTarget BiscotProcessor::sidSliceRangeTarget(double anchor,bool end){
 std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return {};
 const int i=captureRegions.markerBoundaryTarget(anchor,end);if(i==-2)return {-2,captureRegions.draft,std::max(captureRegions.draft+.001,anchor)};
 if(i<0)return {};const auto& r=captureRegions.regions[size_t(i)];return {i,r.start,r.end};
}
juce::String BiscotProcessor::editSidSliceRange(SidSliceDeleteTarget target,double start,double end,double anchor){
 std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked or Original";
 if(fragmentCaptureBusy.load())return "SID capture in progress";
 if(sidSession->isMix()&&(start!=target.start||end!=target.end))return "Mix slice boundaries are fixed. Insert at the cursor to split a slice";
 if(sidSession->isCaptured()&&end>std::max(target.end,std::llround(sidCapturedSeconds.load()*1000.)/1000.)+1.e-9)return "End exceeds captured SID duration";
 if(!captureRegions.editRange(target.index,target.start,target.end,start,end))return "Invalid or overlapping slice";
 sidTraceScrubCache->clear();cancelLiveCaptureLocked();
 // A no-op numeric confirmation can reuse the existing trace and checkpoints.
 const auto key=sidLoopKeyLocked();if(playerTrace&&!(sidActiveLoopKey==key))dropPlayerTraceLocked();
 captureRegions.editPinned=true;sidRegionsDirty.store(true);retainSidSlicePositionLocked(anchor);return "Slice saved";
}
juce::String BiscotProcessor::sidSliceInformation(){
 std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load())return "Open a SID first";
 return captureRegionLabel(captureRegions);
}
juce::String BiscotProcessor::extendSidSliceSelection(int direction){
 if(songTransportBlocksSid())return "Song Tracker active";
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
 if(currentSidEntry()!=sidLoadedRow.load()||fragmentCaptureBusy.load())return "Select a loaded SID";
 if(!captureRegions.clipboardRegion())return "Select a completed slice first";
 if(!captureRegions.extendMergeSelection(direction))return {};
 const auto [first,last]=captureRegions.mergeRange();
 sidRegionsRecallDirty.store(true);cancelLiveCaptureLocked();seekCaptureStartLocked(false);
 return first==last?juce::String("Slice ")+juce::String(first+1):juce::String("Slices ")+juce::String(first+1)+" to "+juce::String(last+1)+" selected";
}
juce::String BiscotProcessor::mergeSidSlices(){
 if(songTransportBlocksSid())return "Song Tracker active";
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(currentSidEntry()!=sidLoadedRow.load())return "Select a loaded SID";
 int number=0;
 {
  std::lock_guard<std::mutex> lock(sidMutex);
  if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
  if(fragmentCaptureBusy.load())return "SID capture in progress";
  const auto [first,last]=captureRegions.mergeRange();
  if(first<0||last<=first)return "Select adjacent slices first";
  // Mix physical trace boundaries must remain marker boundaries: capture,
  // copy and chip-grid lookup currently assume one source per region.
  if(sidSession->isMix()){
   const auto& sequence=sidSession->sourceMix();if(sequence.empty())return "Empty Mix";
   const auto range=sidMixPartAt(sequence,captureRegions.regions[size_t(first)].start);
   if(captureRegions.regions[size_t(last)].end>range.end+1.e-9)return "Cannot merge across Mix source boundaries";
  }
  if(!captureRegions.mergeSelected())return "Cannot merge non-adjacent slices or different content modes";
  number=captureRegions.selected+1;
  sidTraceScrubCache->clear();cancelLiveCaptureLocked();dropPlayerTraceLocked();
  sidRegionsDirty.store(true);sidRegionsRecallDirty.store(true);seekCaptureStartLocked(false);
 }
 storeSidRegions();return "Merged. Slice "+juce::String(number);
}
juce::String BiscotProcessor::splitSidSlice(){
 if(songTransportBlocksSid())return "Song Tracker active";
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(currentSidEntry()!=sidLoadedRow.load())return "Select a loaded SID";
 {
  std::lock_guard<std::mutex> lock(sidMutex);
  if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
  if(fragmentCaptureBusy.load())return "SID capture in progress";
  if(!captureRegions.clipboardRegion())return "Select a completed slice first";
  const double position=captureRegions.scrubPosition(sidCursorSecondsLocked());
  if(!captureRegions.splitSelected(position))return "Cannot split. Choose a point inside the slice, at least one millisecond from either boundary";
  const double at=captureRegions.current()->start;
  sidTraceScrubCache->clear();cancelLiveCaptureLocked();dropPlayerTraceLocked();
  sidRegionsDirty.store(true);sidRegionsRecallDirty.store(true);
  retainSidSlicePositionLocked(at);
 }
 storeSidRegions();
 std::lock_guard<std::mutex> lock(sidMutex);
 return "Slice split. "+captureRegionLabel(captureRegions);
}
juce::String BiscotProcessor::deleteSidMixSlice(SidSliceDeleteTarget target){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 SidMixTraceSequence sequence;std::vector<SidCaptureMarker> markers;SidMixSnapshot base{};double rate=0.,bpm=120.;
 {std::lock_guard<std::mutex> audio(sidMutex);
  if(!sidSession||!sidSession->isMix()||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
  if(fragmentCaptureBusy.load())return "SID capture in progress";
  if(target.index<0||size_t(target.index)>=captureRegions.regions.size())return "Slice changed. Nothing deleted";
  const auto& r=captureRegions.regions[size_t(target.index)];if(r.start!=target.start||r.end!=target.end)return "Slice changed. Nothing deleted";
  sequence=sidSession->sourceMix();for(const auto& m:captureRegions.regions)markers.push_back({m.start,m.end,m.saved,m.lanes,m.content,m.fade});
  for(size_t i=0;i<base.size();++i)base[i]=sidWorkingValue(i);rate=sidHostRate.load();bpm=sidCurrentBpm.load();
 }
 try{
  const auto result=sidMixDeleteRange(sequence,markers,base,target.start,target.end,[&](const SidMixTraceSegment& part,int a,int b,const std::vector<SidCaptureMarker>& local){
   const double end=b==part.milliseconds?double(part.traces.front()->cycles)/part.traces.front()->initial.clock:b/1000.;
   return captureSidPlaylistClip(part.traces,rate,1,base,bpm,a/1000.,end,local);
  });
  storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();const int row=currentSidEntry();auto old=tree.getChild(row);
  if(!sidIsMix(old)||sidLoadedRow.load()!=row)return "Mix changed. Nothing deleted";
  if(result.sequence.empty()){auto error=removeSidEntry(row);return error.isNotEmpty()?error:juce::String("Last slice deleted. Empty Mix removed");}
  const auto source=writeSidMix(result.sequence);if(!source.isValid())return "Mix exceeds storage or fragment limit. Nothing deleted";
  auto entry=old.createCopy();auto replaceChild=[&](const juce::ValueTree& child){auto previous=entry.getChildWithName(child.getType());if(previous.isValid())entry.removeChild(previous,nullptr);entry.addChild(child,-1,nullptr);};
  replaceChild(source);entry.setProperty("capturedMs",result.milliseconds,nullptr);entry.removeProperty("trimStart",nullptr);entry.removeProperty("trimEnd",nullptr);
  juce::ValueTree regions("SIDRegions");regions.setProperty("noisePitchPerOperator",true,nullptr);regions.setProperty("selected",-1,nullptr);regions.setProperty("recallMode",0,nullptr);regions.setProperty("recallLoop",false,nullptr);
  for(const auto& r:result.markers){juce::ValueTree region("Region");region.setProperty("start",r.start,nullptr);region.setProperty("end",r.end,nullptr);region.setProperty("content",int(r.content),nullptr);writeSidSliceFade(region,r.fade);for(const auto& lane:r.lanes){juce::ValueTree a("Lane");a.setProperty("id",sidPlayerParameters[lane.parameter].id,nullptr);a.setProperty("start",lane.start,nullptr);a.setProperty("end",lane.end,nullptr);a.setProperty("curve",lane.curve,nullptr);if(lane.curveFrom!=0.||lane.curveTo!=1.){a.setProperty("curveFrom",lane.curveFrom,nullptr);a.setProperty("curveTo",lane.curveTo,nullptr);}region.addChild(a,-1,nullptr);}regions.addChild(region,-1,nullptr);}replaceChild(regions);
  if(!sidValidLink(entry))return "Invalid Mix. Nothing deleted";
  sidLoadedRow.store(-1);tree.removeChild(old,nullptr);tree.addChild(entry,row,nullptr);
  auto error=selectSidEntry(row);if(error.isNotEmpty()){tree.removeChild(entry,nullptr);tree.addChild(old,row,nullptr);selectSidEntry(row);return error;}
  {std::lock_guard<std::mutex> audio(sidMutex);const double position=std::min(result.cursorMs,result.milliseconds-1)/1000.;captureRegions.selectMixPosition(position);captureRegions.scrubAnchor=position;sidIntroFrames=0;sidPreparingStart=false;sidRegionsDirty.store(true);const auto frame=std::ceil(position*rate-1.e-7);if(!seekMixExactBoundaryLocked(frame)){sidSeekTarget=std::int64_t(frame);sidSeekWake.notify_one();}}
  sidPlaylistRevision.fetch_add(1);return "Slice deleted. "+juce::String(int(result.markers.size()))+" slices";
 }catch(const std::exception& e){return "Mix deletion failed: "+juce::String::fromUTF8(e.what());}
}
juce::String BiscotProcessor::deleteSidSlice(SidSliceDeleteTarget target){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 std::unique_lock<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
 if(fragmentCaptureBusy.load())return "SID capture in progress";
 if(sidSession->isMix()){lock.unlock();return deleteSidMixSlice(target);}
 const double position=sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered;
 const bool hadTrace=bool(playerTrace);
 if(!captureRegions.erase(target.index,target.start,target.end))return "Slice changed. Nothing deleted";sidTraceScrubCache->clear();
 cancelLiveCaptureLocked();dropPlayerTraceLocked();
 // A captured trace uses a separate machine; reconstruct the real SID at the
 // same source position instead of jumping to the old native cursor.
 if(hadTrace){sidPreparingStart=false;sidAdvance.store(false);sidSeekTarget=std::llround(position);sidDelay.clearDelay();sidSeekWake.notify_one();}
 sidRegionsDirty.store(true);
 return "Slice "+juce::String(target.index+1)+" deleted. "+juce::String(int(captureRegions.regions.size()))+" slices. Loop Off. Global song settings";
}
juce::String BiscotProcessor::deleteSidSliceContent(SidSliceDeleteTarget target,SidSliceContent mode){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 {std::unique_lock<std::mutex> lock(sidMutex);
  if(sidSession&&sidSession->isMix()&&mode==SidSliceContent::ripple){lock.unlock();return deleteSidMixSlice(target);}
  if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
  if(fragmentCaptureBusy.load())return "SID capture in progress";
  const double position=sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered;const bool hadTrace=bool(playerTrace);
  if(!captureRegions.setContent(target.index,target.start,target.end,mode))return "Slice changed. Nothing deleted";sidTraceScrubCache->clear();
  cancelLiveCaptureLocked();
  if(mode==SidSliceContent::silence){retainSidSlicePositionLocked(position/sidHostRate.load());}
  else{dropPlayerTraceLocked();if(sidSession->isMix())captureRegions.selectMixPosition(target.end);}
  if(hadTrace&&mode==SidSliceContent::ripple){sidPreparingStart=false;sidAdvance.store(false);sidSeekTarget=std::llround(position);sidSeekWake.notify_one();}
  sidRegionsDirty.store(true);
 }
 storeSidRegions();return mode==SidSliceContent::ripple?"Ripple delete":"Silence";
}
juce::String BiscotProcessor::copySidSliceSettings(){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
 SidSliceClipboard clip;if(!captureRegions.copySelected(clip))return "Slice settings: select a completed slice first";
 SidMixSnapshot base{};for(size_t i=0;i<base.size();++i)base[i]=sidWorkingValue(i);
 // Include unchanged grid values as well as edited endpoints and curve domains.
 // Hosted VST3 instances/states are not part of this clipboard.
 clip.lanes=sidMixFullLanes(base,clip.lanes,true);sidSettingsClipboard=std::move(clip);
 return "Slice settings copied. "+juce::String(sidSettingsClipboard.duration,3)+" seconds";
}
juce::String BiscotProcessor::pasteSidSliceSettings(){
 if(songTransportBlocksSid())return "Song Tracker active";
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);std::lock_guard<std::mutex> lock(sidMutex);
 if(!sidSession||!sidActive.load()||sidEntryLocked()||sidComparingOriginal())return "SID locked, Original or not loaded";
 if(fragmentCaptureBusy.load())return "SID capture in progress";
 if(sidSettingsClipboard.duration<sidCaptureMinSeconds-1.e-9)return "Slice settings clipboard empty";
 const double rate=sidHostRate.load();const auto limit=sidPlaybackEndFrames(rate);
 const double position=captureRegions.scrubPosition(sidCursorSecondsLocked());
 const double start=captureRegions.settingsPasteStart(position,rate);
 if(start<0.)return "No destination cursor";
 if(start+sidSettingsClipboard.duration>sidCaptureMaxSeconds+1.e-9)return "Slice exceeds maximum position (3600 seconds)";
 if(limit>=0&&start+sidSettingsClipboard.duration>double(limit)/rate+1./rate+1.e-9)return "Slice exceeds song End";
 const bool pendingStart=captureRegions.draft>=0;
 const bool mix=sidSession->isMix();
 const auto result=mix?captureRegions.pasteMixSettings(sidSettingsClipboard,start):captureRegions.paste(sidSettingsClipboard,start);
 if(result==SidCaptureRegions::PasteResult::overlap)return mix?juce::String("Settings must fit inside one Mix slice"):juce::String("Slice overlaps an existing slice");
 if(result==SidCaptureRegions::PasteResult::noMixSlice)return "No Mix material at destination. Move inside a Mix slice";
 if(result==SidCaptureRegions::PasteResult::shortRemainder)return "Paste would leave a Mix slice shorter than one millisecond";
 if(result==SidCaptureRegions::PasteResult::capacity)return "Slice limit reached";
 if(result==SidCaptureRegions::PasteResult::empty)return "Slice settings clipboard empty";
 if(result!=SidCaptureRegions::PasteResult::ok)return "Invalid slice range at "+juce::String(start,3)+" seconds";
 captureRegions.editPinned=true;captureRegions.scrubAnchor=captureRegions.current()->start;
 sidTraceScrubCache->clear();cancelLiveCaptureLocked();sidRegionsDirty.store(true);seekCaptureStartLocked(false);
 return juce::String(pendingStart?"Pending Start replaced. Slice settings pasted. ":"Slice settings pasted. ")+captureRegionLabel(captureRegions);
}
juce::String BiscotProcessor::copySidSelection(){
 // Use the completed selection in the engine, independently of grid focus
 // and of a separate unfinished Start.
 bool selected=false;{std::lock_guard<std::mutex> lock(sidMutex);
  selected=sidSession&&sidActive.load()&&!sidComparingOriginal()&&!sidEntryLocked()&&captureRegions.clipboardRegion()!=nullptr;
 }
 return selected?copySidSlice(false):copySidPlaylistSong();
}
juce::String BiscotProcessor::copySidSlice(bool cut){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(sidSliceCopyBusy.load())return "Slice capture in progress";
 if(sidSliceCopyWorker.joinable())sidSliceCopyWorker.join();
 auto clip=std::make_shared<SidPlaylistClip>();std::vector<std::uint8_t> source;SidTraceSet sourceTraces;std::vector<SidCaptureMarker> regions;double start=0.,end=0.,rate=0.,bpm=120.;unsigned song=1,chips=1;int number=0;
 {std::lock_guard<std::mutex> lock(sidMutex);
  if(!sidSession||!sidActive.load()||sidComparingOriginal()||sidEntryLocked())return "SID locked, Original or not loaded";
  if(sidSession->hasOpl())return "FM-YAM: register slice copy/cut is not supported yet";
  if(cut&&sidSession->isMix())return "Copy Mix slices without Cut";if(cut&&fragmentCaptureBusy.load())return "SID capture in progress";
  const auto* r=captureRegions.clipboardRegion();if(!r||r->content==SidSliceContent::ripple)return "Slice content: select a playable completed slice first";
  if(cut&&captureRegions.draft>=0)return "Finish the pending Start before cutting";
  number=captureRegions.selected+1;start=r->start;end=r->end;rate=sidHostRate.load();bpm=sidCurrentBpm.load();song=sidSession->song();chips=sidSession->chipCount();clip->lanes=r->lanes;clip->content=r->content;clip->fade=r->fade;
  for(size_t i=0;i<clip->mix.size();++i)clip->mix[i]=sidWorkingValue(i);
  if(r->previewGeneration==sidCheckpointGeneration&&r->previewRate==rate)clip->traces=r->previewTraces;else if(r->trace&&chips==1)clip->traces={r->trace};
  if(sidSession->isMix()){
   double offset=0.;bool found=false;for(const auto& item:sidSession->sourceMix()){const double finish=offset+item.milliseconds/1000.;if(start>=offset-1.e-8&&end<=finish+1.e-8){sourceTraces=item.traces;chips=unsigned(sourceTraces.size());const double localStart=std::max(0.,start-offset),localEnd=std::min(finish-offset,end-offset);std::vector<SidCaptureMarker> absolute;for(const auto& marker:captureRegions.regions)absolute.push_back({marker.start,marker.end,marker.saved,marker.lanes,marker.content,marker.fade});sidMixAppendMarkers(regions,absolute,offset,finish,0.,nullptr,true);start=localStart;end=localEnd;clip->traces.clear();if(start==0.&&std::abs(end-finish+offset)<1.e-8){clip->traces=sourceTraces;end=double(sourceTraces.front()->cycles)/sourceTraces.front()->initial.clock;}found=true;break;}offset=finish;}
   if(!found)return "Select a slice within one Mix fragment";
  }else sourceTraces=sidSession->sourceTraces();if(!sourceTraces.empty()&&start==0.&&std::abs(end-sidCapturedSeconds.load())<.001)clip->traces=sourceTraces;
  if(!sidSession->isMix()&&!sourceTraces.empty()&&start==0.&&std::abs(end-sidCapturedSeconds.load())<.001)end=sidCapturedSeconds.load();
  if(!sidPlaylistTraceMatches(clip->traces,end-start,chips))clip->traces.clear();
  if(cut&&clip->traces.empty())return "Slice not prepared. Copy first; original kept";
  if(cut){const double position=sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered;const bool hadTrace=bool(playerTrace);if(!captureRegions.erase(number-1,r->start,r->end))return "Slice changed. Nothing cut";sidTraceScrubCache->clear();cancelLiveCaptureLocked();dropPlayerTraceLocked();if(hadTrace){sidPreparingStart=false;sidAdvance.store(false);sidSeekTarget=std::llround(position);sidDelay.clearDelay();sidSeekWake.notify_one();}sidRegionsDirty.store(true);}
  if(clip->traces.empty()&&!sidSession->isMix()){source=sidSession->sourceBytes();for(const auto& region:captureRegions.regions)regions.push_back({region.start,region.end,region.saved,region.lanes,region.content,region.fade});}
 }
 auto entry=sidPlaylistTree().getChild(currentSidEntry());auto title=entry.getProperty("title",entry.getProperty("file")).toString()+" - Slice "+juce::String(number);sidClipboardIsSlice=true;
 {std::lock_guard<std::mutex> lock(sidSliceCopyMutex);sidCopiedSlice.reset();sidCopiedSliceTitle=title;sidSliceCopyMessage.clear();if(!clip->traces.empty()){sidCopiedSlice=clip;return cut?"Slice cut":"Slice copied";}}
 sidSliceCopyBusy.store(true);
 try{sidSliceCopyWorker=std::thread([this,clip,source=std::move(source),sourceTraces=std::move(sourceTraces),regions=std::move(regions),start,end,rate,bpm,song]{try{const auto cancel=[this]{return sidSliceCopyExit.load();};clip->traces=sourceTraces.empty()?captureSidPlaylistClip(source,rate,song,clip->mix,bpm,start,end,regions,cancel):captureSidPlaylistClip(sourceTraces,rate,song,clip->mix,bpm,start,end,regions,cancel);std::lock_guard<std::mutex> lock(sidSliceCopyMutex);sidCopiedSlice=clip;sidSliceCopyMessage="Slice copied";}catch(const std::exception& e){std::lock_guard<std::mutex> lock(sidSliceCopyMutex);sidSliceCopyMessage="Slice copy failed: "+juce::String::fromUTF8(e.what());}sidSliceCopyBusy.store(false);});}catch(...){sidSliceCopyBusy.store(false);return "Cannot start slice capture";}
 return "Capturing slice";
}
juce::String BiscotProcessor::pasteSidSlice(){
 if(songTransportBlocksSid())return "Song Tracker active";
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(!sidClipboardIsSlice)return "Slice clipboard empty";if(sidSliceCopyBusy.load())return "Slice capture in progress";
 std::shared_ptr<const SidPlaylistClip> clip;juce::String title;{std::lock_guard<std::mutex> lock(sidSliceCopyMutex);clip=sidCopiedSlice;title=sidCopiedSliceTitle;}
 if(!clip||!sidPlaylistTraceValid(clip->traces))return "Slice clipboard empty or invalid";
 const int ms=std::max(1,int(std::llround(clip->seconds()*1000.)));storeSidRegions();captureSidMix();auto tree=sidPlaylistTree();if(!tree.isValid()){tree=juce::ValueTree("SIDPlaylist");tree.setProperty("selected",-1,nullptr);tree.setProperty("lengthMode",0,nullptr);state.state.addChild(tree,-1,nullptr);}
 const int oldRow=currentSidEntry();auto old=tree.getChild(oldRow);const bool hasTarget=old.isValid();const bool existingMix=sidIsMix(old),existingClip=sidIsClip(old);if(hasTarget&&bool(old.getProperty("locked",false)))return "SID locked";
 // A Mix edit is prepared before touching the destination row. For a normal
 // SID make a new row and leave the original executable/playlist item intact.
 SidMixTraceSequence before,after;std::vector<SidCaptureMarker> oldMarkers,newMarkers;SidMixSnapshot base=clip->mix;int insert=0,from=0,to=0;double bpm=sidCurrentBpm.load(),rate=sidHostRate.load();
 try{
  if(hasTarget){
   if(!sidActive.load()||sidLoadedRow.load()!=oldRow)return "Select a loaded destination SID";
   if(sidComparingOriginal())return "Exit Original before pasting";
   oldMarkers=readSidSliceMarkers(old.getChildWithName("SIDRegions"));
   if(!existingMix&&std::any_of(oldMarkers.begin(),oldMarkers.end(),[](const auto& m){return m.content==SidSliceContent::ripple;}))return "Remove ripple deletions before assembling a Mix";
   for(size_t i=0;i<base.size();++i)base[i]=sidWorkingValue(i);
   from=existingMix||existingClip?0:std::max(0,int(old.getProperty("trimStart",0)));
   to=existingMix||existingClip?int(old.getProperty("capturedMs",0)):sidEntryEnd(old,personalSidLengths,sidCurrentHash,sidSong.load(),sidLengthMode());
   if(to<=from||to>3600000-ms)return "Set a finite End before creating a Mix";
   const auto at=sidSliceMarkPosition();if(at<0.)return "No destination cursor";insert=std::clamp(int(std::llround(at*1000.)),from,to);
   // The end anchor of a previous paste remains exact even at the last frame.
   
   if(existingMix||existingClip){
    SidMixTraceSequence source=existingMix?readSidMix(old):SidMixTraceSequence{{readSidClip(old),to}};if(source.empty())return "Invalid destination source";
    int cursor=0;
    for(auto& part:source){const int finish=cursor+part.milliseconds;if(part.traces.empty())return "Invalid destination fragment";
     if(finish<=insert)before.push_back(part);else if(cursor>=insert)after.push_back(part);else{
      const double split=(insert-cursor)/1000.;const double actual=double(part.traces.front()->cycles)/part.traces.front()->initial.clock;
      if(split>=actual||split<.001||actual-split<.001)return "Choose a cursor at least one millisecond from the boundary";
      std::vector<SidCaptureMarker> local;sidMixAppendMarkers(local,oldMarkers,cursor/1000.,finish/1000.,0.,nullptr,true);
      auto a=captureSidPlaylistClip(part.traces,rate,1,base,bpm,0.,split,local);auto b=captureSidPlaylistClip(part.traces,rate,1,base,bpm,split,actual,local);
      before.push_back({std::move(a),insert-cursor});after.push_back({std::move(b),finish-insert});
     }cursor=finish;
    }
   }else{
    std::vector<std::uint8_t> bytes;unsigned song=1;{std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession)return "No SID loaded";bytes=sidSession->sourceBytes();song=sidSession->song();}
    if(insert>from)before.push_back({captureSidPlaylistClip(bytes,rate,song,base,bpm,from/1000.,insert/1000.,oldMarkers),insert-from});
    if(to>insert)after.push_back({captureSidPlaylistClip(bytes,rate,song,base,bpm,insert/1000.,to/1000.,oldMarkers),to-insert});
   }
  }
  const int at=insert-from;const auto* fill=existingMix?nullptr:&base;
  sidMixAppendMarkers(newMarkers,oldMarkers,from/1000.,insert/1000.,0.,fill,existingMix);
  if(!newMarkers.empty()&&std::abs(newMarkers.back().end-at/1000.)<1.e-8)newMarkers.back().end=at/1000.;
  newMarkers.push_back({at/1000.,(at+ms)/1000.,false,sidMixFullLanes(clip->mix,clip->lanes),clip->content,clip->fade});
  sidMixAppendMarkers(newMarkers,oldMarkers,insert/1000.,to/1000.,(at+ms)/1000.,fill,existingMix);
  SidMixTraceSequence sequence=std::move(before);sequence.push_back({clip->traces,ms});sequence.insert(sequence.end(),after.begin(),after.end());
  newMarkers=sidMixCoverMarkers(sequence,newMarkers,base);
  const auto source=writeSidMix(sequence);if(!source.isValid())return "Mix exceeds storage or fragment limit";
  juce::ValueTree entry=existingMix?old.createCopy():juce::ValueTree("SID");
  if(!existingMix){for(size_t i=0;i<base.size();++i)if(sidIsFxRouting(i))base[i]=sidPlayerParameters[i].initial;entry.setProperty("file","Mix-"+juce::Uuid().toString()+".sidclip",nullptr);entry.setProperty("title","Mix - Untitled",nullptr);}
  entry.setProperty("capturedMs",to-from+ms,nullptr);entry.setProperty("song",1,nullptr);entry.setProperty("songs",1,nullptr);entry.setProperty("startSong",1,nullptr);entry.setProperty("trackRow",true,nullptr);entry.setProperty("noisePitchPerOperator",true,nullptr);entry.removeProperty("trimStart",nullptr);entry.removeProperty("trimEnd",nullptr);
  auto replaceChild=[&](const juce::ValueTree& child){auto previous=entry.getChildWithName(child.getType());if(previous.isValid())entry.removeChild(previous,nullptr);entry.addChild(child,-1,nullptr);};replaceChild(source);
  for(size_t i=0;i<base.size();++i)if(sidIsSongSetting(i))entry.setProperty(juce::Identifier(juce::String("mix_")+sidPlayerParameters[i].id),base[i],nullptr);
  juce::ValueTree markers("SIDRegions");markers.setProperty("noisePitchPerOperator",true,nullptr);markers.setProperty("selected",-1,nullptr);markers.setProperty("recallMode",0,nullptr);markers.setProperty("recallLoop",false,nullptr);
  for(const auto& r:newMarkers){juce::ValueTree region("Region");region.setProperty("start",r.start,nullptr);region.setProperty("end",r.end,nullptr);region.setProperty("content",int(r.content),nullptr);writeSidSliceFade(region,r.fade);for(const auto& lane:r.lanes){juce::ValueTree a("Lane");a.setProperty("id",sidPlayerParameters[lane.parameter].id,nullptr);a.setProperty("start",lane.start,nullptr);a.setProperty("end",lane.end,nullptr);a.setProperty("curve",lane.curve,nullptr);if(lane.curveFrom!=0.||lane.curveTo!=1.){a.setProperty("curveFrom",lane.curveFrom,nullptr);a.setProperty("curveTo",lane.curveTo,nullptr);}region.addChild(a,-1,nullptr);}markers.addChild(region,-1,nullptr);}replaceChild(markers);
  if(!sidValidLink(entry))return "Invalid Mix";
  const bool replace=existingMix||existingClip;const int row=replace?oldRow:(hasTarget?oldRow+1:tree.getNumChildren());if(replace){sidLoadedRow.store(-1);tree.removeChild(old,nullptr);}tree.addChild(entry,row,nullptr);
  auto error=selectSidEntry(row);if(error.isNotEmpty()){tree.removeChild(entry,nullptr);if(replace)tree.addChild(old,row,nullptr);if(hasTarget)selectSidEntry(oldRow);return error;}
  {std::lock_guard<std::mutex> lock(sidMutex);captureRegions.selectMixPosition((at+ms)/1000.);captureRegions.endCursor=(at+ms)/1000.;captureRegions.scrubAnchor=(at+ms)/1000.;sidIntroFrames=0;sidPreparingStart=false;const auto target=std::ceil((at+ms)*rate/1000.-1.e-7);if(!seekMixExactBoundaryLocked(target)){sidSeekTarget=std::int64_t(target);sidSeekWake.notify_one();}}
  sidPlaylistRevision.fetch_add(1);return {};
 }catch(const std::exception& e){return "Mix preparation failed: "+juce::String::fromUTF8(e.what());}
}
juce::String BiscotProcessor::renameSidMix(int row,const juce::String& name){
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);auto entry=sidPlaylistTree().getChild(row);if(!sidIsMix(entry))return "Only Mix items can be renamed";if(bool(entry.getProperty("locked",false)))return "SID locked";auto text=name.trim();if(text.isEmpty()||text.length()>200)return "Invalid Mix name";entry.setProperty("title","Mix - "+text,nullptr);sidPlaylistRevision.fetch_add(1);return {};
}
juce::String BiscotProcessor::toggleFragmentLoop(){
 std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession||!sidActive.load())return "Open a SID first";if(sidComparingOriginal())return "Original";
 if(captureRegions.editMode<=0||!captureRegions.current()){const int at=captureRegions.containing(sidCursorSecondsLocked());if(at>=0)captureRegions.selectForNavigation(at);}
 if(!captureRegions.current())return "Set Capture Start and End first";
 if(captureRegions.current()->content==SidSliceContent::ripple)return "Ripple delete. No loop";
 captureRegions.sliceScrubCursor=-1;captureRegions.loop=!captureRegions.loop;if(!captureRegions.loop&&playerTrace){const auto target=std::llround(captureRegions.current()->end*sidHostRate.load());dropPlayerTraceLocked();if(sidStopped||std::abs(sidRendered-target)>1.){sidSeekTarget=target;sidSeekWake.notify_one();}}if(captureRegions.loop){captureRegions.editMode=1;captureRegions.editPinned=true;sidRegionsRecallDirty.store(true);cancelLiveCaptureLocked();const auto* r=captureRegions.current();const double pos=sidSeekTarget>=0?double(sidSeekTarget.load())/sidHostRate.load():sidRendered/sidHostRate.load();if(r->trace||pos<r->start||pos>=r->end)seekCaptureStartLocked();}sidRegionsRecallDirty.store(true);return captureRegions.loop?"Loop On":"Loop Off";
}
juce::String BiscotProcessor::navigateCaptureRegion(int direction,bool nearest){
 if(direction==0)return {};
 if(nearest&&sidEntryLocked())return "SID locked";
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);
 if(!sidMode.load()||!sidActive.load()||songTransportBlocksSid()||sidComparingOriginal())return {};
 if(nearest){
  storeSidRegions();auto tree=sidPlaylistTree();const int current=currentSidEntry();
  const int row=sidAdjacentCaptureRow(current,tree.getNumChildren(),direction,[&](int i){return !bool(tree.getChild(i).getProperty("locked",false))&&tree.getChild(i).getChildWithName("SIDRegions").getNumChildren()>0;});
  if(row>=0){
   const auto error=selectSidEntry(row,true);if(error.isNotEmpty())return error;if(sidEntryLocked())return "SID locked";
   std::lock_guard<std::mutex> audio(sidMutex);if(captureRegions.regions.empty())return {};
   if(captureRegions.selected<0)captureRegions.selected=direction<0?int(captureRegions.regions.size())-1:0;
   captureRegions.selectForNavigation(captureRegions.selected);captureRegions.loop=true;captureRegions.editMode=1;captureRegions.editPinned=true;captureRegions.scrubAnchor=captureRegions.current()->start;sidRegionsRecallDirty.store(true);cancelLiveCaptureLocked();seekCaptureStartLocked(false);
   const auto name=tree.getChild(row).getProperty("title",tree.getChild(row).getProperty("file")).toString();
   const int songs=int(tree.getChild(row).getProperty("songs",1));
   return name+(songs>1?", Subsong "+juce::String(int(sidSong.load()))+" of "+juce::String(songs):juce::String())+", "+juce::String(row+1)+" of "+juce::String(tree.getNumChildren())+", "+captureRegionLabel(captureRegions);
  }return {};
 }
 std::lock_guard<std::mutex> lock(sidMutex);if(!sidSession)return {};
 const bool exact=captureRegions.endCursor>=0&&!sidTransportPlaying()&&sidCommand.load()!=3;
 const double position=exact?captureRegions.endCursor:(sidCommand.load()==3?sidStartMs.load()/1000.:(sidSeekTarget>=0?double(sidSeekTarget.load()):sidRendered)/sidHostRate.load());
 if(!captureRegions.navigate(position,direction,exact))return {}; // silent boundaries
 // Explicit navigation queues a native/captured seek immediately, not a full
 // loop preparation. The worker may prepare the loop speculatively afterwards.
 sidRegionsRecallDirty.store(true);cancelLiveCaptureLocked();seekCaptureStartLocked(false);return "Slice "+juce::String(captureRegions.selected+1);
}
bool BiscotProcessor::captureReady(){
 std::lock_guard<std::mutex> lock(sidMutex);
 if(sidSession&&sidSession->isMix())return std::any_of(captureRegions.regions.begin(),captureRegions.regions.end(),[](const auto& r){return r.content==SidSliceContent::normal;});
 if(captureRegions.pending())return true;
#if defined(BISCOT_PORTABLE_PLAYER)
 // LastSession persists slice markers independently of the C64 project's
 // fragment bank. A previously captured marker may survive an empty bank.
 const auto* region=captureRegions.current();
 return fragmentBank.load()->empty()&&region&&region->content==SidSliceContent::normal;
#else
 return false;
#endif
}
juce::String BiscotProcessor::takeCaptureMessage(bool* captured){{std::lock_guard<std::mutex> lock(sidSliceCopyMutex);if(sidSliceCopyMessage.isNotEmpty()){auto message=sidSliceCopyMessage;sidSliceCopyMessage.clear();if(captured)*captured=false;return message;}}std::lock_guard<std::mutex> lock(fragmentCaptureMessageMutex);auto message=fragmentCaptureMessage;if(captured)*captured=fragmentCaptureSucceeded;fragmentCaptureMessage.clear();fragmentCaptureSucceeded=false;return message;}
juce::String BiscotProcessor::captureFragment(){
 if(sidEntryLocked())return "SID locked";
 if(fragmentCaptureBusy.load())return "SID capture in progress";
 if(fragmentCaptureWorker.joinable())fragmentCaptureWorker.join();
 std::lock_guard<std::recursive_mutex> library(sidLibraryMutex);storeSidRegions();std::vector<std::shared_ptr<SidFragment>> clips;SidFragmentBytes source;SidTraceSet sourceTraces;size_t selectedCapture=0;bool selectedCaptureFound=false;
 struct MixCapture {SidTraceSet source;double start=0.,end=0.;std::vector<SidCaptureMarker> markers;};std::vector<MixCapture> mixCaptures;bool fromMix=false;
 {std::lock_guard<std::mutex> lock(sidMutex);if(!sidMode.load()||!sidActive.load()||!sidSession)return "No new capture regions";
  if(sidSession->hasOpl())return "FM-YAM: SID Fragment capture is not supported yet";
  fromMix=sidSession->isMix();
  if(fromMix){const auto& sequence=sidSession->sourceMix();SidMixSnapshot base{};for(size_t i=0;i<base.size();++i)base[i]=sidWorkingValue(i);std::vector<SidCaptureMarker> markers;for(const auto& r:captureRegions.regions)markers.push_back({r.start,r.end,r.saved,r.lanes,r.content,r.fade});
   for(const auto& region:captureRegions.regions){if(region.content!=SidSliceContent::normal)continue;const auto range=sidMixPartAt(sequence,region.start);const auto& part=sequence[range.index];if(region.end>range.end+1.e-8)return "Mix slice crosses a trace boundary";
    if(&region==captureRegions.current()){selectedCapture=clips.size();selectedCaptureFound=true;}
    auto f=std::make_shared<SidFragment>();f->mix=base;sidApplySlice(captureRegions.regions,region.start,f->mix);for(size_t i=0;i<f->mix.size();++i)if(sidIsFxRouting(i))f->mix[i]=sidPlayerParameters[i].initial;
    f->traceStart=f->startSeconds=region.start;f->endSeconds=region.end;f->loop=captureRegions.loop;f->subsong=1;f->referenceHostBpm=sidCurrentBpm.load();
    const double actual=double(part.traces.front()->cycles)/part.traces.front()->initial.clock;MixCapture task;task.source=part.traces;task.start=std::max(0.,region.start-range.start);task.end=std::min(actual,region.end-range.start);if(std::abs(region.end-range.end)<1.e-8)task.end=actual;
    if(task.start==0.&&std::abs(task.end-actual)<1.e-9){f->trace=part.traces.front();f->extraTraces.assign(part.traces.begin()+1,part.traces.end());}
    else sidMixAppendMarkers(task.markers,markers,range.start,range.end,0.,nullptr,false);
    mixCaptures.push_back(std::move(task));clips.push_back(std::move(f));
   }
  }else{

  bool recoverSaved=false;
#if defined(BISCOT_PORTABLE_PLAYER)
  recoverSaved=!captureRegions.pending()&&fragmentBank.load()->empty();
#endif
  for(const auto& region:captureRegions.regions)if((!region.saved||(recoverSaved&&(&region==captureRegions.current())))&&region.content==SidSliceContent::normal){if(&region==captureRegions.current()){selectedCapture=clips.size();selectedCaptureFound=true;}auto f=std::make_shared<SidFragment>();f->trace=region.trace;if(!f->trace&&region.previewGeneration==sidCheckpointGeneration&&region.previewRate==sidHostRate.load()&&region.previewTraces.size()==sidSession->chipCount()){f->trace=region.previewTraces.front();f->extraTraces.assign(region.previewTraces.begin()+1,region.previewTraces.end());}f->traceStart=region.start;f->startSeconds=region.start;f->endSeconds=region.end;f->loop=captureRegions.loop;f->subsong=sidSong.load();f->referenceHostBpm=sidCurrentBpm.load();for(size_t i=0;i<f->mix.size();++i)f->mix[i]=sidValue(i);clips.push_back(std::move(f));}
  source=sidSession->sourceBytes();sourceTraces=sidSession->sourceTraces();}}
 if(clips.empty())return "No new capture regions";
 if(!selectedCaptureFound)selectedCapture=clips.size()-1;
 if(fragmentBank.load()->size()+clips.size()>65535)return "Fragment library count limit reached";
 const auto path=state.state.getProperty("nativeSidPath").toString();const auto name=juce::File::isAbsolutePath(path)?juce::File(path).getFileNameWithoutExtension():juce::String("SID");
 const int captureRow=currentSidEntry();const auto captureEntry=sidPlaylistTree().getChild(captureRow);const auto mixName=captureEntry.getProperty("title").toString();storeSidRegions();
 const auto rate=sidHostRate.load();const auto epoch=fragmentCaptureEpoch.load();fragmentCaptureBusy.store(true);
 try{fragmentCaptureWorker=std::thread([this,clips=std::move(clips),source=std::move(source),sourceTraces=std::move(sourceTraces),name,rate,epoch,selectedCapture,captureEntry,fromMix,mixName,mixCaptures=std::move(mixCaptures)]() mutable {
  juce::String message;bool success=false;
  auto cancelled=[this,epoch]{return fragmentCaptureExit.load()||fragmentCaptureEpoch.load()!=epoch;};
  try{
   std::vector<std::pair<double,double>> ranges;for(const auto& f:clips)ranges.emplace_back(f->startSeconds,f->endSeconds);
   if(fromMix)for(size_t i=0;i<clips.size();++i){auto& f=clips[i];const auto& task=mixCaptures[i];if(cancelled())throw std::runtime_error("Capture cancelled");if(!f->trace){auto set=captureSidPlaylistClip(task.source,rate,1,f->mix,f->referenceHostBpm,task.start,task.end,task.markers,cancelled);f->trace=set.front();f->extraTraces.assign(set.begin()+1,set.end());}f->endSeconds=f->startSeconds+double(f->trace->cycles)/f->trace->initial.clock;}
   std::vector<std::pair<double,double>> missing;for(const auto& f:clips)if(!f->trace)missing.emplace_back(f->startSeconds,f->endSeconds);
   const auto generated=sourceTraces.empty()?captureMultiSidTraces(source,rate,clips.front()->subsong,clips.front()->mix,clips.front()->referenceHostBpm,missing,cancelled):captureMultiSidTraces(sourceTraces,rate,1,clips.front()->mix,clips.front()->referenceHostBpm,missing,cancelled);
   std::vector<SidTracePtr> traces;size_t n=0;for(auto& f:clips){if(f->trace)traces.push_back(f->trace);else{const auto& set=generated.at(n++);traces.push_back(set.front());f->extraTraces.assign(set.begin()+1,set.end());}}
   if(cancelled())throw std::runtime_error("Capture cancelled");
   int first=0;
   {std::lock_guard<std::mutex> lock(fragmentBankMutex);if(cancelled())throw std::runtime_error("Capture cancelled");auto b=std::make_shared<FragmentBank>(*fragmentBank.load());
    if(b->size()+clips.size()>65535)throw std::runtime_error("Fragment library count limit reached");
    size_t traceBytes=0;for(const auto& item:*b)if(item->trace)for(const auto& t:item->traces())traceBytes+=700+t->events.size()*10;
    for(size_t i=0;i<traces.size();++i){traceBytes+=700+traces[i]->events.size()*10;for(const auto& t:clips[i]->extraTraces)traceBytes+=700+t->events.size()*10;if(traceBytes>SidTrace::maxBytes)throw std::runtime_error("Fragment capture memory limit reached");}
    first=int(b->size());for(size_t i=0;i<clips.size();++i){auto& f=clips[i];f->trace=traces[i];f->traceStart=f->startSeconds;f->name=(fromMix?mixName+" - Slice "+juce::String(int(i+1)):name+" #"+juce::String(int(f->subsong))).toStdString();b->push_back(f);}fragmentSelected.store(first+int(selectedCapture));fragmentBank.store(b);fragmentRevision.fetch_add(1);}
   {std::lock_guard<std::mutex> lock(fragmentCaptureMessageMutex);if(!cancelled()){completedRegionEntry=captureEntry;completedRegionRanges=ranges;completedRegionTraces=traces;for(size_t i=0;i<clips.size();++i)if(!clips[i]->extraTraces.empty())completedRegionTraces[i].reset();completedRegionEpoch=epoch;}}

   message=juce::String(int(clips.size()))+" fragments captured. "+fragmentLabel(first+int(selectedCapture));success=true;
  }catch(const std::exception& e){message="SID capture: "+juce::String(e.what());}catch(...){message="SID capture failed";}
  {std::lock_guard<std::mutex> lock(fragmentCaptureMessageMutex);fragmentCaptureMessage=message;fragmentCaptureSucceeded=success;}fragmentCaptureBusy.store(false);
 });}catch(...){fragmentCaptureBusy.store(false);return "Cannot start SID capture";}
 return "Capturing SID fragments";
}
juce::ValueTree BiscotProcessor::serializeFragments()const{
 juce::ValueTree tree("SIDFragments");tree.setProperty("channel",fragmentChannel.load(),nullptr);tree.setProperty("selected",fragmentSelected.load(),nullptr);auto bank=fragmentBank.load();
 std::unordered_map<const SidFragmentBytes*,int> sourceIds;
 for(const auto& item:*bank){const auto& f=*item;if(!f.trace&&!f.sid)continue;
  juce::ValueTree n("Fragment");n.setProperty("name",juce::String(f.name),nullptr);
  if(f.trace){const auto bytes=encodeSidTrace(*f.trace);n.setProperty("trace",juce::Base64::toBase64(bytes.data(),bytes.size()),nullptr);n.setProperty("traceStart",f.traceStart,nullptr);for(size_t c=0;c<f.extraTraces.size();++c){const auto extra=encodeSidTrace(*f.extraTraces[c]);n.setProperty(juce::Identifier(juce::String("traceSID")+juce::String(int(c+2))),juce::Base64::toBase64(extra.data(),extra.size()),nullptr);}}
  else{auto [id,inserted]=sourceIds.emplace(f.sid.get(),int(sourceIds.size()));
   if(inserted){juce::ValueTree src("SIDSource");src.setProperty("id",id->second,nullptr);src.setProperty("sid",juce::Base64::toBase64(f.sid->data(),f.sid->size()),nullptr);tree.addChild(src,-1,nullptr);}n.setProperty("source",id->second,nullptr);}
  n.setProperty("bpmDetection",f.bpmDetection,nullptr);n.setProperty("fragmentBeats",f.beats,nullptr);n.setProperty("playbackOrder",int(f.playbackOrder),nullptr);n.setProperty("division",f.division,nullptr);n.setProperty("song",int(f.subsong),nullptr);n.setProperty("start",f.startSeconds,nullptr);n.setProperty("end",f.endSeconds,nullptr);n.setProperty("bpm",f.referenceHostBpm,nullptr);n.setProperty("mapped",f.mapped,nullptr);n.setProperty("root",int(f.originalKey),nullptr);n.setProperty("low",int(f.lowKey),nullptr);n.setProperty("high",int(f.highKey),nullptr);n.setProperty("loop",f.loop,nullptr);n.setProperty("loopStart",f.loopStart,nullptr);n.setProperty("loopEnd",f.loopEnd,nullptr);n.setProperty("attack",f.attack,nullptr);n.setProperty("hold",f.hold,nullptr);n.setProperty("decay",f.decay,nullptr);n.setProperty("sustain",f.sustain,nullptr);n.setProperty("release",f.release,nullptr);n.setProperty("transpose",f.transpose,nullptr);n.setProperty("fine",f.fine,nullptr);n.setProperty("pan",f.pan,nullptr);n.setProperty("velocity",f.velocitySensitivity,nullptr);n.setProperty("oneShot",f.oneShot,nullptr);for(size_t j=0;j<f.arp.values.size();++j)if(f.arp.values[j]!=fragmentArpDefs[j].initial)n.setProperty(juce::Identifier(juce::String("fragmentArp")+juce::String(int(j))),f.arp.values[j],nullptr);for(size_t j=0;j<f.keyFixed.size();++j)if(f.keyFixed[j])n.setProperty(juce::Identifier(juce::String("keyFixed")+juce::String(int(j))),true,nullptr);for(size_t j=0;j<f.fixedNote.size();++j){if(f.keyAbsolute[j])n.setProperty(juce::Identifier(juce::String("keyAbsolute")+juce::String(int(j))),true,nullptr);if(f.fixedNote[j]!=60.f)n.setProperty(juce::Identifier(juce::String("fixedNote")+juce::String(int(j))),f.fixedNote[j],nullptr);}for(size_t j=0;j<f.noiseFixed.size();++j)if(f.noiseFixed[j])n.setProperty(juce::Identifier(juce::String("noiseFixed")+juce::String(int(j))),true,nullptr);for(unsigned c=0;c<f.chipCount();++c)for(size_t j=0;j<f.modulation[c].values.size();++j){const auto& d=fragmentLfoDefs[c*fragmentLfoChipStride+j];const float v=f.modulation[c].values[j];if(v!=d.initial)n.setProperty(juce::Identifier(juce::String("fragmentLfo")+juce::String(d.index)),v,nullptr);}for(unsigned c=0;c<f.chipCount();++c)for(unsigned j=0;j<fragmentCrossStride;++j){const auto& d=fragmentCrossDefs[size_t(fragmentCrossId(j,c)-fragmentCrossBase)];const float v=f.modulation[c].cross[j];if(v!=d.initial)n.setProperty(juce::Identifier(juce::String("fragmentCross")+juce::String(d.index)),v,nullptr);}for(unsigned c=0;c<f.chipCount();++c)for(unsigned j=0;j<fragmentEnvStride;++j){const auto& d=fragmentEnvDefs[size_t(fragmentEnvId(j,c)-fragmentEnvBase)];const float v=fragmentEnvField(f.envelopes[c],j);if(v!=d.initial)n.setProperty(juce::Identifier(juce::String("fragmentEnv")+juce::String(d.index)),v,nullptr);}for(size_t j=0;j<f.mix.size();++j)n.setProperty(juce::Identifier(sidPlayerParameters[j].id),f.mix[j],nullptr);
  if(!f.subslices->regions.empty()||f.subslices->draft>=0.){juce::ValueTree subs("FragmentSubslices");subs.setProperty("selected",f.subslices->selected,nullptr);subs.setProperty("draft",f.subslices->draft,nullptr);for(const auto& r:f.subslices->regions){juce::ValueTree sub("Subslice");sub.setProperty("start",r.start,nullptr);sub.setProperty("end",r.end,nullptr);sub.setProperty("loopStart",r.loopStart,nullptr);sub.setProperty("loopEnd",r.loopEnd,nullptr);for(const auto& lane:r.lanes){juce::ValueTree l("Lane");l.setProperty("id",lane.id,nullptr);l.setProperty("start",lane.start,nullptr);l.setProperty("end",lane.end,nullptr);l.setProperty("curve",lane.curve,nullptr);l.setProperty("curveFrom",lane.curveFrom,nullptr);l.setProperty("curveTo",lane.curveTo,nullptr);sub.addChild(l,-1,nullptr);}subs.addChild(sub,-1,nullptr);}n.addChild(subs,-1,nullptr);}tree.addChild(n,-1,nullptr);}
 return tree;
}
void BiscotProcessor::restoreFragments(juce::ValueTree tree){
 auto b=std::make_shared<FragmentBank>();SidFragmentSourcePool pool;std::unordered_map<int,SidFragmentSource> sources;size_t traceBytes=0;
 auto decode=[&](const juce::String& encoded)->SidFragmentSource{
  if(encoded.length()>1400000)return {};juce::MemoryOutputStream data;
  if(!juce::Base64::convertFromBase64(data,encoded)||data.getDataSize()<4||data.getDataSize()>1024*1024)return {};
  const auto* p=static_cast<const uint8_t*>(data.getData());if(std::memcmp(p,"PSID",4)&&std::memcmp(p,"RSID",4))return {};
  return pool.intern(std::make_shared<const SidFragmentBytes>(p,p+data.getDataSize()));
 };
 // New presets store each SID once; old presets still carry SID bytes per fragment.
 if(tree.isValid())for(int i=0;i<tree.getNumChildren()&&sources.size()<65535;++i){auto n=tree.getChild(i);if(!n.hasType("SIDSource"))continue;const int id=int(n.getProperty("id",-1));if(id<0||id>=65535||sources.count(id))continue;if(auto data=decode(n.getProperty("sid").toString()))sources.emplace(id,std::move(data));}
 if(tree.isValid())for(int i=0;i<tree.getNumChildren()&&b->size()<65535;++i){auto n=tree.getChild(i);if(!n.hasType("Fragment"))continue;auto f=std::make_shared<SidFragment>();
  if(n.hasProperty("trace")){const auto encoded=n.getProperty("trace").toString();if(size_t(encoded.length())>(SidTrace::maxBytes+1024)*4/3+8)continue;juce::MemoryOutputStream data;if(!juce::Base64::convertFromBase64(data,encoded))continue;
   if(data.getDataSize()>SidTrace::maxBytes-traceBytes)continue;f->trace=decodeSidTrace(static_cast<const std::uint8_t*>(data.getData()),data.getDataSize());if(!f->trace)continue;f->traceStart=double(n.getProperty("traceStart",0.));if(!std::isfinite(f->traceStart)||f->traceStart<0||f->traceEnd()>3600.001)continue;size_t total=data.getDataSize();bool valid=true;
   for(int c=2;c<=int(sidMaxChips);++c){const auto key=juce::Identifier(juce::String("traceSID")+juce::String(c));if(!n.hasProperty(key)){for(int later=c+1;later<=int(sidMaxChips);++later)if(n.hasProperty(juce::Identifier(juce::String("traceSID")+juce::String(later))))valid=false;break;}const auto extra=n.getProperty(key).toString();if(size_t(extra.length())>(SidTrace::maxBytes+1024)*4/3+8){valid=false;break;}juce::MemoryOutputStream bin;if(!juce::Base64::convertFromBase64(bin,extra)||bin.getDataSize()>SidTrace::maxBytes-traceBytes-total){valid=false;break;}auto t=decodeSidTrace(static_cast<const std::uint8_t*>(bin.getData()),bin.getDataSize());if(!t||t->cycles!=f->trace->cycles||t->initial.clock!=f->trace->initial.clock){valid=false;break;}total+=bin.getDataSize();f->extraTraces.push_back(std::move(t));}if(!valid)continue;traceBytes+=total;}
  else{if(n.hasProperty("source")){auto it=sources.find(int(n.getProperty("source")));if(it==sources.end())continue;f->sid=it->second;}else f->sid=decode(n.getProperty("sid").toString());if(!f->sid)continue;}
 f->startSeconds=double(n.getProperty("start",0.));f->endSeconds=double(n.getProperty("end",1.));f->referenceHostBpm=double(n.getProperty("bpm",120.));if(!std::isfinite(f->startSeconds)||!std::isfinite(f->endSeconds)||f->startSeconds<0||f->endSeconds<=f->startSeconds||f->endSeconds>3600||!std::isfinite(f->referenceHostBpm)||f->referenceHostBpm<=0)continue;
 if(f->trace&&(f->startSeconds<f->traceStart||f->endSeconds>f->traceEnd()+.000002))continue;
 f->bpmDetection=std::clamp(int(n.getProperty("bpmDetection",0)),0,2);f->beats=double(n.getProperty("fragmentBeats",4.));if(!std::isfinite(f->beats))f->beats=4.;f->beats=std::clamp(f->beats,.125,1024.);
 f->name=n.getProperty("name").toString().toStdString();f->subsong=unsigned(std::clamp(int(n.getProperty("song",1)),1,256));f->loop=bool(n.getProperty("loop",true));f->loopStart=double(n.getProperty("loopStart",-1.));f->loopEnd=double(n.getProperty("loopEnd",-1.));if(!std::isfinite(f->loopStart))f->loopStart=-1.;if(!std::isfinite(f->loopEnd))f->loopEnd=-1.;auto bounded=[&](const char* key,float def,float max){const float x=float(n.getProperty(key,def));return std::isfinite(x)?std::clamp(x,0.f,max):def;};f->attack=bounded("attack",0,5);f->hold=bounded("hold",0,5);f->decay=bounded("decay",0,5);f->sustain=bounded("sustain",100,100);f->release=bounded("release",.1f,5);auto bipolar=[&](const char* key,float max){const float x=float(n.getProperty(key,0));return std::isfinite(x)?std::clamp(x,-max,max):0.f;};f->transpose=bipolar("transpose",48);f->fine=bipolar("fine",100);f->pan=bipolar("pan",100);f->velocitySensitivity=bounded("velocity",0,100);f->oneShot=bool(n.getProperty("oneShot",false));
 for(size_t j=0;j<f->arp.values.size();++j){const auto& d=fragmentArpDefs[j];const float v=float(n.getProperty(juce::Identifier(juce::String("fragmentArp")+juce::String(int(j))),d.initial));f->arp.values[j]=std::isfinite(v)?std::clamp(v,d.low,d.high):d.initial;}
 for(size_t j=0;j<f->keyFixed.size();++j)f->keyFixed[j]=bool(n.getProperty(juce::Identifier(juce::String("keyFixed")+juce::String(int(j))),false));
 for(size_t j=0;j<f->fixedNote.size();++j){f->keyAbsolute[j]=bool(n.getProperty(juce::Identifier(juce::String("keyAbsolute")+juce::String(int(j))),false));if(f->keyAbsolute[j])f->keyFixed[j]=true;const float v=float(n.getProperty(juce::Identifier(juce::String("fixedNote")+juce::String(int(j))),60.f));f->fixedNote[j]=std::isfinite(v)?std::round(std::clamp(v,0.f,127.f)):60.f;}
 for(size_t j=0;j<f->noiseFixed.size();++j)f->noiseFixed[j]=bool(n.getProperty(juce::Identifier(juce::String("noiseFixed")+juce::String(int(j))),false));
 for(unsigned c=0;c<f->chipCount();++c)for(size_t j=0;j<f->modulation[c].values.size();++j){const auto& d=fragmentLfoDefs[c*fragmentLfoChipStride+j];const float v=float(n.getProperty(juce::Identifier(juce::String("fragmentLfo")+juce::String(d.index)),d.initial));f->modulation[c].values[j]=std::isfinite(v)?std::clamp(v,d.low,d.high):d.initial;}
 for(unsigned c=0;c<f->chipCount();++c)for(unsigned j=0;j<fragmentCrossStride;++j){const auto& d=fragmentCrossDefs[size_t(fragmentCrossId(j,c)-fragmentCrossBase)];const float v=float(n.getProperty(juce::Identifier(juce::String("fragmentCross")+juce::String(d.index)),d.initial));f->modulation[c].cross[j]=std::isfinite(v)?std::clamp(v,d.low,d.high):d.initial;}
 for(unsigned c=0;c<f->chipCount();++c)for(unsigned j=0;j<fragmentEnvStride;++j){const auto& d=fragmentEnvDefs[size_t(fragmentEnvId(j,c)-fragmentEnvBase)];const float v=float(n.getProperty(juce::Identifier(juce::String("fragmentEnv")+juce::String(d.index)),d.initial));fragmentEnvField(f->envelopes[c],j)=std::isfinite(v)?std::clamp(v,d.low,d.high):d.initial;}
 f->originalKey=unsigned(std::clamp(int(n.getProperty("root",60)),0,127));if(bool(n.getProperty("mapped",false)))f->setMapping(unsigned(int(n.getProperty("root",60))),unsigned(int(n.getProperty("low",60))),unsigned(int(n.getProperty("high",60))));for(size_t j=0;j<f->mix.size();++j){const auto& d=sidPlayerParameters[j];const float v=float(n.getProperty(juce::Identifier(d.id),(sidIsNoisePitch(j)&&j!=sidNoisePitchIndex?float(n.getProperty("sidNoisePitch",0.f)):sidStoredFilterDefault(j,true))));f->mix[j]=std::isfinite(v)?std::clamp(v,fragmentMixMinimum(j),d.max):d.initial;}
 if(f->trace){f->playbackOrder=FragmentOrder(std::clamp(int(n.getProperty("playbackOrder",0)),0,4));f->division=std::clamp(int(n.getProperty("division",0)),0,256);auto subs=n.getChildWithName("FragmentSubslices");if(subs.isValid()){
  auto markers=std::make_shared<SidFragmentSubslices>();size_t laneCount=0;
  for(int j=0;j<subs.getNumChildren()&&markers->regions.size()<SidFragmentSubslices::capacity;++j){auto sub=subs.getChild(j);if(!sub.hasType("Subslice"))continue;
   const double a=double(sub.getProperty("start",-1.)),e=double(sub.getProperty("end",-1.));if(!markers->valid(a,e,f->traceStart,f->traceEnd())||(!markers->regions.empty()&&a<markers->regions.back().end-1.e-9))continue;
   SidFragmentSubslice r{a,e};r.loopStart=double(sub.getProperty("loopStart",-1.));r.loopEnd=double(sub.getProperty("loopEnd",-1.));if(!std::isfinite(r.loopStart))r.loopStart=-1.;if(!std::isfinite(r.loopEnd))r.loopEnd=-1.;for(int k=0;k<sub.getNumChildren()&&laneCount<200000;++k){auto l=sub.getChild(k);if(!l.hasType("Lane"))continue;
    SidFragmentSubsliceLane lane{int(l.getProperty("id",-1)),float(l.getProperty("start",0.f)),float(l.getProperty("end",0.f)),int(l.getProperty("curve",0))};FragmentLaneSpec spec;
    if(!fragmentLaneSpec(lane.id,spec)||!std::isfinite(lane.start)||!std::isfinite(lane.end))continue;lane.start=fragmentLaneClamp(lane.start,spec);lane.end=fragmentLaneClamp(lane.end,spec);lane.curve=spec.discrete?0:std::clamp(lane.curve,0,sidSliceCurveCount-1);lane.curveFrom=double(l.getProperty("curveFrom",0.));lane.curveTo=double(l.getProperty("curveTo",1.));if(!std::isfinite(lane.curveFrom)||!std::isfinite(lane.curveTo)||lane.curveFrom<0.||lane.curveTo>1.||lane.curveFrom>=lane.curveTo){lane.curveFrom=0.;lane.curveTo=1.;}fragmentPutLane(r,lane);++laneCount;
   }markers->regions.push_back(std::move(r));
  }
  markers->selected=std::clamp(int(subs.getProperty("selected",-1)),-1,int(markers->regions.size())-1);const double draft=double(subs.getProperty("draft",-1.));if(draft>=f->traceStart&&draft<f->traceEnd())markers->begin(draft,f->traceStart,f->traceEnd());f->subslices=markers;
 }}b->push_back(f);}
 std::lock_guard<std::mutex> lock(fragmentBankMutex);fragmentCaptureEpoch.fetch_add(1);stopFragment();fragmentCursorSlot.store(-1);fragmentClipboard.reset();fragmentSubsliceClipboard.reset();fragmentBank.store(b);fragmentChannel.store(tree.isValid()?std::clamp(int(tree.getProperty("channel",5)),1,16):5);fragmentSelected.store(tree.isValid()?std::clamp(int(tree.getProperty("selected",0)),0,std::max(0,int(b->size())-1)):0);fragmentRevision.fetch_add(1);
}
void BiscotProcessor::requestFragment(int slot,int note,bool wake)noexcept{
 const uint64_t payload=slot<0?0:((uint64_t(slot+1)<<8)|uint64_t(note+1));fragmentStatus.store(slot<0?0:1);auto old=fragmentRequest.load();while(!fragmentRequest.compare_exchange_weak(old,((old&0xffffffff00000000ULL)+0x100000000ULL)|payload)){};if(wake)fragmentRequest.notify_one();
}
void BiscotProcessor::stopFragment()noexcept{fragmentHeld.store(false);fragmentPlayingNote.store(-1);requestFragment(-1,-1);}
void BiscotProcessor::previewFragment(int slot,int action){
 if(slot<0||slot>=fragmentCount())return;
 const bool playing=fragmentStatus.load()>0&&fragmentPlayingNote.load()==-1&&int((fragmentRequest.load()&0xffffffffULL)>>8)-1==slot;
 const auto bounds=fragmentBounds(slot,false);
 if(fragmentCursorSlot.load()!=slot){fragmentCursorSlot.store(slot);fragmentResumeAnchor.store(bounds[0]);fragmentCursorPosition.store(bounds[0]);fragmentPreviewRangeStart.store(-1.);fragmentPreviewRangeEnd.store(-1.);fragmentPreviewLoopStart.store(-1.);fragmentPreviewLoopEnd.store(-1.);}
 const double lo=fragmentPreviewRangeStart.load()>=0.?fragmentPreviewRangeStart.load():bounds[0],hi=fragmentPreviewRangeEnd.load()>=0.?fragmentPreviewRangeEnd.load():bounds[1];
 if(playing&&action!=2){
  // Pause captures the audible cursor; Stop preserves the last explicit anchor.
  if(action==1)fragmentResumeAnchor.store(std::clamp(fragmentCursor(slot),lo,hi));
  stopFragment();return;
 }
 double pos=action==2?lo:std::clamp(fragmentResumeAnchor.load(),lo,hi);if(pos>=hi-1.e-9)pos=lo;
 fragmentResumeAnchor.store(pos);fragmentPreviewAt.store(pos);fragmentCursorPosition.store(pos);fragmentPlayingNote.store(-1);fragmentHeld.store(true);fragmentOneShot.store(false);fragmentVelocity.store(1);requestFragment(slot,-1);
}
void BiscotProcessor::fragmentWorkerLoop(){
 uint64_t seen=0;while(!fragmentExit.load()){
  const auto req=fragmentRequest.load();if(req==seen){fragmentRequest.wait(seen);continue;}seen=req;
  const int slot=int((req&0xffffffffULL)>>8)-1,note=int(req&255)-1;
  if(slot<0){std::lock_guard<std::mutex> lock(fragmentEngineMutex);if(fragmentRequest.load()==req){fragmentEngine.reset();fragmentPlaying.reset();}continue;}
  {std::lock_guard<std::mutex> lock(fragmentEngineMutex);if(fragmentEngineRequest==req&&fragmentStatus.load()==2)continue;}
  auto b=fragmentBank.load();if(slot>=int(b->size())){if(fragmentRequest.load()==req)fragmentStatus.store(-1);continue;}auto f=(*b)[size_t(slot)];
  try{
   const auto cancelled=[this,req]{return fragmentExit.load()||fragmentRequest.load()!=req;};
   const bool preview=note<0&&fragmentCursorSlot.load()==slot;
   const double start=preview?fragmentPreviewRangeStart.load():-1.,end=preview?fragmentPreviewRangeEnd.load():-1.;
   const bool local=start>=0.&&end>start&&f->trace&&start>=f->traceStart-1.e-9&&end<=f->traceEnd()+1.e-9;
   std::unique_ptr<PreparedSidFragment> next;
   if(local){auto window=*f;window.playbackOrder=FragmentOrder::forward;window.startSeconds=start;window.endSeconds=end;window.loopStart=fragmentPreviewLoopStart.load();window.loopEnd=fragmentPreviewLoopEnd.load();next=std::make_unique<PreparedSidFragment>(window,sidHostRate.load(),note,cancelled);}
   else next=std::make_unique<PreparedSidFragment>(*f,sidHostRate.load(),note,cancelled,std::uint32_t((req^(req>>32))*0x9e3779b9u));
   if(preview){const double lo=local?start:f->startSeconds,hi=local?end:f->endSeconds;const double at=std::clamp(fragmentPreviewAt.load(),lo,hi);if(at>lo+1.e-6&&!next->advanceTo(at,cancelled)&&!cancelled())throw std::runtime_error("Fragment seek failed");}
   std::lock_guard<std::mutex> lock(fragmentEngineMutex);if(fragmentRequest.load()!=req||(fragmentEngineRequest==req&&fragmentStatus.load()==2))continue;fragmentEngineRangeStart=local?start:-1.;fragmentEngineRangeEnd=local?end:-1.;if(preview)fragmentCursorPosition.store(next->positionSeconds());fragmentEngine=std::move(next);fragmentPlaying=f;fragmentEngineRequest=req;fragmentEnv={};fragmentEnv.noteOn(true);fragmentReleased=false;fragmentStatus.store(2);
  }catch(...){if(fragmentRequest.load()==req&&fragmentStatus.load()!=2)fragmentStatus.store(-1);}
 }
}
// A separate monophonic performance voice; the Alt+S mapped instrument
// continues to use its original channel and worker. Only register captures
// can be prepared for allocation-free retrigger and loop in the callback.
void BiscotProcessor::fragmentSynthWorkerLoop(){
 std::shared_ptr<const FragmentBank> seenBank;int seenSlot=-2;double seenRate=0.;
 uint32_t seed=0x9e3779b9u;
 while(!fragmentExit.load()){
  const auto bank=fragmentBank.load();const int slot=fragmentSelected.load();const double rate=sidHostRate.load();
  if(bank==seenBank&&slot==seenSlot&&rate==seenRate){std::this_thread::sleep_for(std::chrono::milliseconds(15));continue;}
  seenBank=bank;seenSlot=slot;seenRate=rate;
  const auto changed=[&]{return fragmentExit.load()||sidHostRate.load()!=rate||fragmentBank.load()!=bank||fragmentSelected.load()!=slot;};
  auto selectedSource=slot>=0&&slot<int(bank->size())?(*bank)[size_t(slot)]:std::shared_ptr<const SidFragment>{};
  bool synthReady=false;
  {std::lock_guard<std::mutex> lock(fragmentSynthMutex);synthReady=selectedSource&&fragmentSynthPreparedSource&&fragmentSynthEngine&&fragmentSynthPreparedRate==rate&&fragmentPreparationEqual(*fragmentSynthPreparedSource,*selectedSource);if(synthReady)fragmentSynthPreparedSource=selectedSource;}
  if(!synthReady){
   std::unique_ptr<PreparedSidFragment> next;
   if(selectedSource&&selectedSource->trace)try{next=std::make_unique<PreparedSidFragment>(*selectedSource,rate,int(selectedSource->originalKey),changed,++seed);}catch(...){}
   if(changed())continue;
   std::lock_guard<std::mutex> lock(fragmentSynthMutex);fragmentSynthEngine=std::move(next);fragmentSynthPreparedSource=selectedSource;fragmentSynthPreparedRate=rate;
  }
  // Reuse mapped ordered voices on each note. Bound cache memory, including
  // the delay/renderer overhead; the ordinary request worker remains fallback.
  const auto eligible=[](const SidFragment& f){return f.mapped&&f.trace&&f.playbackOrder!=FragmentOrder::forward&&!f.subslices->regions.empty();};
  const auto bytes=[rate](const SidFragment& f){return size_t(16*rate*sizeof(float))+size_t(512*1024)+f.subslices->regions.size()*f.chipCount()*sizeof(SidRegisterSynth::Snapshot);};
  constexpr size_t budget=64*1024*1024;size_t used=0;
  {std::lock_guard<std::mutex> lock(fragmentEngineMutex);
   mappedFragmentReady.erase(std::remove_if(mappedFragmentReady.begin(),mappedFragmentReady.end(),[&](const auto& e){return e.slot<0||e.slot>=int(bank->size())||e.rate!=rate||!eligible(*(*bank)[size_t(e.slot)])||!fragmentPreparationEqual(*e.source,*(*bank)[size_t(e.slot)]);}),mappedFragmentReady.end());
   for(const auto& e:mappedFragmentReady)used+=bytes(*e.source);
  }
  for(size_t i=0;i<bank->size()&&!changed();++i){const auto& source=(*bank)[i];if(!eligible(*source)||bytes(*source)>budget-std::min(budget,used))continue;
   {std::lock_guard<std::mutex> lock(fragmentEngineMutex);if(std::any_of(mappedFragmentReady.begin(),mappedFragmentReady.end(),[&](const auto& e){return e.slot==int(i);}))continue;}
   std::shared_ptr<PreparedSidFragment> next;try{next=std::make_shared<PreparedSidFragment>(*source,rate,int(source->originalKey),changed,++seed);}catch(...){}
   if(changed())break;if(!next)continue;
   {std::lock_guard<std::mutex> lock(fragmentEngineMutex);mappedFragmentReady.push_back({int(i),rate,source,std::move(next)});}used+=bytes(*source);
  }
 }
}
bool BiscotProcessor::startPreparedMappedFragment(int slot,int note,const std::shared_ptr<const SidFragment>& source) noexcept{
 if(source->playbackOrder==FragmentOrder::forward)return false;
 std::unique_lock<std::mutex> lock(fragmentEngineMutex,std::try_to_lock);if(!lock.owns_lock())return false;
 const auto it=std::find_if(mappedFragmentReady.begin(),mappedFragmentReady.end(),[&](const auto& e){return e.slot==slot&&e.rate==sidHostRate.load()&&fragmentPreparationEqual(*e.source,*source);});
 if(it==mappedFragmentReady.end())return false;
 auto& prepared=*it->engine;prepared.setMidiPitch(note);prepared.setModulationTempo(tempoBpm);if(!prepared.rewindCaptured(*source))return false;prepared.triggerModulation(*source);
 requestFragment(slot,note,false);fragmentEngine=it->engine;fragmentPlaying=source;fragmentEngineRequest=fragmentRequest.load();fragmentEngineRangeStart=fragmentEngineRangeEnd=-1.;fragmentEnv={};fragmentEnv.noteOn(true);fragmentReleased=false;fragmentStatus.store(2);return true;
}
void BiscotProcessor::resetFragmentSynth() noexcept{
 if(!fragmentSynthAudioSource)return;
 fragmentSynthSlot=-1;fragmentSynthAudioSource.reset();
 fragmentSynthKeys.clear();fragmentSynthArp.reset();fragmentSynthNote=-1;fragmentSynthPedal=false;fragmentSynthStart=fragmentSynthRunning=false;fragmentSynthEnv={};fragmentSynthBend=0.f;fragmentSynthGlideLeft=0.;
}
// Only a single matching Off/On at offset zero, with the original velocity,
// can be an inferred host re-chase. All other notes and panic remain musical.
static bool fragmentTempoChasedNote(const juce::MidiBuffer& midi,int channel,int note,float velocity) noexcept{
 if(note<0)return false;
 SidFragmentTempoBoundary boundary;
 for(const auto meta:midi){if(meta.samplePosition!=0)break;const auto m=meta.getMessage();if(m.getChannel()!=channel)continue;
  if(m.isNoteOff())boundary.noteOff(m.getNoteNumber()==note);
  else if(m.isNoteOn())boundary.noteOn(m.getNoteNumber()==note&&m.getFloatVelocity()==velocity);
  else if(m.isAllNotesOff()||m.isAllSoundOff()||(m.isController()&&m.getControllerNumber()==64))boundary.invalidate();
 }
 return boundary.continuation();
}
void BiscotProcessor::renderFragmentSynth(juce::AudioBuffer<float>& buffer,const juce::MidiBuffer& midi){
 const auto bank=fragmentBank.load();const int slot=fragmentSelected.load();
 if(slot<0||slot>=int(bank->size())||!(*bank)[size_t(slot)]->trace){resetFragmentSynth();return;}
 const auto source=(*bank)[size_t(slot)];const auto& f=*source;
 if(!fragmentSynthAudioSource||fragmentSynthSlot!=slot||!fragmentOrderLayoutEqual(*fragmentSynthAudioSource,f)||fragmentSynthAudioSource->trace!=f.trace||fragmentSynthAudioSource->extraTraces!=f.extraTraces||fragmentSynthAudioSource->startSeconds!=f.startSeconds||fragmentSynthAudioSource->loopStart!=f.loopStart||fragmentSynthAudioSource->loopEnd!=f.loopEnd||((f.playbackOrder!=FragmentOrder::forward||f.loopStart>=0.||f.loopEnd>=0.)&&fragmentSynthAudioSource->endSeconds!=f.endSeconds)){
  resetFragmentSynth();
 }
 fragmentSynthAudioSource=source;fragmentSynthSlot=slot;
 std::unique_lock<std::mutex> lock(fragmentSynthMutex,std::try_to_lock);
 auto* engine=lock.owns_lock()&&fragmentSynthPreparedSource&&fragmentSynthPreparedRate==sidHostRate.load()&&fragmentPreparationEqual(*fragmentSynthPreparedSource,f)?fragmentSynthEngine.get():nullptr;
 const bool pedalEnabled=param(227)>.5f,legato=param(10)>.5f,arpOn=f.arp.values[0]>0.f;
 const auto release=[&]{fragmentSynthNote=-1;fragmentSynthStart=false;fragmentSynthGlideLeft=0.;fragmentSynthEnv.noteOff(f.release,sampleRateHz);};
 if(!pedalEnabled&&fragmentSynthPedal){fragmentSynthPedal=false;fragmentSynthArp.keys=fragmentSynthKeys;if(fragmentSynthKeys.empty()&&!f.oneShot)release();}
 const auto target=[&](int note,bool glide){fragmentSynthNote=note;fragmentSynthGlideLeft=glide?std::max(0.,double(param(46))*sampleRateHz):0.;if(fragmentSynthGlideLeft==0.)fragmentSynthPitch=note;};
 std::array<float*,14> outputs{};
 for(int bus=0;bus<7;++bus){auto view=getBusBuffer(buffer,false,bus);for(int c=0;c<std::min(2,view.getNumChannels());++c)outputs[size_t(bus*2+c)]=view.getWritePointer(c);}
 const auto play=[&](int from,int to){
  if(!engine||from>=to)return;
  engine->setModulationTempo(tempoBpm);
  if(fragmentSynthStart){fragmentSynthStart=false;engine->setMidiPitch(fragmentSynthPitch+fragmentSynthBend*param(91));fragmentSynthRunning=engine->rewindCaptured(f);fragmentSynthEnv={};if(fragmentSynthRunning){fragmentSynthEnv.noteOn(true);engine->triggerModulation(f);}}
  if(!fragmentSynthRunning)return;
  const float vel=1.f-(1.f-fragmentSynthVelocity)*f.velocitySensitivity*.01f;
  const float panL=1.f-std::max(0.f,f.pan)*.01f,panR=1.f+std::min(0.f,f.pan)*.01f;
  while(from<to&&fragmentSynthEnv.stage!=0){
   const int available=std::min(to-from,fragmentSynthGlideLeft>0.?32:SidOfflineRender::blockSize);
   const int count=fragmentSynthArp.begin(f.arp,tempoBpm,sampleRateHz,available,fragmentSynthPitch);
   engine->setMidiPitch((arpOn?fragmentSynthArp.pitch:fragmentSynthPitch)+fragmentSynthBend*param(91));engine->setModulationTempo(tempoBpm);engine->updateControls(f);
   engine->setLooping(f.loop&&!f.oneShot&&fragmentSynthNote>=0);
   if(!engine->remaining()){
    if(!f.loop||f.oneShot||fragmentSynthNote<0||!engine->rewindSustain(f,f.startSeconds,f.endSeconds)||!engine->remaining()){fragmentSynthRunning=false;return;}
   }
   SidOfflineRender::AudioBlock audio{};const int n=engine->render(audio,count);
   if(n<=0){fragmentSynthRunning=false;return;}
   for(int i=0;i<n;++i){const float gain=fragmentSynthEnv.tick(f.attack,f.hold,f.decay,f.sustain*.01f,f.release,sampleRateHz)*vel;
    for(size_t c=0;c<outputs.size();++c)if(outputs[c])outputs[c][from+i]+=audio[c][i]*gain*(c%2?panR:panL);}
   from+=n;fragmentSynthArp.advance(f.arp,sampleRateHz,n);
   if(fragmentSynthGlideLeft>0.&&fragmentSynthNote>=0){const double step=std::min(double(n),fragmentSynthGlideLeft);fragmentSynthPitch+=(fragmentSynthNote-fragmentSynthPitch)*(step/fragmentSynthGlideLeft);fragmentSynthGlideLeft-=step;if(fragmentSynthGlideLeft<=0.)fragmentSynthPitch=fragmentSynthNote;}
  }
  if(fragmentSynthEnv.stage==0)fragmentSynthRunning=false;
 };
 const bool chased=fragmentHostTempoChase&&f.mix[sidTempoSyncIndex]>.5f&&fragmentSynthRunning&&fragmentSynthKeys.count==1&&fragmentSynthKeys.top()==fragmentSynthNote&&fragmentTempoChasedNote(midi,1,fragmentSynthNote,fragmentSynthVelocity);
 int from=0;
 for(const auto meta:midi){const auto m=meta.getMessage();if(m.getChannel()!=1)continue;
  if(chased&&meta.samplePosition==0&&(m.isNoteOn()||m.isNoteOff()))continue;
  const int pos=std::clamp(meta.samplePosition,from,buffer.getNumSamples());play(from,pos);from=pos;
  if(m.isNoteOn()){
   const bool wasHeld=fragmentSynthNote>=0&&(fragmentSynthRunning||fragmentSynthStart);
   fragmentSynthKeys.add(m.getNoteNumber());fragmentSynthArp.keys.add(m.getNoteNumber());target(m.getNoteNumber(),wasHeld);fragmentSynthVelocity=m.getFloatVelocity();
   if(!wasHeld||(!legato&&!arpOn)){fragmentSynthStart=true;fragmentSynthRunning=false;fragmentSynthArp.resetClock();}
   else if(arpOn&&!legato)fragmentSynthArp.clock.requestRestart();
  }else if(m.isNoteOff()){
   if(!fragmentSynthKeys.removeNewest(m.getNoteNumber()))continue;
   if(!fragmentSynthPedal)fragmentSynthArp.keys.removeNewest(m.getNoteNumber());
   if(fragmentSynthKeys.empty()){if(!fragmentSynthPedal&&!f.oneShot)release();}
   else if(fragmentSynthKeys.top()!=fragmentSynthNote)target(fragmentSynthKeys.top(),true);
  }else if(m.isController()&&m.getControllerNumber()==64&&pedalEnabled){fragmentSynthPedal=m.getControllerValue()>=64;if(!fragmentSynthPedal)fragmentSynthArp.keys=fragmentSynthKeys;if(!fragmentSynthPedal&&fragmentSynthKeys.empty()&&!f.oneShot)release();}
  else if(m.isPitchWheel())fragmentSynthBend=float(m.getPitchWheelValue()-8192)/8192.f;
  else if(m.isAllNotesOff()||m.isAllSoundOff()){fragmentSynthKeys.clear();fragmentSynthArp.reset();fragmentSynthNote=-1;fragmentSynthPedal=false;fragmentSynthStart=fragmentSynthRunning=false;fragmentSynthEnv={};}
 }
 play(from,buffer.getNumSamples());
}
bool BiscotProcessor::fragmentConsumes(const juce::MidiMessage& m)const noexcept{
 if(!m.isNoteOn()||m.getChannel()!=fragmentChannel.load())return false;auto bank=fragmentBank.load();const unsigned note=unsigned(m.getNoteNumber());return std::any_of(bank->begin(),bank->end(),[note](const auto& f){return f->matches(note);});
}
void BiscotProcessor::renderFragmentBlock(juce::AudioBuffer<float>& buffer,const juce::MidiBuffer& midi,bool* auxiliaryRenderNeeded){
 if(samplerAudioPage==1)return;
 // No MIDI and stopped: do not acquire a bank snapshot, resolve buses
 // or try-lock the worker. Preparing and playing previews keep their path.
 if(midi.isEmpty()&&fragmentStatus.load()==0)return;
 const int ch=fragmentChannel.load();auto b=fragmentBank.load();if(b->empty()&&fragmentStatus.load()==0)return;
 if(auxiliaryRenderNeeded)*auxiliaryRenderNeeded=true;
 std::array<float*,14> outputs{};for(int bus=0;bus<7;++bus){auto view=getBusBuffer(buffer,false,bus);for(int c=0;c<std::min(2,view.getNumChannels());++c)outputs[size_t(bus*2+c)]=view.getWritePointer(c);}
 auto play=[&](int from,int to){std::unique_lock<std::mutex> lock(fragmentEngineMutex,std::try_to_lock);if(!lock.owns_lock()||!fragmentEngine||fragmentEngineRequest!=fragmentRequest.load()||fragmentStatus.load()!=2||!fragmentPlaying)return;
  // Resolve the PLAYING slot, never the currently selected GUI row. The bank
  // is an immutable snapshot for this audio block; ordinary edits never seek.
  const int slot=int((fragmentEngineRequest&0xffffffffULL)>>8)-1;
  const auto& f=slot>=0&&slot<int(b->size())?*(*b)[size_t(slot)]:*fragmentPlaying;
  fragmentEngine->setModulationTempo(tempoBpm);fragmentEngine->updateControls(f);
  const bool local=fragmentPlayingNote.load()<0&&fragmentEngineRangeStart>=0.;if(local)fragmentEngine->updateEnd(fragmentEngineRangeEnd);
  fragmentOneShot.store(f.oneShot);fragmentEngine->setLooping((local||f.loop)&&fragmentHeld.load()&&(fragmentPlayingNote.load()<0||!f.oneShot));
  const float vel=1.f-(1.f-fragmentVelocity.load())*f.velocitySensitivity*.01f;const float panL=1.f-std::max(0.f,f.pan)*.01f,panR=1.f+std::min(0.f,f.pan)*.01f;while(from<to){if(!fragmentHeld.load()&&fragmentPlayingNote.load()>=0&&!fragmentReleased){fragmentEnv.noteOff(f.release,sampleRateHz);fragmentReleased=true;}
   SidOfflineRender::AudioBlock audio{};const int n=fragmentEngine->render(audio,std::min(to-from,SidOfflineRender::blockSize));if(n<0){stopFragment();return;}
   for(int i=0;i<n;++i){const float gain=fragmentEnv.tick(f.attack,f.hold,f.decay,f.sustain*.01f,f.release,sampleRateHz);for(size_t c=0;c<outputs.size();++c){auto* out=dualRuntimeActive?outputs[c%2]:outputs[c];if(out)out[from+i]+=audio[c][i]*gain*vel*(c%2?panR:panL);}}
   from+=n;if(fragmentRequest.load()!=fragmentEngineRequest)return;if(fragmentPlayingNote.load()<0&&fragmentCursorSlot.load()==slot)fragmentCursorPosition.store(fragmentEngine->positionSeconds());
   if(fragmentEnv.stage==0||!fragmentEngine->remaining()){if(fragmentEnv.stage!=0&&(local||f.loop)&&fragmentHeld.load()&&(fragmentPlayingNote.load()<0||!f.oneShot)){
    const bool rewound=fragmentEngine->rewindSustain(f,local?fragmentEngineRangeStart:f.startSeconds,local?fragmentEngineRangeEnd:f.endSeconds);
    if(rewound&&fragmentEngine->remaining()>0){if(fragmentPlayingNote.load()<0&&fragmentCursorSlot.load()==slot)fragmentCursorPosition.store(fragmentEngine->positionSeconds());fragmentEnv={};fragmentEnv.noteOn(true);fragmentReleased=false;continue;}
    if(fragmentPlayingNote.load()<0)fragmentPreviewAt.store(local?fragmentEngineRangeStart:f.startSeconds);requestFragment(slot,int(fragmentEngineRequest&255)-1);
   }else stopFragment();return;}if(n==0)return;
  }};
 const int playingSlot=int((fragmentRequest.load()&0xffffffffULL)>>8)-1;
 const bool synced=playingSlot>=0&&playingSlot<int(b->size())&&(*b)[size_t(playingSlot)]->mix[sidTempoSyncIndex]>.5f;
 const bool chased=fragmentHostTempoChase&&synced&&samplerAudioPage==0&&fragmentStatus.load()==2&&fragmentHeld.load()&&fragmentTempoChasedNote(midi,ch,fragmentPlayingNote.load(),fragmentVelocity.load());
 int from=0;for(const auto meta:midi){const auto m=meta.getMessage();if(m.getChannel()!=ch&&!(samplerAudioPage==2&&m.getChannel()>0))continue;if(chased&&meta.samplePosition==0&&m.getChannel()==ch&&(m.isNoteOn()||m.isNoteOff()))continue;const int pos=std::clamp(meta.samplePosition,from,buffer.getNumSamples());play(from,pos);from=pos;
  if(m.isNoteOn()){if(mappingListen.load())continue;const int note=m.getNoteNumber();for(int i=0;i<int(b->size());++i)if((*b)[size_t(i)]->matches(unsigned(note))){fragmentPlayingNote.store(note);fragmentHeld.store(true);fragmentOneShot.store((*b)[size_t(i)]->oneShot);fragmentVelocity.store(m.getFloatVelocity());if(!startPreparedMappedFragment(i,note,(*b)[size_t(i)]))requestFragment(i,note);break;}}
  else if(m.isNoteOff()&&m.getNoteNumber()==fragmentPlayingNote.load()&&!fragmentOneShot.load()){fragmentHeld.store(false);if(fragmentStatus.load()==1)stopFragment();}else if(m.isAllNotesOff()||m.isAllSoundOff())stopFragment();
 }play(from,buffer.getNumSamples());
}
#endif
void BiscotProcessor::getStateInformation(juce::MemoryBlock& out){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 storeSidRegions();captureSidMix();
#endif
 auto tree=state.copyState();auto old=tree.getChildWithName("DigiBank");if(old.isValid())tree.removeChild(old,nullptr);tree.addChild(serializeDigiBank(),-1,nullptr);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 auto fragments=tree.getChildWithName("SIDFragments");if(fragments.isValid())tree.removeChild(fragments,nullptr);tree.addChild(serializeFragments(),-1,nullptr);
#endif
 if(auto xml=tree.createXml())copyXmlToBinary(*xml,out);
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
static bool isPlayerProperty(const juce::Identifier& id){const auto name=id.toString();return name.startsWith("nativeSid")||name=="sidLengthMode";}
static bool isPlayerNode(const juce::ValueTree& n){if(n.hasType("SIDPlaylist")||n.hasType("SIDPlaylistTabs"))return true;const auto id=n.getProperty("id").toString();for(const auto& d:sidPlayerParameters)if(id==d.id)return true;return false;}
static void stripPlayerState(juce::ValueTree tree){for(int i=tree.getNumProperties()-1;i>=0;--i){const auto key=tree.getPropertyName(i);if(isPlayerProperty(key))tree.removeProperty(key,nullptr);}for(int i=tree.getNumChildren()-1;i>=0;--i)if(isPlayerNode(tree.getChild(i)))tree.removeChild(i,nullptr);}
#endif
void BiscotProcessor::getSynthPresetInformation(juce::MemoryBlock& out){
 auto tree=state.copyState();auto old=tree.getChildWithName("DigiBank");if(old.isValid())tree.removeChild(old,nullptr);tree.addChild(serializeDigiBank(),-1,nullptr);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 stripPlayerState(tree);
 auto fragments=tree.getChildWithName("SIDFragments");if(fragments.isValid())tree.removeChild(fragments,nullptr);tree.addChild(serializeFragments(),-1,nullptr);
#endif
 if(auto xml=tree.createXml())copyXmlToBinary(*xml,out);
}
void BiscotProcessor::setSynthPresetInformation(const void* ptr,int length){
 if(auto xml=getXmlFromBinary(ptr,length);xml&&xml->hasTagName(state.state.getType()))restoreStateTree(juce::ValueTree::fromXml(*xml),true);
}
void BiscotProcessor::setStateInformation(const void* ptr,int length){
 if(auto xml=getXmlFromBinary(ptr,length);xml&&xml->hasTagName(state.state.getType()))restoreStateTree(juce::ValueTree::fromXml(*xml),false);
}
void BiscotProcessor::restoreStateTree(juce::ValueTree tree,bool presetOnly){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 std::lock_guard<std::recursive_mutex> libraryLock(sidLibraryMutex);
 if(presetOnly){storeSidRegions();captureSidMix();stripPlayerState(tree);auto current=state.copyState();for(int i=0;i<current.getNumProperties();++i){auto key=current.getPropertyName(i);if(isPlayerProperty(key))tree.setProperty(key,current.getProperty(key),nullptr);}for(int i=0;i<current.getNumChildren();++i)if(isPlayerNode(current.getChild(i)))tree.addChild(current.getChild(i).createCopy(),-1,nullptr);}
#endif
 if(tree.isValid()){
#if defined(BISCOT_NATIVE_SID_PLAYER)
  restoreFragments(tree.getChildWithName("SIDFragments"));auto fragmentNode=tree.getChildWithName("SIDFragments");if(fragmentNode.isValid())tree.removeChild(fragmentNode,nullptr);
#endif
  restoreDigiBank(tree.getChildWithName("DigiBank"));auto digiNode=tree.getChildWithName("DigiBank");if(digiNode.isValid())tree.removeChild(digiNode,nullptr);
  TrackerPatternBank restored;
  if(!readTrackerBank(tree.getProperty(trackerStateKey).toString(),restored))restored.reset();
  TrackerSongBank restoredSongs;
  if(!readSongBank(tree.getProperty(trackerSongStateKey).toString(),restoredSongs))restoredSongs.reset();
  // Legacy .biscot / REAPER projects have no appended Hold, AHDSR Trigger or Ping Pong Pan
  // nodes. Explicit zeros also prevent the last loaded preset's switch states
  // from leaking into the next legacy preset.
  for(int index=249;index<=261;++index){
   const auto key=id(index);
   if(!tree.getChildWithProperty(juce::Identifier("id"),key).isValid()){
    juce::ValueTree parameterNode(juce::Identifier("PARAM"));
    parameterNode.setProperty(juce::Identifier("id"),key,nullptr);
    parameterNode.setProperty(juce::Identifier("value"),0.0f,nullptr);
    tree.addChild(parameterNode,-1,nullptr);
   }
  }
  for(const auto& d:catalog)if(((d.index>=262&&d.index<=274)||(d.index>=295&&!isDigiLocalParameter(d.index)))&&!tree.getChildWithProperty(juce::Identifier("id"),id(d.index)).isValid()){
   juce::ValueTree node(juce::Identifier("PARAM"));node.setProperty("id",id(d.index),nullptr);node.setProperty("value",d.index==295?0.f:d.initial,nullptr);tree.addChild(node,-1,nullptr);
  }
#if defined(BISCOT_NATIVE_SID_PLAYER)
  #if !defined(BISCOT_PORTABLE_PLAYER)
  {
   auto node=tree.getChildWithProperty(juce::Identifier("id"),id(dawTransportTargetId));
   if(!node.isValid()){node=juce::ValueTree("PARAM");node.setProperty("id",id(dawTransportTargetId),nullptr);node.setProperty("value",0.f,nullptr);tree.addChild(node,-1,nullptr);}
   if(presetOnly)node.setProperty("value",param(dawTransportTargetId),nullptr);
  }
  for(const auto& d:oplSynthDefs)if(!tree.getChildWithProperty(juce::Identifier("id"),id(d.index)).isValid()){juce::ValueTree node("PARAM");node.setProperty("id",id(d.index),nullptr);node.setProperty("value",d.initial,nullptr);tree.addChild(node,-1,nullptr);}
  #endif
  for(const auto& d:sidPlayerParameters)if(!tree.getChildWithProperty(juce::Identifier("id"),juce::String(d.id)).isValid()){
   juce::ValueTree node(juce::Identifier("PARAM"));node.setProperty("id",d.id,nullptr);const auto i=size_t(&d-sidPlayerParameters.data());auto old=tree.getChildWithProperty(juce::Identifier("id"),juce::String("sidNoisePitch"));node.setProperty("value",sidIsNoisePitch(i)&&i!=sidNoisePitchIndex&&old.isValid()?float(old.getProperty("value",0.f)):d.initial,nullptr);tree.addChild(node,-1,nullptr);
  }
  for(size_t i=sidSongStepIndex;i<=sidSeekStepIndex;++i){auto node=tree.getChildWithProperty(juce::Identifier("id"),juce::String(sidPlayerParameters[i].id));if(node.isValid())node.setProperty("value",1.f,nullptr);}
  const bool panelWasOpen=sidMode.load();
  if(!presetOnly){closeNativeSid();sidSavedPlaylists.clear();sidMode.store(panelWasOpen);}
#endif
  const auto ensureDual=[&](int index,float initial){if(!tree.getChildWithProperty(juce::Identifier("id"),id(index)).isValid()){
   juce::ValueTree node(juce::Identifier("PARAM"));node.setProperty("id",id(index),nullptr);node.setProperty("value",initial,nullptr);tree.addChild(node,-1,nullptr);}};
  // TEST32.08 used a single shared Pattern for both chips. Restore that
  // behaviour when loading a state with no SID 2 Tracker parameters.
  const auto oldDualTracker=tree.getChildWithProperty(juce::Identifier("id"),id(soundTrackerDualMode));
  const bool legacyTracker=oldDualTracker.isValid()&&float(oldDualTracker.getProperty("value",0.f))>.5f;
  if(!tree.getChildWithProperty(juce::Identifier("id"),id(soundTrackerDualMode2)).isValid()&&legacyTracker){
   ensureDual(soundTrackerDualMode2,1.f);
   for(int index:soundTrackerIds){const auto node=tree.getChildWithProperty(juce::Identifier("id"),id(index));
    if(node.isValid())ensureDual(soundTrackerChipId(index,true),float(node.getProperty("value",0.f)));}
  }
  for(const auto& d:dualControls){
   if(dualLocalControl(d.index))ensureDual(d.index,d.initial);
   else if(auto retired=tree.getChildWithProperty(juce::Identifier("id"),id(d.index));retired.isValid())tree.removeChild(retired,nullptr);
  }
  for(const auto& d:catalog)if(dualCopiesParameter(d.index))ensureDual(dualSecondBase+d.index,d.initial);
  // Convert the obsolete saved switch to its equivalent explicit waveform.
  // Its host ID remains intact for previously recorded host automation.
  for(int bank:{0,dualSecondBase})for(int op=0;op<3;++op){
   auto legacy=tree.getChildWithProperty(juce::Identifier("id"),id(bank+270+op));
   auto wave=tree.getChildWithProperty(juce::Identifier("id"),id(bank+22+op));
   if(legacy.isValid()&&wave.isValid()&&float(legacy.getProperty("value",0.f))>.5f){
    wave.setProperty("value",sidLiveNoiseWave(integer(float(wave.getProperty("value",2.f)))),nullptr);
    legacy.setProperty("value",0.f,nullptr);
   }
  }
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(!tree.getChildWithProperty(juce::Identifier("id"),juce::String("sidFragmentSynthMode")).isValid()){
   juce::ValueTree node(juce::Identifier("PARAM"));node.setProperty("id","sidFragmentSynthMode",nullptr);node.setProperty("value",0.f,nullptr);tree.addChild(node,-1,nullptr);
  }
#endif
  state.replaceState(tree);
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(!presetOnly&&(sidPlaylistTree().isValid()||tree.hasProperty("nativeSidData")))restoreSidPlaylist();
#endif
  restoreNativeTrackerState(tree);
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
  dawNativeProject.store(bool(tree.getProperty("c64TrackerProjectOpen",tree.getProperty("c64TrackerLastMode",false))),std::memory_order_release);
#endif
  trackerPatterns=std::move(restored);
  soundTrackerBank.store(std::make_shared<const SoundTrackerBank>(compileSoundTrackerBank(trackerPatterns)),std::memory_order_release);
  trackerSongs=std::move(restoredSongs);
  trackerMidiMap.store(std::make_shared<const TrackerMidiMap>(compileTrackerMidiMap(trackerPatterns)),std::memory_order_release);
  if(const auto* pat=trackerPatterns.find(trackerPatterns.activePattern))
   trackerPlayable.store(std::make_shared<const TrackerPlayablePattern>(compileTrackerPattern(*pat)),
                         std::memory_order_release);
  songChainMap.store(std::make_shared<const TrackerSongChainMap>(compileTrackerSongChainMap(trackerSongs,trackerPatterns)),std::memory_order_release);
 songMidiMap.store(std::make_shared<const TrackerSongMidiMap>(compileTrackerSongMidiMap(trackerSongs,trackerPatterns)),std::memory_order_release);
  if(const auto* song=trackerSongs.find(trackerSongs.activeSong))
   songPlayable.store(std::make_shared<const TrackerPlayableSong>(compileTrackerSong(*song,trackerSongs.activeSong,trackerPatterns)),std::memory_order_release);
  requestSongStop();requestTrackerStop();
 }
}
#if defined(BISCOT_PORTABLE_PLAYER)
juce::AudioProcessorEditor* BiscotProcessor::createEditor(){return nullptr;}
#else
juce::AudioProcessorEditor* BiscotProcessor::createEditor(){return new BiscotEditor(*this);}
#endif
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new biscot::BiscotProcessor();}
