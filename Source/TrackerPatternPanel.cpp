#include "TrackerC64TempoDialog.h"
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerPatternPanel.h"
#include "EditorKeyboardBoundary.h"
#include "TrackerC64SongOrderDialog.h"
#include "TrackerResetConfirmation.h"
#include "ScreenReaderAnnouncer.h"
#include <algorithm>
#include <cmath>
#include "TrackerNumericEditorKeys.h"
#include <utility>
#include <string>
#include "TrackerShortcutKey.h"
#include "TrackerCellPresentation.h"
#include "TrackerCellNavigation.h"
#include "TrackerPatternInsert.h"
#include "TrackerStepRecording.h"
#include "TrackerHeaderNavigation.h"
#include "TrackerPatternText.h"
#include "TrackerLibraryFileNames.h"

namespace biscot {
namespace {
const juce::Colour fg(0xffe5edf6),bg(0xff171b26);
const char* const sectionNames[]{"OP","Filter","LFO"};
juce::String noteName(int n){
 static const char* names[]{"C","C sharp","D","D sharp","E","F","F sharp","G","G sharp","A","A sharp","B"};
 n=juce::jlimit(0,127,n);return juce::String(n)+" "+names[n%12]+" "+juce::String(n/12-1);
}
}
TrackerPatternPanel::TrackerPatternPanel(BiscotProcessor& p):navigator(*this),numeric(*this),processor(p),monitor(p){
 menus.names={"File","Edit","Table","Playback","Project","View","Help"};
 menus.entries=[this](int group){
  CommandMenus::Items out;const auto& keys=shortcutSettings?*shortcutSettings:defaultShortcuts;
  if(group==0&&processor.trackerNativeMode)return nativeTrackerFileItems(keys,true,
#if defined(BISCOT_PORTABLE_PLAYER)
   true
#else
   false
#endif
  );
  for(size_t i=0;i<shortcuts::definitions.size();++i){const auto& d=shortcuts::definitions[i];if(d.original==shortcuts::disabledChord||!shortcuts::scopesOverlap(shortcuts::commandScope(i),shortcuts::patternScope))continue;
   if(trackerMenuCategory(d.id,juce::String(d.name))==group)out.push_back(CommandMenus::command(int(i),keys));}
  if(group==0){out.push_back({10001,"Edit Shortcuts",{}});out.push_back({10005,"Save Shortcuts",{}});out.push_back({10006,"Load Shortcuts",{}});if(onMenuExport)out.push_back({10002,"Export SID / PRG",{}});}
  if(group==4&&processor.trackerNativeMode){out.push_back({10003,"New C64 Project","Ctrl+Alt+Shift+I"});out.push_back({10020,"Project Properties","Ctrl+Alt+Shift+P"});out.push_back({10021,"Project BPM",{}});out.push_back({10022,"Pattern timing",{}});}
#if defined(BISCOT_PORTABLE_PLAYER)
  if(group==4&&onMidiDevice)out.push_back({10004,"MIDI note input",{}});
#endif
  return out;
 };
 menus.dismissed=[this]{
  if(!isShowing())return;restoreNativeFocus();
  if(!hasKeyboardFocus(true))juce::Timer::callAfterDelay(100,[safe=juce::Component::SafePointer<TrackerPatternPanel>(this)]{if(safe&&safe->isShowing()&&!safe->hasKeyboardFocus(true))safe->restoreNativeFocus();});
 };
 menus.invoke=[this](int id){
  if(!isShowing()||juce::Component::getCurrentlyModalComponent())return;restoreNativeFocus();
  if(id==10001){if(onShortcutEdit)onShortcutEdit();return;}
  if(id==10005||id==10006){if(onShortcutFile)onShortcutFile(id==10005);return;}
  if(id==10002){if(onMenuExport)onMenuExport();return;}
  if(id==10003){if(onNewC64Project)onNewC64Project();return;}
  if(id==10004){if(onMidiDevice)onMidiDevice();return;}
  if(id==10020){if(onProjectProperties)onProjectProperties();return;}
  if(id==10021||id==10022){if(onNativeFileAction)onNativeFileAction(id);return;}
  if(id>=10013&&id<=10019){
   if(id==10015){if(onOpenFragment)onOpenFragment(-1);return;}
   if(onNativeFileAction)onNativeFileAction(id);
   return;
  }
  if(id<=0||size_t(id)>shortcuts::definitions.size())return;
  menuDispatch=true;handle(shortcuts::toKey(shortcuts::definitions[size_t(id-1)].original),false);menuDispatch=false;
 };
 addAndMakeVisible(menus);

 setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
 setWantsKeyboardFocus(true);
 header.setText("Biscot1 Tracker - F1 Patterns",juce::dontSendNotification);
 help.setText("F1 Pattern | Alt+Enter: parameters | Enter: edit value | Ctrl+Enter: Pattern | F2: Song | Space: play | Ctrl+Alt+Shift+I: New C64 project | Esc: back",juce::dontSendNotification);
 for(auto* label:{&header,&help}){label->setAccessible(false);label->setColour(juce::Label::textColourId,fg);addAndMakeVisible(*label);}
 navigator.setName("Tracker Grid");navigator.setDescription({});navigator.setWantsKeyboardFocus(true);
 navigator.setEditableText(false);navigator.setExplicitFocusOrder(1);
 navigator.onChange=[this]{if(!refreshing && navigator.getSelectedId()>0){
  if(frameEditor){const int next=navigator.getSelectedId()-1;if(framePicker)frameParam=next;else frameCell=next;announce(framePosition(false));return;}
  if(page==1){
   const int requested=navigator.getSelectedId()-1;
   // A synthetic notification for the selected item of a newly populated
   // step is not a horizontal cursor move. Keep the Lua logical column.
   if(!trackerCellSelectionWasChanged(requested,cell))return;
   cell=requested;
   if(row>=0 && row<currentPattern().length){logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;}
   announce(positionText(false,false));}
  else {const int next=navigator.getSelectedId()-1;if(next==parameterIndex)return;parameterIndex=next;announce(positionText());}
 }};
 addAndMakeVisible(monitor);monitor.setVisible(false);monitor.configuredSettings=&shortcutSettings;monitor.shortcutScope=shortcuts::patternScope;
 monitor.onSection=[this](int section){navigator.grabKeyboardFocus();setTab(section);};
 addAndMakeVisible(navigator);
 numeric.setName("Tracker numeric edit");numeric.setDescription({});numeric.setMultiLine(false);
 numeric.setWantsKeyboardFocus(true);numeric.setExplicitFocusOrder(2);
 addAndMakeVisible(numeric);numeric.setVisible(false);
 readCursor();refreshParameterList();refresh();
}
std::unique_ptr<juce::AccessibilityHandler> TrackerPatternPanel::createAccessibilityHandler(){
 return createIgnoredAccessibilityHandler(*this);
}
void TrackerPatternPanel::paint(juce::Graphics& g){g.fillAll(bg);g.setColour(fg);g.drawRect(getLocalBounds(),1);}
void TrackerPatternPanel::resized(){
 auto bounds=getLocalBounds().reduced(22);menus.setBounds(bounds.removeFromTop(26));
 header.setBounds(bounds.removeFromTop(35));
 help.setBounds(bounds.removeFromBottom(32));
 bounds.removeFromTop(10);
 if(processor.trackerNativeMode)monitor.setBounds(bounds.removeFromTop(30));
 navigator.setBounds(bounds.removeFromTop(34));
 bounds.removeFromTop(12);
 numeric.setBounds(bounds.removeFromTop(32));
}
void TrackerPatternPanel::announce(const juce::String& s){announceToActiveScreenReader(navigator,s);}
void TrackerPatternPanel::open(){
 if(processor.trackerNativeMode)processor.setNativeTrackerPlaybackMode(false);
 monitor.setVisible(processor.trackerNativeMode);resized();
 startTimerHz(40);parameterSearch.reset();clearSelection();refresh();setVisible(true);toFront(false);if(onWorkspaceTitle)onWorkspaceTitle("Tracker - SID Table "+juce::String(processor.trackerEditPatterns().activePattern));
 juce::Component::SafePointer<TrackerPatternPanel> safe(this);
 juce::MessageManager::callAsync([safe]{if(safe!=nullptr && safe->isShowing()){
  safe->navigator.grabKeyboardFocus();if(safe->navigator.hasKeyboardFocus(false))if(auto* handler=safe->navigator.getAccessibilityHandler())handler->grabFocus();safe->announce((safe->onWorkspaceTitle?juce::String{}:juce::String("Tracker. ")) + safe->positionText(true));}});
}
void TrackerPatternPanel::suspendForLibrary(){
 if(frameEditor)closeFrameEditor();
 if(processor.trackerNativeMode)processor.stopNativeTracker();
 stopTimer();setStepRecording(false);setVisible(false);
}
void TrackerPatternPanel::announceLibraryResult(const juce::String& s){announce(s);}
void TrackerPatternPanel::suspendForSong(bool preserveSongTransport){
 if(frameEditor)closeFrameEditor();
 if(processor.trackerNativeMode&&!(preserveSongTransport&&processor.nativeTrackerSongMode))processor.stopNativeTracker();
 stopTimer();setStepRecording(false);processor.requestTrackerStop();setVisible(false);
}
void TrackerPatternPanel::restoreAfterPreset(bool clearHistory){
 frameEditor=framePicker=false;numeric.setVisible(false);navigator.setName("Tracker Grid");
 const auto epoch=processor.trackerHistoryEpoch.load();clearHistory|=epoch!=lastHistoryEpoch;lastHistoryEpoch=epoch;
 setStepRecording(false);if(clearHistory){patternExportFiles.clear();undo.clear();redo.clear();}clearSelection();parameterSearch.reset();
 clipboardMode=ClipboardMode::none;hasClipboard=false;stepClipboard.clear();fullPatternClipboard.reset();frameClipboard.clear();frameParameterClipboard.reset();frameWholeClipboard=false;readCursor();refresh();
}
void TrackerPatternPanel::close(){
 if(frameEditor)closeFrameEditor();
 if(processor.trackerNativeMode)processor.stopNativeTracker();
 stopTimer();setStepRecording(false);processor.requestTrackerStop();setVisible(false);if(onClose)onClose();
}
void TrackerPatternPanel::readCursor(){
 const auto& state=processor.state.state;
 const juce::String prefix=processor.trackerNativeMode?"c64TrackerPattern":"trackerPattern";
 page=juce::jlimit(1,2,(int)state.getProperty(juce::Identifier(prefix+"Page"),1));
 tab=juce::jlimit(0,2,(int)state.getProperty(juce::Identifier(prefix+"Tab"),0));
 row=(int)state.getProperty(juce::Identifier(prefix+"Row"),0);
 cell=juce::jmax(0,(int)state.getProperty(juce::Identifier(prefix+"Cell"),0));
 logicalCell=juce::jmax(0,(int)state.getProperty(juce::Identifier(prefix+"LogicalCell"),cell));
 lastLogicalCell[(size_t)tab]=logicalCell;
 lastRealStep=juce::jlimit(0,1023,(int)state.getProperty(juce::Identifier(prefix+"LastStep"),0));
}
void TrackerPatternPanel::persistCursor(){
 auto& state=processor.state.state;
 const juce::String prefix=processor.trackerNativeMode?"c64TrackerPattern":"trackerPattern";
 state.setProperty(juce::Identifier(prefix+"Page"),page,nullptr);
 state.setProperty(juce::Identifier(prefix+"Tab"),tab,nullptr);
 state.setProperty(juce::Identifier(prefix+"Row"),row,nullptr);
 state.setProperty(juce::Identifier(prefix+"Cell"),cell,nullptr);
 state.setProperty(juce::Identifier(prefix+"LogicalCell"),logicalCell,nullptr);
 state.setProperty(juce::Identifier(prefix+"LastStep"),lastRealStep,nullptr);
}
// Keep inactive Note/Gate/Subnote or chord cells in the preset, but never
// expose them in the current step's navigation or picker.
static std::vector<int> visibleTrackerCells(const TrackerPattern& p,int row,int tab){
 return trackerVisibleIndices(p.view(row,tab),trackerStepPoly(p.view(row,0)));
}
static int rawTrackerCell(const TrackerPattern& p,int row,int tab,int cell){
 const auto indices=visibleTrackerCells(p,row,tab);
 return cell>=0&&cell<int(indices.size())?indices[size_t(cell)]:int(p.view(row,tab).size());
}
static int visibleTrackerCell(const TrackerPattern& p,int row,int tab,int raw){
 const auto indices=visibleTrackerCells(p,row,tab);
 const auto it=std::find(indices.begin(),indices.end(),raw);
 return it==indices.end()?0:int(it-indices.begin());
}
void TrackerPatternPanel::refreshParameterList(){
 parameterList.clear();
 if(tab>0)for(const int shared:{3,4,6})if(const auto* d=processor.trackerEditParameter(shared))parameterList.push_back(d);
 if(processor.trackerNativeMode){for(const auto& p:c64tracker::catalog())if(p.tab==tab+1)parameterList.push_back(&p);}else for(const auto& p:trackerCatalog)if(p.tab==tab+1)parameterList.push_back(&p);
 const bool poly=trackerStepPoly(currentPattern().view(row,0));
 parameterList.erase(std::remove_if(parameterList.begin(),parameterList.end(),[poly](const TrackerParam* p){return !trackerCellVisible(p->id,poly);}),parameterList.end());
 parameterIndex=juce::jlimit(0,juce::jmax(0,(int)parameterList.size()-1),lastParam[(size_t)tab]);
}
const TrackerParam* TrackerPatternPanel::currentParameter() const{
 if(page!=2||parameterList.empty())return nullptr;
 return parameterList[(size_t)juce::jlimit(0,(int)parameterList.size()-1,parameterIndex)];
}
bool TrackerPatternPanel::parameterAlreadyInStep(int id) const{
 if(row<0||row>=currentPattern().length)return false;
 const auto& values=currentPattern().view(row,tab);
 return std::any_of(values.begin(),values.end(),[id](const TrackerCell& c){return c.id==id;});
}
TrackerCell* TrackerPatternPanel::selectedCell(){
 if(page!=1||row<0||row>=currentPattern().length)return nullptr;
 auto& values=currentPattern().cells(row,tab);
 const int raw=rawTrackerCell(currentPattern(),row,tab,cell);
 if(raw<0||raw>=(int)values.size())return nullptr;
 return &values[(size_t)raw];
}
juce::String TrackerPatternPanel::rawCellText(const TrackerCell& c) const{
 // Enumerations must speak their actual choice names, as the main synth does.
 if(processor.trackerNativeMode){if(auto* d=processor.trackerEditParameter(c.id)){
  if(c.id==3050)return juce::String(d->name)+", "+juce::String::fromUTF8(trackerCellValue(c.id,c.value).c_str());
  if(c.id==2004&&c.value>=8)return juce::String(d->name)+", Off";
  if(c.id==2022){static const char* names[]={"Off","Up","Down","Pendulum","Held Order","Random"};return juce::String(d->name)+", "+names[std::clamp(int(c.value),0,5)];}
  if(c.id==2007||(c.id>=2008&&c.id<=2011)||c.id==1108||c.id==1109||c.id==1007||(c.id>=3051&&c.id<=3055))return juce::String(d->name)+", "+juce::String(c.value,0);
  if(c.id==3056||c.id==3057)return juce::String(d->name)+", "+(c.value>.5?"On":"Off");
  if(c.id==2028||c.id==2029)return juce::String(d->name)+", "+(c.value>.5?"On":"Off");
 }}
 return juce::String(trackerCellLabel(c).c_str());
}
juce::String TrackerPatternPanel::cellText(const TrackerCell& c) const{
 auto t=rawCellText(c);if(processor.trackerNativeMode&&tab==0&&t.startsWith("OP "))t=t.substring(3);return t;
}
juce::String TrackerPatternPanel::positionText(bool includePattern,bool includeStep) const{
 const juce::String chip=processor.trackerNativeMode?"SID "+juce::String(int(processor.trackerNativeChip+1))+". ":juce::String{};
 const juce::String prefix=includePattern?chip+(processor.trackerNativeMode?"Table ":"Pattern ")+juce::String(processor.trackerEditPatterns().activePattern)+". ":juce::String{};
 const int n=processor.trackerEditPatterns().activePattern;
 const auto& p=*processor.trackerEditPatterns().find(n);
 if(page==2){const auto* def=currentParameter();return (processor.trackerNativeMode?prefix:juce::String{})+"Parameters "+juce::String(sectionNames[tab])+". "+
  juce::String(def?(parameterAlreadyInStep(def->id)?"Set, ":""):"")+
  juce::String(def?def->name:"empty");}
 if(row==-1){return prefix+
  (cell==0?("Length, "+juce::String(p.length)):
   cell==1?("MIDI Note, "+(p.midiNote<0?juce::String("Off"):noteName(p.midiNote))):
   cell==2?("Step Recording, "+juce::String(stepRecording?"On":"Off")):
   ("Release Arpeggio, "+juce::String(p.releaseArp?"On":"Off")));}
 if(row==p.length)return prefix+"Repeat, "+juce::String(p.repeat);
 if(row>p.length){
  const int idx=(row-p.length-1)*5+cell/2;
  if(idx<0||idx>=p.repeat)return prefix+"Speed row "+juce::String(row-p.length);
  return prefix+(cell%2==0?"Speed ":"Transpose ")+juce::String(idx+1)+", "+
   (cell%2==0?juce::String(p.repeatSpeeds[(size_t)idx],2):juce::String(p.repeatTransposes[(size_t)idx],2));
 }
 const auto& values=p.view(row,tab);
 const auto indices=visibleTrackerCells(p,row,tab);
 return prefix+(includeStep?((processor.trackerNativeMode&&tab==0?juce::String{}:juce::String(sectionNames[tab])+". ")+"step "+juce::String(row)+". "):juce::String{})+
  (indices.empty()?juce::String(p.steps.count(row)&&!p.steps.at(row).frames.empty()?"frame commands":"empty"):cellText(values[size_t(indices[size_t(juce::jlimit(0,int(indices.size())-1,cell))])]));
}
void TrackerPatternPanel::refresh(bool speakPosition){
 if(frameEditor){refreshFrameEditor(speakPosition);return;}
 if(onWorkspaceTitle&&isShowing())onWorkspaceTitle("Tracker - SID Table "+juce::String(processor.trackerEditPatterns().activePattern));
 auto& pat=currentPattern();
 const int maxRow=pat.length+(pat.repeat+4)/5;
 row=juce::jlimit(-1,maxRow,row);
 help.setText(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"F1 SID Table | F2 Pattern | F3 Song | Alt+P: playback mode | Ctrl+Alt+Enter: frames | Alt+Enter: parameters | Enter: edit | Space: play Table | Esc: back":"F1 Pattern | Alt+Enter: parameters | Enter: edit value | Ctrl+Enter: Pattern | F2: Song | Space: play | Ctrl+Alt+Shift+I: New C64 project | Esc: back",juce::dontSendNotification);
 refreshing=true;navigator.clear(juce::dontSendNotification);
 if(page==2){
  refreshParameterList();
  for(int i=0;i<(int)parameterList.size();++i){
   const auto* def=parameterList[(size_t)i];
   navigator.addItem(juce::String(parameterAlreadyInStep(def->id)?"Set, ":"")+def->name,i+1);
  }
  navigator.setSelectedId(parameterIndex+1,juce::dontSendNotification);
  header.setText("Biscot1 Tracker - "+(processor.trackerNativeMode?"SID "+juce::String(int(processor.trackerNativeChip+1))+" / ":juce::String{})+juce::String(sectionNames[tab])+" parameter picker",juce::dontSendNotification);
 }else{
  header.setText("Biscot1 Tracker - "+(processor.trackerNativeMode?"SID "+juce::String(int(processor.trackerNativeChip+1))+" / ":juce::String{})+(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"F1 SID Table ":"F1 Pattern ")+juce::String(processor.trackerEditPatterns().activePattern)+" / "+sectionNames[tab],juce::dontSendNotification);
  if(row==-1){
   navigator.addItem("Length, "+juce::String(pat.length),1);
   navigator.addItem("MIDI Note, "+(pat.midiNote<0?juce::String("Off"):noteName(pat.midiNote)),2);
   navigator.addItem("Step Recording, "+juce::String(stepRecording?"On":"Off"),3);
   if(!processor.trackerNativeMode)navigator.addItem("Release Arpeggio, "+juce::String(pat.releaseArp?"On":"Off"),4);
  }else if(row==pat.length){
   navigator.addItem("Repeat, "+juce::String(pat.repeat),1);
  }else if(row>pat.length){
   const int start=(row-pat.length-1)*5;
   for(int i=start;i<juce::jmin(start+5,pat.repeat);++i){
    const double speed=i<(int)pat.repeatSpeeds.size()?pat.repeatSpeeds[(size_t)i]:1.0;
    const double trans=i<(int)pat.repeatTransposes.size()?pat.repeatTransposes[(size_t)i]:0;
    navigator.addItem("Speed "+juce::String(i+1)+", "+juce::String(speed,2),2*(i-start)+1);
    navigator.addItem("Transpose "+juce::String(i+1)+", "+juce::String(trans,2),2*(i-start)+2);
   }
  }else{
   const auto& a=pat.view(row,tab);
   const auto indices=visibleTrackerCells(pat,row,tab);
   if(indices.empty())navigator.addItem("step "+juce::String(row)+(pat.steps.count(row)&&!pat.steps.at(row).frames.empty()?". frame commands":". empty"),1);
   else for(int i=0;i<(int)indices.size();++i)navigator.addItem((processor.trackerNativeMode?juce::String{}:"step "+juce::String(row)+". ")+cellText(a[size_t(indices[size_t(i)])]),i+1);
  }
  if(row>=0 && row<pat.length)
   cell=trackerVisibleCell(logicalCell,navigator.getNumItems());
  else
   cell=juce::jlimit(0,juce::jmax(0,navigator.getNumItems()-1),cell);
  navigator.setSelectedId(cell+1,juce::dontSendNotification);
 }
 refreshing=false;
 persistCursor();
 repaint();if(speakPosition)announce(positionText());
}
// A named, independent library export. This never modifies the .biscot preset.
void TrackerPatternPanel::saveCurrentPattern(const juce::String& requestedName){
 const int slot=processor.trackerEditPatterns().activePattern;
 auto baseName=trackerLibraryFileStem(requestedName);
 if(baseName.endsWithIgnoreCase(".biscot1-pattern"))
  baseName=trackerLibraryFileStem(baseName.dropLastCharacters(16));
 if(baseName.isEmpty()){announce("Enter a Pattern name");return;}
 const auto root=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                  .getChildFile("Biscot1-Synth");
 const auto singles=root.getChildFile("patterns");
 const auto songs=root.getChildFile("songs");
 const auto patternDir=singles.createDirectory();
 const auto songDir=songs.createDirectory();
 if(patternDir.failed() || songDir.failed()){
  announce("Cannot create Biscot1 Pattern/Song library folders");return;
 }
 const auto payload=serializeTrackerPattern(currentPattern(),slot);
 // Each save creates a new file. In particular, resaving the same Pattern
 // name must never silently replace an earlier library snapshot on disk.
 // The Song and full preset browsers use explicit Yes/No for destructive loads;
 // standalone Pattern exports simply choose a duplicate-safe suffix.
 juce::File file;
 for(int suffix=1;suffix<=9999;++suffix){
  const auto name=baseName+(suffix==1?juce::String{}:"_"+juce::String(suffix))+".biscot1-pattern";
  const auto candidate=singles.getChildFile(name);
  if(!candidate.exists()){file=candidate;break;}
 }
 if(file==juce::File{}){announce("Pattern library has too many duplicate names");return;}
 if(!file.existsAsFile() || file.loadFileAsString().toStdString()!=payload){
  juce::TemporaryFile temporary(file);
  if(!temporary.getFile().replaceWithText(juce::String::fromUTF8(payload.c_str())) ||
     !temporary.overwriteTargetFileWithTemporary()){
   announce("Could not save Pattern "+juce::String(slot));return;
  }
 }
 patternExportFiles[slot]=file;
 announce("Pattern "+juce::String(slot)+" saved to patterns, "+file.getFileName());
}
void TrackerPatternPanel::recordUndo(){
 const int n=undoSlot();
 auto& stack=undo[n];if(stack.size()>=128)stack.erase(stack.begin());stack.push_back(currentPattern());redo[n].clear();
}
void TrackerPatternPanel::finishEdit(){processor.commitTrackerState();refresh(true);}
void TrackerPatternPanel::changeValue(double v){
 auto& p=currentPattern();
 if(page!=1)return;
 if(row==-1){
  if(cell==2){setStepRecording(v>0.5);refresh(true);return;}
  recordUndo();
  if(cell==0)p.length=juce::jlimit(1,1024,(int)std::round(v));
  else if(cell==1)p.midiNote=juce::jlimit(-1,127,(int)std::round(v));
  else p.releaseArp=v>0.5;
  finishEdit();return;
 }
 if(row==p.length){recordUndo();p.repeat=juce::jlimit(1,1000,(int)std::round(v));p.repeatSpeeds.resize((size_t)p.repeat,1.0);p.repeatTransposes.resize((size_t)p.repeat,0);finishEdit();return;}
 if(row>p.length){const int idx=(row-p.length-1)*5+cell/2;if(idx>=0&&idx<p.repeat){recordUndo();if(cell%2==0)p.repeatSpeeds[(size_t)idx]=juce::jlimit(0.25,16.0,v);else p.repeatTransposes[(size_t)idx]=trackerQuantizeTranspose(v);finishEdit();}return;}
 if(auto* c=selectedCell()){
  if(const auto* d=processor.trackerEditParameter(c->id)){
   const double adjusted=processor.trackerNativeMode?c64tracker::clampValue(*d,v):juce::jlimit(d->min,d->max,v);
   // Exactly like Lua change_value(): no sound or undo entry at a value boundary.
   if(std::abs(c->value-adjusted)<1.0e-12)return;
   if(c->id==trackerPolyphonyId&&adjusted>.5&&p.steps.count(row)&&!p.steps.at(row).frames.empty()){announce("Remove frame commands before enabling Polyphony");return;}
   const int editedId=c->id;const int raw=rawTrackerCell(p,row,tab,cell);
   recordUndo();c->value=adjusted;
   if(editedId==trackerPolyphonyId){cell=visibleTrackerCell(p,row,tab,raw);logicalCell=cell;lastLogicalCell[size_t(tab)]=cell;}
   processor.commitTrackerState();refresh(false);announce(positionText(false,false).fromFirstOccurrenceOf(", ",false,false));
   // Publish the fresh immutable snapshot first, then audition the edited
   // Note/Gate/OP/Filter/LFO value through the existing audio-thread clock.
   auditionCurrentStep();
  }
 }
}
void TrackerPatternPanel::adjustValue(int direction,double multiplier){
 if(page!=1)return;
 const auto& p=currentPattern();double old=0,step=1;
 if(row==-1){old=cell==0?p.length:cell==1?p.midiNote:cell==2?double(stepRecording):double(p.releaseArp);}
 else if(row==p.length){old=p.repeat;}
 else if(row>p.length){const int idx=(row-p.length-1)*5+cell/2;if(idx<0||idx>=p.repeat)return;
  if(cell%2==0){old=p.repeatSpeeds[(size_t)idx];step=0.25;}else {old=p.repeatTransposes[(size_t)idx];step=0.1;}}
 else if(auto* c=selectedCell()){old=c->value;if(auto* def=processor.trackerEditParameter(c->id))step=def->step;}
 else return;
 changeValue(old+direction*multiplier*step*jumpSizes[size_t(jumpIndex)]);
}
void TrackerPatternPanel::setTab(int next){if(next<0||next>=3||next==tab)return;
 parameterSearch.reset();clearSelection();
 if(page==2)lastParam[(size_t)tab]=parameterIndex;
 if(page==1 && row>=0 && row<currentPattern().length)
  lastLogicalCell[(size_t)tab]=logicalCell;
 tab=next;
 if(row>=0 && row<currentPattern().length)
  logicalCell=lastLogicalCell[(size_t)tab];
 else cell=0;
 refresh(false);announce(juce::String(sectionNames[tab])+". "+positionText());
}
void TrackerPatternPanel::changeRow(int delta){
 const auto& pat=currentPattern();
 // Respect the three independent F1 regions. Never leave Steps through
 // an arrow or a Page key, and never enter Steps from Repeat/Speed.
 const int to=trackerMoveWithinF1Region(row,delta,pat.length,pat.repeat);
 if(to==row)return; // Silent border, as in other accessible grids.
 clearSelection();row=to;
 if(row>=0&&row<pat.length)lastRealStep=row;
 refresh(true);auditionCurrentStep();
}
// Pattern step selection follows TrackerControl 0.166: the first Shift+arrow
// selects the current step, subsequent Shift+arrows extend the inclusive range.
void TrackerPatternPanel::extendStepSelection(int delta){
 auto& pat=currentPattern();
 if(row<0)row=0;
 else if(row>=pat.length)row=pat.length-1;
 if(!hasStepSelection()){selectionAnchor=row;selectionEnd=row;}
 else{
  const int next=juce::jlimit(0,pat.length-1,selectionEnd+delta);
  if(next==selectionEnd)return;
  selectionEnd=next;row=next;
 }
 refresh();
 if(processor.trackerNativeMode)auditionCurrentStep();
 const int lo=juce::jmin(selectionAnchor,selectionEnd);
 const int hi=juce::jmax(selectionAnchor,selectionEnd);
 announce(lo==hi?"Step "+juce::String(lo)+" selected":
  "Steps "+juce::String(lo)+" to "+juce::String(hi)+" selected");
}
void TrackerPatternPanel::copySelectedSteps(){
 if(!hasStepSelection())return;
 stepClipboard.clear();
 const int lo=juce::jmin(selectionAnchor,selectionEnd);
 const int hi=juce::jmax(selectionAnchor,selectionEnd);
 const auto& pat=currentPattern();
 for(int st=lo;st<=hi;++st){
  const auto i=pat.steps.find(st);
  stepClipboard.push_back(i==pat.steps.end()?TrackerStep{}:i->second);
 }
 clipboardMode=ClipboardMode::steps;
 announce(stepClipboard.size()==1?"One step copied":juce::String((int)stepClipboard.size())+" steps copied");
}
void TrackerPatternPanel::pasteSelectedSteps(){
 if(stepClipboard.empty() || row<0 || row>=currentPattern().length)return;
 auto& pat=currentPattern();
 const int n=juce::jmin((int)stepClipboard.size(),pat.length-row);
 if(n<=0)return;
 recordUndo();
 // Safe even when the source and destination belong to the same Pattern:
 // the clipboard owns complete, independent snapshots of all three sections.
 for(int i=0;i<n;++i)pat.steps[row+i]=stepClipboard[(size_t)i];
 clearSelection();cell=0;logicalCell=0;lastLogicalCell[(size_t)tab]=0;processor.commitTrackerState();refresh();
 announce(n==1?"One step pasted":juce::String(n)+" steps pasted");
}
void TrackerPatternPanel::eraseSelectedSteps(bool cut){
 if(!hasStepSelection())return;
 const int lo=juce::jmin(selectionAnchor,selectionEnd);
 const int hi=juce::jmax(selectionAnchor,selectionEnd);
 if(cut)copySelectedSteps();
 recordUndo();
 auto& pat=currentPattern();
 for(int st=lo;st<=hi;++st)pat.steps.erase(st);
 clearSelection();cell=0;logicalCell=0;lastLogicalCell[(size_t)tab]=0;processor.commitTrackerState();refresh();
 const int n=hi-lo+1;
 announce(juce::String(n==1?"One step ":"Steps ")+juce::String(cut?"cut":"deleted")+
  (n==1?juce::String():" ("+juce::String(n)+")"));
}
void TrackerPatternPanel::resetCurrentStep(){
 if(row<0 || row>=currentPattern().length)return;
 recordUndo();
 auto& pat=currentPattern();
 // Lua initializes the OP row with the same eight starting cells.
 pat.steps[row].tabs[(size_t)tab].clear();
 if(tab==0){
  pat.steps[row].frames.clear();
  const TrackerPattern defaults;
  pat.steps[row].tabs[0]=processor.trackerNativeMode?c64tracker::defaultNativeStep():defaults.view(0,0);
 }
 clearSelection();cell=0;logicalCell=0;lastLogicalCell[(size_t)tab]=0;finishEdit();announce("Step "+juce::String(row)+" "+sectionNames[tab]+" initialized");
}
void TrackerPatternPanel::clearCurrentSection(){
 recordUndo();
 auto& pat=currentPattern();
 for(auto it=pat.steps.begin();it!=pat.steps.end();){
  it->second.tabs[(size_t)tab].clear();
  if(it->second.tabs[0].empty() && it->second.tabs[1].empty() && it->second.tabs[2].empty() && it->second.frames.empty())
   it=pat.steps.erase(it);
  else ++it;
 }
 clearSelection();cell=0;logicalCell=0;lastLogicalCell[(size_t)tab]=0;finishEdit();announce(juce::String(sectionNames[tab])+" table cleared");
}
void TrackerPatternPanel::openSelectedValueEditor(){
 if(page!=1)return; // Numeric editing is Alt+E in the Pattern grid.
 const auto& pat=currentPattern();
 double value=0;
 juce::String name;
 if(row==-1){
  if(cell==0){value=pat.length;name="Length";}
  else if(cell==1){value=pat.midiNote;name="MIDI Note";}
  else if(cell==2){value=stepRecording?1:0;name="Step Recording (0 Off, 1 On)";}
  else {value=pat.releaseArp?1:0;name="Release Arpeggio (0 Off, 1 On)";}
 }else if(row==pat.length){value=pat.repeat;name="Repeat";}
 else if(row>pat.length){
  const int idx=(row-pat.length-1)*5+cell/2;
  if(idx<0 || idx>=pat.repeat){announce("No parameter to edit");return;}
  if(cell%2==0){value=pat.repeatSpeeds[(size_t)idx];name="Speed "+juce::String(idx+1);}
  else {value=pat.repeatTransposes[(size_t)idx];name="Transpose "+juce::String(idx+1);}
 }else{
  const auto* selected=selectedCell();
  if(selected==nullptr){announce("Empty step. Press Alt+Enter to add a parameter");return;}
  value=selected->value;
  const auto* definition=processor.trackerEditParameter(selected->id);
  name=definition!=nullptr?juce::String(definition->name):juce::String("Parameter");
 }
 openNumericEditor(NumericPurpose::value,"Edit "+name,name=="Length"||name=="Repeat"?juce::String(int(value)):juce::String(value,4));
}
void TrackerPatternPanel::openNumericEditor(NumericPurpose purpose,const juce::String& label,
                                             const juce::String& initial){
 numericPurpose=purpose;
 numeric.setName(label);
 numeric.setText(initial,juce::dontSendNotification);
 numeric.setVisible(true);
 announceToActiveScreenReader(navigator,label.startsWith("Edit ")?label.substring(5):label,true);numeric.grabKeyboardFocus();numeric.selectAll();
}
void TrackerPatternPanel::jumpToPattern(int target){
 if(target<0||target>=TrackerPatternBank::maxPatterns){announce("Invalid pattern number");return;}
 auto& bank=processor.trackerEditPatterns();
 if(target==bank.activePattern){announce((processor.trackerNativeMode?juce::String("Table "):juce::String("Pattern "))+juce::String(target));return;}
 const int oldLength=currentPattern().length;
 const int oldRow=row,oldCell=cell;
 clearSelection();bank.activePattern=target;
 const auto& replacement=currentPattern();
 if(oldRow<0)row=-1;
 else if(oldRow<oldLength)row=juce::jlimit(0,replacement.length-1,oldRow);
 else if(oldRow==oldLength)row=replacement.length;
 else row=juce::jlimit(replacement.length+1,replacement.length+(replacement.repeat+4)/5,replacement.length+oldRow-oldLength);
 cell=oldCell;logicalCell=cell;lastRealStep=juce::jlimit(0,replacement.length-1,lastRealStep);
 processor.commitTrackerState();
 if(page==2){refresh(false);announce("Pattern "+juce::String(target)+". "+positionText());}
 else {refresh(false);announce(positionText(true));}
}
void TrackerPatternPanel::jumpToStep(int target){
 if(target<0||target>=currentPattern().length){announce("Invalid step number");return;}
 clearSelection();row=target;lastRealStep=row;refresh(true);auditionCurrentStep();
}
void TrackerPatternPanel::jumpToSameParameter(int direction){
 if(row<0 || row>=currentPattern().length){announce("Select a step parameter first");return;}
 const auto* selected=selectedCell();
 if(selected==nullptr){announce("No parameter in this step");return;}
 const int parameterId=selected->id;
 const auto match=trackerFindMatchingParameter(currentPattern(),row,tab,parameterId,direction);
 if(match.first<0){
  const auto* d=processor.trackerEditParameter(parameterId);
  announce(juce::String("No ")+(direction<0?"previous":"next")+
           " occurrence of "+juce::String(d?d->name:"parameter"));
  return;
 }
 clearSelection();row=match.first;lastRealStep=row;cell=match.second;
 logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;
 refresh(true);auditionCurrentStep();
}
void TrackerPatternPanel::jumpToNonemptyStep(int direction){
 if(row<0||row>=currentPattern().length)return;
 const auto& p=currentPattern();
 for(int next=row+direction;next>=0&&next<p.length;next+=direction){
  const auto it=p.steps.find(next);
  if(it!=p.steps.end() && (!it->second.tabs[0].empty() || !it->second.tabs[1].empty()
                           || !it->second.tabs[2].empty() || !it->second.frames.empty())){
   clearSelection();row=next;refresh(true);auditionCurrentStep();return;
  }
 }
}
void TrackerPatternPanel::resetCurrentCell(){
 if(page!=1)return;
 const auto& pattern=currentPattern();
 // Backspace is the factory/default-value shortcut for every F1 cell,
 // including header and repeat fields, not a destructive Delete.
 if(row<0){changeValue(cell==0?16.:cell==1?-1.:0.);return;}
 if(row==pattern.length){changeValue(1.);return;}
 if(row>pattern.length){changeValue(cell%2==0?1.:0.);return;}
 auto* c=selectedCell();if(!c)return;
 const auto* def=processor.trackerEditParameter(c->id);if(!def)return;
 if(c->value==def->initial)return;
 if(c->id==trackerPolyphonyId){changeValue(def->initial);return;}
 recordUndo();c->value=def->initial;finishEdit();
 // Resetting a parameter with Backspace is an audible value edit too.
 auditionCurrentStep();
}
void TrackerPatternPanel::setCurrentValueExtreme(bool maximum){
 if(row<0){changeValue(cell==0?(maximum?1024.0:1.0):cell==1?(maximum?127.0:-1.0):(maximum?1.0:0.0));return;}
 const auto& p=currentPattern();
 if(row==p.length){changeValue(maximum?1000:1);return;}
 if(row>p.length){changeValue(cell%2==0?(maximum?16.0:0.25):(maximum?96.0:-96.0));return;}
 if(const auto* c=selectedCell())if(const auto* def=processor.trackerEditParameter(c->id))
  changeValue(maximum?def->max:def->min);
}
void TrackerPatternPanel::auditionCurrentStep(){
 if(processor.trackerNativeMode){
  if(processor.nativeTrackerSongMode)return;
  if(page!=1||row<0||row>=currentPattern().length){lastNativeAuditionRow=-1;return;}
  const bool moved=row!=lastNativeAuditionRow||lastNativeAuditionChip!=processor.trackerNativeChip||processor.nativeTrackerCursorSlot!=processor.trackerEditPatterns().activePattern||!processor.nativeTrackerCursorPattern;lastNativeAuditionRow=row;lastNativeAuditionChip=processor.trackerNativeChip;
  if(moved)processor.followNativeTrackerStep(true,row);
  if(processor.nativeTrackerPlaying())return;
  if(trackerStepHasAuditionNote(currentPattern(),row))processor.startNativeTracker(true,row,1);
  else processor.stopNativeTrackerAudition();
  return;
 }
 if(page!=1 || row<0 || row>=currentPattern().length)return;
 // As in the Lua tracker, visiting an actual step auditions just that step;
 // do not interrupt an intentionally running full Pattern.
 const int status=processor.trackerPlaybackStatus.load(std::memory_order_relaxed);
 if(trackerCanAuditionStep(currentPattern(),row,status))
  processor.requestTrackerStart(row,true);
}
void TrackerPatternPanel::playFromCursor(){
 if(processor.trackerNativeMode){const auto message=processor.toggleNativeTracker(true,row>=0&&row<currentPattern().length?row:0);if(message.isNotEmpty())announce(message);return;}
 const int status=processor.trackerPlaybackStatus.load(std::memory_order_relaxed);
 if(status==1){
  processor.requestTrackerStop();announce("Pattern stopped");return;
 }
 const int step=(row>=0 && row<currentPattern().length)?row:0;
 processor.requestTrackerStart(step,false);
 announce("Pattern "+juce::String(processor.trackerEditPatterns().activePattern)+
          " playing from step "+juce::String(step));
}
void TrackerPatternPanel::pauseAtAudibleStep(){
 if(processor.trackerNativeMode){const auto message=processor.toggleNativeTracker(true,row>=0&&row<currentPattern().length?row:0,true);if(message.isNotEmpty())announce(message);return;}
 const int status=processor.trackerPlaybackStatus.load(std::memory_order_relaxed);
 if(status!=1 && status!=3){announce("Pattern not playing");return;}
 processor.requestTrackerPause();
 // The audio callback consumes the pause request at the next block boundary.
 // Update the edit cursor from the ACTUAL audio step, not a guessed next step.
 juce::Component::SafePointer<TrackerPatternPanel> safe(this);
 juce::Timer::callAfterDelay(65,[safe]{
  if(safe==nullptr || !safe->isShowing() ||
     safe->processor.trackerPlaybackStatus.load(std::memory_order_relaxed)!=2)return;
  const int step=safe->processor.trackerAudibleStep.load(std::memory_order_relaxed);
  if(step>=0 && step<safe->currentPattern().length){
   safe->row=step;safe->clearSelection();safe->page=1;
   safe->refresh(false);
   safe->announce("Paused at step "+juce::String(step));
  }else safe->announce("Pattern paused");
 });
}
void TrackerPatternPanel::resetWholePattern(){
 recordUndo();currentPattern()=processor.trackerNativeMode?c64tracker::initialPattern():TrackerPattern{};
 clearSelection();row=-1;cell=0;logicalCell=0;lastLogicalCell={0,0,0};finishEdit();announce("Pattern initialized");
}
bool TrackerPatternPanel::keyPressed(const juce::KeyPress& k){return handle(k,false);}
bool TrackerPatternPanel::handle(const juce::KeyPress& inputKey,bool editing){
 if(processor.trackerNativeMode && shortcuts::fromKey(inputKey)==shortcuts::Chord{'I',shortcuts::ctrl|shortcuts::alt|shortcuts::shift}){
  if(onNewC64Project)onNewC64Project();return true;
 }
 if(lastHistoryEpoch!=processor.trackerHistoryEpoch.load())restoreAfterPreset(true);
 if(editing&&shortcuts::isHostUndoKey(inputKey))return false;
 const auto& configured=shortcutSettings?*shortcutSettings:defaultShortcuts;
 if(!editing&&!menuDispatch){const auto hot=menuHotkey(shortcuts::fromKey(inputKey),configured,shortcuts::patternScope);if(hot){menus.open(hot==1);return true;}}
 const auto mapped=(editing||menuDispatch)?std::optional<juce::KeyPress>{inputKey}:shortcuts::trackerActionKey(configured,inputKey,shortcuts::patternScope,frameEditor?framePicker:page==2);
 if(!mapped)return true;const auto& k=*mapped;
 if(processor.trackerNativeMode&&!editing){
  const auto chord=shortcuts::fromKey(k);const auto mods=shortcuts::ctrl|shortcuts::alt|shortcuts::shift;
  if(chord==shortcuts::Chord{'P',mods}){if(onProjectProperties)onProjectProperties();return true;}
  if(chord==shortcuts::Chord{juce::KeyPress::upKey,mods}||chord==shortcuts::Chord{juce::KeyPress::downKey,mods}){
   auto& c=processor.trackerNativeConfig;const auto n=c.adjacentStepFrames(chord.code==juce::KeyPress::upKey?1:-1);
   if(n){processor.setNativeTrackerTempo(n);if(frameEditor)refreshFrameEditor(false);announce(c64TempoLabel(c,n));}return true;
  }
 }
 if(frameEditor)return handleFrameEditor(k,editing);
 if(processor.trackerNativeMode&&!editing&&shortcuts::fromKey(k)==shortcuts::Chord{juce::KeyPress::returnKey,shortcuts::ctrl|shortcuts::alt}){openFrameEditor();return true;}
 if(!editing&&shortcuts::isHostUndoKey(k)){
  const bool redoEdit=k.getModifiers().isShiftDown();const int n=undoSlot();
  auto& from=redoEdit?redo[n]:undo[n];auto& to=redoEdit?undo[n]:redo[n];
  if(from.empty()){announce(redoEdit?"Nothing to redo":"Nothing to undo");return true;}
  if(to.size()>=128)to.erase(to.begin());to.push_back(currentPattern());currentPattern()=std::move(from.back());from.pop_back();page=1;clearSelection();finishEdit();announce(redoEdit?"Redo Pattern":"Undo Pattern");return true;
 }
 const auto m=k.getModifiers();const int code=k.getKeyCode();
 if(processor.trackerNativeMode&&code==juce::KeyPress::tabKey&&!m.isCtrlDown()){if(!editing)navigator.grabKeyboardFocus();return true;}
 const auto letter=[&](char c){return trackerShortcutLetterMatches(
  code,(int)k.getTextCharacter(),c,m.isCtrlDown());};
 if(processor.trackerNativeMode&&!editing&&defaultShortcuts.matches("trackerPagePlaybackMode",shortcuts::fromKey(k))){announce(processor.toggleNativeTrackerPlaybackMode());return true;}
 if(processor.trackerNativeMode&&!editing&&!m.isShiftDown()&&m.isCtrlDown()&&m.isAltDown()&&(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::spaceKey)){
  if(processor.nativeTrackerCursorSlot!=processor.trackerEditPatterns().activePattern||processor.nativeTrackerCursorPattern!=true||processor.nativeTrackerCursorChip!=processor.trackerNativeChip)processor.followNativeTrackerStep(true,row>=0&&row<currentPattern().length?row:0,0);
  if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){const auto message=processor.seekNativeTracker(true,(code==juce::KeyPress::leftKey?-1:1)*processor.nativeTrackerSeekSeconds.load());if(message.isNotEmpty())announce(message);return true;}
  if(code==juce::KeyPress::spaceKey){const auto message=processor.seekNativeTracker(true,0,true);if(message.isNotEmpty())announce(message);return true;}
 }
 if(processor.trackerNativeMode&&!editing&&!m.isCtrlDown()&&m.isAltDown()&&!m.isShiftDown()&&letter('v')){
  auto* dialog=new KeyboardAlertWindow("Scrub interval","Seconds, 1 to 60",juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("seconds",juce::String(processor.nativeTrackerSeekSeconds.load()),"Seconds");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));dialog->interceptEscapeFromChildren();
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<TrackerPatternPanel>(this),dialog](int result){if(!safe)return;if(result==1){const int n=dialog->getTextEditorContents("seconds").getIntValue();if(n>=1&&n<=60){safe->processor.nativeTrackerSeekSeconds.store(n);safe->announce(juce::String(n)+" seconds");}else safe->announce("Invalid interval. Enter 1 to 60 seconds");}safe->navigator.grabKeyboardFocus();}),true);return true;
 }
 if(processor.trackerNativeMode&&!m.isShiftDown()&&(m.isCtrlDown()!=m.isAltDown())&&letter('t')){monitor.enter();return true;}
 if(processor.trackerNativeMode&&!editing&&m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&letter('h')){
  if(processor.trackerNativeConfig.dual){
   const int oldLength=currentPattern().length,oldRow=row;
   clearSelection();setStepRecording(false);processor.switchTrackerNativeChip();
   const auto& target=currentPattern();
   if(oldRow>=0&&oldRow<oldLength)row=std::min(oldRow,target.length-1);
   else if(oldRow>=oldLength)row=target.length+std::min(oldRow-oldLength,(target.repeat+4)/5);
   lastRealStep=std::clamp(lastRealStep,0,target.length-1);
   refresh(false);announce(positionText(true));
  }return true;
 }
 if(!editing&&m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('s')){if(onPresetBrowser)onPresetBrowser(true);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&letter('a')){if(onAbout)onAbout();return true;}
 if(editing){
  if(trackerNumericNavigation(inputKey)!=NumericKey::none&&numericPurpose!=NumericPurpose::savePatternName){
   const auto& pat=currentPattern();double lo=0,hi=0,step=1,value=0;bool valid=true;
   if(numericPurpose==NumericPurpose::patternNumber){hi=TrackerPatternBank::maxPatterns-1;value=processor.trackerEditPatterns().activePattern;}
   else if(numericPurpose==NumericPurpose::stepNumber){hi=pat.length-1;value=std::clamp(row,0,pat.length-1);}
   else if(row==-1){if(cell==0){lo=1;hi=1024;value=pat.length;}else if(cell==1){lo=-1;hi=127;value=pat.midiNote;}else{hi=1;value=cell==2?stepRecording:pat.releaseArp;}}
   else if(row==pat.length){lo=1;hi=1000;value=pat.repeat;}
   else if(row>pat.length){const int idx=(row-pat.length-1)*5+cell/2;if(idx<0||idx>=pat.repeat)valid=false;
    else if(cell%2){lo=-96;hi=96;step=.01;value=pat.repeatTransposes[size_t(idx)];}
    else{lo=.25;hi=16;step=.25;value=pat.repeatSpeeds[size_t(idx)];}}
   else if(auto* c=selectedCell()){if(auto* d=processor.trackerEditParameter(c->id)){lo=d->min;hi=d->max;step=d->step;value=c->value;}else valid=false;}else valid=false;
   if(valid&&handleTrackerNumericKeys(numeric,inputKey,value,lo,hi,step,jumpSizes[size_t(jumpIndex)]))return true;
  }
  if(code==juce::KeyPress::returnKey){
   const auto txt=numeric.getText().trim();
   const auto purpose=numericPurpose;
   if(purpose==NumericPurpose::savePatternName && txt.isEmpty()){
    announceToActiveScreenReader(numeric,"Enter a Pattern file name");return true;
   }
   numeric.setVisible(false);navigator.grabKeyboardFocus();
   if(purpose==NumericPurpose::savePatternName){saveCurrentPattern(txt);return true;}
   if(purpose==NumericPurpose::value){
    if(txt.isNotEmpty()){
     double newValue=0;
     if(parseTrackerManualNumeric(txt.toStdString(),newValue))changeValue(newValue);
     else announce("Invalid numeric value");
    }
   }else if(txt.isNotEmpty() && [&]{
    const auto digits=txt.toStdString();
    return std::all_of(digits.begin(),digits.end(),
                       [](unsigned char d){return d>='0'&&d<='9';});
   }()){
    const int n=txt.getIntValue();
    if(purpose==NumericPurpose::patternNumber)jumpToPattern(n);
    else jumpToStep(n);
   }else if(txt.isNotEmpty())announce(purpose==NumericPurpose::patternNumber?
     "Invalid pattern number":"Invalid step number");
   if(shortcutEdit){shortcutEdit=false;row=shortcutRow;cell=shortcutCell;logicalCell=cell;refresh(false);announce(positionText(true));}
   return true;
  }
  if(code==juce::KeyPress::escapeKey){numeric.setVisible(false);navigator.grabKeyboardFocus();
   if(shortcutEdit){shortcutEdit=false;row=shortcutRow;cell=shortcutCell;logicalCell=cell;refresh(false);}restoreNativeFocus();return true;}
  return false;
 }
 // Inside the parameter picker, Esc returns to the Pattern editor; a second
 // Esc leaves Alt+Q. Alt+Q always returns directly to the synthesizer.
 if(code==juce::KeyPress::escapeKey && page==2){page=1;parameterSearch.reset();refresh(true);return true;}
 if(code==juce::KeyPress::escapeKey || (m.isAltDown() && letter('q'))){parameterSearch.reset();clearSelection();close();return true;}
 const auto shortcut=shortcuts::fromKey(k);
 const auto& bindings=defaultShortcuts;
 const auto matches=[&](const char* id){
  if(bindings.matches(id,shortcut))return true;
  // Preserve the legacy Shift variants when the original assignment is unchanged.
  const int index=shortcuts::indexOf(id);
  const auto original=shortcuts::definitions[size_t(index)].original;
  const bool legacyShift=juce::String(id)=="patSavePreset";
  return legacyShift&&configured.get(id)==original&&shortcut==shortcuts::Chord{original.code,original.mods|shortcuts::shift}&&bindings.assigned(shortcut,shortcuts::patternScope)<0;
 };
#if defined(BISCOT_PORTABLE_PLAYER)
 if(processor.trackerNativeMode&&shortcut==shortcuts::Chord{'S',shortcuts::ctrl|shortcuts::shift}&&onPortableSaveAs){onPortableSaveAs();return true;}
#endif
 if(matches("patSave")){if(onPresetBrowser)onPresetBrowser(true);return true;}
 if(matches("patSavePatternFile")){
  if(processor.trackerNativeMode){
#if defined(BISCOT_PORTABLE_PLAYER)
   announce("Use Control S to save the C64 project");
#else
   announce("Use Control S to save the C64 project");
#endif
   return true;}
  openNumericEditor(NumericPurpose::savePatternName,
   "Save Pattern file name. Enter to save; Escape to cancel",
   "Pattern_"+juce::String(processor.trackerEditPatterns().activePattern).paddedLeft('0',3));
  return true;
 }
 if(matches("patOpen")){
  if(processor.trackerNativeMode){
   if(onPresetBrowser)onPresetBrowser(false);
   return true;}
  if(onLibraryBrowser)onLibraryBrowser();else announce("Library browser unavailable");
  return true;
 }
 if(matches("patSavePreset")){if(processor.trackerNativeMode&&onOpenFragment)onOpenFragment(-1);else if(onPresetBrowser)onPresetBrowser(true);return true;}
 if(m.isAltDown() && !m.isCtrlDown() && letter('b'))return true; // disabled and silent inside Alt+Q
 if(bindings.matches("trackerPagePattern",shortcut)){page=1;parameterSearch.reset();refresh(true);return true;}
 if(code==32){
  if(m.isCtrlDown() && !m.isAltDown()){pauseAtAudibleStep();return true;}
  if(!m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() && page==1){playFromCursor();return true;}
  return true;
 }
 // F2 is reserved for the forthcoming Song page. The old F2 parameter
 // picker is now opened with Enter from an actual Pattern step.
 if(processor.trackerNativeMode&&m.isShiftDown()&&!m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::returnKey){announce("Export is available in F2");return true;}
 if(bindings.matches("trackerPageSong",shortcut)){if(onOpenSong)onOpenSong();return true;}
 if(processor.trackerNativeMode&&bindings.matches("trackerPageOrder",shortcut)){
  if(!processor.trackerNativeConfig.fixedPatternGrid){showC64SongOrderDialog(*this,processor,[safe=juce::Component::SafePointer<TrackerPatternPanel>(this)](const juce::String& result){if(safe){safe->restoreNativeFocus();if(result.isNotEmpty())safe->announce(result);}});return true;}
  if(onOpenOrder)onOpenOrder();return true;}

 if(shortcut==shortcuts::Chord{juce::KeyPress::F1Key,0}||shortcut==shortcuts::Chord{juce::KeyPress::F2Key,0})return true;
 if(code>=juce::KeyPress::F3Key&&code<=juce::KeyPress::F6Key){announce("Song, browser and diagnostics arrive in later tracker versions");return true;}
 if(m.isCtrlDown()&&code==juce::KeyPress::tabKey&&page==2){setTab((tab+(m.isShiftDown()?2:1))%3);return true;}
 if(!m.isCtrlDown() && code==juce::KeyPress::tabKey){
  // Lua F1: Tab speaks the full row/section/parameter position and never
  // transfers keyboard focus out of the tracker editor.
  announce(positionText(true));return true;
 }
 if(page==1 && m.isCtrlDown() && code==juce::KeyPress::tabKey)return true;
 // Ctrl+Enter selects Table/Pattern from the editing grid.
 if(page==1 && m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() && code==juce::KeyPress::returnKey){
  openNumericEditor(NumericPurpose::patternNumber,processor.trackerNativeMode?"Table":"Pattern",
                    juce::String(processor.trackerEditPatterns().activePattern));return true;
 }
 // Ctrl+Shift+C/V copies the complete Pattern across slots and C64 chips.
 // Do not touch the cell/step clipboard or reinterpret native hardware values
 // in the extended Synth Tracker (or vice versa).
 if(m.isCtrlDown()&&m.isShiftDown()&&!m.isAltDown()&&letter('c')){
  fullPatternClipboard=currentPattern();fullPatternClipboardNative=processor.trackerNativeMode;
  announce(processor.trackerNativeMode?"Table copied":"Pattern copied");return true;
 }
 if(m.isCtrlDown()&&m.isShiftDown()&&!m.isAltDown()&&letter('v')){
  if(!fullPatternClipboard){announce("Pattern clipboard empty");return true;}
  if(fullPatternClipboardNative!=processor.trackerNativeMode){announce("Pattern clipboard belongs to another Tracker mode");return true;}
  recordUndo();
  // MIDI key assignment belongs to the destination slot, not its musical data.
  const int destinationMidi=currentPattern().midiNote;
  currentPattern()=*fullPatternClipboard;currentPattern().midiNote=destinationMidi;
  page=1;row=-1;cell=0;logicalCell=0;lastLogicalCell={0,0,0};lastRealStep=0;clearSelection();finishEdit();
  announce("Entire Pattern pasted. "+positionText(true));return true;
 }
 if(page==2){
  if(m.isCtrlDown() && code==juce::KeyPress::homeKey){
   if(parameterIndex!=0){parameterSearch.reset();parameterIndex=0;lastParam[(size_t)tab]=parameterIndex;refresh(true);}return true;
  }
  if(m.isCtrlDown() && code==juce::KeyPress::endKey){
   const int next=juce::jmax(0,(int)parameterList.size()-1);if(next!=parameterIndex){parameterSearch.reset();parameterIndex=next;lastParam[(size_t)tab]=parameterIndex;refresh(true);}return true;
  }
  const int count=(int)parameterList.size();if(count==0)return true;
  if(biscotParameterSearchCharacter(k)==0)parameterSearch.reset();
  int move=0;
  if(code==juce::KeyPress::upKey)move=-1;
  if(code==juce::KeyPress::downKey)move=1;
  if(code==juce::KeyPress::leftKey)move=-paramHeight;
  if(code==juce::KeyPress::rightKey)move=paramHeight;
  if(code==juce::KeyPress::pageUpKey)move=-5;
  if(code==juce::KeyPress::pageDownKey)move=5;
  if(m.isCtrlDown() && code==juce::KeyPress::leftKey){if(paramHeight>1){--paramHeight;announce("Grid "+juce::String(paramHeight));}return true;}
  if(m.isCtrlDown() && code==juce::KeyPress::rightKey){if(paramHeight<100){++paramHeight;announce("Grid "+juce::String(paramHeight));}return true;}
  if(code==juce::KeyPress::homeKey){move=-parameterIndex%paramHeight;}
  if(code==juce::KeyPress::endKey){move=juce::jmin(count-1-parameterIndex,paramHeight-1-parameterIndex%paramHeight);}
  if(move!=0){const int next=juce::jlimit(0,count-1,parameterIndex+move);if(next!=parameterIndex){parameterIndex=next;lastParam[(size_t)tab]=next;refresh(true);}return true;}
  if(code==juce::KeyPress::returnKey){
   if(const auto* def=currentParameter()){
    if(row<0 || row>=currentPattern().length){announce("Select a pattern step first");return true;}
    auto& pat=currentPattern();
    // A cheap scratch copy avoids adding an Undo entry if the command is
    // already present, invalid, or the row has reached its cell limit.
    TrackerPattern candidate=pat;
    const auto test=insertTrackerParameter(candidate,row,tab,*def,rawTrackerCell(pat,row,tab,cell));
    if(test.status==TrackerInsertStatus::needsArpeggiator){announce("Sub Note requires OP Arp Mode");return true;}
    if(test.status==TrackerInsertStatus::full){announce("Step is full, 128 cells");return true;}
    if(test.status==TrackerInsertStatus::invalid){announce("Select a pattern step first");return true;}
    if(test.status==TrackerInsertStatus::inserted){
     recordUndo();pat=std::move(candidate);processor.commitTrackerState();
    }
    cell=visibleTrackerCell(pat,row,tab,test.index);logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;
    if(!m.isCtrlDown()){page=1;refresh(false);}else refresh(false);
    announce(juce::String(def->name)+(test.status==TrackerInsertStatus::inserted?" inserted":" already present"));
   }
   return true;
  }
  // Multi-character parameter picker search, with the same whole-label/word-prefix,
  // Shift-reverse and repeated-letter cycling used by Biscot1's main grid.
  // Words such as "Square", "Rate", "Cutoff" match even after LFO1/Filter.
  if(const auto ch=biscotParameterSearchCharacter(k);ch!=0){
   const int found=parameterSearch.next(
     (wchar_t)ch,parameterIndex,count,m.isShiftDown()?-1:1,
     juce::Time::getMillisecondCounter(),[this](int idx){
      return std::wstring(juce::String(parameterList[(size_t)idx]->name).toWideCharPointer());
     });
   if(found>=0){
    parameterIndex=found;lastParam[(size_t)tab]=found;refresh(true);
   }
   return true;
  }
  parameterSearch.reset();
  return true;
 }
 // Enter edits the value; Alt+Enter adds a parameter.
 if(!m.isCtrlDown() && !m.isShiftDown() && code==juce::KeyPress::returnKey){
  if(m.isAltDown()&&row>=0 && row<currentPattern().length){
   clearSelection();page=2;parameterSearch.reset();refresh(true);
  }else openSelectedValueEditor();
  return true;
 }
 if(m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() && letter('j')){
  openNumericEditor(NumericPurpose::stepNumber,
   "Go to step 0 to "+juce::String(currentPattern().length-1),
   juce::String(juce::jlimit(0,currentPattern().length-1,row)));
  return true;
 }
 // Ctrl+Alt+Up/Down visits any occupied step; Ctrl+PageUp/PageDown searches the same parameter.
 if(m.isCtrlDown() && m.isAltDown() && !m.isShiftDown() &&
    (code==juce::KeyPress::upKey || code==juce::KeyPress::downKey)){
  jumpToNonemptyStep(code==juce::KeyPress::upKey?-1:1);return true;
 }
 if(m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() && code==juce::KeyPress::pageUpKey){
  jumpToSameParameter(-1);return true;
 }
 if(m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() && code==juce::KeyPress::pageDownKey){
  jumpToSameParameter(1);return true;
 }
 if(m.isAltDown() && !m.isCtrlDown() && !m.isShiftDown() && code==juce::KeyPress::leftKey){
  if(jumpIndex>0){--jumpIndex;announce("Increment "+juce::String(jumpSizes[(size_t)jumpIndex]));}return true;
 }
 if(m.isAltDown() && !m.isCtrlDown() && !m.isShiftDown() && code==juce::KeyPress::rightKey){
  if(jumpIndex<(int)jumpSizes.size()-1){++jumpIndex;announce("Increment "+juce::String(jumpSizes[(size_t)jumpIndex]));}return true;
 }
 if(m.isCtrlDown() && m.isShiftDown() && m.isAltDown() && letter('c')){
  wholePatternClipboard=currentPattern();clipboardMode=ClipboardMode::pattern;
  announce(processor.trackerNativeMode?"Table copied":"Pattern copied");return true;
 }
 if(m.isCtrlDown() && m.isShiftDown() && m.isAltDown() && code==juce::KeyPress::deleteKey){
  confirmTrackerReset(*this,processor,"Pattern",[safe=juce::Component::SafePointer<TrackerPatternPanel>(this)]{if(safe){safe->resetWholePattern();safe->navigator.grabKeyboardFocus();}},[safe=juce::Component::SafePointer<TrackerPatternPanel>(this)](const juce::String& text){if(safe){safe->navigator.grabKeyboardFocus();safe->announce(text);}});return true;
 }
 if(!m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() &&
    code==juce::KeyPress::backspaceKey){resetCurrentCell();return true;}
 if(m.isShiftDown() && !m.isCtrlDown() && !m.isAltDown()){
  if(code==juce::KeyPress::upKey){extendStepSelection(-1);return true;}
  if(code==juce::KeyPress::downKey){extendStepSelection(1);return true;}
  if(code==juce::KeyPress::pageUpKey){extendStepSelection(-5);return true;}
  if(code==juce::KeyPress::pageDownKey){extendStepSelection(5);return true;}
 }
 // Lua F1: unmodified 1/2/3 switches OP / Filter / LFO sections.
 // These are NUMBER keys, so do not call the Ctrl+letter helper here.
 // The parameter picker intentionally retains 1/2/3 for incremental search.
 if(!m.isAltDown() && !m.isCtrlDown() && !m.isShiftDown()){
  const int section=trackerShortcutSectionIndex(code,(int)k.getTextCharacter());
  if(section>=0){
   // Select the section even from Length, Repeat and Speed/Transpose.
   if(page==1)setTab(section);
   return true;
  }
 }
 // F1 quick navigation to Pattern header/repeat cells.
 // D/T cycle forward; Shift+D/T cycle backward across every repeat row.
 // These are plain letter shortcuts only: Alt+E and Ctrl combinations remain untouched.
 if(!m.isAltDown() && !m.isCtrlDown()){
  for(const char command : {'l','m','s','r','p','d','t'}){
   if(letter(command)){
    const auto target=trackerHeaderShortcut(command,m.isShiftDown(),
      currentPattern().length,currentPattern().repeat,row,cell);
    if(target.valid){
     shortcutRow=row;shortcutCell=cell;shortcutEdit=true;
     row=target.row;cell=target.cell;
     refresh(false);openSelectedValueEditor();
     if(!numeric.isVisible()){shortcutEdit=false;row=shortcutRow;cell=shortcutCell;refresh(false);announce(positionText(true));}
    }
    return true;
   }
  }
 }
 // Explicit regions and slot navigation, with a remembered step.
 if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&code>='1'&&code<='3'){
  const auto& pat=currentPattern();if(row>=0&&row<pat.length)lastRealStep=row;
  clearSelection();setCursorRegion(code-'1');if(code=='2'){logicalCell=lastLogicalCell[size_t(tab)];cell=logicalCell;}
  refresh(true);auditionCurrentStep();return true;
 }
 if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey)){
  auto& bank=processor.trackerEditPatterns();const int next=juce::jlimit(0,TrackerPatternBank::maxPatterns-1,bank.activePattern+(code==juce::KeyPress::upKey?-1:1));
  if(next!=bank.activePattern)jumpToPattern(next);return true;
 }
 
 if(m.isCtrlDown() && letter('c')){
  if(hasStepSelection()){copySelectedSteps();return true;}
  if(const auto* c=selectedCell()){
   clipboard=*c;hasClipboard=true;clipboardMode=ClipboardMode::parameter;announce("Parameter copied");
  }else announce("No parameter to copy");return true;
 }
 if(m.isCtrlDown() && letter('x')){
  if(hasStepSelection()){eraseSelectedSteps(true);return true;}
  if(const auto* c=selectedCell()){
   clipboard=*c;hasClipboard=true;clipboardMode=ClipboardMode::parameter;
   recordUndo();currentPattern().erase(row,tab,rawTrackerCell(currentPattern(),row,tab,cell));finishEdit();announce("Parameter cut");
  }else announce("No parameter to cut");return true;
 }
 if(m.isCtrlDown() && letter('v')){
  if(clipboardMode==ClipboardMode::pattern){
   recordUndo();currentPattern()=wholePatternClipboard;
   row=-1;cell=0;logicalCell=0;lastLogicalCell={0,0,0};clearSelection();finishEdit();announce("Entire Pattern pasted");return true;
  }
  if(clipboardMode==ClipboardMode::steps){
   if(row<0||row>=currentPattern().length)announce("Select a step before pasting");
   else pasteSelectedSteps();return true;
  }
  if(clipboardMode==ClipboardMode::parameter && hasClipboard && row>=0&&row<currentPattern().length){
   auto& pat=currentPattern();
   // Insert at the selected position, not after it. Use the same validated
   // message-thread operation as the parameter picker; no partial undo state.
   TrackerPattern candidate=pat;
   const auto result=pasteTrackerParameter(candidate,row,tab,rawTrackerCell(pat,row,tab,cell),clipboard);
   if(result.status==TrackerInsertStatus::inserted){
    recordUndo();pat=std::move(candidate);
    cell=visibleTrackerCell(pat,row,tab,result.index);logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;
    finishEdit();announce("Parameter pasted");
   }else if(result.status==TrackerInsertStatus::alreadyPresent){
    cell=visibleTrackerCell(pat,row,tab,result.index);logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;
    refresh(true);announce("Parameter already present");
   }else if(result.status==TrackerInsertStatus::needsArpeggiator){
    announce("Sub Note requires OP Arp Mode before this cell");
   }else if(result.status==TrackerInsertStatus::full){
    announce("Step is full, 128 cells");
   }else announce("Select a step before pasting");
  }else announce(clipboardMode==ClipboardMode::none?
                "Clipboard empty":"Select a step before pasting");return true;
 }
 if(m.isCtrlDown() && code==juce::KeyPress::leftKey && row>=0 && row<currentPattern().length){
  auto& a=currentPattern().cells(row,tab);const auto ids=visibleTrackerCells(currentPattern(),row,tab);if(cell>0&&cell<(int)ids.size()){
   recordUndo();std::swap(a[size_t(ids[size_t(cell)])],a[size_t(ids[size_t(cell-1)])]);--cell;logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;finishEdit();}return true;
 }
 if(m.isCtrlDown() && code==juce::KeyPress::rightKey && row>=0 && row<currentPattern().length){
  auto& a=currentPattern().cells(row,tab);const auto ids=visibleTrackerCells(currentPattern(),row,tab);if(cell>=0&&cell+1<(int)ids.size()){
   recordUndo();std::swap(a[size_t(ids[size_t(cell)])],a[size_t(ids[size_t(cell+1)])]);++cell;logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;finishEdit();}return true;
 }
 if(m.isAltDown()){
  // Alt+E performs numeric editing (including Pattern header and Speed rows).
  if(letter('e')){openSelectedValueEditor();return true;}
  if(code==juce::KeyPress::upKey){adjustValue(1);return true;}
  if(code==juce::KeyPress::downKey){adjustValue(-1);return true;}
  if(code==juce::KeyPress::pageUpKey){adjustValue(1,10);return true;}
  if(code==juce::KeyPress::pageDownKey){adjustValue(-1,10);return true;}
  // Requested value boundaries: Alt+Home = maximum, Alt+End = minimum.
  if(code==juce::KeyPress::homeKey){setCurrentValueExtreme(true);return true;}
  if(code==juce::KeyPress::endKey){setCurrentValueExtreme(false);return true;}
 }
 if(code==juce::KeyPress::deleteKey && m.isCtrlDown() && m.isShiftDown() && !m.isAltDown()){
  clearCurrentSection();return true;
 }
 if(code==juce::KeyPress::deleteKey && m.isCtrlDown() && !m.isAltDown()){
  resetCurrentStep();return true;
 }
 if(code==juce::KeyPress::deleteKey && hasStepSelection() && !m.isCtrlDown() && !m.isAltDown()){
  eraseSelectedSteps(false);return true;
 }
 if(code==juce::KeyPress::deleteKey && row>=0 && row<currentPattern().length){
  if(visibleTrackerCells(currentPattern(),row,tab).empty())return true;
  recordUndo();currentPattern().erase(row,tab,rawTrackerCell(currentPattern(),row,tab,cell));finishEdit();return true;
 }
 if(code==juce::KeyPress::upKey){changeRow(-1);return true;}
 if(code==juce::KeyPress::downKey){changeRow(1);return true;}
 if(code==juce::KeyPress::pageUpKey){changeRow(-5);return true;}
 if(code==juce::KeyPress::pageDownKey){changeRow(5);return true;}
 if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){
  clearSelection();const int next=juce::jlimit(0,juce::jmax(0,navigator.getNumItems()-1),cell+(code==juce::KeyPress::leftKey?-1:1));
  if(next!=cell || (row>=0 && row<currentPattern().length && logicalCell!=next)){
   cell=next;if(row>=0 && row<currentPattern().length){logicalCell=cell;lastLogicalCell[(size_t)tab]=logicalCell;}refresh(false);announce(positionText(false,false));}
  return true;
 }
 // Ctrl+Home/End no longer change tracker regions; Ctrl+Up/Down do.
 if(m.isCtrlDown() && !m.isAltDown() &&
    (code==juce::KeyPress::homeKey || code==juce::KeyPress::endKey))return true;
 // Plain Home/End move only to the beginning/end of the CURRENT region.
 // Header stays put, Step range is 0..Length-1, footer is Repeat..last
 // Transpose. Preserve each OP/Filter/LFO logical column between steps.
 if(!m.isCtrlDown() && !m.isAltDown() && !m.isShiftDown() &&
    (code==juce::KeyPress::homeKey || code==juce::KeyPress::endKey)){
  const auto& pat=currentPattern();
  const auto target=trackerF1AreaEdge(row,cell,pat.length,pat.repeat,
                                    code==juce::KeyPress::endKey);
  if(target.row!=row || target.cell!=cell){
   clearSelection();row=target.row;cell=target.cell;
   if(row>=0 && row<pat.length)lastRealStep=row;
   refresh(true);auditionCurrentStep();
  }
  return true;
 }
 return true; // All keys are owned by Alt+Q; never leak into REAPER shortcuts.
}

void TrackerPatternPanel::setStepRecording(bool enable){
 if(enable && !stepRecording){
  BiscotProcessor::TrackerRecordedMidiEvent ignored;
  while(processor.popTrackerRecordedMidi(ignored)){}
  recordingNextStep=juce::jlimit(0,currentPattern().length-1,lastRealStep);
 }
 stepRecording=enable;recordSustainDown=false;
 processor.trackerStepRecording.store(enable,std::memory_order_release);
 if(enable){processor.requestTrackerStop();if(processor.trackerNativeMode)processor.stopNativeTracker();}
}
void TrackerPatternPanel::acceptPortableMidiNote(int note){
 if(!isShowing()||!navigator.hasKeyboardFocus(true)||page!=1||frameEditor||numeric.isVisible()||juce::Component::getCurrentlyModalComponent())return;
 if(row<0||row>=currentPattern().length)return;
 if(stepRecording){recordMidiStep(note,false);return;}
 auto& pat=currentPattern();if(trackerStepPoly(pat.view(row,0)))return;
 recordUndo();if(trackerRecordStep(pat,row,note,false)){tab=0;cell=0;auto& cs=pat.cells(row,0);for(size_t i=0;i<cs.size();++i)if(cs[i].id==1){cell=int(i);break;}logicalCell=cell;lastLogicalCell[0]=cell;finishEdit();}
}
void TrackerPatternPanel::recordMidiStep(int midiNote,bool pause){
 if(!stepRecording || page!=1 || row<0 || row>=currentPattern().length)return;
 auto& pat=currentPattern();
 if(trackerStepPoly(pat.view(row,0))){announce("Polyphonic step: edit Note 1, Note 2 or Note 3 manually");return;}
 recordUndo();
 // Lua fills skipped recording positions with Pause if the user moves the cursor ahead.
 for(int st=recordingNextStep;st<row;++st)trackerRecordStep(pat,st,0,true);
 trackerRecordStep(pat,row,midiNote,pause);
 auto& cells=pat.cells(row,0);
 const int id=pause?6:1;
 tab=0;logicalCell=0;lastLogicalCell[0]=0;
 for(int i=0;i<(int)cells.size();++i)if(cells[(size_t)i].id==id){cell=i;logicalCell=i;lastLogicalCell[0]=i;break;}
 const int recorded=row;recordingNextStep=row+1;
 if(row+1<pat.length){++row;lastRealStep=row;}
 else setStepRecording(false);
 processor.commitTrackerState();refresh(true);
 if(processor.trackerNativeMode){if(!pause)processor.startNativeTracker(true,recorded,1);else processor.stopNativeTracker();}
 if(!stepRecording)announce("Step Recording completed at step "+juce::String(recorded));
}
void TrackerPatternPanel::timerCallback(){
 if(frameEditor)return;
 if(processor.trackerNativeMode){monitor.poll();if(processor.nativeTrackerSeekFailed.exchange(false))announce("C64 seek failed");}
 BiscotProcessor::TrackerRecordedMidiEvent event;
 int count=0;
 while(count++<128 && processor.popTrackerRecordedMidi(event)){
  if(!stepRecording)continue;
  if(event.type==2){recordSustainDown=false;continue;}
  if(event.type==1){if(!recordSustainDown){recordSustainDown=true;recordMidiStep(0,true);}continue;}
  if(event.type==0)recordMidiStep(event.note,false);
 }
}
}

namespace biscot {
int TrackerPatternPanel::cursorRegion() const {
 if(row<0)return 0;
 if(row<currentPattern().length)return 1;
 return row==currentPattern().length?2:3;
}
void TrackerPatternPanel::setCursorRegion(int region){
 if(page!=1)page=1;
 if(region==0)row=-1;
 else if(region==1)row=juce::jlimit(0,currentPattern().length-1,lastRealStep);
 else if(region==2)row=currentPattern().length;
 else row=currentPattern().length+1;
 cell=region==1?lastLogicalCell[size_t(tab)]:0;if(region==1)logicalCell=cell;refresh(false);
}

int TrackerPatternPanel::framePlayableLength() const{
 const auto& p=currentPattern();const double speed=p.repeatSpeeds.empty()?1.:p.repeatSpeeds[0];
 return c64tracker::frameCountForStep(processor.trackerNativeConfig.stepFrames(),speed);
}
int TrackerPatternPanel::frameEditorLength() const{
 const auto& p=currentPattern();const int playable=framePlayableLength();
 const auto it=p.steps.find(row);return it==p.steps.end()||it->second.frames.empty()?playable:std::max(playable,it->second.frames.rbegin()->first+1);
}
const std::vector<TrackerCell>& TrackerPatternPanel::frameCells() const{
 static const std::vector<TrackerCell> empty;
 const auto& p=currentPattern();const auto st=p.steps.find(row);if(st==p.steps.end())return empty;
 const auto it=st->second.frames.find(frameRow);return it==st->second.frames.end()?empty:it->second;
}
juce::String TrackerPatternPanel::frameCellText(const TrackerCell& c)const{
 using namespace c64tracker;const auto* d=frameParameter(c.id);if(!d)return "Unknown";
 juce::String value;
 if(c.id==frameFilterEnable)value=juce::String(trackerCellValue(3058,c.value));
 else if(c.id==framePitchMode)value=c.value>.5?"Absolute":"Relative";
 else if(c.id==frameWave){const char* waves[]={"Triangle","Saw","Pulse","Noise","Triangle Saw","Triangle Pulse","Saw Pulse","Triangle Saw Pulse","Off"};value=waves[std::clamp(int(c.value),0,8)];}
 else if(c.id==frameGate||c.id==frameTest||c.id==frameSync||c.id==frameRing)value=c.value>.5?"On":"Off";
 else value=juce::String(c.value,0);
 return juce::String(d->name)+", "+value;
}
juce::String TrackerPatternPanel::framePosition(bool full)const{
 using namespace c64tracker;
 if(framePicker){const auto& d=frameParams[size_t(std::clamp(frameParam,0,int(frameParams.size())-1))];return juce::String(std::any_of(frameCells().begin(),frameCells().end(),[&](auto c){return c.id==d.id;})?"Set, ":"")+d.name;}
 const auto& cells=frameCells();
 return (full?"Frame "+juce::String(frameRow)+(frameRow>=framePlayableLength()?" outside step duration. ":". "):juce::String{})+(cells.empty()?juce::String("empty"):frameCellText(cells[size_t(std::clamp(frameCell,0,int(cells.size())-1))]));
}
void TrackerPatternPanel::openFrameEditor(){
 if(page!=1||row<0||row>=currentPattern().length){announce("Select a Table step");return;}
 if(trackerStepPoly(currentPattern().view(row,0))){announce("Frame Editor requires a monophonic step");return;}
 processor.stopNativeTracker();setStepRecording(false);frameEditor=true;framePicker=false;frameFullStepPreview=false;frameRow=frameCell=frameParam=0;clearSelection();
 navigator.setName("Frame Editor");refreshFrameEditor(false);navigator.grabKeyboardFocus();
 announce("SID "+juce::String(int(processor.trackerNativeChip+1))+". Frame Editor. Table "+juce::String(processor.trackerEditPatterns().activePattern)+", step "+juce::String(row)+", "+juce::String(framePlayableLength())+" playable frames. "+framePosition());auditionFrame();
}
void TrackerPatternPanel::closeFrameEditor(){
 processor.stopNativeTracker();frameEditor=framePicker=false;numeric.setVisible(false);navigator.setName("Tracker Grid");refresh(false);navigator.grabKeyboardFocus();announce(positionText(true));
}
void TrackerPatternPanel::refreshFrameEditor(bool speak){
 using namespace c64tracker;
 frameRow=std::clamp(frameRow,0,frameEditorLength()-1);
 if(onWorkspaceTitle&&isShowing())onWorkspaceTitle("Tracker - SID Table "+juce::String(processor.trackerEditPatterns().activePattern)+" - Frame Editor");
 const auto& cells=frameCells();refreshing=true;navigator.clear(juce::dontSendNotification);
 header.setText("Frame Editor - Table "+juce::String(processor.trackerEditPatterns().activePattern)+", step "+juce::String(row)+", frame "+juce::String(frameRow),juce::dontSendNotification);
 help.setText("Up/Down: frame and micro audition | Home/End: first/last frame | Left/Right: parameter | Ctrl+C/X/V: parameter | Ctrl+Shift+C/X/V: frame | Enter: edit | Alt+Enter: searchable picker | Space: audition step | Esc: return",juce::dontSendNotification);
 if(framePicker){for(int i=0;i<int(frameParams.size());++i){const auto& d=frameParams[size_t(i)];const bool exists=std::any_of(cells.begin(),cells.end(),[&](auto c){return c.id==d.id;});navigator.addItem(juce::String(exists?"Set, ":"")+d.name,i+1);}frameParam=std::clamp(frameParam,0,int(frameParams.size())-1);navigator.setSelectedId(frameParam+1,juce::dontSendNotification);}
 else {for(int i=0;i<int(cells.size());++i)navigator.addItem(frameCellText(cells[size_t(i)]),i+1);if(cells.empty())navigator.addItem("Frame "+juce::String(frameRow)+", empty",1);frameCell=std::clamp(frameCell,0,std::max(0,int(cells.size())-1));navigator.setSelectedId(frameCell+1,juce::dontSendNotification);}
 refreshing=false;if(speak)announce(framePosition());
}
void TrackerPatternPanel::auditionFrame(){
 if(!frameEditor||framePicker)return;
 if(frameRow>=framePlayableLength()){processor.stopNativeTrackerAudition();frameFullStepPreview=false;return;}
 frameFullStepPreview=false;
 const auto msg=processor.startNativeTracker(true,row,1,0,false,true,frameRow);
 if(msg.isNotEmpty())announce(msg);
}
void TrackerPatternPanel::changeFrameValue(double value){
 if(!std::isfinite(value)||frameCells().empty())return;
 auto& cells=currentPattern().steps[row].frames[frameRow];if(frameCell<0||frameCell>=int(cells.size()))return;
 auto& c=cells[size_t(frameCell)];const auto* def=c64tracker::frameParameter(c.id);if(!def)return;
 const auto next=c64tracker::clampFrameValue(*def,value);if(c.value==next)return;
 recordUndo();c.value=next;processor.commitTrackerState();refreshFrameEditor(false);announce(framePosition(false).fromFirstOccurrenceOf(", ",false,false));auditionFrame();
}
bool TrackerPatternPanel::handleFrameEditor(const juce::KeyPress& input,bool editing){
 using namespace c64tracker;const auto m=input.getModifiers();const int k=input.getKeyCode();const bool ctrl=m.isCtrlDown(),alt=m.isAltDown(),shift=m.isShiftDown();
 const auto letter=[&](char c){return trackerShortcutLetterMatches(k,int(input.getTextCharacter()),c,ctrl);};
 if(editing){
  if(!frameCells().empty()){const auto c=frameCells()[size_t(frameCell)];if(auto* d=frameParameter(c.id))
   if(handleTrackerNumericKeys(numeric,input,c.value,d->min,d->max,d->step,jumpSizes[size_t(jumpIndex)]))return true;}
  if(k==juce::KeyPress::escapeKey){numeric.setVisible(false);navigator.grabKeyboardFocus();announce(framePosition());return true;}
  if(k==juce::KeyPress::returnKey){double v;if(!parseTrackerManualNumeric(numeric.getText().trim().toStdString(),v)){announceToActiveScreenReader(numeric,"Invalid number");return true;}numeric.setVisible(false);navigator.grabKeyboardFocus();changeFrameValue(v);return true;}return false;}
 if(k==juce::KeyPress::escapeKey){if(framePicker){framePicker=false;parameterSearch.reset();refreshFrameEditor(true);}else closeFrameEditor();return true;}
 if(k==juce::KeyPress::returnKey&&ctrl&&alt&&!shift){closeFrameEditor();return true;}
 if(shortcuts::isHostUndoKey(input)){auto& from=shift?redo[undoSlot()]:undo[undoSlot()];auto& to=shift?undo[undoSlot()]:redo[undoSlot()];if(!from.empty()){if(to.size()>=128)to.erase(to.begin());to.push_back(currentPattern());currentPattern()=std::move(from.back());from.pop_back();processor.commitTrackerState();refreshFrameEditor(true);auditionFrame();}return true;}
 if(framePicker){
  const int count=int(frameParams.size());
  if(biscotParameterSearchCharacter(input)==0)parameterSearch.reset();
  if(ctrl&&(k==juce::KeyPress::leftKey||k==juce::KeyPress::rightKey)){paramHeight=std::clamp(paramHeight+(k==juce::KeyPress::leftKey?-1:1),1,100);announce("Grid "+juce::String(paramHeight));return true;}
  int next=frameParam;
  if(k==juce::KeyPress::homeKey)next=ctrl?0:frameParam-frameParam%paramHeight;
  else if(k==juce::KeyPress::endKey)next=ctrl?count-1:std::min(count-1,frameParam+paramHeight-1-frameParam%paramHeight);
  else if(k==juce::KeyPress::upKey)next--;
  else if(k==juce::KeyPress::downKey)next++;
  else if(k==juce::KeyPress::leftKey)next-=paramHeight;
  else if(k==juce::KeyPress::rightKey)next+=paramHeight;
  else if(k==juce::KeyPress::pageUpKey)next-=5;
  else if(k==juce::KeyPress::pageDownKey)next+=5;
  else if(const auto ch=biscotParameterSearchCharacter(input);ch!=0){
   const int found=parameterSearch.next(wchar_t(ch),frameParam,count,shift?-1:1,juce::Time::getMillisecondCounter(),[](int idx){return std::wstring(juce::String(frameParams[size_t(idx)].name).toWideCharPointer());});
   if(found>=0)next=found;
  }
  next=std::clamp(next,0,count-1);if(next!=frameParam){frameParam=next;refreshFrameEditor(true);return true;}
  if(k==juce::KeyPress::returnKey&&!alt){const auto& d=frameParams[size_t(frameParam)];const auto& old=frameCells();auto it=std::find_if(old.begin(),old.end(),[&](auto c){return c.id==d.id;});if(it==old.end()){recordUndo();auto& cells=currentPattern().steps[row].frames[frameRow];cells.push_back({d.id,d.initial});frameCell=int(cells.size())-1;processor.commitTrackerState();}else frameCell=int(it-old.begin());framePicker=ctrl;parameterSearch.reset();refreshFrameEditor(true);if(!framePicker)auditionFrame();return true;}
  return true;
 }
 if(k==juce::KeyPress::returnKey&&alt&&!ctrl){framePicker=true;parameterSearch.reset();refreshFrameEditor(true);return true;}
 if(k==juce::KeyPress::returnKey&&!ctrl&&!alt){if(frameCells().empty()){announce("Empty frame. Press Alt Enter to add a parameter");return true;}const auto c=frameCells()[size_t(frameCell)];openNumericEditor(NumericPurpose::value,frameParameter(c.id)->name,juce::String(c.value,4));return true;}
 if(k==juce::KeyPress::spaceKey&&!ctrl&&!alt){if(processor.nativeTrackerAuditionPlaying()&&frameFullStepPreview){processor.stopNativeTrackerAudition();frameFullStepPreview=false;return true;}frameFullStepPreview=true;const auto msg=processor.startNativeTracker(true,row,1,0,false,true);if(msg.isNotEmpty())announce(msg);return true;}
 if(ctrl&&!alt&&(letter('c')||letter('v')||letter('x'))){
  const bool paste=letter('v'),cut=letter('x');
  if(!paste){frameWholeClipboard=shift;if(shift){frameClipboard=frameCells();announce(cut?"Frame cut":"Frame copied");}
   else{if(frameCells().empty()){announce("Empty frame");return true;}frameParameterClipboard=frameCells()[size_t(frameCell)];announce(cut?"Parameter cut":"Parameter copied");}}
  if(paste||cut){
   if(paste&&!shift&&!frameParameterClipboard){announce("Parameter clipboard empty");return true;}
   if(paste&&shift&&!frameWholeClipboard){announce("Frame clipboard empty");return true;}
   recordUndo();auto& frames=currentPattern().steps[row].frames;
   if(shift){if(cut||frameClipboard.empty())frames.erase(frameRow);else frames[frameRow]=frameClipboard;}
   else if(cut){auto& cells=frames[frameRow];cells.erase(cells.begin()+frameCell);if(cells.empty())frames.erase(frameRow);}
   else{auto& cells=frames[frameRow];auto it=std::find_if(cells.begin(),cells.end(),[&](auto c){return c.id==frameParameterClipboard->id;});
    if(it==cells.end()){auto pos=cells.begin()+std::min(size_t(frameCell+1),cells.size());it=cells.insert(pos,*frameParameterClipboard);}else *it=*frameParameterClipboard;frameCell=int(it-cells.begin());}
   processor.commitTrackerState();refreshFrameEditor(true);auditionFrame();
  }return true;
 }
 if(alt&&!ctrl&&(k==juce::KeyPress::leftKey||k==juce::KeyPress::rightKey)){int next=std::clamp(jumpIndex+(k==juce::KeyPress::leftKey?-1:1),0,int(jumpSizes.size())-1);if(next!=jumpIndex){jumpIndex=next;announce("Increment "+juce::String(jumpSizes[size_t(jumpIndex)]));}return true;}
 if(alt&&!ctrl&&(k==juce::KeyPress::upKey||k==juce::KeyPress::downKey||k==juce::KeyPress::pageUpKey||k==juce::KeyPress::pageDownKey)){if(!frameCells().empty()){auto c=frameCells()[size_t(frameCell)];auto* d=frameParameter(c.id);changeFrameValue(c.value+d->step*jumpSizes[size_t(jumpIndex)]*((k==juce::KeyPress::upKey)?1:k==juce::KeyPress::downKey?-1:k==juce::KeyPress::pageUpKey?5:-5));}return true;}
 if(ctrl&&!alt&&(k==juce::KeyPress::leftKey||k==juce::KeyPress::rightKey)){const int next=frameCell+(k==juce::KeyPress::leftKey?-1:1);if(next>=0&&next<int(frameCells().size())){recordUndo();auto& cells=currentPattern().steps[row].frames[frameRow];std::swap(cells[size_t(frameCell)],cells[size_t(next)]);frameCell=next;processor.commitTrackerState();refreshFrameEditor(false);announce(framePosition(false));auditionFrame();}return true;}
 if(!ctrl&&!alt&&k==juce::KeyPress::backspaceKey){if(!frameCells().empty())changeFrameValue(frameParameter(frameCells()[size_t(frameCell)].id)->initial);return true;}
 if(!ctrl&&!alt&&k==juce::KeyPress::deleteKey){if(!frameCells().empty()){recordUndo();auto& frames=currentPattern().steps[row].frames;auto& cells=frames[frameRow];cells.erase(cells.begin()+frameCell);if(cells.empty())frames.erase(frameRow);processor.commitTrackerState();refreshFrameEditor(true);auditionFrame();}return true;}
 if(!alt&&(k==juce::KeyPress::homeKey||k==juce::KeyPress::endKey)){const int next=k==juce::KeyPress::homeKey?0:frameEditorLength()-1;if(next!=frameRow){frameRow=next;refreshFrameEditor(true);auditionFrame();}return true;}
 if(!ctrl&&!alt&&(k==juce::KeyPress::upKey||k==juce::KeyPress::downKey||k==juce::KeyPress::pageUpKey||k==juce::KeyPress::pageDownKey)){int next=std::clamp(frameRow+(k==juce::KeyPress::upKey?-1:k==juce::KeyPress::downKey?1:k==juce::KeyPress::pageUpKey?-5:5),0,frameEditorLength()-1);if(next!=frameRow){frameRow=next;refreshFrameEditor(true);auditionFrame();}return true;}
 if(!ctrl&&!alt&&(k==juce::KeyPress::leftKey||k==juce::KeyPress::rightKey)){int next=std::clamp(frameCell+(k==juce::KeyPress::leftKey?-1:1),0,std::max(0,int(frameCells().size())-1));if(next!=frameCell){frameCell=next;refreshFrameEditor(false);announce(framePosition(false));}return true;}
 if(k==juce::KeyPress::tabKey){announce(framePosition());return true;}
 return true;
}

}
