#include "TrackerC64TempoDialog.h"
#include "TrackerProjectRestart.h"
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
#include "PluginEditor.h"
#include "TrackerC64ExportJob.h"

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
class PortableAboutWindow final : public KeyboardAlertWindow {
 juce::TextEditor info;
public:
 explicit PortableAboutWindow(juce::Component* parent):KeyboardAlertWindow("About Biscot1 Player","",juce::MessageBoxIconType::NoIcon,parent){
  info.setName("About Biscot1 Player");info.setTitle("About Biscot1 Player");info.setMultiLine(true,true);info.setReadOnly(true);info.setCaretVisible(true);info.setScrollbarsShown(true);info.setTabKeyUsedAsCharacter(false);info.setReturnKeyStartsNewLine(false);info.setPopupMenuEnabled(false);info.setWantsKeyboardFocus(true);info.setExplicitFocusOrder(1);info.setSize(560,320);
  info.setText("Biscot1 Player\nVersion: 0.99.96\nSID and AdLib Player with FM-YAM / YM3812, Commodore 64 Tracker and SID Fragments.\nYM3812 gain calibrated against Biscot SID; no per-track normalization.\nPlayer Grid F1 Sound Chip, F2 Operator / Voice, F3 Effects, F4 Master. Alt+H / Alt+Shift+H move between operators across SID chips in F2; Ctrl+Alt+H / Ctrl+Shift+Alt+H jump chips. F1 Sound Chip stops at the boundaries. F4 shows all present chip volumes regardless of F1; Alt+H / Alt+Shift+H select the chip volume. SID Chip Volume affects that SID including Digi, YM3812 Master Volume affects FM, Song Volume affects the entire song. F9 compares the complete mix with Original. Yamaha F3 has nine independent voice sends per FX slot (0-200%, default 0). R toggles temporary song repeat; Ctrl+R toggles temporary playlist repeat. Plus/minus change scrub zoom; Alt+V enters 0.001-30.000 seconds.\nAlt+Shift+M: menus. Escape returns to the current control. Alt+Shift+E exports audio; Open exported audio folder / Cancel. Ctrl+J position, twice to jump. Ctrl+0-9 info, twice to copy. Seek speech only while stopped or paused. File > OPL Archive opens the latest release page.\nOpen Folder: recursive, one playlist per directory. Ctrl+F4 closes unchanged locked imports without confirmation. Ctrl+Shift+F4 closes all playlists, with a single save prompt only for unsaved content changes. Ctrl+F4 is silent when no playlists remain. Escape cancels Fade and other dialogs.\nAlt+Shift+Q: Tracker. F1 SID Table, F2 Pattern, F3 Song.\nNumeric edits: Up/Down, Page Up/Down, Home/End; Enter applies, Escape cancels. New project starts at SID Configuration.\nCtrl+1 Length, Ctrl+2 Steps, Ctrl+3 Repeat/Speed (F1/F2).\nMusic CIA 1x to 4x or Game Raster 1x. Native SID / PRG export. Automatic static packing for eligible Single SID Music CIA arrangements; ordered writes and CPU verified.\nSong: Pattern Start/End/Length, operator and global transpose (0.01 semitone), cutoff offset and 16-level master volume with curves. Loop Target/Count. Alt+Enter: operator ranges, Table Enable/Replace and additional curves. S/M: monitoring only.\nSID Tables and frames: Filter Enable Auto/Off/On, Filter Priority 0-15, signed Cutoff. F2 Filter Operators grants permission. File > Export: SID and PRG only.\nMIDI: choose device in Project menu. F1 note entry only.\nLicense: AGPL-3.0-or-later.\nProject: https://lo-lo78.github.io/",false);
  info.onEscapeKey=[this]{exitModalState(0);};addCustomComponent(&info);addButton("Close",0,juce::KeyPress(juce::KeyPress::escapeKey));
  for(int i=0;i<getNumChildComponents();++i)if(auto* b=dynamic_cast<juce::TextButton*>(getChildComponent(i)))b->setExplicitFocusOrder(2);
 }
 ~PortableAboutWindow() override{removeCustomComponent(0);}
 void focusText(){info.setCaretPosition(0);info.grabKeyboardFocus();if(auto* handler=info.getAccessibilityHandler())handler->grabFocus();}
};
class PlayerContent final : public juce::Component, private juce::Timer, private juce::MidiInputCallback {
 BiscotProcessor processor;
 SharedWasapiManager devices;
 PortableAudio audio{processor};
 shortcuts::Settings shortcutsState=shortcuts::Settings::load();
 SidPlayerPanel panel{processor};
 std::unique_ptr<TrackerPatternPanel> trackerPanel;
 std::unique_ptr<TrackerSongPanel> songPanel;
 std::unique_ptr<BiscotEditor> fragmentPanel;
 enum class FragmentOrigin {player,pattern,song};
 FragmentOrigin fragmentOrigin=FragmentOrigin::player;
 unsigned fragmentOriginChip=0;
 bool trackerSetupDone=false;
 juce::File currentC64Project;
 std::unique_ptr<juce::FileChooser> c64TrackerChooser;
 C64ExportOperation c64ExportOperation;
 bool lastTrackerWasSong=false;
 static juce::File trackerProjectFile(){return portableSettings().getChildFile("LastC64Project.xml");}
 bool saveTrackerProject(const juce::File& file){
  return processor.saveC64TrackerProject(file);
 }
 bool loadTrackerProject(const juce::File& file,bool remember=true){
  if(!(remember?processor.loadC64TrackerProject(file):processor.loadC64TrackerProject(file,false)))return false;
  trackerSetupDone=true;
  if(trackerPanel)trackerPanel->restoreAfterPreset();if(songPanel)songPanel->restoreAfterPreset();return true;
 }
 static juce::File c64DialogLocation(const juce::String& key,const juce::File& fallback){const auto text=portableSettings().getChildFile(key+".txt").loadFileAsString().trim();if(juce::File::isAbsolutePath(text)){juce::File f(text);if(f.exists())return f;}return fallback;}
 static void rememberC64Dialog(const juce::String& key,const juce::File& file){if(portableSettings().createDirectory().wasOk())portableSettings().getChildFile(key+".txt").replaceWithText(file.getFullPathName());}
 void updateWorkspaceTitle(const juce::String& title){if(auto* window=findParentComponentOfClass<juce::DocumentWindow>())if(window->getName()!=title){window->setName(title);if(auto* peer=window->getPeer())peer->setTitle(title);}}
 void returnToPlayer(){updateWorkspaceTitle("Biscot1 Player");const auto chip=processor.trackerNativeChip;processor.setTrackerNativeMode(false);processor.trackerNativeChip=chip;trackerPanel->setVisible(false);songPanel->setVisible(false);panel.activateAfterWorkspace();}
 void openFragments(bool captured=false,int source=-1){
  if(panel.bulkImportInProgress()||c64TrackerChooser||fragmentPanel->isVisible()||(!captured&&processor.fragmentCaptureInProgress()))return;
  fragmentOrigin=songPanel->isVisible()?FragmentOrigin::song:trackerPanel->isVisible()?FragmentOrigin::pattern:FragmentOrigin::player;
  fragmentOriginChip=processor.trackerNativeChip;
  if(fragmentOrigin==FragmentOrigin::song)songPanel->close();
  else if(fragmentOrigin==FragmentOrigin::pattern)trackerPanel->suspendForSong();
  else{processor.setSidValue(sidTriggerIndex,0.f);processor.leaveSidMode();panel.setVisible(false);}
  processor.stopNativeTracker();processor.setTrackerNativeMode(false);
  processor.trackerNativeChip=fragmentOriginChip;
  if(processor.fragmentCount()>0)processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);
  updateWorkspaceTitle("Biscot1 Player - SID Fragments");fragmentPanel->openPortableFragments(shortcutsState,captured,source);
 }
 void openTrackerFragment(int source){openFragments(false,source);}
 void closeFragments(){
  if(fragmentPanel->isVisible())fragmentPanel->closePortableFragments();
  if(fragmentOrigin==FragmentOrigin::player){updateWorkspaceTitle("Biscot1 Player");panel.activateAfterWorkspace();return;}
  processor.setTrackerNativeMode(true);processor.trackerNativeChip=fragmentOriginChip;
  if(fragmentOrigin==FragmentOrigin::song)songPanel->open();else trackerPanel->open();
 }
 void announceProject(const juce::String& text){
  if(fragmentPanel->isVisible())announceToActiveScreenReader(*fragmentPanel,text,true);
  else if(songPanel->isVisible())songPanel->announceLibraryResult(text);
  else trackerPanel->announceLibraryResult(text);
 }
 void restoreProjectFocus(){
  if(fragmentPanel->isVisible())fragmentPanel->restorePortableFragmentFocus();
  else if(songPanel->isVisible())songPanel->restoreNativeFocus();else if(trackerPanel->isVisible())trackerPanel->restoreNativeFocus();else panel.restoreMenuFocus();
 }
 void projectDialog(bool save,bool saveAs=false){
  if(c64TrackerChooser)return;
  currentC64Project=processor.c64SavedProjectFile;
  if(save){processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);}
  if(save&&!saveAs&&currentC64Project!=juce::File{}&&currentC64Project.existsAsFile()){
   announceProject(saveTrackerProject(currentC64Project)?juce::String("Project saved: ")+currentC64Project.getFileName():juce::String("Project save failed"));return;
  }
  processor.stopNativeTracker();const auto directory=biscotDataRoot().getChildFile("Tracker Projects");directory.createDirectory();
  auto initial=currentC64Project!=juce::File{}?currentC64Project:c64DialogLocation(save?"LastC64ProjectSave":"LastC64ProjectOpen",directory);if(save){if(initial.isDirectory())initial=initial.getChildFile("Project.biscot-c64project");else if(currentC64Project==juce::File{})initial=initial.getSiblingFile("Project.biscot-c64project");}
  c64TrackerChooser=std::make_unique<juce::FileChooser>(save?"Save C64 project":"Open C64 project",initial,"*.biscot-c64project");
  auto flags=juce::FileBrowserComponent::canSelectFiles|(save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode);
  c64TrackerChooser->launchAsync(flags,[safe=juce::Component::SafePointer<PlayerContent>(this),save](const juce::FileChooser& f){if(!safe)return;auto file=f.getResult();juce::MessageManager::callAsync([safe,save,file]{if(!safe)return;safe->c64TrackerChooser.reset();
   if(file!=juce::File{}){if(save){const auto dest=file.withFileExtension(".biscot-c64project");const bool ok=safe->saveTrackerProject(dest);if(ok){safe->currentC64Project=dest;rememberC64Dialog("LastC64ProjectSave",dest);}safe->announceProject(ok?juce::String("Project saved: ")+dest.getFileName():juce::String("Project save failed"));}
   else if(safe->loadTrackerProject(file)){safe->currentC64Project=file;rememberC64Dialog("LastC64ProjectOpen",file);safe->trackerPanel->suspendForSong();safe->songPanel->close();safe->openTracker(false);return;}else safe->announceProject("Cannot open C64 project");}
   safe->restoreProjectFocus();
  });});
 }
 void newC64TrackerProject(){
  if(!processor.trackerNativeMode||c64TrackerChooser||c64ExportOperation.active()||panel.bulkImportInProgress())return;
  auto safe=juce::Component::SafePointer<PlayerContent>(this);
  confirmNewC64TrackerProject(*this,processor,biscotDataRoot().getChildFile("Tracker Projects"),c64TrackerChooser,
   [safe]{
    if(!safe)return;
    // Do not let the portable startup restore the abandoned project again.
    const auto cache=trackerProjectFile();
    if(cache.existsAsFile()&&!cache.deleteFile()){
     safe->announceProject("Cannot clear C64 recovery file. New project cancelled");return;
    }
    safe->trackerPanel->suspendForSong();safe->songPanel->close();
    safe->processor.resetC64TrackerProject();
    safe->trackerSetupDone=false;safe->lastTrackerWasSong=false;
    safe->currentC64Project=juce::File{};
    safe->returnToPlayer();
    safe->openC64TrackerSetup();
   },
   [safe](const juce::String& message){if(safe&&message.isNotEmpty()){
    safe->restoreProjectFocus();safe->announceProject(message);
   }});
 }
 void openTracker(bool choose=true){
  if(panel.bulkImportInProgress()||processor.fragmentCaptureInProgress()||c64TrackerChooser)return;
  if(fragmentPanel->isVisible()){if(choose&&fragmentOrigin!=FragmentOrigin::player){closeFragments();return;}fragmentPanel->closePortableFragments();}
  if(choose&&!trackerSetupDone){openC64TrackerSetup();return;}
  if(panel.isVisible()){processor.leaveSidMode();panel.setVisible(false);}processor.setTrackerNativeMode(true);
  processor.trackerNativeChip=processor.trackerNativeConfig.dual?unsigned(juce::jlimit(0,1,int(processor.state.state.getProperty("c64TrackerLastChip",0)))):0;
  processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);lastTrackerWasSong=int(processor.state.state.getProperty("trackerLastMode",0))==1;
  trackerPanel->restoreAfterPreset(false);songPanel->restoreAfterPreset(false);if(lastTrackerWasSong)songPanel->open();else trackerPanel->open();
 }

void openC64TrackerSetup(bool edit=false){
 auto* d=new KeyboardAlertWindow(edit?"Project Properties":"Commodore 64",juce::String{},juce::MessageBoxIconType::NoIcon,this);
 const auto c=processor.trackerNativeConfig;
 auto choice=[&](const char* id,const char* label,juce::StringArray items,bool selected){d->addComboBox(id,items,label);d->getComboBoxComponent(id)->setSelectedItemIndex(selected?1:0);};
 choice("chips","SID Configuration",{"Single SID","Dual SID"},c.dual);
 choice("clock","Clock",{"PAL","NTSC"},c.ntsc);
 choice("model1","SID 1 Model",{"6581","8580"},c.model8580);
 choice("model2","SID 2 Model",{"6581","8580"},c.second8580);
 auto* chips=d->getComboBoxComponent("chips");auto* model2=d->getComboBoxComponent("model2");
 chips->setEnabled(!edit);model2->setEnabled(c.dual);
 chips->onChange=[chips,model2]{model2->setEnabled(chips->getSelectedItemIndex()==1);};
 d->addTextEditor("title",juce::String::fromUTF8(c.title.c_str()),"Title");d->addTextEditor("author",juce::String::fromUTF8(c.author.c_str()),"Author");d->addTextEditor("released",juce::String::fromUTF8(c.released.c_str()),"Released");addC64TempoSelector(*d,c,true);addC64EngineSpeedSelector(*d,c,edit);
 d->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));d->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
 d->interceptEscapeFromChildren();
 d->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<PlayerContent>(this),d,edit,c](int result){if(!safe)return;if(edit&&result!=1){if(safe->songPanel->isVisible())safe->songPanel->restoreNativeFocus();else safe->trackerPanel->restoreNativeFocus();return;}if(result!=1){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(safe->panel.isVisible()){safe->panel.activate();return;}
#endif
 safe->panel.activate();return;}
  auto config=safe->processor.trackerNativeConfig;auto selected=[&](const char* id){return d->getComboBoxComponent(id)->getSelectedItemIndex()==1;};
  if(!edit)config.configureProjectMode(selected("projectMode")?c64tracker::Config::ProjectMode::musicCia:c64tracker::Config::ProjectMode::gameRaster,unsigned(juce::jlimit(1,4,d->getComboBoxComponent("engineSpeed")->getSelectedId())));config.dual=selected("chips");config.ntsc=selected("clock");config.model8580=selected("model1");config.second8580=selected("model2");
  config.title=d->getTextEditorContents("title").toStdString();config.author=d->getTextEditorContents("author").toStdString();config.released=d->getTextEditorContents("released").toStdString();const unsigned selectedFrames=unsigned(d->getComboBoxComponent("bpm")->getSelectedId());
  if(!edit||c.ntsc!=config.ntsc||selectedFrames!=c.nearestStepFrames(c.bpm)||c.nativeStepFrames)config.setNativeStepFrames(selectedFrames);
  if(edit){safe->processor.applyNativeTrackerProjectProperties(std::move(config));if(safe->songPanel->isVisible())safe->songPanel->restoreNativeFocus();else safe->trackerPanel->restoreNativeFocus();if(safe->songPanel->isVisible())safe->songPanel->announceLibraryResult("Project properties updated");else safe->trackerPanel->announceLibraryResult("Project properties updated");return;}
  config.fixedPatternGrid=true;safe->processor.trackerNativeConfig=std::move(config);
  safe->processor.setTrackerNativeMode(true);safe->processor.commitNativeTrackerState();safe->processor.state.state.setProperty("c64TrackerLastMode",true,nullptr);safe->processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);safe->processor.state.state.setProperty("trackerLastMode",0,nullptr);safe->processor.state.state.setProperty("c64TrackerLastChip",0,nullptr);safe->lastTrackerWasSong=false;safe->trackerSetupDone=true;safe->openTracker(false);
 }),true);
 juce::MessageManager::callAsync([safe=juce::Component::SafePointer<KeyboardAlertWindow>(d),edit]{if(safe&&safe->isCurrentlyModal()){if(edit){if(auto* title=safe->getTextEditor("title"))title->grabKeyboardFocus();}else if(auto* combo=safe->getComboBoxComponent("chips"))combo->grabKeyboardFocus();}});
}
void openC64TrackerExport(int action=0){
 if(c64ExportOperation.active()||c64TrackerChooser)return;
 if(!processor.trackerNativeMode||!songPanel||!songPanel->isVisible())return;
 auto dispatch=[safe=juce::Component::SafePointer<PlayerContent>(this)](int result){
  if(!safe)return;
  if(!result){safe->songPanel->restoreNativeFocus();return;}
  if(result>=4&&result<=6){safe->projectDialog(result!=4,result==6);return;}
  if(result==12){safe->openC64TrackerSetup(true);return;}
  if(result==11){
   showC64GridDialog(*safe,safe->processor.trackerNativeConfig,[safe](int choice){
    if(!safe)return;
    if(choice)safe->processor.setNativeTrackerFixedGrid(choice==1);
    safe->songPanel->restoreNativeFocus();
    if(choice)safe->songPanel->announceLibraryResult(choice==1?"Fixed Pattern grid":"Legacy Pattern timing");
   });return;
  }
  if(result==10){
   showC64TempoDialog(*safe,safe->processor.trackerNativeConfig,[safe](unsigned frames){
    if(!safe)return;
    auto& config=safe->processor.trackerNativeConfig;
    if(config.validStepFrames(frames)){
     safe->processor.setNativeTrackerTempo(frames);
    }
    safe->songPanel->restoreNativeFocus();
    if(config.validStepFrames(frames))safe->songPanel->announceLibraryResult(c64TempoLabel(config,frames));
   });return;
  }
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(result==3){
   auto initial=biscotDataRoot();
   const auto previous=safe->processor.state.state.getProperty("c64TrackerOpenDirectory",safe->processor.state.state.getProperty("c64TrackerExportDirectory")).toString();
   if(previous.isNotEmpty()&&juce::File(previous).isDirectory())initial=juce::File(previous);
   const auto exported=safe->processor.state.state.getProperty("c64TrackerLastExportedSid").toString();if(exported.isNotEmpty()&&juce::File(exported).existsAsFile())initial=juce::File(exported);
   initial=c64DialogLocation("LastC64SidOpen",initial);
   safe->c64TrackerChooser=std::make_unique<juce::FileChooser>("Open SID in player",initial,"*.sid");
   safe->c64TrackerChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe)return;const auto file=f.getResult();juce::MessageManager::callAsync([safe,file]{if(!safe)return;safe->c64TrackerChooser.reset();if(!file.existsAsFile()){safe->songPanel->restoreNativeFocus();return;}rememberC64Dialog("LastC64SidOpen",file);safe->processor.state.state.setProperty("c64TrackerOpenDirectory",file.getParentDirectory().getFullPathName(),nullptr);safe->songPanel->close();safe->processor.setTrackerNativeMode(false);safe->returnToPlayer();safe->panel.importTrackerSid(file);});});return;
  }
#endif
  if(result!=7&&result!=9)return;
  const bool sidFormat=result==7;
  const auto profile=c64tracker::ExportProfile::fast;
  try{const auto stamp=safe->processor.nativeTrackerExportStamp();safe->c64ExportOperation.start(*safe,safe->processor.prepareNativeTrackerExport(profile),[safe,sidFormat,stamp](c64tracker::Program program,juce::String error){
   if(!safe)return;
   if(error.isNotEmpty()){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(error);return;}
   try{auto data=std::make_shared<std::vector<uint8_t>>(sidFormat?program.sid():program.prg());safe->processor.rememberNativeTrackerExportReport(stamp,program);const juce::String ext=sidFormat?"sid":"prg";const juce::String engine=program.profile==c64tracker::ExportProfile::legacy?juce::String{}:program.nativeMathKernel?juce::String(", mathematical kernel"):program.nativeLaneKernel?juce::String(", native modulation and independent streams"):program.nativeModulationKernel?juce::String(", shared modulation phases"):program.nativePhraseKernel?juce::String(", shared phrases"):juce::String(", register streams, mathematical kernel unavailable");
   auto name=juce::File::createLegalFileName(juce::String::fromUTF8(program.config.title.c_str()));if(name.isEmpty())name="Song";
   auto directory=biscotDataRoot();
   const auto previous=safe->processor.state.state.getProperty("c64TrackerExportDirectory").toString();if(previous.isNotEmpty()){juce::File saved(previous);if(saved.isDirectory())directory=saved;}
   directory=c64DialogLocation(ext=="sid"?"LastC64SidExport":"LastC64PrgExport",directory);if(!directory.isDirectory())directory=directory.getParentDirectory();
   safe->c64TrackerChooser=std::make_unique<juce::FileChooser>("Export Song arrangement",directory.getChildFile(name+"."+ext),"*."+ext);
   safe->c64TrackerChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,data,ext,engine](const juce::FileChooser& f){if(!safe)return;auto target=f.getResult();juce::MessageManager::callAsync([safe,data,ext,target,engine]{if(!safe)return;safe->c64TrackerChooser.reset();safe->songPanel->restoreNativeFocus();if(target==juce::File{})return;const bool ok=target.withFileExtension(ext).replaceWithData(data->data(),data->size());if(ok){rememberC64Dialog(ext=="sid"?"LastC64SidExport":"LastC64PrgExport",target.getParentDirectory());if(ext=="sid")rememberC64Dialog("LastC64SidOpen",target.withFileExtension(ext));safe->processor.state.state.setProperty("c64TrackerExportDirectory",target.getParentDirectory().getFullPathName(),nullptr);if(ext=="sid")safe->processor.state.state.setProperty("c64TrackerLastExportedSid",target.withFileExtension(ext).getFullPathName(),nullptr);}safe->songPanel->announceLibraryResult(ok?juce::String("Song arrangement exported")+engine:juce::String("Export failed"));});});
  }catch(const std::exception& e){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(juce::String(e.what()));}
  });}catch(const std::exception& e){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(juce::String(e.what()));}
 };
 if(action){dispatch(action);return;}
 juce::PopupMenu menu;menu.addItem(7,"Export SID");menu.addItem(9,"Export PRG");
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(songPanel.get()),std::move(dispatch));
}

 shortcuts::EditorPanel shortcutEditor;
 int shortcutReturnWorkspace=0;
 std::unique_ptr<juce::MidiInput> noteInput;
 juce::String noteDeviceId;
 juce::CriticalSection noteLock;
 std::vector<int> pendingNotes;
 void handleIncomingMidiMessage(juce::MidiInput*,const juce::MidiMessage& message) override{
  if(!message.isNoteOn())return;
  const juce::ScopedLock lock(noteLock);if(pendingNotes.size()<128)pendingNotes.push_back(message.getNoteNumber());
 }
 void setNoteDevice(const juce::String& id){
  if(noteInput)noteInput->stop();noteInput.reset();{const juce::ScopedLock lock(noteLock);pendingNotes.clear();}
  noteDeviceId.clear();if(id.isNotEmpty()){noteInput=juce::MidiInput::openDevice(id,this);if(noteInput){noteDeviceId=id;noteInput->start();}}
 }
 void chooseNoteDevice(){
  const auto available=juce::MidiInput::getAvailableDevices();juce::StringArray labels{"Off"};int selected=0;
  for(int i=0;i<available.size();++i){labels.add(available[i].name);if(available[i].identifier==noteDeviceId)selected=i+1;}
  auto* dialog=new KeyboardAlertWindow("MIDI note input","Only F1 SID Table note entry",juce::MessageBoxIconType::NoIcon,this);
  dialog->addComboBox("device",labels,"Device");dialog->getComboBoxComponent("device")->setSelectedItemIndex(selected);
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<PlayerContent> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,available](int result){if(!safe)return;if(result==1){int i=dialog->getComboBoxComponent("device")->getSelectedItemIndex();auto id=i>0&&i<=available.size()?available[i-1].identifier:juce::String();safe->setNoteDevice(id);if(portableSettings().createDirectory().wasOk())portableSettings().getChildFile("TrackerMidi.txt").replaceWithText(safe->noteDeviceId);if(id.isNotEmpty()&&!safe->noteInput)safe->announceProject("MIDI device unavailable");}safe->restoreProjectFocus();}),true);
 }
 void openWorkspaceShortcuts(){
  shortcutReturnWorkspace=songPanel->isVisible()?3:trackerPanel->isVisible()?2:1;
  panel.setVisible(false);trackerPanel->setVisible(false);songPanel->setVisible(false);shortcutEditor.open(shortcutsState);shortcutEditor.toFront(true);
 }
 void closeWorkspaceShortcuts(){
  shortcutEditor.setVisible(false);int where=shortcutReturnWorkspace;shortcutReturnWorkspace=0;
  if(where==2){trackerPanel->setVisible(true);trackerPanel->restoreNativeFocus();}
  else if(where==3){songPanel->setVisible(true);songPanel->restoreNativeFocus();}
  else{panel.setVisible(true);panel.restoreMenuFocus();}
 }
 void workspaceShortcutFile(bool save){
  juce::Component::SafePointer<PlayerContent> safe(this);
  shortcutFileDialog(*this,shortcutsState,save,[safe](const shortcuts::Settings& next){if(!safe||!next.save())return false;safe->shortcutsState=next;safe->panel.updateShortcutHints();return true;});
 }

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
 juce::Array<juce::File> pendingExternalSids;
 double externalSidQueuedAt=0;
 void serviceExternalSid(){
  if(pendingExternalSids.isEmpty()||panel.externalImportBlocked()||juce::Component::getCurrentlyModalComponent()||juce::Time::getMillisecondCounterHiRes()-externalSidQueuedAt<180.)return;
  auto files=std::move(pendingExternalSids);pendingExternalSids.clear();
  if(fragmentPanel->isVisible()){fragmentPanel->rememberPortableFragmentFocus();fragmentPanel->setVisible(false);}
  if(trackerPanel->isVisible())trackerPanel->suspendForSong(false);
  if(songPanel->isVisible())songPanel->close();
  shortcutEditor.setVisible(false);
  returnToPlayer();panel.importExplorerSids(std::move(files));
 }
 void timerCallback() override {
  if(panel.isVisible())panel.refresh();
  std::vector<int> notes;{const juce::ScopedLock lock(noteLock);notes.swap(pendingNotes);}
  if(trackerPanel&&trackerPanel->isShowing())for(int n:notes)trackerPanel->acceptPortableMidiNote(n);
  serviceExternalSid();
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
 void openExternalSids(const juce::Array<juce::File>& files){for(const auto& file:files)if(file.existsAsFile()&&isPlayerMusicFile(file))pendingExternalSids.add(file);externalSidQueuedAt=juce::Time::getMillisecondCounterHiRes();}
 void restoreWindowFocus(){
  if(juce::Component::getCurrentlyModalComponent())return;
  if(auto* focused=juce::Component::getCurrentlyFocusedComponent();focused&&isParentOf(focused)){if(auto* handler=focused->getAccessibilityHandler())handler->grabFocus();return;}
  if(shortcutEditor.isVisible())return;
  if(panel.isVisible())panel.restoreAfterHostFocus();
  else if(fragmentPanel->isVisible()||songPanel->isVisible()||trackerPanel->isVisible())restoreProjectFocus();
 }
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
  trackerPanel->onWorkspaceTitle=songPanel->onWorkspaceTitle=[this](const juce::String& title){updateWorkspaceTitle(title);};
  fragmentPanel=std::make_unique<BiscotEditor>(processor);addChildComponent(*fragmentPanel);fragmentPanel->setVisible(false);
  fragmentPanel->onPortableFragmentClose=[this]{closeFragments();};
  fragmentPanel->onPortableFragmentSave=[this]{projectDialog(true);};
  fragmentPanel->onPortableFragmentSaveAs=[this]{projectDialog(true,true);};
  fragmentPanel->onPortableFragmentTracker=[this]{openTracker();};
  fragmentPanel->onPortableShortcutSave=[this](const shortcuts::Settings& next){if(!next.save())return false;shortcutsState=next;panel.updateShortcutHints();return true;};
  trackerPanel->shortcutSettings=&shortcutsState;songPanel->shortcutSettings=&shortcutsState;
  const bool trackerRestoreFailed=trackerProjectFile().existsAsFile()&&!loadTrackerProject(trackerProjectFile(),false);
  trackerPanel->onClose=[this]{returnToPlayer();};songPanel->onExit=[this]{returnToPlayer();};
  trackerPanel->onOpenSong=[this]{trackerPanel->suspendForSong(true);processor.state.state.setProperty("trackerLastMode",1,nullptr);if(!processor.trackerNativeMode||!processor.trackerNativeConfig.fixedPatternGrid)songPanel->setCursorRegion(trackerPanel->cursorRegion());songPanel->open();};
  trackerPanel->onOpenOrder=[this]{trackerPanel->suspendForSong(true);processor.state.state.setProperty("trackerLastMode",1,nullptr);songPanel->openOrder();};
  songPanel->onPattern=[this]{processor.state.state.setProperty("trackerLastMode",0,nullptr);if(!processor.trackerNativeMode||!processor.trackerNativeConfig.fixedPatternGrid)trackerPanel->setCursorRegion(songPanel->cursorRegion());trackerPanel->open();};
  songPanel->onNativeExport=[this]{openC64TrackerExport();};
  trackerPanel->onNewC64Project=songPanel->onNewC64Project=[this]{newC64TrackerProject();};
  trackerPanel->onProjectProperties=songPanel->onProjectProperties=[this]{openC64TrackerSetup(true);};
  auto about=[this]{auto* dialog=new PortableAboutWindow(this);juce::Component::SafePointer<PlayerContent> safe(this);dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int){if(safe)safe->restoreProjectFocus();}),true);dialog->focusText();};trackerPanel->onAbout=about;songPanel->onAbout=about;
  trackerPanel->onPresetBrowser=[this](bool save){projectDialog(save);};songPanel->onPresetBrowser=[this](bool save){projectDialog(save);};
  trackerPanel->onPortableSaveAs=songPanel->onPortableSaveAs=[this]{projectDialog(true,true);};
  trackerPanel->onOpenFragment=songPanel->onOpenFragment=[this](int source){openTrackerFragment(source);};
  panel.onOpenTracker=[this]{openTracker();};
  panel.onOpenSampler=[this](int target){if(target==13)openFragments();};
  panel.onCaptureCompleted=[this]{
   juce::Component::SafePointer<PlayerContent> safe(this);
   juce::MessageManager::callAsync([safe]{if(safe&&safe->panel.isVisible()&&safe->processor.fragmentCount()>0)safe->openFragments(true);});
  };
  panel.shortcutSettings=&shortcutsState;panel.onHostClose=[this]{requestQuit();};panel.onAudioSettings=[this]{audioSettings();};
  panel.onShortcutEdit=trackerPanel->onShortcutEdit=songPanel->onShortcutEdit=[this]{openWorkspaceShortcuts();};
  panel.onShortcutFile=trackerPanel->onShortcutFile=songPanel->onShortcutFile=[this](bool save){workspaceShortcutFile(save);};
  panel.onMenuAbout=about;panel.onMidiDevice=trackerPanel->onMidiDevice=songPanel->onMidiDevice=[this]{chooseNoteDevice();};
  trackerPanel->onMenuExport=[this]{if(trackerPanel->onOpenSong){trackerPanel->onOpenSong();openC64TrackerExport();}};
  trackerPanel->onNativeFileAction=songPanel->onNativeFileAction=[this](int id){
   if(id==10014||id==10016||id==10017){projectDialog(id!=10014,id==10017);return;}
   if(trackerPanel->isVisible()&&trackerPanel->onOpenSong)trackerPanel->onOpenSong();
   const int action=id==10013?3:id==10018?7:id==10019?9:id==10021?10:id==10022?11:0;
   if(action)openC64TrackerExport(action);
  };
  setNoteDevice(portableSettings().getChildFile("TrackerMidi.txt").loadFileAsString().trim());
  shortcutEditor.onSave=[this](const shortcuts::Settings& next){if(!next.save())return false;shortcutsState=next;panel.updateShortcutHints();return true;};
  shortcutEditor.onClose=[this]{closeWorkspaceShortcuts();};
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
 ~PlayerContent() override {stopTimer();setNoteDevice({});if(ffmpegSetup)ffmpegSetup->signalThreadShouldExit();finishFfmpegDialog();savePreferences();if(audioAttached)devices.removeAudioCallback(&audio);devices.closeAudioDevice();}
 void resized() override {panel.setBounds(getLocalBounds());shortcutEditor.setBounds(getLocalBounds());if(trackerPanel)trackerPanel->setBounds(getLocalBounds().reduced(9));if(songPanel)songPanel->setBounds(getLocalBounds().reduced(9));if(fragmentPanel)fragmentPanel->setBounds(getLocalBounds());}
 void requestQuit(){
  if(fragmentPanel&&fragmentPanel->isVisible())fragmentPanel->rememberPortableFragmentFocus();
  if(processor.fragmentCount()>0)processor.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);
  if(bool(processor.state.state.getProperty("c64TrackerProjectOpen",false))&&!processor.saveC64TrackerProject(trackerProjectFile(),false)){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Close Biscot1 Player","Cannot save the local C64 project.");return;}
  if(!saveSession()){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Close Biscot1 Player","Cannot save the local session. Free space or check write permissions, then close again.","OK",this);return;}
  quitAction();
 }
};
class PlayerWindow final : public juce::DocumentWindow {
public:
 PlayerWindow(const juce::Array<juce::File>& external):juce::DocumentWindow("Biscot1 Player",juce::Colours::darkgrey,juce::DocumentWindow::allButtons){setUsingNativeTitleBar(true);setResizable(true,true);setContentOwned(new PlayerContent([]{juce::JUCEApplication::getInstance()->quit();}),true);centreWithSize(1100,720);setVisible(true);if(auto* content=dynamic_cast<PlayerContent*>(getContentComponent())){if(!external.isEmpty())content->openExternalSids(external);else content->startFfmpegSetup();}}
 void activeWindowStatusChanged() override {if(!isActiveWindow())return;juce::MessageManager::callAsync([safe=juce::Component::SafePointer<PlayerWindow>(this)]{if(safe&&safe->isActiveWindow())if(auto* content=dynamic_cast<PlayerContent*>(safe->getContentComponent()))content->restoreWindowFocus();});}
 void openExternalSids(const juce::Array<juce::File>& files){if(auto* content=dynamic_cast<PlayerContent*>(getContentComponent()))content->openExternalSids(files);}
 void closeButtonPressed() override {if(auto* content=dynamic_cast<PlayerContent*>(getContentComponent()))content->requestQuit();}
};
class PlayerApplication final : public juce::JUCEApplication {
 std::unique_ptr<PlayerWindow> window;
 static juce::Array<juce::File> commandLineSids(const juce::String& commandLine){
  // Windows shell associations quote the complete path; also accept an
  // unquoted complete path containing spaces.
  auto check=[](juce::String path){path=path.trim().unquoted();if(!juce::File::isAbsolutePath(path))return juce::File{};juce::File file(path);return file.existsAsFile()&&isPlayerMusicFile(file)?file:juce::File{};};
  juce::Array<juce::File> files;if(auto f=check(commandLine);f.existsAsFile()){files.add(f);return files;}
  juce::StringArray args;args.addTokens(commandLine," ","\"");for(auto& a:args)if(auto f=check(a);f.existsAsFile())files.add(f);
  return files;
 }
public:
 const juce::String getApplicationName() override {return "Biscot1 Player";}
 const juce::String getApplicationVersion() override {return "0.99.96";}
 bool moreThanOneInstanceAllowed() override {return false;}
 void initialise(const juce::String& commandLine) override {
  for(const char* path:{"SIDPlayer","SIDPlayer/SID","SIDPlayer/Playlists","SIDPlayer/MultiPlaylists","Settings","VST3","Tools","Audio Export"})if(biscotDataRoot().getChildFile(path).createDirectory().failed()){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Biscot1 Player","The portable folder must be writable. No settings will be redirected to Documents or AppData.");quit();return;}
  window=std::make_unique<PlayerWindow>(commandLineSids(commandLine));
 }
 void shutdown() override {window.reset();}
 void systemRequestedQuit() override {if(window)window->closeButtonPressed();else quit();}
 void anotherInstanceStarted(const juce::String& commandLine) override {if(window){window->toFront(true);window->openExternalSids(commandLineSids(commandLine));}}
};
}
START_JUCE_APPLICATION(biscot::PlayerApplication)
