#include "TrackerC64TempoDialog.h"
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackerSongPanel.h"
#include "EditorKeyboardBoundary.h"
#include "TrackerC64SongOrderDialog.h"
#include "TrackerResetConfirmation.h"
#include "SidChipSelector.h"
#include "ScreenReaderAnnouncer.h"
#include "TrackerNumericEditorKeys.h"
#include "TrackerShortcutKey.h"
#include "TrackerSongPackage.h"
#include "TrackerCellPresentation.h"
#include "ParameterSearchKey.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace biscot {
namespace {
const juce::Colour fg(0xffe5edf6),bg(0xff171b26);
juce::String number(double d){return juce::String(d,3).trimCharactersAtEnd("0").trimCharactersAtEnd(".");}
juce::String midiLabel(int n){
 if(n<0)return "Off";
 static const char* names[]{"C","C sharp","D","D sharp","E","F","F sharp","G","G sharp","A","A sharp","B"};
 return juce::String(n)+" "+names[n%12]+" "+juce::String(n/12-1);
}
}
TrackerSongPanel::TrackerSongPanel(BiscotProcessor& p):navigator(*this),numeric(*this),processor(p),monitor(p){
 menus.names={"File","Edit","Pattern / Song","Playback","Project","View","Help"};
 menus.entries=[this](int group){
  CommandMenus::Items out;const auto& keys=shortcutSettings?*shortcutSettings:defaultShortcuts;
  if(group==0&&processor.trackerNativeMode)return nativeTrackerFileItems(keys,false,
#if defined(BISCOT_PORTABLE_PLAYER)
   true
#else
   false
#endif
  );
  for(size_t i=0;i<shortcuts::definitions.size();++i){const auto& d=shortcuts::definitions[i];if(d.original==shortcuts::disabledChord||!shortcuts::scopesOverlap(shortcuts::commandScope(i),shortcuts::songScope))continue;
   const std::string_view commandId(d.id);
   if(orderMode&&(commandId=="songKeyRegionRepeat"||commandId=="songKeySlotPrev"||commandId=="songKeySlotNext"||commandId=="songKeyRepeatAlias"||commandId=="songKeyMidi"||commandId=="songKeySection4"))continue;
#if defined(BISCOT_PORTABLE_PLAYER)
   if(std::string_view(d.id)=="songKeyMidi")continue;
#endif
   if(trackerMenuCategory(d.id,juce::String(d.name))==group){auto item=CommandMenus::command(int(i),keys);out.push_back(std::move(item));}}
  if(group==0){out.push_back({10001,"Edit Shortcuts",{}});out.push_back({10005,"Save Shortcuts",{}});out.push_back({10006,"Load Shortcuts",{}});if(onMenuExport)out.push_back({10002,"Export SID / PRG",{}});}
  if(group==4&&processor.trackerNativeMode){out.push_back({10003,"New C64 Project","Ctrl+Alt+Shift+I"});out.push_back({10020,"Project Properties","Ctrl+Alt+Shift+P"});out.push_back({10021,"Project BPM",{}});out.push_back({10022,"Pattern timing",{}});}
#if defined(BISCOT_PORTABLE_PLAYER)
  if(group==4&&onMidiDevice)out.push_back({10004,"MIDI note input",{}});
#endif
  return out;
 };
 menus.dismissed=[this]{
  if(!isShowing())return;restoreNativeFocus();
  if(!hasKeyboardFocus(true))juce::Timer::callAfterDelay(100,[safe=juce::Component::SafePointer<TrackerSongPanel>(this)]{if(safe&&safe->isShowing()&&!safe->hasKeyboardFocus(true))safe->restoreNativeFocus();});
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
   if(id==10015){if(onOpenFragment){int slot=-1;if(realStep())if(const auto* entry=song().findStep(lane,row);entry&&entry->contains(24)&&entry->values[24]>=0)slot=int(entry->values[24]);onOpenFragment(slot);}return;}
   if(onNativeFileAction)onNativeFileAction(id);
   return;
  }
  if(id<=0||size_t(id)>shortcuts::definitions.size())return;
  menuDispatch=true;handle(shortcuts::toKey(shortcuts::definitions[size_t(id-1)].original),false);menuDispatch=false;
 };
 addAndMakeVisible(menus);

 setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
 setWantsKeyboardFocus(true);
 title.setText("Biscot1 Tracker - F2 Song",juce::dontSendNotification);
 help.setText("F1 Pattern | 1/2/3: Operator | Ctrl+1/2/3: regions | Ctrl+Up/Down: Pattern | Alt+Enter: parameters | Enter: edit | Tab: position | Ctrl+Alt+Shift+I: New C64 project | Esc: exit",juce::dontSendNotification);
 for(auto* l:{&title,&help}){l->setAccessible(false);l->setColour(juce::Label::textColourId,fg);addAndMakeVisible(*l);}
 navigator.setName("Song Grid");navigator.setWantsKeyboardFocus(true);navigator.setEditableText(false);
 navigator.setExplicitFocusOrder(1);
 navigator.onChange=[this]{
  if(refreshing||navigator.getSelectedId()<=0)return;
  if(orderMode){if(orderPicker)orderPickerIndex=navigator.getSelectedId()-1;else orderCell=navigator.getSelectedId()-1;announce(orderText(false));return;}
  if(picker){const int next=navigator.getSelectedId()-1;if(next==pickerIndex)return;pickerIndex=next;announce(positionText());}
  else {const int next=navigator.getSelectedId()-1;if(next==cell)return;cell=next;
   if(realStep())logicalCell=cell;
   announce(positionText(false,false));}
 };
 addAndMakeVisible(monitor);monitor.setVisible(false);monitor.configuredSettings=&shortcutSettings;monitor.shortcutScope=shortcuts::songScope;
 monitor.onSection=[this](int section){navigator.grabKeyboardFocus();changeLane(section);};
 addAndMakeVisible(navigator);
 numeric.setName("Song numeric edit");numeric.setMultiLine(false);numeric.setWantsKeyboardFocus(true);
 numeric.setExplicitFocusOrder(2);addAndMakeVisible(numeric);numeric.setVisible(false);
 readCursor();refresh();
}
std::unique_ptr<juce::AccessibilityHandler> TrackerSongPanel::createAccessibilityHandler(){
 return createIgnoredAccessibilityHandler(*this);
}
void TrackerSongPanel::paint(juce::Graphics& g){g.fillAll(bg);g.setColour(fg);g.drawRect(getLocalBounds(),1);}
void TrackerSongPanel::resized(){
 auto b=getLocalBounds().reduced(22);menus.setBounds(b.removeFromTop(26));
 title.setBounds(b.removeFromTop(35));if(processor.trackerNativeMode)monitor.setBounds(b.removeFromTop(30));help.setBounds(b.removeFromBottom(34));
 b.removeFromTop(10);navigator.setBounds(b.removeFromTop(34));b.removeFromTop(12);
 numeric.setBounds(b.removeFromTop(34));
}
void TrackerSongPanel::announce(const juce::String& t){announceToActiveScreenReader(navigator,t);}
void TrackerSongPanel::timerCallback(){
 if(processor.trackerNativeMode){monitor.poll();if(processor.nativeTrackerSeekFailed.exchange(false))announce("C64 seek failed");}
 if(processor.trackerNativeMode)return;
 // Stop is handled by the audio thread at a later block. Do not let an
 // in-flight Song End position overwrite the cursor restored by Space Stop.
 if(awaitingManualStop){
  if(processor.songPlaybackStatus.load(std::memory_order_relaxed)!=1)
   awaitingManualStop=false;
  return;
 }
 if(processor.songPlaybackStatus.load(std::memory_order_relaxed)!=1){
  lastObservedPlayingSong=-1;return;
 }
 followPlayingSong(true);
}
// Follow Song End transitions even if the timer has not fired before Space.
// Do not start a Song, and do not change the transport owned by REAPER.
void TrackerSongPanel::followPlayingSong(bool speak){
 const int playing=processor.playingSongNumber();
 if(playing<0||playing>=TrackerSongBank::maxSongs)return;
 if(playing!=processor.trackerEditSongs().activeSong){
  processor.trackerEditSongs().activeSong=playing;
  processor.trackerEditSongs().at(playing);
  processor.commitSongState();
  picker=false;search.reset();clearSelection();
  if(lane==3)lane=lastOperatorLane;
  if(lane<3)row=juce::jlimit(0,length()-1,row);
  refresh(false);
  if(speak)announce("Song "+juce::String(playing)+" started. "+positionText());
 }
 lastObservedPlayingSong=playing;
}
void TrackerSongPanel::rememberManualPlayOrigin(){
 manualPlayOrigin.song=processor.trackerEditSongs().activeSong;
 manualPlayOrigin.lane=lane;
 manualPlayOrigin.row=row;
 manualPlayOrigin.cell=cell;
 manualPlayOrigin.logicalCell=logicalCell;
 manualPlayOrigin.lastOperatorLane=lastOperatorLane;
 manualPlayOrigin.lastStep=lastStep;
 manualPlayOriginValid=true;
 awaitingManualStop=false;
}
void TrackerSongPanel::restoreManualPlayOrigin(){
 if(!manualPlayOriginValid)return;
 processor.trackerEditSongs().activeSong=manualPlayOrigin.song;
 processor.trackerEditSongs().at(manualPlayOrigin.song);
 lane=manualPlayOrigin.lane;
 row=manualPlayOrigin.row;
 cell=manualPlayOrigin.cell;
 logicalCell=manualPlayOrigin.logicalCell;
 lastOperatorLane=manualPlayOrigin.lastOperatorLane;
 lastStep=manualPlayOrigin.lastStep;
 picker=false;
 search.reset();
 clearSelection();
 lastObservedPlayingSong=-1;
 manualPlayOriginValid=false;
 awaitingManualStop=true;
 processor.commitSongState();
 refresh(false);
}
void TrackerSongPanel::close(bool preserveSongTransport){
 orderPicker=false;processor.clearNativeTrackerMonitorMix();
 if(processor.trackerNativeMode&&!(preserveSongTransport&&processor.nativeTrackerSongMode))processor.stopNativeTracker();stopTimer();processor.requestSongStop();manualPlayOriginValid=false;awaitingManualStop=false;setVisible(false);}
void TrackerSongPanel::open(){
 if(processor.trackerNativeMode)processor.setNativeTrackerPlaybackMode(false);
 orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();
 monitor.setVisible(processor.trackerNativeMode);resized();
 if(!(processor.trackerNativeMode&&processor.nativeTrackerSongMode))processor.commitSongState();
 picker=false;search.reset();clearSelection();numeric.setVisible(false);refresh(false);setVisible(true);toFront(false);if(onWorkspaceTitle)onWorkspaceTitle("Tracker - Pattern "+juce::String(processor.trackerEditSongs().activeSong));
 lastObservedPlayingSong=processor.songPlaybackStatus.load(std::memory_order_relaxed)==1?processor.playingSongNumber():-1;
 manualPlayOriginValid=false;awaitingManualStop=false;
 startTimerHz(12);
 juce::Component::SafePointer<TrackerSongPanel> safe(this);
 juce::MessageManager::callAsync([safe]{if(safe!=nullptr&&safe->isShowing()){
  safe->navigator.grabKeyboardFocus();if(safe->navigator.hasKeyboardFocus(false))if(auto* handler=safe->navigator.getAccessibilityHandler())handler->grabFocus();safe->announce((safe->onWorkspaceTitle?juce::String{}:juce::String("Tracker. ")) + (safe->orderMode?safe->orderText():safe->positionText(true)));}});
}
void TrackerSongPanel::openOrder(){
 if(!processor.trackerNativeMode||!processor.trackerNativeConfig.fixedPatternGrid){announce("Song order requires the C64 Pattern grid");return;}
 const bool opening=!isVisible();if(opening)open();
 if(!orderMode){orderPicker=false;processor.clearNativeTrackerMonitorMix();processor.setNativeTrackerPlaybackMode(true);}
 orderMode=true;orderPicker=false;orderLengthShortcut=false;orderJump=false;orderSelection=-1;picker=false;numeric.setVisible(false);clearSelection();
 const auto& cfg=processor.trackerNativeConfig;
 if(cfg.songOrder.empty()){
  try{const auto plan=c64tracker::planArrangement(cfg,processor.trackerEditSongs(),processor.trackerEditSongs().activeSong);
   std::vector<c64tracker::SongOrderEntry> entries;
   for(size_t i=0;i<plan.songs.size();++i)entries.push_back({plan.songs[i],plan.repeats[i]});
   if(!entries.empty()&&plan.loopSection>=0){entries.back().loopTarget=plan.loopSection;entries.back().loopCount=0;}
   commitOrder(std::move(entries),false);
  }catch(const std::exception& e){announce(juce::String(e.what()));orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();return;}
 }else if(cfg.songOrderLoop>=0){
  auto entries=cfg.songOrder;entries.back().loopTarget=cfg.songOrderLoop;entries.back().loopCount=0;commitOrder(std::move(entries),false);
 }
 refreshOrder(false);processor.warmNativeTrackerSong();
 if(orderRow>=0&&processor.nativeTrackerOrderRow!=orderRow){
  if(processor.nativeTrackerPlaying()){processor.nativeTrackerOrderRow=orderRow;processor.nativeTrackerAnchorSeconds=-1.;}
  else {const auto msg=processor.followNativeTrackerOrderStep(orderRow);if(msg.isNotEmpty())announce(msg);}
 }
 if(!opening){navigator.grabKeyboardFocus();announce("Song. "+orderText());}
}
std::vector<int> TrackerSongPanel::orderFields()const{
 using namespace c64tracker;
 const auto& es=processor.trackerNativeConfig.songOrder;
 if(orderRow<0||size_t(orderRow)>=es.size())return {0,1};
 const auto& e=es[size_t(orderRow)];auto fields=e.fields();
 std::set<int> used;for(unsigned c=0;c<(processor.trackerNativeConfig.dual?2u:1u);++c)
  for(int id:orderUsedTables(processor.trackerNativeSongs[c].find(e.pattern),c))used.insert(id);
 fields.erase(std::remove_if(fields.begin(),fields.end(),[&](int f){return (isOrderTableField(f)&&!used.count(orderGroup(f)))||(isOrderOperatorField(f)&&unsigned((f-orderOperatorBase)/4)>=(processor.trackerNativeConfig.dual?6u:3u));}),fields.end());
 return fields;
}
int TrackerSongPanel::orderField(int col)const{
 if(refreshing&&!orderRefreshFields.empty())return orderRefreshFields[size_t(std::clamp(col,0,int(orderRefreshFields.size())-1))];
 const auto fields=orderFields();return fields[size_t(std::clamp(col,0,int(fields.size())-1))];
}
int TrackerSongPanel::orderColumn(int field)const{
 const auto fields=orderFields();const auto it=std::find(fields.begin(),fields.end(),field);
 return it==fields.end()?0:int(it-fields.begin());
}
int TrackerSongPanel::orderPatternSteps(const c64tracker::SongOrderEntry& e)const{
 return c64tracker::orderPatternSteps({processor.trackerNativeSongs[0].find(e.pattern),processor.trackerNativeSongs[1].find(e.pattern)},processor.trackerNativeConfig.dual?2u:1u);
}
int TrackerSongPanel::orderOperatorSteps(const c64tracker::SongOrderEntry& e,unsigned voice)const{
 const auto* source=processor.trackerNativeSongs[voice/3].find(e.pattern);
 return source?std::max(1,source->laneLengths[voice%3]*source->laneRepeats[voice%3]):1;
}
int TrackerSongPanel::orderCurveSteps(const c64tracker::SongOrderEntry& e)const{
 const auto [first,last]=e.range(orderPatternSteps(e));return std::min(c64tracker::maxOrderPatternSteps,(last-first+1)*int(e.repeat));
}
std::vector<int> TrackerSongPanel::orderPickerGroups()const{
 using namespace c64tracker;std::vector<int> result;
 const auto& es=processor.trackerNativeConfig.songOrder;if(orderRow<0||size_t(orderRow)>=es.size())return result;
 const auto& e=es[size_t(orderRow)];
 result=defaultOrderGroups;
 for(unsigned c=0;c<(processor.trackerNativeConfig.dual?2u:1u);++c){
  for(unsigned op=0;op<3;++op)result.push_back(orderOperatorGroup(c*3+op));
  for(int id:orderUsedTables(processor.trackerNativeSongs[c].find(e.pattern),c))result.push_back(id);
 }
 for(unsigned i=1;i<=e.extraCurves.size();++i)result.push_back(orderCurveGroup(i));
 const auto [first,last]=e.resolvedCurveRange(unsigned(e.extraCurves.size()),orderCurveSteps(e));
 if(last>=first&&last<orderCurveSteps(e)-2&&e.extraCurves.size()+1<maxOrderCurves)result.push_back(orderCurveGroup(unsigned(e.extraCurves.size()+1)));
 return result;
}
juce::String TrackerSongPanel::orderFieldLabel(int field)const{
 using namespace c64tracker;
 static const char* labels[]{"Pattern","Pattern Start","Pattern End","Pattern Length","Repeat","Transpose Op1","Transpose Op2","Transpose Op3","Global Transpose","Speed","Song End","Cutoff Offset","Master Volume","Curve 1","Mute","Solo","Loop Target","Loop Count","Curve 1 Start","Curve 1 End","Curve 1 Length"};
 if(isOrderOperatorField(field)){
  const int voice=(field-orderOperatorBase)/4,part=(field-orderOperatorBase)%4;
  return (processor.trackerNativeConfig.dual?"SID "+juce::String(voice/3+1)+". ":juce::String{})+"Operator "+juce::String(voice%3+1)+(part==0?" Start":part==1?" End":" Length");
 }
 if(isOrderTableField(field)){
  const int i=field-orderTableBase;return (processor.trackerNativeConfig.dual?"SID "+juce::String(i/orderTableChipStride+1)+". ":juce::String{})+"SID Table "+juce::String((i%orderTableChipStride)/2)+(i%2?" Replace":" Enable");
 }
 if(field>=orderCurveBase&&isOrderCurveField(field)){
  const int i=(field-orderCurveBase)/4+2,part=(field-orderCurveBase)%4;
  return "Curve "+juce::String(i)+(part==0?"":part==1?" Start":part==2?" End":" Length");
 }
 return field>=0&&field<int(std::size(labels))?juce::String(labels[field]):juce::String{};
}
juce::String TrackerSongPanel::orderPickerLabel(int group)const{
 using namespace c64tracker;auto label=orderFieldLabel(group);
 if(isOrderOperatorField(group))return label+" / End / Length";
 if(isOrderTableField(group))return label+" / Replace";
 if(group==orderPattern||isOrderCurveField(group))return label+" / Start / End / Length";
 return label;
}
juce::String TrackerSongPanel::orderLabel(int col)const{
 return orderRow<0?juce::String(col==0?"Length":"Engine Speed"):orderFieldLabel(orderField(col));
}
double TrackerSongPanel::orderValue()const{
 using namespace c64tracker;
 const auto& entries=processor.trackerNativeConfig.songOrder;
 if(orderRow<0)return orderCell==0?double(entries.size()):double(processor.trackerNativeConfig.engineMultiplier());
 if(entries.empty())return 0.;
 const auto& e=entries[size_t(orderRow)];const int field=orderField(orderCell);
 const auto [first,last]=e.range(orderPatternSteps(e));
 if(isOrderOperatorField(field)){const unsigned vi=unsigned((field-orderOperatorBase)/4);const auto [a,z]=e.operatorWindows[vi].range(orderOperatorSteps(e,vi));const int part=(field-orderOperatorBase)%4;return part==0?a:part==1?z:std::max(0,z-a+1);}
 if(isOrderTableField(field)){const auto it=e.tableRules.find(orderGroup(field));const auto rule=it==e.tableRules.end()?OrderTableRule{}:it->second;return (field-orderTableBase)%2?rule.replacement:double(rule.enabled);}
 if(isOrderCurveField(field)){
  const unsigned i=field>=orderCurveBase?unsigned((field-orderCurveBase)/4+1):0;const int part=i?(field-orderCurveBase)%4:field==orderCurve?0:field-orderCurveStart+1;
  const auto [a,z]=e.resolvedCurveRange(i,orderCurveSteps(e));return part==0?e.curveShape(i):part==1?a:part==2?z:std::max(0,z-a+1);
 }
 switch(field){case orderPattern:return e.pattern;case orderStart:return first;case orderEnd:return last;case orderLength:return last-first+1;
 case orderRepeat:return e.repeat;case orderTranspose1:case orderTranspose2:case orderTranspose3:return e.opTranspose[size_t(field-orderTranspose1)];
 case orderGlobalTranspose:return e.transpose;case orderSpeed:return e.speedQuarter/4.;case orderSongEnd:return e.end?1.:0.;case orderCutoff:return e.cutoffOffset;case orderMaster:return e.masterVolume;
 case orderLoopTarget:return e.loopTarget;case orderLoopCount:return e.loopCount;default:return 0.;}
}
juce::String TrackerSongPanel::orderText(bool step)const{
 using namespace c64tracker;
 if(orderPicker){const auto groups=orderPickerGroups();return groups.empty()?"No parameters":orderPickerLabel(groups[size_t(std::clamp(orderPickerIndex,0,int(groups.size())-1))]);}
 auto value=orderValue();juce::String v=number(value);
 if(orderRow<0&&orderCell==1)v+=processor.trackerNativeConfig.usesCia()?"x, Music - CIA, read only":"x, Game - Raster, read only";
 if(orderRow>=0){
  const int field=orderField(orderCell);const auto& e=processor.trackerNativeConfig.songOrder[size_t(orderRow)];
  if(field==orderSpeed)v+="x";
  if(field==orderEnd&&e.patternEnd<0)v="Auto, "+v;
  if(field==orderSongEnd)v=value>0?"On":"Off";
  if(field==orderLoopTarget)v=value<0?"Off":"Song step "+v;
  if(field==orderLoopCount&&value==0)v="Infinite";
  if(isOrderOperatorField(field)&&(field-orderOperatorBase)%4==1){const auto w=e.operatorWindows[size_t((field-orderOperatorBase)/4)];if(w.end==-1)v="Auto, "+v;else if(w.end==-2)v="Off";}
  if(isOrderCurveField(field)){
   const unsigned i=field>=orderCurveBase?unsigned((field-orderCurveBase)/4+1):0;const int part=i?(field-orderCurveBase)%4:field==orderCurve?0:field-orderCurveStart+1;
   if(part==2){const auto w=e.curveRange(i);const auto [a,z]=e.resolvedCurveRange(i,orderCurveSteps(e));if(z<a)v="Off";else if(w.end==-1)v="Auto, "+v;}
  }
  if(isOrderTableField(field))v=(field-orderTableBase)%2?(value<0?"Original":"Table "+v):(value>0?"On":"Off");
 }
 return (step&&orderRow>=0?"step "+juce::String(orderRow)+". ":juce::String{})+orderLabel(orderCell)+", "+v;
}
void TrackerSongPanel::refreshOrder(bool speak){
 const int size=int(processor.trackerNativeConfig.songOrder.size());
 orderRow=juce::jlimit(-1,size-1,orderRow);if(orderSelection>=size)orderSelection=-1;orderRefreshFields=orderFields();orderCell=juce::jlimit(0,int(orderRefreshFields.size())-1,orderCell);
 if(onWorkspaceTitle&&isShowing())onWorkspaceTitle("Tracker - Song"+(orderRow>=0?" - step "+juce::String(orderRow):juce::String{}));
 title.setText("Biscot1 Tracker - F3 Song",juce::dontSendNotification);
 help.setText("L: Length | P: Repeat | S/M: Monitor Solo/Mute | Ctrl+1: Length / Engine Speed | Ctrl+2: Steps | Alt+Enter: parameters | Enter: edit | Ctrl+Enter: Go to Pattern | Space: play Song",juce::dontSendNotification);
 refreshing=true;navigator.clear(juce::dontSendNotification);
 if(orderPicker){const auto groups=orderPickerGroups();orderPickerIndex=std::clamp(orderPickerIndex,0,std::max(0,int(groups.size())-1));
  for(size_t i=0;i<groups.size();++i)navigator.addItem(orderPickerLabel(groups[i]),int(i)+1);
  navigator.setSelectedId(orderPickerIndex+1,juce::dontSendNotification);
 }else{
  const int saved=orderCell;const int n=int(orderRefreshFields.size());
  for(int i=0;i<n;++i){orderCell=i;navigator.addItem(orderText(false),i+1);}
  orderCell=saved;navigator.setSelectedId(orderCell+1,juce::dontSendNotification);
 }
 refreshing=false;orderRefreshFields.clear();repaint();if(speak)announce(orderText());
}
bool TrackerSongPanel::commitOrder(std::vector<c64tracker::SongOrderEntry> next,bool record){
 auto before=processor.trackerNativeConfig.songOrder;
 if(next==before&&processor.trackerNativeConfig.songOrderLoop==-1)return false;
 try{processor.setNativeTrackerSongOrder(std::move(next),-1);}
 catch(const std::exception& e){announce(juce::String(e.what()));return false;}
 if(record){if(orderUndo.size()>=128)orderUndo.erase(orderUndo.begin());orderUndo.push_back(std::move(before));orderRedo.clear();}
 refreshOrder(false);processor.nativeTrackerOrderRow=orderRow>=0?orderRow:std::clamp(orderLastRow,0,std::max(0,int(processor.trackerNativeConfig.songOrder.size())-1));return true;
}
void TrackerSongPanel::setOrderValue(double value){
 if(!std::isfinite(value))return;auto next=processor.trackerNativeConfig.songOrder;
 const int v=int(std::round(std::clamp(value,-double(c64tracker::maxOrderPatternSteps),double(c64tracker::maxOrderPatternSteps))));
 if(orderRow<0&&orderCell==1){announce("Engine Speed is fixed for this project");return;}
 if(orderRow<0){const int n=juce::jlimit(1,100,v);next.resize(size_t(n));}
 else if(size_t(orderRow)<next.size()){
  auto& e=next[size_t(orderRow)];
  using namespace c64tracker;const int field=orderField(orderCell);const int steps=orderPatternSteps(e);const auto [first,last]=e.range(steps);
  auto editWindow=[&](OrderWindow& w,int part,int available,int minimum=0){
   if(available<=minimum)return;
   const int a=std::clamp(w.start,minimum,available-1);
   if(part==0){w.start=std::clamp(v,minimum,available-1);if(w.end>=0)w.end=std::clamp(w.end,w.start,available-1);}
   else if(part==1){w.start=a;w.end=v<0?std::clamp(v,-2,-1):std::clamp(v,a,available-1);}
   else {w.start=a;w.end=v<=0?-2:a+std::clamp(v,1,available-a)-1;}
  };
  if(isOrderOperatorField(field)){
   const unsigned vi=unsigned((field-orderOperatorBase)/4);editWindow(e.operatorWindows[vi],(field-orderOperatorBase)%4,orderOperatorSteps(e,vi));
  }else if(isOrderTableField(field)){
   auto& r=e.tableRules[orderGroup(field)];
   if((field-orderTableBase)%2){const unsigned chip=unsigned((field-orderTableBase)/orderTableChipStride);const int target=std::clamp(v,-1,orderTableSlots-1);
    if(target>=0&&!processor.trackerNativePatterns[chip].find(target)){announce("SID Table does not exist");return;}r.replacement=target;
   }else r.enabled=v>0;
  }else if(isOrderCurveField(field)){
   const unsigned i=field>=orderCurveBase?unsigned((field-orderCurveBase)/4+1):0;const int part=i?(field-orderCurveBase)%4:field==orderCurve?0:field-orderCurveStart+1;
   if(part==0)e.curveShape(i)=std::clamp(v,-100,100);
   else {const int count=orderCurveSteps(e);const auto prev=i?e.resolvedCurveRange(i-1,count):std::pair<int,int>{0,-1};const int min=i?prev.second+1:0;auto& w=e.curveRange(i);const int requestedStart=w.start;editWindow(w,part-1,count,min);if(part!=1&&requestedStart<min)w.start=requestedStart;}
  }else switch(field){
   case orderPattern:{const int slot=juce::jlimit(0,99,v);if(e.pattern!=slot){e.pattern=slot;e.patternStart=0;e.patternEnd=-1;e.operatorWindows={};e.tableRules.clear();e.curveWindow={};e.extraCurves.clear();
    e.groups.erase(std::remove_if(e.groups.begin(),e.groups.end(),[](int g){return isOrderOperatorField(g)||isOrderTableField(g)||(g>=orderCurveBase&&isOrderCurveField(g));}),e.groups.end());}break;}
   case orderStart:e.patternStart=std::clamp(v,0,steps-1);if(e.patternEnd>=0)e.patternEnd=std::clamp(last,e.patternStart,steps-1);break;
   case orderEnd:e.patternStart=first;e.patternEnd=v<0?-1:std::clamp(v,first,steps-1);break;
   case orderLength:e.patternStart=first;e.patternEnd=first+std::clamp(v,1,steps-first)-1;break;
   case orderRepeat:e.repeat=unsigned(juce::jlimit(1,256,v));break;
   case orderTranspose1:case orderTranspose2:case orderTranspose3:e.opTranspose[size_t(field-orderTranspose1)]=trackerQuantizeTranspose(value);break;
   case orderSpeed:e.speedQuarter=unsigned(std::clamp(std::round(value*4.),1.,std::max(1.,std::floor(std::min(16.,processor.trackerNativeConfig.stepFrames())*4.))));break;
   case orderSongEnd:e.end=v>0;break;
   case orderCutoff:e.cutoffOffset=juce::jlimit(-2047,2047,v);break;
   case orderMaster:e.masterVolume=juce::jlimit(0,15,v);break;
   case orderLoopTarget:e.loopTarget=std::clamp(v,-1,orderRow);break;
   case orderLoopCount:e.loopCount=unsigned(std::clamp(v,0,256));break;
   case orderGlobalTranspose:e.transpose=trackerQuantizeTranspose(value);break;

  }
 }
 if(commitOrder(std::move(next)))announce(orderText(false).fromFirstOccurrenceOf(", ",false,false));
}
bool TrackerSongPanel::handleOrder(const juce::KeyPress& k,bool editing){
 const auto m=k.getModifiers();const int code=k.getKeyCode();
 const auto letter=[&](char c){return trackerShortcutLetterMatches(code,int(k.getTextCharacter()),c,m.isCtrlDown());};
 const auto& entries=processor.trackerNativeConfig.songOrder;
 if(editing){
  if(trackerNumericNavigation(k)!=NumericKey::none){
  using namespace c64tracker;
  double lo=0,hi=0,step=1,value=orderValue();std::vector<double> choices;int firstAfterSentinel=-1;
  if(orderJump){hi=std::max(0,int(entries.size())-1);value=std::max(0,orderRow);}
  else if(orderRow<0){lo=1;hi=100;}
  else if(!entries.empty()){
   const auto& e=entries[size_t(orderRow)];const int field=orderField(orderCell),steps=orderPatternSteps(e);const auto [first,last]=e.range(steps);
   auto window=[&](int part,int count,int minimum,int start,bool endSentinels){
    if(count<=minimum){lo=hi=value;return;}
    start=std::clamp(start,minimum,count-1);
    if(part==0){lo=minimum;hi=std::max(minimum,count-1);}
    else if(part==1){lo=endSentinels?-2:-1;hi=std::max(start,count-1);firstAfterSentinel=start;}
    else{lo=0;hi=std::max(0,count-start);}
   };
   if(isOrderOperatorField(field)){
    const unsigned vi=unsigned((field-orderOperatorBase)/4);const auto& w=e.operatorWindows[vi];const int part=(field-orderOperatorBase)%4;window(part,orderOperatorSteps(e,vi),0,w.start,true);if(part==1&&w.end<0)value=w.end;
   }else if(isOrderTableField(field)){
    if((field-orderTableBase)%2){const unsigned chip=unsigned((field-orderTableBase)/orderTableChipStride);choices.push_back(-1);for(const auto& [id,table]:processor.trackerNativePatterns[chip].patterns)choices.push_back(id);std::sort(choices.begin(),choices.end());}
    else hi=1;
   }else if(isOrderCurveField(field)){
    const unsigned i=field>=orderCurveBase?unsigned((field-orderCurveBase)/4+1):0;const int part=i?(field-orderCurveBase)%4:field==orderCurve?0:field-orderCurveStart+1;
    if(part==0){lo=-100;hi=100;}
    else{const int count=orderCurveSteps(e);const int minimum=i?e.resolvedCurveRange(i-1,count).second+1:0;const auto w=e.curveRange(i);window(part-1,count,minimum,w.start,true);if(part==2&&w.end<0)value=w.end;}
   }else switch(field){
    case orderPattern:hi=99;break;case orderStart:hi=steps-1;break;
    case orderEnd:window(1,steps,0,first,false);if(e.patternEnd<0)value=-1;break;
    case orderLength:lo=1;hi=steps-first;break;
    case orderRepeat:lo=1;hi=256;break;
    case orderTranspose1:case orderTranspose2:case orderTranspose3:case orderGlobalTranspose:lo=-96;hi=96;step=.01;break;
    case orderSpeed:lo=.25;hi=std::max(.25,std::floor(std::min(16.,processor.trackerNativeConfig.stepFrames())*4.)/4.);step=.25;break;
    case orderSongEnd:hi=1;break;case orderCutoff:lo=-2047;hi=2047;break;case orderMaster:hi=15;break;
    case orderLoopTarget:lo=-1;hi=orderRow;break;case orderLoopCount:hi=256;break;
   }
  }
  if(handleTrackerNumericKeys(numeric,k,value,lo,hi,step,jumpSizes[size_t(jumpIndex)],choices,firstAfterSentinel))return true;
  }
  auto restore=[&]{numeric.setVisible(false);if(orderLengthShortcut){orderLengthShortcut=false;orderRow=orderSavedRow;orderCell=orderSavedCell;}refreshOrder(false);navigator.grabKeyboardFocus();announce(orderText());};
  if(code==juce::KeyPress::escapeKey){orderJump=false;restore();return true;}
  if(code==juce::KeyPress::returnKey){double v=0;if(!parseTrackerManualNumeric(numeric.getText().trim().toStdString(),v)){announceToActiveScreenReader(numeric,"Invalid number");return true;}
   if(orderJump){orderJump=false;orderSelection=-1;orderRow=juce::jlimit(0,std::max(0,int(entries.size())-1),int(std::round(std::clamp(v,0.,99.))));processor.followNativeTrackerOrderStep(orderRow);}
   else setOrderValue(v);
   restore();return true;
  }
  return false;
 }
 if(orderPicker){
  using namespace c64tracker;const auto groups=orderPickerGroups();
  if(code==juce::KeyPress::escapeKey){orderPicker=false;search.reset();refreshOrder(true);return true;}
  if(groups.empty()){orderPicker=false;refreshOrder(true);return true;}
  if(code==juce::KeyPress::returnKey){
   const int g=groups[size_t(orderPickerIndex)];auto next=entries;auto& e=next[size_t(orderRow)];
   if(g>=orderCurveBase&&isOrderCurveField(g)&&size_t((g-orderCurveBase)/4)==e.extraCurves.size()){
    const auto [a,z]=e.resolvedCurveRange(unsigned(e.extraCurves.size()),orderCurveSteps(e));
    if(z>=a&&z<orderCurveSteps(e)-2){
     const int old=orderCurveGroup(unsigned(e.extraCurves.size()));e.extraCurves.push_back({100,{0,-1}});
     const auto where=std::find(e.groups.begin(),e.groups.end(),old);e.groups.insert(where==e.groups.end()?e.groups.end():std::next(where),g);
    }
   }else e.addGroup(g);
   if(isOrderTableField(g))e.tableRules.try_emplace(g);
   const bool remain=m.isCtrlDown();orderPicker=remain;search.reset();const bool changed=commitOrder(std::move(next));orderCell=orderColumn(g);refreshOrder(!remain);
   if(remain)announce(orderPickerLabel(g)+(changed?" inserted":" already present"));return true;
  }
  int move=0;
  if(code==juce::KeyPress::upKey)move=-1;else if(code==juce::KeyPress::downKey)move=1;
  else if(code==juce::KeyPress::leftKey)move=-8;else if(code==juce::KeyPress::rightKey)move=8;
  else if(code==juce::KeyPress::pageUpKey)move=-5;else if(code==juce::KeyPress::pageDownKey)move=5;
  else if(code==juce::KeyPress::homeKey)move=m.isCtrlDown()?-orderPickerIndex:-(orderPickerIndex%8);
  else if(code==juce::KeyPress::endKey)move=m.isCtrlDown()?int(groups.size())-1-orderPickerIndex:std::min(7-orderPickerIndex%8,int(groups.size())-1-orderPickerIndex);
  if(move){const int n=std::clamp(orderPickerIndex+move,0,int(groups.size())-1);if(n!=orderPickerIndex){orderPickerIndex=n;search.reset();refreshOrder(true);}return true;}
  if(const auto ch=biscotParameterSearchCharacter(k);ch!=0){
   const int found=search.next((wchar_t)ch,orderPickerIndex,int(groups.size()),m.isShiftDown()?-1:1,juce::Time::getMillisecondCounter(),[&](int i){return std::wstring(orderPickerLabel(groups[size_t(i)]).toWideCharPointer());});
   if(found>=0){orderPickerIndex=found;refreshOrder(true);}return true;
  }return true;
 }
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::returnKey&&orderRow>=0){
  orderPicker=true;orderPickerIndex=0;search.reset();refreshOrder(true);return true;
 }
  const auto chord=shortcuts::fromKey(k);
 if(defaultShortcuts.matches("trackerPagePattern",chord)){orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();close(true);if(onPattern)onPattern();return true;}
 if(defaultShortcuts.matches("trackerPageSong",chord)){orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();processor.setNativeTrackerPlaybackMode(false);refresh(false);announce(positionText(true));return true;}
 if(defaultShortcuts.matches("trackerPageOrder",chord)){announce("Song. "+orderText());return true;}
 if(defaultShortcuts.matches("trackerPagePlaybackMode",chord)){announce(processor.toggleNativeTrackerPlaybackMode());return true;}
 if(code==juce::KeyPress::escapeKey){orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();processor.setNativeTrackerPlaybackMode(false);refresh(false);announce(positionText(true));return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&letter('q')){orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();close();if(onExit)onExit();return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&letter('a')){if(onAbout)onAbout();return true;}
 if(!m.isShiftDown()&&(m.isCtrlDown()!=m.isAltDown())&&letter('t')){monitor.enter();return true;}
 if(m.isShiftDown()&&!m.isCtrlDown()&&!m.isAltDown()&&code==juce::KeyPress::returnKey)return true;
 if(code==juce::KeyPress::spaceKey&&!m.isShiftDown()&&!m.isAltDown()){
  if(processor.nativeTrackerSongMode)processor.nativeTrackerOrderRow=orderRow>=0?orderRow:std::clamp(orderLastRow,0,std::max(0,int(entries.size())-1));
  auto message=processor.toggleNativeTracker(false,realStep()?row:0,m.isCtrlDown(),lane);if(message.isNotEmpty())announce(message);return true;
 }
 if(m.isCtrlDown()&&m.isAltDown()&&!m.isShiftDown()&&(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::spaceKey)){
  if(processor.nativeTrackerSongMode)processor.nativeTrackerOrderRow=orderRow>=0?orderRow:std::clamp(orderLastRow,0,std::max(0,int(entries.size())-1));
  else if(processor.nativeTrackerCursorSlot!=processor.trackerEditSongs().activeSong||processor.nativeTrackerCursorPattern)processor.followNativeTrackerStep(false,realStep()?row:0,lane);
  auto msg=processor.seekNativeTracker(false,code==juce::KeyPress::spaceKey?0:(code==juce::KeyPress::leftKey?-1:1)*processor.nativeTrackerSeekSeconds.load(),code==juce::KeyPress::spaceKey);if(msg.isNotEmpty())announce(msg);return true;
 }
 if(m.isCtrlDown()&&!m.isAltDown()&&letter('s')){
#if defined(BISCOT_PORTABLE_PLAYER)
  if(m.isShiftDown()&&onPortableSaveAs){onPortableSaveAs();return true;}
#endif
  if(onPresetBrowser)onPresetBrowser(true);return true;
 }
 if(m.isCtrlDown()&&!m.isAltDown()&&letter('o')){if(onPresetBrowser)onPresetBrowser(false);return true;}
 if(m.isCtrlDown()&&!m.isAltDown()&&code==juce::KeyPress::returnKey){
  if(orderRow>=0){const int slot=entries[size_t(orderRow)].pattern;orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();processor.setNativeTrackerPlaybackMode(false);changeSong(slot);refresh(false);announce(positionText(true));}return true;
 }
 if(shortcuts::isHostUndoKey(k)){auto& from=m.isShiftDown()?orderRedo:orderUndo;auto& to=m.isShiftDown()?orderUndo:orderRedo;if(!from.empty()){auto before=entries;auto target=from.back();if(commitOrder(std::move(target),false)){from.pop_back();to.push_back(std::move(before));announce(orderText());}}return true;}
 if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('j')&&!entries.empty()){orderJump=true;openNumeric(EditPurpose::value,"Song step",juce::String(std::max(0,orderRow)));return true;}
 if(m.isCtrlDown()&&!m.isAltDown()&&(letter('c')||letter('v')||letter('x'))&&orderRow>=0){
  auto next=entries;const int a=orderSelection<0?orderRow:std::min(orderSelection,orderRow),b=orderSelection<0?orderRow:std::max(orderSelection,orderRow);
  if(letter('v')){if(!orderClipboard.empty()){for(size_t i=0;i<orderClipboard.size()&&size_t(orderRow)+i<next.size();++i){auto e=orderClipboard[i];e.loopTarget=std::min(e.loopTarget,orderRow+int(i));next[size_t(orderRow)+i]=e;}commitOrder(std::move(next));orderSelection=-1;announce(orderText());}}
  else{orderClipboard.assign(entries.begin()+a,entries.begin()+b+1);if(letter('x')){for(int i=a;i<=b;++i)next[size_t(i)]={};commitOrder(std::move(next));orderSelection=-1;}announce(juce::String(b-a+1)+(letter('x')?" Song steps cut":" Song steps copied"));}return true;
 }
 if(!m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()){
  if(code>='1'&&code<='3'){lastOperatorLane=code-'1';announce("SID "+juce::String(processor.trackerNativeChip+1)+". Operator "+juce::String(lastOperatorLane+1));return true;}
  if(letter('m')||letter('s')){const bool solo=letter('s');const auto enabled=processor.toggleNativeTrackerMonitorMix(unsigned(lastOperatorLane),solo);announce("Operator "+juce::String(lastOperatorLane+1)+(solo?", solo":", mute")+(enabled?", on":", off"));return true;}
 }
 if(m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&letter('h')){processor.switchTrackerNativeChip();refreshOrder(true);return true;}
 if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&orderRow>=0&&(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey)){
  auto next=entries;const int field=orderField(orderCell);if(next[size_t(orderRow)].moveGroup(field,code==juce::KeyPress::leftKey?-1:1)){if(commitOrder(std::move(next))){orderCell=orderColumn(field);refreshOrder(false);announce(orderText(false));}}return true;
 }
 if(!m.isCtrlDown()&&!m.isAltDown()&&((!m.isShiftDown()&&letter('d'))||(m.isShiftDown()&&letter('s')))){
  if(orderRow>=0){orderLengthShortcut=true;orderSavedRow=orderRow;orderSavedCell=orderCell;orderCell=orderColumn(c64tracker::orderSpeed);refreshOrder(false);openNumeric(EditPurpose::value,"Speed",number(orderValue()));}return true;
 }
 if(!m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&(letter('l')||letter('p'))){
  const bool length=letter('l');if(!length&&orderRow<0)return true;
  orderLengthShortcut=true;orderSavedRow=orderRow;orderSavedCell=orderCell;if(length){if(orderRow>=0)orderLastRow=orderRow;orderRow=-1;orderCell=0;}else orderCell=orderColumn(c64tracker::orderRepeat);
  refreshOrder(false);openNumeric(EditPurpose::value,length?"Length":"Repeat",number(orderValue()));return true;
 }
 if((!m.isCtrlDown()&&!m.isShiftDown()&&!m.isAltDown()&&code==juce::KeyPress::returnKey)||(m.isAltDown()&&letter('e'))){
  using namespace c64tracker;if(orderRow<0&&orderCell==1){announce(orderText(false));return true;}
  auto editValue=orderValue();auto label=orderLabel(orderCell);
  if(orderRow>=0){const auto& e=entries[size_t(orderRow)];const int f=orderField(orderCell);
   if(f==orderEnd){label+=" (-1 Auto)";if(e.patternEnd<0)editValue=-1;}
   else if(isOrderOperatorField(f)&&(f-orderOperatorBase)%4==1){label+=" (-1 Auto, -2 Off)";if(e.operatorWindows[size_t((f-orderOperatorBase)/4)].end<0)editValue=e.operatorWindows[size_t((f-orderOperatorBase)/4)].end;}
   else if(f==orderCurveEnd||(f>=orderCurveBase&&isOrderCurveField(f)&&(f-orderCurveBase)%4==2)){const unsigned i=f==orderCurveEnd?0:unsigned((f-orderCurveBase)/4+1);label+=" (-1 Auto, -2 Off)";if(e.curveRange(i).end<0)editValue=e.curveRange(i).end;}
   else if(f==orderLoopTarget)label+=" (-1 Off)";
   else if(f==orderLoopCount)label+=" (0 Infinite)";
   else if(isOrderTableField(f)&&(f-orderTableBase)%2)label+=" (-1 Original)";
  }
  openNumeric(EditPurpose::value,label,number(editValue));return true;
 }
 if(m.isAltDown()&&!m.isCtrlDown()){
  if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){int next=juce::jlimit(0,int(jumpSizes.size())-1,jumpIndex+(code==juce::KeyPress::leftKey?-1:1));if(next!=jumpIndex){jumpIndex=next;announce("Increment "+juce::String(jumpSizes[size_t(jumpIndex)]));}return true;}
  const int field=orderField(orderCell);const double increment=orderRow>=0?(field==c64tracker::orderSpeed?.25:(field>=c64tracker::orderTranspose1&&field<=c64tracker::orderGlobalTranspose)?.01:1.):1.;
  const int jump=orderRow<0&&orderCell==1?1:jumpSizes[size_t(jumpIndex)];
  if(orderRow>=0&&c64tracker::isOrderTableField(field)&&(field-c64tracker::orderTableBase)%2&&
    (code==juce::KeyPress::upKey||code==juce::KeyPress::downKey||code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey)){
   const unsigned chip=unsigned((field-c64tracker::orderTableBase)/c64tracker::orderTableChipStride);std::vector<int> targets{-1};
   for(const auto& [id,table]:processor.trackerNativePatterns[chip].patterns)targets.push_back(id);
   const int current=int(orderValue());auto it=std::lower_bound(targets.begin(),targets.end(),current);
   const int direction=code==juce::KeyPress::upKey?1:code==juce::KeyPress::downKey?-1:code==juce::KeyPress::pageUpKey?5:-5;
   int index=int(it-targets.begin());if(it==targets.end()||*it!=current){if(direction>0)--index;}
   const int target=targets[size_t(std::clamp(index+direction*jump,0,int(targets.size())-1))];setOrderValue(target);return true;
  }
  if(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey||code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey){setOrderValue(orderValue()+increment*jump*(code==juce::KeyPress::upKey?1:code==juce::KeyPress::downKey?-1:code==juce::KeyPress::pageUpKey?5:-5));return true;}
 }
 if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&(code=='1'||code=='2')){
  orderSelection=-1;if(code=='1'){if(orderRow>=0)orderLastRow=orderRow;orderRow=-1;orderCell=0;}
  else if(!entries.empty()){orderRow=std::clamp(orderLastRow,0,int(entries.size())-1);orderCell=0;processor.followNativeTrackerOrderStep(orderRow);}refreshOrder(true);return true;
 }
 // Every F3 row keeps the shared Pattern clock.
 if(m.isCtrlDown()&&m.isAltDown()&&!m.isShiftDown()&&orderRow>=0&&(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey)){
  int next=std::clamp(orderRow+(code==juce::KeyPress::upKey?-1:1),0,int(entries.size())-1);
  if(next!=orderRow){const int field=orderField(orderCell);orderSelection=-1;orderRow=next;orderCell=orderColumn(field);orderLastRow=next;processor.followNativeTrackerOrderStep(next);refreshOrder(true);}return true;
 }
 if((code==juce::KeyPress::deleteKey||code==juce::KeyPress::backspaceKey)&&orderRow>=0&&!m.isAltDown()){
  using namespace c64tracker;auto next=entries;auto& e=next[size_t(orderRow)];const int g=orderGroup(orderField(orderCell));
  if(!m.isCtrlDown()&&orderSelection<0&&!isCoreOrderGroup(g)){
   if(isOrderOperatorField(g))e.operatorWindows[size_t((g-orderOperatorBase)/4)]={};
   if(isOrderTableField(g))e.tableRules.erase(g);
   if(g>=orderCurveBase&&isOrderCurveField(g)){
    const size_t i=size_t((g-orderCurveBase)/4);e.extraCurves.resize(i);
    e.groups.erase(std::remove_if(e.groups.begin(),e.groups.end(),[&](int id){return id>=g&&isOrderCurveField(id);}),e.groups.end());
   }else e.groups.erase(std::remove(e.groups.begin(),e.groups.end(),g),e.groups.end());
  }else{const int a=orderSelection<0?orderRow:std::min(orderSelection,orderRow),b=orderSelection<0?orderRow:std::max(orderSelection,orderRow);for(int i=a;i<=b;++i)next[size_t(i)]={};}
  orderSelection=-1;if(commitOrder(std::move(next)))announce(orderText());return true;
 }
 if(m.isCtrlDown()||m.isAltDown())return true;
 if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){int next=juce::jlimit(0,int(orderFields().size())-1,orderCell+(code==juce::KeyPress::leftKey?-1:1));if(next!=orderCell){orderSelection=-1;orderCell=next;refreshOrder(false);announce(orderText(false));}return true;}
 if(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey||code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey||code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey){
  if(orderRow<0||entries.empty())return true;const int n=int(entries.size());
  int next=code==juce::KeyPress::homeKey?0:code==juce::KeyPress::endKey?n-1:juce::jlimit(0,n-1,orderRow+(code==juce::KeyPress::upKey?-1:code==juce::KeyPress::downKey?1:code==juce::KeyPress::pageUpKey?-5:5));
  if(next!=orderRow){if(m.isShiftDown()){if(orderSelection<0)orderSelection=orderRow;}else orderSelection=-1;const int field=orderField(orderCell);orderRow=next;orderCell=orderColumn(field);orderLastRow=next;const auto msg=processor.followNativeTrackerOrderStep(orderRow);refreshOrder(!m.isShiftDown());if(m.isShiftDown())announce("Steps "+juce::String(std::min(orderSelection,orderRow))+" to "+juce::String(std::max(orderSelection,orderRow))+" selected");else if(msg.isNotEmpty())announce(msg);}return true;
 }
 if(code==juce::KeyPress::tabKey)announce("Song. "+orderText());
 return true;
}
void TrackerSongPanel::suspendForLibrary(){
 orderPicker=false;processor.clearNativeTrackerMonitorMix();
 if(processor.trackerNativeMode)processor.stopNativeTracker();stopTimer();setVisible(false);}
void TrackerSongPanel::announceLibraryResult(const juce::String& s){announce(s);}
void TrackerSongPanel::restoreAfterPreset(bool clearHistory){
 const auto epoch=processor.trackerHistoryEpoch.load();clearHistory|=epoch!=lastHistoryEpoch;lastHistoryEpoch=epoch;
 picker=false;search.reset();if(clearHistory){history.clear();pairedHistory.clear();orderUndo.clear();orderRedo.clear();orderClipboard.clear();orderSelection=-1;orderRow=orderCell=orderLastRow=0;orderMode=false;orderPicker=false;processor.clearNativeTrackerMonitorMix();}clipboard={};otherSongClipboard.reset();clearSelection();numeric.setVisible(false);stopTimer();manualPlayOriginValid=false;awaitingManualStop=false;
 readCursor();refresh();
}
const std::vector<TrackerSongParameter>& TrackerSongPanel::pickerParameters()const{
 static const std::vector<TrackerSongParameter> all(songParameters.begin(),songParameters.end());
 static const auto native=[] {auto v=all;v.erase(std::remove_if(v.begin(),v.end(),[](auto& p){return !c64tracker::songParameterAllowed(p.id);}),v.end());v.insert(v.begin()+1,nativeFragmentParameter);const auto& automation=nativeSongAutomationParameters();v.insert(v.end(),automation.begin(),automation.end());return v;}();
 static const auto fixed=[] {auto v=native;for(auto& p:v)if(p.id==1)p.name="SID Table";return v;}();
 return processor.trackerNativeMode?(processor.trackerNativeConfig.fixedPatternGrid?fixed:native):all;
}
int TrackerSongPanel::visibleCount()const{
 if(picker)return (int)pickerParameters().size();
 if(lane==3)return processor.trackerNativeMode?2:1;
 if(row<0){
#if defined(BISCOT_PORTABLE_PLAYER)
  return 1; // No MIDI-to-Pattern trigger assignment in the portable player.
#else
  return 2;
#endif
 }
 const int len=length();
 if(row==len)return 1;
 if(row>len){
  const int first=(row-len-1)*5;
  return std::max(1,2*std::min(5,song().laneRepeats[(size_t)lane]-first));
 }
 const auto* t=song().findStep(lane,row);
 return t?std::max(1,(int)t->visible().size()):1;
}
int TrackerSongPanel::selectedParameter()const{
 if(!realStep())return -1;
 const auto* t=song().findStep(lane,row);if(!t)return -1;
 const auto ids=t->visible();
 return cell>=0&&cell<(int)ids.size()?ids[(size_t)cell]:-1;
}
juce::String TrackerSongPanel::paramLabel(int id,double v)const{
 const auto& pat=processor.trackerEditPatterns();
 if(const auto* def=c64tracker::fragmentCell(id)){
  using namespace c64tracker;const juce::String label=def->name;
  if(id==fragmentSync||id==fragmentMute||id==fragmentBypass)return label+", "+(v>.5?"On":"Off");
  if((id==fragmentBpm||id==fragmentBeats||id==fragmentEnd)&&v==0)return label+", Source";
  if(id==fragmentFixedPitch&&v<0)return label+", Original SID";
  if(id==fragmentWave){static const char* names[]={"None","Original SID","Triangle","Saw","Triangle Saw","Pulse","Triangle Pulse","Saw Pulse","Triangle Saw Pulse","Noise"};return label+", "+names[std::clamp(int(v)+1,0,9)];}
  if(id==fragmentRing||id==fragmentSyncBit){static const char* names[]={"Original","Off","On"};return label+", "+names[std::clamp(int(v),0,2)];}
  if(id==fragmentFilterMode){static const char* names[]={"Original SID","Off","Low Pass","Band Pass","Low Pass and Band Pass","High Pass","Low Pass and High Pass","Band Pass and High Pass","All"};return label+", "+names[std::clamp(int(v),0,8)];}
  if(id==fragmentTempo||id==fragmentVarispeed||id==fragmentPwm||id==fragmentCutoff||id==fragmentResonance||id==fragmentCutoffDepth)return label+", "+number(v)+" percent";
  return label+", "+number(v);
 }
 if(const auto* def=c64tracker::songCell(id)){
  const auto patternId=def->id;const juce::String label=def->name;
  if(patternId==3)return label;
  if(patternId==2004&&v>=8)return label+", Off";
  if(patternId==2022){static const char* names[]={"Off","Up","Down","Pendulum","Held Order","Random"};return label+", "+names[std::clamp(int(v),0,5)];}
  if(patternId==2007||(patternId>=2008&&patternId<=2011)||patternId==1108||patternId==1109||patternId==1007||(patternId>=3051&&patternId<=3055))return label+", "+juce::String(v,0);
  if(patternId==2028||patternId==2029)return label+", "+(v>.5?"On":"Off");
  return label+", "+juce::String::fromUTF8(trackerCellValue(patternId,v).c_str());
 }
 if(id==24)return processor.nativeFragmentLabel(int(v));
 if(id==1){const juce::String label=processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"SID Table":"Pattern";return label+", "+(v<0?juce::String("Off"):juce::String((int)v));}
 if(id==23)return "Preview Steps, "+juce::String((int)v);
 if(id==5)return juce::String(processor.trackerNativeMode?"Table Start, step ":"Pattern Start, step ")+juce::String((int)v);
 if(id==6)return "Play Length, "+juce::String((int)v)+" steps";
 if(id==7||id==8||id==21){
  const auto* t=song().findStep(lane,row);if(!t)return processor.trackerNativeMode?"Table info":"Pattern info";
  const int start=(int)t->values[5],count=std::max(1,(int)t->values[6]);
  if(id==21)return juce::String(processor.trackerNativeMode?"Table Position, step ":"Pattern Position, step ")+juce::String(start)+" to "+juce::String(start+count-1);
  if(id==7)return juce::String(processor.trackerNativeMode?"Next Table Step, ":"Next Pattern Step, ")+juce::String(start+count);
  return juce::String(processor.trackerNativeMode?"Table Remaining, ":"Pattern Remaining, ")+juce::String(std::max(0,(int)(t->values[1]>=0 && pat.find((int)t->values[1])?pat.find((int)t->values[1])->length:16)-start-count));
 }
 const auto* p=songParam(id);
 const juce::String label=p?p->name:"Parameter";
 if(id==9)return label+", "+(v>=0.5?"On":"Off");
 if(id==10||id==12||id==13||id==14)return label+", Operator "+juce::String((int)v);
 if(id==15)return label+", "+(v<0.5?juce::String("Off"):"Operator "+juce::String((int)v));
 if(id==11){
  static const char* masks[]{"Off","Operator 1","Operator 2","Operator 1 and 2","Operator 3","Operator 1 and 3","Operator 2 and 3","All Operators"};
  return label+", "+masks[juce::jlimit(0,7,(int)v)];
 }
 if(id==2)return label+", "+number(v)+"x";
 if(id==17)return label+", "+(v<=0?juce::String("Off"):number(v)+" beats");
 if(id==16||id==18||id==19||id==20)return label+", "+number(v)+" percent";
 if(id==22)return label+", "+juce::String((int)v)+" of 32";
 return label+", "+number(v);
}
bool TrackerSongPanel::parameterAlreadyInStep(int id)const{
 if(!realStep())return false;
 const auto* entry=song().findStep(lane,row);
 return entry!=nullptr && entry->contains(id);
}
juce::String TrackerSongPanel::positionText(bool full,bool includeStep)const{
 if(orderMode)return (full?juce::String("Song. "):juce::String{})+orderText(includeStep);
 const juce::String chip=processor.trackerNativeMode?"SID "+juce::String(int(processor.trackerNativeChip+1))+". ":juce::String{};
 const juce::String prefix=full?(chip+(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"Pattern ":"Song ")+juce::String(processor.trackerEditSongs().activeSong)+
  (song().name.empty()?juce::String{}:" "+juce::String::fromUTF8(song().name.c_str()))+". "):juce::String{};
 if(picker){const auto& def=pickerParameters()[(size_t)juce::jlimit(0,(int)pickerParameters().size()-1,pickerIndex)];
  return (processor.trackerNativeMode?prefix:juce::String{})+(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"Pattern parameters. ":"Song parameters. ")+juce::String(parameterAlreadyInStep(def.id)?"Set, ":"")+def.name;}
 if(lane==3){if(processor.trackerNativeMode&&cell==0)return prefix+"Song End. Song Repeat, "+juce::String(song().songRepeat);
  return prefix+(processor.trackerNativeMode?"Song End. Next Song, ":"Global. Song End, ")+(song().songEnd<0?juce::String("Off"):juce::String(song().songEnd));}
 const juce::String laneText=prefix+(full?("Operator "+juce::String(lane+1)+". "):juce::String{});
 if(row<0)return laneText+(cell==0?"Length, "+juce::String(length()):"MIDI Note, "+midiLabel(song().midiNote));
 if(row==length())return laneText+"Repeat, "+juce::String(song().laneRepeats[(size_t)lane]);
 if(speedRow()){
  const int index=(row-length()-1)*5+cell/2;
  const auto& speeds=song().laneSpeeds[(size_t)lane];
  if(cell%2){const auto& trans=song().laneTransposes[(size_t)lane];return laneText+"Transpose "+juce::String(index+1)+", "+number(index<(int)trans.size()?trans[(size_t)index]:0);}
  return laneText+(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"Table Speed ":"Speed ")+juce::String(index+1)+", "+(index<(int)speeds.size()?number(speeds[(size_t)index]):juce::String("1"))+"x";
 }
 const int id=selectedParameter();
 if(id<0)return laneText+(includeStep?"step "+juce::String(row)+". ":juce::String{})+"empty";
 const auto* entry=song().findStep(lane,row);
 return laneText+(includeStep?"step "+juce::String(row)+". ":juce::String{})+paramLabel(id,entry->values[(size_t)id]);
}
void TrackerSongPanel::readCursor(){
 const auto& state=processor.state.state;
 lane=juce::jlimit(0,3,(int)state.getProperty(juce::Identifier("trackerSongLane"),0));
 lastOperatorLane=juce::jlimit(0,2,(int)state.getProperty(juce::Identifier("trackerSongLastOperator"),0));
 row=(int)state.getProperty(juce::Identifier("trackerSongRow"),0);
 cell=juce::jmax(0,(int)state.getProperty(juce::Identifier("trackerSongCell"),0));
 logicalCell=juce::jmax(0,(int)state.getProperty(juce::Identifier("trackerSongLogicalCell"),cell));
 for(int i=0;i<3;++i)
  lastStep[(size_t)i]=juce::jlimit(0,4095,(int)state.getProperty(juce::Identifier(juce::String("trackerSongLastStep")+juce::String(i)),0));
 if(lane<3){
  const int len=length();
  row=juce::jlimit(-1,len+(song().laneRepeats[(size_t)lane]+4)/5,row);
 }else row=-1;
}
void TrackerSongPanel::persistCursor(){
 auto& state=processor.state.state;
 state.setProperty(juce::Identifier("trackerSongLane"),lane,nullptr);
 state.setProperty(juce::Identifier("trackerSongLastOperator"),lastOperatorLane,nullptr);
 state.setProperty(juce::Identifier("trackerSongRow"),row,nullptr);
 state.setProperty(juce::Identifier("trackerSongCell"),cell,nullptr);
 state.setProperty(juce::Identifier("trackerSongLogicalCell"),logicalCell,nullptr);
 for(int i=0;i<3;++i)
  state.setProperty(juce::Identifier(juce::String("trackerSongLastStep")+juce::String(i)),lastStep[(size_t)i],nullptr);
}
void TrackerSongPanel::refresh(bool speak){
 if(!orderMode&&onWorkspaceTitle&&isShowing())onWorkspaceTitle("Tracker - Pattern "+juce::String(processor.trackerEditSongs().activeSong));
 if(orderMode){refreshOrder(speak);return;}
 if(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid&&lane==3){lane=lastOperatorLane;row=length()+1;cell=0;logicalCell=0;}
 help.setText(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"F1 SID Table | F2 Pattern | F3 Song | Alt+P: playback mode | 1/2/3: Operator | Space: play | Alt+Shift+M: export Song":"F1 Pattern | 1/2/3: Operator | Ctrl+1/2/3: regions | Ctrl+Up/Down: Pattern | Alt+Enter: parameters | Enter: edit | Tab: position | Ctrl+Alt+Shift+I: New C64 project | Esc: exit",juce::dontSendNotification);
 title.setText("Biscot1 Tracker - "+(processor.trackerNativeMode?"SID "+juce::String(int(processor.trackerNativeChip+1))+" / ":juce::String{})+(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"F2 Pattern":"F2 Song"),juce::dontSendNotification);
 refreshing=true;
 navigator.clear(juce::dontSendNotification);
 if(picker){
  for(int i=0;i<(int)pickerParameters().size();++i){
   const auto& def=pickerParameters()[(size_t)i];
   navigator.addItem(juce::String(parameterAlreadyInStep(def.id)?"Set, ":"")+def.name,i+1);
  }
  pickerIndex=juce::jlimit(0,(int)pickerParameters().size()-1,pickerIndex);
  navigator.setSelectedId(pickerIndex+1,juce::dontSendNotification);
 }else if(lane==3){
  if(processor.trackerNativeMode){navigator.addItem("Song Repeat, "+juce::String(song().songRepeat),1);navigator.addItem("Next Song, "+(song().songEnd<0?juce::String("Off"):juce::String(song().songEnd)),2);cell=juce::jlimit(0,1,cell);}
  else{navigator.addItem("Song End, "+(song().songEnd<0?juce::String("Off"):juce::String(song().songEnd)),1);cell=0;}
  navigator.setSelectedId(cell+1,juce::dontSendNotification);
 }else if(row<0){
  navigator.addItem("Length, "+juce::String(length()),1);
#if !defined(BISCOT_PORTABLE_PLAYER)
  navigator.addItem("MIDI Note, "+midiLabel(song().midiNote),2);
#endif
  cell=juce::jlimit(0,visibleCount()-1,cell);navigator.setSelectedId(cell+1,juce::dontSendNotification);
 }else if(row==length()){
  navigator.addItem("Repeat, "+juce::String(song().laneRepeats[(size_t)lane]),1);
  cell=0;navigator.setSelectedId(1,juce::dontSendNotification);
 }else if(speedRow()){
  const int start=(row-length()-1)*5;
  const auto& speeds=song().laneSpeeds[(size_t)lane];
  const auto& trans=song().laneTransposes[(size_t)lane];
  for(int i=start;i<std::min(start+5,song().laneRepeats[(size_t)lane]);++i){
   navigator.addItem(juce::String(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"Table Speed ":"Speed ")+juce::String(i+1)+", "+(i<(int)speeds.size()?number(speeds[(size_t)i]):juce::String("1"))+"x",2*(i-start)+1);
   navigator.addItem("Transpose "+juce::String(i+1)+", "+number(i<(int)trans.size()?trans[(size_t)i]:0),2*(i-start)+2);
  }
  cell=juce::jlimit(0,std::max(0,navigator.getNumItems()-1),cell);
  navigator.setSelectedId(cell+1,juce::dontSendNotification);
 }else{
  const auto* entry=song().findStep(lane,row);
  const auto ids=entry?entry->visible():std::vector<int>{};
  if(ids.empty())navigator.addItem("step "+juce::String(row)+". empty",1);
  else for(int i=0;i<(int)ids.size();++i)
   navigator.addItem((processor.trackerNativeMode?juce::String{}:"step "+juce::String(row)+". ")+paramLabel(ids[(size_t)i],entry->values[(size_t)ids[(size_t)i]]),i+1);
  cell=juce::jlimit(0,std::max(0,navigator.getNumItems()-1),logicalCell);
  navigator.setSelectedId(cell+1,juce::dontSendNotification);
 }
 refreshing=false;
 persistCursor();
 repaint();if(speak){announce(positionText());previewCurrentStep();}
}
void TrackerSongPanel::previewCurrentStep(){
 if(processor.trackerNativeMode){
  if(processor.nativeTrackerSongMode)return;
  if(picker||!realStep())return;
  const bool moved=row!=lastNativeAuditionRow||lane!=lastNativeAuditionLane||lastNativeAuditionChip!=processor.trackerNativeChip||processor.nativeTrackerCursorSlot!=processor.trackerEditSongs().activeSong||processor.nativeTrackerCursorPattern;lastNativeAuditionRow=row;lastNativeAuditionLane=lane;lastNativeAuditionChip=processor.trackerNativeChip;
  if(moved)processor.followNativeTrackerStep(false,row,lane);
  if(processor.nativeTrackerPlaying())return;
  const auto* step=song().findStep(lane,row);
  if(!step||(! (step->contains(1)&&step->values[1]>=0)&&!(step->contains(24)&&step->values[24]>=0))){processor.stopNativeTrackerAudition();return;}
  const int length=step->contains(23)?(int)step->values[23]:3;
  const auto message=processor.startNativeTracker(false,row,juce::jlimit(1,1024,length),lane);if(step->contains(24)&&message.isNotEmpty())announce(message);return;
 }
 if(picker||!realStep()||processor.songPlaybackStatus.load(std::memory_order_acquire)==1)return;
 const auto* step=song().findStep(lane,row);
 if(!step||!step->contains(1)||step->values[1]<0)return;
 const int length=step->contains(23)?(int)step->values[23]:3;
 processor.requestSongPreview(lane,row,juce::jlimit(1,1024,length));
}
void TrackerSongPanel::changeLane(int next){
 if(next==3&&processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid){announce("F3 Song order");return;}
 if(next<0||next>3||next==lane)return;
 const int region=(lane==3?0:row<0?0:row<length()?1:row==length()?2:3);
 if(realStep())lastStep[(size_t)lane]=row;
 clearSelection();
 if(next<3)lastOperatorLane=next;
 else if(lane<3)lastOperatorLane=lane;
 lane=next;picker=false;search.reset();cell=0;logicalCell=0;
 if(lane==3)row=-1;
 else if(region==1)row=juce::jlimit(0,length()-1,lastStep[(size_t)lane]);
 else if(region==2)row=length();
 else if(region==3)row=length()+1;
 else row=-1;
 refresh(false);
 announce(lane==3?positionText():("Operator "+juce::String(lane+1)+". "+positionText()));
 if(realStep())previewCurrentStep();
}
void TrackerSongPanel::changeSong(int next){
 orderPicker=false;
 next=juce::jlimit(0,TrackerSongBank::maxSongs-1,next);
 if(next==processor.trackerEditSongs().activeSong)return;
 const int oldLength=length(),oldRow=row,oldCell=cell;
 processor.trackerEditSongs().activeSong=next;processor.trackerEditSongs().at(next);
 picker=false;search.reset();clearSelection();
 if(lane<3){
  if(oldRow<0)row=-1;
  else if(oldRow<oldLength)row=juce::jlimit(0,length()-1,oldRow);
  else if(oldRow==oldLength)row=length();
  else row=juce::jlimit(length()+1,length()+(song().laneRepeats[(size_t)lane]+4)/5,length()+oldRow-oldLength);
 }
 cell=oldCell;logicalCell=cell;
 processor.commitSongState();refresh(false);announce(positionText(true));
}
void TrackerSongPanel::vertical(int delta){
 if(lane==3||picker||delta==0)return;
 const int len=length();
 if(row<0)return; // Song length and MIDI Note stay in the header.
 const int lastSpeed=len+(song().laneRepeats[(size_t)lane]+4)/5;
 int dest=row;
 if(row<len)dest=juce::jlimit(0,len-1,row+delta);
 else dest=juce::jlimit(len,lastSpeed,row+delta);
 if(dest==row)return;
 clearSelection();row=dest;if(realStep())lastStep[(size_t)lane]=row;
 if(!realStep())cell=0;
 refresh(true);
}
void TrackerSongPanel::navigateArea(int direction){
 // Match F1: at the upper Length boundary, Ctrl+Up changes nothing and
 // must not refresh the ComboBox or repeat "Length" through NVDA.
 if(direction==0 || (lane<3 && row<0 && direction<0))return;
 clearSelection();
 if(lane==3){if(direction<0){lane=lastOperatorLane;row=juce::jlimit(length(),length()+(song().laneRepeats[(size_t)lane]+4)/5,rememberedRow);cell=0;refresh(true);}return;}
 if(row<0){if(direction>0){row=lastStep[(size_t)lane];cell=0;logicalCell=0;}}
 else if(row<length()){
  if(direction<0){lastStep[(size_t)lane]=row;row=-1;cell=0;}
  else {lastStep[(size_t)lane]=row;row=length();cell=0;}
 }else{
  if(direction<0){row=lastStep[(size_t)lane];cell=0;logicalCell=0;}
  else {if(processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid){announce("F3 Song order");return;}rememberedRow=row;lastOperatorLane=lane;lane=3;row=-1;cell=0;}
 }
 refresh(true);
}
double TrackerSongPanel::valueNow()const{
 if(lane==3)return processor.trackerNativeMode&&cell==0?song().songRepeat:song().songEnd;
 if(row<0)return cell==0?length():song().midiNote;
 if(row==length())return song().laneRepeats[(size_t)lane];
 if(speedRow()){
  const int idx=(row-length()-1)*5+cell/2;
  if(cell%2){const auto& trans=song().laneTransposes[(size_t)lane];return idx<(int)trans.size()?trans[(size_t)idx]:0;}
  const auto& speeds=song().laneSpeeds[(size_t)lane];return idx<(int)speeds.size()?speeds[(size_t)idx]:1;
 }
 const auto* t=song().findStep(lane,row);const int id=selectedParameter();
 return t&&id>0?t->values[(size_t)id]:0.;
}
void TrackerSongPanel::currentValue(double value){
 if(!std::isfinite(value))return;
 auto& s=song();const TrackerSong before=s;double newValue=value;
 if(lane==3&&processor.trackerNativeMode&&cell==0){const int n=juce::jlimit(1,256,(int)std::round(value));if(n==s.songRepeat)return;s.songRepeat=n;
 }else if(lane==3){
  const int n=juce::jlimit(-1,99,(int)std::round(value));
  if(n==s.songEnd)return;
  s.songEnd=n;
  if(n>=0)processor.trackerEditSongs().at(n); // Ensure the Song End target exists.
 }else if(row<0){
  if(cell==0){
   const int n=juce::jlimit(1,4096,(int)std::round(value));if(n==length())return;
   s.laneLengths[(size_t)lane]=n;
   if(row>=0)row=juce::jmin(row,n-1);
  }else{
   const int n=juce::jlimit(-1,127,(int)std::round(value));if(n==s.midiNote)return;
   s.midiNote=n;
  }
 }else if(row==length()){
  const int n=juce::jlimit(1,1000,(int)std::round(value));
  if(n==s.laneRepeats[(size_t)lane])return;
  auto& speeds=s.laneSpeeds[(size_t)lane];
  speeds.resize((size_t)n,speeds.empty()?1.:speeds.back());s.laneTransposes[(size_t)lane].resize((size_t)n,0);s.laneRepeats[(size_t)lane]=n;
 }else if(speedRow()){
  const int idx=(row-length()-1)*5+cell/2;
  auto& speeds=s.laneSpeeds[(size_t)lane];
  speeds.resize(size_t(s.laneRepeats[(size_t)lane]),1.);
  if(idx<0||idx>=(int)speeds.size())return;
  if(cell%2){auto& trans=s.laneTransposes[(size_t)lane];trans.resize(size_t(s.laneRepeats[(size_t)lane]),0);const double n=trackerQuantizeTranspose(value);if(n==trans[(size_t)idx])return;trans[(size_t)idx]=n;}
  else{newValue=std::clamp(std::round(value*4.)/4.,0.25,16.);if(newValue==speeds[(size_t)idx])return;speeds[(size_t)idx]=newValue;}
 }else{
  const int id=selectedParameter();if(id<0||id==7||id==8||id==21)return;
  auto& entry=s.atStep(lane,row);
  newValue=songClampValue(id,value);
  if(id==24){const auto choices=processor.nativeFragmentChoices();if(std::find(choices.begin(),choices.end(),int(newValue))==choices.end()){announce("Invalid SID Fragment voice");return;}}
  if(id==5||id==6){
   const int pn=(int)entry.values[1];
   const auto* pattern=processor.trackerEditPatterns().find(pn);
   const int maxLength=pattern?pattern->length:16;
   if(id==5){
    newValue=std::clamp(newValue,0.,(double)maxLength-1.);
    entry.values[6]=std::clamp(entry.values[6],1.,(double)maxLength-newValue);
   }else newValue=std::clamp(newValue,1.,(double)maxLength-entry.values[5]);
  }
  if(entry.values[(size_t)id]==newValue)return;
  entry.values[(size_t)id]=newValue;
  if(id==1){
   const int pn=(int)newValue;
   const auto* pattern=processor.trackerEditPatterns().find(pn);
   entry.values[5]=0;entry.values[6]=pn>=0?(pattern?pattern->length:16):1;
  }
 }
 commitEdit(before);refresh(false);auto label=positionText(false,false);announce(label.contains(", ")?label.fromFirstOccurrenceOf(", ",false,false):label);previewCurrentStep();
}
void TrackerSongPanel::adjustValue(int direction,bool large){
 double step=large?5.:1.;
 if(lane<3&&speedRow())step=cell%2?(large?.5:.1):(large?1.25:0.25);
 else if(realStep()){
  const int id=selectedParameter();if(id==7||id==8||id==21||id<0)return;
  if(id==24){const auto choices=processor.nativeFragmentChoices();auto it=std::find(choices.begin(),choices.end(),int(valueNow()));const int pos=it==choices.end()?0:int(it-choices.begin());const int target=juce::jlimit(0,int(choices.size())-1,pos+direction*(large?5:1)*jumpSizes[size_t(jumpIndex)]);currentValue(choices[size_t(target)]);return;}
  if(id==c64tracker::fragmentBpm){const auto v=valueNow();if(direction>0&&v==0){currentValue(20);return;}if(direction<0&&v<=20){currentValue(0);return;}}
  if(const auto* p=songParam(id))step=(id==3?.1:p->step)*(large?5:1);
 }
 currentValue(valueNow()+direction*step*jumpSizes[size_t(jumpIndex)]);
}
void TrackerSongPanel::extreme(bool high){
 if(lane==3){currentValue(processor.trackerNativeMode&&cell==0?(high?256:1):(high?99:-1));return;}
 if(row<0){currentValue(cell==0?(high?4096:1):(high?127:-1));return;}
 if(row==length()){currentValue(high?1000:1);return;}
 if(speedRow()){currentValue(cell%2?(high?96:-96):(high?16:0.25));return;}
 const int id=selectedParameter();if(id==24){const auto choices=processor.nativeFragmentChoices();currentValue(high?choices.back():choices.front());return;}if(id==5||id==6){currentValue(high?1024:0);return;}
 if(const auto* p=songParam(id))currentValue(high?p->max:p->min);
}
void TrackerSongPanel::openNumeric(EditPurpose purpose,const juce::String& label,const juce::String& initial){
 editPurpose=purpose;numeric.setName(label);numeric.setText(initial,juce::dontSendNotification);
 numeric.setVisible(true);announceToActiveScreenReader(navigator,label.startsWith("Edit ")?label.substring(5):label,true);numeric.grabKeyboardFocus();numeric.selectAll();
}
void TrackerSongPanel::openCurrentNumeric(){
 if(realStep()&&selectedParameter()<0){announce("Empty step. Press Alt+Enter to add a parameter");return;}
 if(realStep()&&(selectedParameter()==7||selectedParameter()==8||selectedParameter()==21)){
  announce("Read-only Pattern information");return;
 }
 if(processor.trackerNativeMode&&realStep()&&selectedParameter()==24){
  const auto choices=processor.nativeFragmentChoices();std::vector<juce::String> labels;int current=0;
  for(size_t i=0;i<choices.size();++i){labels.push_back(processor.nativeFragmentLabel(choices[i]));if(choices[i]==int(valueNow()))current=int(i);}
  SidChipSelector::openChoices(*this,std::move(labels),"SID Fragment",current,[safe=juce::Component::SafePointer<TrackerSongPanel>(this),choices](int result){if(!safe)return;if(result>=0&&size_t(result)<choices.size())safe->currentValue(choices[size_t(result)]);safe->navigator.grabKeyboardFocus();});return;
 }
 openNumeric(EditPurpose::value,positionText(false,false).upToFirstOccurrenceOf(", ",false,false),number(valueNow()));
}
void TrackerSongPanel::insertSelectedParameter(bool remain){
 if(!realStep()){announce("Select a Song step first");return;}
 const TrackerSong before=song();
 auto& entry=song().atStep(lane,row);
 const int id=pickerParameters()[(size_t)juce::jlimit(0,(int)pickerParameters().size()-1,pickerIndex)].id;
 const auto prior=entry.visible();
 const int insertPos=std::min(cell,(int)prior.size());
 int groupPos=0;
 for(int i=0;i<insertPos;++i)
  if(prior[(size_t)i]!=5&&prior[(size_t)i]!=6&&prior[(size_t)i]!=7&&prior[(size_t)i]!=8&&prior[(size_t)i]!=21)++groupPos;
 const bool added=entry.insert(id,groupPos);
 if(added){
  const auto after=entry.visible();
  const auto it=std::find(after.begin(),after.end(),id);
  cell=(int)std::distance(after.begin(),it);logicalCell=cell;
  commitEdit(before);
 }
 if(!remain){picker=false;clearSelection();refresh(false);}
 else refresh(false); // Do not mask the insertion announcement with the picker label.
 announce(juce::String(pickerParameters()[(size_t)pickerIndex].name)+(added?" inserted":" already present"));
}
void TrackerSongPanel::eraseCurrent(){
 if(lane<3&&row<0&&cell==1&&song().midiNote>=0){
  const TrackerSong before=song();song().midiNote=-1;commitEdit(before);refresh(true);return;
 }
 if(!realStep())return;
 const int id=selectedParameter();if(id<0||id==7||id==8||id==21)return;
 const TrackerSong before=song();
 auto& a=song().lanes[(size_t)lane];const auto it=a.find(row);if(it==a.end())return;
 if(!it->second.erase(id))return;
 if(it->second.empty())a.erase(it);
 commitEdit(before);refresh(true);
}
void TrackerSongPanel::resetCurrentValue(){
 if(picker)return; // Picker contains parameter names, not editable values.
 if(lane==3){currentValue(processor.trackerNativeMode&&cell==0?1.:-1.);return;}
 if(row<0){currentValue(cell==0?16.:-1.);return;}
 if(row==length()){currentValue(1.);return;}
 if(speedRow()){currentValue(cell%2?0.:1.);return;}
 const int id=selectedParameter();
 if(id<=0||id==7||id==8||id==21)return; // read-only cells
 const auto* step=song().findStep(lane,row);
 if(step==nullptr || !step->contains(id))return;
 currentValue(songDefaultValue(id));
}
void TrackerSongPanel::commitEdit(const TrackerSong& before){
 const int slot=processor.trackerEditSongs().activeSong;
 if(processor.trackerNativeMode){const unsigned chip=processor.trackerNativeChip;const int key=slot+100;
  history.record(key,chip==0?before:processor.trackerNativeSongs[0].at(slot));
  pairedHistory.record(key,chip==1?before:processor.trackerNativeSongs[1].at(slot));
 }else history.record(slot,before);
 processor.commitSongState();
}
void TrackerSongPanel::extendSelection(int delta){
 if(!realStep())return;
 if(!selectionActive())selectionAnchor=selectionEnd=row;
 else {const int next=juce::jlimit(0,length()-1,selectionEnd+delta);if(next==selectionEnd)return;selectionEnd=next;row=selectionEnd;lastStep[(size_t)lane]=row;}
 refresh(false);
 const auto [a,b]=selectionBounds();
 announce((a==b?"Step "+juce::String(a):"Steps "+juce::String(a)+" to "+juce::String(b))+" selected. "+positionText());
}
void TrackerSongPanel::copyWholeSong(){
 clipboard.copySong(processor.trackerEditSongs().activeSong,song());otherSongClipboard.reset();
 if(processor.trackerNativeMode&&processor.trackerNativeConfig.dual){const auto* other=processor.trackerNativeSongs[1-processor.trackerNativeChip].find(processor.trackerEditSongs().activeSong);if(other)otherSongClipboard=*other;else{otherSongClipboard=TrackerSong{};otherSongClipboard->laneLengths={1,1,1};}}
 announce(processor.trackerNativeMode?"Pattern copied":"Song copied");
}
void TrackerSongPanel::copySelected(bool cut){
 if(!realStep()){announce("Select a Song step");return;}
 if(selectionActive()){
  const auto [a,b]=selectionBounds();
  clipboard.copySteps(processor.trackerEditSongs().activeSong,lane,a,b,song());
  if(cut){const TrackerSong before=song();eraseSongSteps(song(),lane,a,b);commitEdit(before);clearSelection();refresh(false);}
  announce(juce::String(b-a+1)+(cut?" Song steps cut":" Song steps copied"));return;
 }
 const int id=selectedParameter();const auto* src=song().findStep(lane,row);
 if(!src||id<0){announce("Empty Song step");return;}
 if(id==7||id==8||id==21){announce("Read-only Pattern information");return;}
 clipboard.copyParameter(processor.trackerEditSongs().activeSong,lane,row,id,*src);
 if(cut){eraseCurrent();announce("Song parameter cut");}else announce("Song parameter copied");
}
void TrackerSongPanel::pasteClipboard(){
 const auto mode=clipboard.mode;const TrackerSong before=song();
 if(mode==TrackerSongClipboard::Mode::wholeSong){
  if(!clipboard.pasteSong(song()))return;
  clearSelection();row=0;cell=logicalCell=0;lane=0;
  commitEdit(before);
  if(processor.trackerNativeMode&&processor.trackerNativeConfig.dual&&otherSongClipboard){auto& other=processor.trackerNativeSongs[1-processor.trackerNativeChip].at(processor.trackerEditSongs().activeSong);const auto name=other.name;other=*otherSongClipboard;other.name=name;processor.commitSongState();}
  refresh(false);announce("Song pasted; destination name preserved");return;
 }
 if(!realStep()){announce("Select a Song step");return;}
 if(mode==TrackerSongClipboard::Mode::steps){
  const int n=clipboard.pasteSteps(song(),lane,row);
  if(n<1){announce("No Song steps pasted");return;}
  clearSelection();commitEdit(before);refresh(true);announce(juce::String(n)+" Song steps pasted");return;
 }
 if(mode==TrackerSongClipboard::Mode::parameter){
  if(clipboard.sourceSong==processor.trackerEditSongs().activeSong&&clipboard.sourceLane==lane&&clipboard.sourceStep==row){
   announce("Cannot paste parameter in its source step");return;
  }
  if(!clipboard.pasteParameter(song(),lane,row,cell)){announce("Song parameter already present");return;}
  auto* entry=song().findStep(lane,row);
  if(entry){const auto visible=entry->visible();const auto it=std::find(visible.begin(),visible.end(),clipboard.parameterId);
   if(it!=visible.end())cell=logicalCell=(int)std::distance(visible.begin(),it);}
  commitEdit(before);refresh(true);return;
 }
 announce("Nothing to paste");
}
void TrackerSongPanel::clearSelected(){
 if(!realStep())return;
 const TrackerSong before=song();
 if(selectionActive()){
  const auto [a,b]=selectionBounds();eraseSongSteps(song(),lane,a,b);clearSelection();
 }else {if(song().lanes[(size_t)lane].erase(row)==0)return;}
 cell=logicalCell=0;commitEdit(before);refresh(false);announce("Song steps cleared");
}
void TrackerSongPanel::reorder(int direction){
 if(!realStep())return;
 const int id=selectedParameter();if(id<0)return;
 const TrackerSong before=song();auto& step=song().atStep(lane,row);
 if(!moveSongParameter(step,id,direction))return;
 const auto vis=step.visible();const auto it=std::find(vis.begin(),vis.end(),id);
 cell=logicalCell=(int)std::distance(vis.begin(),it);
 commitEdit(before);refresh(true);
}
void TrackerSongPanel::undoRedo(bool redo){
 const int slot=processor.trackerEditSongs().activeSong;
 const bool native=processor.trackerNativeMode;
 auto& primary=native?processor.trackerNativeSongs[0].at(slot):song();
 if(!history.restore(slot+(native?100:0),primary,redo)){
  announce(redo?"Nothing to redo":"Nothing to undo");return;
 }
 if(native)pairedHistory.restore(slot+100,processor.trackerNativeSongs[1].at(slot),redo);
 clearSelection();if(lane<3){row=juce::jlimit(-1,song().laneLengths[(size_t)lane],row);}
 processor.commitSongState();refresh(false);
 announce(redo?"Redo Song":"Undo Song");
}
void TrackerSongPanel::mixVolume(int delta){
 if(processor.trackerNativeMode)return;
 const int op=lane<3?lane:lastOperatorLane;
 const TrackerSong before=song();const int next=juce::jlimit(0,100,song().mixerVolumes[(size_t)op]+delta);
 if(next==song().mixerVolumes[(size_t)op])return;
 song().mixerVolumes[(size_t)op]=next;commitEdit(before);
 announce("Operator "+juce::String(op+1)+" Song Volume, "+juce::String(next)+" percent");
}
void TrackerSongPanel::toggleMuteSolo(bool solo){
 const int op=lane<3?lane:lastOperatorLane;
 if(processor.trackerNativeMode){const bool enabled=processor.toggleNativeTrackerMonitorMix(unsigned(op),solo);announce("Operator "+juce::String(op+1)+(solo?", solo":", mute")+(enabled?", on":", off"));return;}
 const TrackerSong before=song();
 if(solo){
  song().mixerSoloLane=(song().mixerSoloLane==op+1?0:op+1);
  if(song().mixerSoloLane) song().mixerMuteMask &= ~(1<<op);
 }else{
  song().mixerMuteMask^=(1<<op);
  if(song().mixerMuteMask&(1<<op))if(song().mixerSoloLane==op+1)song().mixerSoloLane=0;
 }
 commitEdit(before);
 announce("Operator "+juce::String(op+1)+(solo?(song().mixerSoloLane==op+1?", solo":", solo off"):
  ((song().mixerMuteMask&(1<<op))?", mute":", mute off")));
}
void TrackerSongPanel::renameSong(){
 openNumeric(EditPurpose::songName,"Rename Song "+juce::String(processor.trackerEditSongs().activeSong),
  juce::String::fromUTF8(song().name.c_str()));
}
bool TrackerSongPanel::keyPressed(const juce::KeyPress& k){return handle(k,false);}
bool TrackerSongPanel::handle(const juce::KeyPress& inputKey,bool editing){
 if(processor.trackerNativeMode && shortcuts::fromKey(inputKey)==shortcuts::Chord{'I',shortcuts::ctrl|shortcuts::alt|shortcuts::shift}){
  if(onNewC64Project)onNewC64Project();return true;
 }
 if(lastHistoryEpoch!=processor.trackerHistoryEpoch.load())restoreAfterPreset(true);
 if(editing&&shortcuts::isHostUndoKey(inputKey))return false;
 const auto& configured=shortcutSettings?*shortcutSettings:defaultShortcuts;
 if(!editing&&!menuDispatch&&processor.trackerNativeMode&&configured.matches("songKeyExport",shortcuts::fromKey(inputKey))){if(onNativeExport)onNativeExport();return true;}
 if(!editing&&!menuDispatch){const auto hot=menuHotkey(shortcuts::fromKey(inputKey),configured,shortcuts::songScope);if(hot){menus.open(hot==1);return true;}}
 const auto mapped=(editing||menuDispatch)?std::optional<juce::KeyPress>{inputKey}:shortcuts::trackerActionKey(configured,inputKey,shortcuts::songScope,picker||orderPicker);
 if(!mapped)return true;const auto& k=*mapped;
 if(processor.trackerNativeMode&&!editing){
  const auto chord=shortcuts::fromKey(k);const auto mods=shortcuts::ctrl|shortcuts::alt|shortcuts::shift;
  if(chord==shortcuts::Chord{'P',mods}){if(onProjectProperties)onProjectProperties();return true;}
  if(chord==shortcuts::Chord{juce::KeyPress::upKey,mods}||chord==shortcuts::Chord{juce::KeyPress::downKey,mods}){
   auto& c=processor.trackerNativeConfig;const auto n=c.adjacentStepFrames(chord.code==juce::KeyPress::upKey?1:-1);
   if(n){processor.setNativeTrackerTempo(n);announce(c64TempoLabel(c,n));}return true;
  }
 }
 if(orderMode)return handleOrder(k,editing);
 if(!editing&&shortcuts::isHostUndoKey(k)){picker=false;search.reset();undoRedo(k.getModifiers().isShiftDown());return true;}
 const auto m=k.getModifiers();const int code=k.getKeyCode();
 if(processor.trackerNativeMode&&code==juce::KeyPress::tabKey&&!m.isCtrlDown()){if(!editing)navigator.grabKeyboardFocus();return true;}
 const auto letter=[&](char c){return trackerShortcutLetterMatches(code,(int)k.getTextCharacter(),c,m.isCtrlDown());};
 if(processor.trackerNativeMode&&!editing&&defaultShortcuts.matches("trackerPagePlaybackMode",shortcuts::fromKey(k))){announce(processor.toggleNativeTrackerPlaybackMode());return true;}
 if(processor.trackerNativeMode&&!editing&&!m.isShiftDown()&&m.isCtrlDown()&&m.isAltDown()&&(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::spaceKey)){
  if(processor.nativeTrackerCursorSlot!=processor.trackerEditSongs().activeSong||processor.nativeTrackerCursorPattern!=false||processor.nativeTrackerCursorChip!=processor.trackerNativeChip)processor.followNativeTrackerStep(false,realStep()?row:0,lane);
  if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){const auto message=processor.seekNativeTracker(false,(code==juce::KeyPress::leftKey?-1:1)*processor.nativeTrackerSeekSeconds.load());if(message.isNotEmpty())announce(message);return true;}
  if(code==juce::KeyPress::spaceKey){const auto message=processor.seekNativeTracker(false,0,true);if(message.isNotEmpty())announce(message);return true;}
 }
 if(processor.trackerNativeMode&&!editing&&!m.isCtrlDown()&&m.isAltDown()&&!m.isShiftDown()&&letter('v')){
  auto* dialog=new KeyboardAlertWindow("Scrub interval","Seconds, 1 to 60",juce::MessageBoxIconType::NoIcon,this);
  dialog->addTextEditor("seconds",juce::String(processor.nativeTrackerSeekSeconds.load()),"Seconds");
  dialog->addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));dialog->interceptEscapeFromChildren();
  dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<TrackerSongPanel>(this),dialog](int result){if(!safe)return;if(result==1){const int n=dialog->getTextEditorContents("seconds").getIntValue();if(n>=1&&n<=60){safe->processor.nativeTrackerSeekSeconds.store(n);safe->announce(juce::String(n)+" seconds");}else safe->announce("Invalid interval. Enter 1 to 60 seconds");}safe->navigator.grabKeyboardFocus();}),true);return true;
 }
 if(processor.trackerNativeMode&&!m.isShiftDown()&&(m.isCtrlDown()!=m.isAltDown())&&letter('t')){monitor.enter();return true;}
 if(processor.trackerNativeMode&&!editing&&m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&letter('h')){
  if(processor.trackerNativeConfig.dual){
   const int oldLength=length(),oldRow=row;
   processor.switchTrackerNativeChip();clipboard={};otherSongClipboard.reset();clearSelection();
   if(oldRow>=0&&oldRow<oldLength)row=std::min(oldRow,length()-1);
   else if(oldRow>=oldLength)row=length()+std::min(oldRow-oldLength,(song().laneRepeats[(size_t)lane]+4)/5);
   refresh(false);announce(positionText(true));
  }return true;
 }
 if(!editing&&m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('s')){if(onPresetBrowser)onPresetBrowser(true);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&letter('a')){if(onAbout)onAbout();return true;}
 if(editing){
  if(trackerNumericNavigation(inputKey)!=NumericKey::none&&(editPurpose==EditPurpose::value||editPurpose==EditPurpose::songNumber||editPurpose==EditPurpose::stepNumber)){
   double lo=0,hi=0,step=1,value=0;bool valid=true;std::vector<double> choices;
   if(editPurpose==EditPurpose::songNumber){hi=TrackerSongBank::maxSongs-1;value=processor.trackerEditSongs().activeSong;}
   else if(editPurpose==EditPurpose::stepNumber){hi=length()-1;value=std::clamp(row,0,length()-1);}
   else{
    value=valueNow();
    if(lane==3){if(processor.trackerNativeMode&&cell==0){lo=1;hi=256;}else{lo=-1;hi=99;}}
    else if(row<0){lo=cell==0?1:-1;hi=cell==0?4096:127;}
    else if(row==length()){lo=1;hi=1000;}
    else if(speedRow()){lo=cell%2?-96:.25;hi=cell%2?96:16;step=cell%2?.01:.25;}
    else{
     const int id=selectedParameter();
     if(id==5||id==6){
      const auto* entry=song().findStep(lane,row);const auto* pat=entry?processor.trackerEditPatterns().find(int(entry->values[1])):nullptr;const int maxLength=pat?pat->length:16;
      lo=id==5?0:1;hi=id==5?maxLength-1:std::max(1.,double(maxLength)-(entry?entry->values[5]:0.));
     }else if(const auto* d=songParam(id)){lo=d->min;hi=d->max;step=d->step;if(id==c64tracker::fragmentBpm){choices.push_back(0);for(double n=20;n<=hi;n+=step)choices.push_back(n);}}
     else valid=false;
    }
   }
   if(valid&&handleTrackerNumericKeys(numeric,inputKey,value,lo,hi,step,jumpSizes[size_t(jumpIndex)],choices))return true;
  }
  if(code==juce::KeyPress::returnKey){
   const auto input=numeric.getText().trim();
   const bool savingSong=editPurpose==EditPurpose::saveSongName;
   const bool savingAll=editPurpose==EditPurpose::saveAllSongsName;
   if((savingSong||savingAll)&&input.isEmpty()){
    announceToActiveScreenReader(numeric,"Enter a Song file name");return true;
   }
   numeric.setVisible(false);navigator.grabKeyboardFocus();
   if(savingSong||savingAll){
    const auto documents=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    juce::String result;
    if(savingAll){
     songpkg::exportAllSongs(processor.trackerEditSongs(),processor.trackerEditPatterns(),documents,result,input);
    }else{
     // Saving a named single Song updates its internal name only if the write succeeds.
     const TrackerSong before=song();
     auto displayName=input;
     if(displayName.endsWithIgnoreCase(".biscot1-song"))
      displayName=displayName.dropLastCharacters(juce::String(".biscot1-song").length());
     song().name=displayName.toStdString();
     if(songpkg::exportSong(processor.trackerEditSongs(),processor.trackerEditPatterns(),documents,result,input)){
      if(before.name!=song().name)commitEdit(before);
     }else song().name=before.name;
    }
    announce(result);return true;
   }
   if(editPurpose==EditPurpose::songName){
    const TrackerSong before=song();
    auto clean=input.replace("\r"," ").replace("\n"," ").replace("\t"," ").trim();
    song().name=clean.toStdString();
    if(before.name!=song().name)commitEdit(before);
    announce(song().name.empty()?"Song name cleared":"Song renamed, "+clean);
    return true;
   }
   double n=0;
   if(input.isEmpty()||!parseTrackerManualNumeric(input.toStdString(),n)){
    announce("Invalid number");return true;
   }
   if(editPurpose==EditPurpose::value)currentValue(n);
   else if(n==std::round(n)){
    const int value=(int)std::clamp(n,-1.,4096.);
    if(editPurpose==EditPurpose::songNumber)changeSong(value);
    else if(value>=0&&lane<3&&value<length()){
     clearSelection();row=value;lastStep[(size_t)lane]=row;cell=0;logicalCell=0;refresh(true);
    }else announce("Invalid step number");
   }else announce("Enter an integer number");
   if(shortcutEdit){shortcutEdit=false;lane=shortcutLane;row=shortcutRow;cell=shortcutCell;logicalCell=cell;refresh(false);announce(positionText(true));}
   return true;
  }
  if(code==juce::KeyPress::escapeKey){numeric.setVisible(false);navigator.grabKeyboardFocus();
   if(shortcutEdit){shortcutEdit=false;lane=shortcutLane;row=shortcutRow;cell=shortcutCell;logicalCell=cell;refresh(false);}restoreNativeFocus();return true;}
  return false;
 }
 if(code==juce::KeyPress::escapeKey){
  if(picker){picker=false;search.reset();refresh(true);return true;}
  close();if(onExit)onExit();return true;
 }
 if(m.isAltDown()&&letter('q')){close();if(onExit)onExit();return true;}
 if(processor.trackerNativeMode&&m.isShiftDown()&&!m.isCtrlDown()&&!m.isAltDown()&&code==juce::KeyPress::returnKey)return true;
 if(processor.trackerNativeMode&&code==32&&!m.isAltDown()&&!m.isShiftDown()){const auto message=processor.toggleNativeTracker(false,realStep()?row:0,m.isCtrlDown(),lane);if(message.isNotEmpty())announce(message);return true;}
 const auto shortcut=shortcuts::fromKey(k);
 const auto& bindings=defaultShortcuts;
 if(bindings.matches("trackerPagePattern",shortcut)){close(true);if(onPattern)onPattern();return true;}
 if(bindings.matches("trackerPageSong",shortcut)){announce(positionText(true));return true;}
 if(processor.trackerNativeMode&&bindings.matches("trackerPageOrder",shortcut)){
  if(!processor.trackerNativeConfig.fixedPatternGrid){showC64SongOrderDialog(*this,processor,[safe=juce::Component::SafePointer<TrackerSongPanel>(this)](const juce::String& result){if(safe){safe->restoreNativeFocus();if(result.isNotEmpty())safe->announce(result);}});return true;}
  openOrder();return true;}

 if(shortcut==shortcuts::Chord{juce::KeyPress::F1Key,0}||shortcut==shortcuts::Chord{juce::KeyPress::F2Key,0})return true;
 if(code==32){
  if(processor.sidTransportBlocksSong()){announce("Song Transport Stop. SID Player active");return true;}
  if(m.isCtrlDown()){
   if(processor.songPlaybackStatus.load(std::memory_order_relaxed)==1){
    processor.requestSongPause();
    if(lane<3){const int audible=processor.songAudibleRows[(size_t)lane].load(std::memory_order_relaxed);
     if(audible>=0){row=juce::jlimit(0,length()-1,audible);lastStep[(size_t)lane]=row;cell=logicalCell=0;}}
    refresh();announce("Song paused. "+positionText());
   }else announce("Song is not playing");
  }else{
   if(processor.songPlaybackStatus.load(std::memory_order_relaxed)==1){
    // Stop is the inverse of F2 Space Play: even if Song End passed through
    // several songs, return to the exact song, lane, row and cell at Play.
    processor.requestSongStop();
    restoreManualPlayOrigin();
    announce("Song "+juce::String(processor.trackerEditSongs().activeSong)+" stopped. Returned to Play start. "+positionText());
   }else{
    rememberManualPlayOrigin();
    processor.commitSongState();
    processor.requestSongStart(lane<3&&realStep()?row:0);
    announce("Song playback started from step "+juce::String(lane<3&&realStep()?row:0));
   }
  }return true;
 }
 if(m.isAltDown()&&!m.isCtrlDown()&&letter('b'))return true; // disabled and silent inside Alt+Q
 const auto matches=[&](const char* id){
  if(bindings.matches(id,shortcut))return true;
  // Preserve the legacy Shift variants when the original assignment is unchanged.
  const int index=shortcuts::indexOf(id);
  const auto original=shortcuts::definitions[size_t(index)].original;
  const bool legacyShift=true;
  return legacyShift&&configured.get(id)==original&&shortcut==shortcuts::Chord{original.code,original.mods|shortcuts::shift}&&bindings.assigned(shortcut,shortcuts::songScope)<0;
 };
 if(matches("songSaveAll")){
  if(processor.trackerNativeMode){if(onOpenFragment){int slot=-1;if(realStep())if(const auto* entry=song().findStep(lane,row);entry&&entry->contains(24)&&entry->values[24]>=0)slot=int(entry->values[24]);onOpenFragment(slot);}else if(onPresetBrowser)onPresetBrowser(true);return true;}
  openNumeric(EditPurpose::saveAllSongsName,
   "Save all 100 Songs file name. Enter to save; Escape to cancel", "All_Songs");
  return true;
 }
#if defined(BISCOT_PORTABLE_PLAYER)
 if(processor.trackerNativeMode&&shortcut==shortcuts::Chord{'S',shortcuts::ctrl|shortcuts::shift}&&onPortableSaveAs){onPortableSaveAs();return true;}
#endif
 if(matches("songSave")){
  if(processor.trackerNativeMode){if(onPresetBrowser)onPresetBrowser(true);return true;}
  const auto songName=juce::String::fromUTF8(song().name.c_str());
  openNumeric(EditPurpose::saveSongName,
   "Save current Song file name. Enter to save; Escape to cancel",
   songName.isNotEmpty()?songName:"Song_"+juce::String(processor.trackerEditSongs().activeSong));
  return true;
 }
 if(matches("songOpen")){
  if(processor.trackerNativeMode){
   if(onPresetBrowser)onPresetBrowser(false);
   return true;}
  if(onLibraryBrowser)onLibraryBrowser();else announce("Library browser unavailable");
  return true;
 }
 if(!m.isCtrlDown()&&code==juce::KeyPress::tabKey){announce(positionText(true));return true;}
 if(!picker&&m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&code==juce::KeyPress::returnKey){
  const juce::String label=processor.trackerNativeMode&&processor.trackerNativeConfig.fixedPatternGrid?"Pattern":"Song";openNumeric(EditPurpose::songNumber,label,juce::String(processor.trackerEditSongs().activeSong));return true;
 }
 // Direct F1/F2-compatible numeric shortcuts. Keep the original cursor
 // and restore it after Enter or Escape, including when editing from steps.
 if(!picker&&!m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()){if(letter('m')){toggleMuteSolo(false);return true;}if(letter('s')){toggleMuteSolo(true);return true;}}
 if(!picker && !m.isCtrlDown() && !m.isAltDown() && lane<3){
  char command=0;
  if(m.isShiftDown()){if(letter('m'))command='m';else if(letter('s'))command='s';}
  else for(char c:{'l','p','r','d'})if(letter(c)){command=c;break;}
#if defined(BISCOT_PORTABLE_PLAYER)
  if(command=='m')return true;
#endif
  if(command){
   shortcutLane=lane;shortcutRow=row;shortcutCell=cell;shortcutEdit=true;
   if(command=='l'||command=='m'){row=-1;cell=command=='l'?0:1;}
   else if(command=='p'||command=='r'){row=length();cell=0;}
   else {row=length()+1;cell=0;}
   refresh(false);openCurrentNumeric();
   if(!numeric.isVisible()){shortcutEdit=false;row=shortcutRow;cell=shortcutCell;refresh(false);}
   return true;
  }
 }
 // F2: direct regions, slot changes, skipping empty rows.
 if(!picker&&m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&code>='1'&&code<='3'){
  if(realStep())lastStep[size_t(lane)]=row;const int saved=logicalCell;clearSelection();setCursorRegion(code-'1');if(code=='2')cell=logicalCell=saved;refresh(true);return true;
 }
 if(!picker&&m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey)){
  changeSong(processor.trackerEditSongs().activeSong+(code==juce::KeyPress::upKey?-1:1));return true;
 }
 if(!picker&&m.isCtrlDown()&&m.isAltDown()&&!m.isShiftDown()&&(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey)){
  if(realStep()){const int d=code==juce::KeyPress::upKey?-1:1;for(int n=row+d;n>=0&&n<length();n+=d){const auto* step=song().findStep(lane,n);if(step&&!step->empty()){clearSelection();row=n;lastStep[size_t(lane)]=row;refresh(true);break;}}}return true;
 }
  // Operator switching also works in headers and repeat rows.
 if(!picker&&!m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&code>='1'&&code<='4'){
  changeLane(code-'1');
  return true;
 }
 if(!picker&&m.isCtrlDown()&&!m.isAltDown()&&letter('j')){
  if(lane<3)openNumeric(EditPurpose::stepNumber,"Go to Song step 0 to "+juce::String(length()-1),juce::String(juce::jlimit(0,length()-1,row)));
  return true;
 }
 if(!picker){
  if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('r')){renameSong();return true;}
  if(m.isCtrlDown()&&m.isShiftDown()&&m.isAltDown()&&letter('c')){copyWholeSong();return true;}
  if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('c')){if(!realStep())copyWholeSong();else copySelected(false);return true;}
  if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('x')){copySelected(true);return true;}
  if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&letter('v')){pasteClipboard();return true;}
  if(m.isCtrlDown()&&m.isShiftDown()&&!m.isAltDown()&&letter('v')){if(clipboard.mode==TrackerSongClipboard::Mode::wholeSong)pasteClipboard();else announce("Song clipboard empty");return true;}
  if(m.isCtrlDown()&&m.isShiftDown()&&m.isAltDown()&&code==juce::KeyPress::deleteKey){
   confirmTrackerReset(*this,processor,"Song",[safe=juce::Component::SafePointer<TrackerSongPanel>(this)]{if(safe){const TrackerSong before=safe->song();safe->song()=TrackerSong{};safe->clearSelection();safe->row=-1;safe->cell=safe->logicalCell=0;safe->commitEdit(before);safe->refresh(false);safe->navigator.grabKeyboardFocus();safe->announce("Song initialized");}},[safe=juce::Component::SafePointer<TrackerSongPanel>(this)](const juce::String& text){if(safe){safe->navigator.grabKeyboardFocus();safe->announce(text);}});return true;
  }
  if(m.isCtrlDown()&&m.isShiftDown()&&!m.isAltDown()&&code==juce::KeyPress::deleteKey){
   if(lane<3){const TrackerSong before=song();song().lanes[(size_t)lane].clear();clearSelection();
    commitEdit(before);refresh(false);announce("Song section cleared");}return true;
  }
  if(m.isCtrlDown()&&!m.isShiftDown()&&!m.isAltDown()&&code==juce::KeyPress::deleteKey){clearSelected();return true;}
  if(m.isShiftDown()&&!m.isCtrlDown()&&!m.isAltDown()&&lane<3){
   if(code==juce::KeyPress::upKey){extendSelection(-1);return true;}
   if(code==juce::KeyPress::downKey){extendSelection(1);return true;}
   if(code==juce::KeyPress::pageUpKey){extendSelection(-5);return true;}
   if(code==juce::KeyPress::pageDownKey){extendSelection(5);return true;}
  }
  if(m.isCtrlDown()&&!m.isShiftDown()&&!m.isAltDown()&&code==juce::KeyPress::leftKey){reorder(-1);return true;}
  if(m.isCtrlDown()&&!m.isShiftDown()&&!m.isAltDown()&&code==juce::KeyPress::rightKey){reorder(1);return true;}
  if(!m.isCtrlDown()&&!m.isAltDown()){
   if(code=='+'){mixVolume(1);return true;}
   if(code=='-'){mixVolume(-1);return true;}
  }
 }
 if(picker){
  if(code==juce::KeyPress::returnKey){insertSelectedParameter(m.isCtrlDown());return true;}
  int move=0;
  if(code==juce::KeyPress::upKey)move=-1;
  if(code==juce::KeyPress::downKey)move=1;
  if(code==juce::KeyPress::leftKey)move=-8;
  if(code==juce::KeyPress::rightKey)move=8;
  if(code==juce::KeyPress::pageUpKey)move=-5;
  if(code==juce::KeyPress::pageDownKey)move=5;
  if(code==juce::KeyPress::homeKey)move=-(pickerIndex%8);
  if(code==juce::KeyPress::endKey)move=std::min(7-pickerIndex%8,(int)pickerParameters().size()-1-pickerIndex);
  if(m.isCtrlDown()&&code==juce::KeyPress::homeKey)move=-pickerIndex;
  if(m.isCtrlDown()&&code==juce::KeyPress::endKey)move=(int)pickerParameters().size()-1-pickerIndex;
  if(move){
   // Match the F1 Pattern picker: a clamped movement that does not change
   // the selected parameter must be completely silent for NVDA/OSARA.
   const int next=juce::jlimit(0,(int)pickerParameters().size()-1,pickerIndex+move);
   if(next!=pickerIndex){pickerIndex=next;search.reset();refresh(true);}
   return true;
  }
  if(const auto ch=biscotParameterSearchCharacter(k);ch!=0){
   const int found=search.next((wchar_t)ch,pickerIndex,(int)pickerParameters().size(),m.isShiftDown()?-1:1,
    juce::Time::getMillisecondCounter(),[this](int i){return std::wstring(juce::String(pickerParameters()[(size_t)i].name).toWideCharPointer());});
   if(found>=0){pickerIndex=found;refresh(true);}return true;
  }
  return true;
 }
 if(m.isAltDown()&&!m.isCtrlDown()&&letter('e')){openCurrentNumeric();return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey)){int next=juce::jlimit(0,int(jumpSizes.size())-1,jumpIndex+(code==juce::KeyPress::leftKey?-1:1));if(next!=jumpIndex){jumpIndex=next;announce("Increment "+juce::String(jumpSizes[size_t(jumpIndex)]));}return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::upKey){adjustValue(1);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::downKey){adjustValue(-1);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::pageUpKey){adjustValue(1,true);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::pageDownKey){adjustValue(-1,true);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::homeKey){extreme(true);return true;}
 if(m.isAltDown()&&!m.isCtrlDown()&&code==juce::KeyPress::endKey){extreme(false);return true;}
 if(code==juce::KeyPress::returnKey&&!m.isCtrlDown()&&!m.isShiftDown()){
  if(m.isAltDown()&&realStep()){picker=true;search.reset();refresh(true);}else openCurrentNumeric();
  return true;
 }
 if(!m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&
    code==juce::KeyPress::backspaceKey){resetCurrentValue();return true;}
 if(code==juce::KeyPress::deleteKey){if(selectionActive())clearSelected();else eraseCurrent();return true;}
 // Region navigation moved to Ctrl+Up/Down; keep Ctrl+Home/End inert in F2 grid.
 if(m.isCtrlDown()&&!m.isAltDown()&&
    (code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey))return true;
 if(code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey){
  const bool first=code==juce::KeyPress::homeKey;
  if(lane==3)return true;
  const int priorRow=row,priorCell=cell;
  if(row<0)return true; // Same as F1: header cells use Left/Right, not Home/End.
  else if(realStep()){row=first?0:length()-1;lastStep[(size_t)lane]=row;}
  else if(row>=length()){row=first?length():length()+(song().laneRepeats[(size_t)lane]+4)/5;cell=0;}
  if(row!=priorRow||cell!=priorCell)refresh(true);return true;
 }
 if(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey||
    code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey){
  vertical((code==juce::KeyPress::upKey?-1:code==juce::KeyPress::downKey?1:code==juce::KeyPress::pageUpKey?-5:5));return true;
 }
 if(code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey){
  const int next=juce::jlimit(0,visibleCount()-1,cell+(code==juce::KeyPress::leftKey?-1:1));
  if(next!=cell){clearSelection();cell=next;if(realStep())logicalCell=cell;refresh(false);announce(positionText(false,false));}return true;
 }
 return true; // keep the Alt+Q keyboard focus inside the native Song grid
}
}

namespace biscot {
int TrackerSongPanel::cursorRegion() const {
 if(lane>=3||row<0)return 0;
 if(row<length())return 1;
 return row==length()?2:3;
}
void TrackerSongPanel::setCursorRegion(int region){
 if(lane>=3)lane=lastOperatorLane;
 if(region==0)row=-1;
 else if(region==1)row=juce::jlimit(0,length()-1,lastStep[(size_t)lane]);
 else if(region==2)row=length();
 else row=length()+1;
 cell=region==1?logicalCell:0;refresh(false);
}
}
