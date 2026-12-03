// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "PluginProcessor.h"
#include "ScreenReaderAnnouncer.h"
#include "ShortcutPreferences.h"
#include "IncrementalParameterSearch.h"
#include "SidWavExport.h"
#include "TrackerLibraryFileNames.h"
namespace biscot {
class SidPlayerPanel final : public juce::Component, private juce::ListBoxModel {
 BiscotProcessor& proc;
 // Same native Grid / Value / Edit controls as the main BiscotEditor. Override
 // the child key handlers before ComboBox/Slider can consume navigation keys.
 struct Grid final : juce::ComboBox {
  SidPlayerPanel& owner;
  explicit Grid(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this);}
 } grid{*this}, songs{*this}, lengthMode{*this};
 struct Value final : juce::Slider {
  SidPlayerPanel& owner;
  explicit Value(SidPlayerPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this);}
 } value{*this};
 struct Edit final : juce::TextEditor {
  SidPlayerPanel& owner;
  explicit Edit(SidPlayerPanel& p):juce::TextEditor("Edit"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextEditor::keyPressed(k);}
  void focusGained(FocusChangeType c) override {juce::TextEditor::focusGained(c);selectAll();}
 } edit{*this};
 struct DurationEdit final : juce::TextEditor {
  SidPlayerPanel& owner;
  explicit DurationEdit(SidPlayerPanel& p):juce::TextEditor("Song length"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextEditor::keyPressed(k);}
 } durationEdit{*this};
 struct Info final : juce::TextEditor {
  SidPlayerPanel& owner;
  explicit Info(SidPlayerPanel& p):juce::TextEditor("SID Information"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextEditor::keyPressed(k);}
 } info{*this};
 juce::Component::SafePointer<juce::Component> durationReturn;
 int durationRow=-1;unsigned durationSong=0;

 struct Button final : juce::TextButton {
  SidPlayerPanel& owner;
  Button(SidPlayerPanel& p,const juce::String& name):juce::TextButton(name),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::TextButton::keyPressed(k);}
 };
 juce::StringArray playlistNames;
 struct PlaylistList final : juce::ListBox {
  SidPlayerPanel& owner;
  explicit PlaylistList(SidPlayerPanel& p):juce::ListBox("SID List"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,this)||juce::ListBox::keyPressed(k);}
 } playlist{*this};
 Button openButton{*this,"Open SID"},playButton{*this,"Play / Stop"},lengthButton{*this,"Open Songlengths"},loadPlaylistButton{*this,"Open Playlist"},savePlaylistButton{*this,"Save Playlist As"},exportButton{*this,"Export WAV"};
 std::unique_ptr<SidWavExportJob> exportJob;
 int playlistRevision=-1;
 bool updatingPlaylist=false;
 bool mappingOpen=false;int mappingRow=-1;std::array<int,3> mappingDraft{{60,60,60}};
 int getNumRows() override {return mappingOpen?3:playlistNames.size();}
 juce::String getNameForRow(int row) override {
  if(mappingOpen&&row>=0&&row<3){const char* names[]{"Original Key","Low Key","High Key"};const int note=mappingDraft[size_t(row)];return juce::String(names[row])+", "+juce::MidiMessage::getMidiNoteName(note,true,true,4)+", "+juce::String(note);}
  return juce::isPositiveAndBelow(row,playlistNames.size())?playlistNames[row]:juce::String();
 }
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow) override {if(selectedRow)g.fillAll(juce::Colour(0xff365d82));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
 void updateCurrentRowAccessibility(){const int row=playlist.getSelectedRow();playlist.setTitle(juce::isPositiveAndBelow(row,getNumRows())?getNameForRow(row):juce::String("SID List, empty"));}
 void selectedRowsChanged(int row) override {
  updateCurrentRowAccessibility();
  if(mappingOpen){if(!updatingPlaylist&&row>=0&&row<3)announceToActiveScreenReader(playlist,getNameForRow(row));return;}
  if(updatingPlaylist||row<0||row>=playlistNames.size()||row==proc.currentSidEntry())return;
  const auto error=proc.selectSidEntry(row,true);syncPlaylist();syncSongs();
  if(error.isNotEmpty())report(error);else if(proc.sidPlaylistSaveFailed.load())report("Playlist could not be saved. "+playlistNames[row]);else announceToActiveScreenReader(playlist,playlistNames[row]);
 }
 void syncPlaylist(){
  if(mappingOpen){if(mappingRow==proc.currentSidEntry()&&!proc.sidEntryLocked())return;mappingOpen=false;proc.sidMappingListen.store(false);proc.sidMappingNote.store(-1);updatingPlaylist=true;playlist.updateContent();updatingPlaylist=false;}
  updatingPlaylist=true;auto names=proc.sidEntries();if(!(names==playlistNames)){playlistNames=names;playlist.updateContent();}
  const auto row=proc.currentSidEntry();if(row>=0&&row<playlistNames.size())playlist.selectRow(row,true,true);else playlist.deselectAllRows();
  playlistRevision=proc.sidPlaylistRevision.load();updatingPlaylist=false;updateCurrentRowAccessibility();playlist.repaint();
  const bool locked=proc.sidEntryLocked();const bool inGrid=grid.hasKeyboardFocus(true)||value.hasKeyboardFocus(true)||edit.hasKeyboardFocus(true);if(locked&&inGrid&&isShowing())playlist.grabKeyboardFocus();
  grid.setVisible(!locked);value.setVisible(!locked);edit.setVisible(!locked);lengthMode.setEnabled(!locked);repaint();
 }

 void beginMapping(){
  if(proc.sidEntryLocked()){report("SID locked. Unlock before mapping");return;}const int row=proc.currentSidEntry();if(row<0){report("No SID selected");return;}
  mappingRow=row;mappingDraft=proc.sidEntryMapping(row);mappingOpen=true;proc.sidMappingNote.store(-1);proc.sidMappingListen.store(true);updatingPlaylist=true;playlist.updateContent();playlist.selectRow(0,true,true);updatingPlaylist=false;updateCurrentRowAccessibility();playlist.grabKeyboardFocus();playlist.repaint();announceToActiveScreenReader(playlist,getNameForRow(0));
 }
 void pollMapping(){
  const int note=proc.sidMappingNote.exchange(-1);const int row=playlist.getSelectedRow();if(!mappingOpen||note<0||row<0||row>2)return;
  if(row==0&&mappingDraft[0]==mappingDraft[1]&&mappingDraft[0]==mappingDraft[2])mappingDraft[1]=mappingDraft[2]=note;
  mappingDraft[size_t(row)]=note;updateCurrentRowAccessibility();playlist.repaint();announceToActiveScreenReader(playlist,getNameForRow(row));
 }
 void finishMapping(bool save,bool mapped=true){
  pollMapping();if(save&&!proc.setSidEntryMapping(mappingRow,mappingDraft[0],mappingDraft[1],mappingDraft[2],mapped)){report("Invalid or overlapping key range, or SID locked");return;}
  mappingOpen=false;proc.sidMappingListen.store(false);proc.sidMappingNote.store(-1);updatingPlaylist=true;playlist.updateContent();updatingPlaylist=false;syncPlaylist();playlist.grabKeyboardFocus();report(save?(mapped?"SID mapped":"SID unmapped"):"Mapping cancelled");
 }
 juce::File file;
 std::unique_ptr<juce::FileChooser> chooser;
 juce::Component::SafePointer<juce::Component> lastFocus, gridFocus, playerFocus;
 bool gridArea(juce::Component* c)const{return c==&grid||c==&value||c==&edit;}
 // Fixed IDs, independent of disabled controls and of Tab order.
 std::array<juce::Component*,13> focusSlots(){return {&grid,&value,&edit,&openButton,&songs,&playlist,&info,&lengthMode,&playButton,&lengthButton,&loadPlaylistButton,&savePlaylistButton,&exportButton};}
 juce::Component* focusSlot(int id){auto slots=focusSlots();return slots[size_t(std::clamp(id,0,int(slots.size())-1))];}
 void rememberFocus(juce::Component* c){
  if(!c||c==&durationEdit)return;auto slots=focusSlots();auto it=std::find(slots.begin(),slots.end(),c);if(it==slots.end())return;
  const int id=int(it-slots.begin());lastFocus=c;proc.sidPlayerUi.focus=id;
  if(gridArea(c)){gridFocus=c;proc.sidPlayerUi.gridFocus=id;}else{playerFocus=c;proc.sidPlayerUi.playerFocus=id;}
 }
 bool returningFromDialog=false,focusRestorePending=false,exportNameDialog=false;
 juce::String dialogResult;
 juce::Label heading,status,hints;
 int page=1,selected=0,stepIndex=0,autoState=-1;
 bool updating=false;
 std::array<int,8> lastSelected{};
 std::array<std::vector<size_t>,8> groups;
 std::array<int,9> steps{{1,2,5,10,20,50,100,200,500}};
 IncrementalParameterSearch search;
 juce::Rectangle<int> drawingArea;
 static constexpr int rowsPerColumn=8;
 static constexpr const char* names[]{"File and transport","Operator 1","Operator 2","Operator 3","Digi","Filter","Effects","Master"};
 static juce::String numericText(size_t i,double value){return sidPlayerParameters[i].step<1.f?juce::String(value,2).replaceCharacter('.',','):juce::String(juce::roundToInt(value));}
 static juce::String formatted(size_t i,double v){
  if(i==sidTriggerIndex)return v<.25?"Off":v<.75?"Pause":"Play";
  if(i==sidSourceBpmIndex)return numericText(i,v)+" BPM";
  if(i==sidSeekSpeedIndex)return juce::String(juce::roundToInt(v))+"x";
  if(i==sidSeekSecondsIndex)return juce::String(juce::roundToInt(v))+" seconds";
  if(i==sidSongStepIndex||i==sidSubsongStepIndex)return v<.5?"Previous":v<1.5?"Idle":"Next";
  if(i==sidSeekStepIndex)return v<.5?"Backward":v<1.5?"Idle":"Forward";
  if(i==sidFilterInputGainIndex||i==sidFilterOutputGainIndex)return juce::String(v,i==sidFilterInputGainIndex?1:2).replaceCharacter('.',',')+" dB";
  if(sidPlayerParameters[i].step<1.f)return numericText(i,v)+" %";
  const int n=juce::roundToInt(v);
  const juce::String id=sidPlayerParameters[i].id;
  if(id.endsWith("Mute")||id.endsWith("Solo")||id=="sidTempoSync"||id=="sidDigiBoost"||id=="sidBypass"||id=="sidDelaySync"||id=="sidDelayPingPong")return n?"On":"Off";
  if(id.endsWith("Wave")){static constexpr const char* w[]{"Original SID","Triangle","Saw","Triangle + Saw","Pulse","Triangle + Pulse","Saw + Pulse","Triangle + Saw + Pulse","Noise","Noise + Triangle","Noise + Saw","Noise + Triangle + Saw","Noise + Pulse","Noise + Triangle + Pulse","Noise + Saw + Pulse","All"};return w[std::clamp(n,0,15)];}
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
 void report(const juce::String& text){const auto message=text+(proc.sidPlaylistSaveFailed.load()?". Warning: playlist could not be saved":"");status.setText(message,juce::dontSendNotification);status.setTitle(message);if(isShowing())announceToActiveScreenReader(status,message);}
 juce::String lengthLabel(int ms) const {return proc.sidLengthMode()==SidLengthMode::infinite?juce::String("Infinite"):juce::String(sidLengthLabel(ms));}
 juce::String durationText() const {return lengthLabel(proc.sidDurationMs.load());}
 void refreshInfo(){
  const auto text=proc.nativeSidInformation();
  if(info.getText()!=text){info.setText(text,false);info.setDescription(text);info.moveCaretToTop(false);}
 }
 void syncSongs(){
  const auto path=proc.state.state.getProperty("nativeSidPath").toString();file=path.isNotEmpty()?juce::File(path):juce::File();
  songs.clear(juce::dontSendNotification);
  if(proc.sidActive.load())for(unsigned i=1;i<=proc.sidSongs.load();++i)songs.addItem("Subsong "+juce::String(i)+", "+lengthLabel(proc.sidSubsongLength(i)),int(i));
  songs.setSelectedId(proc.sidActive.load()?int(proc.sidSong.load()):0,juce::dontSendNotification);
  songs.setEnabled(proc.sidActive.load()&&!proc.sidEntryLocked());lengthMode.setSelectedId(int(proc.sidLengthMode())+1,juce::dontSendNotification);refreshInfo();
 }
 void beginDurationEdit(juce::Component* source){
  if(proc.sidEntryLocked()){report("SID locked");return;}if(proc.sidLengthMode()!=SidLengthMode::manual||!proc.sidActive.load())return;
  durationReturn=source;durationRow=proc.currentSidEntry();durationSong=proc.sidSong.load();
  const auto ms=proc.sidDurationMs.load();durationEdit.setText(ms>0?juce::String(sidLengthLabel(ms,true)):juce::String(),false);
  durationEdit.setVisible(true);resized();durationEdit.grabKeyboardFocus();durationEdit.selectAll();
 }
 void finishDurationEdit(bool commit){
  if(commit){
   if(durationRow!=proc.currentSidEntry()||durationSong!=proc.sidSong.load()||proc.sidLengthMode()!=SidLengthMode::manual){report("Selection changed. Length not saved");}
   else{const int ms=parseSidManualLength(durationEdit.getText().trim().toStdString());if(ms<=0){announceToActiveScreenReader(durationEdit,"Enter minutes and seconds, for example 5.23");return;}
    auto error=proc.setSidManualLength(ms);if(error.isNotEmpty()){announceToActiveScreenReader(durationEdit,error);return;}syncPlaylist();syncSongs();}
  }
  durationEdit.setVisible(false);resized();if(durationReturn&&durationReturn->isShowing())durationReturn->grabKeyboardFocus();else playlist.grabKeyboardFocus();durationReturn=nullptr;
 }
 juce::Component* canonicalFocus(juce::Component* c){
  if(!c||c==this)return nullptr;
  for(auto* item:focusOrder())if(c==item||item->isParentOf(c))return item;
  if(c==&durationEdit||durationEdit.isParentOf(c))return &durationEdit;
  return nullptr;
 }
 void focusOfChildComponentChanged(FocusChangeType) override {
  if(isShowing()&&!chooser&&!exportNameDialog&&!returningFromDialog)if(auto* c=canonicalFocus(juce::Component::getCurrentlyFocusedComponent()))rememberFocus(c);
 }
 void restoreFocus(int attempt=0){
  if(focusRestorePending||!isShowing()||chooser||exportNameDialog)return;
  focusRestorePending=true;
  juce::Timer::callAfterDelay(attempt==0?100:75,[safe=juce::Component::SafePointer<SidPlayerPanel>(this),attempt]{
   if(!safe)return;safe->focusRestorePending=false;if(!safe->isShowing()||safe->chooser||safe->exportNameDialog)return;
   auto* peer=safe->getPeer();auto* returnFocus=safe->lastFocus.getComponent();
   if(!returnFocus||!returnFocus->isShowing()||!returnFocus->isEnabled())returnFocus=&safe->playlist;
   auto* handler=returnFocus->getAccessibilityHandler();
   if(!peer||!peer->isFocused()||!handler||!handler->getNativeImplementation()){
    if(attempt<12)safe->restoreFocus(attempt+1);else safe->returningFromDialog=false;return;
   }
   auto* now=safe->canonicalFocus(juce::Component::getCurrentlyFocusedComponent());
   if(!safe->returningFromDialog&&now){safe->rememberFocus(now);return;}
   juce::AccessibilityHandler::clearCurrentlyFocusedHandler();returnFocus->grabKeyboardFocus();
   if(!returnFocus->hasKeyboardFocus(true)){if(attempt<12)safe->restoreFocus(attempt+1);else safe->returningFromDialog=false;return;}
   handler->grabFocus();safe->rememberFocus(returnFocus);safe->returningFromDialog=false;
   if(returnFocus==&safe->playlist)safe->updateCurrentRowAccessibility();
   const auto label=returnFocus==&safe->grid?safe->labelFor(safe->selected):returnFocus==&safe->playlist?safe->playlist.getTitle():returnFocus==&safe->songs?safe->songs.getText():returnFocus->getName();
   const auto message=safe->dialogResult.isNotEmpty()?safe->dialogResult+". "+label:label;
   safe->dialogResult.clear();if(message.isNotEmpty())announceToActiveScreenReader(*returnFocus,message);
  });
 }
 enum class Dialog { sid, lengths, playlistOpen, playlistSave };
 void choose(Dialog kind=Dialog::sid){
  if(chooser)return;
  const bool save=kind==Dialog::playlistSave;
  auto initial=kind==Dialog::sid?proc.sidBrowseFolder():(kind==Dialog::lengths?proc.sidRoot():proc.sidPlaylistFolder());
  if(kind!=Dialog::sid)initial.createDirectory();
  if(save)initial=initial.getChildFile("My Playlist.biscot-sidplaylist");
  juce::String title=kind==Dialog::sid?"Open SID files":kind==Dialog::lengths?"Open Songlengths database":save?"Save Playlist As":"Open Playlist";
  juce::String pattern=kind==Dialog::sid?"*.sid":kind==Dialog::lengths?"*.md5":"*.biscot-sidplaylist";
  auto* focused=canonicalFocus(juce::Component::getCurrentlyFocusedComponent());
  if(focused)lastFocus=focused;else if(!lastFocus)lastFocus=&openButton;
  returningFromDialog=true;dialogResult.clear();
  chooser=std::make_unique<juce::FileChooser>(title,initial,pattern);
  const int flags=(save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode)|juce::FileBrowserComponent::canSelectFiles|(kind==Dialog::sid?juce::FileBrowserComponent::canSelectMultipleItems:0);
  chooser->launchAsync(flags,[safe=juce::Component::SafePointer<SidPlayerPanel>(this),kind](const juce::FileChooser& fc){
   if(!safe)return;auto results=fc.getResults();
   if(!results.isEmpty()){
    juce::String error;
    const auto previousCount=safe->playlistNames.size();
    if(kind==Dialog::sid){safe->proc.rememberSidBrowseFolder(results[0].getParentDirectory());error=safe->proc.appendSidFiles(results);}
    else if(kind==Dialog::lengths)error=safe->proc.importSidLengths(results[0]);
    else if(kind==Dialog::playlistOpen)error=safe->proc.openSidPlaylist(results[0]);
    else error=safe->proc.saveSidPlaylist(results[0]);
    safe->syncPlaylist();safe->syncSongs();
    if(((kind==Dialog::sid&&safe->playlistNames.size()>previousCount)||kind==Dialog::playlistOpen) && !safe->playlistNames.isEmpty()){
     const int row=safe->playlist.getSelectedRow();if(juce::isPositiveAndBelow(row,safe->playlistNames.size()))safe->playlist.scrollToEnsureRowIsOnscreen(row);
     safe->lastFocus=&safe->playlist;safe->playerFocus=&safe->playlist;
    }
    safe->dialogResult=error.isNotEmpty()?error:kind==Dialog::sid?juce::String(safe->playlistNames.size())+" SID files in playlist":kind==Dialog::lengths?"Song lengths imported into personal database":kind==Dialog::playlistOpen?"Playlist opened":"Playlist saved";
    safe->status.setText(safe->dialogResult,juce::dontSendNotification);
   }
   juce::MessageManager::callAsync([safe]{if(safe){safe->chooser.reset();safe->restoreFocus();}});
  });
 }
 double gridValue(size_t i)const{return i==sidTriggerIndex?(proc.songTransportBlocksSid()?0.:sidTransportGridValue(proc.sidValue(i))):proc.sidValue(i);}
 const auto& entries() const {return groups[size_t(page-1)];}
 size_t index()const{return entries()[size_t(selected)];}
 auto* parameter()const{return proc.state.getParameter(sidPlayerParameters[index()].id);}
 juce::String labelFor(int row)const{auto i=entries()[size_t(row)];return juce::String(sidPlayerParameters[i].name)+", "+formatted(i,i==sidTriggerIndex?gridValue(i):proc.sidValue(i))+((row==selected&&autoState==1)?", Auto":"");}
 void refreshLabels(){
  if(updating)return;
  updating=true;
  for(int row=0;row<int(entries().size());++row){auto text=labelFor(row);if(grid.getItemText(row)!=text)grid.changeItemText(row+1,text);}
  grid.setSelectedId(selected+1,juce::dontSendNotification);
  auto n=juce::String(sidPlayerParameters[index()].name)+(autoState==1?", Auto":"");
  if(value.getName()!="Value. "+n)value.setName("Value. "+n);
  if(edit.getName()!="Edit. "+n)edit.setName("Edit. "+n);
  value.setValue(gridValue(index()),juce::dontSendNotification);
  if(!edit.hasKeyboardFocus(true))edit.setText(numericText(index(),gridValue(index())),false);
  updating=false;repaint(drawingArea);
 }
 void selectedFromGrid(){
  if(updating)return;
  auto n=grid.getSelectedId()-1;if(n<0||n>=int(entries().size()))return;
  selected=n;lastSelected[size_t(page-1)]=n;proc.sidPlayerUi.selected=lastSelected;autoState=proc.getReaperEnvelopeActive(parameter());
  const auto& d=sidPlayerParameters[index()];
  stepIndex=std::min(stepIndex,d.step<1.f?int(steps.size())-1:4);
  edit.setInputRestrictions(12,d.step<1.f?"0123456789-+.,":"0123456789-+");
  updating=true;value.textFromValueFunction=[i=index()](double v){return formatted(i,i==sidTriggerIndex?sidTransportGridValue(v):v);};value.setRange(d.min,d.max,d.step);value.setValue(gridValue(index()),juce::dontSendNotification);
  edit.setText(numericText(index(),gridValue(index())),false);updating=false;refreshLabels();
 }
 void populate(){
  updating=true;grid.clear(juce::dontSendNotification);
  selected=std::clamp(lastSelected[size_t(page-1)],0,int(entries().size())-1);autoState=proc.getReaperEnvelopeActive(parameter());
  for(int r=0;r<int(entries().size());++r)grid.addItem(labelFor(r),r+1);
  grid.setSelectedId(selected+1,juce::dontSendNotification);updating=false;selectedFromGrid();
  heading.setText("SID Player - "+juce::String(names[page-1])+" ("+juce::String(page)+"/8)",juce::dontSendNotification);
 }
 void select(int n){
  n=std::clamp(n,0,int(entries().size())-1);if(n==selected)return; // silent edge
  grid.setSelectedId(n+1,juce::dontSendNotification);selectedFromGrid();announceToActiveScreenReader(grid,labelFor(selected));
 }
 void moveGrid(int row,int col){
  const int c=selected/rowsPerColumn+col,total=int(entries().size());if(c<0||c*rowsPerColumn>=total)return;
  select(std::clamp(selected+row+col*rowsPerColumn,c*rowsPerColumn,std::min(total-1,(c+1)*rowsPerColumn-1)));
 }
 void selectPage(int n){
  if(proc.sidEntryLocked()){report("SID locked. Grid unavailable");return;}
  if(n<1||n>8||n==page)return; // no wrap or speech at section edges
  page=n;proc.sidPlayerUi.page=page;search.reset();populate();grid.grabKeyboardFocus();announceToActiveScreenReader(grid,juce::String(names[page-1])+". "+labelFor(selected));
 }
 double stepAmount()const{const auto& d=sidPlayerParameters[index()];return index()==sidTriggerIndex?.5:(sidPlayerChoices(d)?1.:double(d.step)*steps[size_t(stepIndex)]);}
 void setValue(double n,bool speak=true){
  if(proc.sidEntryLocked()){report("SID locked");return;}auto i=index();const auto& d=sidPlayerParameters[i];
  n=std::clamp(std::round(n/d.step)*d.step,double(d.min),double(d.max));
  const double raw=i==sidTriggerIndex?sidTransportGridValue(n):n;
  if(i==sidTriggerIndex&&raw>0&&proc.songTransportBlocksSid()){report("SID Transport Off. Song Tracker active");return;}
  if(std::abs(raw-proc.sidValue(i))<d.step*.1){if(speak)announceToActiveScreenReader(grid,labelFor(selected));return;}
  proc.setSidValue(i,float(raw));if(i==sidTriggerIndex){if(raw==0)proc.stopNativeSid();else proc.setNativeSidPlaying(raw>.75);}edit.setText(numericText(i,gridValue(i)),false);refreshLabels();if(speak)announceToActiveScreenReader(grid,labelFor(selected));
 }
 void adjust(int dir,int scale=1){setValue(gridValue(index())+dir*(index()==sidTriggerIndex?1:scale)*stepAmount());}
 void changeStep(int dir){const auto& d=sidPlayerParameters[index()];const int n=std::clamp(stepIndex+dir,0,d.step<1.f?int(steps.size())-1:4);if(n==stepIndex)return;stepIndex=n;announceToActiveScreenReader(grid,"Step "+numericText(index(),stepAmount()));}
 bool commitEdit(bool speak){
  const auto text=edit.getText().trim().replaceCharacter(',','.');const auto digits=(text.startsWith("-")||text.startsWith("+"))?text.substring(1):text;
  const bool decimal=sidPlayerParameters[index()].step<1.f;
  if(digits.isEmpty()||!digits.containsOnly(decimal?"0123456789.":"0123456789")||digits.removeCharacters(".").isEmpty()||digits.length()-digits.removeCharacters(".").length()>1){announceToActiveScreenReader(edit,decimal?"Enter a number, for example -0.25":"Enter an integer");return false;}
  setValue(text.getDoubleValue(),speak);edit.setText(numericText(index(),gridValue(index())),false);return true;
 }
 void enterEdit(){edit.setText(numericText(index(),gridValue(index())),false);edit.grabKeyboardFocus();edit.selectAll();}
 std::vector<juce::Component*> focusOrder(){std::vector<juce::Component*> items;if(!proc.sidEntryLocked())items={&grid,&value,&edit};items.push_back(&openButton);if(songs.isEnabled())items.push_back(&songs);items.insert(items.end(),{&playlist,&info});if(!proc.sidEntryLocked())items.push_back(&lengthMode);items.insert(items.end(),{&playButton,&lengthButton,&loadPlaylistButton,&savePlaylistButton,&exportButton});return items;}
 void moveFocus(juce::Component* source,int delta){auto items=focusOrder();auto it=std::find(items.begin(),items.end(),source);const int n=int(items.size());const int pos=it==items.end()?0:(int(it-items.begin())+delta+n)%n;items[size_t(pos)]->grabKeyboardFocus();}
 void playStop(){if(proc.songTransportBlocksSid()){report("SID Transport Off. Song Tracker active");return;}if(!proc.sidActive.load()){report("Open a SID first");return;}if(proc.sidTransportPlaying()){proc.setSidValue(sidTriggerIndex,0);proc.stopNativeSid();report("Stopped");}else{proc.setSidValue(sidTriggerIndex,1);proc.setNativeSidPlaying(true);report("Play");}}
 void playPause(){
  if(proc.songTransportBlocksSid()){report("SID Transport Off. Song Tracker active");return;}
  if(!proc.sidActive.load()){report("Open a SID first");return;}
  // Includes pending manual commands; resuming Pause preserves the current SID position.
  const bool wasPlaying=proc.sidTransportPlaying();
  if(wasPlaying){proc.setSidValue(sidTriggerIndex,.5f);proc.setNativeSidPlaying(false);}
  else{proc.setSidValue(sidTriggerIndex,1);proc.setNativeSidPlaying(true);}
  if(index()==sidTriggerIndex)edit.setText(numericText(index(),gridValue(index())),false);
  refreshLabels();report(wasPlaying?"Paused":"Play");
 }
 void changeSpeed(int direction){const auto current=proc.sidValue(sidTempoIndex);const auto next=std::clamp(current+direction*1.f,-75.f,100.f);if(next==current)return;proc.setSidValue(sidTempoIndex,next);refreshLabels();report("SID Tempo "+formatted(sidTempoIndex,next));}
 void changeVarispeed(int direction){const auto current=proc.sidValue(sidSpeedIndex);const auto next=std::clamp(current+direction*1.f,-75.f,100.f);if(next==current)return;proc.setSidValue(sidSpeedIndex,next);refreshLabels();report("SID Varispeed "+formatted(sidSpeedIndex,next));}
 void changeSeekSetting(size_t i,int direction){const auto& d=sidPlayerParameters[i];const auto current=proc.sidValue(i);const auto next=std::clamp(current+direction*d.step,d.min,d.max);if(next==current)return;proc.setSidValue(i,next);refreshLabels();report(juce::String(d.name)+" "+formatted(i,next));}
 void startExport(SidExportMode mode,const juce::String& name){
  if(exportJob)return;
  const int ms=proc.sidDurationMs.load();if(ms<=0){report("Set a finite song length in Manual mode before exporting");return;}
  const auto path=proc.state.state.getProperty("nativeSidPath").toString();if(!proc.sidActive.load()||!juce::File::isAbsolutePath(path)){report("Open a SID first");return;}
  juce::File source(path);juce::MemoryBlock data;if(source.getSize()<4||source.getSize()>1024*1024||!source.loadFileAsData(data)){report("Cannot read SID file");return;}
  const auto* bytes=static_cast<const std::uint8_t*>(data.getData());SidMixSnapshot snapshot{};for(size_t i=0;i<snapshot.size();++i)snapshot[i]=proc.sidValue(i);
  const auto rate=proc.getSampleRate()>0?proc.getSampleRate():44100.;
  exportJob=std::make_unique<SidWavExportJob>(std::vector<std::uint8_t>(bytes,bytes+data.getSize()),source,rate,proc.sidCurrentBpm.load(),proc.sidSong.load(),ms,snapshot,mode,name);
  if(!exportJob->startThread()){exportJob.reset();report("Cannot start WAV export");return;}
  exportButton.setButtonText("Cancel WAV Export");exportButton.setTitle("Cancel WAV Export");exportButton.setName("Cancel WAV Export");report("WAV export started");
 }
 void askExportName(SidExportMode mode){
  if(exportJob||exportNameDialog)return;
  exportNameDialog=true;returningFromDialog=true;lastFocus=&exportButton;dialogResult.clear();
  auto* dialog=new juce::AlertWindow("Export WAV","Enter render name",juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("name","Render","Render name");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));
  dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,mode](int result){
   if(!safe)return;
   safe->exportNameDialog=false;
   if(result==1){
    const auto name=trackerLibraryFileStem(dialog->getTextEditorContents("name"));
    if(name.isEmpty())safe->dialogResult="Enter a valid render name";
    else safe->startExport(mode,name);
   }
   safe->restoreFocus();
  }),true);
  if(auto* editName=dialog->getTextEditor("name")){editName->grabKeyboardFocus();editName->selectAll();}
 }
 void exportMenu(){
  if(exportJob){exportJob->signalThreadShouldExit();report("Cancelling WAV export");return;}
  if(exportNameDialog)return;
  if(!proc.sidActive.load()){report("Open a SID first");return;}
  if(proc.sidDurationMs.load()<=0){report("Set a finite song length in Manual mode before exporting");return;}
  juce::PopupMenu menu;menu.addItem(1,"Stereo and Multitrack WAV");menu.addItem(2,"Stereo WAV only");menu.addItem(3,"Multitrack WAV only (six stereo stems)");
  juce::Component::SafePointer<SidPlayerPanel> safe(this);
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&exportButton),[safe](int result){if(safe&&result>0)safe->askExportName(result==1?SidExportMode::both:result==2?SidExportMode::stereo:SidExportMode::multitrack);else if(safe)safe->exportButton.grabKeyboardFocus();});
 }
 void pollExport(){if(exportJob&&!exportJob->isThreadRunning()){const auto error=exportJob->error;const auto folder=exportJob->folder;exportJob.reset();exportButton.setButtonText("Export WAV");exportButton.setTitle("Export WAV");exportButton.setName("Export WAV");updateShortcutHints();report(error.isEmpty()?"WAV export complete. "+folder.getFullPathName():error);}}
 void changeSong(int dir){if(!songs.isEnabled())return;const int old=songs.getSelectedId(),n=std::clamp(old+dir,1,int(proc.sidSongs.load()));if(n!=old)songs.setSelectedId(n,juce::sendNotificationSync);}
 void changeFile(int dir){const int old=proc.currentSidEntry(), n=playlistNames.size();if(n<=0)return;const int next=std::clamp(old+dir,0,n-1);if(next!=old)playlist.selectRow(next);}
 void toggleArea(juce::Component* source){
  if(proc.sidEntryLocked()){playlist.grabKeyboardFocus();report("SID locked. Grid unavailable");return;}
  if(source==&edit&&!commitEdit(false))return;
  rememberFocus(source);const bool toPlayer=gridArea(source);
  auto* target=toPlayer?playerFocus.getComponent():gridFocus.getComponent();
  if(!target||!target->isShowing()||!target->isEnabled())target=toPlayer?static_cast<juce::Component*>(&openButton):static_cast<juce::Component*>(&grid);
  target->grabKeyboardFocus();rememberFocus(target);
  const auto label=gridArea(target)?labelFor(selected):target==&playlist?playlist.getTitle():target==&songs?songs.getText():target==&lengthMode?lengthMode.getText():target->getName();
  announceToActiveScreenReader(*target,juce::String(toPlayer?"Player. ":"Grid. ")+label);
 }
 void toggleAutomation(juce::Component& source){
  if(proc.sidEntryLocked()){report("SID locked");return;}
  auto* p=parameter();if(!p)return;
  if(proc.toggleReaperEnvelopeActive(p)){autoState=proc.getReaperEnvelopeActive(p);refreshLabels();announceToActiveScreenReader(source,labelFor(selected));}
  else {announceToActiveScreenReader(source,"Automation unavailable");p->beginChangeGesture();p->setValueNotifyingHost(p->getValue());p->endChangeGesture();}
 }
public:
 std::function<void()> onClose;
 std::function<void(int)> onOpenSampler;
 std::function<void()> onCaptureCompleted;
 const shortcuts::Settings* shortcutSettings=nullptr;
 void updateShortcutHints(){
  if(!shortcutSettings)return;
  auto hint=[&](juce::Component& c,const char* id){c.setDescription(shortcutSettings->hint(id));};
  hint(openButton,"sidCtlOpen");hint(songs,"sidCtlSubsong");hint(playlist,"sidCtlList");hint(lengthMode,"sidCtlLengthMode");hint(playButton,"sidCtlPlay");hint(lengthButton,"sidCtlLengths");hint(loadPlaylistButton,"sidCtlPlaylistOpen");hint(savePlaylistButton,"sidCtlPlaylistSave");hint(grid,"sidCtlToggle");
  auto buttonHint=[&](Button& b,const char* label,const char* id){const auto k=shortcutSettings->hint(id);b.setButtonText(juce::String(label)+(k.isEmpty()?juce::String():"  "+k));b.setName(label);b.setTitle(label);b.setDescription(k);};
  buttonHint(openButton,"Open SID","sidCtlOpen");buttonHint(playButton,"Play / Stop","sidCtlPlay");buttonHint(lengthButton,"Open Songlengths","sidCtlLengths");buttonHint(loadPlaylistButton,"Open Playlist","sidCtlPlaylistOpen");buttonHint(savePlaylistButton,"Save Playlist As","sidCtlPlaylistSave");buttonHint(exportButton,"Export WAV","sidCtlExport");info.setTitle("SID Information "+shortcutSettings->hint("sidCtlInfo"));
  hints.setText("Sections: "+shortcutSettings->hint("sidCtlPagePrevious")+" / "+shortcutSettings->hint("sidCtlPageNext")+" | "+shortcutSettings->hint("sidCtlToggle")+": Grid / Player | "+shortcutSettings->hint("sidCtlOpen")+": Open SID | "+shortcutSettings->hint("sidCtlPlay")+": Play/Stop | "+shortcutSettings->hint("sidCtlPause")+": Play/Pause",juce::dontSendNotification);
 }
 bool handleKey(const juce::KeyPress& k,juce::Component* source){
  using K=juce::KeyPress;const auto chord=shortcuts::fromKey(k);const int code=chord.code,m=chord.mods;
  const bool ctrl=(m&shortcuts::ctrl)!=0,alt=(m&shortcuts::alt)!=0,shift=(m&shortcuts::shift)!=0;
  if(!source||source==this)source=juce::Component::getCurrentlyFocusedComponent();
  if(auto* focused=canonicalFocus(source))source=focused;
  if(source&&source!=&playlist&&playlist.isParentOf(source))source=&playlist;
  if(mappingOpen){
   pollMapping();
   if(code==K::escapeKey&&m==0){finishMapping(false);return true;}
   if(code==K::returnKey&&m==0){finishMapping(true);return true;}
   if(code==K::deleteKey&&m==0){finishMapping(true,false);return true;}
   const int row=playlist.getSelectedRow();if(row>=0&&row<3){
    if(m==0&&(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey)){const int next=code==K::homeKey?0:code==K::endKey?2:std::clamp(row+(code==K::upKey?-1:1),0,2);if(next!=row)playlist.selectRow(next);return true;}
    if(alt&&!ctrl&&(code==K::upKey||code==K::downKey||code==K::pageUpKey||code==K::pageDownKey||code==K::homeKey||code==K::endKey)){auto& v=mappingDraft[size_t(row)];int next=code==K::homeKey?127:code==K::endKey?0:std::clamp(v+((code==K::upKey||code==K::pageUpKey)?1:-1)*((code==K::pageUpKey||code==K::pageDownKey||shift)?12:1),0,127);if(next!=v){if(row==0&&mappingDraft[1]==v&&mappingDraft[2]==v)mappingDraft[1]=mappingDraft[2]=next;v=next;updateCurrentRowAccessibility();playlist.repaint();announceToActiveScreenReader(playlist,getNameForRow(row));}return true;}
   }
   return true;
  }
  if(source&&source!=&durationEdit&&durationEdit.isParentOf(source))source=&durationEdit;
  if(source==&durationEdit){if(code==K::escapeKey){finishDurationEdit(false);return true;}if(code==K::returnKey){finishDurationEdit(true);return true;}if(code==K::tabKey||code==K::upKey||code==K::downKey)return true;return false;}
  if(source&&source!=&edit&&edit.isParentOf(source))source=&edit;
  if(source&&source!=&value&&value.isParentOf(source))source=&value;
  if(source==&info){
   if(ctrl&&!alt&&!shift&&code=='C'){juce::SystemClipboard::copyTextToClipboard(info.getText());announceToActiveScreenReader(info,"SID information copied");return true;}
   if(ctrl&&!alt&&!shift&&code=='A'){info.selectAll();return true;}
   if(!alt&&!ctrl){if(code==K::leftKey){info.moveCaretLeft(false,shift);return true;}if(code==K::rightKey){info.moveCaretRight(false,shift);return true;}if(code==K::upKey){info.moveCaretUp(shift);return true;}if(code==K::downKey){info.moveCaretDown(shift);return true;}if(code==K::homeKey){info.moveCaretToStartOfLine(shift);return true;}if(code==K::endKey){info.moveCaretToEndOfLine(shift);return true;}if(code==K::pageUpKey){info.pageUp(shift);return true;}if(code==K::pageDownKey){info.pageDown(shift);return true;}}
   if(ctrl&&!alt&&code==K::homeKey){info.moveCaretToTop(shift);return true;}
   if(ctrl&&!alt&&code==K::endKey){info.moveCaretToEnd(shift);return true;}
  }
  const bool param=source==&grid||source==&value||source==&edit;
  const int assigned=shortcutSettings?shortcutSettings->assigned(chord,true):-1;
  const auto matches=[&](const char* id){return assigned>=0&&assigned==shortcuts::indexOf(id);};
  // Alt+Page is a large parameter adjustment in Grid/Value, and a seek-step
  // adjustment only in the Player area. Resolve the focus before dispatching
  // the Player shortcut (the default chords intentionally overlap).
  if(param&&(code==K::pageUpKey||code==K::pageDownKey)&&(ctrl||alt)){
   if(m==shortcuts::alt&&source!=&edit)adjust(code==K::pageUpKey?1:-1,40);
   return true;
  }
  if(param&&(matches("sidCtlSlower")||matches("sidCtlFaster")||
             matches("sidCtlScanDown")||matches("sidCtlScanUp")||
             matches("sidCtlSeekStepDown")||matches("sidCtlSeekStepUp")))return true;
  if(code==K::escapeKey&&m==0){rememberFocus(source);if(source==&edit)edit.setText(numericText(index(),gridValue(index())),false);proc.setSidValue(sidTriggerIndex,0);if(onClose)onClose();return true;}
  // Use General's actual assignments, not hardcoded Alt+D / Alt+S. A local
  // SID command wins if an existing custom map uses the same combination.
  if(assigned<0&&shortcutSettings&&onOpenSampler){
   const int target=shortcutSettings->samplerPageForPlayer(chord);
   if(target>=0){if(source==&edit&&!commitEdit(false))return true;rememberFocus(source);onOpenSampler(target);return true;}
  }
  if(assigned>=0){
   int directPage=0;
   if(matches("sidCtlPage1"))directPage=1;
   if(matches("sidCtlPage2"))directPage=2;
   if(matches("sidCtlPage3"))directPage=3;
   if(matches("sidCtlPage4"))directPage=4;
   if(matches("sidCtlPage5"))directPage=5;
   if(matches("sidCtlPage6"))directPage=6;
   if(matches("sidCtlPage7"))directPage=7;
   if(matches("sidCtlPage8"))directPage=8;
   const bool adjacent=matches("sidCtlPagePrevious")||matches("sidCtlPageNext");
   if(directPage||adjacent){
    if(proc.sidEntryLocked()){report("SID locked. Grid unavailable");return true;}
    if(adjacent)directPage=page+(matches("sidCtlPagePrevious")?-1:1);
    if(directPage<1||directPage>8)return true;
    if(source==&edit&&!commitEdit(false))return true;
    if(directPage!=page)selectPage(directPage);else if(!adjacent&&source!=&grid)grid.grabKeyboardFocus();
    return true;
   }

   if(matches("sidCtlLock")){if(source==&edit&&!commitEdit(false))return true;const auto msg=proc.toggleSidEntryLock();syncPlaylist();syncSongs();report(msg);return true;}
   if(matches("sidCtlAutosave")){report(proc.toggleSidPlaylistAutosave());return true;}
   if(matches("sidCtlMap")){if(source==&playlist)beginMapping();else report("Select a SID in the list first");return true;}
   if(proc.sidEntryLocked()&&(matches("sidCtlCaptureStart")||matches("sidCtlCaptureEnd")||matches("sidCtlPrevSong")||matches("sidCtlNextSong")||matches("sidCtlSlower")||matches("sidCtlFaster")||matches("sidCtlVarispeedDown")||matches("sidCtlVarispeedUp")||matches("sidCtlLengthMode")||matches("sidCtlAuto")||matches("sidCtlAutoAlias")||matches("sidCtlReset"))){report("SID locked");return true;}
   if(matches("sidCtlAuto")||matches("sidCtlAutoAlias")){if(param)toggleAutomation(*source);return true;}
   if(matches("sidCtlToggle")){toggleArea(source);return true;}
   if(matches("sidCtlReset")){
    // Preserve native Backspace while typing; reset the selected Grid/Value parameter.
    if(source==&edit&&code==K::backspaceKey&&m==0)return false;
    if(param){setValue(sidPlayerParameters[index()].initial);return true;}return false;
   }
   if(source==&edit&&!commitEdit(false))return true;
   if(matches("sidCtlCaptureStart"))report(proc.markFragment(false));
   else if(matches("sidCtlCaptureEnd")){report(proc.markFragment(true));if(source==&edit&&proc.captureReady())grid.grabKeyboardFocus();}
   else if(matches("sidCtlCaptureLoop"))report(proc.toggleFragmentLoop());
   else if(matches("sidCtlCapturePrev")||matches("sidCtlCaptureNext")){const auto message=proc.navigateCaptureRegion(matches("sidCtlCapturePrev")?-1:1);if(message.isNotEmpty())report(message);}
   else if(matches("sidCtlCaptureNearestPrev")||matches("sidCtlCaptureNearestNext")){const auto message=proc.navigateCaptureRegion(matches("sidCtlCaptureNearestPrev")?-1:1,true);if(message.isNotEmpty())report(message);}
   else if(matches("sidCtlOpen"))choose();
   else if(matches("sidCtlSubsong")){if(songs.isEnabled())songs.grabKeyboardFocus();}
   else if(matches("sidCtlList"))playlist.grabKeyboardFocus();
   else if(matches("sidCtlInfo")){refreshInfo();info.grabKeyboardFocus();}
   else if(matches("sidCtlExport"))exportMenu();
   else if(matches("sidCtlLengthMode"))lengthMode.grabKeyboardFocus();
   else if(matches("sidCtlPlay"))playStop();
   else if(matches("sidCtlPause"))playPause();
   else if(matches("sidCtlLengths"))choose(Dialog::lengths);
   else if(matches("sidCtlPlaylistOpen"))choose(Dialog::playlistOpen);
   else if(matches("sidCtlPlaylistSave"))choose(Dialog::playlistSave);
   else if(matches("sidCtlPrevFile")||matches("sidCtlNextFile"))changeFile(matches("sidCtlPrevFile")?-1:1);
   else if(matches("sidCtlPrevSong")||matches("sidCtlNextSong"))changeSong(matches("sidCtlPrevSong")?-1:1);
   else if(matches("sidCtlSlower")||matches("sidCtlFaster"))changeSpeed(matches("sidCtlFaster")?1:-1);
   else if(matches("sidCtlVarispeedDown")||matches("sidCtlVarispeedUp"))changeVarispeed(matches("sidCtlVarispeedUp")?1:-1);
   else if(matches("sidCtlScanDown")||matches("sidCtlScanUp"))changeSeekSetting(sidSeekSpeedIndex,matches("sidCtlScanUp")?1:-1);
   else if(matches("sidCtlSeekStepDown")||matches("sidCtlSeekStepUp"))changeSeekSetting(sidSeekSecondsIndex,matches("sidCtlSeekStepUp")?1:-1);
   else if(matches("sidCtlBack")||matches("sidCtlForward")){const auto ms=proc.seekNativeSid((matches("sidCtlBack")?-1:1)*sidSeekStepMs(int(proc.sidValue(sidSeekSecondsIndex))));if(ms>=0)report("Position "+(ms==0?juce::String("0.00"):juce::String(sidLengthLabel(ms))));}
   return true;
  }
  if(shortcutSettings&&shortcutSettings->original(chord,true)>=0)return true;
  if(!proc.sidEntryLocked()&&code==K::returnKey&&m==0&&source!=&edit&&proc.captureReady()){rememberFocus(source);report(proc.captureFragment());return true;}
  if(source==&lengthMode&&m==0&&(code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey)){int old=lengthMode.getSelectedId();int next=std::clamp(old+(code==K::upKey||code==K::leftKey?-1:1),1,3);if(next!=old)lengthMode.setSelectedId(next,juce::sendNotificationSync);return true;}
  if(source==&lengthMode&&m==0&&code==K::returnKey){lengthMode.showPopup();return true;}
  if(proc.sidEntryLocked()&&((!shortcutSettings&&((code>=K::F1Key&&code<=K::F8Key)||(alt&&shift&&(code==K::leftKey||code==K::rightKey))))||(code=='E'&&alt))){report("SID locked. Grid unavailable");return true;}
  if(!shortcutSettings&&code>=K::F1Key&&code<=K::F8Key&&m==0){const int n=code-K::F1Key+1;if(n==page){if(source!=&grid&&(source!=&edit||commitEdit(false)))grid.grabKeyboardFocus();return true;}if(source!=&edit||commitEdit(false))selectPage(n);return true;}
  if(code==K::tabKey&&ctrl&&!alt)return true;
  if(!shortcutSettings&&alt&&shift&&!ctrl&&(code==K::leftKey||code==K::rightKey)){const int n=page+(code==K::leftKey?-1:1);if(n>=1&&n<=8&&(source!=&edit||commitEdit(false)))selectPage(n);return true;}
  if(code==K::tabKey&&(m==0||m==shortcuts::shift)){if(source!=&edit||commitEdit(false))moveFocus(source,shift?-1:1);return true;}
  if(code=='E'&&m==shortcuts::alt){if(source!=&edit)enterEdit();return true;}
  if(source==&edit){if(code==K::returnKey){if(commitEdit(true))grid.grabKeyboardFocus();return true;}if(code==K::upKey||code==K::downKey)return true;return false;}
  if(m==0&&code==K::returnKey){if(auto* button=dynamic_cast<Button*>(source)){button->triggerClick();return true;}}
  if(source==&playlist){
   const int old=playlist.getSelectedRow(),n=playlistNames.size();
   if(m==0&&code==K::deleteKey){if(old>=0){auto error=proc.removeSidEntry(old);syncPlaylist();syncSongs();if(error.isNotEmpty())report(error);else if(proc.sidPlaylistSaveFailed.load())report("SID removed from list");else if(playlistNames.isEmpty())report("Playlist empty");else if(playlist.getSelectedRow()>=0)announceToActiveScreenReader(playlist,playlistNames[playlist.getSelectedRow()]);}return true;}
   if(m==0&&(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey)){if(n>0){int next=code==K::homeKey?0:code==K::endKey?n-1:std::clamp(old+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-8:8),0,n-1);if(next!=old)playlist.selectRow(next);}return true;}
   if(m==0&&code==K::returnKey){if(proc.sidLengthMode()==SidLengthMode::manual)beginDurationEdit(&playlist);return true;}
  }
  if(source==&songs){if(code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey){if(m==0)changeSong(code==K::upKey||code==K::leftKey?-1:1);return true;}if(code==K::returnKey&&m==0){if(proc.sidLengthMode()==SidLengthMode::manual)beginDurationEdit(&songs);return true;}}
  if(param){
   if(alt&&!ctrl){if(code==K::upKey||code==K::downKey){adjust(code==K::upKey?1:-1,shift?10:1);return true;}if(!shift){if(code==K::leftKey||code==K::rightKey){changeStep(code==K::rightKey?1:-1);return true;}if(code==K::homeKey||code==K::endKey){setValue(int(code==K::homeKey?sidPlayerParameters[index()].max:sidPlayerParameters[index()].min));return true;}}}
   if(ctrl&&!alt&&!shift&&(code==K::homeKey||code==K::endKey)){select(code==K::homeKey?0:int(entries().size())-1);return true;}
   if(m==0){
    if(code==K::backspaceKey){if(!shortcutSettings)setValue(sidPlayerParameters[index()].initial);return true;}
    if(code==K::returnKey){if(source==&grid)value.grabKeyboardFocus();else grid.grabKeyboardFocus();return true;}
    if(source==&value){if(code==K::upKey||code==K::downKey){adjust(code==K::upKey?1:-1);return true;}if(code==K::leftKey||code==K::rightKey){changeStep(code==K::rightKey?1:-1);return true;}if(code==K::pageUpKey||code==K::pageDownKey){adjust(code==K::pageUpKey?1:-1,40);return true;}if(code==K::homeKey||code==K::endKey){setValue(int(code==K::homeKey?sidPlayerParameters[index()].max:sidPlayerParameters[index()].min));return true;}}
    else{if(code==K::upKey){moveGrid(-1,0);return true;}if(code==K::downKey){moveGrid(1,0);return true;}if(code==K::leftKey){moveGrid(0,-1);return true;}if(code==K::rightKey){moveGrid(0,1);return true;}const int start=selected/rowsPerColumn*rowsPerColumn,end=std::min(start+rowsPerColumn-1,int(entries().size())-1);if(code==K::homeKey||code==K::endKey){select(code==K::homeKey?start:end);return true;}if(code==K::pageUpKey||code==K::pageDownKey){select(std::clamp(selected+(code==K::pageUpKey?-5:5),start,end));return true;}}
   }
   if(!ctrl&&!alt&&(code>='A'&&code<='Z')){auto found=search.next(wchar_t(code),selected,int(entries().size()),shift?-1:1,juce::Time::getMillisecondCounter(),[this](int n){return std::wstring(juce::String(sidPlayerParameters[entries()[size_t(n)]].name).toWideCharPointer());});if(found>=0)select(found);return true;}else search.reset();
  }
  // Every navigation key, including modified arrows, is consumed at boundaries.
  return code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey||code==K::tabKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey;
 }
 explicit SidPlayerPanel(BiscotProcessor& p):proc(p){
  setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);setWantsKeyboardFocus(true);
  heading.setAccessible(false);hints.setAccessible(false);status.setWantsKeyboardFocus(false);addAndMakeVisible(heading);addAndMakeVisible(status);addAndMakeVisible(hints);
  hints.setText("F1-F8 / Alt+Shift+Left/Right: sections | Alt+Up/Down: value | Ctrl+O: Open | Ctrl+G: Subsong | Space: Play/Stop | Ctrl+Space: Play/Pause",juce::dontSendNotification);
  int order=1;auto add=[&](juce::Component& c,const juce::String& name){addAndMakeVisible(c);c.setName(name);c.setExplicitFocusOrder(order++);c.setWantsKeyboardFocus(true);};
  add(grid,"Grid");grid.setTitle({});grid.setDescription({});grid.setEditableText(false);grid.setJustificationType(juce::Justification::centredLeft);grid.onChange=[this]{selectedFromGrid();};
  add(value,"Value");value.setSliderStyle(juce::Slider::LinearHorizontal);value.setTextBoxStyle(juce::Slider::TextBoxRight,true,130,25);value.onValueChange=[this]{if(!updating)setValue(value.getValue(),false);};
  add(edit,"Edit");edit.setMultiLine(false);edit.setInputRestrictions(8,"0123456789-+");
  add(openButton,"Open SID");add(songs,"Subsong");add(playlist,"SID List");playlist.setModel(this);playlist.setRowHeight(26);playlist.setMultipleSelectionEnabled(false);
  add(info,"SID Information");info.setMultiLine(true,true);info.setReturnKeyStartsNewLine(false);info.setReadOnly(true);info.setScrollbarsShown(true);info.setCaretVisible(true);info.setPopupMenuEnabled(false);info.setTabKeyUsedAsCharacter(false);info.setTitle("SID Information");info.setBorder(juce::BorderSize<int>(8));
  add(lengthMode,"Song Length Mode");lengthMode.addItem("Database",1);lengthMode.addItem("Manual",2);lengthMode.addItem("Infinite",3);
  lengthMode.onChange=[this]{if(lengthMode.getSelectedId()<1)return;proc.setSidLengthMode(static_cast<SidLengthMode>(lengthMode.getSelectedId()-1));syncPlaylist();syncSongs();};
  addChildComponent(durationEdit);durationEdit.setName("Song length, minutes and seconds");durationEdit.setTitle("Song length, minutes and seconds");durationEdit.setMultiLine(false);durationEdit.setInputRestrictions(16,"0123456789:.");durationEdit.setWantsKeyboardFocus(true);
  add(playButton,"Play / Stop");add(lengthButton,"Open Songlengths");add(loadPlaylistButton,"Open Playlist");add(savePlaylistButton,"Save Playlist As");add(exportButton,"Export WAV");exportButton.onClick=[this]{exportMenu();};
  openButton.onClick=[this]{choose();};
  songs.onChange=[this]{if(proc.sidEntryLocked()||!proc.sidActive.load()||songs.getSelectedId()<1)return;const auto error=proc.selectNativeSidSong(unsigned(songs.getSelectedId()));if(error.isNotEmpty()){syncSongs();report(error);}else {syncPlaylist();syncSongs();report("Subsong "+juce::String(proc.sidSong.load())+". "+durationText());}};
  playButton.onClick=[this]{playStop();};
  lengthButton.onClick=[this]{choose(Dialog::lengths);};loadPlaylistButton.onClick=[this]{choose(Dialog::playlistOpen);};savePlaylistButton.onClick=[this]{choose(Dialog::playlistSave);};
  for(size_t i=0;i<sidPlayerParameters.size();++i)groups[size_t(sidPlayerParameters[i].page-1)].push_back(i);
  // Put the musical Tempo immediately after Seek in the UI; host IDs stay append-only.
  std::rotate(groups[0].begin()+4,groups[0].begin()+7,groups[0].begin()+8);
  page=std::clamp(proc.sidPlayerUi.page,1,8);lastSelected=proc.sidPlayerUi.selected;
  populate();syncPlaylist();syncSongs();
  lastFocus=focusSlot(proc.sidPlayerUi.focus);gridFocus=focusSlot(proc.sidPlayerUi.gridFocus);playerFocus=focusSlot(proc.sidPlayerUi.playerFocus);
 }
 ~SidPlayerPanel() override {proc.sidMappingListen.store(false);playlist.setModel(nullptr);}
 bool keyPressed(const juce::KeyPress& k)override{return handleKey(k,juce::Component::getCurrentlyFocusedComponent());}
 void restoreAfterHostFocus(){restoreFocus();}
 void activate(){
  auto* target=lastFocus.getComponent();if(!target)target=&openButton;
  returningFromDialog=false;if(!gridFocus)gridFocus=&grid;if(!playerFocus)playerFocus=&openButton;durationEdit.setVisible(false);durationReturn=nullptr;resized();proc.enterSidMode();proc.refreshSidLengths();setVisible(true);syncPlaylist();syncSongs();populate();
  status.setText(proc.sidActive.load()?file.getFileName()+". Subsong "+juce::String(proc.sidSong.load())+". "+durationText():"Open a SID file",juce::dontSendNotification);
  if(!target->isShowing()||!target->isEnabled())target=proc.sidEntryLocked()?static_cast<juce::Component*>(&playlist):static_cast<juce::Component*>(&openButton);
  rememberFocus(target);target->grabKeyboardFocus();rememberFocus(target);restoreFocus();
 }
 void refresh(){if(!isShowing())return;pollMapping();pollExport();bool captured=false;if(const auto message=proc.takeCaptureMessage(&captured);message.isNotEmpty()){report(message);if(captured&&onCaptureCompleted){onCaptureCompleted();return;}}if(playlistRevision!=proc.sidPlaylistRevision.load()){syncPlaylist();syncSongs();}autoState=proc.getReaperEnvelopeActive(parameter());refreshLabels();}
 void resized()override{
  auto a=getLocalBounds().reduced(12);heading.setBounds(a.removeFromTop(30));status.setBounds(a.removeFromTop(28));
  auto transport=a.removeFromTop(34);
  std::array<juce::Component*,3> buttons{&openButton,&songs,&playButton};for(int i=0;i<3;++i)buttons[size_t(i)]->setBounds(transport.removeFromLeft(transport.getWidth()/(3-i)).reduced(2));
  auto tools=a.removeFromTop(34);std::array<juce::Component*,4> extra{&lengthButton,&loadPlaylistButton,&savePlaylistButton,&exportButton};for(int i=0;i<4;++i)extra[size_t(i)]->setBounds(tools.removeFromLeft(tools.getWidth()/(4-i)).reduced(2));
  auto side=a.removeFromRight(a.getWidth()/3);lengthMode.setBounds(side.removeFromTop(30).reduced(4));
  if(durationEdit.isVisible())durationEdit.setBounds(side.removeFromTop(32).reduced(4));info.setBounds(side.removeFromBottom(std::max(80,side.getHeight()/3)).reduced(4));playlist.setBounds(side.reduced(4));
  hints.setBounds(a.removeFromBottom(30));auto controls=a.removeFromBottom(48);edit.setBounds(controls.removeFromRight(160));controls.removeFromRight(10);value.setBounds(controls);a.removeFromBottom(14);grid.setBounds(a.removeFromTop(32));a.removeFromTop(10);drawingArea=a;
 }
 void paint(juce::Graphics& g)override{
  if(proc.sidEntryLocked())return;
  const int columns=(int(entries().size())+rowsPerColumn-1)/rowsPerColumn;if(columns<=0||drawingArea.isEmpty())return;const int gap=8,w=(drawingArea.getWidth()-(columns-1)*gap)/columns,h=juce::jmax(24,juce::jmin(40,drawingArea.getHeight()/rowsPerColumn-4));
  for(int i=0;i<int(entries().size());++i){auto r=juce::Rectangle<int>(drawingArea.getX()+(i/rowsPerColumn)*(w+gap),drawingArea.getY()+(i%rowsPerColumn)*(h+4),w,h);g.setColour(juce::Colour(i==selected?0xff365d82:0xff222b38));g.fillRoundedRectangle(r.toFloat(),4.f);g.setColour(juce::Colour(0xffe5edf6));g.setFont(juce::Font(13.f));g.drawFittedText(labelFor(i),r.reduced(6,2),juce::Justification::centredLeft,1);}
 }
 void mouseDown(const juce::MouseEvent& e)override{if(proc.sidEntryLocked())return;const int columns=(int(entries().size())+rowsPerColumn-1)/rowsPerColumn;if(columns<=0||!drawingArea.contains(e.getPosition()))return;const int gap=8,w=(drawingArea.getWidth()-(columns-1)*gap)/columns,h=juce::jmax(24,juce::jmin(40,drawingArea.getHeight()/rowsPerColumn-4));const int col=(e.x-drawingArea.getX())/(w+gap),row=(e.y-drawingArea.getY())/(h+4),n=col*rowsPerColumn+row;if(row<rowsPerColumn&&n<int(entries().size())){select(n);grid.grabKeyboardFocus();}}
};
}
#endif
