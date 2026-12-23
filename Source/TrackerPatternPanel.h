// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ShortcutPreferences.h"
#include "CommandMenus.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "TrackerC64Monitor.h"
#include "TrackerParameterCatalog.h"
#include "TrackerC64FrameCells.h"
#include "IncrementalParameterSearch.h"
#include "ParameterSearchKey.h"
#include "ScreenReaderAnnouncer.h"
#include <functional>
#include <map>
#include <array>
#include <vector>
#include <optional>

namespace biscot {
// Native F1 Pattern grid and Enter-opened parameter picker. The JUCE controls, not a Lua/GFX window,
// receive keyboard focus and expose their selected text through Windows UIA.
class TrackerPatternPanel final : public juce::Component, private juce::Timer {
public:
 explicit TrackerPatternPanel(BiscotProcessor&);
 void resized() override;
 void paint(juce::Graphics&) override;
 std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
 bool keyPressed(const juce::KeyPress&) override;
 void open();
 void acceptPortableMidiNote(int note);
 int cursorRegion() const;
 void setCursorRegion(int region);
 void suspendForSong(bool preserveSongTransport=false);
 void suspendForLibrary();
 void announceLibraryResult(const juce::String&);
 void restoreAfterPreset(bool clearHistory=true);
 unsigned lastHistoryEpoch=0;
 void restoreNativeFocus(){if(frameEditor&&!numeric.isVisible())refreshFrameEditor(false);auto& target=numeric.isVisible()?static_cast<juce::Component&>(numeric):static_cast<juce::Component&>(navigator);if(target.isShowing()&&!juce::Component::getCurrentlyModalComponent()){target.grabKeyboardFocus();if(target.hasKeyboardFocus(false))if(auto* handler=target.getAccessibilityHandler())handler->grabFocus();if(target.hasKeyboardFocus(false)&&!numeric.isVisible())announce(frameEditor?framePosition():positionText(true));}}
 std::function<void()> onClose;
 std::function<void()> onOpenSong,onOpenOrder;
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
 struct Navigator : juce::ComboBox {
  explicit Navigator(TrackerPatternPanel& parent):owner(parent){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handle(k,false);}
  TrackerPatternPanel& owner;
 } navigator;
 struct Numeric : juce::TextEditor {
  explicit Numeric(TrackerPatternPanel& parent):juce::TextEditor("Tracker Edit"),owner(parent){}
  bool keyPressed(const juce::KeyPress& k) override {
   if(owner.handle(k,true))return true;
   const bool used=juce::TextEditor::keyPressed(k);
   if(owner.numericPurpose==NumericPurpose::savePatternName &&
      k.getKeyCode()==32 && !k.getModifiers().isCtrlDown() && !k.getModifiers().isAltDown())
    announceToActiveScreenReader(*this,"spazio");
   return used;
  }
  TrackerPatternPanel& owner;
 } numeric;
 BiscotProcessor& processor;
 TrackerC64Monitor monitor;
 juce::Label header,help;
 int page=1,tab=0,row=0,cell=0,logicalCell=0,parameterIndex=0,paramHeight=8;
 std::array<int,3> lastLogicalCell{0,0,0};
 enum class NumericPurpose { value, patternNumber, stepNumber, savePatternName };
 NumericPurpose numericPurpose=NumericPurpose::value;
 std::array<int,5> jumpSizes{1,5,10,15,20};
 int jumpIndex=0;
 bool shortcutEdit=false;int shortcutRow=-1,shortcutCell=0;
 std::array<int,3> lastParam{0,0,0};
 bool refreshing=false;
 bool frameEditor=false,framePicker=false,frameFullStepPreview=false;
 int frameRow=0,frameCell=0,frameParam=0;
 std::vector<TrackerCell> frameClipboard;
 std::optional<TrackerCell> frameParameterClipboard;
 bool frameWholeClipboard=false;
 int frameEditorLength() const;
 int framePlayableLength() const;
 const std::vector<TrackerCell>& frameCells() const;
 juce::String framePosition(bool full=true) const;
 juce::String frameCellText(const TrackerCell&) const;
 void openFrameEditor();
 void closeFrameEditor();
 void refreshFrameEditor(bool speak);
 void auditionFrame();
 void changeFrameValue(double);
 bool handleFrameEditor(const juce::KeyPress&,bool editing);
 bool stepRecording=false,recordSustainDown=false;
 int recordingNextStep=0,lastRealStep=0;
 int lastNativeAuditionRow=-1;unsigned lastNativeAuditionChip=99;
 void timerCallback() override;
 void recordMidiStep(int midiNote,bool pause);
 void setStepRecording(bool enable);
 std::vector<const TrackerParam*> parameterList;
 std::map<int,std::vector<TrackerPattern>> undo,redo;
 // Reuse this editor session's export target, but never overwrite an
 // unrelated saved Pattern merely because it uses the same slot number.
 std::map<int,juce::File> patternExportFiles;
 TrackerCell clipboard{};
 bool hasClipboard=false;
 enum class ClipboardMode { none, parameter, steps, pattern };
 ClipboardMode clipboardMode=ClipboardMode::none;
 std::vector<TrackerStep> stepClipboard;
 TrackerPattern wholePatternClipboard{false};
 // Dedicated full-Pattern clipboard, separate from ordinary cell/step copy.
 std::optional<TrackerPattern> fullPatternClipboard;
 bool fullPatternClipboardNative=false;
 int undoSlot() const noexcept {return processor.trackerEditPatterns().activePattern+
  (processor.trackerNativeMode?(1+int(processor.trackerNativeChip))*TrackerPatternBank::maxPatterns:0); }
 int selectionAnchor=-1,selectionEnd=-1;
 IncrementalParameterSearch parameterSearch;
 void clearSelection() noexcept { selectionAnchor=-1;selectionEnd=-1; }
 bool hasStepSelection() const noexcept {return selectionAnchor>=0 && selectionEnd>=0;}
 void extendStepSelection(int delta);
 void copySelectedSteps();
 void pasteSelectedSteps();
 void eraseSelectedSteps(bool cut);
 void resetCurrentStep();
 void clearCurrentSection();
 void openSelectedValueEditor();
 void openNumericEditor(NumericPurpose,const juce::String&,const juce::String&);
 void jumpToPattern(int);
 void jumpToStep(int);
 void jumpToNonemptyStep(int);
 void jumpToSameParameter(int);
 void resetCurrentCell();
 void setCurrentValueExtreme(bool);
 void resetWholePattern();
 void playFromCursor();
 void pauseAtAudibleStep();
 void auditionCurrentStep();
 TrackerPattern& currentPattern(){auto& b=processor.trackerEditPatterns();if(processor.trackerNativeMode&&!b.find(b.activePattern))b.patterns.emplace(b.activePattern,c64tracker::initialPattern());return b.at(b.activePattern);}
 const TrackerPattern& currentPattern() const {auto& b=processor.trackerEditPatterns();if(processor.trackerNativeMode&&!b.find(b.activePattern))b.patterns.emplace(b.activePattern,c64tracker::initialPattern());return b.at(b.activePattern);}
 const TrackerParam* currentParameter() const;
 bool parameterAlreadyInStep(int id) const;
 TrackerCell* selectedCell();
 void refresh(bool speakPosition=false);
 void announce(const juce::String&);
 juce::String positionText(bool includePattern=false,bool includeStep=true) const;
 juce::String rawCellText(const TrackerCell&) const;
 juce::String cellText(const TrackerCell&) const;
 void refreshParameterList();
 void readCursor();
 void persistCursor();
 void recordUndo();
 void finishEdit();
 void changeValue(double value);
 void adjustValue(int direction,double multiplier=1);
 bool handle(const juce::KeyPress&,bool editing);
 void setTab(int);
 void changeRow(int);
 void saveCurrentPattern(const juce::String& requestedName);
 void close();
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackerPatternPanel)
};
}
