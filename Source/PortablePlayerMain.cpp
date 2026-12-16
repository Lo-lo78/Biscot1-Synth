// SPDX-License-Identifier: AGPL-3.0-or-later
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "SidPlayerPanel.h"
#include "ShortcutEditorPanel.h"
#include "PlayerPortablePaths.h"
#include "PortableFfmpegInstaller.h"
#include "SidWorkspaceHistory.h"
#include "PortableWorkspaceObserver.h"
#include "TrackerPatternPanel.h"
#include "TrackerSongPanel.h"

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
class PlayerContent final : public juce::Component, private juce::Timer {
 BiscotProcessor processor;
 SharedWasapiManager devices;
 PortableAudio audio{processor};
 shortcuts::Settings shortcutsState=shortcuts::Settings::load();
 SidPlayerPanel panel{processor};
 std::unique_ptr<TrackerPatternPanel> trackerPanel;
 std::unique_ptr<TrackerSongPanel> songPanel;
 std::unique_ptr<juce::FileChooser> c64TrackerChooser;
 bool lastTrackerWasSong=false;
 static juce::File trackerProjectFile(){return portableSettings().getChildFile("LastC64Project.xml");}
 static bool trackerProperty(const juce::Identifier& id){const auto name=id.toString();return name.startsWith("c64Tracker")||name.startsWith("trackerSong")||name=="trackerLastMode";}
 bool saveTrackerProject(const juce::File& file){
  if(!bool(processor.state.state.getProperty("c64TrackerProjectOpen",false)))return true;
  juce::ValueTree tree("C64Tracker");const auto& state=processor.state.state;
  for(int i=0;i<state.getNumProperties();++i){auto id=state.getPropertyName(i);if(trackerProperty(id))tree.setProperty(id,state.getProperty(id),nullptr);}
  tree.addChild(processor.snapshotTrackerFragments(),-1,nullptr);
  auto xml=tree.createXml();return xml&&file.getParentDirectory().createDirectory().wasOk()&&file.replaceWithText(xml->toString());
 }
 bool loadTrackerProject(const juce::File& file){
  if(!file.existsAsFile()||file.getSize()>64LL*1024*1024)return false;
  auto xml=juce::XmlDocument::parse(file);if(!xml||!xml->hasTagName("C64Tracker"))return false;
  const auto tree=juce::ValueTree::fromXml(*xml);if(!tree.hasProperty("c64TrackerPatterns")||!tree.hasProperty("c64TrackerSongs1"))return false;
  auto& state=processor.state.state;
  for(int i=state.getNumProperties()-1;i>=0;--i){auto id=state.getPropertyName(i);if(trackerProperty(id))state.removeProperty(id,nullptr);}
  for(int i=0;i<tree.getNumProperties();++i){auto id=tree.getPropertyName(i);if(trackerProperty(id))state.setProperty(id,tree.getProperty(id),nullptr);}
  processor.restoreNativeTrackerState(tree);processor.restoreTrackerFragments(tree.getChildWithName("SIDFragments"));if(trackerPanel)trackerPanel->restoreAfterPreset();if(songPanel)songPanel->restoreAfterPreset();state.setProperty("c64TrackerProjectOpen",true,nullptr);return true;
 }
 static juce::File c64DialogLocation(const juce::String& key,const juce::File& fallback){const auto text=portableSettings().getChildFile(key+".txt").loadFileAsString().trim();if(juce::File::isAbsolutePath(text)){juce::File f(text);if(f.exists())return f;}return fallback;}
 static void rememberC64Dialog(const juce::String& key,const juce::File& file){if(portableSettings().createDirectory().wasOk())portableSettings().getChildFile(key+".txt").replaceWithText(file.getFullPathName());}
 void returnToPlayer(){processor.setTrackerNativeMode(false);trackerPanel->setVisible(false);songPanel->setVisible(false);panel.activate();}
 void openTrackerFragment(int source){
  const bool song=songPanel->isVisible();auto restore=[this,song]{if(song)songPanel->restoreNativeFocus();else trackerPanel->restoreNativeFocus();};
  if(processor.fragmentCount()==0){if(song)songPanel->announceLibraryResult("No SID Fragments");else trackerPanel->announceLibraryResult("No SID Fragments");restore();return;}
  processor.stopNativeTracker();if(source>=0&&source/45<processor.fragmentCount())processor.fragmentSelected.store(source/45);
  const unsigned chip=source>=0?unsigned((source%45)/3):0;
  juce::StringArray names,labels;auto ids=std::make_shared<std::vector<int>>();
  auto add=[&](int id,const juce::String& name){ids->push_back(id);labels.add(name);};
  for(int n=0;n<processor.fragmentCount();++n)names.add(processor.fragmentLabel(n));
  add(1007,"Fragment Start");add(1008,"Fragment End");add(1009,"Fragment Tune");add(1010,"Fragment Fine Tune");add(fragmentBeatsId,"Fragment Beats");
  for(size_t p:{sidTempoSyncIndex,sidSourceBpmIndex,sidTempoIndex,sidSpeedIndex})add(fragmentMixBase+int(p),sidPlayerParameters[p].name);
  for(unsigned op=0;op<3;++op){const size_t base=sidVoiceIndex(op);for(size_t offset:{1u,4u,5u,6u,7u,8u}){const auto p=sidChipParameter(base+offset,chip);add(fragmentMixBase+int(p),sidPlayerParameters[p].name);} }
  for(size_t base:{33u,34u,35u,36u,38u}){const auto p=sidChipParameter(base,chip);add(fragmentMixBase+int(p),sidPlayerParameters[p].name);}
  for(unsigned l=0;l<3;++l)for(unsigned f=0;f<31;++f){const int id=fragmentLfoId(l,f,chip);add(id,fragmentLfoDefs[size_t(id-fragmentLfoBase)].name);}
  auto* d=new KeyboardAlertWindow("SID Fragments", "Native tracker fragment controls",juce::MessageBoxIconType::NoIcon,this);
  d->addComboBox("fragment",names,"Fragment");d->addComboBox("parameter",labels,"Parameter");d->addTextEditor("value",{},"Value");
  auto* fragments=d->getComboBoxComponent("fragment");auto* parameter=d->getComboBoxComponent("parameter");
  fragments->setSelectedItemIndex(processor.fragmentSelected.load(),juce::dontSendNotification);parameter->setSelectedItemIndex(0,juce::dontSendNotification);
  auto refresh=[this,d,ids]{const auto n=d->getComboBoxComponent("fragment")->getSelectedItemIndex(),p=d->getComboBoxComponent("parameter")->getSelectedItemIndex();if(n<0||p<0||p>=int(ids->size()))return;processor.fragmentSelected.store(n);d->getTextEditor("value")->setText(juce::String(processor.fragmentValue((*ids)[size_t(p)]),6),false);};
  fragments->onChange=refresh;parameter->onChange=refresh;refresh();
  d->addButton("Apply",1,juce::KeyPress(juce::KeyPress::returnKey));d->addButton("Close",0,juce::KeyPress(juce::KeyPress::escapeKey));d->interceptEscapeFromChildren();
  d->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<PlayerContent>(this),d,ids,song](int result){if(!safe)return;if(result==1){const auto n=d->getComboBoxComponent("fragment")->getSelectedItemIndex(),p=d->getComboBoxComponent("parameter")->getSelectedItemIndex();if(n>=0&&p>=0&&p<int(ids->size())){safe->processor.fragmentSelected.store(n);const auto text=d->getTextEditorContents("value").trim();if(text.isNotEmpty()&&text.containsOnly("0123456789+-.eE"))safe->processor.setFragmentValue((*ids)[size_t(p)],text.getDoubleValue());}}if(song)safe->songPanel->restoreNativeFocus();else safe->trackerPanel->restoreNativeFocus();}),true);
 }
 void projectDialog(bool save){
  const bool song=songPanel->isVisible();
  processor.stopNativeTracker();const auto directory=biscotDataRoot().getChildFile("Tracker Projects");directory.createDirectory();
  auto initial=c64DialogLocation(save?"LastC64ProjectSave":"LastC64ProjectOpen",directory);if(save&&initial.isDirectory())initial=initial.getChildFile("Project.biscot-c64project");
  c64TrackerChooser=std::make_unique<juce::FileChooser>(save?"Save C64 project":"Open C64 project",initial,"*.biscot-c64project");
  auto flags=juce::FileBrowserComponent::canSelectFiles|(save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode);
  c64TrackerChooser->launchAsync(flags,[safe=juce::Component::SafePointer<PlayerContent>(this),save,song](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();juce::MessageManager::callAsync([safe,save,song,file]{if(!safe)return;safe->c64TrackerChooser.reset();
   if(file!=juce::File{}){if(save){const bool ok=safe->saveTrackerProject(file.withFileExtension(".biscot-c64project"));if(ok)rememberC64Dialog("LastC64ProjectSave",file.withFileExtension(".biscot-c64project"));if(song)safe->songPanel->announceLibraryResult(ok?"Project saved":"Project save failed");else safe->trackerPanel->announceLibraryResult(ok?"Project saved":"Project save failed");}
   else if(safe->loadTrackerProject(file)){rememberC64Dialog("LastC64ProjectOpen",file);safe->trackerPanel->suspendForSong();safe->songPanel->close();safe->openTracker(false);return;}else{if(song)safe->songPanel->announceLibraryResult("Cannot open C64 project");else safe->trackerPanel->announceLibraryResult("Cannot open C64 project");}}
   if(song)safe->songPanel->restoreNativeFocus();else safe->trackerPanel->restoreNativeFocus();
  });});
 }
 void openTracker(bool choose=true){
  if(panel.bulkImportInProgress())return;
  const bool ongoing=bool(processor.state.state.getProperty("c64TrackerProjectOpen",false));if(choose&&!ongoing){openC64TrackerSetup();return;}
  if(panel.isVisible()){processor.leaveSidMode();panel.setVisible(false);}processor.setTrackerNativeMode(true);
  processor.trackerNativeChip=processor.trackerNativeConfig.dual?unsigned(juce::jlimit(0,1,int(processor.state.state.getProperty("c64TrackerLastChip",0)))):0;
  processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);lastTrackerWasSong=int(processor.state.state.getProperty("trackerLastMode",0))==1;
  trackerPanel->restoreAfterPreset(false);songPanel->restoreAfterPreset(false);if(lastTrackerWasSong)songPanel->open();else trackerPanel->open();
 }

void openC64TrackerSetup(){
 auto* d=new KeyboardAlertWindow("Commodore 64",juce::String{},juce::MessageBoxIconType::NoIcon,this);
 const auto c=processor.trackerNativeConfig;
 auto choice=[&](const char* id,const char* label,juce::StringArray items,bool selected){d->addComboBox(id,items,label);d->getComboBoxComponent(id)->setSelectedItemIndex(selected?1:0);};
 choice("chips","SID Configuration",{"Single SID","Dual SID"},c.dual);
 choice("clock","Clock",{"PAL","NTSC"},c.ntsc);
 choice("model1","SID 1 Model",{"6581","8580"},c.model8580);
 choice("model2","SID 2 Model",{"6581","8580"},c.second8580);
 d->addTextEditor("title",juce::String::fromUTF8(c.title.c_str()),"Title");d->addTextEditor("author",juce::String::fromUTF8(c.author.c_str()),"Author");d->addTextEditor("released",juce::String::fromUTF8(c.released.c_str()),"Released");d->addTextEditor("bpm",juce::String(c.bpm,2),"BPM");
 d->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));d->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
 d->interceptEscapeFromChildren();
 d->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<PlayerContent>(this),d](int result){if(!safe)return;if(result!=1){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(safe->panel.isVisible()){safe->panel.activate();return;}
#endif
 safe->panel.activate();return;}
  auto& config=safe->processor.trackerNativeConfig;auto selected=[&](const char* id){return d->getComboBoxComponent(id)->getSelectedItemIndex()==1;};
  config.dual=selected("chips");config.ntsc=selected("clock");config.model8580=selected("model1");config.second8580=selected("model2");
  config.title=d->getTextEditorContents("title").toStdString();config.author=d->getTextEditorContents("author").toStdString();config.released=d->getTextEditorContents("released").toStdString();config.bpm=juce::jlimit(20.,400.,d->getTextEditorContents("bpm").getDoubleValue());
  safe->processor.setTrackerNativeMode(true);safe->processor.commitNativeTrackerState();safe->processor.state.state.setProperty("c64TrackerLastMode",true,nullptr);safe->processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);safe->processor.state.state.setProperty("trackerLastMode",0,nullptr);safe->processor.state.state.setProperty("c64TrackerLastChip",0,nullptr);safe->lastTrackerWasSong=false;safe->openTracker(false);
 }),true);
 juce::MessageManager::callAsync([safe=juce::Component::SafePointer<KeyboardAlertWindow>(d)]{if(safe&&safe->isCurrentlyModal())if(auto* combo=safe->getComboBoxComponent("chips"))combo->grabKeyboardFocus();});
}
void openC64TrackerExport(){
 if(!processor.trackerNativeMode||!songPanel||!songPanel->isVisible())return;
 juce::PopupMenu menu;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 menu.addItem(3,"Open SID");
#endif
 menu.addItem(1,"Export SID");menu.addItem(2,"Export PRG");
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(songPanel.get()),[safe=juce::Component::SafePointer<PlayerContent>(this)](int result){
  if(!safe||!result)return;
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(result==3){
   auto initial=biscotDataRoot();
   const auto previous=safe->processor.state.state.getProperty("c64TrackerOpenDirectory",safe->processor.state.state.getProperty("c64TrackerExportDirectory")).toString();
   if(previous.isNotEmpty()&&juce::File(previous).isDirectory())initial=juce::File(previous);
   const auto exported=safe->processor.state.state.getProperty("c64TrackerLastExportedSid").toString();if(exported.isNotEmpty()&&juce::File(exported).existsAsFile())initial=juce::File(exported);
   initial=c64DialogLocation("LastC64SidOpen",initial);
   safe->c64TrackerChooser=std::make_unique<juce::FileChooser>("Open SID in player",initial,"*.sid");
   safe->c64TrackerChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe)return;const auto file=f.getResult();juce::MessageManager::callAsync([safe,file]{if(!safe)return;safe->c64TrackerChooser.reset();if(!file.existsAsFile()){safe->songPanel->restoreNativeFocus();return;}rememberC64Dialog("LastC64SidOpen",file);safe->processor.state.state.setProperty("c64TrackerOpenDirectory",file.getParentDirectory().getFullPathName(),nullptr);safe->songPanel->close();safe->processor.setTrackerNativeMode(false);safe->processor.newSidPlaylist();safe->returnToPlayer();safe->panel.importTrackerSid(file);});});return;
  }
#endif
  try{auto program=safe->processor.compileNativeTracker(false,0);auto data=std::make_shared<std::vector<uint8_t>>(result==1?program.sid():program.prg());const juce::String ext=result==1?"sid":"prg";
   auto name=juce::File::createLegalFileName(juce::String::fromUTF8(program.config.title.c_str()));if(name.isEmpty())name="Song";
   auto directory=biscotDataRoot();
   const auto previous=safe->processor.state.state.getProperty("c64TrackerExportDirectory").toString();if(previous.isNotEmpty()){juce::File saved(previous);if(saved.isDirectory())directory=saved;}
   directory=c64DialogLocation(ext=="sid"?"LastC64SidExport":"LastC64PrgExport",directory);if(!directory.isDirectory())directory=directory.getParentDirectory();
   safe->c64TrackerChooser=std::make_unique<juce::FileChooser>("Export Song arrangement",directory.getChildFile(name+"."+ext),"*."+ext);
   safe->c64TrackerChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,data,ext](const juce::FileChooser& f){if(!safe)return;auto target=f.getResult();juce::MessageManager::callAsync([safe,data,ext,target]{if(!safe)return;safe->c64TrackerChooser.reset();safe->songPanel->restoreNativeFocus();if(target==juce::File{})return;const bool ok=target.withFileExtension(ext).replaceWithData(data->data(),data->size());if(ok){rememberC64Dialog(ext=="sid"?"LastC64SidExport":"LastC64PrgExport",target.getParentDirectory());if(ext=="sid")rememberC64Dialog("LastC64SidOpen",target.withFileExtension(ext));safe->processor.state.state.setProperty("c64TrackerExportDirectory",target.getParentDirectory().getFullPathName(),nullptr);if(ext=="sid")safe->processor.state.state.setProperty("c64TrackerLastExportedSid",target.withFileExtension(ext).getFullPathName(),nullptr);}safe->songPanel->announceLibraryResult(ok?"Song arrangement exported":"Export failed");});});
  }catch(const std::exception& e){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(juce::String(e.what()));}
 });
}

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
  trackerPanel=std::make_unique<TrackerPatternPanel>(processor);songPanel=std::make_unique<TrackerSongPanel>(processor);
  addChildComponent(*trackerPanel);addChildComponent(*songPanel);
  trackerPanel->shortcutSettings=&shortcutsState;songPanel->shortcutSettings=&shortcutsState;
  const bool trackerRestoreFailed=trackerProjectFile().existsAsFile()&&!loadTrackerProject(trackerProjectFile());
  trackerPanel->onClose=[this]{returnToPlayer();};songPanel->onExit=[this]{returnToPlayer();};
  trackerPanel->onOpenSong=[this]{trackerPanel->suspendForSong();processor.state.state.setProperty("trackerLastMode",1,nullptr);songPanel->setCursorRegion(trackerPanel->cursorRegion());songPanel->open();};
  songPanel->onPattern=[this]{processor.state.state.setProperty("trackerLastMode",0,nullptr);trackerPanel->setCursorRegion(songPanel->cursorRegion());trackerPanel->open();};
  songPanel->onNativeExport=[this]{openC64TrackerExport();};
  auto about=[this]{juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::NoIcon,"Biscot1 Player","0.99.10 TEST32.54\nCommodore 64 Tracker and SID Player.","OK",this);};trackerPanel->onAbout=about;songPanel->onAbout=about;
  trackerPanel->onPresetBrowser=[this](bool save){projectDialog(save);};songPanel->onPresetBrowser=[this](bool save){projectDialog(save);};
  trackerPanel->onOpenFragment=songPanel->onOpenFragment=[this](int source){openTrackerFragment(source);};
  panel.onOpenTracker=[this]{openTracker();};
  panel.shortcutSettings=&shortcutsState;panel.onHostClose=[this]{requestQuit();};panel.onAudioSettings=[this]{audioSettings();};
  panel.onShortcutEdit=[this]{panel.setVisible(false);shortcutEditor.open(shortcutsState);};
  shortcutEditor.onSave=[this](const shortcuts::Settings& next){if(!next.save())return false;shortcutsState=next;panel.updateShortcutHints();return true;};
  shortcutEditor.onClose=[this]{shortcutEditor.setVisible(false);panel.activate();};
  addAndMakeVisible(panel);addChildComponent(shortcutEditor);panel.updateShortcutHints();setSize(1100,720);resized();panel.activate();startTimerHz(30);
  if(error.isNotEmpty())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Audio Settings",error);
  if(sessionError.isNotEmpty())juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Restore session",sessionError);
  if(trackerRestoreFailed)juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Restore C64 project","Cannot read the last C64 project.");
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
 void resized() override {panel.setBounds(getLocalBounds());shortcutEditor.setBounds(getLocalBounds());if(trackerPanel)trackerPanel->setBounds(getLocalBounds().reduced(9));if(songPanel)songPanel->setBounds(getLocalBounds().reduced(9));}
 void requestQuit(){
  if(!saveTrackerProject(trackerProjectFile())){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Close Biscot1 Player","Cannot save the local C64 project.");return;}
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
 const juce::String getApplicationVersion() override {return "0.99.10 TEST32.54";}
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
