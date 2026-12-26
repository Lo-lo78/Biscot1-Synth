#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "ParameterCatalog.h"
#include "DualSidSynth.h"
#include "SidLiveParamAccess.h"
#include "TrackerPatternBank.h"
#include "TrackerSongBank.h"
#include "TrackerPatternPlayback.h"
#include "SoundTrackerPerformance.h"
#include "TrackerSongPlayback.h"
#include "TrackerC64Song.h"
#include "TrackerSongFxCore.h"
#include <memory>
#include <functional>
#include <optional>
#include "SidOutputStage.h"
#include "MonitorVolume.h"
#include "SidDigiSampler.h"
#include <mutex>
#include "SidPingPongPan.h"
#include "SidEventPan.h"
#include "SidPitchGlideMotion.h"
#include "SidLiveFilterCore.h"
#include "SidWaveCore.h"
#include "SidDownloadNotice.h"
#include "SidMidiNoteState.h"
#include "SidSynthMidiRouting.h"
#include "SidSeqMemory.h"
#include "SidAmpEnvelope.h"
#include "SidLfoCore.h"
#include "SidIdleSleep.h"
#include "SidLfoUsage.h"
#include "SidArpPoolCache.h"
#include "SidFilterLfoTrigger.h"
#include "SidArpSustain.h"
#include "SidQuantizedArp.h"
#include "TrackerMidiRouting.h"
#include "SidArpTransport.h"
#include <array>
#include <vector>
#include <atomic>
#include <cstdint>
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "SidNativeSession.h"
#include "OplSynthParameters.h"
#include "TrackerC64SongSeek.h"
#include "SidSeekCache.h"
#include "SidSnapshotIndex.h"
#include "SidFragment.h"
#include "SidFragmentArrangement.h"
#include "SidFragmentControls.h"
#include "SidPlaylistClip.h"
#include "SidCaptureRegions.h"
#include "SidLoopPreparation.h"
#include "SidTraceScrubCache.h"
#include "SidPlayerParameters.h"
#include "SidPlaylistTiming.h"
#include "SidExportPlan.h"
#include "SidPlayerFx.h"
#include "SidMonitorMetronome.h"
#include <functional>
#include "SidPersonalLengths.h"
#include <mutex>
#include <thread>
#include <chrono>
#include <condition_variable>
#include <utils/SidDatabase.h>
#endif

namespace biscot {
class BiscotReaperHostExtension;
class BiscotProcessor final : public juce::AudioProcessor
#if defined(BISCOT_NATIVE_SID_PLAYER)
 , private juce::Timer
#endif
 {
public:
 BiscotProcessor();
 explicit BiscotProcessor(bool synthOnly);
 ~BiscotProcessor() override;
 // REAPER native VST3 extension: toggle the ACTIVE flag, never just lane visibility.
 juce::VST3ClientExtensions* getVST3ClientExtensions() override;
 bool hasReaperEnvelopeApi() const noexcept;
 bool forwardReaperUndoKey(void* nativeMessage) const;
 bool toggleReaperTransport() const;
 int getReaperEnvelopeActive(juce::AudioProcessorParameter*) const;
 bool toggleReaperEnvelopeActive(juce::AudioProcessorParameter*);
 void prepareToPlay(double,int) override;
 void releaseResources() override {}
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
 // UI preference, deliberately not an AudioProcessorParameter or a ValueTree property.
 int globalVolume() const noexcept;
 void setGlobalVolume(int level); // UI/message thread only
private:
 MonitorVolumeRamp monitorRamp;
 void applyMonitorVolume(juce::AudioBuffer<float>&) noexcept;
public:
 bool isBusesLayoutSupported(const BusesLayout&) const override;
 juce::AudioProcessorEditor* createEditor() override;
#if defined(BISCOT_PORTABLE_PLAYER)
 bool hasEditor() const override {return false;}
 const juce::String getName() const override {return "Biscot1 Player";}
 bool acceptsMidi() const override {return false;}
#else
 bool hasEditor() const override {return true;}
 const juce::String getName() const override {return "Biscot1 Synth";}
 bool acceptsMidi() const override {return true;}
#endif
 bool producesMidi() const override {return false;}
 bool isMidiEffect() const override {return false;}
 // JSFX Release=5s is an exponential time constant (~46 s to -80 dB);
 // do not let the host cut the audio tail after only five seconds.
 double getTailLengthSeconds() const override {return 50.0;}
 int getNumPrograms() override {return 1;}
 int getCurrentProgram() override {return 0;}
 void setCurrentProgram(int) override {}
 const juce::String getProgramName(int) override {return {};}
 void changeProgramName(int,const juce::String&) override {}
 void getStateInformation(juce::MemoryBlock&) override;
 void setStateInformation(const void*,int) override;
 void getSynthPresetInformation(juce::MemoryBlock&);
 void setSynthPresetInformation(const void*,int);
 void restoreStateTree(juce::ValueTree,bool presetOnly);
 float digiEditValue(int) const noexcept;
 void setDigiEditValue(int,float);
 juce::String digiNoteLabel() const;
 std::atomic<int> digiSelected{0},digiLearned{-1},digiPreview{-1};
 std::atomic<bool> digiLearn{false};
 std::atomic<bool> mappingListen{false};
 std::atomic<int> samplerAuditionPage{0}; // 0 normal, 1 Digi, 2 Fragments; editor only
 int samplerAudioPage=0;
 std::atomic<int> mappingTarget{-1};
 std::array<std::atomic<int>,3> mappingNotes{{-1,-1,-1}};
 std::atomic<int> digiRevision{0};
 int digiCount() const noexcept;
 bool hasMappedDigi() const noexcept;
 std::shared_ptr<const DigiBank> digiExportSnapshot() const noexcept {return digiBank.load();}
 int digiLibrarySize() const noexcept {return int(digiBank.load()->size());}
 bool digiSampleExists(int slot) const;
 juce::String digiSampleLabel(int) const;
 std::array<int,3> digiMapping(int) const;
 bool setDigiMapping(int,int,int,int);
 int concatenateDigiSamples(const std::vector<int>&,int,int,int);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 bool importDigiFile(const juce::File&);
 std::atomic<int> digiImportResult{0};
 std::atomic<int> digiPendingJobs{0},digiCompletedJobs{0};
#endif
 juce::AudioProcessorValueTreeState state;
 TrackerPatternBank trackerPatterns;
 TrackerSongBank trackerSongs; // 100 independent three-lane Songs, stored in .biscot and host state
 // Native C64 projects never publish into the live Synth Pattern/MIDI maps.
 std::atomic<bool> trackerNativeMode{false};
 std::atomic<unsigned> trackerHistoryEpoch{0};
 bool trackerNativeAudioActive=false; // audio thread only
 unsigned trackerNativeChip=0;
 c64tracker::TrackerOperatorMix nativeTrackerMonitorMix{}; // message thread only
 std::atomic<unsigned> nativeTrackerMonitorMask{0};
 bool toggleNativeTrackerMonitorMix(unsigned op,bool solo)noexcept{
  nativeTrackerMonitorMix.toggle(trackerNativeChip,op,solo);
  nativeTrackerMonitorMask.store(nativeTrackerMonitorMix.effective(),std::memory_order_release);
  return ((solo?nativeTrackerMonitorMix.solo:nativeTrackerMonitorMix.mute)&(1u<<(trackerNativeChip*3+op)))!=0;
 }
 void clearNativeTrackerMonitorMix()noexcept{nativeTrackerMonitorMix={};nativeTrackerMonitorMask.store(0,std::memory_order_release);}
 c64tracker::Config trackerNativeConfig{};
 std::array<TrackerPatternBank,2> trackerNativePatterns{c64tracker::initialBank(),c64tracker::initialBank()};
 std::array<TrackerSongBank,2> trackerNativeSongs{};
 TrackerPatternBank& trackerEditPatterns() noexcept{return trackerNativeMode?trackerNativePatterns[trackerNativeChip]:trackerPatterns;}
 const TrackerPatternBank& trackerEditPatterns() const noexcept{return trackerNativeMode?trackerNativePatterns[trackerNativeChip]:trackerPatterns;}
 TrackerSongBank& trackerEditSongs() noexcept{return trackerNativeMode?trackerNativeSongs[trackerNativeChip]:trackerSongs;}
 const TrackerSongBank& trackerEditSongs() const noexcept{return trackerNativeMode?trackerNativeSongs[trackerNativeChip]:trackerSongs;}
 const TrackerParam* trackerEditParameter(int id) const noexcept{return trackerNativeMode?c64tracker::parameter(id):findTrackerParam(id);}
 void setTrackerNativeMode(bool enabled);
 void switchTrackerNativeChip();
 void commitNativeTrackerState();
 void setNativeTrackerTempo(unsigned frames);
 void setNativeTrackerPlaybackMode(bool song);
 void applyNativeTrackerProjectProperties(c64tracker::Config config);
 void setNativeTrackerFixedGrid(bool fixed);
 void setNativeTrackerSongOrder(std::vector<c64tracker::SongOrderEntry> order,int loop);
 void restoreNativeTrackerState(const juce::ValueTree&);
 void resetC64TrackerProject();
 juce::File c64SavedProjectFile;
 juce::String c64SavedProjectSignature;
 juce::String c64ProjectSignature() const;
 bool c64ProjectHasUnsavedChanges() const;
 bool saveC64TrackerProject(const juce::File&,bool remember=true);
 bool loadC64TrackerProject(const juce::File&,bool remember=true);
 using NativeTrackerExportWork=std::function<c64tracker::Program(const c64tracker::DeepCompileOptions&)>;
 NativeTrackerExportWork prepareNativeTrackerExport(c64tracker::ExportProfile profile=c64tracker::ExportProfile::legacy);
 static unsigned verifyNativeTrackerExport(const c64tracker::Program&);
 struct NativeTrackerExportStamp {uint64_t revision;int fragments,song;bool operator==(const NativeTrackerExportStamp&)const=default;};
 NativeTrackerExportStamp nativeTrackerExportStamp()const noexcept;
 void rememberNativeTrackerExportReport(NativeTrackerExportStamp,const c64tracker::Program&);
 c64tracker::Program compileNativeTracker(bool pattern=false,int start=0,int limit=0,int lane=-1,NativeTrackerExportWork* deferred=nullptr,c64tracker::ExportProfile profile=c64tracker::ExportProfile::legacy,bool playArrangement=false,int previewOrderRow=-1);
 juce::String startNativeTracker(bool pattern,int start=0,int limit=0,int lane=-1,bool playArrangement=false,bool forceAudition=false,int previewFrame=-1);
 void stopNativeTracker() noexcept;
 void stopNativeTrackerAudition() noexcept;
 void haltNativeTrackerPlayback() noexcept;
 juce::String toggleNativeTracker(bool pattern,int start=0,bool pauseOnly=false,int lane=0);
 juce::String seekNativeTracker(bool pattern,double seconds,bool rewind=false,int step=-1,int lane=0,bool startPlayback=false,int orderStep=-1);
 juce::String followNativeTrackerOrderStep(int step);
 void warmNativeTrackerSong();
 void followNativeTrackerStep(bool pattern,int step,int lane=0);
 std::vector<int> nativeFragmentChoices() const;
 juce::String nativeFragmentLabel(int id) const;
 std::atomic<int> nativeTrackerSeekSeconds{5};
 bool nativeTrackerSongMode=false; // Alt+P, runtime only; default local work
 juce::String toggleNativeTrackerPlaybackMode();
 bool nativeTrackerSongPlayback=false; // F3 transport must never become an F2 seek anchor
 int nativeTrackerOrderRow=0;
 int nativeTrackerCursorRow=-1,nativeTrackerCursorLane=0;bool nativeTrackerCursorPattern=true;
 unsigned nativeTrackerCursorChip=0;int nativeTrackerCursorSlot=-1;
 std::atomic<bool> nativeTrackerPausedByUser{false};
 double nativeTrackerAnchorSeconds=-1.; // explicit scrub anchor; negative = grid row
 bool nativeTrackerAnchorNeedsOrigin=false; // cold F3 scrub before first PSID Play
 std::atomic<bool> nativeTrackerRunRequested{false};
 std::atomic<bool> nativeTrackerSeekFailed{false};
 bool nativeTrackerPlaying() const noexcept;
 bool nativeTrackerAuditionPlaying() const noexcept;
 juce::String nativeTrackerMonitor(unsigned field,bool refresh=false);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 std::atomic<std::shared_ptr<c64tracker::Session>> nativeTrackerSession{},nativeTrackerTransport{};
 std::mutex nativeTrackerSeekMutex;
 std::jthread nativeTrackerSeekWorker;
 std::shared_ptr<const c64tracker::Program> nativeTrackerSeekProgram;
 bool nativeTrackerSeekProgramPattern=false;
 double nativeTrackerSeekProgramRate=0.;
 int nativeTrackerSeekFragmentRevision=-1;
 // Song history is independent of the currently audible F1/F2/F3 session.
 std::shared_ptr<c64tracker::SongSeekArchive> nativeTrackerSongArchive,nativeTrackerSuffixArchive,nativeTrackerActiveArchive;
 std::vector<std::shared_ptr<c64tracker::SongSeekArchive>> nativeTrackerRetiredArchives;
 juce::String nativeTrackerSongSignature;
 uint64_t nativeTrackerSongPreparedRevision=uint64_t(-1);
 int nativeTrackerSongPreparedFragments=-1,nativeTrackerSongPreparedStart=-1;
 double nativeTrackerSongPreparedRate=0.;
 bool nativeTrackerSongWarmWanted=false;
 uint32_t nativeTrackerSongWarmAfter=0;
 c64tracker::SongSeekPosition nativeTrackerSongPendingPosition{},nativeTrackerSongScrubPosition{};
 bool nativeTrackerSongScrubValid=false;
 std::atomic<bool> nativeTrackerSongResolvedAnchorValid{false};
 std::atomic<uint64_t> nativeTrackerSongResolvedAnchor{0};
 std::shared_ptr<c64tracker::SongSeekArchive> ensureNativeTrackerSongArchive(double rate,int previewRow);
 void retireNativeTrackerSongArchive(std::shared_ptr<c64tracker::SongSeekArchive>&);
 void serviceNativeTrackerSongWarm();
 void requestNativeTrackerSongWarm(bool immediate=false);
 void clearNativeTrackerSongArchives() noexcept;
 juce::String seekNativeTrackerSong(double seconds,bool rewind,bool startPlayback,int orderStep);
 std::atomic<bool> nativeTrackerSeeking{false};
 std::atomic<uint64_t> nativeTrackerSeekTarget{0};
 std::vector<std::shared_ptr<c64tracker::Session>> nativeTrackerParked; // exact whole-session seek anchors
 void cancelNativeTrackerSeekLocked() noexcept;

#endif
 std::optional<c64tracker::Program> nativeTrackerReport;
 juce::String nativeTrackerReportError;
 std::atomic<unsigned> nativeTrackerPeak{0},nativeTrackerLastCycles{0};
 bool nativeTrackerReportDirty=true;
 std::atomic<uint64_t> nativeTrackerExportRevision{0};
 struct NativeTrackerCompiledReport {
  NativeTrackerExportStamp stamp; c64tracker::ExportProfile profile;
  size_t sidBytes,loadedBytes; unsigned bssBytes,zeroPageBytes,peak;
  double mean,cyclesPerFrame; bool measured; uint64_t changedTiming; bool mathKernel,phraseKernel,modulationKernel,laneKernel;
 };
 std::optional<NativeTrackerCompiledReport> nativeTrackerLastCompiledReport;
 int nativeTrackerReportFragmentRevision=-1;

 using TrackerRecordedMidiEvent=biscot::TrackerRecordedMidiEvent;
 std::atomic<bool> trackerStepRecording{false};
 bool popTrackerRecordedMidi(TrackerRecordedMidiEvent& e) noexcept {return trackerMidiQueue.pop(e);}
 void commitTrackerState(); // UI thread: serialize and publish an immutable Pattern snapshot
 void commitSongState(); // UI thread: publish immutable Song and Pattern snapshots
 void resetToFactoryState(); // UI thread; clears synth, trigger, Pattern and Song banks
 void requestSongStart(int row) noexcept;
 void requestSongPause() noexcept;
 void requestSongStop() noexcept;
 void requestSongPreview(int lane,int row,int steps); // message thread; one lane only
 bool requestLibrarySongPreview(const TrackerSong&,int,const TrackerPatternBank&,const TrackerSongBank&,int);
 std::array<std::atomic<int>,3> songAudibleRows{};
 std::atomic<int> songPlaybackStatus{0}; // 0 stopped, 1 playing, 2 paused, 3 preview
 int playingSongNumber()const noexcept{return songPlayingNumber.load(std::memory_order_relaxed);}
 void requestTrackerStart(int step,bool audition=false) noexcept;
 void requestTrackerPause() noexcept;
 void requestTrackerStop() noexcept;
 bool requestLibraryPatternPreview(const TrackerPattern&,int,int);
 std::atomic<int> trackerAudibleStep{-1}; // audio-clock position for accessible pause
 std::atomic<int> trackerPlaybackStatus{0}; // 0 stopped, 1 playing, 2 paused, 3 audition
 bool dualSidEnabled() const noexcept {return param(dualConfig)>.5f;}
 float param(int i) const noexcept {
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
  if(i==dawTransportTargetId)return dawTransportParameter?dawTransportParameter->load(std::memory_order_relaxed):0.f;
#endif

#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(oplSynthParameter(i)){const auto* p=oplSynthValues[size_t(i-oplSynthBase)];return p?p->load(std::memory_order_relaxed):oplSynthDefs[size_t(i-oplSynthBase)].initial;}
#endif
  if(dualLocalControl(i)){auto* p=dualControlValues[size_t(i-dualConfig)];return p?p->load(std::memory_order_relaxed):dualControls[size_t(i-dualConfig)].initial;}
  if(dualSecondParameter(i)){auto* p=dualSecondValues[size_t(i-dualSecondBase)];return p?p->load(std::memory_order_relaxed):catalog[size_t(i-dualSecondBase-2)].initial;}
  if(i>=76&&i<=78&&(trackerPolyPreviewMask.load(std::memory_order_relaxed)&(1u<<(i-76))))return 0.f;
  if(soundTrackerRenderOwner==this&&soundPolyMask&&!soundPolyBypass&&i>=0&&i<trackerSynthSlots){
   if(i>=76&&i<=78&&(soundPolyMask&(1u<<(i-76))))return 0.f;
   if(soundPolyParamMask[size_t(i)])return soundPolyParamValues[size_t(i)];
  }
  if(i==3&&soundTrackerRenderOwner==this)return float(soundTrackerInternalMode);
  if((i==3||i==2||(i>=265&&i<=268))&&dualRenderOwner==this){if(i==3)return float(dualRenderMode);return 0.f;}
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(fragmentLocalId(i))return fragmentValue(i);
#endif
  if(isDigiLocalParameter(i))return digiEditValue(i);
  if(i<0 || i>=(int)parameters.size())return 0.f;
  if(trackerOverridesEnabled.load(std::memory_order_relaxed) &&
     trackerOverrideMask[(size_t)i].load(std::memory_order_relaxed))
   return trackerOverrideValues[(size_t)i].load(std::memory_order_relaxed);
  return parameters[(size_t)i] ? parameters[(size_t)i]->load(std::memory_order_relaxed) : 0.f;
 }
 static juce::String id(int slider){return "s"+juce::String(slider).paddedLeft('0',3);}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 SidPlayerFx sidPlayerFx;
 // Runtime monitor state, deliberately excluded from playlists and presets.
 std::atomic<bool> sidMetronomeEnabled{false};
 std::atomic<double> sidMetronomeBpm{0.};
 std::atomic<std::uint64_t> sidMetronomeSettings{SidMetronomeSettings{}.pack()};
 SidMonitorMetronome sidMetronome;
 std::optional<SidPlayerFx::Saved> sidFxClipboard;
 juce::File sidLastAudioExport;
 juce::String editSidFxTopology(const std::function<juce::String()>& action);
 // The SID mixer is separate from the instrument and appended to APVTS.
 juce::String loadNativeSid(const juce::File&,unsigned song=0,bool keepTransport=false);
 juce::String loadNativeSidData(const juce::MemoryBlock&,const juce::String&,unsigned song=0,bool keepTransport=false);
 void closeNativeSid();
 void enterSidMode() {{std::lock_guard<std::recursive_mutex> lock(sidLibraryMutex);sidMode.store(true);state.state.setProperty("nativeSidMode",true,nullptr);}if(getLatencySamples()!=sidPlayerFx.latency())setLatencySamples(sidPlayerFx.latency());}
 void leaveSidMode();
 void detachSidPanel();
 static juce::File sidRoot();
 static juce::File sidLibrary(){return sidRoot().getChildFile("SID");}
 static juce::File sidPlaylistFolder(){return sidRoot().getChildFile("Playlists");}
 static juce::File sidPlaylistSetFolder(){return sidRoot().getChildFile("MultiPlaylists");}
 juce::File sidBrowseFolder() const;
 void rememberSidBrowseFolder(const juce::File&);
 struct SidImportResult {std::vector<juce::ValueTree> rows;std::vector<int> embeddedLengths;int lastAdded=-1,failed=0;juce::String lastError;};
 struct SidFolderImport {juce::String title;SidImportResult result;};
 juce::String commitSidFolders(std::vector<SidFolderImport>);
 static SidImportResult prepareSidFiles(const juce::Array<juce::File>&,const std::function<bool(int,int)>& progress={});
 juce::String commitSidFiles(SidImportResult,bool appendAtEnd=false);
 juce::String appendSidFiles(const juce::Array<juce::File>&);
 void signalDownloadComplete() noexcept {downloadNoticeRequested.store(true,std::memory_order_release);}
 std::atomic<bool> downloadNoticeRequested{false};
 SidDownloadNotice downloadNotice;
 juce::String selectSidEntry(int,bool keepTransport=false,bool recallPosition=true,bool restoreSession=false);
 juce::String toggleSidRememberPosition();
 juce::String sidCueMarker(int number,bool replace);
 juce::String sidNumberedInfo(int number);
 juce::String removeSidEntry(int);
 juce::String removeSidEntries(std::vector<int>,bool explicitCut=false);
 std::vector<juce::ValueTree> sidPlaylistRows() const;
 juce::String makeSidExportPlan(const std::vector<int>& rows,std::vector<SidExportTrack>& tracks);
 bool sidEntryLocked()const noexcept{return sidLocked.load();}
 juce::String toggleSidEntryLock();
 juce::String toggleSidEntryLocks(std::vector<int>);
 void newSidPlaylist();
 void ensureExplorerSidPlaylist();
 void ensureTrackerSidPlaylist();
 void ensureAutomaticSidPlaylist(bool tracker);
 int sidPlaylistTabCount() const;
 int sidPlaylistTabIndex() const;
 juce::StringArray sidPlaylistTabNames() const;
 bool sidPlaylistDirty();
 bool sidAllPlaylistsDirty();
 void closeAllSidPlaylists();
 bool sidHasClosablePlaylist() const;
 juce::String toggleSidSongRepeat();
 juce::String toggleSidPlaylistRepeat();
 juce::String switchSidPlaylistTab(int index,bool discard=false);
 juce::String closeSidPlaylistTab();
 juce::String toggleSidCompare();
 bool sidComparingOriginal()const noexcept{return !sidEntryLocked()&&sidOriginalAudition.load();}
 void setSidGridEditing(bool editing) noexcept;
 bool sidGridIsEditing() const noexcept{return sidGridEditing.load();}
 int sidPlaybackEndMs()const noexcept{const double seconds=sidCapturedSeconds.load();const bool editing=sidGridIsEditing()&&!sidSongRepeat.load()&&!sidPlaylistRepeat.load();return seconds>0?(editing?std::max(1,int(std::llround(seconds*1000.))):sidDurationMs.load()):sidEditingEnd(sidDurationMs.load(),editing);}
 bool sidIsCapturedItem()const noexcept{return sidCapturedSeconds.load()>0.;}
 std::int64_t sidPlaybackEndFrames(double rate)const noexcept{const int ms=sidPlaybackEndMs();const double seconds=sidCapturedSeconds.load();if(seconds>0.&&(ms<0||ms==int(std::llround(seconds*1000.))))return std::max<std::int64_t>(1,std::llround(seconds*rate));return sidLengthFrames(ms,rate);}
 juce::String saveSidPlaylist(const juce::File&);
 juce::String saveSidPlaylistSet(const juce::File&,bool overwrite=false);
 juce::File currentSidPlaylistSetFile() const;
 bool currentExplorerPlaylist() const {const auto tree=sidPlaylistTree();return tree.isValid()&&(bool(tree.getProperty("explorerOpenPlaylist",false))||bool(tree.getProperty("trackerOpenPlaylist",false)));}
 juce::String openSidPlaylistSet(const juce::File&);
#if defined(BISCOT_PORTABLE_PLAYER)
 void flushPortableWorkspaceChanges(bool explicitBoundary);
 juce::ValueTree snapshotSidWorkspace(bool forSession=false);
 static bool sameSidWorkspaceEdits(const juce::ValueTree&,const juce::ValueTree&);
 juce::String restoreSidWorkspace(const juce::ValueTree&,bool fromSession=false);
#endif
 juce::String copySidPlaylistSong();
 juce::String cutSidPlaylistSong();
 juce::String pasteSidPlaylistSong();
 bool moveSidPlaylistSong(int direction);
 juce::File currentSidPlaylistFile() const;
 juce::String setSidPauseAfter(int row,std::int64_t milliseconds);
 juce::String setSidIntro(int row,std::int64_t milliseconds);
 juce::String setSidSongFade(int row,const SidSongFade& fade);
 juce::String openSidPlaylist(const juce::File&);
 juce::String importSidLengths(const juce::File&);
 juce::StringArray sidEntries() const;
 std::vector<juce::StringArray> sidEntryColumns(juce::StringArray* shortNames=nullptr) const;
 juce::String nativeSidInformation();
 juce::String nativeSidInformation(bool includeMetadata);
 juce::String importSidStil(const juce::File&);
 SidLengthMode sidLengthMode() const;
 void setSidLengthMode(SidLengthMode);
 int sidManualLength() const;
 juce::String setSidManualLength(int);
 int sidSubsongLength(unsigned) const;
 std::array<int,2> sidTrim() const;
 juce::String setSidTrim(int start,int end);
 void refreshSidLengths();
 int currentSidEntry() const;
 // Per-instance UI memory survives destruction/recreation of the editor.
 struct SidPlayerUiMemory {int chip=0,page=1,focus=3,gridFocus=0,playerFocus=3;std::array<int,8> selected{};bool pauseSelected=false,fxOpen=false;int fxSlot=0,fxFocus=0;std::array<int,5> exportRates{};};
 SidPlayerUiMemory sidPlayerUi;
 std::atomic<int> sidUserSeekMs{5000}; // UI transport preference, never a song setting
 std::atomic<int> sidUserSliceSeekMs{sidSliceScrubStepMs}; // independent, per-instance RAM only
 juce::String toggleSidSliceContext();
 // Synthetic fragment library is independent of the playlist.
 std::atomic<int> fragmentSelected{0},fragmentRevision{0},fragmentChannel{5};
 std::atomic<int> fragmentStatus{0}; // 0 stopped, 1 preparing, 2 playing, -1 error
 bool fragmentSynthMode()const noexcept{return !dualSidEnabled()&&fragmentSynthModeParam&&fragmentSynthModeParam->load()>.5f;}
 int fragmentCount()const noexcept;
 juce::ValueTree snapshotTrackerFragments() const {return serializeFragments();}
 void restoreTrackerFragments(const juce::ValueTree& tree){restoreFragments(tree);}
 unsigned fragmentChipCount()const noexcept;
 bool hasMappedFragments()const noexcept;
 juce::String fragmentLabel(int)const;
 std::array<int,3> fragmentMapping(int)const;
 bool setFragmentMapping(int,int,int,int);
 void removeFragment(int);
 bool copyFragment(int);
 int pasteFragment();
 double fragmentCursor(int)const noexcept;
 void seekFragmentPreview(int,double,double=-1.,double=-1.,double=-1.,double=-1.);
 std::array<double,2> fragmentLoopRange(int,bool)const noexcept;
 std::array<double,2> fragmentBounds(int,bool)const noexcept;
 int fragmentSubsliceNumber(int)const noexcept;
 int fragmentSubsliceCount(int)const noexcept;
 bool fragmentSubsliceMark(int,bool,double,bool);
 bool fragmentSubsliceNavigate(int,int);
 bool fragmentSubsliceRecall(int);
 bool fragmentSubsliceErase(int);
 bool fragmentSubsliceArrange(int slot,int action,double at);
 float fragmentSubsliceValue(int,int)const noexcept;
 bool setFragmentSubsliceValue(int,double,int,bool=false);
 void stopFragmentPreview()noexcept;
 float fragmentValue(int)const noexcept;
 void setFragmentValue(int,double);
 void previewFragment(int,int action=0);
 void stopFragment() noexcept;
 struct SidSliceDeleteTarget {int index=-1;double start=0,end=0;};
 struct SidSliceFadeTarget {SidSliceDeleteTarget target{};SidSongFade fade{};};
 SidSliceFadeTarget sidSliceFadeTarget();
 juce::String setSidSliceFade(int row,SidSliceDeleteTarget target,const SidSongFade& fade);
 juce::String markFragment(bool end,double position=-1.);
 double sidSliceMarkPosition(SidSliceDeleteTarget* target=nullptr,bool end=false);
 SidSliceDeleteTarget sidCommittedBoundaryTarget(double anchor);
 juce::String setSidSliceBoundary(bool end,double seconds,double anchor,const SidSliceDeleteTarget* target=nullptr);
 double sidSliceBoundary(bool end,double anchor);
 juce::String setSidSliceEditMode(int mode,bool keepPosition=false);
 struct SidSliceUiSnapshot {SidSliceDeleteTarget boundary{};int mode=0,number=0;unsigned chips=0;bool mix=false;SidMixSnapshot values{};std::array<int,sidPlayerParameters.size()> curves{};std::array<bool,sidPlayerParameters.size()> automated{};};
 SidSliceUiSnapshot sidSliceUiSnapshot();
 bool setSidSliceEditValue(size_t i,float value,bool curve);
 bool clearSidSliceLane(size_t i,bool curve=false);
 juce::String rewindSidSong();
 juce::String jumpSidSliceBoundary(bool end);
 SidSliceDeleteTarget sidSliceDeleteTarget(bool atPlayhead=false);
 SidSliceDeleteTarget sidSliceRangeTarget(double anchor,bool end);
 juce::String editSidSliceRange(SidSliceDeleteTarget target,double start,double end,double anchor);
 juce::String splitSidSlice();
 juce::String sidSliceInformation();
 juce::String extendSidSliceSelection(int direction);
 juce::String mergeSidSlices();
 juce::String deleteSidSlice(SidSliceDeleteTarget target);
 juce::String deleteSidMixSlice(SidSliceDeleteTarget target);
 juce::String deleteSidSliceContent(SidSliceDeleteTarget target,SidSliceContent mode);
 juce::String copySidSelection();
 juce::String copySidSlice(bool cut);
 juce::String pasteSidSlice();
 juce::String copySidSliceSettings();
 juce::String pasteSidSliceSettings();
 juce::String renameSidMix(int row,const juce::String& name);
 juce::String toggleFragmentLoop();
 juce::String navigateCaptureRegion(int direction,bool nearest=false);
 bool captureReady();
 juce::String captureFragment();
 juce::String takeCaptureMessage(bool* captured=nullptr);
 bool fragmentCaptureInProgress() const noexcept {return fragmentCaptureBusy.load();}
 std::atomic<int> sidPlaylistRevision{0};
 std::atomic<bool> sidPlaylistSaveFailed{false};
 std::atomic<int> sidDurationMs{-1},sidStartMs{0};
 std::atomic<double> sidCapturedSeconds{-1.};
 std::atomic<double> sidCurrentBpm{120.};
 std::atomic<double> fragmentCalibrationBpm{120.};
 std::array<std::atomic<int>,3> sidNavigationPending{};
 std::atomic<bool> sidMode{false};
 bool songTransportBlocksSid() const noexcept {return (songTransportLock.load() || songPlaybackStatus.load()!=0 || songRequested.load()>0);}
 bool sidTransportBlocksSong() const noexcept {return sidTransportEngaged.load() || sidCommand.load()==1 || sidCommand.load()==2;}
 void setNativeSidPlaying(bool playing) noexcept {if(songTransportBlocksSid())return;sidAdvance.store(false);sidCommand.store(playing?1:2);}
 bool sidTransportPlaying() const noexcept {const int cmd=sidCommand.load();return cmd==1||(cmd==0&&sidPlaying.load());}
 int seekNativeSid(int deltaMs,bool rememberScrub=true,bool absolute=false);
 juce::String jumpNativeSid(double seconds);
 double sidTransportPosition();
 bool seekMixExactBoundaryLocked(double frame) noexcept;
 int seekSidSlice(int deltaMs);
 double pauseSidPlayer(); // freezes at the actual or pending source position
 bool stopSidPlayer(); // true when returning to the manual scrub point
 void stopNativeSid() noexcept {sidAdvance.store(false);sidCommand.store(3);}
 std::atomic<bool> sidActive{false},sidPlaying{false},sidError{false};
 std::array<std::atomic<float>*,oplSynthDefs.size()> oplSynthValues{};
 OplMidiSynth oplSynth;
 juce::MidiBuffer oplMidiBuffer,oplOtherMidi;
 std::atomic<bool> sidHasOpl{false};
 std::atomic<unsigned> sidSong{1},sidSongs{1},sidChipCount{1};
 float sidWorkingValue(size_t i) const noexcept {return sidLocked.load()&&sidIsSongSetting(i)?sidLockedMix[i].load(std::memory_order_relaxed):(sidParams[i]?sidParams[i]->load(std::memory_order_relaxed):sidPlayerParameters[i].initial);}
 float sidValue(size_t i) const noexcept {return sidAuditionValue(i,sidWorkingValue(i),sidComparingOriginal());}
 void setSidValue(size_t i,float value){if((sidEntryLocked()||sidComparingOriginal())&&sidIsSongSetting(i))return;if(i==sidTriggerIndex&&value>0&&songTransportBlocksSid())value=0;if(auto* p=state.getParameter(sidPlayerParameters[i].id)){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();}}
#else
 bool sidTransportBlocksSong() const noexcept {return false;}
 std::atomic<int> fragmentSelected{0},fragmentRevision{0},fragmentChannel{5},fragmentStatus{0};
 bool fragmentSynthMode()const noexcept{return false;}
 bool hasMappedFragments()const noexcept{return false;}
 unsigned fragmentChipCount()const noexcept{return 1;}
 int fragmentCount()const noexcept{return 0;} juce::String fragmentLabel(int)const{return {};}
 std::array<int,3> fragmentMapping(int)const{return {60,60,60};} bool setFragmentMapping(int,int,int,int){return false;}
 void removeFragment(int){} bool copyFragment(int){return false;} int pasteFragment(){return -1;} double fragmentCursor(int)const noexcept{return 0.;} void seekFragmentPreview(int,double,double=-1.,double=-1.,double=-1.,double=-1.){} std::array<double,2> fragmentLoopRange(int,bool)const noexcept{return {0.,1.};} std::array<double,2> fragmentBounds(int,bool)const noexcept{return {0.,1.};} int fragmentSubsliceNumber(int)const noexcept{return 0;} int fragmentSubsliceCount(int)const noexcept{return 0;} bool fragmentSubsliceMark(int,bool,double,bool){return false;} bool fragmentSubsliceNavigate(int,int){return false;} bool fragmentSubsliceRecall(int){return false;} bool fragmentSubsliceErase(int){return false;} bool fragmentSubsliceArrange(int,int,double){return false;} float fragmentSubsliceValue(int,int)const noexcept{return 0.f;} bool setFragmentSubsliceValue(int,double,int,bool=false){return false;} void stopFragmentPreview()noexcept{} void previewFragment(int,int=0){} void setFragmentValue(int,float){}
#endif
private:
 std::atomic<std::shared_ptr<const DigiBank>> digiBank{std::make_shared<const DigiBank>()};
 mutable std::mutex digiBankMutex;
 DigiSampler digiSampler;
 std::atomic<unsigned> digiEpoch{0};unsigned digiAudioEpoch=0;
 std::atomic<bool> digiHasSamples{false};
 juce::ValueTree serializeDigiBank() const;
 void restoreDigiBank(juce::ValueTree);
 void renderDigiBlock(juce::AudioBuffer<float>&,const juce::MidiBuffer&,bool* auxiliaryRenderNeeded=nullptr);
 bool digiConsumes(const juce::MidiMessage&)const noexcept;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 struct DigiJob {juce::File file;unsigned song=0,epoch=0;int seconds=180;};
 std::mutex digiJobMutex;std::condition_variable digiJobWake;
 std::vector<DigiJob> digiJobs;std::thread digiWorker;
 std::atomic<bool> digiExit{false};

 void digiWorkerLoop();
#endif
#if defined(BISCOT_NATIVE_SID_PLAYER)
 using FragmentBank=std::vector<std::shared_ptr<const SidFragment>>;
 std::atomic<std::shared_ptr<const FragmentBank>> fragmentBank{std::make_shared<const FragmentBank>()};
 std::mutex fragmentBankMutex;
 std::shared_ptr<const SidFragment> fragmentClipboard;
 std::optional<FragmentSubsliceClip> fragmentSubsliceClipboard;
 juce::ValueTree serializeFragments() const;
 void restoreFragments(juce::ValueTree);
 std::thread fragmentWorker,fragmentCaptureWorker,fragmentSynthWorker;
 std::atomic<float>* fragmentSynthModeParam=nullptr;
 std::shared_ptr<const SidFragment> fragmentSynthAudioSource;
 std::mutex fragmentSynthMutex;
 std::unique_ptr<PreparedSidFragment> fragmentSynthEngine;
 std::shared_ptr<const SidFragment> fragmentSynthPreparedSource;
 double fragmentSynthPreparedRate=0.;
 struct MappedFragmentReady {int slot=-1;double rate=0.;std::shared_ptr<const SidFragment> source;std::shared_ptr<PreparedSidFragment> engine;};
 std::vector<MappedFragmentReady> mappedFragmentReady; // guarded by fragmentEngineMutex
 bool startPreparedMappedFragment(int slot,int note,const std::shared_ptr<const SidFragment>& source) noexcept;
 SidHeldStack fragmentSynthKeys;
 SidFragmentArp fragmentSynthArp;
 int fragmentSynthNote=-1,fragmentSynthSlot=-1;
 bool fragmentSynthPedal=false,fragmentSynthStart=false,fragmentSynthRunning=false;
 float fragmentSynthVelocity=1.f,fragmentSynthBend=0.f;
 double fragmentSynthPitch=60.,fragmentSynthGlideLeft=0.;
 SidAmpEnvelope fragmentSynthEnv;
 // A same-rate host reconfiguration or tempo-map chase is not a MIDI trigger.
 double fragmentHostTempo=120.;
 int64_t fragmentHostNextSample=0;
 bool fragmentHostWasPlaying=false,fragmentHostSampleKnown=false;
 bool fragmentHostReprepared=false,fragmentHostTempoChase=false;
 void fragmentSynthWorkerLoop();
 void resetFragmentSynth() noexcept;
 void renderFragmentSynth(juce::AudioBuffer<float>&,const juce::MidiBuffer&);
 std::atomic<bool> fragmentCaptureBusy{false},fragmentCaptureExit{false};
 std::atomic<unsigned> fragmentCaptureEpoch{0};
 std::mutex fragmentCaptureMessageMutex;juce::String fragmentCaptureMessage;bool fragmentCaptureSucceeded=false;
 juce::ValueTree completedRegionEntry;std::vector<std::pair<double,double>> completedRegionRanges;std::vector<SidTracePtr> completedRegionTraces;unsigned completedRegionEpoch=0;
 std::atomic<bool> fragmentExit{false};
 // One latest-wins request. Encodes monotonically increasing generation, slot and note.
 std::atomic<uint64_t> fragmentRequest{0};
 std::atomic<int> fragmentCursorSlot{-1};
 std::atomic<double> fragmentCursorPosition{-1.},fragmentResumeAnchor{-1.},fragmentPreviewAt{-1.},fragmentPreviewRangeStart{-1.},fragmentPreviewRangeEnd{-1.},fragmentPreviewLoopStart{-1.},fragmentPreviewLoopEnd{-1.};
 // Worker and audio callback access these only with fragmentEngineMutex.
 double fragmentEngineRangeStart=-1.,fragmentEngineRangeEnd=-1.;
 std::atomic<int> fragmentPlayingNote{-1};
 std::atomic<bool> fragmentHeld{false},fragmentOneShot{false};
 std::atomic<float> fragmentVelocity{1};
 std::mutex fragmentEngineMutex;
 std::shared_ptr<PreparedSidFragment> fragmentEngine;
 std::shared_ptr<const SidFragment> fragmentPlaying;
 uint64_t fragmentEngineRequest=0;
 SidAmpEnvelope fragmentEnv;
 bool fragmentReleased=false;
 void requestFragment(int,int,bool wake=true) noexcept;
 void fragmentWorkerLoop();
 void renderFragmentBlock(juce::AudioBuffer<float>&,const juce::MidiBuffer&,bool* auxiliaryRenderNeeded=nullptr);
 bool fragmentConsumes(const juce::MidiMessage&)const noexcept;
 SidSliceClipboard sidSettingsClipboard; // separate settings-only clipboard, guarded by sidMutex
 SidCaptureRegions captureRegions; // source timeline, guarded by sidMutex
 SidPreparedSliceBank sidPreparedSliceBank; // bounded RAM cache, guarded by sidMutex
 // Clipboard stores a self-contained synthetic source, separate from the synth fragment bank.
 std::mutex sidSliceCopyMutex;
 std::shared_ptr<const SidPlaylistClip> sidCopiedSlice;
 juce::String sidCopiedSliceTitle,sidSliceCopyMessage;
 std::thread sidSliceCopyWorker;
 std::atomic<bool> sidSliceCopyBusy{false},sidSliceCopyExit{false};
 bool sidClipboardIsSlice=false; // message thread, sidLibraryMutex
 std::atomic<bool> sidRegionsDirty{false},sidRegionsRecallDirty{false};
 void seekCaptureStartLocked(bool prepareTraceFirst=true);
 void cancelLiveCaptureLocked();
 void dropPlayerTraceLocked();
 std::unique_ptr<SidTraceRecorder> liveCapture;
 std::unique_ptr<MultiSidTraceSession> playerTrace;
 // One reusable prepared register source, independent of the persistent fragment library.
 std::unique_ptr<MultiSidTraceSession> sidPreparedLoop;
 SidLoopKey sidPreparedLoopKey{},sidActiveLoopKey{},sidLoopRequestedKey{},sidFailedLoopKey{};
 bool sidTraceSeekFresh=false;
 std::unique_ptr<SidTraceScrubCache> sidTraceScrubCache=std::make_unique<SidTraceScrubCache>();
 bool prepareSidTraceScrubLocked(const SidLoopKey&,double clock,double tempo);
 void retainSidSlicePositionLocked(double anchor);
 SidLoopKey sidLoopKeyLocked() const noexcept;
 bool activatePreparedLoopLocked(double nativePosition);
 void resetPlayerLoopLocked(double start);
 void requestSidSliceSeekLocked(std::int64_t target);
 void serviceSidTraceSeekLocked(const SidLoopKey& key);
 SidTracePtr playerTraceData;
 double sidNativePosition=0;
 bool sidNativeNeedsRestart=false;
 std::atomic<bool> sidLocked{false},sidOriginalAudition{false},sidGridEditing{false};
 std::array<std::atomic<float>,sidPlayerParameters.size()> sidLockedMix{};
 std::atomic<std::int64_t> sidPauseAfterMs{0};
 std::int64_t sidIntroMs=0,sidIntroFrames=0; // sidMutex; resume never reloads intro
 SidSongFade sidSongFade{}; // sidMutex
 bool sidTailStarted=false;
 int sidFxDrainFrames=0;
 std::int64_t sidPauseFrames=0; // guarded by sidMutex
 std::atomic<int> sidLoadedRow{-1}; // published after session and mix recall
 void stripLegacySidMapping();
 double sidCursorSecondsLocked() const noexcept;
 bool storeSidRegions(bool rememberSelection=true);
 bool flushCompletedSidRegions();
 void restoreSidRegionsLocked(juce::ValueTree);
 void applySidEntryLock(juce::ValueTree);
 mutable std::recursive_mutex sidLibraryMutex; // Non-audio playlist, disk and state operations.
 mutable std::mutex sidMutex;
 std::atomic<bool> sidAdvance{false};
 std::atomic<bool> sidAdvanceOwned{false};
 double sidRendered=0;
 std::atomic<std::int64_t> sidSeekTarget{-1}; // writes guarded by sidMutex; lock policy reads atomically
 bool sidPreparingStart=false; // idle pre-positioning or ready at Start; guarded by sidMutex
 void prepareSidStartLocked();
 void serviceSidSeek();
 void sidSeekLoop();
 std::condition_variable sidSeekWake;
 std::thread sidSeekWorker;
 std::atomic<bool> sidSeekExit{false};
 std::uint64_t sidCheckpointGeneration=1; // guarded by sidMutex
 SidSnapshotIndex<SidNativeSession> sidSnapshotIndex; // persistent compact RAM index, worker only
 SidSeekKey sidSnapshotFailedKey{}; // worker only
 SidSeekCache<SidNativeSession> sidCheckpoints; // exclusively owned by sidSeekWorker
 SidSeekHistory<SidNativeSession> sidHistory; // long-range anchors, same worker
 double historyStride=0.; // worker-owned
 SidSeekKey sidCheckpointKey() const noexcept;
 SidSeekKey sidCheckpointKey(bool original) const noexcept;
 SidPlayerPitchMemo sidPlayerPitchMemo{}; // pure conversion cache, guarded by sidMutex
 void applySidRenderControls(const SidMixSnapshot* mix=nullptr);
 std::unique_ptr<SidDatabase> sidLengths;
 juce::Time sidLengthsModified;
 juce::File sidLengthsSource;
 juce::String sidHvscLengthVersion;
 void timerCallback() override;
 void restoreSidPlaylist();
 int lookupSidDuration(const std::string&,unsigned,int embeddedLength=-1);
 void prepareHvscDurationDatabase();
 void refreshSidLengths(int firstAdded,const std::vector<int>* embeddedLengths);
 int lookupHvscDuration(const std::string&,unsigned);
 SidPersonalLengths personalSidLengths;
 void readPersonalSidLengths();
 bool writePersonalSidLengths();
 void expandSidPlaylistRows(juce::ValueTree);
 bool cacheSidEntryLengths(juce::ValueTree, bool refreshExisting=false,int embeddedHint=-2);
 void updateSidDuration();
 std::string sidCurrentHash,sidCurrentTraceHash;
 struct SidMetadataCache;
 std::unique_ptr<SidMetadataCache> sidMetadataCache; // UI-only, never used by processBlock.
 std::uint64_t sidFxCapturedRevision=0;
 void captureSidFx();
 void restoreSidFx(juce::ValueTree,juce::ValueTree={});
 bool captureSidMix(bool includeFx=true);
 void restoreSidMix(juce::ValueTree);
 std::atomic<bool> sidMixSwitching{false};
 juce::ValueTree sidPlaylistTree() const;
 juce::ValueTree sidTabsTree();
 juce::ValueTree sidPlaylistTabTree(int index) const;
 void parkSidPlaylist();
 void rememberSavedSidPlaylist();
 std::vector<std::pair<juce::ValueTree,juce::ValueTree>> sidSavedPlaylists;
 std::vector<juce::ValueTree> sidLoopPlaylists; // runtime identity, never serialized
 juce::ValueTree sidRepeatEntry;
 std::atomic<bool> sidSongRepeat{false},sidPlaylistRepeat{false};
 juce::ValueTree sidPlaylistSongClipboard; // independent snapshot, per instance
 static juce::File copySidToLibrary(const juce::MemoryBlock&,const juce::String&);

 juce::String installSidSession(std::unique_ptr<SidNativeSession>,const juce::String&,const std::string&,int,double,double,bool);
 std::unique_ptr<SidNativeSession> sidSession;
 bool sidWasActive=false;
 std::array<std::atomic<float>*,sidPlayerParameters.size()> sidParams{};
 std::atomic<int> sidCommand{0};
 std::atomic<bool> songTransportLock{false};
 std::atomic<bool> sidTransportEngaged{false}; // manual or automated Play/Pause, independent of panel
 std::atomic<int> rejectedSongTransport{0},rejectedSidTransport{0};
 int sidTriggerLast=0;
 std::array<int,3> sidNavigationLast{{1,1,1}};
 bool sidHostWasPlaying=false,sidTriggerOwns=false,sidStopped=true;
 TrackerSongFxCore sidDelay;
 std::atomic<double> sidHostRate{44100.};
#endif
 std::unique_ptr<BiscotReaperHostExtension> reaperHostExtension;
 static juce::AudioProcessorValueTreeState::ParameterLayout createLayout(bool synthOnly);
 bool synthOnlyEngine=false;
 std::unique_ptr<BiscotProcessor> dualEngine;
 std::array<std::atomic<float>*,dualControls.size()> dualControlValues{};
 std::array<std::atomic<float>*,370> dualSecondValues{};
 inline static thread_local const BiscotProcessor* dualRenderOwner=nullptr;
 int dualRenderMode=0;
 bool dualRenderMaster=true;
 bool dualRuntimeActive=false;
 std::array<int,4> dualLastRouting{{-1,-1,-1,-1}};
 DualSidChord dualChord;
 void prepareSynthEngine(double sr);
 void resetDualRuntime() noexcept;
 void renderDualSynth(juce::AudioBuffer<float>&,const juce::MidiBuffer&,double bpm,bool playing);
 bool dualTrackerMidi(const juce::MidiBuffer&) const noexcept;
 struct Voice {
  int note=-1,channel=1;bool gate=false;
  double phase=0,oldPhase=0,noteSmooth=-1,arpPhase=0,trackerFine=0;
  float vel=1.f,bend=0.f,drift=0.f,oscPrev=0.f,arpPitch=0.f;
  uint32_t noiseSeed=0x12345678u;
  uint64_t cleanNoiseSeed=1234567, sidNoiseSeed=5930003;
  // Independent clocks: the legacy clean-noise generator steps four times
  // per oscillator cycle, while SID noise clocks on bit 19 rises (16/cycle).
  // Keeping them separate preserves the clean-noise sound and old presets.
  double noiseClock=0,cleanNoiseClock=0;
  float noise=0.f,cleanNoiseValue=0.f,sidNoiseValue=0.f;
  SidAmpEnvelope amp,mod;
  SidPingPongPan pingPongPan;
  SidEventPan eventPan;
  bool pedalLatched=false;int pedalChannel=1;
  int arpStep=0;bool arpGoingUp=true;
  SidQuantizedArp quantizedArp{};
 };
 using Lfo = SidLfoCore;
 std::array<Voice,3> voices{};
 float nextEventPanDirection=1.f;
 float noiseCharacterLast=-1.f; // Reblend cached noise immediately on automation.
 std::atomic<std::shared_ptr<const TrackerPlayablePattern>> trackerPlayable{};
 std::atomic<std::shared_ptr<const TrackerPlayableSong>> songPlayable{};
 std::atomic<std::shared_ptr<const TrackerPlayableSong>> songPreviewPlayable{};
 std::atomic<std::shared_ptr<const TrackerSongChainMap>> songLibraryChainMap{};
 std::atomic<int> songLibraryPreviewDivisions{0}; // 0: full natural duration
 bool songLibraryPreviewRunning=false; // audio-thread only
 double songLibraryPreviewSamplesLeft=-1.; // audio-thread only
 std::atomic<std::shared_ptr<const TrackerSongChainMap>> songChainMap{};
 std::atomic<std::shared_ptr<const TrackerSongMidiMap>> songMidiMap{};
 int songMidiTriggerNote=-1;
 // Dedicated host Song automation parameters keep their legacy parameter order.
 std::atomic<float>* hostSongTriggerParameter=nullptr;
 std::atomic<float>* hostSongTransportParameter=nullptr;
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 std::atomic<float>* dawTransportParameter=nullptr;
 std::atomic<bool> dawNativeProject{false},dawNativeWanted{false},dawNativeIssued{false};
 std::atomic<uint32_t> dawNativeEpoch{0},dawNativeHandledEpoch{0};
 void serviceDawNativeTransport();
#endif

 int hostSongLastSelection=-1,hostSongLastTransport=-1,hostSongPending=-1;
 bool hostSongPlaying=false,hostSongPaused=false,hostTransportLastPlaying=false;
 std::shared_ptr<const TrackerPlayableSong> songPlaybackSnapshot;
 std::shared_ptr<const TrackerSongChainMap> songChainSnapshot;
 std::atomic<int> songPlayingNumber{-1};
 std::atomic<int> songRequested{0}; // positive start row+1, -1 stop, -2 pause
 TrackerSongTransport songTransport{};
 bool songMixActive=false;
 bool songFxModeActive=false;
 std::array<TrackerSongFxCore,3> songFx{};
 std::array<float,3> songMixer{{1.f,1.f,1.f}};
 // UI -> audio mixer changes: one acquire/release handoff per audio block,
 // never access editable SongBank from renderOne().
 std::array<std::atomic<float>,3> songPendingMixer{};
 std::atomic<int> songPendingMixerSong{-1};
 std::atomic<int> songPendingEndSong{-1};
 std::atomic<int> songPendingEndValue{-1};
 std::atomic<unsigned int> songMixerRevision{0};
 unsigned int songMixerLastRevision=0;
 int songFilterOwner=1, songFilterPreference=1;
 std::array<int,3> songLfoPreferences{{1,1,1}};
 int songFilterMask=7;
 std::array<int,3> songLfoOwners{{1,1,1}};
 std::array<int,3> songActiveNotes{{-1,-1,-1}};
 std::array<std::array<int,15>,3> songActiveSubs{};
 std::array<int,3> songActiveSubCount{};
 std::array<std::array<int,128>,3> songCurveNext{};
 void songReleaseLane(int lane) noexcept;
 void songApplyRowFx(int lane,const TrackerSongRowFx& fx) noexcept;
 void songResolveResources(const TrackerSongTick& tick) noexcept;
 void songBegin(const std::shared_ptr<const TrackerPlayableSong>& playable,int startRow) noexcept;
 bool songChainNext() noexcept;
 void songApplyStep(int lane,const TrackerSongLaneTick& event) noexcept;
 void songRunCurves(int lane,const TrackerSongClip& clip,int step) noexcept;
 int songMapSlider(int synthIndex,int lane,const TrackerSongClip& clip) const noexcept;
 void songStopAudio(bool pause) noexcept;
 std::atomic<std::shared_ptr<const TrackerMidiMap>> trackerMidiMap{};
 TrackerMidiInputQueue trackerMidiQueue{};
 int trackerMidiTriggerNote=-1;
 bool trackerReleaseArpActive=false;
 double trackerReleaseSamplesRemaining=0,trackerReleaseStepRemain=0,trackerReleaseStepSamples=0;
 int trackerReleaseStep=0,trackerReleaseLastNote=-1;double trackerReleaseTranspose=0;
 void trackerReleaseArpTick() noexcept;
 bool handleTrackerExternalMidi(const juce::MidiMessage&) noexcept;
 std::shared_ptr<const TrackerPlayablePattern> trackerPlaybackSnapshot; // pinned while audio transport is active
 std::atomic<int> trackerRequested{0}; // +3073..4096: isolated library preview
 std::atomic<std::shared_ptr<const TrackerPlayablePattern>> trackerLibraryPlayable{};
 std::atomic<int> trackerLibraryPreviewSteps{0}; // 0: full Pattern, including all repeats
 std::array<TrackerPolyGateState,3> trackerPolyPreview{};
 std::array<int,3> trackerPolyPreviewNotes{-1,-1,-1};
 std::atomic<unsigned> trackerPolyPreviewMask{0};
 void trackerReleaseMono() noexcept;
 void trackerSyncPolyPreview() noexcept;
 void trackerPreviewValue(const TrackerPlayableRow&,int,float) noexcept;
 TrackerPatternTransport trackerTransport{}; // audio thread only
 // MIDI-instrument transport is separate from the editor and Song transports.
 std::atomic<std::shared_ptr<const SoundTrackerBank>> soundTrackerBank{};
 std::array<SoundTrackerLane,3> soundTrackerLanes{};
 // A chord uses physical oscillators; their underlying logical Pattern/MIDI
 // state keeps advancing independently. Only the audible layer is overridden.
 unsigned soundPolyMask=0,soundPolySources=0;
 bool soundPolyBypass=false,soundPolyDirty=false;
 uint64_t soundPolyClock=0;
 std::array<int,3> soundPolyOwner{-1,-1,-1};
 std::array<Voice,3> soundPolyBaseVoice{};
 std::array<SidSeqMemory,3> soundPolyBaseSeq{};
 std::array<int,3> soundPolyBaseReleaseCount{};
 std::array<bool,trackerSynthSlots> soundPolyParamMask{};
 std::array<float,trackerSynthSlots> soundPolyParamValues{};
 void syncSoundTrackerPoly() noexcept;
 void clearSoundTrackerPoly() noexcept;
 void onMidiBase(const juce::MidiMessage&);
 std::array<int,370> soundTrackerOverrideOwner{}; // -1 none
 std::array<int,4> soundTrackerOwners{}; // zero-based Filter, LFO1/2/3
 void resolveSoundTrackerResources(bool preserveTail=true) noexcept;
 int soundTrackerActiveMode=0; // per engine: 0 off, 1 Single, 2 Dual
 BiscotProcessor* soundTrackerParent=nullptr;
 float soundTrackerControl(int id,int op=0) const noexcept {
  const auto* owner=soundTrackerParent?soundTrackerParent:this;
  return owner->param(soundTrackerOpId(id,soundTrackerParent!=nullptr,op));
 }
 bool soundTrackerEnabled(int op) const noexcept {
  const auto* owner=soundTrackerParent?soundTrackerParent:this;
  return owner->param(soundTrackerEnableId(soundTrackerParent!=nullptr,op))>.5f;
 }
 bool soundTrackerRunning() const noexcept {for(const auto& lane:soundTrackerLanes)if(lane.clock.transport.running)return true;return false;}
 int activeSoundTrackerModes() const noexcept {return soundTrackerActiveMode|(dualEngine&&dualEngine->soundTrackerActiveMode?4:0);}
 bool anySoundTrackerActive() const noexcept {return activeSoundTrackerModes()!=0;}
 bool soundTrackerVoice=false,soundTrackerKeepOverrides=false;
 int soundTrackerInternalMode=0;
 std::array<float,3> soundTrackerPitchSmooth{};
 inline static thread_local const BiscotProcessor* soundTrackerRenderOwner=nullptr;
 int requestedSoundTrackerMode() const noexcept;
 void prepareSoundTrackerMode(int mode);
 void clearSoundTracker() noexcept;
 void clearSoundTrackerEngine() noexcept;
 void releaseSoundTrackerNotes(int op) noexcept;
 void stopSoundTrackerPhrase(int op) noexcept;
 void startSoundTrackerPhrase(int op);
 void clearSoundTrackerLaneOverrides(int op) noexcept;
 void setSoundTrackerPitch(bool immediate) noexcept;
 void setSoundTrackerLanePitch(int op,bool immediate) noexcept;
 void updateSoundTrackerFilterKey() noexcept;
 void applySoundTrackerValue(int op,int index,float value) noexcept;
 void tickSoundTracker(double hostBpm);
 void tickSoundTrackerLane(int op,double hostBpm);
 bool handleSoundTrackerMidi(const juce::MidiMessage&);
 void advanceSoundTrackerPitch() noexcept;
 template<class F> void withSoundTrackerContext(F&& f){
  const auto* oldDual=dualRenderOwner;const auto* oldSound=soundTrackerRenderOwner;
  dualRenderOwner=soundTrackerActiveMode==2?this:nullptr;soundTrackerRenderOwner=this;f(*this);
  dualRenderOwner=oldDual;soundTrackerRenderOwner=oldSound;
 }
 std::array<std::atomic<float>,370> trackerOverrideValues{};
 std::array<std::atomic<bool>,370> trackerOverrideMask{};
 std::atomic<bool> trackerOverridesEnabled{false};
 void trackerSetOverride(int index,float value) noexcept;
 void trackerClearOverrides() noexcept;
 void trackerApplyStep(const TrackerPlayableRow& row,double transpose,double stepSamples);
 void trackerRunCurveEvents(const TrackerPlayableRow& row) noexcept;
 std::array<int,128> trackerCurveNextSegments{};
 void trackerReleaseNote() noexcept;
 SidMidiNoteState heldNotes;
 std::array<SidSeqMemory,3> sidSeq{};
 SidArpSustain sustainedArp;
 int filterKeyNote=60;
 std::array<Lfo,3> lfos{};
 SidAmpEnvelope filterEnvelope;
 std::array<bool,16> pedalDown{};
 std::array<SidLiveFilterCore,2> filters{};
 std::array<SidLiveFilterCore::CoefficientCache,2> liveFilterCoefficients{};
 std::array<SidLiveTuningMemo,3> livePitchMemo{},liveNoisePitchMemo{};
 std::array<SidResidPulseTables::LiveCache,3> livePulseCaches{};
 std::array<SidExactMemo<float,1>,3> liveGainMemo{};
 std::array<SidExactMemo<double,2>,3> livePortamentoMemo{};
 std::array<unsigned,2> lastFilterEngine{99,99};
 std::array<SidResidFilter,2> residFilters{};
 std::shared_ptr<const SidWaveCore> liveWaveTables;
 SidIdleSleep idleSleep{};
 std::array<bool,3> lfoUsedCached{};
 // Mix L/R and the four optional stereo stems use independent JSFX output circuits.
 std::array<SidOutputStage,14> outputStages{};
 std::array<int,4> lastSynthRoutes{{-1,-1,-1,-1}};
 bool lastSynthLegacy=false;
 std::array<std::atomic<float>*,370> parameters{};
 std::array<std::array<std::uint64_t,128>,16> pressed{};
 std::array<std::array<unsigned int,128>,16> pressedCounts{};
 std::uint64_t nextPress=0;
 std::array<std::array<int,640>,3> arpPools{};
 std::array<int,3> arpPoolCounts{};
 SidArpPoolCache arpPoolCache{};
 // Last live pool continues through the natural envelope release tail.
 std::array<std::array<int,640>,3> arpReleasePools{};
 std::array<int,3> arpReleaseCounts{};
 // Chord Op1 Controls shares only ADSR, Portamento, Sustain Pedal,
 // Level and PWM. Other sources (waves, pitch, pan, LFO, etc.) stay independent.
 bool chordMaster() const noexcept {if(soundTrackerRenderOwner==this)return false;const int mode=(int)param(3);return dualRenderOwner==this?dualChordSharing(mode,dualRenderMaster):chordMasterEnabled(mode,param(230)>0.5f);}
 float opSharedParam(int base,int op) const noexcept {return param(base+((op==0||chordMaster())?0:op));}
 bool opPedalEnabled(int op) const noexcept {return opSharedParam(227,op)>0.5f;}
 void rebuildArpPools(bool captureRelease=false);
 void refreshArpPoolsIfNeeded();
 SidArpPoolSettings currentArpPoolSettings() const noexcept;
 double sampleRateHz=44100.,tempoBpm=120.;bool lastPlaying=false;
 void noteOn(int,int,int,bool,bool);
 void noteOff(int,int);
 void triggerFilterAndLfos(int,bool,int);
 void onMidi(const juce::MidiMessage&);
 void releasePedalLatches();
 // Dispatch once per sample, outside the oscillator/LFO/filter parameter reads.
 // True means Main only: auxiliary scratch is not an output and need not be written.
 bool renderSynthSample(float&,float&,std::array<float,12>&);
 template<SynthParamPath Path> float renderParam(int i) const noexcept {
  if constexpr(Path==SynthParamPath::generic){
   const float value=param(i);
   return soundTrackerVoice&&i>=25&&i<=27?value+soundTrackerPitchSmooth[size_t(i-25)]:value;
  }
  else if constexpr(soundTrackerParamPath<Path>)return readSoundTrackerSynthParam<Path>(parameters,
   trackerOverridesEnabled,trackerOverrideMask,trackerOverrideValues,i,soundTrackerInternalMode,soundTrackerPitchSmooth);
  else return readLiveSynthParam<Path>(parameters,i,dualRenderMode);
 }
 template<SynthParamPath Path> bool renderOne(float&,float&,std::array<float,12>&);
 void advanceIdleLfos(int samples) noexcept;
 void enterColdIdle() noexcept;
 template<SynthParamPath Path> float processFilter(float,float,int,float);
 template<SynthParamPath Path> std::array<float,2> processFilterPair(const float*,float,float);
 template<SynthParamPath Path> float processLfo(int,const std::array<float,3>&);
 float pulse(double,float,double) const;
 static float polyBlep(double,double);
 static float saturate(float);
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BiscotProcessor)
};
}
