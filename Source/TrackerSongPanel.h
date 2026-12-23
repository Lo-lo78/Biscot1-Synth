// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ShortcutPreferences.h"
#include "CommandMenus.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "TrackerC64Monitor.h"
#include "TrackerSongParameters.h"
#include "TrackerSongEditing.h"
#include "IncrementalParameterSearch.h"
#include "ScreenReaderAnnouncer.h"
#include <array>
#include <functional>
#include <vector>

namespace biscot {
// F2 Song: native three-lane editing and first audible playback milestone.
// Standalone Song exports and advanced Song effects remain separate phases.
class TrackerSongPanel final:public juce::Component,private juce::Timer {
public:
 explicit TrackerSongPanel(BiscotProcessor&);
 void resized() override;
 void paint(juce::Graphics&) override;
 std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
 bool keyPressed(const juce::KeyPress&) override;
 void open();
 void openOrder();
 int cursorRegion() const;
 void setCursorRegion(int region);
 void restoreAfterPreset(bool clearHistory=true);
 unsigned lastHistoryEpoch=0;
 void restoreNativeFocus(){auto& target=numeric.isVisible()?static_cast<juce::Component&>(numeric):static_cast<juce::Component&>(navigator);if(target.isShowing()&&!juce::Component::getCurrentlyModalComponent()){target.grabKeyboardFocus();if(target.hasKeyboardFocus(false))if(auto* handler=target.getAccessibilityHandler())handler->grabFocus();if(target.hasKeyboardFocus(false)&&!numeric.isVisible())announce(orderMode?orderText():positionText(true));}}
 void suspendForLibrary();
 void announceLibraryResult(const juce::String&);
 void close(bool preserveSongTransport=false);
 std::function<void()> onPattern, onExit,onNativeExport;
 const shortcuts::Settings* shortcutSettings=nullptr;
 std::function<void()> onLibraryBrowser;
 std::function<void()> onAbout,onShortcutEdit,onMenuExport,onMidiDevice;
 std::function<void(int)> onNativeFileAction;
 CommandMenus menus;bool menuDispatch=false;
 std::function<void(const juce::String&)> onWorkspaceTitle;
 std::function<void(bool)> onShortcutFile;
 std::function<void(int)> onOpenFragment;
 std::function<void(bool)> onPresetBrowser;
 std::function<void()> onNewC64Project,onProjectProperties;
#if defined(BISCOT_PORTABLE_PLAYER)
 std::function<void()> onPortableSaveAs;
#endif
private:
 const shortcuts::Settings defaultShortcuts;
 int lastNativeAuditionRow=-1,lastNativeAuditionLane=-1;unsigned lastNativeAuditionChip=99;
 struct Navigator:juce::ComboBox {
  explicit Navigator(TrackerSongPanel& p):owner(p){}
  bool keyPressed(const juce::KeyPress& k) override{return owner.handle(k,false);}
  TrackerSongPanel& owner;
 } navigator;
 struct Numeric:juce::TextEditor {
  explicit Numeric(TrackerSongPanel& p):juce::TextEditor("Song Numeric"),owner(p){}
  bool keyPressed(const juce::KeyPress& k) override{
   if(owner.handle(k,true))return true;
   const bool used=juce::TextEditor::keyPressed(k);
   if((owner.editPurpose==EditPurpose::saveSongName ||
       owner.editPurpose==EditPurpose::saveAllSongsName ||
       owner.editPurpose==EditPurpose::songName) &&
      k.getKeyCode()==32 && !k.getModifiers().isCtrlDown() && !k.getModifiers().isAltDown())
    announceToActiveScreenReader(*this,"spazio");
   return used;
  }
  TrackerSongPanel& owner;
 } numeric;
 BiscotProcessor& processor;
 TrackerC64Monitor monitor;
 juce::Label title,help;
 // lane 0..2 => operators, lane 3 => Song global.
 int lane=0,row=0,cell=0,logicalCell=0,rememberedRow=0,lastOperatorLane=0;
 bool orderPicker=false;
 int orderPickerIndex=0;
 std::vector<int> orderRefreshFields;
 bool orderMode=false,orderLengthShortcut=false,orderJump=false;
 int orderSelection=-1;
 int orderSavedRow=0,orderSavedCell=0;
 int orderRow=0,orderCell=0,orderLastRow=0,jumpIndex=0;
 std::array<int,5> jumpSizes{1,5,10,15,20};
 std::vector<c64tracker::SongOrderEntry> orderClipboard;
 std::vector<std::vector<c64tracker::SongOrderEntry>> orderUndo,orderRedo;
 void refreshOrder(bool speak);
 juce::String orderText(bool step=true)const;
 juce::String orderLabel(int col)const;
 std::vector<int> orderFields()const;
 std::vector<int> orderPickerGroups()const;
 juce::String orderFieldLabel(int field)const;
 juce::String orderPickerLabel(int group)const;
 int orderOperatorSteps(const c64tracker::SongOrderEntry&,unsigned voice)const;
 int orderCurveSteps(const c64tracker::SongOrderEntry&)const;
 int orderField(int col)const;
 int orderColumn(int field)const;
 int orderPatternSteps(const c64tracker::SongOrderEntry&)const;
 double orderValue()const;
 void setOrderValue(double);
 bool commitOrder(std::vector<c64tracker::SongOrderEntry>,bool record=true);
 bool handleOrder(const juce::KeyPress&,bool);
 int pickerIndex=0;bool picker=false,refreshing=false;
 bool shortcutEdit=false;int shortcutRow=-1,shortcutCell=0,shortcutLane=0;
 int lastObservedPlayingSong=-1;
 // The F2 Space transport is a start/stop audition. Store the exact edit
 // cursor at Play so Stop restores it even after Song End chaining.
 struct ManualPlayOrigin {
  int song=0,lane=0,row=-1,cell=0,logicalCell=0,lastOperatorLane=0;
  std::array<int,3> lastStep{0,0,0};
 } manualPlayOrigin;
 bool manualPlayOriginValid=false;
 bool awaitingManualStop=false;
 void rememberManualPlayOrigin();
 void restoreManualPlayOrigin();
 void timerCallback()override;
 void followPlayingSong(bool speak);
 void previewCurrentStep();
 TrackerSongHistory history,pairedHistory;
 TrackerSongClipboard clipboard;
 std::optional<TrackerSong> otherSongClipboard;
 int selectionAnchor=-1,selectionEnd=-1;
 int preferredSongParameter=-1;
 bool selectionActive()const{return selectionAnchor>=0&&selectionEnd>=0;}
 void clearSelection(){selectionAnchor=selectionEnd=-1;}
 std::pair<int,int> selectionBounds()const{return {std::min(selectionAnchor,selectionEnd),std::max(selectionAnchor,selectionEnd)};}
 void extendSelection(int delta);
 void copySelected(bool cut);
 void copyWholeSong();
 void pasteClipboard();
 void clearSelected();
 void resetCurrentValue();
 void reorder(int direction);
 void undoRedo(bool redo);
 void mixVolume(int delta);
 void toggleMuteSolo(bool solo);
 void commitEdit(const TrackerSong& before);
 void renameSong();
 IncrementalParameterSearch search;
 std::array<int,3> lastStep{0,0,0};
 enum class EditPurpose { value, songNumber, stepNumber, songName, saveSongName, saveAllSongsName };
 EditPurpose editPurpose=EditPurpose::value;
 double valueNow() const;
 TrackerSong& song(){return processor.trackerEditSongs().at(processor.trackerEditSongs().activeSong);}
 const TrackerSong& song()const{return *processor.trackerEditSongs().find(processor.trackerEditSongs().activeSong);}
 int length()const{return song().laneLengths[(size_t)juce::jlimit(0,2,lane)];}
 bool realStep()const{return lane<3&&row>=0&&row<length();}
 bool speedRow()const{return lane<3&&row>length();}
 const std::vector<TrackerSongParameter>& pickerParameters()const;
 int visibleCount()const;
 int selectedParameter()const;
 bool parameterAlreadyInStep(int id) const;
 void announce(const juce::String&);
 juce::String positionText(bool full=false,bool includeStep=true)const;
 juce::String paramLabel(int id,double value)const;
 void refresh(bool speak=false);
 void readCursor();
 void persistCursor();
 void changeLane(int next);
 void changeSong(int next);
 void vertical(int delta);
 void navigateArea(int direction);
 void currentValue(double value);
 void adjustValue(int direction,bool large=false);
 void extreme(bool high);
 void openNumeric(EditPurpose,const juce::String&,const juce::String&);
 void openCurrentNumeric();
 void insertSelectedParameter(bool remain);
 void eraseCurrent();
 bool handle(const juce::KeyPress&,bool editing);
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackerSongPanel)
};
}
