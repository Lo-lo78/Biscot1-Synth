#pragma once
#include "SidChipSelector.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "TrackerC64ExportJob.h"
#include "DigiExportJob.h"
#include "SidPlaylistSelection.h"
#include "IncrementalParameterSearch.h"
#include "ParameterSearchKey.h"
#include "ParameterKeyboardTheme.h"
#include "SynthSectionNavigation.h"
#include "ShortcutEditorPanel.h"
#include "EditorKeyboardBoundary.h"
#if defined(BISCOT_NATIVE_SID_PLAYER)
#include "SidPlayerPanel.h"
#endif
#include "PresetManager.h"
#include "PresetBrowser.h"
#include "TrackerPatternPanel.h"
#include "TrackerSongPanel.h"
#include "TrackerLibraryBrowser.h"
#include <array>
#include <vector>
#include <memory>

namespace biscot {
#if defined(BISCOT_PORTABLE_PLAYER)
using BiscotEditorBase = juce::Component;
#else
using BiscotEditorBase = juce::AudioProcessorEditor;
#endif
class BiscotEditor final : public BiscotEditorBase, private juce::Timer, private juce::KeyListener, private juce::ListBoxModel {
public:
 explicit BiscotEditor(BiscotProcessor&);
 ~BiscotEditor() override;
#if defined(BISCOT_PORTABLE_PLAYER)
 // Same Fragment editor as VST3, embedded in the portable workspace.
 void openPortableFragments(const shortcuts::Settings&,bool selectList,int source=-1);
 void closePortableFragments();
 void restorePortableFragmentFocus();
 void rememberPortableFragmentFocus();
 std::function<bool(const shortcuts::Settings&)> onPortableShortcutSave;
 std::function<void()> onPortableFragmentClose,onPortableFragmentSave,onPortableFragmentSaveAs,onPortableFragmentTracker;
#endif
 void paint(juce::Graphics&) override;
 void resized() override;
 void focusGained(FocusChangeType) override;
 void focusOfChildComponentChanged(FocusChangeType) override;
 std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
 bool keyPressed(const juce::KeyPress&) override;
 bool keyStateChanged(bool) override;
 bool ownsTrackerUndo() const;
 bool forwardHostUndo(void* message){return proc.forwardReaperUndoKey(message);}
private:
 bool hostUndoKeyHeld=false;
 void* hostUndoPeer=nullptr;
 void installHostUndoForwarder();
 void parentHierarchyChanged() override;
 bool dispatchEditorKey(const juce::KeyPress&);
 bool handleGlobalVolumeKey(const juce::KeyPress&);
 bool requestHostClose();
 struct HostCloseButton final:juce::TextButton {
  BiscotEditor& owner;
  explicit HostCloseButton(BiscotEditor& e):juce::TextButton("Close plugin (Alt+C)"),owner(e){}
  bool keyPressed(const juce::KeyPress& k)override;
 } hostClose{*this};
 std::vector<std::pair<juce::String,float>> operatorClipboard;
 bool copyPasteOperator(bool paste);
 enum class Control { grid, value, edit };
 struct ParameterGrid final : juce::ComboBox {
   explicit ParameterGrid(BiscotEditor& e) : owner(e) {}
   bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,Control::grid);}
   void focusGained(FocusChangeType cause) override;
   BiscotEditor& owner;
 } grid;
 struct DigiList final : juce::ListBox {
  explicit DigiList(BiscotEditor& e):juce::ListBox("Digi Samples"),owner(e){}
  bool keyPressed(const juce::KeyPress& k) override{return owner.handleDigiListKey(k)||juce::ListBox::keyPressed(k);}
  void focusGained(FocusChangeType cause) override;
  void modifierKeysChanged(const juce::ModifierKeys& keys) override {if(!keys.isShiftDown())owner.digiMarks.endRange();juce::Component::modifierKeysChanged(keys);}
  BiscotEditor& owner;
 } digiList{*this};
 juce::TextButton digiOpen{"Open SID Samples"},digiCurrent{"Import Digi from Current SID"},digiExport{"Export Digi"};
 std::unique_ptr<DigiExportJob> digiExportJob;
 std::unique_ptr<juce::FileChooser> digiExportChooser;
 juce::File digiExportFolder;
 bool digiExportMenuOpen=false;
 void showDigiExportMenu();
 void chooseDigiAddress(bool program,int bank=0);
 void chooseDigiExportFolder(DigiExportFormat,int bank=0,int program=0);
 void restoreDigiExportFocus(const juce::String& message={});
 void pollDigiExport();
#if defined(BISCOT_NATIVE_SID_PLAYER)
 std::unique_ptr<juce::FileChooser> digiChooser;
 juce::File digiLastFolder;
 int digiImportSeen=0;
 juce::uint32 digiImportSpeechAt=0;
 juce::File currentDigiSource() const;
 void importCurrentDigi();
 void openDigiSamples(bool fromEmpty=false);
 void startDigiImportAfterFocus(const juce::File&,bool fromEmpty,bool fromPlayer,int origin,int attempt=0);
 void announceDigiImportResult(const juce::String&,int attempt=0);
 bool digiImportStarting=false;
 bool enterDigiAfterImport=false, digiImportFromPlayer=false;
 int digiImportOriginGroup=0;
#endif
 std::vector<int> digiRows,digiMappingSlots;
 SidPlaylistSelection digiMarks;
 bool digiMappingOpen=false,digiListUpdating=false;
 int digiMappingSlot=-1;
 std::array<int,3> digiMapDraft{{60,60,60}};
 int getNumRows() override;
 juce::String getNameForRow(int row) override;
 void paintListBoxItem(int,juce::Graphics&,int,int,bool) override;
 void selectedRowsChanged(int) override;
 void refreshDigiList();
 bool samplerGridAvailable()const;
 void updateSamplerControls();
 bool samplerGridOpen=false,digiPreviewArmed=false,fragmentPreviewArmed=false;
 struct SamplerLocation {bool grid=false;int id=-1,page=0,endpoint=0;unsigned chip=0;Control control=Control::grid;};
 std::array<SamplerLocation,2> samplerLocations{};
 void rememberSamplerLocation();
 void restoreSamplerLocation();
 void toggleSamplerPreview(int slot,int action=0);
 void clearSamplerPreview();
 void samplerListTab(juce::Component*,bool);
 void focusSamplerList(bool announceEnvironment=false);
 void focusSampler(bool list=false);
 void focusFragmentList();
 void updateFragmentListTitle(bool entering);
 bool handleFragmentEditorKey(const juce::KeyPress&,Control);
 void selectFragmentPage(int page);
 void rebuildFragmentPage();
 int fragmentAltPage=0,fragmentSubsliceEndpoint=0;
 void setFragmentScope(int endpoint,double at);
 void seekFragmentScope(double at);
 std::array<int,13> fragmentPageRows{};
 bool canEnterSampler(int target);
 void applyMappingNotes();
 bool handleDigiListKey(const juce::KeyPress&);

 struct ParameterValue final : juce::Slider {
   explicit ParameterValue(BiscotEditor& e) : owner(e) {}
   bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,Control::value);}
   void focusGained(FocusChangeType cause) override;
   BiscotEditor& owner;
 } value;
 struct NumericEdit final : juce::TextEditor {
   explicit NumericEdit(BiscotEditor& e) : juce::TextEditor("Edit"), owner(e) {}
   bool keyPressed(const juce::KeyPress& k) override {return owner.handleKey(k,Control::edit) || juce::TextEditor::keyPressed(k);}
   void focusGained(FocusChangeType cause) override;
   BiscotEditor& owner;
 } edit;
 struct ShortcutsButton final : juce::TextButton {
   explicit ShortcutsButton(BiscotEditor& e):juce::TextButton("Edit Shortcuts"),owner(e){}
   bool keyPressed(const juce::KeyPress& k) override;
   BiscotEditor& owner;
 } editShortcuts{*this};
 shortcuts::Settings shortcutSettings=shortcuts::Settings::load();
 shortcuts::EditorPanel shortcutEditor;
 int shortcutReturnWorkspace=0;
 void shortcutFile(bool save);
 static constexpr size_t mainGroupCount=
#if defined(BISCOT_NATIVE_SID_PLAYER)
  14;
#else
  13;
#endif
 std::array<bool,mainGroupCount> keyboardThemes{};
 bool themeKeyDown=false;
 bool keyboardTheme() const {return keyboardThemes[(size_t)group];}
 void loadKeyboardThemes();
 void toggleKeyboardTheme();
 void updateShortcutHints();
 void openShortcutEditor();
 void closeShortcutEditor();
 void moveKeyboardBlock(int);
 BiscotProcessor& proc;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 std::unique_ptr<SidPlayerPanel> sidPanel;
 void openSidPlayer();
 void openSamplerFromSidPlayer(int target,bool list=false);
 void closeSidPlayer();
#endif
 PresetManager presetManager;
 std::unique_ptr<PresetBrowser> presetBrowser;
 std::unique_ptr<TrackerPatternPanel> trackerPanel;
 std::unique_ptr<TrackerSongPanel> songPanel;
 std::unique_ptr<TrackerLibraryBrowser> libraryBrowser;
 // Public release About: native accessible text and keyboard-operable links.
 struct AboutButton final : juce::TextButton {
  AboutButton(BiscotEditor& editor,const juce::String& text):juce::TextButton(text),owner(editor){}
  bool keyPressed(const juce::KeyPress& key) override {return owner.handleAboutKey(key);}
  BiscotEditor& owner;
 };
  struct AboutReadOnlyEditor final : juce::TextEditor {
   explicit AboutReadOnlyEditor(BiscotEditor& editor)
    : juce::TextEditor("About Biscot1 Synth"),owner(editor) {}
   bool keyPressed(const juce::KeyPress& key) override {
    if(owner.handleAboutKey(key))return true;
    return juce::TextEditor::keyPressed(key);
   }
   BiscotEditor& owner;
  };
  AboutReadOnlyEditor aboutInfo{*this};
 AboutButton aboutProject{*this,"Project"};
 AboutButton aboutContact{*this,"Contact"};
 AboutButton aboutClose{*this,"Close"};
 bool aboutOpen=false;
 juce::Component::SafePointer<juce::Component> aboutReturnFocus;
 void openAbout();
 void closeAbout();
 bool handleAboutKey(const juce::KeyPress&);
 bool navigateAboutText(const juce::KeyPress&);

 bool songBrowserReturn=false;
 bool trackerReturnToPlayer=false;
 bool fragmentReturnToTracker=false;
 void openFragmentFromTracker(int slot);
 bool lastTrackerWasSong=false;
 bool trackerBrowserReturn=false;
 Control presetReturnControl=Control::grid;
 int presetReturnGroup=0, presetReturnSelection=0;
 juce::Label title, sectionLabel, instructions;
 std::array<juce::String,mainGroupCount> groupNames {{"Global / MIDI", "Operator 1", "Operator 2", "Operator 3", "Digi", "Filter", "LFO 1", "LFO 2", "LFO 3", "Arpeggiators", "Ring / Sync", "OSC / ENV Cross", "LFO Cross / Rate"
#if defined(BISCOT_NATIVE_SID_PLAYER)
 ,"SID Fragments"
#endif
 }};
 std::array<std::vector<int>,mainGroupCount> groups,baseGroups;
 int synthChip=0,dualGridMode=-1;
 bool oplGridMode=false;int oplGridVoice=0;
 void rebuildOplGroups();
 bool soundTrackerGridMode=false,fragmentSynthGridMode=false;
 bool fragmentControlPage()const noexcept{return fragmentPage()||(fragmentSynthGridMode&&isSynthGroup(group));}
 bool updateDualGroups();
 juce::String synthChipPrefix() const;
 int group=0, selected=0, synthReturnGroup=0;
 bool samplerPage()const noexcept{return group==4||fragmentPage();}
 static constexpr bool isSynthGroup(int g) noexcept{return isSynthSection(g);}
 void openSamplerPage(int target);
 void closeSamplerPage();
 juce::String sectionCaption() const;
 int lastDigiRevision=-1,lastFragmentRevision=-1,lastFragmentStatus=0;
 bool fragmentPage()const noexcept{return group==13;}
 unsigned fragmentChip=0;
 int effectiveFragmentId(int id)const;
 juce::Component::SafePointer<SidChipSelector> fragmentChipSelector;
 bool handleFragmentChipKey(const juce::KeyPress&,Control);
 static const ParameterDef& editorDef(int);
 std::array<int,mainGroupCount> lastSelected{};
 std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
 juce::AudioProcessorParameter* observedAutomationParameter=nullptr;
 int observedAutomationState=-1;
 juce::AudioProcessorParameter* selectedAutomationParameter() const;
 int getHostAutomationEnvelopeState(juce::AudioProcessorParameter*) const;
 bool syncAutomationIndicator(bool forceQuery=false);
 bool toggleHostAutomationEnvelope(juce::AudioProcessorParameter*,juce::Component&);
 bool handleAutomationShortcut(const juce::KeyPress&,juce::Component&);
 bool keyPressed(const juce::KeyPress&,juce::Component*) override;
 void updateAutomationAccessibilityNames();
 void pollAutomationIndicator();
 // Accessible factory-reset prompt, initial choice No.
 struct ResetChoice final : juce::TextButton {
  ResetChoice(BiscotEditor& e,const juce::String& label):juce::TextButton(label),owner(e){}
  bool keyPressed(const juce::KeyPress& k) override {return owner.handleFactoryResetKey(k);}
  BiscotEditor& owner;
 };
 juce::Label resetPrompt;
 ResetChoice resetYes{*this,"Yes"},resetNo{*this,"No"};
 bool resetConfirming=false,resetChoiceYes=false;
 void openFactoryResetConfirmation();
 bool handleFactoryResetKey(const juce::KeyPress&);
 void finishFactoryReset(bool approved);
 bool updating=false, initialFocusPending=false;
 int focusRetries=0, stepScaleIndex=0, fragmentBoundaryStepIndex=2, dualPanStepIndex=0;
 std::array<double,9> stepScales {{0.001,0.01,0.1,0.5,1,2,5,10,20}};
 IncrementalParameterSearch parameterSearch;
 juce::Rectangle<int> drawingArea;
 void timerCallback() override;
 void createGroups();
 int currentIndex() const;
 const ParameterDef& currentDef() const;
 float editorValue(int) const;
 juce::String soundTrackerPatternLabel(int id=soundTrackerPattern) const;
 juce::String formatValue(int) const;
 juce::String labelFor(int) const;
 void refreshLabels(bool force=false);
 void populateGroup();
 void selectedFromGrid();
 void select(int);
 void move(int rowStep,int colStep);
 void rememberOperatorRow(int next);
 void changeGroup(int);
 void setValue(double, bool announceChange=true);
 void adjustValue(int,double);
 void boundary(bool);
 void changeStep(int);
 void resetValue();
 void enterEdit();
 bool commitEdit(bool announceChange=true);
 void cancelEdit();
 void focus(Control,bool deferred=false);
 void initialFocus();
 juce::Component* rememberedPageFocus();
 void restorePageFocus();
 bool focusMemoryReady=false;
 void rememberLocation();
 void restoreLocation();
 void openPresetBrowser(bool save);
 void openTracker(bool choose=true);
 void openSynthPatterns();
 void openC64TrackerSetup(bool edit=false);
 void newC64TrackerProject();
 void openC64TrackerExport(int action=0);
 void openC64ProjectDialog(bool save);
 std::unique_ptr<juce::FileChooser> c64TrackerChooser;
 C64ExportOperation c64ExportOperation;
 void showSynthWidgets(bool showing);
 void focusBackFromPreset();
 bool handleKey(const juce::KeyPress&,Control);
 void announce(juce::Component&, const juce::String&) const;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BiscotEditor)
};
}
