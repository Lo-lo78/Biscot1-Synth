// SPDX-License-Identifier: AGPL-3.0-or-later
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SidPlayerPanel.h"
#include "ShortcutEditorPanel.h"
#include "PlayerPortablePaths.h"
#include "PortableFfmpegInstaller.h"
#include "SidWorkspaceHistory.h"

namespace biscot {
// No alternate backend can be selected, not even by an old settings file.
class SharedWasapiManager final : public juce::AudioDeviceManager {
public:
 void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override {
  if(auto* type=juce::AudioIODeviceType::createAudioIODeviceType_WASAPI(juce::WASAPIDeviceMode::shared))types.add(type);
 }
};
// The shared engine renders its seven exclusive stereo buses. Monitoring folds
// them to the selected stereo device; offline split exports remain unchanged.
class PortableAudio final : public juce::AudioIODeviceCallback {
 BiscotProcessor& processor;
 juce::AudioBuffer<float> scratch;
 juce::MidiBuffer emptyMidi;
 MonitorVolumeRamp monitorRamp;
public:
 explicit PortableAudio(BiscotProcessor& p):processor(p){}
 void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
  const auto rate=device->getCurrentSampleRate();const int block=std::max(1,device->getCurrentBufferSizeSamples());
  processor.setPlayHead(nullptr);auto layout=processor.getBusesLayout();for(int i=0;i<layout.outputBuses.size();++i)layout.outputBuses.getReference(i)=juce::AudioChannelSet::stereo();processor.setBusesLayout(layout);
  monitorRamp.prepare(rate,processor.globalVolume());
  scratch.setSize(14,block);processor.setRateAndBufferSizeDetails(rate,block);processor.setNonRealtime(false);processor.prepareToPlay(rate,block);
 }
 void audioDeviceStopped() override {processor.releaseResources();}
 void audioDeviceIOCallbackWithContext(const float* const*,int,float* const* outputs,int channels,int samples,const juce::AudioIODeviceCallbackContext&) override {
  for(int c=0;c<channels;++c)if(outputs[c])juce::FloatVectorOperations::clear(outputs[c],samples);
  if(scratch.getNumSamples()<=0)return;
  monitorRamp.setTarget(processor.globalVolume());
  for(int offset=0;offset<samples;){const int count=std::min(samples-offset,scratch.getNumSamples());juce::AudioBuffer<float> block(scratch.getArrayOfWritePointers(),14,count);emptyMidi.clear();processor.processBlock(block,emptyMidi);
   for(int i=0;i<count;++i){float l=0.f,r=0.f;for(int bus=0;bus<7;++bus){l+=block.getSample(bus*2,i);r+=block.getSample(bus*2+1,i);}const float gain=monitorRamp.next();l*=gain;r*=gain;if(channels==1){if(outputs[0])outputs[0][offset+i]=(l+r)*.5f;}else if(channels>=2){if(outputs[0])outputs[0][offset+i]=l;if(outputs[1])outputs[1][offset+i]=r;}}
   offset+=count;
  }
 }
};
// Observe only the playlist subtree, not APVTS synth/transport properties.
// A bulk append triggers a single pending capture, not one per added row.
class PortableWorkspaceObserver final : private juce::ValueTree::Listener {
 juce::ValueTree root;
 SidWorkspaceChangeGate gate;
 static bool workspaceNode(const juce::ValueTree& node){return node.hasType("SIDPlaylist")||node.hasType("SIDPlaylistTabs");}
 static bool inWorkspace(juce::ValueTree node){for(;node.isValid();node=node.getParent())if(workspaceNode(node))return true;return false;}
 void structureChanged(const juce::ValueTree& parent,const juce::ValueTree& child){if(!gate.pending()&&(workspaceNode(child)||inWorkspace(parent)))gate.mark();}
 void valueTreePropertyChanged(juce::ValueTree& node,const juce::Identifier& property) override {
  if(gate.pending())return;
  // Playback cursor and editing selection are not musical changes. They are
  // captured on explicit undo/redo and normal session save, not during playback.
  if(node.hasType("SIDPlaylist")&&(property=="selected"||property=="autosave"))return;
  if(node.hasType("SID")&&property=="resumeSeconds")return;
  if(node.hasType("SIDRegions")&&(property=="selected"||property=="recallSlice"||property=="recallMode"||property=="recallLoop"))return;
  if(node.hasType("Region")&&property=="saved")return;
  if(inWorkspace(node))gate.mark();
 }
 void valueTreeChildAdded(juce::ValueTree& parent,juce::ValueTree& child) override {structureChanged(parent,child);}
 void valueTreeChildRemoved(juce::ValueTree& parent,juce::ValueTree& child,int) override {structureChanged(parent,child);}
 void valueTreeChildOrderChanged(juce::ValueTree& parent,int,int) override {if(!gate.pending()&&inWorkspace(parent))gate.mark();}
 void valueTreeRedirected(juce::ValueTree&) override {gate.mark();}
public:
 explicit PortableWorkspaceObserver(juce::ValueTree& tree):root(tree){root.addListener(this);}
 ~PortableWorkspaceObserver() override {root.removeListener(this);}
 bool pending() const noexcept {return gate.pending();}
 bool take() noexcept {return gate.take();}
};
class PlayerContent final : public juce::Component, private juce::Timer {
 BiscotProcessor processor;
 SharedWasapiManager devices;
 PortableAudio audio{processor};
 shortcuts::Settings shortcutsState=shortcuts::Settings::load();
 SidPlayerPanel panel{processor};
 shortcuts::EditorPanel shortcutEditor;
 std::function<void()> quitAction;
 bool audioAttached=false;
 SidWorkspaceHistory<juce::ValueTree> history{24};
 bool restoringHistory=false;
 PortableWorkspaceObserver workspaceChanges{processor.state.state};
 std::uint32_t lastHistoryCapture=0;
 static juce::File sessionFile(){return portableSettings().getChildFile("LastSession.xml");}
 void checkpointHistory(bool explicitBoundary=false,bool force=false){
  if(restoringHistory||panel.bulkImportInProgress())return;
  // The processor timer already flushes ordinary mixer and region changes.
  // Explicit boundaries also flush the active row for consecutive fast edits;
  // hosted FX need a cheap revision check even if no player key was pressed.
  processor.flushPortableWorkspaceChanges(explicitBoundary);
  // Coalesce mouse drags and async edits; this is a rate limit on actual
  // changes, never an instruction to copy an unchanged playlist.
  if(!force&&!workspaceChanges.pending())return;
  const auto now=juce::Time::getMillisecondCounter();
  if(!explicitBoundary&&now-lastHistoryCapture<250)return;
  const bool changed=workspaceChanges.take();
  if(!changed&&!force)return;
  history.checkpoint(processor.snapshotSidWorkspace(),BiscotProcessor::sameSidWorkspaceEdits);
  lastHistoryCapture=juce::Time::getMillisecondCounter();
 }
 void undoRedo(bool redo){
  if(panel.bulkImportInProgress())return;
  checkpointHistory(true,true);const auto* target=history.target(redo);
  if(!target){announceToActiveScreenReader(panel,redo?"Nothing to redo":"Nothing to undo");return;}
  restoringHistory=true;const auto before=history.latest();const auto error=processor.restoreSidWorkspace(*target);
  if(error.isEmpty())history.applied(redo,processor.snapshotSidWorkspace());
  else{processor.restoreSidWorkspace(before);history.refresh(processor.snapshotSidWorkspace());}
  workspaceChanges.take();restoringHistory=false;panel.refreshAfterHistory();
  announceToActiveScreenReader(panel,error.isEmpty()?(redo?"Redo":"Undo"):error);
 }
 juce::String loadSession(){
  const auto path=sessionFile();if(!path.existsAsFile())return {};
  if(path.getSize()>256LL*1024*1024)return "Last session is too large";
  auto xml=juce::XmlDocument::parse(path);if(!xml)return "Cannot read last player session";
  return processor.restoreSidWorkspace(juce::ValueTree::fromXml(*xml),true);
 }
 bool saveSession(){
  auto workspace=processor.snapshotSidWorkspace(true);auto xml=workspace.createXml();if(!xml)return false;
  auto text=xml->toString();if(text.getNumBytesAsUTF8()>256LL*1024*1024)return false;
  return sessionFile().getParentDirectory().createDirectory().wasOk()&&sessionFile().replaceWithText(text);
 }
 std::unique_ptr<PortableFfmpegInstaller> ffmpegSetup;
 juce::Component::SafePointer<PlayerOperationDialog> ffmpegDialog;
 int ffmpegProgress=-2;
 void finishFfmpegDialog(){if(ffmpegDialog){auto* window=ffmpegDialog.getComponent();ffmpegDialog=nullptr;window->exitModalState(1);}}

 void savePreferences(){
  const auto dir=portableSettings();if(dir.createDirectory().failed())return;
  if(auto xml=devices.createStateXml())dir.getChildFile("Audio.xml").replaceWithText(xml->toString());
  juce::XmlElement metro("METRONOME");metro.setAttribute("bpm",processor.sidMetronomeBpm.load());metro.setAttribute("settings",juce::String(static_cast<juce::int64>(processor.sidMetronomeSettings.load())));dir.getChildFile("Metronome.xml").replaceWithText(metro.toString());
 }
 void loadPreferences(){
  processor.sidMetronomeBpm.store(120.);
  if(auto xml=juce::XmlDocument::parse(portableSettings().getChildFile("Metronome.xml"))){const double bpm=xml->getDoubleAttribute("bpm",120.);if(std::isfinite(bpm)&&bpm>=20.&&bpm<=400.)processor.sidMetronomeBpm.store(bpm);const auto packed=static_cast<std::uint64_t>(xml->getStringAttribute("settings").getLargeIntValue());if(SidMetronomeSettings::unpack(packed).valid())processor.sidMetronomeSettings.store(packed);}
 }
 void audioSettings(){
  auto* type=devices.getCurrentDeviceTypeObject();if(!type){auto& types=devices.getAvailableDeviceTypes();if(types.size()>0)type=types[0];}
  if(!type){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Audio Settings","WASAPI Shared is unavailable.");return;}
  type->scanForDevices();const auto outputs=type->getDeviceNames(false);if(outputs.isEmpty()){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Audio Settings","No audio output devices found.");return;}
  auto* dialog=new KeyboardAlertWindow("Audio Settings","WASAPI Shared",juce::MessageBoxIconType::NoIcon,this);
  dialog->addComboBox("device",outputs,"Output device");auto old=devices.getAudioDeviceSetup();const int previous=outputs.indexOf(old.outputDeviceName);dialog->getComboBoxComponent("device")->setSelectedItemIndex(previous>=0?previous:std::max(0,type->getDefaultDeviceIndex(false)));
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<PlayerContent> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,old,outputs](int result){if(!safe||result!=1)return;const int choice=dialog->getComboBoxComponent("device")->getSelectedItemIndex();if(!juce::isPositiveAndBelow(choice,outputs.size()))return;auto setup=old;setup.outputDeviceName=outputs[choice];setup.inputDeviceName=juce::String{};setup.useDefaultInputChannels=true;setup.useDefaultOutputChannels=true;setup.sampleRate=0.;setup.bufferSize=0;auto error=safe->devices.setAudioDeviceSetup(setup,true);if(error.isNotEmpty()){safe->devices.setAudioDeviceSetup(old,true);juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Audio Settings",error);}else safe->savePreferences();}),true);
 }
 void timerCallback() override {
  if(panel.isVisible())panel.refresh();
  if(!panel.bulkImportInProgress())checkpointHistory();
  if(ffmpegSetup && ffmpegSetup->completed.load(std::memory_order_acquire) && !ffmpegSetup->isThreadRunning()){
   const auto error=ffmpegSetup->error;ffmpegSetup.reset();
   finishFfmpegDialog();
   if(error.isEmpty() && portableFfmpegFile().existsAsFile()){processor.signalDownloadComplete();announceToActiveScreenReader(panel,"FFmpeg ready. All audio export formats available.",true);}
   else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"FFmpeg setup",(error.isNotEmpty()?error:juce::String("FFmpeg not available."))+"\nWAV and AIFF remain available. Restart the Player to retry.","OK",this);
  }else if(ffmpegSetup){const int progress=ffmpegSetup->progress.load();if(progress!=ffmpegProgress){const bool speak=ffmpegProgress==-2||progress>=100||progress/10!=ffmpegProgress/10;ffmpegProgress=progress;
    if(ffmpegDialog)ffmpegDialog->updateProgress(progress>=100?-1:progress,progress>=100?juce::String("Verifying and extracting FFmpeg"):progress<0?juce::String("Connecting to FFmpeg server"):"Downloading FFmpeg, "+juce::String(progress)+" percent",speak);
   }}
 }
public:
 explicit PlayerContent(std::function<void()> quit):quitAction(std::move(quit)){
  loadPreferences();processor.enterSidMode();
  auto xml=juce::XmlDocument::parse(portableSettings().getChildFile("Audio.xml"));
  if(xml)xml->setAttribute("deviceType","Windows Audio");
  auto error=devices.initialise(0,2,xml.get(),true);if(error.isNotEmpty())error=devices.initialise(0,2,nullptr,true);
  devices.addAudioCallback(&audio);audioAttached=true;
  const auto sessionError=loadSession();history.reset(processor.snapshotSidWorkspace());workspaceChanges.take();
  panel.onHistoryCheckpoint=[this]{checkpointHistory(true);};panel.onHistoryUndo=[this](bool redo){undoRedo(redo);};
  panel.shortcutSettings=&shortcutsState;panel.onHostClose=[this]{requestQuit();};panel.onAudioSettings=[this]{audioSettings();};
  panel.onShortcutEdit=[this]{panel.setVisible(false);shortcutEditor.open(shortcutsState);};
  shortcutEditor.onSave=[this](const shortcuts::Settings& next){if(!next.save())return false;shortcutsState=next;panel.updateShortcutHints();return true;};
  shortcutEditor.onClose=[this]{shortcutEditor.setVisible(false);panel.activate();};
  addAndMakeVisible(panel);addChildComponent(shortcutEditor);panel.updateShortcutHints();setSize(1100,720);panel.activate();startTimerHz(30);
  if(error.isNotEmpty())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Audio Settings",error);
  if(sessionError.isNotEmpty())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Restore session",sessionError);
 }
 void startFfmpegSetup(){
  if(portableFfmpegFile().existsAsFile()||ffmpegSetup)return;
  ffmpegSetup=std::make_unique<PortableFfmpegInstaller>();
  if(ffmpegSetup->startThread()){
   juce::Component::SafePointer<PlayerContent> safe(this);
   auto* dialog=new PlayerOperationDialog("FFmpeg setup","Downloading FFmpeg",this,[safe]{if(safe&&safe->ffmpegSetup)safe->ffmpegSetup->signalThreadShouldExit();});
   ffmpegDialog=dialog;dialog->enterModalState(true,nullptr,true);
  }
  else{ffmpegSetup.reset();juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"FFmpeg setup","Cannot start download. Restart the Player to retry.");}
 }
 ~PlayerContent() override {stopTimer();if(ffmpegSetup)ffmpegSetup->signalThreadShouldExit();finishFfmpegDialog();savePreferences();if(audioAttached)devices.removeAudioCallback(&audio);devices.closeAudioDevice();}
 void resized() override {panel.setBounds(getLocalBounds());shortcutEditor.setBounds(getLocalBounds());}
 void requestQuit(){
  if(!saveSession()){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Close Biscot1 Player","Cannot save the local session. Free space or check write permissions, then close again.","OK",this);return;}
  quitAction();
 }
};
class PlayerWindow final : public juce::DocumentWindow {
public:
 PlayerWindow():juce::DocumentWindow("Biscot1 Player",juce::Colours::darkgrey,juce::DocumentWindow::allButtons){setUsingNativeTitleBar(true);setResizable(true,true);setContentOwned(new PlayerContent([]{juce::JUCEApplication::getInstance()->quit();}),true);centreWithSize(1100,720);setVisible(true);if(auto* content=dynamic_cast<PlayerContent*>(getContentComponent()))content->startFfmpegSetup();}
 void closeButtonPressed() override {if(auto* content=dynamic_cast<PlayerContent*>(getContentComponent()))content->requestQuit();}
};
class PlayerApplication final : public juce::JUCEApplication {
 std::unique_ptr<PlayerWindow> window;
public:
 const juce::String getApplicationName() override {return "Biscot1 Player";}
 const juce::String getApplicationVersion() override {return "0.99.10 TEST32.01";}
 bool moreThanOneInstanceAllowed() override {return false;}
 void initialise(const juce::String&) override {
  for(const char* path:{"SIDPlayer","SIDPlayer/SID","SIDPlayer/Playlists","SIDPlayer/MultiPlaylists","Settings","VST3","Tools","Audio Export"})if(biscotDataRoot().getChildFile(path).createDirectory().failed()){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Biscot1 Player","The portable folder must be writable. No settings will be redirected to Documents or AppData.");quit();return;}
  window=std::make_unique<PlayerWindow>();
 }
 void shutdown() override {window.reset();}
 void systemRequestedQuit() override {if(window)window->closeButtonPressed();else quit();}
 void anotherInstanceStarted(const juce::String&) override {if(window)window->toFront(true);}
};
}
START_JUCE_APPLICATION(biscot::PlayerApplication)
