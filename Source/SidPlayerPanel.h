// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "AdlibImport.h"
#include "SidPlayerGridLayout.h"
#include "PlayerDoublePress.h"
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "PluginProcessor.h"
#include "HvscManager.h"
#include "PlayerOperationDialog.h"
#include "ScreenReaderAnnouncer.h"
#include "EditorKeyboardBoundary.h"
#include "ShortcutPreferences.h"
#include "CommandMenus.h"
#include "ParameterKeyboardTheme.h"
#include "IncrementalParameterSearch.h"
#include "SidWavExport.h"
#include "SidPlayerFxPanel.h"
#include "SidChipSelector.h"
#include "SidPlaylistSelection.h"
#include "SidPlaylistTypeAhead.h"
#include "TrackerLibraryFileNames.h"
#include "PlayerFolderImport.h"
#include <functional>
#include <utility>
namespace biscot {
// Outside the alert inheritance hierarchy: MSVC must not find the private
// Timer base when scheduling the deferred accessibility announcement.
inline void deferSidPlayerAnnouncement(int delayMs,std::function<void()> callback){
 ::juce::Timer::callAfterDelay(delayMs,std::move(callback));
}
class SidPlayerPanel final : public juce::Component, private juce::ListBoxModel, private juce::Timer {
 BiscotProcessor& proc;
 PlayerDoublePress repeatedInfo;
 juce::String repeatedInfoText;
 void releaseInfoKey(){
  if(repeatedInfo.heldKey&&!juce::KeyPress::isKeyCurrentlyDown(repeatedInfo.heldKey)){repeatedInfo.release();stopTimer();}
 }
 void timerCallback() override {releaseInfoKey();if(!hasKeyboardFocus(true)){repeatedInfo.reset();stopTimer();}}
 bool keyStateChanged(bool) override {releaseInfoKey();return false;}
 PlayerDoublePress::Result infoPress(int command,int key){
  auto result=repeatedInfo.press(command,key,juce::Time::getMillisecondCounter());startTimer(10);return result;
 }

 std::unique_ptr<SidPlayerFxPanel> fxPanel;
 std::vector<juce::Component::SafePointer<juce::Component>> fxHidden;
 juce::Component::SafePointer<juce::Component> fxReturn;
 bool gridOpen=false;
 int markerBank=0;juce::ValueTree markerRow;
 bool syncMarkerBank(){const auto row=proc.currentSidEntry();const auto current=juce::isPositiveAndBelow(row,int(playlistRows.size()))?playlistRows[size_t(row)]:juce::ValueTree();if(current==markerRow)return false;markerRow=current;markerBank=0;return true;}
 bool fxOpen()const{return fxPanel&&fxPanel->isVisible();}
#if defined(BISCOT_PORTABLE_PLAYER)
 bool isTransportHistoryKey(const juce::KeyPress& key)const{
  const auto chord=shortcuts::fromKey(key);const auto& settings=shortcutSettings;
  if(!settings)return false;
  const auto navigation=[](int command){for(const auto* id:{"sidCtlBack","sidCtlForward","sidCtlPlayerBack","sidCtlPlayerForward","sidCtlSliceBack","sidCtlSliceForward","sidCtlCapturePrev","sidCtlCaptureNext","sidCtlSliceSelectPrev","sidCtlSliceSelectNext","sidCtlSliceInfo","sidCtlPrevFile","sidCtlNextFile","sidCtlPrevSong","sidCtlNextSong","sidCtlCaptureLoop","sidCtlSongLoop","sidCtlPlaylistLoop","sidCtlScrubZoomIn","sidCtlScrubZoomOut","sidCtlSliceGlobal","sidCtlToggle","sidCtlList"})if(command==shortcuts::indexOf(id))return true;return false;};
  bool found=false;
  for(const auto scope:{shortcuts::sidGridScope,shortcuts::sidPlayerAreaScope,shortcuts::sidListScope}){const int command=settings->assigned(chord,scope);if(command>=0){if(!navigation(command))return false;found=true;}}
  return found;
 }
#endif

 // Only commands which make sense on an FX grid are dispatched with the
 // same SID-grid scope. FX navigation owns Ctrl+Up/Down and FX reorder.
 // Commands requiring a visible player control return there first.
 bool sharedFxKey(const juce::KeyPress& key,bool typing){
#if defined(BISCOT_PORTABLE_PLAYER)
  if(shortcuts::isHostUndoKey(key)){if(onHistoryUndo)onHistoryUndo(key.getModifiers().isShiftDown());return true;}
  if(onHistoryCheckpoint&&!isTransportHistoryKey(key))onHistoryCheckpoint();
#endif
  const auto chord=shortcuts::fromKey(key);using K=juce::KeyPress;
  if(!shortcutSettings){if(chord==shortcuts::Chord{'M',shortcuts::ctrl|shortcuts::shift}){handleMetronomeShortcut(juce::Component::getCurrentlyFocusedComponent());return true;}if(chord==shortcuts::Chord{'F',shortcuts::alt}){closePlayerFx();return true;}return false;}
  if(shortcutSettings->get("sidCtlPlayerFx")==chord){closePlayerFx();return true;}
  if(typing&&((chord.mods==0&&!shortcuts::isFunctionKey(chord.code))||(chord.mods==shortcuts::ctrl&&(chord.code=='C'||chord.code=='V'||chord.code=='X'||chord.code=='A'))))return false;
  // FX-scoped assignments have already been dispatched by the FX panel.
  const auto m=chord.mods,k=chord.code;
  const auto listCommand=shortcutSettings->assigned(chord,shortcuts::sidListScope);
  if(k==K::deleteKey||listCommand==shortcuts::indexOf("sidCtlListDelete")||listCommand==shortcuts::indexOf("sidCtlListClear"))return !typing;
  if(m==0&&k>=K::F1Key&&k<=K::F8Key)return true;
  // Preserve FX large-value keys.
  if(m==shortcuts::alt&&(k==K::pageUpKey||k==K::pageDownKey))return false;
  int assigned=shortcutSettings->assigned(chord,shortcuts::sidGridScope);
  const bool playerArea=assigned<0;
  if(playerArea)assigned=shortcutSettings->assigned(chord,shortcuts::sidPlayerAreaScope);
  if(assigned<0){if(shortcutSettings->samplerPageForPlayer(chord,shortcuts::sidGridScope)>=0){closePlayerFx();return handleKey(key,&grid);}return false;}
  auto is=[&](const char* id){return assigned==shortcuts::indexOf(id);};
  if(is("sidCtlPlaylistNext")||is("sidCtlPlaylistPrevious")){const int next=proc.sidPlaylistTabIndex()+(is("sidCtlPlaylistNext")?1:-1);if(next<0||next>=proc.sidPlaylistTabCount())return true;}
  const std::string_view commandId=shortcuts::definitions[size_t(assigned)].id;
  if(commandId.starts_with("sidCtlMarker")||commandId.starts_with("sidCtlInfo")&&commandId!="sidCtlInfo"||is("sidCtlPlaylistName")||is("sidCtlPositionInfo")||is("sidCtlRememberPosition"))return handleKey(key,&playlist,true);
  if(is("sidCtlSplitSlice")&&typing)return false;
  if(is("sidCtlSliceInfo")){report(proc.sidSliceInformation());return true;}
  if(is("sidCtlSliceSelectPrev")||is("sidCtlSliceSelectNext")||is("sidCtlSliceMerge")){return handleKey(key,&playlist,true);}
  if(is("sidCtlSliceGlobal")){toggleSliceContextWithSpeech();return true;}
  if(is("sidCtlSeekInterval")||is("sidCtlSliceSeekInterval")){closePlayerFx();beginSeekInterval(juce::Component::getCurrentlyFocusedComponent(),is("sidCtlSliceSeekInterval"));return true;}
  if(is("sidCtlMetronome")){handleMetronomeShortcut(juce::Component::getCurrentlyFocusedComponent());return true;}
  if(is("sidCtlTheme")){toggleTheme(juce::Component::getCurrentlyFocusedComponent());return true;}
  for(const char* id:{"sidCtlBack","sidCtlForward","sidCtlSliceBack","sidCtlSliceForward","sidCtlCapturePrev","sidCtlCaptureNext","sidCtlCaptureNearestPrev","sidCtlCaptureNearestNext","sidCtlJumpSliceStart","sidCtlJumpSliceEnd","sidCtlCaptureLoop","sidCtlSongLoop","sidCtlPlaylistLoop","sidCtlScrubZoomIn","sidCtlScrubZoomOut","sidCtlCaptureStart","sidCtlCaptureEnd","sidCtlRewind","sidCtlSliceCopy","sidCtlSliceCut","sidCtlSlicePaste","sidCtlCompare","sidCtlGridInfinite","sidCtlPlay","sidCtlPause","sidCtlPlaylistSave","sidCtlLock","sidCtlPrevFile","sidCtlNextFile","sidCtlPrevSong","sidCtlNextSong"}){
   if(is(id)){
    if(typing&&m==0&&!shortcuts::isFunctionKey(k))return false;
    if(((is("sidCtlCaptureStart")||is("sidCtlCaptureEnd"))&&proc.sidSliceUiSnapshot().mode>0)||(is("sidCtlPlaylistSave")&&proc.currentSidPlaylistFile()==juce::File())){closePlayerFx();return handleKey(key,&grid);}
    return handleKey(key,playerArea?static_cast<juce::Component*>(&playlist):static_cast<juce::Component*>(&grid),true);
   }
  }

  // Do not steal bare FX-grid navigation, parameter editing or typing.
  if(is("sidCtlPlayerBack")||is("sidCtlPlayerForward")||is("sidCtlVolumeUp")||is("sidCtlVolumeDown")||is("sidCtlReset")||is("sidCtlSliceClear")||is("sidCtlAuto")||is("sidCtlAutoAlias"))return false;
  // Dialogs, song pages and other player views need their own visible controls.
  closePlayerFx();return handleKey(key,playerArea||is("sidCtlPauseRow")?static_cast<juce::Component*>(&playlist):static_cast<juce::Component*>(&grid));
 }
 void openPlayerFx(juce::Component* source,bool restoring=false){
  if(fxOpen())return;if(proc.sidEntryLocked()){proc.sidPlayerUi.fxOpen=false;if(!restoring)report("SID locked. FX unavailable");return;}if(!proc.sidActive.load()){report("No SID selected");return;}rememberFocus(source);fxReturn=source;proc.sidPlayerUi.fxOpen=true;fxHidden.clear();returningFromDialog=true;
  for(int i=0;i<getNumChildComponents();++i){auto* c=getChildComponent(i);if(c!=fxPanel.get()&&c->isVisible()){fxHidden.emplace_back(c);c->setVisible(false);}}
  proc.setSidGridEditing(!proc.sidEntryLocked());fxPanel->setBounds(getLocalBounds());fxPanel->setVisible(true);fxPanel->toFront(false);if(restoring){fxPanel->prepareHostRestore();}else{returningFromDialog=false;fxPanel->activate();}repaint();
 }
 void closePlayerFx(){if(!fxOpen())return;proc.sidPlayerUi.fxOpen=false;fxPanel->suspendUiTracking();returningFromDialog=true;fxPanel->setVisible(false);for(auto& safe:fxHidden)if(auto* c=safe.getComponent())c->setVisible(true);fxHidden.clear();syncPlaylist();syncSongs();auto* target=fxReturn.getComponent();if(!target||!target->isShowing()||!target->isEnabled())target=&playlist;lastAreaFocus=nullptr;rememberFocus(target);target->grabKeyboardFocus();returningFromDialog=false;announceArea(target);repaint();}

 // Same native Grid / Value / Edit controls as the main BiscotEditor. Override
 // the child key handlers before ComboBox/Slider can consume navigation keys.
 struct Grid final : juce::ComboBox {
  SidPlayerPanel& owner;
  explicit Grid(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this);}
  void focusGained(FocusChangeType c) override {juce::ComboBox::focusGained(c);owner.recordControlFocus(this);owner.announceArea(this);}
 } grid{*this}, lengthMode{*this}, openMenu{*this}, saveMenu{*this};
 struct Value final : juce::Slider {
  SidPlayerPanel& owner;
  explicit Value(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this);}
  void focusGained(FocusChangeType c) override {juce::Slider::focusGained(c);owner.recordControlFocus(this);const auto i=owner.index();if(curveRow(i)||i==compareGridIndex||i==sidTriggerIndex||sidPlayerChoices(gridParameter(i)))announceToActiveScreenReader(*this,owner.labelFor(owner.selected));}
 } value{*this};
 struct GlobalVolume final:juce::Slider {
  SidPlayerPanel& owner;
  explicit GlobalVolume(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k)override{return owner.handleKey(k,this)||juce::Slider::keyPressed(k);}
  void focusGained(FocusChangeType c)override{setValue(owner.proc.globalVolume(),juce::dontSendNotification);juce::Slider::focusGained(c);owner.recordControlFocus(this);}
 } globalVolume{*this};
 struct Edit final : juce::TextEditor {
  SidPlayerPanel& owner;
  explicit Edit(SidPlayerPanel& p):juce::TextEditor("Edit"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextEditor::keyPressed(k);}
  void focusGained(FocusChangeType c) override {juce::TextEditor::focusGained(c);selectAll();owner.recordControlFocus(this);}
 } edit{*this};
 struct Info final : juce::TextEditor {
  SidPlayerPanel& owner;
  explicit Info(SidPlayerPanel& p):juce::TextEditor("SID Information"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextEditor::keyPressed(k);}
  void focusGained(FocusChangeType c) override {owner.refreshInfo();juce::TextEditor::focusGained(c);owner.recordControlFocus(this);owner.announceArea(this);}
 } info{*this};
 bool durationDialog=false;
 juce::Component::SafePointer<SidChipSelector> chipSelector;
 // This alert is a separate peer, not an editor child. Listen at the
 // actual focused buttons as well as the alert, and provide a scoped
 // physical Escape fallback when a Windows host filters the key event.
 class PlaylistCloseAlert : public KeyboardAlertWindow, private juce::Timer {
  bool escapeWasDown=false;
  void timerCallback() override {
   if(!isCurrentlyModal()){stopTimer();return;}
   const bool down=juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey);
   const bool pressed=down&&!escapeWasDown;escapeWasDown=down;
   if(!pressed||juce::Component::getCurrentlyModalComponent()!=this||!isShowing())return;
   const auto* peer=getPeer();
   if(!hasKeyboardFocus(true)&&(!peer||!peer->isFocused()))return;
   const auto mods=juce::ModifierKeys::getCurrentModifiersRealtime();
   if(!mods.isShiftDown()&&!mods.isCtrlDown()&&!mods.isAltDown()&&!mods.isCommandDown()){
    stopTimer();exitModalState(0);
   }
  }
 public:
  using KeyboardAlertWindow::KeyboardAlertWindow;
  ~PlaylistCloseAlert() override {stopTimer();}
  void enterModalState(bool takeFocus=true,juce::ModalComponentManager::Callback* callback=nullptr,bool deleteWhenDismissed=false){
   KeyboardAlertWindow::enterModalState(takeFocus,callback,deleteWhenDismissed);armEscape();
  }
  void armEscape(){
   // KeyboardAlertWindow already owns the sole KeyListener and unregisters it.
   interceptEscapeFromChildren();
   escapeWasDown=juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey);
#if JUCE_WINDOWS
   startTimer(10);
#endif
  }
 };
 class ExportCompleteAlert final : public juce::AlertWindow, private juce::KeyListener {
  juce::TextButton* open=nullptr;juce::TextButton* cancel=nullptr;
  bool dispatch(const juce::KeyPress& k){
   if(isPlainEscape(k)){exitModalState(0);return true;}
   if(k.getKeyCode()==juce::KeyPress::tabKey&&!k.getModifiers().isCtrlDown()&&!k.getModifiers().isAltDown()&&!k.getModifiers().isCommandDown()){
    if(open&&cancel)(open->hasKeyboardFocus(true)?cancel:open)->grabKeyboardFocus();
    return true;
   }
   if(k.getKeyCode()==juce::KeyPress::returnKey){exitModalState(cancel&&cancel->hasKeyboardFocus(true)?0:1);return true;}
   return false;
  }
  bool keyPressed(const juce::KeyPress& k,juce::Component*) override{return dispatch(k);}
 public:
  ExportCompleteAlert(const juce::String& path,juce::Component* parent):juce::AlertWindow("Audio export complete",path,juce::MessageBoxIconType::NoIcon,parent){
   addButton("Open exported audio folder",1);addButton("Cancel",0);
   for(int i=0;i<getNumChildComponents();++i)if(auto* b=dynamic_cast<juce::TextButton*>(getChildComponent(i))){
    if(b->getButtonText()=="Cancel")cancel=b;else open=b;b->addKeyListener(this);
   }
  }
  ~ExportCompleteAlert()override{if(open)open->removeKeyListener(this);if(cancel)cancel->removeKeyListener(this);}
  bool keyPressed(const juce::KeyPress& k)override{return dispatch(k)||juce::AlertWindow::keyPressed(k);}
  void focusOpen(){if(open)open->grabKeyboardFocus();}
 };
 juce::File pendingExportComplete;
  juce::Component::SafePointer<KeyboardAlertWindow> playlistCloseDialog;
 bool metronomePressPending=false;
 unsigned metronomePressSerial=0;

 struct Button final : juce::TextButton {
  SidPlayerPanel& owner;
  Button(SidPlayerPanel& p,const juce::String& name):juce::TextButton(name),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextButton::keyPressed(k);}
  void focusGained(FocusChangeType c) override {juce::TextButton::focusGained(c);owner.recordControlFocus(this);}
 };
 juce::StringArray playlistNames;
 std::vector<juce::StringArray> playlistColumns;
 std::vector<juce::ValueTree> playlistRows;
 std::vector<std::pair<int,bool>> displayRows; // song index; legacy pause flag is always false
 SidPlaylistSelection marks;
 SidPlaylistTypeAhead listSearch;
 std::vector<std::pair<std::vector<juce::ValueTree>,SidPlaylistSelection>> tabMarks;
 juce::Label tabStrip;
 void resetListSearch(){listSearch.reset();}
 void rememberTabMarks(){if(playlistRows.empty())return;for(auto& item:tabMarks)if(item.first==playlistRows){item.second=marks;return;}tabMarks.emplace_back(playlistRows,marks);}
 void restoreTabMarks(){marks.clear();for(const auto& item:tabMarks)if(item.first==playlistRows){marks=item.second;break;}refreshMarks();}
 bool searchPlaylist(juce::juce_wchar ch){
  if(!juce::CharacterFunctions::isLetter(ch))return false;
  const int current=playlist.getSelectedRow();
  const auto match=listSearch.next(char32_t(juce::CharacterFunctions::toLowerCase(ch)),current,int(playlistRows.size()),juce::Time::getMillisecondCounter(),[&](int row,const std::u32string& prefix){
   const auto title=playlistRows[size_t(row)].getProperty("title",playlistRows[size_t(row)].getProperty("file")).toString();
   if(size_t(title.length())<prefix.size())return false;
   for(size_t i=0;i<prefix.size();++i)if(char32_t(juce::CharacterFunctions::toLowerCase(title[int(i)]))!=prefix[i])return false;
   return true;
  });
  if(match>=0&&match!=current)playlist.selectRow(match);
  return true;
 }
 void updateTabStrip(){auto names=proc.sidPlaylistTabNames();const int active=proc.sidPlaylistTabIndex();if(juce::isPositiveAndBelow(active,names.size()))names.set(active,"["+names[active]+"]");tabStrip.setText(names.joinIntoString("   |   "),juce::dontSendNotification);}

 bool extendingSelection=false;
 struct PlaylistList final : juce::ListBox {
  SidPlayerPanel& owner;
  explicit PlaylistList(SidPlayerPanel& p):juce::ListBox("SID List"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::ListBox::keyPressed(k);}
  void focusLost(FocusChangeType c) override {owner.resetListSearch();juce::ListBox::focusLost(c);}
  void modifierKeysChanged(const juce::ModifierKeys& keys) override {if(!keys.isShiftDown())owner.marks.endRange();juce::Component::modifierKeysChanged(keys);}
  void focusGained(FocusChangeType c) override {owner.updateCurrentRowAccessibility(true);juce::ListBox::focusGained(c);owner.recordControlFocus(this);owner.announceArea(this);}
 } playlist{*this};
#if defined(BISCOT_PORTABLE_PLAYER)
 Button audioSettingsButton{*this,"Audio Settings"},vstFolderButton{*this,"VST3 Folder"},shortcutEditButton{*this,"Edit Shortcuts"};
 void choosePortableVstFolder(){
  if(chooser||durationDialog)return;rememberFocus(&vstFolderButton);returningFromDialog=true;durationDialog=true;
  auto* dialog=new PlaylistCloseAlert("VST3 Folder",{},juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("folder",portableVstFolder().getFullPathName(),"VST3 folder");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Browse",2);dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog](int result){if(!safe)return;safe->durationDialog=false;
   if(result==2){juce::MessageManager::callAsync([safe]{if(safe)safe->browsePortableVstFolder();});return;}
   if(result==1){const auto text=dialog->getTextEditorContents("folder").trim();auto folder=text.isEmpty()?biscotDataRoot().getChildFile("VST3"):juce::File::isAbsolutePath(text)?juce::File(text):biscotDataRoot().getChildFile(text);safe->dialogResult=setPortableVstFolder(folder)?"VST3 folder updated":"Invalid VST3 folder";}
   safe->lastFocus=&safe->vstFolderButton;safe->restoreFocus();
  }),true);if(auto* field=dialog->getTextEditor("folder")){field->grabKeyboardFocus();field->selectAll();}
 }
 void browsePortableVstFolder(){
  if(chooser)return;returningFromDialog=true;
  chooser=std::make_unique<juce::FileChooser>("Select VST3 folder",portableVstFolder(),"*",true);
  chooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe=juce::Component::SafePointer<SidPlayerPanel>(this)](const juce::FileChooser& f){if(!safe)return;auto result=f.getResult();juce::MessageManager::callAsync([safe,result]{if(!safe)return;safe->chooser.reset();safe->lastFocus=&safe->vstFolderButton;safe->restoreFocus();if(result.isDirectory())safe->report(setPortableVstFolder(result)?"VST3 folder updated":"Cannot save VST3 folder");});});
 }
#endif
 Button trackerButton{*this,"Tracker"},lengthButton{*this,"HVSC"},exportButton{*this,"Export Audio"},listenExportButton{*this,"Play exported audio"},fxButton{*this,"Player FX"};
 std::unique_ptr<SidWavExportJob> exportJob;
 int playlistRevision=-1;
 bool updatingPlaylist=false;
 int getNumRows() override {return playlistNames.size();}
 juce::String getNameForRow(int row) override {
  return juce::isPositiveAndBelow(row,playlistNames.size())?(marks.marked(row)?juce::String("Selected. "):juce::String())+playlistNames[row]+".  "+juce::String(row+1)+" of "+juce::String(playlistNames.size()):juce::String();
 }
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow) override {if(selectedRow)g.fillAll(juce::Colour(0xff365d82));else if(marks.marked(row))g.fillAll(juce::Colour(0xff25473a));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
 juce::String currentRowTitle(){const int row=playlist.getSelectedRow();if(juce::isPositiveAndBelow(row,getNumRows()))return getNameForRow(row);const int current=proc.currentSidEntry();for(int i=0;i<int(displayRows.size());++i)if(displayRows[size_t(i)].first==current)return getNameForRow(i);return playlistNames.isEmpty()?juce::String("Empty"):juce::String("No row selected");}
 void updateCurrentRowAccessibility(bool entering=false){
  const auto rowTitle=currentRowTitle();const auto title=playlist.getTitle();
  // Retain the entry prefix until a real row/label change; never emit a
  // native title change for a repeated navigation key at the same row.
  if(!entering&&(title==rowTitle||title=="List. "+rowTitle))return;
  const auto next=(entering?juce::String("List. "):juce::String())+rowTitle;
  if(title!=next)playlist.setTitle(next);
 }
 void selectedRowsChanged(int row) override {
  if(updatingPlaylist||row<0||row>=playlistNames.size())return;
  if(!juce::isPositiveAndBelow(row,int(displayRows.size())))return;
  const int song=displayRows[size_t(row)].first;
  updateCurrentRowAccessibility();
  if(song==proc.currentSidEntry())return;
  if(!extendingSelection)marks.endRange();
  const auto error=song==proc.currentSidEntry()?juce::String():proc.selectSidEntry(song,true);syncPlaylist();syncSongs();
  if(error.isNotEmpty())report(error);else if(proc.sidPlaylistSaveFailed.load())report("Playlist could not be saved. "+getNameForRow(row));else announceToActiveScreenReader(playlist,getNameForRow(row));
 }
 void syncPlaylist(bool /*preserveSliceSelection*/=false){
  updatingPlaylist=true;updateTabStrip();auto rows=proc.sidPlaylistRows();
  // ValueTree identity survives edits to the row text (lock, trim, duration).
  // Never apply old marks to a different playlist or to shifted row indices.
  const bool samePrefix=rows.size()>=playlistRows.size()&&std::equal(playlistRows.begin(),playlistRows.end(),rows.begin());
  if(!samePrefix){marks.clear();resetListSearch();}
  const auto oldDisplay=displayRows;
  playlistRows=std::move(rows);
  syncMarkerBank();
  juce::StringArray songs,names;auto columns=proc.sidEntryColumns(&songs);playlistColumns.clear();displayRows.clear();int row=-1;
  for(int i=0;i<std::min({songs.size(),int(playlistRows.size()),int(columns.size())});++i){const auto entry=playlistRows[size_t(i)];
   const auto ms=std::max<std::int64_t>(0,juce::int64(entry.getProperty("pauseAfterMs",entry.getProperty("pauseBeforeMs",0))));
   const auto intro=std::max<std::int64_t>(0,juce::int64(entry.getProperty("introMs",0)));
   names.add(songs[i]+".  "+(intro>0?juce::String("Intro, ")+pauseText(intro)+" seconds.  ":juce::String())+"Tail, "+pauseText(ms)+" seconds");playlistColumns.push_back(columns[size_t(i)]);displayRows.emplace_back(i,false);if(i==proc.currentSidEntry())row=names.size()-1;}


  if(oldDisplay!=displayRows)marks.clear();marks.resize(names.size());
  const bool hadListFocus=playlist.hasKeyboardFocus(true);const bool changed=!(names==playlistNames);
  if(changed){playlistNames=names;playlist.updateContent();}
  if(row>=0&&row<playlistNames.size()){if(playlist.getSelectedRow()!=row)playlist.selectRow(row,true,true);}else if(playlist.getSelectedRow()>=0)playlist.deselectAllRows();
  proc.sidPlayerUi.pauseSelected=false;playlistRevision=proc.sidPlaylistRevision.load();updatingPlaylist=false;updateCurrentRowAccessibility();playlist.repaint();
  if(changed&&hadListFocus&&!chooser&&!durationDialog&&!returningFromDialog&&!fxOpen()){if(!playlist.hasKeyboardFocus(true))playlist.grabKeyboardFocus();if(auto* handler=playlist.getAccessibilityHandler())handler->grabFocus();}
  const bool locked=proc.sidEntryLocked();const bool unavailable=locked||playlistNames.isEmpty();const bool inGrid=grid.hasKeyboardFocus(true)||value.hasKeyboardFocus(true)||edit.hasKeyboardFocus(true);if(unavailable&&inGrid&&isShowing())playlist.grabKeyboardFocus();const bool closedByLock=unavailable&&gridOpen;if(unavailable)gridOpen=false;
  if(!fxOpen()){const bool show=gridOpen&&!unavailable;grid.setVisible(show);value.setVisible(show);edit.setVisible(show);}grid.setEnabled(!unavailable);value.setEnabled(!unavailable);edit.setEnabled(!unavailable);lengthMode.setEnabled(!locked);fxButton.setEnabled(!locked);if(closedByLock)resized();repaint();
 }

 void refreshMarks(){updateCurrentRowAccessibility();playlist.repaint();}
 void deleteMarkedRows(){
  auto rows=marks.rows();const int old=playlist.getSelectedRow();if(rows.empty()&&old>=0)rows.push_back(old);if(rows.empty())return;
  std::vector<int> songs;for(int r:rows)if(juce::isPositiveAndBelow(r,int(displayRows.size())))songs.push_back(displayRows[size_t(r)].first);
  marks.clear();auto error=proc.removeSidEntries(std::move(songs));syncPlaylist();syncSongs();
  if(error.isNotEmpty())report(error);else if(proc.sidPlaylistSaveFailed.load())report("Removed from list. Playlist could not be saved");else if(playlistNames.isEmpty())report("Playlist empty");else if(playlist.getSelectedRow()>=0)announceToActiveScreenReader(playlist,currentRowTitle());
 }
 juce::File file;
 std::unique_ptr<juce::FileChooser> chooser;
 juce::Component::SafePointer<juce::Component> lastFocus, gridFocus, playerFocus;
 bool gridArea(juce::Component* c)const{return c==&grid||c==&value||c==&edit;}
 // Fixed IDs, independent of disabled controls and of Tab order.
#if defined(BISCOT_PORTABLE_PLAYER)
 std::array<juce::Component*,22> focusSlots(){return {&grid,&value,&edit,&openMenu,&playlist,&playlist,&info,&lengthMode,nullptr,&lengthButton,&openMenu,&saveMenu,&exportButton,&fxButton,&playlist,&listenExportButton,&audioSettingsButton,&vstFolderButton,&shortcutEditButton,&openMenu,&globalVolume,&trackerButton};}
#else
 std::array<juce::Component*,19> focusSlots(){return {&grid,&value,&edit,&openMenu,&playlist,&playlist,&info,&lengthMode,nullptr,&lengthButton,&openMenu,&saveMenu,&exportButton,&fxButton,&playlist,&listenExportButton,&openMenu,&globalVolume,&trackerButton};}
#endif
 juce::Component* focusSlot(int id){auto slots=focusSlots();auto* target=slots[size_t(std::clamp(id,0,int(slots.size())-1))];return target?target:&lengthButton;}
 void rememberFocus(juce::Component* c){
  if(!c)return;auto slots=focusSlots();auto it=std::find(slots.begin(),slots.end(),c);if(it==slots.end())return;
  const int id=c==&playlist?5:int(it-slots.begin());lastFocus=c;proc.sidPlayerUi.focus=id;
  if(gridArea(c)){gridFocus=c;proc.sidPlayerUi.gridFocus=id;}else{playerFocus=c;proc.sidPlayerUi.playerFocus=id;}
 }
 bool returningFromDialog=false,focusRestorePending=false,exportNameDialog=false;
 bool hostRestorePending=true,hostFocusKnown=false,hostClosing=false;
 juce::String dialogResult;
 bool conciseDialogResult=false;
 juce::Label heading,status,hints;
 int chip=0,page=1,selected=0,stepIndex=0,autoState=-1,sidOperatorPage=2,oplVoiceIndex=0;
 bool lastOplGrid=false;
 std::array<std::vector<size_t>,8> oplGroups,oplSliceGroups;
 std::array<std::vector<size_t>,sidMaxChips+1> allMasterGroups,allMasterSliceGroups,hybridMasterGroups,hybridMasterSliceGroups;
 std::array<std::vector<size_t>,9> oplVoiceGroups,oplVoiceSliceGroups;
 bool updating=false;
 std::array<int,8> lastSelected{};
 std::array<std::vector<size_t>,8> groups;
 std::array<std::array<std::vector<size_t>,8>,sidMaxChips-1> extraGroups;
 std::array<int,14> steps{{1,2,5,10,20,50,100,200,500,1000,2000,5000,10000,20000}};
 IncrementalParameterSearch search;
 juce::Rectangle<int> drawingArea;
 static constexpr int rowsPerColumn=8;
 // UI-only: comparison is an audition switch, not an automatable mix value.
 static constexpr size_t compareGridIndex=sidPlayerParameters.size();
 static constexpr size_t curveFirst=compareGridIndex+1;
 static constexpr size_t sliceStartGridIndex=curveFirst+sidPlayerParameters.size(),sliceEndGridIndex=sliceStartGridIndex+1;
 static constexpr size_t chipGridIndex=sliceEndGridIndex+1;
 static constexpr SidPlayerParameter chipGridParameter{"chipUI","Sound Chip",1,0,float(sidMaxChips),1,0};
 static bool boundaryRow(size_t i){return i==sliceStartGridIndex||i==sliceEndGridIndex;}
 static bool curveRow(size_t i){return i>=curveFirst&&i<sliceStartGridIndex;}
 static constexpr SidPlayerParameter sliceStartGridParameter{"sliceStartUI","Slice Start",1,0,float(sidCaptureMaxSeconds),.001f,0};
 static constexpr SidPlayerParameter sliceEndGridParameter{"sliceEndUI","Slice End",1,0,float(sidCaptureMaxSeconds),.001f,0};
 static size_t curveParameter(size_t i){return i-curveFirst;}
 static constexpr SidPlayerParameter curveGridParameter{"sliceCurveUI","Curve",0,0,float(sidSliceCurveCount-1),1,float(sidSliceDefaultCurve)};
 BiscotProcessor::SidSliceUiSnapshot sliceUi;
 int sliceMode=0,sliceNumber=0;
 std::array<std::array<std::vector<size_t>,8>,sidMaxChips> sliceGroups;
 static constexpr SidPlayerParameter compareGridParameter{"sidCompareUI","SID Compare",1,0,1,1,1};
 static const SidPlayerParameter& gridParameter(size_t i){return i==chipGridIndex?chipGridParameter:boundaryRow(i)?(i==sliceStartGridIndex?sliceStartGridParameter:sliceEndGridParameter):curveRow(i)?curveGridParameter:i==compareGridIndex?compareGridParameter:sidPlayerParameters[i];}
 static size_t gridBase(size_t i){return i==chipGridIndex||i==compareGridIndex||curveRow(i)||boundaryRow(i)?i:sidBaseParameter(i);}
 static constexpr const char* names[]{"File and transport","Operator 1","Operator 2","Operator 3","Digi","Filter","Effects","Master"};
 static int maxStepIndex(size_t i){return sidIsFineCutoff(i)?13:gridParameter(i).step<1.f?8:4;}
 static juce::String numericText(size_t i,double value){if(i==chipGridIndex)return value==sidMaxChips?"YM3812":"SID "+juce::String(int(value)+1);if(sidIsOpl(i))return gridParameter(i).min<0&&gridParameter(i).initial==-1&&value<0?"Original":juce::String(value,gridParameter(i).step<.1f?2:gridParameter(i).step<1.f?1:0);if(boundaryRow(i))return juce::String(value,3);if(sidIsWaveVolume(i))return juce::String(value,1).replaceCharacter('.',',');if(i>=sidNoiseSynthesisFirst&&i<sidWaveVolumeFirst){const auto f=(i-sidNoiseSynthesisFirst)%sidNoiseFieldCount;return juce::String(value,f==0||f==8?1:f>=4&&f<=7?0:3).replaceCharacter('.',',');}return gridParameter(i).step<1.f?juce::String(value,(i==sidNoiseCharacterIndex||sidIsFineCutoff(i))?3:sidIsNoisePitch(i)?1:2).replaceCharacter('.',','):juce::String(juce::roundToInt(value));}
 static juce::String formatted(size_t i,double v){
  if(i==chipGridIndex)return numericText(i,v);
  if(sidIsChipVolume(i))return juce::String(v,1)+" %";
  if(sidIsOplFxSend(i))return juce::String(juce::roundToInt(v))+" %";
  if(sidIsOpl(i)){const auto f=i-sidOplFirst;if(gridParameter(i).initial==-1&&v<0)return "Original";const int n=int(std::lround(v));
   if(f>=oplGlobalCount&&f<oplCount){const auto k=(f-oplGlobalCount)%oplVoiceStride;if(k==oplMute||k==oplSolo)return n?"On":"Off";if(k==oplAlgorithm)return n?"Additive":"FM";if(k==oplTranspose)return numericText(i,v)+" semitones";if(k>=oplOp1){const auto slot=(k-oplOp1)%12;if(slot==oplWaveform){constexpr const char* names[]{"Sine","Half sine","Absolute sine","Quarter sine"};return names[std::clamp(n,0,3)];}if(slot==oplKsr||slot==oplSustainMode||slot==oplVibrato||slot==oplTremolo)return n?"On":"Off";}}
   if(f>=2&&f<6)return n?"On":"Off";return numericText(i,v);
  }
  if(boundaryRow(i))return numericText(i,v)+" seconds";
  if(curveRow(i))return sidSliceCurveNames[std::clamp(int(std::lround(v)),0,sidSliceCurveCount-1)];
  if(i==compareGridIndex)return v<.5?"Original":"Compare";
  i=sidBaseParameter(i);
  if(sidIsFxRouting(i)&&!sidIsFxSendLevel(i))return v<.5?"Off (Insert)":"Send";
  if(i==sidTriggerIndex)return v<.25?"Off":v<.75?"Pause":"Play";
  if(i==sidSourceBpmIndex)return numericText(i,v)+" BPM";
  if(i==sidSeekSecondsIndex)return juce::String(juce::roundToInt(v))+" seconds";
  if(i==sidSongStepIndex||i==sidSubsongStepIndex)return v<.5?"Previous":v<1.5?"Idle":"Next";
  if(i==sidSeekStepIndex)return v<.5?"Backward":v<1.5?"Idle":"Forward";
  if(i==sidFilterInputGainIndex||i==sidFilterOutputGainIndex)return juce::String(v,i==sidFilterInputGainIndex?1:2).replaceCharacter('.',',')+" dB";
  if(i==sidNoiseCharacterIndex)return numericText(i,v);
  if(sidIsNoisePitch(i))return numericText(i,v)+" semitones";
  if(sidIsWaveVolume(i))return juce::String(v,1)+" dB";
  if(i>=sidNoiseSynthesisFirst&&i<sidWaveVolumeFirst){const auto f=(i-sidNoiseSynthesisFirst)%sidNoiseFieldCount;
   if(f==0)return juce::String(v,1)+" dB";
   if(f==7){static constexpr const char* labels[]{"AND","XOR","OR","XNOR","NAND","Multiply","Bit Replace"};return labels[std::clamp(int(std::lround(v)),0,6)];}
   if(f>=4&&f<=6)return juce::String(int(std::lround(v)));
   if(f==8)return juce::String(v,1)+" %";
   return juce::String(v,3);
  }
  if(gridParameter(i).step<1.f)return numericText(i,v)+" %";
  const int n=juce::roundToInt(v);
  const juce::String id=gridParameter(i).id;
  if(id.endsWith("Mute")||id.endsWith("Solo")||id=="sidTempoSync"||id=="sidDigiBoost"||id=="sidBypass"||id=="sidDelaySync"||id=="sidDelayPingPong")return n?"On":"Off";
  if(id.endsWith("PanScaleMode")){static constexpr const char* m[]{"Gate + Pitch","Pitch","Held Pitch"};return m[std::clamp(n,0,2)];}
  if(id.endsWith("PanScale"))return n==0?juce::String("0 %"):juce::String(std::abs(n))+(n<0?" Left":" Right");
  if(sidIsWaveChoice(gridParameter(i)))return sidWaveChoiceName(n);
  if(id=="sidFilterEngine")return sidFilterEngineNames[size_t(std::clamp(n,0,int(sidBiscotWarm8580)))];
  if(id=="sidStereoPosition")return editTextFor(i,v);
  if(id=="sidModel"){static constexpr const char* m[]{"Original SID","6581","8580"};return m[std::clamp(n,0,2)];}
  if(id=="sidFilterMode"){static constexpr const char* m[]{"Original SID","None","Low Pass","Band Pass","Low + Band","High Pass","Low + High","Band + High","Low + Band + High"};return m[std::clamp(n,0,8)];}
  if(id=="sidFilterRoute"){static constexpr const char* m[]{"Original SID","None","Op1","Op2","Op1 + Op2","Op3","Op1 + Op3","Op2 + Op3","All operators"};return m[std::clamp(n,0,8)];}
  if(id.endsWith("Output")){static constexpr const char* pairs[]{"1/2","3/4","5/6","7/8","9/10","11/12","13/14"};return pairs[std::clamp(n,0,6)];}
  if(id=="sidDelayDivision"){static constexpr const char* m[]{"1/1","1/2","1/4","1/8","1/16","1/32"};return m[std::clamp(n,0,5)];}
  if(id.endsWith("Pan"))return n==0?juce::String("Center"):juce::String(std::abs(n))+(n<0?" Left":" Right");
  if(id.endsWith("Oct"))return juce::String(n)+" octaves";
  if(id.endsWith("Pitch"))return juce::String(n)+" semitones";
  if(id.endsWith("Fine"))return juce::String(n)+" cents";
  if(id=="sidDelayTime")return juce::String(n)+" ms";
  return juce::String(n)+" %";
 }
 static const char* manualChoices(size_t i){
  if(boundaryRow(i))return nullptr;
  if(curveRow(i))return "Square|Linear|Ease In|Ease Out|Smooth S|Exponential|Logarithmic";
  if(i==compareGridIndex)return "Original|Compare";
  if(i==sidTriggerIndex)return "Off|Pause|Play";
  return sidPlayerChoices(gridParameter(i));
 }
 static juce::String editTextFor(size_t i,double v){
  if(const auto* choices=manualChoices(i)){
   juce::StringArray labels;labels.addTokens(juce::String(choices),"|","");
   return labels[std::clamp(juce::roundToInt(i==sidTriggerIndex?v*2.:v+(sidIsWaveChoice(gridParameter(i))?1.:0.)),0,labels.size()-1)];
  }
  return numericText(i,v);
 }
 void report(const juce::String& text){const auto message=text+(proc.sidPlaylistSaveFailed.load()?". Warning: playlist could not be saved":"");status.setText(message,juce::dontSendNotification);status.setTitle(message);if(fxOpen())fxPanel->playerMessage(message);else if(isShowing())announceToActiveScreenReader(status,message);}
 juce::String lengthLabel(int ms) const {return ms==0?juce::String("0.00"):ms>0?juce::String(sidLengthLabel(ms,true)):proc.sidLengthMode()==SidLengthMode::infinite?juce::String("Infinite"):juce::String("Length unknown");}
 juce::String durationText() const {const int end=proc.sidDurationMs.load();return lengthLabel(end>0?std::max(0,end-proc.sidStartMs.load()):end);}
 void refreshInfo(bool metadata=true){
  const auto text=metadata?proc.nativeSidInformation():proc.nativeSidInformation(false);
  if(info.getText()!=text){info.setText(text,false);info.setDescription(text);info.moveCaretToTop(false);}
 }
 void syncSongs(){
  const auto path=proc.state.state.getProperty("nativeSidPath").toString();file=path.isNotEmpty()?juce::File(path):juce::File();
  lengthMode.setSelectedId(int(proc.sidGridIsEditing()?SidLengthMode::infinite:proc.sidComparingOriginal()?SidLengthMode::database:proc.sidLengthMode())+1,juce::dontSendNotification);refreshInfo(info.hasKeyboardFocus(true));syncSliceMode();syncChip();
 }
 static juce::String pauseText(std::int64_t ms){return juce::String(juce::int64(ms/1000))+"."+juce::String(int(ms%1000)).paddedLeft('0',3);}
 void beginMetronomeSettings(juce::Component* source){
  if(durationDialog||chooser||exportNameDialog)return;
  if(fxOpen()){closePlayerFx();source=juce::Component::getCurrentlyFocusedComponent();}
  const auto config=SidMetronomeSettings::unpack(proc.sidMetronomeSettings.load());
  const double bpm=proc.sidMetronomeBpm.load();
#if defined(BISCOT_PORTABLE_PLAYER)
  auto* dialog=new PlaylistCloseAlert("Metronome",{},juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("bpm",juce::String(bpm>0.?bpm:120.,3),"BPM (20 to 400)");
  dialog->getTextEditor("bpm")->setInputRestrictions(8,"0123456789.");
#else
  auto* dialog=new PlaylistCloseAlert("Metronome",bpm>0.?juce::String("Host BPM: ")+juce::String(bpm,3):juce::String("Host BPM unavailable"),juce::MessageBoxIconType::NoIcon,this);
#endif
  dialog->addTextEditor("volume",juce::String(config.volume),"Volume, percent (0 to 1000)");
  dialog->addTextEditor("beats",juce::String(config.beats),"Beats per bar (1 to 32)");
  dialog->addTextEditor("unit",juce::String(config.unit),"Beat unit (1, 2, 4, 8, 16)");
  dialog->addTextEditor("subdivisions",juce::String(config.subdivisions),"Subdivisions per beat (1 to 8)");
  dialog->addTextEditor("accent",juce::String(config.accent),"Accent, percent (0 off, 1 to 200)");
  dialog->addTextEditor("beatHz",juce::String(config.beatHz),"Beat pitch, Hz (100 to 4000)");
  dialog->addTextEditor("accentHz",juce::String(config.accentHz),"Accent pitch, Hz (100 to 4000)");
  dialog->addTextEditor("length",juce::String(config.lengthMs),"Click length, ms (1 to 100)");
  for(const char* id:{"volume","beats","unit","subdivisions","accent","beatHz","accentHz","length"})if(auto* f=dialog->getTextEditor(id))f->setInputRestrictions(4,"0123456789");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;dialogResult.clear();conciseDialogResult=true;rememberFocus(source?source:static_cast<juce::Component*>(&playlist));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog](int result){
   if(!safe)return;safe->durationDialog=false;
   if(result==1){
    const auto number=[&](const char* id){const auto text=dialog->getTextEditorContents(id).trim();return text.isNotEmpty()&&text.length()<=4&&text.containsOnly("0123456789")?text.getIntValue():-1;};
    const SidMetronomeSettings settings{number("beats"),number("unit"),number("subdivisions"),number("volume"),number("accent"),number("beatHz"),number("accentHz"),number("length")};
#if defined(BISCOT_PORTABLE_PLAYER)
    const auto tempoText=dialog->getTextEditorContents("bpm").trim();const double tempo=tempoText.getDoubleValue();
    const bool tempoValid=tempoText.isNotEmpty()&&tempoText.containsOnly("0123456789.")&&tempoText.indexOfChar('.')==tempoText.lastIndexOfChar('.')&&tempo>=20.&&tempo<=400.;
    if(settings.valid()&&tempoValid){safe->proc.sidMetronomeBpm.store(tempo);safe->proc.sidMetronomeSettings.store(settings.pack());safe->dialogResult="Metronome settings saved";}
#else
    if(settings.valid()){safe->proc.sidMetronomeSettings.store(settings.pack());safe->dialogResult="Metronome settings saved";}
#endif
    else safe->dialogResult="Invalid metronome settings. No changes";
   }
   safe->restoreFocus();
  }),true);
#if defined(BISCOT_PORTABLE_PLAYER)
  if(auto* f=dialog->getTextEditor("bpm")){f->grabKeyboardFocus();f->selectAll();}
#else
  if(auto* f=dialog->getTextEditor("volume")){f->grabKeyboardFocus();f->selectAll();}
#endif
 }
 void handleMetronomeShortcut(juce::Component* source){
  if(durationDialog||chooser||exportNameDialog)return;
  if(metronomePressPending){metronomePressPending=false;++metronomePressSerial;beginMetronomeSettings(source);return;}
  metronomePressPending=true;const auto serial=++metronomePressSerial;
  juce::Timer::callAfterDelay(320,[safe=juce::Component::SafePointer<SidPlayerPanel>(this),serial]{
   if(!safe||!safe->metronomePressPending||safe->metronomePressSerial!=serial)return;
   safe->metronomePressPending=false;
   if(!safe->isShowing()||!safe->proc.sidMode.load()||safe->durationDialog||safe->chooser||safe->exportNameDialog)return;
   const bool next=!safe->proc.sidMetronomeEnabled.load();safe->proc.sidMetronomeEnabled.store(next);safe->report(next?"Metronome on":"Metronome off");
  });
 }
 void beginJumpPosition(juce::Component* source){
  if(durationDialog)return;const double position=proc.sidTransportPosition();const auto rows=proc.sidPlaylistRows();const int row=proc.currentSidEntry();if(position<0.||!juce::isPositiveAndBelow(row,int(rows.size()))){report("Open a SID first");return;}
  const auto entry=rows[size_t(row)];const auto song=proc.sidSong.load();dialogResult.clear();conciseDialogResult=true;
  auto* dialog=new PlaylistCloseAlert({}, {},juce::MessageBoxIconType::NoIcon,this);dialog->addTextEditor("position",juce::String(position,3),"Position, seconds");dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,entry,song](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto seconds=parseSliceSeconds(dialog->getTextEditorContents("position"));safe->dialogResult=safe->sameBoundarySong(entry,song)?safe->proc.jumpNativeSid(seconds):juce::String("Song changed. Position unchanged");safe->syncSliceMode();safe->refreshLabels();}safe->restoreFocus();}),true);if(auto* f=dialog->getTextEditor("position")){f->grabKeyboardFocus();f->selectAll();}
 }
 void beginMixRename(juce::Component* source){
  const auto rows=proc.sidPlaylistRows();const int row=proc.currentSidEntry();if(row<0||row>=int(rows.size())){report("No Mix selected");return;}const auto entry=rows[size_t(row)];if(!entry.getChildWithName("SIDMixSource").isValid()){report("Only Mix items can be renamed");return;}if(bool(entry.getProperty("locked",false))){report("SID locked");return;}
  auto* dialog=new PlaylistCloseAlert({}, {},juce::MessageBoxIconType::NoIcon,this);auto name=entry.getProperty("title").toString();if(name.startsWith("Mix - "))name=name.substring(6);dialog->addTextEditor("name",name,"Mix name");dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,entry](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto rows=safe->proc.sidPlaylistRows();const auto it=std::find(rows.begin(),rows.end(),entry);safe->dialogResult=it==rows.end()?juce::String("Selection changed"):safe->proc.renameSidMix(int(it-rows.begin()),dialog->getTextEditorContents("name"));safe->syncPlaylist();if(safe->dialogResult.isEmpty())safe->dialogResult=safe->currentRowTitle();}safe->restoreFocus();}),true);if(auto* f=dialog->getTextEditor("name")){f->grabKeyboardFocus();f->selectAll();}
 }
 void beginPauseEdit(juce::Component* source){
  if(durationDialog)return;if(proc.sidEntryLocked()){report("SID locked");return;}dialogResult.clear();const int row=proc.currentSidEntry();auto rows=proc.sidPlaylistRows();if(!juce::isPositiveAndBelow(row,int(rows.size()))){report("No SID selected");return;}
  const auto entry=rows[size_t(row)];conciseDialogResult=true;auto* dialog=new PlaylistCloseAlert({}, {},juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("intro",pauseText(std::max<std::int64_t>(0,juce::int64(entry.getProperty("introMs",0)))),"Intro");
  dialog->addTextEditor("pause",pauseText(std::max<std::int64_t>(0,juce::int64(entry.getProperty("pauseAfterMs",entry.getProperty("pauseBeforeMs",0))))),"Tail");dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,entry](int result){if(!safe)return;safe->durationDialog=false;if(result==1){auto text=dialog->getTextEditorContents("pause").trim().replaceCharacter(',','.');const auto ms=sidParsePauseMilliseconds(text.toStdString()),intro=sidParsePauseMilliseconds(dialog->getTextEditorContents("intro").trim().replaceCharacter(',','.').toStdString());auto rows=safe->proc.sidPlaylistRows();auto it=std::find(rows.begin(),rows.end(),entry);if(!ms||!intro||it==rows.end())safe->dialogResult="Invalid intro, tail or selection changed";else{safe->dialogResult=safe->proc.setSidIntro(int(it-rows.begin()),*intro);if(safe->dialogResult.isEmpty())safe->dialogResult=safe->proc.setSidPauseAfter(int(it-rows.begin()),*ms);safe->syncPlaylist();if(safe->dialogResult.isEmpty())safe->dialogResult="Intro and tail saved";}}safe->restoreFocus();}),true);
  if(auto* field=dialog->getTextEditor("intro")){field->grabKeyboardFocus();field->selectAll();}
 }
 void beginFadeEdit(juce::Component* source){
  if(durationDialog)return;if(proc.sidEntryLocked()){report("SID locked");return;}dialogResult.clear();const int row=proc.currentSidEntry();auto rows=proc.sidPlaylistRows();if(!juce::isPositiveAndBelow(row,int(rows.size()))){report("No SID selected");return;}
  const auto entry=rows[size_t(row)];const auto local=proc.sidSliceFadeTarget();const bool slice=local.target.index>=0;
  if(slice&&proc.sidComparingOriginal()){report("Original. Switch to Compare to edit");return;}
  const auto title=slice?juce::String("Slice ")+juce::String(local.target.index+1)+" Fades":juce::String("Song Fades");
  conciseDialogResult=true;auto* dialog=new PlaylistCloseAlert(slice?title:juce::String(),{},juce::MessageBoxIconType::NoIcon,this);if(slice)dialog->setTitle(title);
  juce::StringArray curves;for(auto* name:sidFadeCurves)curves.add(name);
  dialog->addTextEditor("fadeIn",pauseText(slice?local.fade.inMs:std::max<std::int64_t>(0,juce::int64(entry.getProperty("fadeInMs",0)))),slice?title+", Fade in":"Fade in");
  dialog->addComboBox("inCurve",curves,"Fade in curve");dialog->getComboBoxComponent("inCurve")->setSelectedItemIndex(std::clamp(slice?local.fade.inCurve:int(entry.getProperty("fadeInCurve",0)),0,4),juce::dontSendNotification);
  dialog->addTextEditor("fadeOut",pauseText(slice?local.fade.outMs:std::max<std::int64_t>(0,juce::int64(entry.getProperty("fadeOutMs",0)))),"Fade out");
  dialog->addComboBox("outCurve",curves,"Fade out curve");dialog->getComboBoxComponent("outCurve")->setSelectedItemIndex(std::clamp(slice?local.fade.outCurve:int(entry.getProperty("fadeOutCurve",0)),0,4),juce::dontSendNotification);
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,entry,local,slice](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto a=sidParsePauseMilliseconds(dialog->getTextEditorContents("fadeIn").trim().replaceCharacter(',','.').toStdString()),b=sidParsePauseMilliseconds(dialog->getTextEditorContents("fadeOut").trim().replaceCharacter(',','.').toStdString());auto rows=safe->proc.sidPlaylistRows();auto it=std::find(rows.begin(),rows.end(),entry);if(!a||!b||it==rows.end())safe->dialogResult="Invalid fade or selection changed";else{SidSongFade fade{*a,*b,dialog->getComboBoxComponent("inCurve")->getSelectedItemIndex(),dialog->getComboBoxComponent("outCurve")->getSelectedItemIndex()};if(slice){if(fade.inMs==local.fade.inMs&&fade.inCurve==local.fade.inCurve)fade.inOffsetMs=local.fade.inOffsetMs;if(fade.outMs==local.fade.outMs&&fade.outCurve==local.fade.outCurve)fade.outOffsetMs=local.fade.outOffsetMs;}safe->dialogResult=slice?safe->proc.setSidSliceFade(int(it-rows.begin()),local.target,fade):safe->proc.setSidSongFade(int(it-rows.begin()),fade);if(safe->dialogResult.isEmpty())safe->dialogResult=slice?juce::String("Slice ")+juce::String(local.target.index+1)+" fades saved":juce::String("Fades saved");}}safe->restoreFocus();}),true);
  if(auto* field=dialog->getTextEditor("fadeIn")){field->grabKeyboardFocus();field->selectAll();}
 }
 void beginManualLengthEdit(){
  if(durationDialog||proc.sidEntryLocked()||proc.sidComparingOriginal()||proc.sidIsCapturedItem()){syncSongs();return;}
  const auto rows=proc.sidPlaylistRows();const auto row=proc.currentSidEntry();if(!juce::isPositiveAndBelow(row,int(rows.size()))){syncSongs();return;}
  const auto entry=rows[size_t(row)];const auto song=proc.sidSong.load();const int ms=proc.sidManualLength();
  auto* dialog=new PlaylistCloseAlert("Manual length",{},juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("length",ms>0?juce::String(sidLengthLabel(ms,true)):juce::String(),"Duration");dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;rememberFocus(&lengthMode);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,entry,song](int result){if(!safe)return;safe->durationDialog=false;
   if(result==1){const auto ms=parseSidTrimMilliseconds(dialog->getTextEditorContents("length").trim().toStdString());safe->dialogResult=safe->sameBoundarySong(entry,song)?safe->proc.setSidManualLength(ms):juce::String("Selection changed");}
   safe->syncPlaylist();safe->syncSongs();safe->restoreFocus();}),true);
  if(auto* field=dialog->getTextEditor("length")){field->grabKeyboardFocus();field->selectAll();}
 }
 void beginDurationEdit(juce::Component* source){
  if(proc.sidEntryLocked()){report("SID locked");return;}if(proc.sidComparingOriginal()){report("Original. Switch to Compare to edit");return;}if(!proc.sidActive.load()||durationDialog)return;
  const int row=proc.currentSidEntry();const auto song=proc.sidSong.load();const auto path=proc.state.state.getProperty("nativeSidPath").toString();
  const auto trim=proc.sidTrim();auto time=[](int ms){return ms<0?juce::String():ms==0?juce::String("0.00"):juce::String(sidLengthLabel(ms,true));};
  conciseDialogResult=true;auto* dialog=new PlaylistCloseAlert({}, {},juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("start",time(trim[0]),"Start");dialog->addTextEditor("end",time(trim[1]),"End");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,row,song,path](int result){
   if(!safe)return;safe->durationDialog=false;
   if(result==1){
    const auto a=dialog->getTextEditorContents("start").trim(),b=dialog->getTextEditorContents("end").trim();
    const int start=parseSidTrimMilliseconds(a.toStdString()),end=parseSidTrimMilliseconds(b.toStdString());
    if(row!=safe->proc.currentSidEntry()||song!=safe->proc.sidSong.load()||path!=safe->proc.state.state.getProperty("nativeSidPath").toString())safe->dialogResult="Selection changed. Times not saved";
    else if(start< -1||end< -1||end==0)safe->dialogResult="Invalid time. Use 1:23 or decimal seconds, for example 253.720";
    else{auto error=safe->proc.setSidTrim(start,end);safe->syncPlaylist();safe->syncSongs();safe->dialogResult=error.isEmpty()?juce::String("Start and End saved"):error;}
   }
   safe->restoreFocus();
  }),true);
  if(auto* field=dialog->getTextEditor("start")){field->grabKeyboardFocus();field->selectAll();}
 }
 juce::Component* canonicalFocus(juce::Component* c){
  if(!c||c==this)return nullptr;
  for(auto* item:std::array<juce::Component*,4>{&grid,&value,&edit,&info})if(c==item||item->isParentOf(c))return item;
  for(auto* item:focusOrder())if(c==item||item->isParentOf(c))return item;
  return nullptr;
 }
 juce::Component::SafePointer<juce::Component> lastAreaFocus;
 void announceArea(juce::Component* c){
  if(!isShowing()||chooser||exportNameDialog||durationDialog||returningFromDialog)return;
  if(c){const bool editing=gridArea(c)&&!proc.sidEntryLocked();if(editing!=proc.sidGridIsEditing()){proc.setSidGridEditing(editing);syncSongs();}}
  if(c==lastAreaFocus.getComponent())return;lastAreaFocus=c;
  // The list title carries the prefix on focus, before the native row is
  // spoken. Row changes restore the plain title; no second notification.
  if(c==&playlist){updateCurrentRowAccessibility(true);return;}
  const char* word=c==&grid?"Grid":c==&info?"Info":nullptr;
  if(word)announceToActiveScreenReader(*c,c==&grid&&keyboardTheme()?juce::String("Grid. Keyboard"):juce::String(word),true);
 }
 void recordControlFocus(juce::Component* c){if(isShowing()&&hostFocusKnown&&!hostRestorePending&&!hostClosing&&!fxOpen()&&!chooser&&!exportNameDialog&&!durationDialog&&!returningFromDialog)rememberFocus(c);}
 void focusOfChildComponentChanged(FocusChangeType) override {
  if(isShowing()&&hostFocusKnown&&!hostRestorePending&&!hostClosing&&!fxOpen()&&!chooser&&!exportNameDialog&&!durationDialog&&!returningFromDialog){
   if(auto* c=canonicalFocus(juce::Component::getCurrentlyFocusedComponent())){rememberFocus(c);announceArea(c);}
   else {lastAreaFocus=nullptr;proc.setSidGridEditing(false);}
  }
 }
 void restoreFocus(int attempt=0){
  if(fxOpen()||focusRestorePending||!isShowing()||chooser||exportNameDialog||durationDialog)return;
  focusRestorePending=true;
  juce::Timer::callAfterDelay(attempt==0?100:75,[safe=juce::Component::SafePointer<SidPlayerPanel>(this),attempt]{
   if(!safe)return;safe->focusRestorePending=false;if(!safe->isShowing()||safe->fxOpen()||safe->chooser||safe->exportNameDialog||safe->durationDialog)return;
   auto* peer=safe->getPeer();auto* returnFocus=safe->lastFocus.getComponent();
   if(!returnFocus||!returnFocus->isShowing()||!returnFocus->isEnabled())returnFocus=&safe->playlist;
   
   if(!peer||(!peer->isFocused()&&!safe->hasKeyboardFocus(true)&&!safe->forceMenuReturnSpeech)){
    if(attempt<12)safe->restoreFocus(attempt+1);else if(!safe->hostRestorePending)safe->returningFromDialog=false;return;
   }
   auto* now=safe->canonicalFocus(juce::Component::getCurrentlyFocusedComponent());
   if(!safe->returningFromDialog&&now){safe->rememberFocus(now);safe->announceArea(now);return;}
   const bool needsFocus=!returnFocus->hasKeyboardFocus(true);
   if(needsFocus){if(returnFocus!=&safe->playlist&&!safe->conciseDialogResult)juce::AccessibilityHandler::clearCurrentlyFocusedHandler();if(returnFocus==&safe->playlist)safe->updateCurrentRowAccessibility(true);returnFocus->grabKeyboardFocus();}
   if(!returnFocus->hasKeyboardFocus(true)){if(attempt<12)safe->restoreFocus(attempt+1);else if(!safe->hostRestorePending)safe->returningFromDialog=false;return;}
   if(safe->forceMenuReturnSpeech||(needsFocus&&!safe->conciseDialogResult)||returnFocus==&safe->playlist)if(auto* handler=returnFocus->getAccessibilityHandler();handler&&handler->getNativeImplementation())handler->grabFocus();
   safe->rememberFocus(returnFocus);safe->returningFromDialog=false;safe->hostRestorePending=false;safe->hostFocusKnown=true;
   safe->lastAreaFocus=returnFocus;
   const auto label=returnFocus==&safe->grid?safe->labelFor(safe->selected):returnFocus==&safe->playlist?safe->playlist.getTitle():returnFocus->getName();
   const bool hasResult=safe->dialogResult.isNotEmpty();
   // One combined message after native focus settles. A result must include
   // the actual row, not just "Playlist opened" or a count of tracks.
   const auto message=safe->conciseDialogResult?safe->dialogResult:hasResult?safe->dialogResult+". "+(returnFocus==&safe->playlist?safe->currentRowTitle():label):safe->forceMenuReturnSpeech?(returnFocus==&safe->playlist?safe->currentRowTitle():label):juce::String();
   safe->forceMenuReturnSpeech=false;
   safe->conciseDialogResult=false;
   safe->dialogResult.clear();
   if(message.isNotEmpty()){
    const int row=safe->playlist.getSelectedRow();
    juce::Timer::callAfterDelay(180,[safe,target=juce::Component::SafePointer<juce::Component>(returnFocus),message,row]{
     if(!safe||!target||!target->isShowing()||!target->hasKeyboardFocus(true)||safe->returningFromDialog||safe->chooser||safe->exportNameDialog||safe->durationDialog)return;
     if(target.getComponent()==&safe->playlist&&row!=safe->playlist.getSelectedRow())return;
     announceToActiveScreenReader(*target.getComponent(),message,true);
    });
   }
  });
 }
 enum class Dialog { sid, sidFolder, playlistOpen, playlistSetOpen, playlistSave };
 // HVSC jobs belong to the UI, never the audio callback. The job holds a
 // per-root interprocess lock and publishes only fully extracted collections.
 std::unique_ptr<HvscJob> hvscJob;
 juce::Component::SafePointer<PlayerOperationDialog> hvscDialog;
 class SidImportJob final:public juce::Thread {
  juce::Array<juce::File> files;
  juce::File folder;
 public:
  explicit SidImportJob(juce::Array<juce::File> input):juce::Thread("SID folder import"),files(std::move(input)){}
  explicit SidImportJob(juce::File root):juce::Thread("SID folder import"),folder(std::move(root)){progress.store(-1);}
  bool isFolder()const{return folder!=juce::File();}
  ~SidImportJob()override{signalThreadShouldExit();stopThread(-1);}
  std::atomic<bool> completed{false};std::atomic<int> progress{0};
  BiscotProcessor::SidImportResult result;std::vector<BiscotProcessor::SidFolderImport> groups;juce::String error;
  void run()override{
   try{
    if(!isFolder()){result=BiscotProcessor::prepareSidFiles(files,[this](int done,int total){progress.store(total>0?int(100LL*done/total):0);return !threadShouldExit();});}
    else{
     auto ordered=scanPlayerFolders(folder,playerMusicPattern(),[this]{return threadShouldExit();});
     int total=0;for(const auto& group:ordered)total+=group.files.size();
     int processed=0;progress.store(0);
     for(auto& group:ordered){
      auto& list=group.files;
      if(threadShouldExit())break;
      auto prepared=BiscotProcessor::prepareSidFiles(list,[&](int done,int){progress.store(total>0?int(100LL*(processed+done)/total):0);return !threadShouldExit();});
      processed+=list.size();groups.push_back({group.title,std::move(prepared)});
     }
    }
   }
   catch(const std::exception& e){error=juce::String::fromUTF8(e.what());}catch(...){error="Cannot prepare SID files";}
   completed.store(true,std::memory_order_release);
  }
 };
 std::unique_ptr<SidImportJob> sidImportJob;
 juce::Component::SafePointer<PlayerOperationDialog> sidImportDialog;
 int sidImportProgress=-1;
 bool collectionInstalling()const{return hvscInstallJob&&hvscJob!=nullptr;}
 void finishOperationDialog(juce::Component::SafePointer<PlayerOperationDialog>& dialog){
  if(dialog){auto* window=dialog.getComponent();dialog=nullptr;window->exitModalState(1);}
  durationDialog=false;
 }
 bool sidImportAppendAtEnd=false;
 void startSidImport(juce::Array<juce::File> files,bool rememberFileFolder=true,bool appendAtEnd=false){
  if(sidImportJob||collectionInstalling()||files.isEmpty()){restoreFocus();return;}
  if(rememberFileFolder)proc.rememberSidBrowseFolder(files[0].getParentDirectory());
  sidImportAppendAtEnd=appendAtEnd;launchSidImport(std::make_unique<SidImportJob>(std::move(files)));
 }
 void startSidFolderImport(const juce::File& folder){
  if(sidImportJob||collectionInstalling()||!folder.isDirectory()){restoreFocus();return;}
  rememberTabMarks();sidImportAppendAtEnd=false;launchSidImport(std::make_unique<SidImportJob>(folder));
 }
 void launchSidImport(std::unique_ptr<SidImportJob> job){
  sidImportProgress=-2;sidImportJob=std::move(job);
  if(!sidImportJob->startThread()){sidImportJob.reset();dialogResult="Cannot start SID import";restoreFocus();return;}
  durationDialog=true;returningFromDialog=true;
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  auto* dialog=new PlayerOperationDialog("Open SID files",sidImportJob->isFolder()?"Scanning folders":"Preparing SID files, 0 percent",this,[safe]{if(safe&&safe->sidImportJob)safe->sidImportJob->signalThreadShouldExit();});
  sidImportDialog=dialog;dialog->enterModalState(true,nullptr,true);
 }
 void pollSidImport(){
  if(!sidImportJob)return;
  if(!sidImportJob->completed.load(std::memory_order_acquire)||sidImportJob->isThreadRunning()){
   const int progress=sidImportJob->progress.load();if(progress!=sidImportProgress){const bool speak=sidImportProgress<0||progress/10!=sidImportProgress/10;sidImportProgress=progress;if(sidImportDialog)sidImportDialog->updateProgress(progress,progress<0?juce::String("Scanning folders"):"Preparing SID files, "+juce::String(progress)+" percent",speak);}return;
  }
  auto error=sidImportJob->error;const bool cancelled=sidImportJob->threadShouldExit();const auto previousCount=playlistNames.size();const bool folderImport=sidImportJob->isFolder();
  if(error.isEmpty()&&!cancelled){if(sidImportDialog)sidImportDialog->updateProgress(-1,"Updating playlist and song lengths",true);try{error=folderImport?proc.commitSidFolders(std::move(sidImportJob->groups)):proc.commitSidFiles(std::move(sidImportJob->result),sidImportAppendAtEnd);}catch(const std::exception& e){error=juce::String::fromUTF8(e.what());}catch(...){error="Cannot update SID playlist";}}
  sidImportJob.reset();syncPlaylist();if(folderImport)restoreTabMarks();syncSongs();
  if((folderImport&&!cancelled&&!playlistNames.isEmpty())||playlistNames.size()>previousCount){const int row=playlist.getSelectedRow();if(juce::isPositiveAndBelow(row,playlistNames.size()))playlist.scrollToEnsureRowIsOnscreen(row);lastFocus=&playlist;playerFocus=&playlist;}
  dialogResult=cancelled?juce::String("SID import cancelled"):error.isNotEmpty()?error:juce::String("SID opened");status.setText(dialogResult,juce::dontSendNotification);
  finishOperationDialog(sidImportDialog);restoreFocus();
 }

 hvsc::Release hvscRemote;
 int hvscLocal=0,hvscProgress=-2,hvscExtracted=0;
 bool hvscInstallJob=false,hvscExplicitCheck=false,hvscAsk=false,hvscMenuOpen=false;
 juce::String hvscStatus() const {
  if(hvscJob)return hvscInstallJob?"HVSC - Installing":"HVSC - Checking";
  if(hvscLocal<=0)return "HVSC - Not installed";
  auto s="HVSC "+juce::String(hvscLocal);
  if(hvscRemote.version>hvscLocal)return s+" - Update available";
  return hvscRemote.version>0&&hvscRemote.version<=hvscLocal?s+" - Up to date":s;
 }
 void updateHvscButton(){
  const auto label=hvscStatus(),key=shortcutSettings?shortcutSettings->hint("sidCtlLengths"):juce::String();
  lengthButton.setButtonText(label+(key.isEmpty()?juce::String():"  "+key));lengthButton.setName(label);lengthButton.setTitle(label);
 }
 void startHvsc(bool install=false,bool explicitCheck=false){
  if(hvscJob||sidImportJob){if(explicitCheck)report("HVSC operation in progress");return;}
  hvscAsk=false;hvscInstallJob=install;hvscExplicitCheck=explicitCheck;hvscProgress=-2;hvscExtracted=0;
  hvscJob=std::make_unique<HvscJob>(proc.sidRoot(),install,install?hvscRemote:hvsc::Release{});
  if(!hvscJob->startThread()){hvscJob.reset();if(explicitCheck||install)report("Cannot start HVSC operation");}
  else if(install){
   durationDialog=true;returningFromDialog=true;dialogResult.clear();
   juce::Component::SafePointer<SidPlayerPanel> safe(this);
   auto* dialog=new PlayerOperationDialog("HVSC","Downloading HVSC",this,[safe]{if(safe&&safe->hvscJob)safe->hvscJob->signalThreadShouldExit();});
   hvscDialog=dialog;dialog->enterModalState(true,nullptr,true);
  }
  updateHvscButton();
 }
 void askHvsc(){
  if(hvscJob||sidImportJob||hvscRemote.version<=hvscLocal)return;
  hvscAsk=false;const bool update=hvscLocal>0;
  auto* dialog=new PlaylistCloseAlert("HVSC",(update?juce::String("Install HVSC update "):juce::String("Download and install HVSC "))+juce::String(hvscRemote.version)+"?\nThe complete archive will be downloaded. Your SID copies and playlists are not changed.",juce::MessageBoxIconType::NoIcon,this);
  dialog->addButton("Yes",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("No",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;rememberFocus(canonicalFocus(juce::Component::getCurrentlyFocusedComponent()));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){if(!safe)return;safe->durationDialog=false;safe->restoreFocus();if(result==1)safe->startHvsc(true,true);}),true);
 }
 void pollHvsc(){
  if(hvscJob){
   if(hvscJob->completed.load(std::memory_order_acquire)&&!hvscJob->isThreadRunning()){
    const bool install=hvscInstallJob,explicitCheck=hvscExplicitCheck,done=hvscJob->installedNow;const auto err=hvscJob->error;
    if(err.isEmpty()){hvscLocal=hvscJob->localVersion;hvscRemote=hvscJob->remote;}
    else{try{hvscLocal=hvsc::installed(hvscPath(proc.sidRoot().getChildFile("HVSC")));}catch(...){}hvscRemote={};}
    hvscJob.reset();updateHvscButton();
    if(install){
     juce::String message=err;
     if(err.isEmpty()&&done){if(hvscDialog)hvscDialog->updateProgress(-1,"Loading HVSC databases",true);try{proc.refreshSidLengths();syncPlaylist();syncSongs();message="HVSC "+juce::String(hvscLocal)+" installed. Databases ready";proc.signalDownloadComplete();}catch(const std::exception& e){message="HVSC installed. Database error: "+juce::String::fromUTF8(e.what());}catch(...){message="HVSC installed. Database error";}}
     if(message.isEmpty())message=hvscStatus();dialogResult=message;conciseDialogResult=true;status.setText(message,juce::dontSendNotification);
     finishOperationDialog(hvscDialog);restoreFocus();
    }else if(err.isNotEmpty()){if(explicitCheck)report(err);}
    else if(hvscRemote.version>hvscLocal)hvscAsk=true;
    else if(explicitCheck)report(hvscStatus());
   }else if(hvscInstallJob){
    const int progress=hvscJob->progress.load(),extracted=hvscJob->extractedEntries.load(std::memory_order_relaxed);
    if(progress!=hvscProgress||(progress==100&&extracted/500!=hvscExtracted/500)){
     const bool speak=hvscProgress==-2||progress!=hvscProgress&&(progress>=100||progress/10!=hvscProgress/10)||progress==100&&extracted/5000!=hvscExtracted/5000;
     hvscProgress=progress;hvscExtracted=extracted;
     const auto message=progress>=101?juce::String("Installing HVSC"):progress==100?"Extracting HVSC, "+juce::String(extracted)+" entries":progress>=0?"Downloading HVSC, "+juce::String(progress)+" percent":juce::String("Connecting to HVSC");
     if(hvscDialog)hvscDialog->updateProgress(progress>=100?-1:progress,message,speak);
    }
   }
  }
  if(hvscAsk&&!hvscMenuOpen&&!chooser&&!durationDialog&&!exportNameDialog&&!returningFromDialog&&!hostRestorePending&&!fxOpen()&&!juce::Component::getCurrentlyModalComponent()&&hasKeyboardFocus(true))askHvsc();
 }
 void hvscMenu(){
  if(hvscMenuOpen||collectionInstalling()||sidImportJob||durationDialog)return;
  juce::PopupMenu menu;menu.addSectionHeader(hvscStatus());
  if(hvscLocal>0&&!collectionInstalling())menu.addItem(1,"Open HVSC");
  if(!hvscJob&&(hvscLocal==0||hvscRemote.version>hvscLocal))menu.addItem(2,hvscLocal==0?"Download HVSC":"Download update");
  if(!hvscJob)menu.addItem(3,"Check for updates");else menu.addItem(4,"Cancel HVSC operation");
  hvscMenuOpen=true;returningFromDialog=true;rememberFocus(canonicalFocus(juce::Component::getCurrentlyFocusedComponent()));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&lengthButton),[safe](int id){if(!safe)return;safe->hvscMenuOpen=false;safe->restoreFocus();
   if(id==1&&!safe->collectionInstalling()&&safe->hvscLocal>0)safe->choose(Dialog::sid,false,safe->proc.sidRoot().getChildFile("HVSC"));
   else if(id==2){if(safe->hvscRemote.version>safe->hvscLocal)safe->hvscAsk=true;else safe->startHvsc(false,true);}
   else if(id==3)safe->startHvsc(false,true);else if(id==4&&safe->hvscJob)safe->hvscJob->signalThreadShouldExit();
  });
 }

 juce::String playlistTitle() const {const auto names=proc.sidPlaylistTabNames();return juce::String("Playlist: ")+names[proc.sidPlaylistTabIndex()];}
 juce::String tabTitle() const{return playlistTitle()+". "+juce::String(proc.sidPlaylistTabIndex()+1)+" of "+juce::String(proc.sidPlaylistTabCount());}
 void finishTabChange(const juce::String& error={},bool concise=false){resetListSearch();marks.clear();syncPlaylist();restoreTabMarks();syncSongs();lastAreaFocus=nullptr;playlist.grabKeyboardFocus();rememberFocus(&playlist);report(error.isEmpty()?(concise?juce::String(proc.sidPlaylistTabIndex()+1)+", "+proc.sidPlaylistTabNames()[proc.sidPlaylistTabIndex()]:tabTitle()+". "+currentRowTitle()):error);}
 void newPlaylist(){rememberTabMarks();proc.newSidPlaylist();finishTabChange();}
 void changePlaylistTab(int dir){const int next=sidPlaylistAdjacentTab(proc.sidPlaylistTabIndex(),proc.sidPlaylistTabCount(),dir);if(next<0)return;rememberTabMarks();const auto error=proc.switchSidPlaylistTab(next);finishTabChange(error,true);}
 void closePlaylistNow(){const auto rows=playlistRows;tabMarks.erase(std::remove_if(tabMarks.begin(),tabMarks.end(),[&](const auto& item){return item.first==rows;}),tabMarks.end());const auto error=proc.closeSidPlaylistTab();finishTabChange(error.isEmpty()&&!proc.sidHasClosablePlaylist()?juce::String("No playlists"):error);}
 void requestClosePlaylist(){
  if(chooser||durationDialog||exportNameDialog||!proc.sidHasClosablePlaylist())return;
  if(proc.currentExplorerPlaylist()||!proc.sidPlaylistDirty()){closePlaylistNow();return;}
  if(durationDialog)return;rememberFocus(canonicalFocus(juce::Component::getCurrentlyFocusedComponent()));durationDialog=true;returningFromDialog=true;
  auto* dialog=new PlaylistCloseAlert("Save playlist?",playlistTitle(),juce::MessageBoxIconType::NoIcon,this);
  playlistCloseDialog=dialog;dialogResult.clear();conciseDialogResult=false;
  dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Discard",2);dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){if(!safe)return;safe->playlistCloseDialog=nullptr;safe->durationDialog=false;if(result==0){safe->restoreFocus();return;}safe->returningFromDialog=false;
   if(result==2){safe->closePlaylistNow();return;}const auto file=safe->proc.currentSidPlaylistFile();if(file==juce::File()){safe->choose(Dialog::playlistSave,true);return;}const auto error=safe->proc.saveSidPlaylist(file);if(error.isEmpty())safe->closePlaylistNow();else{safe->dialogResult=error;safe->restoreFocus();}}),true);
 }
 void closeAllPlaylistsNow(){
  returningFromDialog=false;dialogResult.clear();if(fxOpen())closePlayerFx();tabMarks.clear();marks.clear();proc.closeAllSidPlaylists();finishTabChange("All playlists closed. Playlist empty");
 }
 void requestCloseAllPlaylists(){
  if(chooser||durationDialog||exportNameDialog||sidImportJob||collectionInstalling()||!proc.sidHasClosablePlaylist())return;
  if(proc.fragmentCaptureInProgress()){report("SID capture in progress");return;}
  if(!proc.sidAllPlaylistsDirty()){closeAllPlaylistsNow();return;}
  rememberFocus(canonicalFocus(juce::Component::getCurrentlyFocusedComponent()));durationDialog=true;returningFromDialog=true;dialogResult.clear();
  auto* dialog=new PlaylistCloseAlert("Save Multi Playlist?","There are unsaved playlist changes.",juce::MessageBoxIconType::NoIcon,this);
  playlistCloseDialog=dialog;conciseDialogResult=false;
  dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Discard",2);dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){if(!safe)return;safe->playlistCloseDialog=nullptr;safe->durationDialog=false;
   if(result==0){safe->restoreFocus();return;}if(result==2){safe->closeAllPlaylistsNow();return;}
   const auto file=safe->proc.currentSidPlaylistSetFile();if(file==juce::File()){safe->savePlaylistSetDialog(true);return;}
   const auto error=safe->proc.saveSidPlaylistSet(file,true);if(error.isEmpty())safe->closeAllPlaylistsNow();else{safe->dialogResult=error;safe->restoreFocus();}
  }),true);
 }
 void savePlaylistNow(){const auto file=proc.currentSidPlaylistFile();
#if defined(BISCOT_PORTABLE_PLAYER)
  if(file!=juce::File()&&!file.isAChildOf(proc.sidPlaylistFolder())){choose(Dialog::playlistSave);return;}
#endif
  if(file==juce::File()){choose(Dialog::playlistSave);return;}const auto error=proc.saveSidPlaylist(file);updateTabStrip();report(error.isEmpty()?juce::String("Saved. ")+playlistTitle():error);}
 void savePlaylistSetNow(){const auto file=proc.currentSidPlaylistSetFile();if(file==juce::File()){savePlaylistSetDialog();return;}const auto error=proc.saveSidPlaylistSet(file,true);report(error.isEmpty()?juce::String("Multi Playlist saved"):error);}
 void savePlaylistSetDialog(bool closeAfterSave=false){
  if(chooser||durationDialog||exportNameDialog)return;
  rememberFocus(canonicalFocus(juce::Component::getCurrentlyFocusedComponent()));durationDialog=true;returningFromDialog=true;dialogResult.clear();
  auto* dialog=new PlaylistCloseAlert("Save Multi Playlist","",juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("name","My Playlist Set","Name");dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,closeAfterSave](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto name=dialog->getTextEditorContents("name").trim();if(name.isEmpty()||name!=juce::File::createLegalFileName(name))safe->dialogResult="Invalid name";else{auto dest=safe->proc.sidPlaylistSetFolder().getChildFile(name.endsWithIgnoreCase(".biscot-sidmultiplaylist")?name:name+".biscot-sidmultiplaylist");auto error=safe->proc.saveSidPlaylistSet(dest);safe->dialogResult=error.isEmpty()?juce::String("Playlist set saved"):error;if(error.isEmpty()&&closeAfterSave){safe->closeAllPlaylistsNow();return;}}}safe->restoreFocus();}),true);
  if(auto* field=dialog->getTextEditor("name")){field->grabKeyboardFocus();field->selectAll();}
 }
 void choose(Dialog kind=Dialog::sid,bool closeAfterSave=false,juce::File startFolder={}){
  if(chooser||collectionInstalling()||sidImportJob||durationDialog)return;
  const bool save=kind==Dialog::playlistSave;
  auto initial=kind==Dialog::sid?proc.sidBrowseFolder():(kind==Dialog::playlistSetOpen?proc.sidPlaylistSetFolder():proc.sidPlaylistFolder());
  if(kind==Dialog::sidFolder){const auto saved=BiscotProcessor::sidRoot().getChildFile("LastSIDDirectory.txt").loadFileAsString().trim();initial=juce::File::isAbsolutePath(saved)?juce::File(saved):proc.sidBrowseFolder();if(!initial.isDirectory())initial=proc.sidBrowseFolder();}
  if(kind==Dialog::sid&&startFolder.isDirectory())initial=startFolder;
  if(kind!=Dialog::sid&&kind!=Dialog::sidFolder)initial.createDirectory();
  if(save){
   if(durationDialog)return;dialogResult.clear();auto current=proc.currentSidPlaylistFile();auto folder=current==juce::File()?initial:current.getParentDirectory();
#if defined(BISCOT_PORTABLE_PLAYER)
   if(!folder.isAChildOf(proc.sidPlaylistFolder())&&folder!=proc.sidPlaylistFolder())folder=initial;
#endif
   auto* dialog=new PlaylistCloseAlert("Save Playlist As","Playlist name",juce::MessageBoxIconType::NoIcon,this);dialog->addTextEditor("name",current==juce::File()?juce::String("My Playlist"):current.getFileNameWithoutExtension(),"Name");dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
   rememberFocus(canonicalFocus(juce::Component::getCurrentlyFocusedComponent()));durationDialog=true;returningFromDialog=true;juce::Component::SafePointer<SidPlayerPanel> safe(this);
   dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,folder,closeAfterSave](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto name=dialog->getTextEditorContents("name").trim();if(name.isEmpty()||name!=juce::File::createLegalFileName(name))safe->dialogResult="Invalid playlist name";else{const auto dest=folder.getChildFile(name.endsWithIgnoreCase(".biscot-sidplaylist")?name:name+".biscot-sidplaylist");if(dest.existsAsFile())safe->dialogResult="Name already exists. Choose another name";else{auto error=safe->proc.saveSidPlaylist(dest);safe->dialogResult=error.isEmpty()?juce::String("Saved. ")+safe->playlistTitle():error;if(error.isEmpty()&&closeAfterSave){safe->returningFromDialog=false;safe->closePlaylistNow();return;}}}}safe->restoreFocus();}),true);
   if(auto* field=dialog->getTextEditor("name")){field->grabKeyboardFocus();field->selectAll();}return;
  }
  juce::String title=kind==Dialog::sidFolder?"Open SID Folder":kind==Dialog::sid?"Open SID files":save?"Save Playlist As":kind==Dialog::playlistSetOpen?"Open Multi Playlist":"Open Playlist";
  juce::String pattern=kind==Dialog::sidFolder?"*":kind==Dialog::sid?playerMusicPattern():kind==Dialog::playlistSetOpen?"*.biscot-sidmultiplaylist;*.biscot-sidset":"*.biscot-sidplaylist";
  auto* focused=canonicalFocus(juce::Component::getCurrentlyFocusedComponent());
  if(focused)lastFocus=focused;else if(!lastFocus)lastFocus=&openMenu;
  returningFromDialog=true;dialogResult.clear();
  chooser=std::make_unique<juce::FileChooser>(title,initial,pattern);
  const int flags=(save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode)|(kind==Dialog::sidFolder?juce::FileBrowserComponent::canSelectDirectories:juce::FileBrowserComponent::canSelectFiles)|(kind==Dialog::sid?juce::FileBrowserComponent::canSelectMultipleItems:0);
  chooser->launchAsync(flags,[safe=juce::Component::SafePointer<SidPlayerPanel>(this),kind](const juce::FileChooser& fc){
   if(!safe)return;auto results=fc.getResults();
   if(kind==Dialog::sidFolder&&!results.isEmpty()&&results[0].isDirectory()){
    const auto folder=results[0];
    juce::MessageManager::callAsync([safe,folder]{if(!safe)return;safe->chooser.reset();const auto root=BiscotProcessor::sidRoot();if(root.createDirectory().wasOk())root.getChildFile("LastSIDDirectory.txt").replaceWithText(folder.getFullPathName());safe->startSidFolderImport(folder);});return;
   }
   if(kind==Dialog::sid&&!results.isEmpty()){
    // Never import inside the native multi-selection callback. Close and
    // destroy the chooser first, then prepare files on a dedicated worker.
    juce::MessageManager::callAsync([safe,results=std::move(results)]()mutable{if(safe){safe->chooser.reset();safe->startSidImport(std::move(results));}});return;
   }
   if(!results.isEmpty()){
    juce::String error;
    const auto previousCount=safe->playlistNames.size();
    if(kind==Dialog::playlistOpen||kind==Dialog::playlistSetOpen){safe->rememberTabMarks();error=kind==Dialog::playlistSetOpen?safe->proc.openSidPlaylistSet(results[0]):safe->proc.openSidPlaylist(results[0]);}
    else error=safe->proc.saveSidPlaylist(results[0]);
    if(error.isEmpty()&&(kind==Dialog::playlistSave||kind==Dialog::playlistOpen||kind==Dialog::playlistSetOpen))safe->marks.clear();
    safe->syncPlaylist();if(kind==Dialog::playlistOpen||kind==Dialog::playlistSetOpen)safe->restoreTabMarks();safe->syncSongs();
    if((((kind==Dialog::sid&&safe->playlistNames.size()>previousCount)||kind==Dialog::playlistOpen||kind==Dialog::playlistSetOpen) && !safe->playlistNames.isEmpty())||((kind==Dialog::playlistOpen||kind==Dialog::playlistSetOpen)&&error.isEmpty())){
     const int row=safe->playlist.getSelectedRow();if(juce::isPositiveAndBelow(row,safe->playlistNames.size()))safe->playlist.scrollToEnsureRowIsOnscreen(row);
     safe->lastFocus=&safe->playlist;safe->playerFocus=&safe->playlist;
    }
    safe->dialogResult=error.isNotEmpty()?error:kind==Dialog::sid?juce::String("SID opened"):kind==Dialog::playlistSetOpen?"Multi Playlist opened":kind==Dialog::playlistOpen?"Playlist opened":"Playlist saved";
    safe->status.setText(safe->dialogResult,juce::dontSendNotification);
   }
   juce::MessageManager::callAsync([safe]{if(safe){safe->chooser.reset();safe->restoreFocus();}});
  });
 }
 double gridValue(size_t i)const{return i==chipGridIndex?(isOplGrid()?double(sidMaxChips):double(chip)):boundaryRow(i)?(i==sliceStartGridIndex?sliceUi.boundary.start:sliceUi.boundary.end):curveRow(i)?sliceUi.curves[curveParameter(i)]:sliceMode&&sidSliceEligible(i)?sliceUi.values[i]:i==compareGridIndex?(proc.sidComparingOriginal()?0.:1.):i==sidTriggerIndex?(proc.songTransportBlocksSid()?0.:sidTransportGridValue(proc.sidValue(i))):proc.sidValue(i);}
 std::array<bool,8> keyboardThemes{};bool themeKeyDown=false;
 bool keyboardTheme()const{return keyboardThemes[size_t(page-1)];}
 static juce::File themeFile(){return shortcuts::Settings::file().getSiblingFile("sid-player-keyboard-themes.xml");}
 void loadThemes(){keyboardThemes.fill(false);if(auto xml=juce::XmlDocument::parse(themeFile()))if(xml->hasTagName("SID_PLAYER_THEMES"))for(int i=0;i<8;++i)keyboardThemes[size_t(i)]=xml->getBoolAttribute("page"+juce::String(i+1));}
 juce::String sectionName()const{return isOperatorPage()?(isOplGrid()?"Voice "+juce::String(oplVoiceIndex+1):juce::String("Operator ")+juce::String(chip*3+page-1)):juce::String(page==1?"Chip and transport":page==7?"Effects":"Master");}
 bool isOperatorPage()const{return page>=2&&page<=4;}
 int logicalPage()const{return isOperatorPage()?2:page==7?3:page==8?4:1;}
 int internalPage(int n)const{return n==1?1:n==2?sidOperatorPage:n==3?7:8;}
 void updateHeading(){heading.setText((page==8?juce::String():chipLabel()+" - ")+sectionName()+" ("+juce::String(logicalPage())+"/4)"+(keyboardTheme()?" | Keyboard":"")+(sliceMode?juce::String(" | Slice ")+juce::String(sliceNumber)+(sliceMode==1?" Start":" End"):(sliceNumber>0?juce::String(" | Global | Slice ")+juce::String(sliceNumber)+" Automation":juce::String(" | Global"))),juce::dontSendNotification);}
 void toggleTheme(juce::Component* source){
  if(themeKeyDown)return;themeKeyDown=true;const bool next=!keyboardTheme();loadThemes();keyboardThemes[size_t(page-1)]=next;
  juce::XmlElement xml("SID_PLAYER_THEMES");for(int i=0;i<8;++i)xml.setAttribute("page"+juce::String(i+1),keyboardThemes[size_t(i)]);
  const auto file=themeFile();const bool saved=file.getParentDirectory().createDirectory().wasOk()&&file.replaceWithText(xml.toString());
  search.reset();updateHeading();announceToActiveScreenReader(source?*source:static_cast<juce::Component&>(grid),juce::String(next?"Keyboard":"Standard")+(saved?"":". Could not save theme"));
 }
 unsigned sidChips()const{return proc.sidActive.load()?std::min(sliceUi.mix&&sliceUi.chips?sliceUi.chips:proc.sidChipCount.load(),sidMaxChips):1u;}
 bool hasOpl()const{return proc.sidActive.load()&&proc.sidHasOpl.load();}
 unsigned availableChips()const{return sidChips()+unsigned(hasOpl());}
 bool isOplGrid()const{return hasOpl()&&chip==int(sidChips());}
 juce::String chipLabel()const{return isOplGrid()?juce::String("YM3812"):juce::String("SID ")+juce::String(chip+1);}
 const auto& entries() const {if(page==8){const auto c=sidChips();const bool curves=sliceMode>0&&sidSliceCurveRowsVisible(sliceNumber);return hasOpl()?(curves?hybridMasterSliceGroups[c]:hybridMasterGroups[c]):(curves?allMasterSliceGroups[c]:allMasterGroups[c]);}if(isOplGrid()){const bool curves=sliceMode>0&&sidSliceCurveRowsVisible(sliceNumber);if(isOperatorPage())return curves?oplVoiceSliceGroups[size_t(oplVoiceIndex)]:oplVoiceGroups[size_t(oplVoiceIndex)];return curves?oplSliceGroups[size_t(page-1)]:oplGroups[size_t(page-1)];}const int c=std::clamp(chip,0,int(sidMaxChips)-1);return (sliceMode>0&&sidSliceCurveRowsVisible(sliceNumber))?sliceGroups[size_t(c)][size_t(page-1)]:c==0?groups[size_t(page-1)]:extraGroups[size_t(c-1)][size_t(page-1)];}
 void selectChip(int next){if(next<0||next>=int(availableChips())||(next==chip&&grid.hasKeyboardFocus(true)))return;if(proc.sidEntryLocked()){report("SID locked. Grid unavailable");return;}chip=next;lastOplGrid=isOplGrid();proc.sidPlayerUi.chip=chip;search.reset();populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,chipLabel()+". "+labelFor(selected));}
 void selectPhysicalOperator(int linear){
  if(linear<0||linear>=int(sidChips())*3||proc.sidEntryLocked())return;
  const int nextChip=linear/3,nextPage=2+linear%3;
  if(!isOplGrid()&&nextChip==chip&&nextPage==page)return;
  syncSliceMode();const bool wasOpl=isOplGrid();
  if(!wasOpl)lastSelected[size_t(nextPage-1)]=sidPageSelection(page,nextPage,selected,lastSelected[size_t(nextPage-1)]);
  chip=nextChip;page=sidOperatorPage=nextPage;lastOplGrid=false;proc.sidPlayerUi.chip=chip;proc.sidPlayerUi.page=page;
  search.reset();populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,chipLabel()+". "+sectionName()+". "+labelFor(selected));
 }
 void openChipSelector(juce::Component* source){
  if(durationDialog||chooser||exportNameDialog||!proc.sidActive.load())return;
  if(proc.sidEntryLocked()||availableChips()<=1)return;
  const auto rows=proc.sidPlaylistRows();const auto row=proc.currentSidEntry();if(!juce::isPositiveAndBelow(row,int(rows.size())))return;
  const auto entry=rows[size_t(row)];const auto song=proc.sidSong.load();
  durationDialog=true;returningFromDialog=true;rememberFocus(source);dialogResult.clear();conciseDialogResult=false;
  auto done=[safe=juce::Component::SafePointer<SidPlayerPanel>(this),entry,song](int next){
   if(!safe)return;safe->durationDialog=false;safe->chipSelector=nullptr;
   if(next>=0&&safe->sameBoundarySong(entry,song)&&!safe->proc.sidEntryLocked()&&next<int(safe->availableChips())){
    safe->gridOpen=true;safe->chip=next;safe->proc.sidPlayerUi.chip=next;safe->search.reset();safe->populate();safe->syncPlaylist();safe->resized();safe->rememberFocus(&safe->grid);safe->lastOplGrid=safe->isOplGrid();safe->dialogResult=safe->chipLabel();
   }
   safe->restoreFocus();
  };
  if(hasOpl()){std::vector<juce::String> labels;for(unsigned i=0;i<sidChips();++i)labels.push_back("SID "+juce::String(i+1));labels.push_back("YM3812");chipSelector=SidChipSelector::openChoices(*this,std::move(labels),"Sound Chip",chip,std::move(done));}
  else chipSelector=SidChipSelector::open(*this,int(availableChips()),chip,std::move(done));
 }
 void syncChip(){if(chip>=int(availableChips())){chip=0;proc.sidPlayerUi.chip=0;search.reset();populate();}else if(lastOplGrid!=isOplGrid()){lastOplGrid=isOplGrid();populate();}else updateHeading();}
 SidPlayerGridLayout gridLayout()const{return SidPlayerGridLayout(entries(),page,rowsPerColumn,curveFirst);}
 size_t index()const{return entries()[size_t(std::clamp(selected,0,int(entries().size())-1))];}
 juce::RangedAudioParameter* parameter()const{return index()==chipGridIndex||boundaryRow(index())||index()==compareGridIndex||curveRow(index())||(sliceMode&&sidSliceEligible(index()))?nullptr:proc.state.getParameter(gridParameter(index()).id);}
 juce::String gridName(size_t i)const{if(sidIsChipVolume(i)&&sidChips()>1)return "SID "+juce::String(int(i-sidChipVolumeFirst)+1)+" Chip Volume";if(curveRow(i))return gridName(curveParameter(i))+" Automation Curve";if(sidChips()>1)for(unsigned c=0;c<sidChips();++c)if(i==sidChipParameter(sidStereoPositionIndex,c))return "SID "+juce::String(c+1)+" Stereo Position";return juce::String(gridParameter(gridBase(i)).name);}
 bool sendUnavailable(size_t i)const{if(boundaryRow(i))return false;if(curveRow(i))i=curveParameter(i);return sidIsFxSendLevel(i)&&gridValue(sidFxModeForLevel(i))<.5;}
 juce::String labelFor(int row)const{
  const auto i=entries()[size_t(row)];
  if(i==chipGridIndex)return "Sound Chip, "+chipLabel();
  if(boundaryRow(i)&&sliceUi.boundary.index==-1)return gridName(i)+", not set";
  if(boundaryRow(i)&&i==sliceEndGridIndex&&sliceUi.boundary.index==-2)return gridName(i)+", not set";
  if(curveRow(i)){const auto parameterIndex=curveParameter(i);return gridName(i)+", "+formatted(i,gridValue(i))+(sidSliceDiscrete(parameterIndex)?", Fixed":"")+(sliceUi.automated[parameterIndex]?", Active":", Not set")+(sendUnavailable(i)?", unavailable in Insert":"")+", Slice "+juce::String(sliceNumber);}
  return (sliceMode&&sidSliceEligible(i)?juce::String("Slice ")+juce::String(sliceNumber)+(sliceMode==1?" Start. ":" End. "):juce::String())+gridName(i)+", "+formatted(i,gridValue(i))+(sendUnavailable(i)?", unavailable in Insert":"")+((row==selected&&autoState==1)?", Auto":"");
 }
 void refreshLabels(){
  if(updating)return;
  if(selected>=int(entries().size())||grid.getNumItems()!=int(entries().size())){populate();return;}
  updating=true;
  bool selectedLabelChanged=false;
  for(int row=0;row<int(entries().size());++row){auto text=labelFor(row);if(grid.getItemText(row)!=text){grid.changeItemText(row+1,text);if(row==selected)selectedLabelChanged=true;}}
  if(selectedLabelChanged||grid.getSelectedId()!=selected+1)grid.setSelectedId(selected+1,juce::dontSendNotification);
  auto n=gridName(index())+(autoState==1?", Auto":"");
  if(value.getName()!="Value. "+n)value.setName("Value. "+n);
  if(edit.getName()!="Edit. "+n)edit.setName("Edit. "+n);
  edit.setReadOnly((proc.sidComparingOriginal()&&(sidIsSongSetting(index())||boundaryRow(index())))||sendUnavailable(index())||(boundaryRow(index())&&(sliceUi.mix||sliceUi.boundary.index==-1)));
  const auto current=gridValue(index());if(value.getValue()!=current)value.setValue(current,juce::dontSendNotification);
  if(!edit.hasKeyboardFocus(true)){const auto text=editTextFor(index(),current);if(edit.getText()!=text)edit.setText(text,false);}
  updating=false;repaint(drawingArea);
 }
 void selectedFromGrid(){
  if(updating)return;
  auto n=grid.getSelectedId()-1;if(n<0||n>=int(entries().size()))return;
  selected=n;lastSelected[size_t(page-1)]=n;proc.sidPlayerUi.selected=lastSelected;autoState=proc.getReaperEnvelopeActive(parameter());
  const auto& d=gridParameter(index());
  stepIndex=std::min(stepIndex,maxStepIndex(index()));
  edit.setReadOnly((proc.sidComparingOriginal()&&(sidIsSongSetting(index())||boundaryRow(index())))||sendUnavailable(index())||(boundaryRow(index())&&(sliceUi.mix||sliceUi.boundary.index==-1)));
  if(index()==chipGridIndex||(sidIsOpl(index())&&gridParameter(index()).initial==-1)||manualChoices(index()))edit.setInputRestrictions(64,juce::String{});else edit.setInputRestrictions(12,d.step<1.f?"0123456789-+.,":"0123456789-+");
  updating=true;value.textFromValueFunction=[i=index()](double v){return manualChoices(i)?editTextFor(i,v):formatted(i,v);};value.setRange(d.min,d.max,d.step);value.setValue(gridValue(index()),juce::dontSendNotification);
  edit.setText(editTextFor(index(),gridValue(index())),false);updating=false;refreshLabels();
 }
 void populate(){
  updating=true;grid.clear(juce::dontSendNotification);
  selected=std::clamp(lastSelected[size_t(page-1)],0,int(entries().size())-1);autoState=proc.getReaperEnvelopeActive(parameter());
  for(int r=0;r<int(entries().size());++r)grid.addItem(labelFor(r),r+1);
  grid.setSelectedId(selected+1,juce::dontSendNotification);updating=false;selectedFromGrid();
  updateHeading();
 }
 void syncSliceMode(){
  const auto oldChips=availableChips();sliceUi=proc.sidSliceUiSnapshot();const int next=sliceUi.mode,number=sliceUi.number;const auto newChips=availableChips();
  if(next==sliceMode&&number==sliceNumber&&oldChips==newChips&&chip<int(newChips))return;
  const bool wasExpanded=sliceMode>0&&sidSliceCurveRowsVisible(sliceNumber),expandedNow=next>0&&sidSliceCurveRowsVisible(number);
  if(wasExpanded!=expandedNow)for(size_t pg=0;pg<groups.size();++pg){
   if(pg!=7&&(isOplGrid()||chip>=int(sidChips())))continue;
   const auto& base=pg==7?(hasOpl()?hybridMasterGroups[sidChips()]:allMasterGroups[sidChips()]):chip==0?groups[pg]:extraGroups[size_t(chip-1)][pg];const auto& expanded=pg==7?(hasOpl()?hybridMasterSliceGroups[sidChips()]:allMasterSliceGroups[sidChips()]):sliceGroups[size_t(chip)][pg];
   const auto& from=wasExpanded?expanded:base;const auto& to=expandedNow?expanded:base;
   const auto old=from[size_t(std::clamp(lastSelected[pg],0,int(from.size())-1))];const auto key=curveRow(old)?curveParameter(old):old;
   const auto it=std::find(to.begin(),to.end(),key);lastSelected[pg]=it==to.end()?0:int(it-to.begin());
  }
  sliceMode=next;sliceNumber=number;if(chip>=int(newChips)){chip=0;proc.sidPlayerUi.chip=0;}
  if(!proc.sidEntryLocked()&&gridOpen&&edit.hasKeyboardFocus(true)){grid.grabKeyboardFocus();report("Slice context changed. Unconfirmed edit cancelled");}
  lastOplGrid=isOplGrid();populate();
 }

 void toggleSliceContextWithSpeech(){
  const auto message=proc.toggleSidSliceContext();syncSliceMode();refreshLabels();
  // Report the selected parameter once, after the context and row mapping changed.
  if(!proc.sidEntryLocked()&&(message=="Global song"||message.startsWith("Slice "))&&!entries().empty()){
   const auto i=index();report(message+". "+gridName(i)+", "+formatted(i,gridValue(i)));
  }else report(message);
 }
 void deleteSliceDialog(juce::Component* source){
  if(durationDialog)return;
  if(proc.sidEntryLocked()||proc.sidComparingOriginal()){report("SID locked or Original");return;}
  const auto target=proc.sidSliceDeleteTarget();auto rows=proc.sidPlaylistRows();const auto row=proc.currentSidEntry();
  if(target.index<0||!juce::isPositiveAndBelow(row,int(rows.size()))){report("No completed slice selected");return;}
  const auto entry=rows[size_t(row)];const auto song=proc.sidSong.load();dialogResult.clear();
  auto* dialog=new PlaylistCloseAlert("Delete slice","Slice "+juce::String(target.index+1)+" and automation?",juce::MessageBoxIconType::WarningIcon,this);
  dialog->addButton("Delete",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,target,entry,song](int result){if(!safe)return;safe->durationDialog=false;if(result==1){safe->dialogResult=safe->sameBoundarySong(entry,song)?safe->proc.deleteSidSlice(target):juce::String("Song changed. Slice not deleted");safe->syncPlaylist();if(safe->playlistRows.empty()||safe->dialogResult.startsWith("Last slice deleted"))safe->rememberFocus(&safe->playlist);safe->syncSliceMode();safe->refreshLabels();}safe->restoreFocus();}),true);
 }
 void deleteSliceContentDialog(juce::Component* source){
  if(durationDialog)return;
  if(proc.sidEntryLocked()||proc.sidComparingOriginal()){report("SID locked or Original");return;}
  const auto target=proc.sidSliceDeleteTarget(true);auto rows=proc.sidPlaylistRows();const auto row=proc.currentSidEntry();
  if(target.index<0||!juce::isPositiveAndBelow(row,int(rows.size()))){report("No completed slice selected");return;}
  const auto entry=rows[size_t(row)];const auto song=proc.sidSong.load();dialogResult.clear();conciseDialogResult=true;
  auto* dialog=new PlaylistCloseAlert({}, {},juce::MessageBoxIconType::NoIcon,this);
  dialog->addComboBox("mode",juce::StringArray{"Silence (keep length)","Ripple delete (join)"},"Delete content, slice "+juce::String(target.index+1));
  auto* choice=dialog->getComboBoxComponent("mode");choice->setSelectedItemIndex(0,juce::dontSendNotification);
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,target,entry,song](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto mode=dialog->getComboBoxComponent("mode")->getSelectedItemIndex()==1?SidSliceContent::ripple:SidSliceContent::silence;safe->dialogResult=safe->sameBoundarySong(entry,song)?safe->proc.deleteSidSliceContent(target,mode):juce::String("Song changed. Nothing deleted");safe->syncPlaylist();if(safe->playlistRows.empty()||safe->dialogResult.startsWith("Last slice deleted"))safe->rememberFocus(&safe->playlist);safe->syncSliceMode();safe->refreshLabels();}safe->restoreFocus();}),true);
  choice->grabKeyboardFocus();
 }
 static double parseSliceSeconds(juce::String t){
  t=t.trim().replaceCharacter(',','.');auto valid=[](const juce::String& x){return x.isNotEmpty()&&x.containsOnly("0123456789.")&&x.removeCharacters(".").isNotEmpty()&&x.indexOfChar('.')==x.lastIndexOfChar('.');};
  const int colon=t.indexOfChar(':');if(colon<0&&valid(t))return t.getDoubleValue();
  if(colon>0&&colon==t.lastIndexOfChar(':')){auto a=t.substring(0,colon),b=t.substring(colon+1);if(a.containsOnly("0123456789")&&valid(b)&&b.getDoubleValue()<60)return a.getDoubleValue()*60.+b.getDoubleValue();}return -1.;
 }
 bool sameBoundarySong(const juce::ValueTree& entry,unsigned song){auto rows=proc.sidPlaylistRows();const auto row=proc.currentSidEntry();return entry.isValid()&&juce::isPositiveAndBelow(row,int(rows.size()))&&rows[size_t(row)]==entry&&proc.sidSong.load()==song;}
 void markSlice(bool end,juce::Component* source){
  if(source==&edit&&!commitEdit(false))return;
  BiscotProcessor::SidSliceDeleteTarget boundaryTarget;
  const double pos=proc.sidSliceMarkPosition(&boundaryTarget,end);if(pos<0){report("Open an unlocked SID first");return;}
  const auto message=proc.setSidSliceBoundary(end,pos,pos,&boundaryTarget);report(message);
  syncSliceMode();refreshLabels();
 }
 void select(int n){
  n=std::clamp(n,0,int(entries().size())-1);if(n==selected)return; // silent edge
  grid.setSelectedId(n+1,juce::dontSendNotification);selectedFromGrid();announceToActiveScreenReader(grid,labelFor(selected));
 }
 void moveGrid(int row,int col){
  select(gridLayout().move(selected,row,col));
 }
 juce::String chipSpeechPrefix()const{return page!=8&&gridOpen&&!proc.sidEntryLocked()&&availableChips()>1?chipLabel()+". ":juce::String();}
 void selectPage(int n,bool announceChip=false){
  if(proc.sidEntryLocked()){report("SID locked. Grid unavailable");return;}
  if(n<1||n>8||n==page)return; // no wrap or speech at section edges
  syncSliceMode();lastSelected[size_t(n-1)]=sidPageSelection(page,n,selected,lastSelected[size_t(n-1)]);page=n;if(isOperatorPage()&&!isOplGrid())sidOperatorPage=page;proc.sidPlayerUi.page=page;search.reset();populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,sectionName()+(keyboardTheme()?", Keyboard. ":". ")+(n>=2&&sliceNumber>0&&!sliceMode?juce::String("Global. Slice ")+juce::String(sliceNumber)+" automation available. ":juce::String())+(announceChip?chipSpeechPrefix():juce::String())+labelFor(selected));
 }
 double stepAmount()const{const auto& d=gridParameter(index());return index()==sidTriggerIndex?.5:((curveRow(index())||index()==compareGridIndex||sidPlayerChoices(d))?1.:double(d.step)*steps[size_t(std::min(stepIndex,maxStepIndex(index())))]);}
 void setValue(double n,bool speak=true,bool explicitRequest=false){
  auto i=index();const auto& d=gridParameter(i);const double before=gridValue(i);
  if(i==chipGridIndex){const int next=int(std::lround(n));if(next==int(sidMaxChips)&&hasOpl())selectChip(int(sidChips()));else if(next>=0&&next<int(sidChips()))selectChip(next);return;}
  if(boundaryRow(i)){
   if(proc.sidEntryLocked()||proc.sidComparingOriginal()||sliceUi.mix){if(speak)report("Slice boundary unavailable");return;}
   const auto target=sliceUi.boundary;if(target.index==-1){if(speak)report("Set Slice Start first");return;}
   const double at=proc.sidSliceMarkPosition();if(at<0.)return;
   const double seconds=std::round(std::clamp(n,0.,sidCaptureMaxSeconds)*1000.)/1000.;
   if(std::abs(seconds-std::round(before*1000.)/1000.)<.00001&&!(target.index==-2&&i==sliceEndGridIndex)){if(speak&&explicitRequest)report(formatted(i,before));return;}
   const auto message=target.index>=0?proc.editSidSliceRange(target,i==sliceStartGridIndex?seconds:target.start,i==sliceEndGridIndex?seconds:target.end,at):proc.setSidSliceBoundary(i==sliceEndGridIndex,seconds,at,&target);syncSliceMode();refreshLabels();
   if(message=="Slice saved"){
    const auto after=gridValue(i);if(speak&&(explicitRequest||!sidGridSame(d,before,after)))report(formatted(i,after));
   }else if(speak||message.startsWith("Invalid")||message.startsWith("Slice changed"))report(message);return;
  }
  if(i==compareGridIndex){if((n>=.5)!=(!proc.sidComparingOriginal())){const auto msg=proc.toggleSidCompare();syncSongs();refreshLabels();report(msg);}else if(explicitRequest&&speak)announceToActiveScreenReader(grid,formatted(i,gridValue(i)));return;}
  if(proc.sidEntryLocked()){report("SID locked");return;}
  if(proc.sidComparingOriginal()&&sidIsSongSetting(i)){if(speak)report("Original. Switch to Compare to edit");refreshLabels();return;}
  if(sendUnavailable(i)){if(speak)report("Send unavailable in Insert mode");refreshLabels();return;}
  n=sidGridQuantize(d,n);
  const double raw=i==sidTriggerIndex?sidTransportGridValue(n):n;
  if(curveRow(i)||(sliceMode&&sidSliceEligible(i))){const bool isCurve=curveRow(i);if(isCurve&&sidSliceDiscrete(curveParameter(i))){if(speak&&explicitRequest)report("Square, fixed for this parameter");return;}if(sidGridSame(d,raw,gridValue(i))){if(speak&&explicitRequest)announceToActiveScreenReader(grid,formatted(i,gridValue(i)));return;}if(!proc.setSidSliceEditValue(isCurve?curveParameter(i):i,float(raw),isCurve)){report("Select a slice first");return;}sliceUi=proc.sidSliceUiSnapshot();edit.setText(editTextFor(i,gridValue(i)),false);refreshLabels();if(speak&&(explicitRequest||!sidGridSame(d,before,gridValue(i))))announceToActiveScreenReader(grid,formatted(i,gridValue(i)));return;}
  if(i==sidSongStepIndex&&raw!=1.){const int row=proc.currentSidEntry();if(row<0||(raw<1.&&row==0)||(raw>1.&&row>=int(playlistRows.size())-1))return;}
  if(i==sidTriggerIndex&&raw>0&&proc.songTransportBlocksSid()){report("SID Transport Off. Song Tracker active");return;}
  if(std::abs(raw-proc.sidValue(i))<d.step*.1){if(speak&&explicitRequest)announceToActiveScreenReader(grid,formatted(i,gridValue(i)));return;}
  proc.setSidValue(i,float(raw));if(i==sidTriggerIndex){if(raw==0)proc.stopNativeSid();else proc.setNativeSidPlaying(raw>.75);}edit.setText(editTextFor(i,gridValue(i)),false);refreshLabels();if(speak&&(explicitRequest||!sidGridSame(d,before,gridValue(i))))announceToActiveScreenReader(grid,formatted(i,gridValue(i)));
 }
 void adjust(int dir,int scale=1){const auto i=index();if(i==chipGridIndex){const int next=chip+dir;if(next>=0&&next<int(availableChips()))selectChip(next);return;}const auto& d=gridParameter(i);const auto current=gridValue(i);const auto next=sidGridQuantize(d,current+dir*(i==sidTriggerIndex?1:scale)*stepAmount());if(sidGridSame(d,current,next))return;if(curveRow(i)&&sidSliceDiscrete(curveParameter(i)))return;setValue(next);}
 void adjustLimit(bool maximum){const auto i=index();if(i==chipGridIndex){const int next=maximum?int(availableChips())-1:0;if(next!=chip)selectChip(next);return;}const auto& d=gridParameter(i);const double next=maximum?d.max:d.min;if(sidGridSame(d,gridValue(i),next)||(curveRow(i)&&sidSliceDiscrete(curveParameter(i))))return;setValue(next);}
 void changeStep(int dir){const auto i=index();if(i==chipGridIndex)return;const auto& d=gridParameter(i);if(curveRow(i)||i==compareGridIndex||i==sidTriggerIndex||sidPlayerChoices(d))return;const int n=std::clamp(stepIndex+dir,0,maxStepIndex(i));if(n==stepIndex)return;stepIndex=n;announceToActiveScreenReader(grid,"Step "+numericText(index(),stepAmount()));}
 bool commitEdit(bool speak){
  if(index()==chipGridIndex){const auto t=edit.getText().trim();if(t.equalsIgnoreCase("YM3812")&&hasOpl())selectChip(int(sidChips()));else if(t.startsWithIgnoreCase("SID "))selectChip(t.substring(4).getIntValue()-1);else if(t.containsOnly("0123456789"))selectChip(t.getIntValue()-1);else return false;return true;}
  if(sidIsOpl(index())&&gridParameter(index()).initial==-1&&edit.getText().trim().equalsIgnoreCase("Original")){setValue(-1,speak,true);return true;}
  if(proc.sidComparingOriginal()&&(sidIsSongSetting(index())||boundaryRow(index()))){edit.setText(editTextFor(index(),gridValue(index())),false);return true;}
  const auto entered=edit.getText().trim();
  if(const auto* choices=manualChoices(index())){
   juce::StringArray labels;labels.addTokens(juce::String(choices),"|","");
   for(int n=0;n<labels.size();++n)if(labels[n].equalsIgnoreCase(entered)){setValue(index()==sidTriggerIndex?n*.5:double(n)-(sidIsWaveChoice(gridParameter(index()))?1.:0.),speak,true);edit.setText(editTextFor(index(),gridValue(index())),false);return true;}
  }
  const auto text=entered.replaceCharacter(',','.');const auto digits=(text.startsWith("-")||text.startsWith("+"))?text.substring(1):text;
  const bool decimal=gridParameter(index()).step<1.f;
  if(digits.isEmpty()||!digits.containsOnly(decimal?"0123456789.":"0123456789")||digits.removeCharacters(".").isEmpty()||digits.length()-digits.removeCharacters(".").length()>1){announceToActiveScreenReader(edit,decimal?"Enter a number, for example -0.25":"Enter an integer");return false;}
  setValue(text.getDoubleValue(),speak,true);edit.setText(editTextFor(index(),gridValue(index())),false);return true;
 }
 void enterEdit(){edit.setText(editTextFor(index(),gridValue(index())),false);edit.grabKeyboardFocus();edit.selectAll();}
 CommandMenus menus;
 bool forceMenuReturnSpeech=false;
 int menuCommand=-1;
 bool infoShown=false;
 void initMenus(){
  menus.names={"File","Edit","Playlist","Playback","Slice","Sound","View"};
  menus.entries=[this](int group){
   CommandMenus::Items out;const auto& keys=shortcutSettings?*shortcutSettings:shortcuts::Settings{};
   for(size_t i=0;i<shortcuts::definitions.size();++i){const auto id=std::string_view(shortcuts::definitions[i].id);auto scope=shortcuts::commandScope(i);
    if(!shortcuts::sidContext(scope)||scope==shortcuts::sidFxScope||shortcuts::retiredSeekCommand(i)||id=="sidCtlLengthMode")continue;
    if(playerMenuCategory(id)==group)out.push_back(CommandMenus::command(int(i),keys));
   }
   if(group==0){out.push_back({10001,"Listen to exported audio",{}});out.push_back({10013,"OPL Archive: latest release / full ZIP",{}});out.push_back({10002,"Edit Shortcuts",{}});out.push_back({10010,"Save Shortcuts",{}});out.push_back({10011,"Load Shortcuts",{}});}
   if(group==1){out.push_back({10005,"Length: Database",{}});out.push_back({10006,"Length: Manual",{}});out.push_back({10007,"Length: Infinite",{}});}
   if(group==6){out.push_back({10003,"Open Tracker",{}});out.push_back({10004,"About",{}});}
#if defined(BISCOT_PORTABLE_PLAYER)
   if(group==0){out.push_back({10008,"Audio Settings",{}});out.push_back({10009,"VST3 Folder",{}});out.push_back({10012,"MIDI input device (Tracker)",{}});}
#endif
   return out;
  };
  menus.dismissed=[this]{if(isShowing()){returningFromDialog=true;forceMenuReturnSpeech=true;restoreFocus();}};
  menus.invoke=[this](int id){
   if(!isShowing()||chooser||durationDialog||exportNameDialog||fxOpen())return;
   auto* source=canonicalFocus(juce::Component::getCurrentlyFocusedComponent());
   if(!source)source=lastFocus.getComponent();if(!source||!source->isShowing())source=&playlist;
   if(source==&edit&&!commitEdit(false))return;
   if(id==10001){if(listenExportButton.onClick)listenExportButton.onClick();return;}
   if(id==10013){if(!juce::URL("https://opl.wafflenet.com/").launchInDefaultBrowser())report("Cannot open OPL Archive");return;}
   if(id==10002){if(onShortcutEdit)onShortcutEdit();return;}
   if(id==10010||id==10011){if(onShortcutFile)onShortcutFile(id==10010);return;}
   if(id==10003){if(onOpenTracker)onOpenTracker();return;}
   if(id==10004){if(onMenuAbout)onMenuAbout();return;}
   if(id>=10005&&id<=10007){if(!proc.sidEntryLocked()){lengthMode.setSelectedId(id-10004,juce::sendNotificationSync);}return;}
#if defined(BISCOT_PORTABLE_PLAYER)
   if(id==10008){if(onAudioSettings)onAudioSettings();return;}
   if(id==10009){choosePortableVstFolder();return;}
   if(id==10012){if(onMidiDevice)onMidiDevice();return;}
#endif
   if(id<=0||size_t(id)>shortcuts::definitions.size())return;
   const int row=id-1, scope=shortcuts::commandScope(size_t(row));
   if(scope==shortcuts::sidListScope||scope==shortcuts::sidPlayerAreaScope)source=&playlist;
   if(scope==shortcuts::sidGridScope){if(proc.sidEntryLocked()){report("SID locked");return;}openGrid(source);source=&grid;}
   source->grabKeyboardFocus();
   // Dispatch stable command identity, not a possibly reassigned keystroke.
   menuCommand=row;handleKey(juce::KeyPress(0x7fff),source);menuCommand=-1;
  };
  addAndMakeVisible(menus);
 }
 std::vector<juce::Component*> focusOrder(){std::vector<juce::Component*> items{&playlist};if(gridOpen&&!proc.sidEntryLocked())items.push_back(&grid);return items;}
 void moveFocus(juce::Component* source,int delta){
  if(gridArea(source)){
   if(source==&value)enterEdit();else if(source==&edit)value.grabKeyboardFocus();else{playlist.grabKeyboardFocus();announceArea(&playlist);}return;
  }
  if(infoShown){infoShown=false;info.setVisible(false);resized();}
  auto items=focusOrder();auto it=std::find(items.begin(),items.end(),source);const int n=int(items.size());const int pos=it==items.end()?0:(int(it-items.begin())+delta+n)%n;auto* target=items[size_t(pos)];if(target==source)return;if(source!=target){lastAreaFocus=nullptr;if(target==&playlist)updateCurrentRowAccessibility(true);}target->grabKeyboardFocus();announceArea(target);
  // Tab is the only navigation path that speaks the list shortcut. Keep it
  // out of the accessible title/description so NVDA's repeat-focus command
  // and arrow navigation read the row without the shortcut.
  if(source!=target&&target==&playlist&&shortcutSettings&&playlist.hasKeyboardFocus(true)){
   const auto shortcut=shortcutSettings->hint("sidCtlList");
   if(shortcut.isNotEmpty())announceToActiveScreenReader(playlist,shortcut,true);
  }
 }
 juce::String positionMessage(){
  const auto position=proc.sidTransportPosition();const int row=proc.currentSidEntry();
  if(position<0.||row<0)return "No song selected";
  return juce::String(position,3)+" seconds. "+juce::String(row+1)+" of "+juce::String(int(playlistRows.size()));
 }
 void reportTransport(const juce::String& message){if(!proc.sidTransportPlaying()&&message.isNotEmpty())report(message);}
 void reportSeek(int ms){if(!proc.sidTransportPlaying())report(ms>=0?juce::String(double(ms)/1000.,3)+" seconds":positionMessage());}
 void numberedInfoPress(int command,int key,const juce::String& message){
  if(message.isEmpty())return;
  if(menuCommand>=0){report(message);return;}
  auto result=infoPress(command,key);
  if(result==PlayerDoublePress::Result::second){juce::SystemClipboard::copyTextToClipboard(repeatedInfoText);report("Copied to clipboard");}
  else if(result==PlayerDoublePress::Result::first){repeatedInfoText=message;report(message);}
 }
 void playStop(){if(proc.songTransportBlocksSid()){report("SID Transport Off. Song Tracker active");return;}if(!proc.sidActive.load()){report("Open a SID first");return;}if(proc.sidTransportPlaying()){proc.stopSidPlayer();reportTransport(positionMessage());}else{if(auto error=proc.sidPlayerFx.unavailable();error.isNotEmpty()){report(error);return;}proc.setSidValue(sidTriggerIndex,1);proc.setNativeSidPlaying(true);}}
 void playPause(){
  if(proc.songTransportBlocksSid()){report("SID Transport Off. Song Tracker active");return;}
  if(!proc.sidActive.load()){report("Open a SID first");return;}
  // Includes pending manual commands; resuming Pause preserves the current SID position.
  const bool wasPlaying=proc.sidTransportPlaying();
  if(wasPlaying){proc.setSidValue(sidTriggerIndex,.5f);proc.pauseSidPlayer();reportTransport(positionMessage());}
  else{proc.setSidValue(sidTriggerIndex,1);proc.setNativeSidPlaying(true);}
  if(index()==sidTriggerIndex)edit.setText(editTextFor(index(),gridValue(index())),false);
  refreshLabels();
 }
 void syncGlobalVolume(){globalVolume.setValue(proc.globalVolume(),juce::dontSendNotification);}
 void changeGlobalVolume(int direction){
  const int current=proc.globalVolume(),next=monitorVolumeClamp(current+direction*monitorVolumeStep);if(next==current)return;
  proc.setGlobalVolume(next);syncGlobalVolume();
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  announceToActiveScreenReader(focused&&isParentOf(focused)?*focused:static_cast<juce::Component&>(globalVolume),"Output Volume "+juce::String(next));
 }
 void changeSpeed(int direction){if(proc.sidComparingOriginal()){report("Original. Switch to Compare to edit");return;}const auto current=proc.sidValue(sidTempoIndex);const auto next=std::clamp(current+direction*1.f,-75.f,100.f);if(next==current)return;proc.setSidValue(sidTempoIndex,next);refreshLabels();report("SID Tempo "+formatted(sidTempoIndex,next));}
 void changeVarispeed(int direction){if(proc.sidComparingOriginal()){report("Original. Switch to Compare to edit");return;}const auto current=proc.sidValue(sidSpeedIndex);const auto next=std::clamp(current+direction*1.f,-75.f,100.f);if(next==current)return;proc.setSidValue(sidSpeedIndex,next);refreshLabels();report("SID Varispeed "+formatted(sidSpeedIndex,next));}
 void beginSeekInterval(juce::Component* source,bool slice=false){
  if(durationDialog||chooser||exportNameDialog)return;
  auto* dialog=new PlaylistCloseAlert({}, {},juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("seconds",slice?juce::String(proc.sidUserSliceSeekMs.load()):juce::String(proc.sidUserSeekMs.load()/1000.,3),slice?"Slice scrub interval, milliseconds (100 to 5000)":"Scrub zoom, seconds (0.001 to 30.000)");
  if(auto* f=dialog->getTextEditor("seconds"))f->setInputRestrictions(0,slice?"0123456789":"0123456789.,");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  durationDialog=true;returningFromDialog=true;dialogResult.clear();conciseDialogResult=true;rememberFocus(source);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,slice](int result){if(!safe)return;safe->durationDialog=false;if(result==1){const auto text=dialog->getTextEditorContents("seconds").trim();const int amount=text.length()<=(slice?4:2)&&text.containsOnly("0123456789")?text.getIntValue():0;if(slice){if(!sidValidSliceScrubStep(amount))safe->dialogResult="Invalid slice scrub interval. Enter 100 to 5000 milliseconds";else{safe->proc.sidUserSliceSeekMs.store(amount);safe->dialogResult=juce::String(amount)+" milliseconds";}}else{const auto normalized=text.replaceCharacter(',','.');const auto millis=sidParseScrubZoom(normalized.toStdString());if(!millis)safe->dialogResult="Invalid scrub zoom. Enter 0.001 to 30.000 seconds";else{safe->proc.sidUserSeekMs.store(millis);safe->dialogResult=juce::String(millis/1000.,3)+" seconds";}}}safe->restoreFocus();}),true);
  if(auto* f=dialog->getTextEditor("seconds")){f->grabKeyboardFocus();f->selectAll();}
 }
 int lastExportPercent=-1;
 void startExport(SidExportMode mode,SidAudioExportFormat format,int rate,const std::vector<int>& rows,const juce::String& name){
  if(exportJob)return;if(!sidExportRateValid(int(format),rate)){dialogResult="Unsupported export sample rate";return;}std::vector<SidExportTrack> tracks;const auto error=proc.makeSidExportPlan(rows,tracks);if(error.isNotEmpty()){dialogResult=error;return;}
  const bool whole=tracks.size()>1;
  std::vector<std::unique_ptr<SidPlayerFx>> chains;if(mode!=SidExportMode::multitrack){chains.reserve(tracks.size());for(const auto& track:tracks){if(std::none_of(track.effects.begin(),track.effects.end(),[](const auto& fx){return fx.occupied&&!fx.bypass;})){chains.push_back(nullptr);continue;}juce::String fxError;auto chain=SidPlayerFx::cloneForExport(track.effects,rate,fxError);if(!chain){dialogResult=fxError;return;}chains.push_back(std::move(chain));}}
  exportJob=std::make_unique<SidWavExportJob>(std::move(tracks),rate,proc.sidCurrentBpm.load(),mode,format,name,whole,std::move(chains));
  if(!exportJob->startThread()){exportJob.reset();dialogResult="Cannot start audio export";return;}
  lastExportPercent=0;exportButton.setButtonText("Cancel Audio Export");exportButton.setTitle("Cancel Audio Export");exportButton.setName("Cancel Audio Export");dialogResult="Audio export started, 0 percent";
 }
 void askExportName(SidExportMode mode,SidAudioExportFormat format,int rate,std::vector<int> rows){
  const bool whole=rows.size()>1;
  if(exportJob)return;
  exportNameDialog=true;returningFromDialog=true;lastFocus=&exportButton;dialogResult.clear();
  auto* dialog=new PlaylistCloseAlert("Audio Export","Enter render name",juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("name",whole?(proc.currentSidPlaylistFile()==juce::File()?juce::String("Playlist"):proc.currentSidPlaylistFile().getFileNameWithoutExtension()):juce::String("Render"),"Render name");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));
  dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,mode,format,rate,rows=std::move(rows)](int result){
   if(!safe)return;safe->exportNameDialog=false;
   if(result==1){const auto name=trackerLibraryFileStem(dialog->getTextEditorContents("name"));if(name.isEmpty())safe->dialogResult="Enter a valid render name";else safe->startExport(mode,format,rate,rows,name);}
   safe->restoreFocus();
  }),true);
  if(auto* editName=dialog->getTextEditor("name")){editName->grabKeyboardFocus();editName->selectAll();announceToActiveScreenReader(*editName,"Audio Export. Render name");}
 }
 // PopupMenu focus can cause NVDA to interrupt a notification from the
 // underlying editor. A named modal list has its own accessible focus and
 // announces the title AND first choice only after the native focus event.
 // In the portable player retain the proven native modal window. In a DAW,
 // use the editor's existing peer: a separate window may not receive UIA focus.
#if defined(BISCOT_PORTABLE_PLAYER)
 class ExportChoiceDialog final : public PlaylistCloseAlert, private juce::ListBoxModel {
#else
 class ExportChoiceDialog final : public juce::Component, private juce::ListBoxModel {
  juce::Label heading;
  juce::TextButton cancel{"Cancel"};
  bool finishPending=false;
  std::function<void(int)> completed;
  void exitModalState(int result){
   if(finishPending)return;finishPending=true;
   juce::MessageManager::callAsync([safe=juce::Component::SafePointer<ExportChoiceDialog>(this),result]{if(!safe)return;auto callback=safe->completed;if(callback)callback(result);});
  }
#endif
  struct ChoiceList final:juce::ListBox {
   ExportChoiceDialog& owner;
   explicit ChoiceList(ExportChoiceDialog& d):juce::ListBox("Export choices"),owner(d){}
   bool keyPressed(const juce::KeyPress& k)override{
    if(k.getModifiers().getRawFlags()==0){
     if(k.getKeyCode()==juce::KeyPress::returnKey){owner.accept(true);return true;}
     if(k.getKeyCode()==juce::KeyPress::rightKey){owner.accept(false);return true;}
     if(k.getKeyCode()==juce::KeyPress::leftKey||k.getKeyCode()==juce::KeyPress::backspaceKey){owner.back();return true;}
     if(k.getKeyCode()==juce::KeyPress::escapeKey){owner.exitModalState(0);return true;}
     const auto code=k.getKeyCode();using K=juce::KeyPress;
     if(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey){
      const int old=getSelectedRow(),n=owner.getNumRows();
      if(n>0){const int next=code==K::homeKey?0:code==K::endKey?n-1:std::clamp(old+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-8:8),0,n-1);if(next!=old)selectRow(next);}
      return true;
     }
    }
    return juce::ListBox::keyPressed(k);
   }
  } list{*this};
  juce::String menuTitle;
  juce::StringArray labels;
  int level=0,modeIndex=0,formatIndex=0,rateIndex=0;
  int count=0;double hostRate=44100.;std::array<int,5> remembered{};
  bool announced=false,changingLevel=false;
  int getNumRows()override{return labels.size();}
  juce::String getNameForRow(int row)override{return juce::isPositiveAndBelow(row,labels.size())?labels[row]:juce::String();}
  void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow)override{if(selectedRow)g.fillAll(juce::Colour(0xff365d82));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
  void selectedRowsChanged(int row)override{
   if(changingLevel||!juce::isPositiveAndBelow(row,labels.size()))return;
   const auto title=(announced?juce::String():menuTitle+". ")+labels[row];if(list.getTitle()==title)return;
   list.setTitle(title);
   if(announced&&list.hasKeyboardFocus(true))announceToActiveScreenReader(list,labels[row]);
  }
  void listBoxItemDoubleClicked(int row,const juce::MouseEvent&)override{if(juce::isPositiveAndBelow(row,labels.size())){list.selectRow(row);accept(true);}}
  void showLevel(int next,int row){
   changingLevel=true;level=next;labels.clear();
   if(level==0){menuTitle="Audio Export, "+juce::String(count)+(count==1?" song":" songs");labels={"Stereo Mix, submenu","Seven Stereo Outputs, submenu","Stereo and Outputs, submenu"};}
   else if(level==1){menuTitle="Audio Export Format";labels={"WAV, 32 bit float, submenu","AIFF, 24 bit PCM, submenu","FLAC, 24 bit (FFmpeg), submenu","MP3, 320 kbps (FFmpeg), submenu","AAC M4A, 256 kbps (FFmpeg), submenu"};}
   else {menuTitle="Sample Rate";for(int rate:sidExportRates(formatIndex+1))labels.add(juce::String(rate/1000.,rate%1000?1:0)+" kHz");}
#if !defined(BISCOT_PORTABLE_PLAYER)
   heading.setText(menuTitle,juce::dontSendNotification);
#endif
   list.setName(menuTitle);list.updateContent();list.selectRow(std::clamp(row,0,labels.size()-1),true,true);changingLevel=false;
   const auto title=menuTitle+". "+labels[list.getSelectedRow()];list.setTitle(title);
   if(announced)announceToActiveScreenReader(list,title);
  }
  void back(){if(level==2){rateIndex=list.getSelectedRow();if(juce::isPositiveAndBelow(rateIndex,int(sidExportRates(formatIndex+1).size())))remembered[size_t(formatIndex)]=sidExportRates(formatIndex+1)[size_t(rateIndex)];showLevel(1,formatIndex);}else if(level==1){formatIndex=list.getSelectedRow();showLevel(0,modeIndex);}}
  void accept(bool confirm){const int row=list.getSelectedRow();if(!juce::isPositiveAndBelow(row,labels.size()))return;
   if(level==0){modeIndex=row;showLevel(1,formatIndex);}
   else if(level==1){formatIndex=row;const auto rates=sidExportRates(row+1);const auto wanted=remembered[size_t(row)]>0?double(remembered[size_t(row)]):hostRate;const auto it=std::min_element(rates.begin(),rates.end(),[wanted](int a,int b){return std::abs(a-wanted)<std::abs(b-wanted);});rateIndex=int(it-rates.begin());showLevel(2,rateIndex);}
   else if(confirm){rateIndex=row;exitModalState(1);}
  }
  void announceInitial(int attempt=0){
   ::biscot::deferSidPlayerAnnouncement(attempt==0?180:75,[safe=juce::Component::SafePointer<ExportChoiceDialog>(this),attempt]{
    if(!safe||!safe->isShowing()||safe->announced)return;
    auto* peer=safe->getPeer();auto* focused=juce::Component::getCurrentlyFocusedComponent();
#if defined(BISCOT_PORTABLE_PLAYER)
    if(!safe->isCurrentlyModal())return;
    if(peer&&peer->isFocused()&&!safe->list.hasKeyboardFocus(true)&&(!focused||focused==safe.getComponent()||!safe->isParentOf(focused)))safe->list.grabKeyboardFocus();
    const bool peerReady=peer&&peer->isFocused();
#else
    if(safe->finishPending)return;
    // Embedded VST3 peers need not report isFocused() when a child owns focus.
    if(peer&&!safe->list.hasKeyboardFocus(true)&&(!focused||focused==safe.getComponent()||(safe->getParentComponent()&&safe->getParentComponent()->isParentOf(focused)&&!safe->isParentOf(focused))))safe->list.grabKeyboardFocus();
    const bool peerReady=peer!=nullptr;
#endif
    auto* handler=safe->list.getAccessibilityHandler();
    if(!peerReady||!safe->list.hasKeyboardFocus(true)||!handler||!handler->getNativeImplementation()){
     if(attempt<12)safe->announceInitial(attempt+1);return;
    }
    const auto row=safe->list.getSelectedRow();if(!juce::isPositiveAndBelow(row,safe->labels.size()))return;
    safe->announced=true;announceToActiveScreenReader(safe->list,safe->menuTitle+". "+safe->labels[row],true);
   });
  }
 public:
  ExportChoiceDialog(juce::Component* parent,int songs,double sr,std::array<int,5> lastRates)
#if defined(BISCOT_PORTABLE_PLAYER)
   :PlaylistCloseAlert("Audio Export",juce::String(),juce::MessageBoxIconType::NoIcon,parent),count(songs),hostRate(sr),remembered(lastRates){
#else
   :count(songs),hostRate(sr),remembered(lastRates){
   (void)parent;setName("Audio Export");setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
   heading.setAccessible(false);addAndMakeVisible(heading);addAndMakeVisible(list);addAndMakeVisible(cancel);
   list.setExplicitFocusOrder(1);cancel.setExplicitFocusOrder(2);cancel.setWantsKeyboardFocus(true);cancel.onClick=[this]{exitModalState(0);};
#endif
   setTitle("Audio Export");list.setModel(this);list.setRowHeight(26);list.setSize(420,26*6+8);list.setWantsKeyboardFocus(true);list.setMultipleSelectionEnabled(false);
#if defined(BISCOT_PORTABLE_PLAYER)
   addCustomComponent(&list);addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
#endif
   showLevel(0,0);
  }
  ~ExportChoiceDialog()override{list.setModel(nullptr);
#if defined(BISCOT_PORTABLE_PLAYER)
   removeCustomComponent(0);
#endif
  }
#if !defined(BISCOT_PORTABLE_PLAYER)
  void setCompleted(std::function<void(int)> cb){completed=std::move(cb);}
  void paint(juce::Graphics& g)override{g.fillAll(juce::Colour(0xff222b38));}
  void resized()override{auto a=getLocalBounds().reduced(18);heading.setBounds(a.removeFromTop(34));cancel.setBounds(a.removeFromBottom(34).removeFromRight(110));a.removeFromBottom(8);list.setBounds(a);}
  bool dispatchKey(const juce::KeyPress& k){
   if(cancel.hasKeyboardFocus(true)){if(k.getModifiers().getRawFlags()==0&&(k.getKeyCode()==juce::KeyPress::returnKey||k.getKeyCode()==juce::KeyPress::spaceKey)){exitModalState(0);return true;}}
   else if(list.keyPressed(k))return true;
   return keyPressed(k);
  }
  bool keyPressed(const juce::KeyPress& k)override{
   if(isPlainEscape(k)){exitModalState(0);return true;}
   if(k.getKeyCode()==juce::KeyPress::tabKey&&!k.getModifiers().isCtrlDown()&&!k.getModifiers().isAltDown()){if(cancel.hasKeyboardFocus(true))list.grabKeyboardFocus();else cancel.grabKeyboardFocus();return true;}
   return true; // do not pass modal navigation to the host
  }
#endif
  SidExportMode mode()const{return sidExportMenuMode(modeIndex);}
  SidAudioExportFormat format()const{return static_cast<SidAudioExportFormat>(formatIndex+1);}
  int rate()const{return sidExportRates(formatIndex+1)[size_t(rateIndex)];}
  void focusList(){
#if !defined(BISCOT_PORTABLE_PLAYER)
   juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
#endif
   list.grabKeyboardFocus();
#if !defined(BISCOT_PORTABLE_PLAYER)
   if(auto* handler=list.getAccessibilityHandler();list.hasKeyboardFocus(true)&&handler&&handler->getNativeImplementation())handler->grabFocus();
#endif
   announceInitial();
  }
 };
#if !defined(BISCOT_PORTABLE_PLAYER)
 std::unique_ptr<ExportChoiceDialog> embeddedExport;
 std::vector<juce::Component::SafePointer<juce::Component>> exportHidden;
 void restoreEmbeddedExport(){embeddedExport.reset();for(auto& c:exportHidden)if(c)c->setVisible(true);exportHidden.clear();resized();}
#endif
 void closeExportMenu(){exportNameDialog=false;returningFromDialog=true;lastFocus=&exportButton;dialogResult.clear();restoreFocus();}
 void exportMenu(){
  if(exportJob){exportJob->signalThreadShouldExit();report("Cancelling audio export");return;}
  if(exportNameDialog)return;
  if(playlistNames.isEmpty()){report("Playlist empty");return;}
  std::vector<int> selectedSongs;for(int r:marks.rows())if(juce::isPositiveAndBelow(r,int(displayRows.size())))selectedSongs.push_back(displayRows[size_t(r)].first);
  auto rows=sidExportRows(std::move(selectedSongs),proc.currentSidEntry(),int(playlistRows.size()));
  if(rows.empty()){report("No songs selected");return;}
  exportNameDialog=true;returningFromDialog=true;lastFocus=&exportButton;dialogResult.clear();
  auto* dialog=new ExportChoiceDialog(this,int(rows.size()),proc.getSampleRate()>0?proc.getSampleRate():44100.,proc.sidPlayerUi.exportRates);
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  auto completion=[safe,dialog,rows=std::move(rows)](int result){
   if(!safe)return;
   if(result!=1){
#if !defined(BISCOT_PORTABLE_PLAYER)
    safe->restoreEmbeddedExport();
#endif
    safe->closeExportMenu();return;
   }
   const auto mode=dialog->mode();const auto format=dialog->format();const int rate=dialog->rate();
#if !defined(BISCOT_PORTABLE_PLAYER)
   safe->restoreEmbeddedExport();
#endif
   safe->proc.sidPlayerUi.exportRates[size_t(int(format)-1)]=rate;
   juce::MessageManager::callAsync([safe,mode,format,rate,rows]{if(!safe)return;if(!safe->isShowing()){safe->exportNameDialog=false;safe->returningFromDialog=false;return;}safe->askExportName(mode,format,rate,rows);});
  };
#if defined(BISCOT_PORTABLE_PLAYER)
  dialog->enterModalState(true,juce::ModalCallbackFunction::create(std::move(completion)),true);dialog->focusList();
#else
  embeddedExport.reset(dialog);exportHidden.clear();
  for(int i=0;i<getNumChildComponents();++i){auto* c=getChildComponent(i);if(c->isVisible())exportHidden.emplace_back(c);}
  // The actual list is a child of the host editor, with no second HWND.
  for(auto& c:exportHidden)if(c)c->setVisible(false);
  dialog->setCompleted(std::move(completion));addAndMakeVisible(*dialog);dialog->setBounds(getLocalBounds());dialog->toFront(false);dialog->focusList();
#endif
 }
 void listenExport(){
  if(chooser)return;const auto renderFolder=proc.sidLastAudioExport;
  if(!renderFolder.isDirectory()){report("No completed audio export");return;}
  const auto folder=renderFolder.getChildFile("audio");
  if(!folder.isDirectory()){report("No exported audio files");return;}
  // Open the real OS file manager, even for one file. No modal picker, no
  // intercepted selection keys and no per-file launch by the plugin.
  rememberFocus(&listenExportButton);
  if(!folder.startAsProcess())report("Cannot open exported audio folder");
 }
 void showExportComplete(){
  if(pendingExportComplete==juce::File()||chooser||durationDialog||exportNameDialog||returningFromDialog||fxOpen()||juce::Component::getCurrentlyModalComponent())return;
  const auto folder=pendingExportComplete;pendingExportComplete=juce::File();
  auto* dialog=new ExportCompleteAlert(folder.getFullPathName(),this);durationDialog=true;returningFromDialog=true;
  rememberFocus(&playlist);juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,folder](int result){if(!safe)return;safe->durationDialog=false;
   safe->lastAreaFocus=nullptr;safe->rememberFocus(&safe->playlist);safe->forceMenuReturnSpeech=result==0;safe->restoreFocus();
   if(result==1){const auto audio=folder.getChildFile("audio");if(!audio.isDirectory()||!audio.startAsProcess())safe->report("Cannot open exported audio folder");}
  }),true);
  dialog->focusOpen();announceToActiveScreenReader(*dialog,"Audio export complete. "+folder.getFullPathName());
 }
 void pollExport(){
  if(!exportJob){showExportComplete();return;}
  if(!exportJob->isThreadRunning()){const auto error=exportJob->error;const auto folder=exportJob->folder;if(error.isEmpty())proc.sidLastAudioExport=folder;exportJob.reset();exportButton.setButtonText("Export Audio");exportButton.setTitle("Export Audio");exportButton.setName("Export Audio");updateShortcutHints();const auto message=error.isEmpty()?"100 percent. Audio export complete. "+folder.getFullPathName():error;if(error.isEmpty()){pendingExportComplete=folder;showExportComplete();}else if(returningFromDialog)dialogResult=message;else report(message);return;}
  const int percent=std::clamp(int(exportJob->progress.load()*100.f),0,99);if(percent/5>lastExportPercent/5){lastExportPercent=percent;report(juce::String(percent)+" percent");}
 }
 void changeFile(int dir){const int old=proc.currentSidEntry(), n=int(playlistRows.size());if(n<=0)return;const int next=std::clamp(old+dir,0,n-1);if(next!=old){for(int r=0;r<int(displayRows.size());++r)if(displayRows[size_t(r)]==std::make_pair(next,false)){playlist.selectRow(r);break;}}}
 void closeGrid(){gridOpen=false;proc.setSidGridEditing(false);lastAreaFocus=nullptr;updateCurrentRowAccessibility(true);playlist.grabKeyboardFocus();syncPlaylist();resized();rememberFocus(&playlist);announceArea(&playlist);repaint();}
 void openGrid(juce::Component* source){
  if(source==&edit&&!commitEdit(false))return;
  if(playlistNames.isEmpty()){if(source!=&playlist)playlist.grabKeyboardFocus();return;}
  if(proc.sidEntryLocked()){playlist.grabKeyboardFocus();report("SID locked. Grid unavailable");return;}
  if(gridOpen&&source==&grid)return;
  gridOpen=true;syncPlaylist();resized();lastAreaFocus=nullptr;grid.grabKeyboardFocus();rememberFocus(&grid);announceArea(&grid);repaint();
 }
 void toggleAutomation(juce::Component& source){
  if(proc.sidEntryLocked()){report("SID locked");return;}
  auto* p=parameter();if(!p)return;
  if(proc.toggleReaperEnvelopeActive(p)){autoState=proc.getReaperEnvelopeActive(p);refreshLabels();announceToActiveScreenReader(source,labelFor(selected));}
  else {announceToActiveScreenReader(source,"Automation unavailable");p->beginChangeGesture();p->setValueNotifyingHost(p->getValue());p->endChangeGesture();}
 }
public:
 std::function<void()> onClose,onHostClose,onOpenTracker;
 // Both VST3 and Portable expose these menu commands.
 std::function<void()> onShortcutEdit,onMenuAbout;
 std::function<void(bool)> onShortcutFile;
#if defined(BISCOT_PORTABLE_PLAYER)
 std::function<void()> onAudioSettings,onHistoryCheckpoint,onMidiDevice;
 std::function<void(bool)> onHistoryUndo;
 void refreshAfterHistory(){if(fxOpen())closePlayerFx();closeGrid();syncSongs();}
#endif
 std::function<void(int)> onOpenSampler;
 std::function<void()> onCaptureCompleted;
 const shortcuts::Settings* shortcutSettings=nullptr;
 void updateShortcutHints(){
  if(!shortcutSettings)return;
  auto hint=[&](juce::Component& c,const char* id){c.setDescription(shortcutSettings->hint(id));};
  playlist.setDescription({});hint(lengthMode,"sidCtlLengthMode");hint(lengthButton,"sidCtlLengths");grid.setDescription({});
  auto buttonHint=[&](Button& b,const char* label,const char* id){const auto k=shortcutSettings->hint(id);b.setButtonText(juce::String(label)+(k.isEmpty()?juce::String():"  "+k));b.setName(label);b.setTitle(label);b.setDescription(k);};
#if defined(BISCOT_PORTABLE_PLAYER)
  buttonHint(trackerButton,"Tracker","sidCtlOpenTracker");
#endif
  updateHvscButton();buttonHint(exportButton,exportJob?"Cancel Audio Export":"Export Audio","sidCtlExport");buttonHint(fxButton,"Player FX","sidCtlPlayerFx");info.setTitle("SID Information "+shortcutSettings->hint("sidCtlInfo"));
  hints.setText("SID: "+shortcutSettings->hint("sidCtlChipSelector")+" | Sections: "+shortcutSettings->hint("sidCtlPagePrevious")+" / "+shortcutSettings->hint("sidCtlPageNext")+" | "+shortcutSettings->hint("sidCtlToggle")+": Grid | "+shortcutSettings->hint("sidCtlOpen")+": Open SID | "+shortcutSettings->hint("sidCtlPlay")+": Play/Stop | "+shortcutSettings->hint("sidCtlPause")+": Play/Pause",juce::dontSendNotification);
 }
 bool handleKey(const juce::KeyPress& k,juce::Component* source,bool fromFx=false){
  if(collectionInstalling()||sidImportJob){if(isPlainEscape(k)){if(hvscDialog)hvscDialog->requestCancel();if(sidImportDialog)sidImportDialog->requestCancel();}return true;}
  if(playlistCloseDialog&&playlistCloseDialog->isCurrentlyModal()){if(isPlainEscape(k)){playlistCloseDialog->exitModalState(0);return true;}return false;}
  if(chipSelector&&chipSelector->isCurrentlyModal())return chipSelector->dispatchKey(k);
  const auto volumeChord=shortcuts::fromKey(k);
  if(repeatedInfo.lastPhysical&&repeatedInfo.lastPhysical!=volumeChord.code){repeatedInfo.reset();stopTimer();}
  if(!chooser&&!durationDialog&&!exportNameDialog&&(!fxOpen()||fromFx)){
   const bool up=shortcutSettings?shortcutSettings->matches("sidCtlVolumeUp",volumeChord):volumeChord==shortcuts::Chord{juce::KeyPress::upKey,shortcuts::ctrl};
   const bool down=shortcutSettings?shortcutSettings->matches("sidCtlVolumeDown",volumeChord):volumeChord==shortcuts::Chord{juce::KeyPress::downKey,shortcuts::ctrl};
   auto* volumeSource=(!source||source==this)?juce::Component::getCurrentlyFocusedComponent():source;
   const bool onSlider=volumeSource==&globalVolume||(volumeSource&&globalVolume.isParentOf(volumeSource));
   if(onSlider&&volumeChord.mods==0&&(volumeChord.code==juce::KeyPress::upKey||volumeChord.code==juce::KeyPress::downKey)){changeGlobalVolume(volumeChord.code==juce::KeyPress::upKey?1:-1);return true;}
   if(up||down){changeGlobalVolume(up?1:-1);return true;}
  }
#if !defined(BISCOT_PORTABLE_PLAYER)
  // Some VST hosts forward keys to the editor instead of the focused child.
  if(embeddedExport)return embeddedExport->dispatchKey(k);
#endif
  if(exportNameDialog)return false; // native name dialog owns its keys
#if defined(BISCOT_PORTABLE_PLAYER)
  if(shortcuts::isHostUndoKey(k)){if(onHistoryUndo)onHistoryUndo(k.getModifiers().isShiftDown());return true;}
  if(onHistoryCheckpoint&&!isTransportHistoryKey(k))onHistoryCheckpoint();
#else
  if(shortcuts::isHostUndoKey(k))return false;
#endif
  if(fxOpen()&&!fromFx)return fxPanel->handle(k,source);
  using K=juce::KeyPress;const auto chord=shortcuts::fromKey(k);const int code=chord.code,m=chord.mods;
  const bool ctrl=(m&shortcuts::ctrl)!=0,alt=(m&shortcuts::alt)!=0,shift=(m&shortcuts::shift)!=0;
  if(!source||source==this)source=juce::Component::getCurrentlyFocusedComponent();
  if(auto* focused=canonicalFocus(source)){source=focused;if(!fromFx)recordControlFocus(focused);if(source!=lastAreaFocus.getComponent())lastAreaFocus=nullptr;}
  if(source&&source!=&playlist&&playlist.isParentOf(source))source=&playlist;
  if(durationDialog)return false;
  if(menuCommand<0&&!fromFx&&!chooser&&!exportNameDialog){const auto hot=menuHotkey(chord,shortcutSettings?*shortcutSettings:shortcuts::Settings{},gridArea(source)?shortcuts::sidGridScope:shortcuts::sidPlayerAreaScope);if(hot){menus.open(hot==1);return true;}}
  if(!fromFx&&(source==&openMenu||source==&saveMenu)&&m==0){
   auto& menu=source==&openMenu?openMenu:saveMenu;
   const int count=source==&openMenu?4:2;
   if(code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey){const int old=menu.getSelectedId(),next=std::clamp(old+(code==K::upKey||code==K::leftKey?-1:1),1,count);if(next!=old){menu.setSelectedId(next,juce::dontSendNotification);announceToActiveScreenReader(menu,menu.getText());}return true;}
   if(code==K::returnKey){if(source==&openMenu){const int id=menu.getSelectedId();choose(id==2?Dialog::sidFolder:id==3?Dialog::playlistOpen:id==4?Dialog::playlistSetOpen:Dialog::sid);}else if(menu.getSelectedId()==2)savePlaylistSetDialog();else choose(Dialog::playlistSave);return true;}
  }
  if(!fromFx&&code==K::tabKey&&(m==0||m==shortcuts::shift)){if(source!=&edit||commitEdit(false))moveFocus(source,shift?-1:1);return true;}
  if(!shortcutSettings&&!fromFx&&m==shortcuts::alt&&code=='L'){openGrid(source);return true;}
  if(!chooser&&!exportNameDialog&&(menuCommand==shortcuts::indexOf("sidCtlMetronome")||(shortcutSettings?shortcutSettings->matches("sidCtlMetronome",chord):(m==(shortcuts::ctrl|shortcuts::shift)&&code=='M')))){if(source==&edit&&!commitEdit(false))return true;handleMetronomeShortcut(source);return true;}
  if(source!=&playlist||(m!=0&&m!=shortcuts::shift)||!juce::CharacterFunctions::isLetter(k.getTextCharacter()))resetListSearch();
  if(m==shortcuts::alt&&(code=='C'||code==K::F4Key)){if(onHostClose)onHostClose();return true;}
  if(!chooser&&!exportNameDialog&&!shortcutSettings&&m==shortcuts::alt&&code=='F'){if(source==&edit&&!commitEdit(false))return true;openPlayerFx(source);return true;}
  // Remember is a lightweight metadata shortcut, independent of the grid.
  if(source!=&edit&&(!source||!edit.isParentOf(source))&&!chooser&&!exportNameDialog&&
     (menuCommand==shortcuts::indexOf("sidCtlRememberPosition")||(shortcutSettings?shortcutSettings->matches("sidCtlRememberPosition",chord):shortcuts::Settings{}.matches("sidCtlRememberPosition",chord)))){report(proc.toggleSidRememberPosition());return true;}
  if(source!=&edit)syncSliceMode();
  
  if(source&&source!=&edit&&edit.isParentOf(source))source=&edit;
  if(source&&source!=&value&&value.isParentOf(source))source=&value;
  // Marker and metadata keys are shared by both builds. Preserve native
  // numeric typing and the Keyboard-theme parameter row keys.
  const auto numberedMatch=[&](const char* id){return menuCommand>=0?menuCommand==shortcuts::indexOf(id):shortcutSettings?shortcutSettings->matches(id,chord):shortcuts::Settings{}.matches(id,chord);};
  if(source!=&edit){
   syncMarkerBank();
   if(numberedMatch("sidCtlPlaylistName")){numberedInfoPress(0,code,tabTitle());return true;}
   if(numberedMatch("sidCtlPositionInfo")){const auto position=proc.sidTransportPosition();const int row=proc.currentSidEntry();if(position>=0.&&row>=0)report(juce::String(position,3)+" seconds. "+juce::String(row+1)+" of "+juce::String(int(playlistRows.size())));return true;}
   for(int i=1;i<=9;++i)if(numberedMatch(("sidCtlInfo"+juce::String(i)).toRawUTF8())){const auto message=proc.sidNumberedInfo(i);numberedInfoPress(i,code,message);return true;}
   if(numberedMatch("sidCtlMarkerPrevBank")||numberedMatch("sidCtlMarkerNextBank")){const int next=sidCueNextBank(markerBank,numberedMatch("sidCtlMarkerNextBank")?1:-1);if(next!=markerBank){markerBank=next;report("Markers "+juce::String(markerBank*10+1)+" to "+juce::String(markerBank*10+10));}return true;}
   for(int i=1;i<=10;++i){const bool replace=numberedMatch(("sidCtlMarkerSet"+juce::String(i)).toRawUTF8());if(replace||(!(gridArea(source)&&keyboardTheme())&&numberedMatch(("sidCtlMarker"+juce::String(i)).toRawUTF8()))){const auto message=proc.sidCueMarker(sidCueNumber(markerBank,i),replace);syncSliceMode();if(message.isNotEmpty()){if(replace)report(message);else reportTransport(message);}return true;}}
  }
  if(source==&playlist){
   // Share the explicit capture action between VST and Portable. Do not let
   // ListBox's Return/duration activation consume a completed slice.
   if(!fromFx&&menuCommand<0&&code==K::returnKey&&m==0&&playlist.hasKeyboardFocus(true)&&!proc.sidEntryLocked()&&proc.captureReady()){rememberFocus(&playlist);report(proc.captureFragment());return true;}
   const int old=playlist.getSelectedRow();
   const int listCommand=menuCommand>=0?menuCommand:shortcutSettings?shortcutSettings->assigned(chord,shortcuts::sidListScope):shortcuts::Settings{}.assigned(chord,shortcuts::sidListScope);
   const auto listMatches=[&](const char* id){return listCommand==shortcuts::indexOf(id);};
   if(!listMatches("sidCtlListRangeUp")&&!listMatches("sidCtlListRangeDown"))marks.endRange();
   if(listMatches("sidCtlListAll")){marks.all();refreshMarks();report(juce::String(playlistNames.size())+" selected");return true;}
   if(listMatches("sidCtlListClear")){marks.clear();refreshMarks();if(old>=0)announceToActiveScreenReader(playlist,currentRowTitle());return true;}
   if(listMatches("sidCtlListMark")){marks.toggle(old);refreshMarks();if(old>=0)announceToActiveScreenReader(playlist,currentRowTitle());return true;}
   if(listMatches("sidCtlListRangeUp")||listMatches("sidCtlListRangeDown")){
    bool changed=false;const int next=marks.extend(old,listMatches("sidCtlListRangeDown")?1:-1,&changed);extendingSelection=true;
    if(next>=0&&next!=old)playlist.selectRow(next);else if(changed){refreshMarks();if(old>=0)announceToActiveScreenReader(playlist,currentRowTitle());}
    extendingSelection=false;return true;
   }
   if(listMatches("sidCtlListDelete")){if(!fromFx&&!fxOpen())deleteMarkedRows();return true;}
   if(listMatches("sidCtlListMoveUp")||listMatches("sidCtlListMoveDown")){
    const int direction=listMatches("sidCtlListMoveUp")?-1:1;
    const int from=proc.currentSidEntry();auto preserved=marks;
    if(proc.moveSidPlaylistSong(direction)){
     preserved.swapRows(from,from+direction);syncPlaylist();marks=std::move(preserved);marks.resize(playlistNames.size());refreshMarks();
     announceToActiveScreenReader(playlist,currentRowTitle());
    }
    return true;
   }
   // Explicit slice selection wins over the focused player control.
   if(listMatches("sidCtlSliceCopy")){report(proc.copySidSelection());return true;}
   if(listMatches("sidCtlSliceCut")&&proc.sidEntryLocked()){const auto message=proc.cutSidPlaylistSong();syncPlaylist();syncSongs();report(message);return true;}
   if(listMatches("sidCtlSlicePaste")){const auto error=proc.pasteSidPlaylistSong();syncPlaylist();syncSongs();report(error.isEmpty()?juce::String("Pasted. ")+currentRowTitle():error);return true;}
  }else marks.endRange();
  const bool param=source==&grid||source==&value||source==&edit;
  const int scope=param?shortcuts::sidGridScope:shortcuts::sidPlayerAreaScope;
  int assigned=menuCommand>=0?menuCommand:shortcutSettings?shortcutSettings->assigned(chord,scope):-1;
  if (assigned>=0){const std::string_view id=shortcuts::definitions[size_t(assigned)].id;if(id.starts_with("sidCtlMarker")&&((source==&edit&&m==0)||(param&&keyboardTheme()&&m==0&&code>='0'&&code<='9')))assigned=-1;}
  if(source==&edit&&(m==0||m==shortcuts::shift)&&((code>='0'&&code<='9')||code==0x27||code==0xec||code=='R'||code=='+'||code=='-'))return false;
  // Song seek also works in the player area with the grid's configured chord,
  // unless the user assigned that chord to another player-area command.
  if(assigned<0&&shortcutSettings&&!param&&source!=&info){
   for(const auto* id:{"sidCtlBack","sidCtlForward"})if(shortcutSettings->get(id)==chord){assigned=shortcuts::indexOf(id);break;}
  }
  
  const auto matches=[&](const char* id){return assigned>=0&&assigned==shortcuts::indexOf(id);};
  if(!fromFx&&!fxOpen()&&!chooser&&!exportNameDialog&&matches("sidCtlSeekInterval")){if(source==&edit&&!commitEdit(false))return true;beginSeekInterval(source);return true;}
  if(!fromFx&&!fxOpen()&&!chooser&&!exportNameDialog&&matches("sidCtlSliceSeekInterval")){if(source==&edit&&!commitEdit(false))return true;beginSeekInterval(source,true);return true;}
  if(!fromFx&&!fxOpen()&&!chooser&&!exportNameDialog&&matches("sidCtlJumpPosition")){if(source==&edit&&!commitEdit(false))return true;
   if(menuCommand>=0){beginJumpPosition(source);return true;}
   const auto result=infoPress(10,code);
   if(result==PlayerDoublePress::Result::second)beginJumpPosition(source);
   else if(result==PlayerDoublePress::Result::first)report(positionMessage());
   return true;}
  if(!fromFx&&!fxOpen()&&!chooser&&!exportNameDialog&&matches("sidCtlMixRename")){beginMixRename(source);return true;}
  if(!chooser&&!exportNameDialog&&matches("sidCtlPlayerFx")){if(source==&edit&&!commitEdit(false))return true;openPlayerFx(source);return true;}
  // The settings clipboard is a player command even in the numeric Edit
  // control. Handle it before native text editing can consume Ctrl+Shift+C/V.
  const auto settingsMatch=[&](const char* id){return menuCommand>=0?menuCommand==shortcuts::indexOf(id):shortcutSettings?shortcutSettings->matches(id,chord):shortcuts::Settings{}.matches(id,chord);};
  if(!chooser&&!exportNameDialog&&(settingsMatch("sidCtlSliceInfo")||settingsMatch("sidCtlSliceSelectPrev")||settingsMatch("sidCtlSliceSelectNext")||settingsMatch("sidCtlSliceMerge"))){
   if(settingsMatch("sidCtlSliceInfo")){report(proc.sidSliceInformation());return true;}
   if(source==&edit&&!commitEdit(false))return true;
   const auto message=settingsMatch("sidCtlSliceMerge")?proc.mergeSidSlices():proc.extendSidSliceSelection(settingsMatch("sidCtlSliceSelectPrev")?-1:1);
   syncSliceMode();refreshLabels();if(message.isNotEmpty())report(message);return true;
  }
  if(!fromFx&&!fxOpen()&&!chooser&&!exportNameDialog&&source!=&info&&settingsMatch("sidCtlSplitSlice")){
   if(source==&edit&&!commitEdit(false))return true;
   const auto message=proc.splitSidSlice();syncSliceMode();refreshLabels();report(message);return true;
  }
  if(!fromFx&&!fxOpen()&&!chooser&&!exportNameDialog&&(settingsMatch("sidCtlSliceSettingsCopy")||settingsMatch("sidCtlSliceSettingsPaste"))){
   if(source==&edit&&!commitEdit(false))return true;
   const auto message=settingsMatch("sidCtlSliceSettingsCopy")?proc.copySidSliceSettings():proc.pasteSidSliceSettings();
   syncSliceMode();refreshLabels();report(message);return true;
  }
  if(source==&edit&&m==shortcuts::ctrl&&(code=='C'||code=='X'||code=='V'))return false;
  if(source==&info){
   const int caret=info.getCaretPosition(),end=info.getTotalNumChars();
   if(!alt&&!shift&&info.getHighlightedRegion().isEmpty()){
    const bool toStart=code==K::upKey||code==K::pageUpKey||(ctrl&&code==K::homeKey);
    const bool toEnd=code==K::downKey||code==K::pageDownKey||(ctrl&&code==K::endKey);
    if((!ctrl||code==K::homeKey||code==K::endKey)&&((caret==0&&toStart)||(caret==end&&toEnd)))return true;
   }
   if(ctrl&&!alt&&!shift&&code=='C'){juce::SystemClipboard::copyTextToClipboard(info.getText());announceToActiveScreenReader(info,"SID information copied");return true;}
   if(ctrl&&!alt&&!shift&&code=='A'){info.selectAll();return true;}
   if(!alt&&!ctrl){if(code==K::leftKey&&shift){info.moveCaretLeft(false,shift);return true;}if(code==K::rightKey&&shift){info.moveCaretRight(false,shift);return true;}if(code==K::upKey){info.moveCaretUp(shift);return true;}if(code==K::downKey){info.moveCaretDown(shift);return true;}if(code==K::homeKey){info.moveCaretToStartOfLine(shift);return true;}if(code==K::endKey){info.moveCaretToEndOfLine(shift);return true;}if(code==K::pageUpKey){info.pageUp(shift);return true;}if(code==K::pageDownKey){info.pageDown(shift);return true;}}
   if(assigned<0&&ctrl&&!alt&&code==K::leftKey){info.moveCaretLeft(true,shift);return true;}
   if(assigned<0&&ctrl&&!alt&&code==K::rightKey){info.moveCaretRight(true,shift);return true;}
   if(ctrl&&!alt&&code==K::homeKey){info.moveCaretToTop(shift);return true;}
   if(ctrl&&!alt&&code==K::endKey){info.moveCaretToEnd(shift);return true;}
  }
  // Grid/Value own Alt+Page for large parameter changes, never seek speed.
  // The seek interval is configured separately with Alt+V.
  if(param&&(code==K::pageUpKey||code==K::pageDownKey)&&(ctrl||alt)){
   if(m==shortcuts::alt&&source!=&edit)adjust(code==K::pageUpKey?1:-1,40);
   return true;
  }
  // Bare Page keys navigate the parameter grid, never the song seek step.
  if(param&&m==0&&(code==K::pageUpKey||code==K::pageDownKey)){if(source==&value)adjust(code==K::pageUpKey?1:-1,40);else if(source==&grid){const auto [start,end]=gridLayout().bounds(selected);select(std::clamp(selected+(code==K::pageUpKey?-5:5),start,end));}return true;}
  if(proc.sidEntryLocked()&&(matches("sidCtlFxBypass")||matches("sidCtlFxDelta")||matches("sidCtlFxClearDelta"))){report("SID locked");return true;}
  if(!fromFx&&source!=&edit&&source!=&info&&fxPanel&&fxPanel->sharedAuditionCommand(assigned))return true;
  if(param&&(matches("sidCtlSlower")||matches("sidCtlFaster")))return true;
  if(code==K::escapeKey&&m==0){if(source==&edit){if(commitEdit(true))grid.grabKeyboardFocus();return true;}if(source==&value){grid.grabKeyboardFocus();return true;}
#if !defined(BISCOT_PORTABLE_PLAYER)
   if(onClose)onClose();
#endif
   return true;}
#if !defined(BISCOT_PORTABLE_PLAYER)
  if(assigned<0&&!fromFx&&(shortcutSettings?shortcutSettings->matches("sidPlayer",chord):(m==shortcuts::alt&&code=='P'))){if(source==&edit&&!commitEdit(false))return true;if(onClose)onClose();return true;}
#endif
  // Use General's actual assignments, not hardcoded Alt+D / Alt+S. A local
  // SID command wins if an existing custom map uses the same combination.
  if(assigned<0&&shortcutSettings&&onOpenSampler){
   const int target=shortcutSettings->samplerPageForPlayer(chord,scope);
   if(target>=0){if(source==&edit&&!commitEdit(false))return true;rememberFocus(source);onOpenSampler(target);return true;}
  }
  if(gridOpen&&(param||menuCommand>=0)&&(isOperatorPage()||page==8)&&
     (matches("sidCtlChipSelector")||matches("sidCtlVoicePrevious")||matches("sidCtlChipNext")||matches("sidCtlChipPrevious")||(!shortcutSettings&&alt&&code=='H'))){
   if(source==&edit&&!commitEdit(false))return true;if(proc.sidEntryLocked())return true;
   const bool jump=matches("sidCtlChipNext")||matches("sidCtlChipPrevious")||(!shortcutSettings&&ctrl);
   const int dir=matches("sidCtlVoicePrevious")||matches("sidCtlChipPrevious")||(!shortcutSettings&&shift)?-1:1;
   if(page==8){const int next=sidAdjacentPhysicalChip(chip,int(availableChips()),dir);if(next>=0){chip=next;lastOplGrid=isOplGrid();proc.sidPlayerUi.chip=chip;const auto id=next<int(sidChips())?sidChipVolumeIndex(unsigned(next)):sidOplFirst;const auto& rows=entries();const auto at=std::find(rows.begin(),rows.end(),id);if(at!=rows.end()){lastSelected[7]=int(at-rows.begin());search.reset();populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,labelFor(selected));}}return true;}
   if(jump){const int next=sidAdjacentPhysicalChip(chip,int(sidChips()),dir);if(next>=0)selectPhysicalOperator(next*3);return true;}
   if(isOplGrid()){oplVoiceIndex=(oplVoiceIndex+9+dir)%9;populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,sectionName()+". "+labelFor(selected));}
   else selectPhysicalOperator(sidAdjacentOperator(chip,page,int(sidChips()),dir));
   return true;
  }
  if(assigned>=0){
#if defined(BISCOT_PORTABLE_PLAYER)
   if(matches("sidCtlOpenTracker")&&onOpenTracker){if(source==&edit&&!commitEdit(false))return true;rememberFocus(source);onOpenTracker();return true;}
#endif
   if(matches("sidCtlTheme")){if(source==&edit&&!commitEdit(false))return true;toggleTheme(source);return true;}
   if(matches("sidCtlChipSelector")){if(!gridOpen&&!fromFx)return true;if(source==&edit&&!commitEdit(false))return true;openChipSelector(source);return true;}
   int directPage=0;
   if(matches("sidCtlPage1"))directPage=1;
   if(matches("sidCtlPage2"))directPage=internalPage(2);
   if(matches("sidCtlPage3"))directPage=7;
   if(matches("sidCtlPage4"))directPage=8;
   const bool adjacent=matches("sidCtlPagePrevious")||matches("sidCtlPageNext");
   if(directPage||adjacent){
    if(!gridOpen&&!fromFx)return true;
    if(proc.sidEntryLocked()){report("SID locked. Grid unavailable");return true;}
    if(adjacent){const int target=logicalPage()+(matches("sidCtlPagePrevious")?-1:1);if(target<1||target>4)return true;directPage=internalPage(target);}
    if(directPage<1||directPage>8)return true;
    if(source==&edit&&!commitEdit(false))return true;
    if(directPage!=page)selectPage(directPage,!adjacent);else if(!adjacent){if(source!=&grid)grid.grabKeyboardFocus();announceToActiveScreenReader(grid,chipSpeechPrefix()+labelFor(selected));}
    return true;
   }

   if(matches("sidCtlSongLoop")||matches("sidCtlPlaylistLoop")){if(source==&edit&&!commitEdit(false))return true;const auto msg=matches("sidCtlSongLoop")?proc.toggleSidSongRepeat():proc.toggleSidPlaylistRepeat();if(msg.isNotEmpty())report(msg);return true;}
   if(matches("sidCtlScrubZoomIn")||matches("sidCtlScrubZoomOut")){const int old=proc.sidUserSeekMs.load(),next=sidAdjacentScrubZoom(old,matches("sidCtlScrubZoomIn")?1:-1);if(next!=old){proc.sidUserSeekMs.store(next);report(juce::String(next/1000.,3)+" seconds");}return true;}
   if(matches("sidCtlLock")){if(source==&edit&&!commitEdit(false))return true;std::vector<int> songs;if(source==&playlist&&!marks.rows().empty()){for(int r:marks.rows())if(juce::isPositiveAndBelow(r,int(displayRows.size()))&&!displayRows[size_t(r)].second)songs.push_back(displayRows[size_t(r)].first);}else songs.push_back(proc.currentSidEntry());const auto msg=proc.toggleSidEntryLocks(std::move(songs));if(proc.sidEntryLocked()&&fxOpen())closePlayerFx();syncPlaylist();syncSongs();report(msg);return true;}
   if(matches("sidCtlPlaylistNew")||matches("sidCtlPlaylistNext")||matches("sidCtlPlaylistPrevious")||matches("sidCtlPlaylistClose")||matches("sidCtlPlaylistCloseAll")){
    if(source==&edit&&!commitEdit(false))return true;
    if(matches("sidCtlPlaylistNew"))newPlaylist();else if(matches("sidCtlPlaylistClose"))requestClosePlaylist();else if(matches("sidCtlPlaylistCloseAll"))requestCloseAllPlaylists();else changePlaylistTab(matches("sidCtlPlaylistNext")?1:-1);return true;
   }
   if(matches("sidCtlCompare")){
    if(source==&edit&&!proc.sidComparingOriginal()&&!commitEdit(false))return true;
    const auto message=proc.toggleSidCompare();syncSongs();refreshLabels();
    if(source==&edit)edit.setText(editTextFor(index(),gridValue(index())),false);
    report(message);return true;
   }
   if(matches("sidCtlGridInfinite")){if(param){proc.setSidGridEditing(true);syncSongs();report("Infinite");}return true;}
   if(proc.sidEntryLocked()&&(matches("sidCtlCaptureStart")||matches("sidCtlCaptureEnd")||matches("sidCtlTrim")||matches("sidCtlSlower")||matches("sidCtlFaster")||matches("sidCtlVarispeedDown")||matches("sidCtlVarispeedUp")||matches("sidCtlLengthMode")||matches("sidCtlAuto")||matches("sidCtlAutoAlias")||matches("sidCtlReset"))){report("SID locked");return true;}
   if(matches("sidCtlAuto")||matches("sidCtlAutoAlias")){if(param)toggleAutomation(*source);return true;}
   if(matches("sidCtlToggle")){openGrid(source);return true;}
   if(matches("sidCtlSliceClear")){if(param&&(sliceMode||curveRow(index()))){auto i=index();const bool curve=curveRow(i);if(curve)i=curveParameter(i);if(proc.clearSidSliceLane(i,curve)){sliceUi=proc.sidSliceUiSnapshot();refreshLabels();report(sliceUi.mix?"Slice automation removed. Start value held":"Slice automation removed. Global value");}}return true;}
   if(matches("sidCtlReset")){
    // Preserve native Backspace while typing; reset the selected Grid/Value parameter.
    if(source==&edit&&code==K::backspaceKey&&m==0)return false;
    if(param){setValue(gridParameter(index()).initial,true,true);return true;}return false;
   }
   if(source==&edit&&!commitEdit(false))return true;
   if(matches("sidCtlCaptureStart"))markSlice(false,source);
   else if(matches("sidCtlCaptureEnd"))markSlice(true,source);
   else if(matches("sidCtlSliceGlobal")){toggleSliceContextWithSpeech();}
   else if(matches("sidCtlSliceStart")||matches("sidCtlSliceEnd")){const int mode=matches("sidCtlSliceStart")?1:2;const auto message=proc.setSidSliceEditMode(mode);syncSliceMode();if(gridOpen&&sliceMode){grid.grabKeyboardFocus();}refreshLabels();if(gridOpen&&!proc.sidEntryLocked()&&message.startsWith("Slice ")&&sliceMode==mode)report(message+". "+gridName(index())+", "+formatted(index(),gridValue(index())));else report(message);}
   else if(matches("sidCtlDeleteSlice"))deleteSliceDialog(source);
   else if(matches("sidCtlDeleteSliceContent"))deleteSliceContentDialog(source);
   else if(matches("sidCtlSliceCopy")||matches("sidCtlSliceCut")||matches("sidCtlSlicePaste")){if(matches("sidCtlSlicePaste")){const auto error=proc.pasteSidSlice();syncPlaylist();syncSongs();report(error.isEmpty()?juce::String("Slice pasted. ")+currentRowTitle():error);}else if(matches("sidCtlSliceCut"))report(proc.copySidSlice(true));else report(proc.copySidSelection());syncSliceMode();refreshLabels();}
   else if(matches("sidCtlRewind")){reportTransport(proc.rewindSidSong());syncSliceMode();refreshLabels();}
   else if(matches("sidCtlJumpSliceStart")||matches("sidCtlJumpSliceEnd")){reportTransport(proc.jumpSidSliceBoundary(matches("sidCtlJumpSliceEnd")));syncSliceMode();refreshLabels();}
   else if(matches("sidCtlCaptureLoop")){const auto message=proc.toggleFragmentLoop();syncSliceMode();refreshLabels();report(message);}
   else if(matches("sidCtlCapturePrev")||matches("sidCtlCaptureNext")){const auto message=proc.navigateCaptureRegion(matches("sidCtlCapturePrev")?-1:1);if(message.isNotEmpty()){syncSliceMode();refreshLabels();if(!fromFx&&param&&gridOpen&&!proc.sidEntryLocked()&&sliceMode>0)report(message+(sliceMode==1?" Start. ":" End. ")+gridName(index())+", "+formatted(index(),gridValue(index())));else reportTransport(message);}}
   else if(matches("sidCtlCaptureNearestPrev")||matches("sidCtlCaptureNearestNext")){const auto message=proc.navigateCaptureRegion(matches("sidCtlCaptureNearestPrev")?-1:1,true);if(message.isNotEmpty()){syncPlaylist(true);syncSongs();reportTransport(message);}}
   else if(matches("sidCtlOpenFolder"))choose(Dialog::sidFolder);
   else if(matches("sidCtlOpen"))choose();
   else if(matches("sidCtlList")){if(source==&edit&&!commitEdit(false))return true;if(gridOpen){closeGrid();return true;}rememberFocus(&playlist);if(source!=&playlist){lastAreaFocus=nullptr;updateCurrentRowAccessibility(true);playlist.grabKeyboardFocus();announceArea(&playlist);}else announceToActiveScreenReader(playlist,"List. "+currentRowTitle(),true);}
   else if(matches("sidCtlInfo")){infoShown=true;info.setVisible(true);resized();refreshInfo();if(source!=&info)lastAreaFocus=nullptr;info.grabKeyboardFocus();announceArea(&info);}
   else if(matches("sidCtlExport"))exportMenu();
   else if(matches("sidCtlLengthMode"))lengthMode.grabKeyboardFocus();
   else if(matches("sidCtlPlay"))playStop();
   else if(matches("sidCtlPause"))playPause();
   else if(matches("sidCtlLengths"))hvscMenu();
   else if(matches("sidCtlPlaylistOpen"))choose(Dialog::playlistOpen);
   else if(matches("sidCtlPlaylistSetOpen"))choose(Dialog::playlistSetOpen);
   else if(matches("sidCtlPlaylistSave"))savePlaylistNow();
   else if(matches("sidCtlPlaylistSaveAs"))choose(Dialog::playlistSave);
   else if(matches("sidCtlPlaylistSetSaveCurrent"))savePlaylistSetNow();
   else if(matches("sidCtlPlaylistSetSave"))savePlaylistSetDialog();
   else if(matches("sidCtlPauseRow"))beginPauseEdit(source?source:&playlist);
   else if(matches("sidCtlFade"))beginFadeEdit(source?source:&playlist);
   else if(matches("sidCtlPrevFile")||matches("sidCtlNextFile"))changeFile(matches("sidCtlPrevFile")?-1:1);
   else if(matches("sidCtlPrevSong")||matches("sidCtlNextSong"))changeFile(matches("sidCtlPrevSong")?-1:1);
   else if(matches("sidCtlSlower")||matches("sidCtlFaster"))changeSpeed(matches("sidCtlFaster")?1:-1);
   else if(matches("sidCtlVarispeedDown")||matches("sidCtlVarispeedUp"))changeVarispeed(matches("sidCtlVarispeedUp")?1:-1);
   else if(matches("sidCtlVolumeUp")||matches("sidCtlVolumeDown"))changeGlobalVolume(matches("sidCtlVolumeUp")?1:-1);
   else if(matches("sidCtlSliceBack")||matches("sidCtlSliceForward")){const auto ms=proc.seekSidSlice((matches("sidCtlSliceBack")?-1:1)*proc.sidUserSliceSeekMs.load());if(ms>=0)syncSliceMode();reportSeek(ms);}
   else if(matches("sidCtlBack")||matches("sidCtlForward")||matches("sidCtlPlayerBack")||matches("sidCtlPlayerForward")){const int ms=proc.seekNativeSid(((matches("sidCtlBack")||matches("sidCtlPlayerBack"))?-1:1)*proc.sidUserSeekMs.load());syncSliceMode();refreshLabels();reportSeek(ms);}
   return true;
  }
  if(shortcutSettings&&shortcutSettings->original(chord,scope)>=0&&!(param&&keyboardTheme()&&m==0&&code>='0'&&code<='9'))return true;
#if !defined(BISCOT_PORTABLE_PLAYER)

#endif
  if(source==&lengthMode&&m==0&&(code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey)){int old=lengthMode.getSelectedId();int next=std::clamp(old+(code==K::upKey||code==K::leftKey?-1:1),1,3);if(next!=old)lengthMode.setSelectedId(next,juce::sendNotificationSync);return true;}
  if(source==&lengthMode&&m==0&&code==K::returnKey){if(lengthMode.getSelectedId()==2)beginManualLengthEdit();else lengthMode.showPopup();return true;}
  if(proc.sidEntryLocked()&&((!shortcutSettings&&((code>=K::F1Key&&code<=K::F8Key)||(alt&&shift&&(code==K::leftKey||code==K::rightKey))))||(code=='E'&&alt))){report("SID locked. Grid unavailable");return true;}
  if(!shortcutSettings&&code>=K::F1Key&&code<=K::F4Key&&m==0){if(!gridOpen)return true;const int n=internalPage(code-K::F1Key+1);if(n==page){if(source==&edit&&!commitEdit(false))return true;if(source!=&grid)grid.grabKeyboardFocus();announceToActiveScreenReader(grid,chipSpeechPrefix()+labelFor(selected));return true;}if(source!=&edit||commitEdit(false))selectPage(n,true);return true;}
  if(code==K::tabKey&&ctrl&&!alt)return true;
  if(!shortcutSettings&&alt&&shift&&!ctrl&&(code==K::leftKey||code==K::rightKey)){if(!gridOpen)return true;const int n=logicalPage()+(code==K::leftKey?-1:1);if(n>=1&&n<=4&&(source!=&edit||commitEdit(false)))selectPage(internalPage(n));return true;}
  if(code=='E'&&m==shortcuts::alt){if(gridOpen&&source!=&edit)enterEdit();return true;}
  if(source==&edit){if(code==K::returnKey){if(commitEdit(true))grid.grabKeyboardFocus();return true;}if(code==K::upKey||code==K::downKey)return true;return false;}
  if(m==0&&code==K::returnKey){if(auto* button=dynamic_cast<Button*>(source);button&&button->hasKeyboardFocus(true)){button->triggerClick();return true;}}
  if(source==&playlist){
   if((m==0||m==shortcuts::shift)&&searchPlaylist(k.getTextCharacter()))return true;resetListSearch();
   const int old=playlist.getSelectedRow(),n=playlistNames.size();

   if(m==0&&(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey)){if(n>0){int next=code==K::homeKey?0:code==K::endKey?n-1:std::clamp(old+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-8:8),0,n-1);if(next!=old)playlist.selectRow(next);}return true;}
   if(m==0&&code==K::returnKey){beginDurationEdit(&playlist);return true;}
  }

  if(param){
   if(keyboardTheme()){
    if(m==0){const int offset=shortcuts::isFunctionKey(code)?-1:parameterKeyboard::keyOffset(code);
     if(offset>=0){const int target=parameterKeyboard::keyTarget(selected,offset,int(entries().size()));if(target>=0){if(target==selected)announceToActiveScreenReader(grid,labelFor(selected));else select(target);}return true;}
     if(code==K::upKey||code==K::downKey){adjust(code==K::upKey?1:-1);return true;}
     if(code==K::leftKey||code==K::rightKey){changeStep(code==K::rightKey?1:-1);return true;}
     if(code==K::homeKey||code==K::endKey){adjustLimit(code==K::homeKey);return true;}
     if(code==K::pageUpKey||code==K::pageDownKey){adjust(code==K::pageDownKey?-1:1,40);return true;}
    }
    if(m==shortcuts::alt&&(code==K::upKey||code==K::downKey)){const int target=parameterKeyboard::blockTarget(selected,code==K::upKey?-1:1,int(entries().size()));if(target>=0)select(target);return true;}
    if(!alt&&!ctrl&&parameterKeyboard::keyOffset(code)>=0)return true;
   }
   // Same Grid / Value contract as the main synth: Alt+Up increases,
   // Alt+Down decreases, Alt+Shift is ten steps. Keyboard consumed its
   // block navigation above; no new keyboard-theme chords are introduced.
   if(m==shortcuts::alt){
    if(code==K::upKey){adjust(1);return true;}
    if(code==K::downKey){adjust(-1);return true;}
    if(code==K::leftKey){changeStep(-1);return true;}
    if(code==K::rightKey){changeStep(1);return true;}
    if(code==K::homeKey||code==K::endKey){adjustLimit(code==K::homeKey);return true;}
   }
   if(m==(shortcuts::alt|shortcuts::shift)){
    if(code==K::upKey){adjust(1,10);return true;}
    if(code==K::downKey){adjust(-1,10);return true;}
   }
   if(ctrl&&!alt&&!shift&&(code==K::homeKey||code==K::endKey)){select(code==K::homeKey?0:int(entries().size())-1);return true;}
   if(m==0){
    if(code==K::backspaceKey){if(!shortcutSettings)setValue(gridParameter(index()).initial,true,true);return true;}
    if(code==K::returnKey){if(source==&grid)value.grabKeyboardFocus();else grid.grabKeyboardFocus();return true;}
    if(source==&value){if(code==K::upKey||code==K::downKey){adjust(code==K::upKey?1:-1);return true;}if(code==K::leftKey||code==K::rightKey){changeStep(code==K::rightKey?1:-1);return true;}if(code==K::homeKey||code==K::endKey){adjustLimit(code==K::homeKey);return true;}}
    else{if(code==K::upKey){moveGrid(-1,0);return true;}if(code==K::downKey){moveGrid(1,0);return true;}if(code==K::leftKey){moveGrid(0,-1);return true;}if(code==K::rightKey){moveGrid(0,1);return true;}const auto [start,end]=gridLayout().bounds(selected);if(code==K::homeKey||code==K::endKey){select(code==K::homeKey?start:end);return true;}if(code==K::pageUpKey||code==K::pageDownKey){select(std::clamp(selected+(code==K::pageUpKey?-5:5),start,end));return true;}}
   }
   if(!ctrl&&!alt&&(code>='A'&&code<='Z')){auto found=search.next(wchar_t(code),selected,int(entries().size()),shift?-1:1,juce::Time::getMillisecondCounter(),[this](int n){return std::wstring(gridName(entries()[size_t(n)]).toWideCharPointer());});if(found>=0)select(found);return true;}else search.reset();
  }
  // Every navigation key, including modified arrows, is consumed at boundaries.
  return code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey||code==K::tabKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey;
 }
 explicit SidPlayerPanel(BiscotProcessor& p):proc(p){
  setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);setWantsKeyboardFocus(true);
  heading.setAccessible(false);tabStrip.setAccessible(false);tabStrip.setWantsKeyboardFocus(false);addAndMakeVisible(tabStrip);hints.setAccessible(false);status.setWantsKeyboardFocus(false);addAndMakeVisible(heading);addAndMakeVisible(status);addAndMakeVisible(hints);
  hints.setText("F1-F8 / Alt+Shift+Left/Right: sections | Alt+Up/Down: value | Ctrl+O: Open | Ctrl+G: Playlist | Ctrl+P: Intro / Tail | Ctrl+I: Fades | Space: Play/Stop | Ctrl+Space: Play/Pause",juce::dontSendNotification);
  int order=1;auto add=[&](juce::Component& c,const juce::String& name){addAndMakeVisible(c);c.setName(name);c.setExplicitFocusOrder(order++);c.setWantsKeyboardFocus(true);};
  add(grid,"Grid");grid.setTitle({});grid.setDescription({});grid.setEditableText(false);grid.setJustificationType(juce::Justification::centredLeft);grid.onChange=[this]{selectedFromGrid();};
  add(value,"Value");value.setSliderStyle(juce::Slider::LinearHorizontal);value.setTextBoxStyle(juce::Slider::TextBoxRight,true,130,25);value.onValueChange=[this]{if(!updating)setValue(value.getValue(),false);};
  add(edit,"Edit");edit.setMultiLine(false);edit.setTabKeyUsedAsCharacter(false);edit.setInputRestrictions(8,"0123456789-+");
  add(openMenu,"Open");openMenu.addItem("Open SID",1);openMenu.addItem("Open SID Folder",2);openMenu.addItem("Open Playlist",3);openMenu.addItem("Open Multi Playlist",4);openMenu.setSelectedId(1,juce::dontSendNotification);add(playlist,"SID List");playlist.setModel(this);playlist.setRowHeight(26);playlist.setMultipleSelectionEnabled(false);
  add(globalVolume,"Output Volume");globalVolume.setTitle("Output Volume");globalVolume.setSliderStyle(juce::Slider::LinearHorizontal);globalVolume.setTextBoxStyle(juce::Slider::TextBoxRight,true,70,25);globalVolume.setRange(0,100,monitorVolumeStep);syncGlobalVolume();globalVolume.onValueChange=[this]{proc.setGlobalVolume(int(globalVolume.getValue()));};
  add(info,"SID Information");info.setMultiLine(true,true);info.setReturnKeyStartsNewLine(false);info.setReadOnly(true);info.setScrollbarsShown(true);info.setCaretVisible(true);info.setPopupMenuEnabled(false);info.setTabKeyUsedAsCharacter(false);info.setTitle("SID Information");info.setBorder(juce::BorderSize<int>(8));
  add(lengthMode,"Song Length Mode");lengthMode.addItem("Database",1);lengthMode.addItem("Manual",2);lengthMode.addItem("Infinite",3);
  lengthMode.onChange=[this]{if(lengthMode.getSelectedId()<1)return;if(proc.sidComparingOriginal()){syncSongs();report("Original. Switch to Compare to edit");return;}if(lengthMode.getSelectedId()==2){beginManualLengthEdit();return;}proc.setSidLengthMode(static_cast<SidLengthMode>(lengthMode.getSelectedId()-1));syncPlaylist();syncSongs();};

  add(lengthButton,"HVSC");add(trackerButton,"Tracker");trackerButton.onClick=[this]{if(onOpenTracker)onOpenTracker();};add(saveMenu,"Save As");saveMenu.addItem("Save Playlist As",1);saveMenu.addItem("Save Multi Playlist As",2);saveMenu.setSelectedId(1,juce::dontSendNotification);add(exportButton,"Export Audio");add(listenExportButton,"Play exported audio");listenExportButton.onClick=[this]{listenExport();};add(fxButton,"Player FX");fxButton.onClick=[this]{openPlayerFx(&fxButton);};exportButton.onClick=[this]{exportMenu();};
#if defined(BISCOT_PORTABLE_PLAYER)
  add(audioSettingsButton,"Audio Settings");add(vstFolderButton,"VST3 Folder");add(shortcutEditButton,"Edit Shortcuts");
  audioSettingsButton.onClick=[this]{if(onAudioSettings)onAudioSettings();};vstFolderButton.onClick=[this]{choosePortableVstFolder();};shortcutEditButton.onClick=[this]{if(onShortcutEdit)onShortcutEdit();};
#endif
  lengthButton.onClick=[this]{hvscMenu();};
  initMenus();
  for(auto* c:std::array<juce::Component*,10>{&openMenu,&saveMenu,&exportButton,&listenExportButton,&globalVolume,&lengthMode,&lengthButton,&trackerButton,&fxButton,&info})c->setVisible(false);
#if defined(BISCOT_PORTABLE_PLAYER)
  for(auto* c:std::array<juce::Component*,3>{&audioSettingsButton,&vstFolderButton,&shortcutEditButton})c->setVisible(false);
#endif

  for(size_t i=0;i<sidSingleParameterCount;++i)if(i!=sidSubsongStepIndex&&i!=sidSongStepIndex&&i!=sidSeekStepIndex&&!sidIsLegacySeekSpeed(i)&&i!=sidPlaylistMidiChannelIndex&&i!=sidPlaylistMidiExclusiveIndex)groups[size_t(sidPlayerParameters[i].page-1)].push_back(i);
  {auto& filter=groups[5];auto at=std::find(filter.begin(),filter.end(),size_t(37));filter.insert(at==filter.end()?at:at+1,sidFilterEngineIndex);}
  // Only current-song settings and the transport/audition switches. Navigation
  // commands stay in their shortcuts and retain their legacy host IDs.
  for(size_t i=sidDelaySendFirst;i<sidEventPanFirst;++i)groups[6].push_back(i);
  for(size_t i=sidFxRoutingFirst;i<sidFxRoutingEnd;++i)groups[6].push_back(i);
  for(unsigned op=0;op<3;++op){groups[op+1].push_back(sidNoisePitchFor(op));for(unsigned f=0;f<sidNoiseFieldCount;++f)groups[op+1].push_back(sidNoiseSynthesisIndex(op,f));for(unsigned f=0;f<sidVolumeMasks.size();++f)groups[op+1].push_back(sidWaveVolumeIndex(op,f));}
  for(unsigned op=0;op<3;++op){auto& g=groups[op+1];const auto at=std::find(g.begin(),g.end(),size_t(sidVoiceIndex(op)+3));const auto offset=std::distance(g.begin(),at)+(at!=g.end()?1:0);for(unsigned f=0;f<4;++f)g.insert(g.begin()+offset+f,sidEventPanIndex(op,f));}
  for(unsigned op=0;op<3;++op){auto& g=groups[op+1];const auto sh=sidShapeIndex(op);
   auto at=std::find(g.begin(),g.end(),size_t(sidVoiceIndex(op)+3));g.insert(at+1,{sh,sh+1});
   at=std::find(g.begin(),g.end(),size_t(sidVoiceIndex(op)+7));
   // Natural SID mask order, with all fifteen original waveforms adjacent.
   const auto waveOffset=std::distance(g.begin(),at)+1;
   for(unsigned mask=1;mask<16;++mask)g.insert(g.begin()+waveOffset+mask-1,sidWaveReplaceIndex(op,mask));
   at=std::find(g.begin(),g.end(),size_t(sidVoiceIndex(op)+8));g.insert(at+1,sh+2);
  }
  {auto& g=groups[5];auto at=std::find(g.begin(),g.end(),size_t(33));g.insert(at+1,sidCutoffDepthIndex);}
  groups[7].insert(groups[7].begin(),sidChipVolumeFirst);
  groups[7].push_back(sidStereoPositionIndex);
  groups[0]={chipGridIndex,sidTriggerIndex,compareGridIndex,sidSpeedIndex,sidTempoIndex,sidTempoSyncIndex,sidSourceBpmIndex,sidNoiseCharacterIndex};
  for(int pg:{4,5})groups[0].insert(groups[0].end(),groups[pg].begin(),groups[pg].end());
  oplGroups[0]={chipGridIndex,sidTriggerIndex,compareGridIndex,sidSpeedIndex,sidTempoIndex,sidTempoSyncIndex,sidSourceBpmIndex};for(unsigned f=2;f<oplGlobalCount;++f)oplGroups[0].push_back(sidOplFirst+f);
  oplGroups[6]={sidOplDelaySend};for(auto i:groups[6])if(i>=39&&i<=44)oplGroups[6].push_back(i);for(size_t slot=0;slot<4;++slot){oplGroups[6].push_back(sidFxModeIndex(slot));for(size_t v=0;v<oplVoices;++v)oplGroups[6].push_back(sidOplFxSendIndex(slot,v));}oplGroups[7]={sidOplFirst,sidOplFirst+1,45,46};
  for(unsigned v=0;v<9;++v){for(unsigned f=0;f<oplVoiceStride;++f)oplVoiceGroups[v].push_back(sidOplFirst+oplVoice(v,f));oplVoiceSliceGroups[v]=sidSliceGridRows(oplVoiceGroups[v],curveFirst);}
  for(unsigned pg=0;pg<8;++pg){oplSliceGroups[pg]=sidSliceGridRows(oplGroups[pg],curveFirst);if(pg==0)oplSliceGroups[pg].insert(oplSliceGroups[pg].begin()+3,{sliceStartGridIndex,sliceEndGridIndex});}
  for(unsigned c=1;c<sidMaxChips;++c)for(size_t pg=0;pg<groups.size();++pg)for(auto i:groups[pg])extraGroups[c-1][pg].push_back(i==chipGridIndex||i==compareGridIndex||boundaryRow(i)?i:sidChipParameter(i,c));
  for(unsigned c=0;c<sidMaxChips;++c)for(size_t pg=0;pg<groups.size();++pg){const auto& src=c==0?groups[pg]:extraGroups[c-1][pg];sliceGroups[c][pg]=sidSliceGridRows(src,curveFirst);if(pg==0){auto& rows=sliceGroups[c][pg];rows.insert(rows.begin()+2,{sliceStartGridIndex,sliceEndGridIndex});}}
  for(unsigned count=0;count<=sidMaxChips;++count){
   auto& g=allMasterGroups[count];for(unsigned c=0;c<count;++c)g.push_back(sidChipVolumeIndex(c));g.insert(g.end(),{45,46});for(unsigned c=0;c<count;++c)g.push_back(sidChipParameter(sidStereoPositionIndex,c));
   auto& h=hybridMasterGroups[count];h=g;h.insert(h.begin()+count,sidOplFirst);h.push_back(sidOplFirst+1);
   allMasterSliceGroups[count]=sidSliceGridRows(g,curveFirst);hybridMasterSliceGroups[count]=sidSliceGridRows(h,curveFirst);
  }
  sliceUi=proc.sidSliceUiSnapshot();sliceMode=sliceUi.mode;sliceNumber=sliceUi.number;
  chip=std::clamp(proc.sidPlayerUi.chip,0,int(availableChips())-1);page=std::clamp(proc.sidPlayerUi.page,1,8);if(page==5||page==6)page=1;if(isOperatorPage())sidOperatorPage=page;lastOplGrid=isOplGrid();lastSelected=proc.sidPlayerUi.selected;
  proc.sidPlayerUi.pauseSelected=false;loadThemes();populate();syncPlaylist();syncSongs();
  lastFocus=focusSlot(proc.sidPlayerUi.focus);gridFocus=focusSlot(proc.sidPlayerUi.gridFocus);playerFocus=focusSlot(proc.sidPlayerUi.playerFocus);int tabOrder=1;for(auto* c:std::array<juce::Component*,14>{&playlist,&info,&globalVolume,&openMenu,&saveMenu,&exportButton,&listenExportButton,&lengthMode,&lengthButton,&trackerButton,&fxButton,&grid,&value,&edit})c->setExplicitFocusOrder(tabOrder++);
#if defined(BISCOT_PORTABLE_PLAYER)
  for(auto* c:std::array<juce::Component*,3>{&audioSettingsButton,&vstFolderButton,&shortcutEditButton})c->setExplicitFocusOrder(tabOrder++);
#endif
  fxPanel=std::make_unique<SidPlayerFxPanel>(proc.sidPlayerFx,proc.sidPlayerUi.fxSlot,proc.sidPlayerUi.fxFocus);addChildComponent(*fxPanel);fxPanel->onTopologyEdit=[this](const std::function<juce::String()>& action){return proc.editSidFxTopology(action);};fxPanel->onCopySlot=[this](int slot){if(!proc.sidPlayerFx.isReady())return juce::String("Player FX not ready");const auto saved=proc.sidPlayerFx.snapshot()[size_t(slot)];if(!saved.occupied)return juce::String("Empty FX slot");proc.sidFxClipboard=saved;return juce::String("FX copied. ")+saved.description.name;};fxPanel->onPasteSlot=[this](int slot){if(!proc.sidFxClipboard)return juce::String("No copied FX");const auto error=proc.editSidFxTopology([&]{return proc.sidPlayerFx.paste(slot,*proc.sidFxClipboard);});return error.isEmpty()?juce::String("FX pasted. ")+proc.sidPlayerFx.name(slot):error;};fxPanel->onSharedMessage=[this](const juce::String& message){report(message);};fxPanel->onClose=[this]{closePlayerFx();};fxPanel->onHostClose=[this]{if(onHostClose)onHostClose();};fxPanel->fxShortcut=[this](shortcuts::Chord c){return shortcutSettings?shortcutSettings->assigned(c,shortcuts::sidFxScope):shortcuts::Settings{}.assigned(c,shortcuts::sidFxScope);};fxPanel->onPlayerKey=[this](const juce::KeyPress& key,bool typing){return sharedFxKey(key,typing);};fxPanel->keyboardMode=[this]{return keyboardTheme();};fxPanel->onPlay=[this]{playStop();};fxPanel->onPause=[this]{playPause();};
 }
 ~SidPlayerPanel() override {stopTimer();if(hvscJob)hvscJob->signalThreadShouldExit();if(sidImportJob)sidImportJob->signalThreadShouldExit();finishOperationDialog(hvscDialog);finishOperationDialog(sidImportDialog);proc.setSidGridEditing(false);playlist.setModel(nullptr);}
 bool keyPressed(const juce::KeyPress& k)override{return handleKey(k,juce::Component::getCurrentlyFocusedComponent());}
 void rememberHostLocation(){
#if !defined(BISCOT_PORTABLE_PLAYER)
  if(embeddedExport){restoreEmbeddedExport();exportNameDialog=false;lastFocus=&exportButton;rememberFocus(&exportButton);}
#endif
  if(!hostRestorePending&&!returningFromDialog&&!durationDialog&&!chooser&&!exportNameDialog){if(fxOpen())fxPanel->rememberUiFocus();else if(auto* c=canonicalFocus(juce::Component::getCurrentlyFocusedComponent()))rememberFocus(c);}
  // Freeze the location before Windows moves focus while closing the host window.
  hostClosing=true;hostRestorePending=true;returningFromDialog=true;if(fxPanel)fxPanel->suspendUiTracking();
 }
 void restoreMenuFocus(){forceMenuReturnSpeech=true;returningFromDialog=true;hostRestorePending=true;hostFocusKnown=false;restoreFocus();}
 void restoreAfterHostFocus(){
  if(hostClosing||chooser||durationDialog||exportNameDialog)return;
  if(!hostRestorePending&&hostFocusKnown)return;
  if(!returningFromDialog)lastFocus=focusSlot(proc.sidPlayerUi.focus);returningFromDialog=true;hostRestorePending=true;
  if(fxOpen()){if(fxPanel->restoreUiFocus()){hostRestorePending=false;hostFocusKnown=true;returningFromDialog=false;}return;}
  restoreFocus();
 }
 void serviceHostFocus(){
  // Native and internal modal dialogs have their own return-focus target.
  if(chooser||durationDialog||exportNameDialog||(!hostRestorePending&&returningFromDialog))return;
  const auto* peer=getPeer();const bool focused=isShowing()&&peer&&(peer->isFocused()||hasKeyboardFocus(true));
  if(!focused){if(hostFocusKnown||hostClosing){hostFocusKnown=false;hostClosing=false;hostRestorePending=true;returningFromDialog=true;if(fxPanel)fxPanel->suspendUiTracking();}return;}
  if(!hostClosing&&hostRestorePending)restoreAfterHostFocus();
 }
 void importExplorerSids(juce::Array<juce::File> files){rememberTabMarks();proc.ensureExplorerSidPlaylist();finishTabChange();startSidImport(std::move(files),false,true);}
 void importTrackerSid(const juce::File& file){juce::Array<juce::File> files;files.add(file);rememberTabMarks();proc.ensureTrackerSidPlaylist();finishTabChange();startSidImport(std::move(files),false,true);}
#if defined(BISCOT_PORTABLE_PLAYER)
 void activateAfterWorkspace(){
  const int remembered=proc.sidPlayerUi.focus;
  activate();
  auto* target=focusSlot(remembered);
  if(gridArea(target)&&!proc.sidEntryLocked()){gridOpen=true;syncPlaylist();populate();resized();}
  if(!target->isEnabled()||!target->isVisible())target=&playlist;
  rememberFocus(target);returningFromDialog=true;hostRestorePending=true;serviceHostFocus();
 }
#endif
 void activate(){
  if(collectionInstalling()||sidImportJob){setVisible(true);return;}
#if !defined(BISCOT_PORTABLE_PLAYER)
  if(embeddedExport){restoreEmbeddedExport();exportNameDialog=false;}
#endif
  hostClosing=false;hostFocusKnown=false;hostRestorePending=true;
  metronomePressPending=false;++metronomePressSerial;
  if(fxOpen())closePlayerFx();
  gridOpen=false;
  auto* target=static_cast<juce::Component*>(&playlist);proc.sidPlayerUi.fxOpen=false;rememberFocus(target);
  returningFromDialog=true;lastAreaFocus=nullptr;themeKeyDown=false;loadThemes();if(!gridFocus)gridFocus=&grid;if(!playerFocus||!playerFocus->isShowing())playerFocus=&playlist;durationDialog=false;resized();proc.enterSidMode();proc.refreshSidLengths();setVisible(true);syncPlaylist();syncSongs();populate();
  status.setText(proc.sidActive.load()?(proc.sidIsCapturedItem()?currentRowTitle():file.getFileName())+(proc.sidSongs.load()>1?". Subsong "+juce::String(proc.sidSong.load())+" of "+juce::String(proc.sidSongs.load()):juce::String())+". "+durationText():"Open a SID file",juce::dontSendNotification);
  if(!target->isEnabled()||!target->isVisible())target=&playlist;
  // Do not grab the first visible button while the host is still creating its peer.
  lastFocus=target;if(target==&playlist)updateCurrentRowAccessibility(true);
  serviceHostFocus();
  if(!hvscJob){try{hvscLocal=hvsc::installed(hvscPath(proc.sidRoot().getChildFile("HVSC")));}catch(...){}startHvsc();}
 }
 bool bulkImportInProgress()const{return sidImportJob!=nullptr;}
 bool externalImportBlocked()const{return sidImportJob!=nullptr||collectionInstalling()||chooser||durationDialog;}
 void refresh(){serviceHostFocus();if(!isShowing())return;pollHvsc();pollSidImport();if(collectionInstalling()||sidImportJob)return;syncGlobalVolume();
#if !defined(BISCOT_PORTABLE_PLAYER)
  if(embeddedExport)return; // keep the underlying controls hidden and focus stable
#endif
  if(fxOpen()&&proc.sidEntryLocked())closePlayerFx();
  if(fxOpen()){if(themeKeyDown&&shortcutSettings){const auto key=shortcutSettings->get("sidCtlTheme");if(key==shortcuts::disabledChord||!juce::KeyPress::isKeyCurrentlyDown(key.code))themeKeyDown=false;}fxPanel->refreshSong();pollExport();if(playlistRevision!=proc.sidPlaylistRevision.load()){proc.setSidGridEditing(!proc.sidEntryLocked());syncPlaylist();syncSongs();}bool captured=false;if(const auto message=proc.takeCaptureMessage(&captured);message.isNotEmpty()){report(message);if(captured&&onCaptureCompleted){closePlayerFx();onCaptureCompleted();}}return;}if(!chooser&&!durationDialog&&!exportNameDialog&&!returningFromDialog){if(auto* c=canonicalFocus(juce::Component::getCurrentlyFocusedComponent())){const bool editing=gridArea(c)&&!proc.sidEntryLocked();if(editing!=proc.sidGridIsEditing()){proc.setSidGridEditing(editing);syncSongs();}}}if(!juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown())marks.endRange();if(themeKeyDown&&shortcutSettings){const auto key=shortcutSettings->get("sidCtlTheme");if(key==shortcuts::disabledChord||!juce::KeyPress::isKeyCurrentlyDown(key.code))themeKeyDown=false;}pollExport();bool captured=false;if(const auto message=proc.takeCaptureMessage(&captured);message.isNotEmpty()){report(message);if(captured&&onCaptureCompleted){onCaptureCompleted();return;}}if(playlistRevision!=proc.sidPlaylistRevision.load()){syncPlaylist();syncSongs();}syncSliceMode();autoState=proc.getReaperEnvelopeActive(parameter());refreshLabels();}
 void resized()override{
#if !defined(BISCOT_PORTABLE_PLAYER)
  if(embeddedExport){embeddedExport->setBounds(getLocalBounds());return;}
#endif
  if(fxPanel)fxPanel->setBounds(getLocalBounds());
  auto a=getLocalBounds().reduced(12);menus.setBounds(a.removeFromTop(26));heading.setBounds(a.removeFromTop(30));tabStrip.setBounds(a.removeFromTop(24));status.setBounds(a.removeFromTop(28));
  auto side=a.removeFromRight(gridOpen?a.getWidth()/3:a.getWidth());
  if(infoShown)info.setBounds(side.removeFromBottom(std::max(80,side.getHeight()/3)).reduced(4));playlist.setBounds(side.reduced(4));
  hints.setVisible(gridOpen&&!fxOpen());if(!gridOpen){drawingArea=juce::Rectangle<int>();return;}
  hints.setBounds(a.removeFromBottom(30));auto controls=a.removeFromBottom(48);edit.setBounds(controls.removeFromRight(160));controls.removeFromRight(10);value.setBounds(controls);a.removeFromBottom(14);grid.setBounds(a.removeFromTop(32));a.removeFromTop(10);drawingArea=a;
 }
 void paint(juce::Graphics& g)override{
  if(fxOpen()||!gridOpen||proc.sidEntryLocked())return;
  const auto layout=gridLayout();const int columns=layout.columns();if(columns<=0||drawingArea.isEmpty())return;const int gap=8,w=std::max(1,(drawingArea.getWidth()-(columns-1)*gap)/columns),h=juce::jmax(8,juce::jmin(40,drawingArea.getHeight()/std::max(1,layout.maxRows())-4));
  for(int i=0;i<int(entries().size());++i){auto r=juce::Rectangle<int>(drawingArea.getX()+layout.column(i)*(w+gap),drawingArea.getY()+(i-layout.bounds(i).first)*(h+4),w,h);g.setColour(juce::Colour(i==selected?0xff365d82:0xff222b38));g.fillRoundedRectangle(r.toFloat(),4.f);g.setColour(juce::Colour(0xffe5edf6));g.setFont(juce::Font(13.f));g.drawFittedText(labelFor(i),r.reduced(6,2),juce::Justification::centredLeft,1);}
 }
 void mouseDown(const juce::MouseEvent& e)override{if(!gridOpen||proc.sidEntryLocked())return;const auto layout=gridLayout();const int columns=layout.columns();if(columns<=0||!drawingArea.contains(e.getPosition()))return;const int gap=8,w=std::max(1,(drawingArea.getWidth()-(columns-1)*gap)/columns),h=juce::jmax(8,juce::jmin(40,drawingArea.getHeight()/std::max(1,layout.maxRows())-4));const int col=(e.x-drawingArea.getX())/(w+gap),row=(e.y-drawingArea.getY())/(h+4),n=layout.at(col,row);if(n>=0){select(n);grid.grabKeyboardFocus();}}
};
}
#endif
