#include "TrackerC64TempoDialog.h"
#include "TrackerProjectRestart.h"
#include "PluginEditor.h"
#include "SidWaveVolume.h"
#include "PlayerPortablePaths.h"
#include "EditorKeyboardBoundary.h"
#include "SidFragmentControls.h"
#include <algorithm>
#include <cmath>
#include <utility>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <Windows.h>
 #include <CommCtrl.h>
 #include <UIAutomation.h>
 #include <oleauto.h>
#endif

namespace biscot {
namespace {
juce::File c64DialogMemory(const juce::String& key){return biscotDataRoot().getChildFile("Settings").getChildFile(key+".txt");}
juce::File c64DialogLocation(const juce::String& key, const juce::File& fallback){const auto saved=c64DialogMemory(key).loadFileAsString().trim();if(juce::File::isAbsolutePath(saved)){const juce::File file(saved);if(file.exists())return file;}return fallback;}
void rememberC64Dialog(const juce::String& key,const juce::File& file){const auto dest=c64DialogMemory(key);if(dest.getParentDirectory().createDirectory().wasOk())dest.replaceWithText(file.getFullPathName());}
#if JUCE_WINDOWS
// Intercept before JUCE's child TextEditor and ComboBox can perform their own Undo.
// Scoped to this plugin HWND, never installs a global keyboard hook.
LRESULT CALLBACK reaperUndoSubclass(HWND hwnd,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR context){
 if(message==WM_NCDESTROY){RemoveWindowSubclass(hwnd,reaperUndoSubclass,id);return DefSubclassProc(hwnd,message,wp,lp);}
 if(message==WM_KEYDOWN&&wp=='Z'&&(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)&&!(GetKeyState(VK_LWIN)&0x8000)&&!(GetKeyState(VK_RWIN)&0x8000)){
  MSG key{};key.hwnd=hwnd;key.message=message;key.wParam=wp;key.lParam=lp;key.time=GetMessageTime();GetCursorPos(&key.pt);
  auto* editor=reinterpret_cast<BiscotEditor*>(context);
  if(!editor->ownsTrackerUndo()&&editor->forwardHostUndo(&key))return 0;
 }
 return DefSubclassProc(hwnd,message,wp,lp);
}
#endif
#if !defined(BISCOT_PORTABLE_PLAYER)
// Matches LSampler-24 TEST187: only real activation/deactivation actions
// count; Show/Hide changes just the visibility of an envelope.
enum class HostEnvelopeCommand { none, show, hide, toggle, activate, deactivate };
HostEnvelopeCommand classifyHostEnvelopeItem(const juce::String& original)
{
    auto label = original.toLowerCase().trim();
    if (label.isEmpty() || label.contains("all envelope") || label.contains("all automation")
        || label.contains("tutte") || label.contains("tutti")
        || label.contains("write") || label.contains("record") || label.contains("learn")
        || label.contains("mode") || label.contains("arm") || label.contains("modulation"))
        return HostEnvelopeCommand::none;
    label = label.replace("&", "").replace("...", "").trim();
    const bool envelope = label.contains("envelope") || label.contains("automation lane")
        || label.contains("automation track") || label.contains("automation for parameter")
        || label.contains("parameter automation") || label.contains("inviluppo")
        || label.contains("corsia di automazione") || label.contains("traccia di automazione")
        || label.contains("pista de automatizaci") || label.contains("courbe d'automation")
        || label.contains("automationsspur");
    if (!envelope) return HostEnvelopeCommand::none;
    if (label.startsWith("disable ") || label.startsWith("deactivate ") || label.startsWith("bypass ")
        || label.startsWith("disattiva ")) return HostEnvelopeCommand::deactivate;
    if (label.startsWith("enable ") || label.startsWith("activate ")
        || label.startsWith("attiva ")) return HostEnvelopeCommand::activate;
    if (label.startsWith("hide ") || label.startsWith("remove ")
        || label.startsWith("nascondi ") || label.startsWith("ocultar ")
        || label.startsWith("masquer ") || label.contains(" ausblenden"))
        return HostEnvelopeCommand::hide;
    if (label.startsWith("show ") || label.startsWith("display ")
        || label.startsWith("mostra ") || label.startsWith("visualizza ")
        || label.startsWith("mostrar ") || label.startsWith("afficher ")
        || label.contains(" anzeigen")) return HostEnvelopeCommand::show;
    if (label.startsWith("toggle ") || label.startsWith("commuta ")
        || label.startsWith("attiva/disattiva ")) return HostEnvelopeCommand::toggle;
    return HostEnvelopeCommand::none;
}
#endif
constexpr int rowsPerColumn=8;
const juce::Colour foreground=juce::Colour(0xffe5edf6);
const juce::Colour background=juce::Colour(0xff171b26);
constexpr auto biscotVersion="0.99.96";
constexpr auto biscotReleaseDate="26 December 2026";
constexpr auto biscotProjectUrl="https://github.com/Lo-lo78/Biscot1-Synth";
constexpr auto biscotContactEmail="vmanolo301@gmail.com";
constexpr auto biscotLicense="GNU Affero General Public License v3 or later (AGPL-3.0-or-later)";
}
// Native focus events already communicate roles and labels to NVDA.
// Do not generate a second UIA grabFocus, and do not mutate title/description
// on focus: that caused duplicate "parameter ... Grid ..." announcements.
void BiscotEditor::ParameterGrid::focusGained(FocusChangeType why) {
 juce::ComboBox::focusGained(why);
}
void BiscotEditor::ParameterValue::focusGained(FocusChangeType why) {
 juce::Slider::focusGained(why);
 const auto& d=owner.currentDef();
 if(d.choices&&d.choices[0])owner.announce(*this,owner.labelFor(owner.selected));
}
void BiscotEditor::NumericEdit::focusGained(FocusChangeType why) {
 juce::TextEditor::focusGained(why);
 selectAll();
}
BiscotEditor::BiscotEditor(BiscotProcessor& p):
#if !defined(BISCOT_PORTABLE_PLAYER)
 BiscotEditorBase(p),
#endif
 grid(*this),value(*this),edit(*this),proc(p),presetManager(p){
 setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
 setWantsKeyboardFocus(true);
 createGroups();
 loadKeyboardThemes();
 title.setText("Biscot1 Synth - VST3 0.99.96",juce::dontSendNotification);
 sectionLabel.setText({},juce::dontSendNotification);
 instructions.setText("Grid / Value / Edit | Alt+Shift+Left/Right: section | Alt+Q: tracker | Alt+B: presets | Ctrl+S: save | Alt+D: Digi Tune | Alt+S: SID Fragments | Alt+A: about | type: search",juce::dontSendNotification);
 for(auto* l : {&title,&sectionLabel,&instructions}){
  l->setColour(juce::Label::textColourId,foreground);
  l->setAccessible(false); // purely visual: no long startup announcement
  addAndMakeVisible(*l);
 }
 grid.setName("Grid");grid.setTitle({});grid.setDescription({});grid.setWantsKeyboardFocus(true);grid.setExplicitFocusOrder(1);
 grid.addKeyListener(this);grid.setEditableText(false);grid.setJustificationType(juce::Justification::centredLeft);
 grid.onChange=[this]{selectedFromGrid();};addAndMakeVisible(grid);
 digiList.setModel(this);digiList.setRowHeight(24);digiList.setMultipleSelectionEnabled(false);digiList.setWantsKeyboardFocus(true);digiList.setExplicitFocusOrder(3);addChildComponent(digiList);
 value.addKeyListener(this);value.setSliderStyle(juce::Slider::LinearHorizontal);
 value.setTextBoxStyle(juce::Slider::TextBoxRight,true,130,25);
 value.setWantsKeyboardFocus(true);value.setTitle({});value.setDescription({});value.setExplicitFocusOrder(4);addAndMakeVisible(value);
 edit.addKeyListener(this);edit.setMultiLine(false);edit.setTabKeyUsedAsCharacter(false);edit.setName("Edit");edit.setTitle({});edit.setDescription({});edit.setWantsKeyboardFocus(true);edit.setExplicitFocusOrder(5);addAndMakeVisible(edit);
 editShortcuts.setWantsKeyboardFocus(true);editShortcuts.setExplicitFocusOrder(6);
 editShortcuts.onClick=[this]{openShortcutEditor();};addAndMakeVisible(editShortcuts);
 hostClose.setWantsKeyboardFocus(false);hostClose.setAccessible(false);
 digiExport.setWantsKeyboardFocus(true);digiExport.addKeyListener(this);addChildComponent(digiExport);digiExport.onClick=[this]{showDigiExportMenu();};
 digiCurrent.setWantsKeyboardFocus(true);digiCurrent.addKeyListener(this);addChildComponent(digiCurrent);
 digiOpen.setWantsKeyboardFocus(true);digiOpen.setExplicitFocusOrder(2);digiOpen.addKeyListener(this);addChildComponent(digiOpen);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 digiImportSeen=proc.digiCompletedJobs.load();digiOpen.onClick=[this]{openDigiSamples();};digiCurrent.onClick=[this]{importCurrentDigi();};
#else
 digiOpen.setEnabled(false);digiCurrent.setEnabled(false);
#endif
 addChildComponent(shortcutEditor);
#if defined(BISCOT_PORTABLE_PLAYER)
 group=13;title.setText("Biscot1 Player - SID Fragments",juce::dontSendNotification);
 instructions.setText("SID Fragments | Alt+L: Grid | Ctrl+G: List | Ctrl+S: Save C64 project | Escape: Return",juce::dontSendNotification);
 shortcutEditor.onSave=[this](const shortcuts::Settings& proposed){if(!onPortableShortcutSave||!onPortableShortcutSave(proposed))return false;shortcutSettings=proposed;updateShortcutHints();return true;};
 shortcutEditor.onClose=[this]{closeShortcutEditor();};
 setSize(940,610);showSynthWidgets(false);return;
#endif
#if defined(BISCOT_NATIVE_SID_PLAYER)
 sidPanel=std::make_unique<SidPlayerPanel>(proc);addChildComponent(*sidPanel);
 sidPanel->shortcutSettings=&shortcutSettings;
 sidPanel->onClose=[this]{closeSidPlayer();};
 sidPanel->onShortcutEdit=[this]{openShortcutEditor();};sidPanel->onMenuAbout=[this]{openAbout();};sidPanel->onShortcutFile=[this](bool save){shortcutFile(save);};
 sidPanel->onOpenTracker=[this]{openTracker();};
 sidPanel->onHostClose=[this]{requestHostClose();};
 sidPanel->onOpenSampler=[this](int target){openSamplerFromSidPlayer(target);};
 sidPanel->onCaptureCompleted=[this]{openSamplerFromSidPlayer(13,true);};
#endif
 shortcutEditor.onSave=[this](const shortcuts::Settings& proposed){
  if(!proposed.save())return false;
  shortcutSettings=proposed;themeKeyDown=false;updateShortcutHints();return true;
 };
 shortcutEditor.onClose=[this]{closeShortcutEditor();};
 updateShortcutHints();
 resetPrompt.setText("Reset complete Biscot1 instrument, all Patterns and all Songs?",juce::dontSendNotification);
 resetPrompt.setColour(juce::Label::textColourId,foreground);
 resetPrompt.setVisible(false);addAndMakeVisible(resetPrompt);
 resetYes.setVisible(false);resetNo.setVisible(false);
 resetYes.setWantsKeyboardFocus(true);resetNo.setWantsKeyboardFocus(true);
 resetYes.onClick=[this]{finishFactoryReset(true);};
 resetNo.onClick=[this]{finishFactoryReset(false);};
 addAndMakeVisible(resetYes);addAndMakeVisible(resetNo);
 const auto aboutText=juce::String("Biscot1 Synth\nVersion: ")+biscotVersion
  +"\nC64 Tracker release: F1 SID Table, F2 Pattern, F3 Song. Music CIA 1x–4x or Game Raster 1x. Alt+Shift+M: menus; Escape restores the current control."
  +"\nSID Fragments: 2–512 even subslice divisions, prepared ordered MIDI voices, BPM Detection Manual/Auto/Beats, and independent Digi/Fragment grid focus memory."
  +"\nTonal Key Follow: Chromatic or Fixed, independent of Noise Key Follow; also available in Tracker. SID Fragments: F9 capture-wide arpeggiator, F12 per-chip Cross LFO routes."
  +"\nRelease date: "+biscotReleaseDate
  +"\nAn accessible SID-inspired synthesizer with Single SID and optional independent Dual SID, plus a Single/Dual SID Table, Pattern and Song tracker. Keyboard-first Grid, Value and Edit controls; Standard and Keyboard themes (Ctrl+Alt+K)."
  +"\nDual SID: SID Pan step sizes 1, 2, 5, 10 and 20 percent. Chord 6 has its own two editable chip pans, both Center by default; Unison and Chord retain their own saved pans. Operator panning remains independent."
  +"\nC64 Tracker: F3 Song orders F2 Patterns, with per-operator and global transpose (0.01 semitone), repeats, speed, Pattern Start/End/Length, cutoff offset and master volume (0–15), Loop Target/Count, movable curves, and Alt+Enter for operator ranges and SID Table overrides; S/M monitors only. Ctrl+1 Length, Ctrl+2 Steps, Ctrl+3 Repeat/Speed (F1/F2). Ctrl+Up/Down changes Table or Pattern; Ctrl+Alt+Up/Down skips empty steps. Ctrl+T reports compiled RAM. Ctrl+Alt+Shift+I: New C64 project."
  +"\nNative SID/PRG export: automatic static packing for eligible Single SID Music CIA arrangements, with ordered-write verification and CPU/RAM guards. Preview timing path unchanged."
  +"\nNative SID Tables and Frame Editor: Filter Enable Auto/Off/On, Filter Priority 0–15 and signed Cutoff. F2 Filter Operators grants permission only. New triggers replace release; instrument settings remain independent. File > Export contains SID and PRG only."
  +"\nAlt+Q: Tracker (F1 SID Table, F2 Pattern, F3 Song). Ctrl+Tab / Ctrl+Shift+Tab: synth sections. Ctrl+S: complete instrument preset. Ctrl+Shift+A: REAPER parameter automation."
#if defined(BISCOT_NATIVE_SID_PLAYER)
  +"\nEdit Shortcuts: Configurable synth, tracker and SID player commands; Left/Right changes General, Tracker and SID Player groups, Up/Down selects a command. Synth section keys F1-F12 are assigned by default; Alt+H cycles SID 1, SID 2 when enabled, and YM3812 in Synth. Player F1 Chip, F2 Operator / Voice, F3 Effects, F4 Master; F2 Alt+H / Alt+Shift+H move between operators across SID chips; Ctrl+Alt+H / Ctrl+Shift+Alt+H jump chips. F1 Sound Chip stops at the boundaries. F4 shows all present chip volumes regardless of F1; Alt+H / Alt+Shift+H select the chip volume. SID Chip Volume affects that SID including Digi, YM3812 Master Volume affects FM, Song Volume affects the entire song. F9 compares the complete mix with Original. Yamaha F3 has nine independent voice sends per FX slot (0-200%, default 0). R toggles temporary song repeat; Ctrl+R toggles temporary playlist repeat. Plus/minus change scrub zoom; Alt+V enters 0.001-30.000 seconds."
  +"\nAlt+D: Digi Tune. Alt+S: SID Fragments. Alt+P: SID Player. Escape or the same sampler shortcut returns to Synth. Alt+P alone opens the Player; Alt+P in Player returns to Synth. Each environment remembers its selection. A DAW-owned Player continues when the editor closes."
  +"\nYM3812: PSID/RSID v5 FM-YAM playback; select Sound Chip in F1. Nine FM voices with two operators each; Original preserves source registers; calibrated YM3812 gain is shared with the AdLib player and MIDI synth. In Synth, Alt+H to YM3812, F1 enable, F2 edit voice, F3 MIDI groups, F4 master. MIDI 7–15 reserved only while enabled; Poly, Unison, Layer. Musical floating-point model, not cycle-exact. FM register fragments are not yet supported. Native AdLib IMF/WLF, DRO2, RAW, VGM/VGZ; optional AdPlug requires a separate configured build. Explorer and Tracker have dedicated automatic playlists."
  +"\nOpen Folder: recursive, one playlist per directory. Ctrl+F4 closes unchanged locked imports without confirmation. Ctrl+Shift+F4 closes all playlists, with a single save prompt only for unsaved content changes. Ctrl+F4 is silent when no playlists remain. Escape cancels Fade and other dialogs. Tracker numeric edits: Up/Down, Page Up/Down, Home/End; Enter applies, Escape cancels. New project starts at SID Configuration."
  +"\nF1 DAW Transport Target: Synth (default), Player or Tracker. Host Play/Stop control only the selected environment; independent of the visible panel. Tracker starts the complete C64 F3 Song. Player: Alt+Shift+E export, Ctrl+J position / twice to jump, Ctrl+0–9 info / twice to copy. Seek speech only while stopped or paused. File > OPL Archive opens the current release page."
  +"\nSID Player: libsidplayfp 2.16.1 executes C64 code; Biscot1 generates the audio. Per-song mix, Filter Input and Filter Output (-36 to +36 dB), tempo, varispeed, BPM sync, silent seek, editable playlists, MIDI song triggers and single-song and whole-playlist audio export."
  +"\nPlayer F2, SID operators: Auto Ping Pong Pan, Auto Pan Curve, Envelope Ping Pong Pan and Envelope Pan Curve after each operator Pan. Every rising SID Gate alternates direction globally across the three operators of that chip; individual depths and curves, per-song recall and audio export. Curve zero is immediate; nonzero Auto Curve oscillates while held. Defaults are neutral."
  +"\nPlayer: Ctrl+O adds SID and supported AdLib files as individual tracks, Ctrl+G focuses the playlist, Enter edits Start and End; Ctrl+P inserts a pause after the current song; Ctrl+I edits fades, Alt+O opens a playlist, Ctrl+S saves it, Alt+L opens/focuses Grid (unlocked only), Space plays/stops, Ctrl+Space toggles Play/Pause. Ctrl+Page and Ctrl+Shift+Page Up/Down work only in the Player area. Alt+V sets the seek interval (1–60 seconds); Alt+Shift+V sets slice scrub interval (100–5000 milliseconds, default 200); Ctrl+L toggles the slice loop, including Mix; Alt+Page Up/Down adjusts the selected parameter by 40 steps in Grid/Value. Alt+Enter maps songs to MIDI keys. F1: SID Playlist MIDI Channel (default 6), SID Player MIDI Exclusive (Off/On). Exclusive On reserves the plugin for the player even with the editor closed. Note On starts a mapped song, Note Off stops it. Synth notes use channel 1 or channels 1-3 according to MIDI Mode. Ctrl+Alt+L locks a song; Ctrl+Shift+S saves a named copy; Ctrl+N starts a new unnamed playlist; Ctrl+0 announces the current playlist name. Playlist files are saved only explicitly."
  +"\nSlice automation: Alt+Q Start, Alt+W End, Alt+G toggles Global/Slice and speaks the parameter/value when unlocked (SID only); locked songs allow slice navigation and Ctrl+L loop, but no parameter grid; Ctrl+Alt+I speaks full slice information; Ctrl+Alt+Shift+Left/Right selects contiguous slices; Ctrl+H merges, retaining the leftmost settings. Per-parameter curves in the appropriate pages, including Filter. Temporary RAM register sources make slice rewind independent of C64 seek; full-song playback remains continuous. Reverse seek uses extended checkpoint prefetch."
  +"\nDigi Tune: independent SID sample extraction with playable sample library, key ranges, per-sample AHDSR and sustain loops. Default MIDI channel 4. DAW playback uses mapped MIDI channels independently of the editor page. Extraction scans D418 and THCM DAC writes on all chips and subsongs; it is heuristic. Empty Digi opens the import dialog; empty Fragments stays closed. Unmapped Digi libraries show the list only; captured fragments can be edited without key mapping. Original, Low and High Key all accept MIDI notes. Shift+Space marks individual samples, Shift+Up/Down marks ranges, Ctrl+A marks all, Ctrl+Delete clears marks. Enter maps marked samples in list order as one concatenated PCM. Space previews from the list, Grid or Value. Open remembers the last SID folder across editor sessions. Per-sample Envelope Pan, Volume and Pitch Depth, independent Time Stretch and Pitch Shift. Traditional Tune remains resampling. Static elastic edits are baked into instrument exports; Raw WAV keeps the original PCM. Dynamic modulation is native to Biscot."
  +"\nPlayer waveform and exact Wave Replacement controls: None before Original SID on all chips, in Global and Slice. Original audition is unchanged. Earlier normalized DAW waveform automation may need remapping."
  +"\nSID Fragments: live host BPM sync (F1 SID BPM Sync and SID Original BPM), independent tonal and noise Key Follow, None before Original SID in waveform and replacement controls."
  +"\nSingle SID MIDI Mode: SID Fragments plays the selected register capture chromatically on channel 1, independent of mapped Alt+S channel 5. Alt+H cycles the chips; Global, Operator 1-3 and Filter expose supported capture controls. Op1 Trigger, Portamento, Sustain Pedal and Pitch Bend control the whole phrase."
  +"\nSID Fragments: Ctrl+Q Start, Ctrl+W End, Ctrl+L loop, Ctrl+Alt+arrows navigate slices, Enter captures all new regions and opens their list at the current new capture. Alt+H selects an installed SID grid (shared with the player). New fragments contain initial chip state and timed SID writes, not audio or the full SID program. Edit sound parameters live, trim within captured boundaries and map to MIDI keys (default channel 5)."
  +"\nPresets store synth, tracker, Digi samples, fragments and MIDI mappings, including unmapped assets. Playlists separately store SID entries, mappings, per-song settings and locks; DAW projects retain both environments."
  +"\nShared synth/player sound: original reSID combined Pulse waveform tables for 6581 and 8580, bounded gain without an added tonal carrier, digital noise synthesis and extended filter resonance. Pure tonal waveforms unchanged."
  +"\nSeven stereo pairs (1/2 through 13/14). Exclusive assignable routing; SID delay has four independent sends: Op1, Op2, Op3 and Digi Tune. Its wet return is separately assignable. Playlist export writes one file per song or one subfolder of seven routed stereo outputs per song, including its trailing pause. Legacy synth routing remains available."
  +"\nCompatibility: older fragments remain readable; recapture them for autonomous playback. Earlier normalized Output automation may need adjustment. SID and Song transports are mutually exclusive. Up to 15 SID chips in the player; some RSID files require unsupported ROMs. Fragment engine is monophonic."
#endif
  +"\nLicense: "+biscotLicense
  +"\nProject: "+biscotProjectUrl
  +"\nContact: "+biscotContactEmail;
 aboutInfo.setTitle("About Biscot1 Synth");
 aboutInfo.setMultiLine(true,true);
 aboutInfo.setReturnKeyStartsNewLine(false);
 aboutInfo.setReadOnly(true);
 aboutInfo.setScrollbarsShown(true);
 aboutInfo.setCaretVisible(true);
 aboutInfo.setPopupMenuEnabled(false);
 aboutInfo.setTabKeyUsedAsCharacter(false);
 aboutInfo.setText(aboutText,false);
 aboutInfo.setDescription(aboutText); // Full information available to NVDA at focus.
 aboutInfo.setColour(juce::TextEditor::backgroundColourId,background);
 aboutInfo.setColour(juce::TextEditor::textColourId,foreground);
 aboutInfo.setColour(juce::TextEditor::outlineColourId,foreground);
 aboutInfo.setBorder(juce::BorderSize<int>(12));
 aboutInfo.setWantsKeyboardFocus(true);
 aboutInfo.setExplicitFocusOrder(1);
 aboutInfo.onEscapeKey=[this]{closeAbout();};
 addAndMakeVisible(aboutInfo);aboutInfo.setVisible(false);
 aboutProject.setButtonText(juce::String("Project: ")+biscotProjectUrl);
 aboutProject.setDescription("Biscot1 Synth GitHub project. Enter opens the link.");
 aboutProject.setWantsKeyboardFocus(true);aboutProject.setExplicitFocusOrder(2);
 aboutProject.onClick=[this]{
  if(!juce::URL(biscotProjectUrl).launchInDefaultBrowser())announce(aboutProject,"Cannot open Biscot1 Synth project page");
 };
 addAndMakeVisible(aboutProject);aboutProject.setVisible(false);
 aboutContact.setButtonText(juce::String("Contact: ")+biscotContactEmail);
 aboutContact.setDescription("Contact email. Enter opens the email application.");
 aboutContact.setWantsKeyboardFocus(true);aboutContact.setExplicitFocusOrder(3);
 aboutContact.onClick=[this]{
  if(!juce::URL(juce::String("mailto:")+biscotContactEmail).launchInDefaultBrowser())announce(aboutContact,"Cannot open email application");
 };
 addAndMakeVisible(aboutContact);aboutContact.setVisible(false);
 aboutClose.setButtonText("Close");aboutClose.setDescription("Close About. Escape or Alt+C.");
 aboutClose.setWantsKeyboardFocus(true);aboutClose.setExplicitFocusOrder(4);
 aboutClose.onClick=[this]{closeAbout();};
 addAndMakeVisible(aboutClose);aboutClose.setVisible(false);
 presetBrowser=std::make_unique<PresetBrowser>(presetManager);
 addAndMakeVisible(*presetBrowser);
 presetBrowser->setVisible(false);
 presetBrowser->onClose=[this]{focusBackFromPreset();};
 presetBrowser->onPresetLoaded=[this]{
  lastTrackerWasSong=(int)proc.state.state.getProperty(juce::Identifier("trackerLastMode"),0)==1;
  if(isSynthGroup(group)&&updateDualGroups())populateGroup();else refreshLabels(true);if(trackerPanel)trackerPanel->restoreAfterPreset();if(songPanel)songPanel->restoreAfterPreset();};
 trackerPanel=std::make_unique<TrackerPatternPanel>(proc);
 trackerPanel->shortcutSettings=&shortcutSettings;
 addAndMakeVisible(*trackerPanel);trackerPanel->setVisible(false);
 songPanel=std::make_unique<TrackerSongPanel>(proc);
 songPanel->shortcutSettings=&shortcutSettings;
 addAndMakeVisible(*songPanel);songPanel->setVisible(false);
 libraryBrowser=std::make_unique<TrackerLibraryBrowser>(proc);
 addAndMakeVisible(*libraryBrowser);libraryBrowser->setVisible(false);
 libraryBrowser->onClose=[this](TrackerLibraryBrowser::Mode mode,bool imported,const juce::String& result){
  if(imported){
   if(mode==TrackerLibraryBrowser::Mode::patterns)trackerPanel->restoreAfterPreset();
   else songPanel->restoreAfterPreset();
  }
  showSynthWidgets(false);
  if(mode==TrackerLibraryBrowser::Mode::patterns){
   trackerPanel->open();
   if(result.isNotEmpty()){
    juce::Component::SafePointer<TrackerPatternPanel> safe(trackerPanel.get());
    juce::MessageManager::callAsync([safe,result]{if(safe!=nullptr&&safe->isShowing())safe->announceLibraryResult(result);});
   }
  }else{
   songPanel->open();
   if(result.isNotEmpty()){
    juce::Component::SafePointer<TrackerSongPanel> safe(songPanel.get());
    juce::MessageManager::callAsync([safe,result]{if(safe!=nullptr&&safe->isShowing())safe->announceLibraryResult(result);});
   }
  }
 };
 trackerPanel->onLibraryBrowser=[this]{
  trackerPanel->suspendForLibrary();libraryBrowser->open(TrackerLibraryBrowser::Mode::patterns);
 };
 songPanel->onAbout=[this]{openAbout();};
 trackerPanel->onAbout=[this]{openAbout();};
 trackerPanel->onShortcutEdit=songPanel->onShortcutEdit=[this]{openShortcutEditor();};
 trackerPanel->onShortcutFile=songPanel->onShortcutFile=[this](bool save){shortcutFile(save);};
 trackerPanel->onMenuExport=[this]{if(proc.trackerNativeMode&&trackerPanel->onOpenSong){trackerPanel->onOpenSong();openC64TrackerExport();}};
 trackerPanel->onNativeFileAction=songPanel->onNativeFileAction=[this](int id){
  if(id==10014||id==10016){openC64ProjectDialog(id==10016);return;}
  if(trackerPanel->isVisible()&&trackerPanel->onOpenSong)trackerPanel->onOpenSong();
  const int action=id==10013?3:id==10018?7:id==10019?9:id==10021?10:id==10022?11:0;
  if(action)openC64TrackerExport(action);
 };
 songPanel->onLibraryBrowser=[this]{
  songPanel->suspendForLibrary();libraryBrowser->open(TrackerLibraryBrowser::Mode::songs);
 };
 songPanel->onPattern=[this]{
  lastTrackerWasSong=false;proc.state.state.setProperty(juce::Identifier("trackerLastMode"),0,nullptr);
  showSynthWidgets(false);if(trackerPanel){if(!proc.trackerNativeMode||!proc.trackerNativeConfig.fixedPatternGrid)trackerPanel->setCursorRegion(songPanel->cursorRegion());trackerPanel->open();}};
 songPanel->onNativeExport=[this]{openC64TrackerExport();};
 trackerPanel->onNewC64Project=songPanel->onNewC64Project=[this]{newC64TrackerProject();};
  trackerPanel->onProjectProperties=songPanel->onProjectProperties=[this]{openC64TrackerSetup(true);};
 trackerPanel->onOpenFragment=songPanel->onOpenFragment=[this](int slot){openFragmentFromTracker(slot);};
 songPanel->onExit=[this]{proc.setTrackerNativeMode(false);songPanel->setVisible(false);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(trackerReturnToPlayer){trackerReturnToPlayer=false;openSidPlayer();return;}
#endif
 showSynthWidgets(true);focus(Control::grid,true);};
 songPanel->onPresetBrowser=[this](bool save){
  if(proc.trackerNativeMode){openC64ProjectDialog(save);return;}
  songBrowserReturn=true;songPanel->close();
  showSynthWidgets(true);openPresetBrowser(save);
 };
 trackerPanel->onOpenSong=[this]{
  if(!songPanel||!proc.trackerNativeMode)return;
  trackerPanel->suspendForSong(true);
  lastTrackerWasSong=true;
  if(!proc.trackerNativeMode||!proc.trackerNativeConfig.fixedPatternGrid)songPanel->setCursorRegion(trackerPanel->cursorRegion());
  proc.state.state.setProperty(juce::Identifier("trackerLastMode"),1,nullptr);
  songPanel->open();
 };
 trackerPanel->onOpenOrder=[this]{
  if(!songPanel||!proc.trackerNativeMode)return;
  trackerPanel->suspendForSong(true);lastTrackerWasSong=true;
  proc.state.state.setProperty(juce::Identifier("trackerLastMode"),1,nullptr);
  songPanel->openOrder();
 };
 trackerPanel->onClose=[this]{proc.setTrackerNativeMode(false);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(trackerReturnToPlayer){trackerReturnToPlayer=false;openSidPlayer();return;}
#endif
 showSynthWidgets(true);focus(Control::grid,true);};
 trackerPanel->onPresetBrowser=[this](bool save){
  if(proc.trackerNativeMode){openC64ProjectDialog(save);return;}
  trackerBrowserReturn=true;proc.stopNativeTracker();trackerPanel->setVisible(false);
  showSynthWidgets(true);openPresetBrowser(save);
 };
 setSize(940,610);
 lastTrackerWasSong=(int)proc.state.state.getProperty(juce::Identifier("trackerLastMode"),0)==1;
 restoreLocation();
 for(size_t i=0;i<samplerLocations.size();++i){auto& m=samplerLocations[i];const auto key="editorSampler"+juce::String(int(i));
  m.grid=bool(proc.state.state.getProperty(juce::Identifier(key+"Grid"),false));m.id=int(proc.state.state.getProperty(juce::Identifier(key+"Id"),-1));m.page=std::clamp(int(proc.state.state.getProperty(juce::Identifier(key+"Page"),0)),0,12);m.endpoint=std::clamp(int(proc.state.state.getProperty(juce::Identifier(key+"Endpoint"),0)),0,2);m.chip=unsigned(std::clamp(int(proc.state.state.getProperty(juce::Identifier(key+"Chip"),0)),0,14));m.control=Control(std::clamp(int(proc.state.state.getProperty(juce::Identifier(key+"Control"),0)),0,2));
 }
 const int savedGroup=int(proc.state.state.getProperty("editorLastGroup",group));
 if(savedGroup>=0&&savedGroup<int(groups.size())&&(isSynthGroup(savedGroup)||(savedGroup==4&&proc.digiCount()>0)||(savedGroup==13&&proc.fragmentCount()>0)))group=savedGroup;
 if(samplerPage()){const auto& m=samplerLocations[fragmentPage()?1:0];samplerGridOpen=m.grid&&samplerGridAvailable();if(fragmentPage()){fragmentAltPage=m.page;fragmentChip=std::min(m.chip,proc.fragmentChipCount()-1);fragmentSubsliceEndpoint=proc.fragmentSubsliceNumber(proc.fragmentSelected.load())>0?m.endpoint:0;rebuildFragmentPage();}const auto& rows=groups[size_t(group)];const auto it=std::find(rows.begin(),rows.end(),m.id);if(it!=rows.end()){lastSelected[size_t(group)]=int(it-rows.begin());if(fragmentPage())fragmentPageRows[size_t(fragmentAltPage)]=lastSelected[13];}}
 populateGroup();
 startTimerHz(8);
 const int savedPanel=int(proc.state.state.getProperty("editorLastPanel",0));
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(savedPanel==1||(!proc.state.state.hasProperty("editorLastPanel")&&proc.sidMode.load()&&proc.sidActive.load())){if(isSynthGroup(group))synthReturnGroup=group;showSynthWidgets(false);sidPanel->activate();}
 else
#endif
 if(savedPanel==4||(savedPanel==2&&!bool(proc.state.state.getProperty("c64TrackerLastMode",false))&&!bool(proc.state.state.getProperty("c64TrackerProjectOpen",false))))openSynthPatterns();
 else if(savedPanel==2||savedPanel==3){lastTrackerWasSong=savedPanel==3;openTracker(false);}
 focusMemoryReady=true;
 // No eager focus handoff: REAPER announces its own FX window once.
 // As soon as the editor receives keyboard focus, initialFocus() selects Grid.
}
#if defined(BISCOT_PORTABLE_PLAYER)
void BiscotEditor::openPortableFragments(const shortcuts::Settings& settings,bool selectList,int source){
 shortcutSettings=settings;group=13;focusMemoryReady=true;proc.fragmentCalibrationBpm.store(std::clamp(proc.trackerNativeConfig.bpm,1.,999.));
 // Project replacement may have changed the selected fragment and saved cursor.
 auto& m=samplerLocations[1];const auto key="editorSampler1";
 m.grid=bool(proc.state.state.getProperty(juce::Identifier(juce::String(key)+"Grid"),false));
 m.id=int(proc.state.state.getProperty(juce::Identifier(juce::String(key)+"Id"),-1));
 m.page=std::clamp(int(proc.state.state.getProperty(juce::Identifier(juce::String(key)+"Page"),0)),0,12);
 m.endpoint=std::clamp(int(proc.state.state.getProperty(juce::Identifier(juce::String(key)+"Endpoint"),0)),0,2);
 m.chip=unsigned(std::clamp(int(proc.state.state.getProperty(juce::Identifier(juce::String(key)+"Chip"),0)),0,14));
 m.control=Control(std::clamp(int(proc.state.state.getProperty(juce::Identifier(juce::String(key)+"Control"),0)),0,2));
 if(source>=0&&source/45<proc.fragmentCount()){proc.fragmentSelected.store(source/45);m.chip=unsigned((source%45)/3);m.endpoint=0;}
 fragmentAltPage=m.page;fragmentChip=std::min(m.chip,proc.fragmentChipCount()-1);
 fragmentSubsliceEndpoint=!selectList&&proc.fragmentSubsliceNumber(proc.fragmentSelected.load())>0?m.endpoint:0;
 samplerGridOpen=false;parameterSearch.reset();setVisible(true);showSynthWidgets(true);populateGroup();refreshDigiList();
 if(proc.fragmentCount()>0)seekFragmentScope(proc.fragmentCursor(proc.fragmentSelected.load()));
 focusSampler(selectList);updateShortcutHints();startTimerHz(8);
}
void BiscotEditor::closePortableFragments(){
 if(!isVisible())return;
 rememberSamplerLocation();clearSamplerPreview();stopTimer();showSynthWidgets(false);setVisible(false);
}
void BiscotEditor::restorePortableFragmentFocus(){restorePageFocus();}
void BiscotEditor::rememberPortableFragmentFocus(){if(isVisible())rememberSamplerLocation();}
#endif
void BiscotEditor::parentHierarchyChanged(){installHostUndoForwarder();}
void BiscotEditor::installHostUndoForwarder(){
#if JUCE_WINDOWS
 auto* peer=getPeer();auto hwnd=peer?static_cast<HWND>(peer->getNativeHandle()):nullptr;
 // A peer may not exist during construction; the editor timer retries.
 if(hwnd==hostUndoPeer||!proc.hasReaperEnvelopeApi())return;
 const auto id=reinterpret_cast<UINT_PTR>(this);
 if(hostUndoPeer)RemoveWindowSubclass(static_cast<HWND>(hostUndoPeer),reaperUndoSubclass,id);
 hostUndoPeer=nullptr;
 if(hwnd&&GetWindowThreadProcessId(hwnd,nullptr)==GetCurrentThreadId()&&SetWindowSubclass(hwnd,reaperUndoSubclass,id,reinterpret_cast<DWORD_PTR>(this)))hostUndoPeer=hwnd;
#endif
}
BiscotEditor::~BiscotEditor(){
#if defined(BISCOT_PORTABLE_PLAYER)
 closePortableFragments();stopTimer();digiList.setModel(nullptr);attachment.reset();grid.onChange=nullptr;grid.removeKeyListener(this);value.removeKeyListener(this);edit.removeKeyListener(this);return;
#endif
#if JUCE_WINDOWS
 if(hostUndoPeer)RemoveWindowSubclass(static_cast<HWND>(hostUndoPeer),reaperUndoSubclass,reinterpret_cast<UINT_PTR>(this));
#endif
 int panel=trackerPanel&&trackerPanel->isVisible()?(proc.trackerNativeMode?2:4):songPanel&&songPanel->isVisible()?3:0;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible())panel=1;
#endif
 if(panel==0&&samplerPage())rememberSamplerLocation();
 if(proc.trackerNativeMode)proc.setTrackerNativeMode(false);
 proc.state.state.setProperty("editorLastPanel",panel,nullptr);proc.state.state.setProperty("editorLastGroup",group,nullptr);focusMemoryReady=false;
 stopTimer();clearSamplerPreview();digiExportJob.reset();proc.samplerAuditionPage.store(0);proc.mappingListen.store(false);digiList.setModel(nullptr);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 proc.detachSidPanel();
#endif
 grid.removeKeyListener(this);value.removeKeyListener(this);edit.removeKeyListener(this);
 if(libraryBrowser){libraryBrowser->onClose={};libraryBrowser.reset();}
 if(songPanel){songPanel->onLibraryBrowser={};songPanel->onPattern={};songPanel->onExit={};songPanel->onPresetBrowser={};songPanel.reset();}
 if(trackerPanel){trackerPanel->onLibraryBrowser={};trackerPanel->onOpenSong={};trackerPanel->onClose={};trackerPanel->onPresetBrowser={};trackerPanel.reset();}
 if(presetBrowser){presetBrowser->onClose={};presetBrowser->onPresetLoaded={};presetBrowser->close();presetBrowser.reset();}
 attachment.reset();grid.onChange=nullptr;
}
// Match LB-303: the editor root is a keyboard focus container, not a
// screen-reader element. REAPER can focus it temporarily while opening FX;
// exposing this JUCE root produces NVDA's spurious "unknown" announcement.
// Keep the native ComboBox, Slider and TextEditor accessible as before.
std::unique_ptr<juce::AccessibilityHandler> BiscotEditor::createAccessibilityHandler(){
 return createIgnoredAccessibilityHandler(*this);
}
void BiscotEditor::createGroups(){
 for(const auto& d:catalog){
  int i=d.index,g=0;
  if(i==295)g=0;
  else if(i>=313)g=1+(i-313)%3;
  else if(i>=308)g=12;
  else if(i>=296)g=1+(i-296)%3;
  else if(i>=273)g=12;
  else if(i>=122 && i<=190) g=5+(i-122)/23;
  else if(i>=76 && i<=93)g=8;
  else if((i>=94&&i<=103)||(i>=191&&i<=202))g=9;
  else if((i>=104&&i<=107)||(i>=203&&i<=210))g=10;
  else if((i>=58&&i<=63)||(i>=211&&i<=225))g=11;
  else if((i>=108&&i<=121)||i==255)g=4;
  else if((i>=262&&i<=264)||i==268||i==269)g=4;
  else if(juce::String(d.name).startsWith("Op1 "))g=1;
  else if(juce::String(d.name).startsWith("Op2 "))g=2;
  else if(juce::String(d.name).startsWith("Op3 "))g=3;
  groups[(size_t)g].push_back(i);
 }
 {auto& global=groups[0];global.erase(std::remove(global.begin(),global.end(),295),global.end());const auto at=std::find(global.begin(),global.end(),5);global.insert(at==global.end()?at:at+1,295);}
 // Legacy Noise Combine remains a host ID, but explicit waves replace it in the grid.
 for(int op=0;op<3;++op){auto& page=groups[(size_t)(1+op)];const int extra=270+op;
  page.erase(std::remove(page.begin(),page.end(),extra),page.end());
  std::vector<int> noiseRows{319+op,313+op,316+op};
  for(int f=1;f<sidNoiseFieldCount;++f)noiseRows.push_back(319+3*f+op);
  for(int id:noiseRows)page.erase(std::remove(page.begin(),page.end(),id),page.end());
  const auto wave=std::find(page.begin(),page.end(),22+op);
  page.insert(wave==page.end()?wave:wave+1,noiseRows.begin(),noiseRows.end());
  const int keyFollow=346+op;page.erase(std::remove(page.begin(),page.end(),keyFollow),page.end());
  const auto pitch=std::find(page.begin(),page.end(),25+op);page.insert(pitch==page.end()?pitch:pitch+1,keyFollow);
 }
 // Append-only LFO Square PWM parameters belong beside each LFO Wave,
 // not at the end of the Global page. Existing IDs and presets stay stable.
 for(int i=0;i<3;++i){
  auto& lfoPage=groups[(size_t)(5+i)];
  const int pwm=231+i, wave=124+i*23;
  const auto existing=std::find(lfoPage.begin(),lfoPage.end(),pwm);
  if(existing!=lfoPage.end())lfoPage.erase(existing);
  const auto at=std::find(lfoPage.begin(),lfoPage.end(),wave);
  if(at!=lfoPage.end())lfoPage.insert(at+1,pwm);
  else lfoPage.push_back(pwm);
  const auto insertAt=std::find(lfoPage.begin(),lfoPage.end(),pwm);
  const int first=234+i*5;
  if(insertAt!=lfoPage.end()){
   auto after=insertAt+1;
   for(int k=0;k<5;++k)after=lfoPage.insert(after,first+k)+1;
  }
 }
 // Append-only VCA / Mod AHDSR Hold params navigate immediately after Attack.
 for(int i=0;i<3;++i){
  auto& op=groups[(size_t)(i+1)];
  for(const auto& pair: {std::pair<int,int>{34+i,249+i}, {64+i,252+i}}){
   const auto current=std::find(op.begin(),op.end(),pair.second);
   if(current!=op.end())op.erase(current);
   const auto attack=std::find(op.begin(),op.end(),pair.first);
   if(attack!=op.end())op.insert(attack+1,pair.second);
  }
 }
 auto& filterPage=groups[4];
 for(int i=0;i<3;++i){auto at=std::find(filterPage.begin(),filterPage.end(),262+i);if(at!=filterPage.end())filterPage.erase(at);auto mode=std::find(filterPage.begin(),filterPage.end(),110+i);if(mode!=filterPage.end())filterPage.insert(mode+1,262+i);}
 const auto filterHold=std::find(filterPage.begin(),filterPage.end(),255);
 if(filterHold!=filterPage.end())filterPage.erase(filterHold);
 const auto filterAttack=std::find(filterPage.begin(),filterPage.end(),118);
 if(filterAttack!=filterPage.end())filterPage.insert(filterAttack+1,255);
 // Append-only AHDSR Trigger cycles follow the corresponding VCA Release.
 for(int i=0;i<3;++i){
  auto& op=groups[(size_t)(i+1)];
  const int trigger=256+i,release=43+i;
  const auto old=std::find(op.begin(),op.end(),trigger);
  if(old!=op.end())op.erase(old);
  const auto at=std::find(op.begin(),op.end(),release);
  if(at!=op.end())op.insert(at+1,trigger);
  else op.push_back(trigger);
 }
 // Ping Pong Pan is a per-operator signed amount beside ordinary Pan.
 for(int i=0;i<3;++i){
  auto& op=groups[(size_t)(i+1)];
  const int pingPong=259+i,basePan=19+i;
  const auto old=std::find(op.begin(),op.end(),pingPong);
  if(old!=op.end())op.erase(old);
  const auto at=std::find(op.begin(),op.end(),basePan);
  if(at!=op.end())op.insert(at+1,pingPong);
  else op.push_back(pingPong);
  auto insert=std::find(op.begin(),op.end(),pingPong)+1;
  for(int base:{296,299,302,305}){const int id=base+i;op.erase(std::remove(op.begin(),op.end(),id),op.end());insert=std::find(op.begin(),op.end(),pingPong)+1;while(insert!=op.end()&&*insert>=296&&*insert<id)++insert;op.insert(insert,id);}
 }
 // Sustain Pedal is an independent CC64 enable switch per operator,
 // placed beside that operator's ADSR controls rather than at the end.
 for(int i=0;i<3;++i){
  auto& operatorPage=groups[(size_t)(i+1)];
  const int sustainId=227+i,adsrSustain=40+i;
  const auto pedal=std::find(operatorPage.begin(),operatorPage.end(),sustainId);
  if(pedal!=operatorPage.end())operatorPage.erase(pedal);
  const auto afterSustain=std::find(operatorPage.begin(),operatorPage.end(),adsrSustain);
  if(afterSustain!=operatorPage.end())operatorPage.insert(afterSustain+1,sustainId);
  else operatorPage.push_back(sustainId);
 }
 // New stable s230 selector stays near s226 Pitch Bend Mode. Do not
 // renumber the JSFX parameters, existing presets, or REAPER automation.
 auto& global=groups[0];
 for(const int n : {226,230}){
  const auto found=std::find(global.begin(),global.end(),n);
  if(found!=global.end())global.erase(found);
 }
 const auto midiParam=std::find(global.begin(),global.end(),3);
 if(midiParam!=global.end()){
  const auto pos=std::find(global.begin(),global.end(),3)+1;
  global.insert(pos,{226,230});
 }
 // Keep legacy group construction intact, then insert Digi after Operator 3.
 std::rotate(groups.begin()+4,groups.begin()+12,groups.begin()+13);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 groups[13].push_back(fragmentDivisionId);
 groups[13].push_back(fragmentOrderId);
 for(int id=1000;id<=1013;++id){groups[13].push_back(id);if(id==1008){groups[13].push_back(fragmentLoopStartId);groups[13].push_back(fragmentLoopEndId);}}
 groups[13].push_back(fragmentRootId);
 for(int page=1;page<=8;++page)for(size_t i=0;i<sidPlayerParameters.size();++i)if(fragmentBaseMix(i)&&sidPlayerParameters[i].page==page){groups[13].push_back(fragmentMixBase+int(i));if(i==sidTempoSyncIndex)groups[13].push_back(fragmentBpmDetectionId);if(i==sidSourceBpmIndex)groups[13].push_back(fragmentBeatsId);if(sidIsNoisePitch(i))groups[13].push_back(fragmentNoiseFollowId(unsigned(i-sidNoisePitchIndex)));if(i==6||i==15||i==24){groups[13].push_back(fragmentKeyFollowId(unsigned((i-6)/9)));groups[13].push_back(fragmentFixedNoteId(unsigned((i-6)/9)));}}
 for(unsigned f=0;f<fragmentEnvStride;++f)groups[13].push_back(fragmentEnvId(f));
 for(unsigned l=0;l<3;++l)for(unsigned f=0;f<fragmentLfoFields;++f)groups[13].push_back(fragmentLfoId(l,f));
 for(unsigned j=0;j<fragmentCrossStride;++j)groups[13].push_back(fragmentCrossId(j));
#endif
 groups[0].insert(groups[0].begin(),dualConfig);
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 groups[0].insert(groups[0].begin()+1,dawTransportTargetId);
#endif
 baseGroups=groups;
 synthChip=proc.dualSidEnabled()?juce::jlimit(0,1,int(proc.state.state.getProperty("editorSynthChip",0))):0;
 updateDualGroups();
}
void BiscotEditor::rebuildOplGroups(){
#if defined(BISCOT_NATIVE_SID_PLAYER) && !defined(BISCOT_PORTABLE_PLAYER)
 groups=baseGroups;for(size_t g=0;g<groups.size();++g)if(isSynthGroup(int(g)))groups[g].clear();
 groups[0]={oplSynthEnable,oplSynthLayout,oplSynthBase+2,oplSynthBase+3,oplSynthBase+4,oplSynthBase+5};
#if !defined(BISCOT_PORTABLE_PLAYER)
 groups[0].insert(groups[0].begin(),dawTransportTargetId);
#endif
 for(unsigned f=0;f<oplVoiceStride;++f)groups[1].push_back(oplSynthBase+int(oplVoice(unsigned(oplGridVoice),f)));
 for(int i=0;i<9;++i){groups[2].push_back(oplSynthModeFirst+i);groups[2].push_back(oplSynthSizeFirst+i);}
 groups[3]={oplSynthBase,oplSynthBase+1};if(isSynthGroup(group)&&groups[size_t(group)].empty())group=0;
 fragmentSynthGridMode=false;soundTrackerGridMode=false;dualGridMode=-1;
#endif
}
bool BiscotEditor::updateDualGroups(){
 if(oplGridMode)return false;
 const bool dual=proc.dualSidEnabled(),six=dual&&juce::roundToInt(editorValue(dualMode1))==2;
 const int modeId=dual?(synthChip?dualMode2:dualMode1):3;
 const bool fragmentMode=!dual&&proc.fragmentSynthMode();
 const bool tracker=!fragmentMode&&juce::roundToInt(editorValue(modeId))==trackerMidiMode;
 if(!dual)synthChip=0;
 const int next=dual?1+synthChip+(six?2:0):0;
 if(next==dualGridMode&&tracker==soundTrackerGridMode&&fragmentMode==fragmentSynthGridMode)return false;
 const int previous=groups[size_t(group)].empty()?dualConfig:groups[size_t(group)][size_t(juce::jlimit(0,int(groups[size_t(group)].size())-1,selected))];
 groups=baseGroups;dualGridMode=next;soundTrackerGridMode=tracker;fragmentSynthGridMode=fragmentMode;
 if(dual){
  for(size_t g=0;g<groups.size();++g)if(isSynthGroup(int(g))){auto& rows=groups[g];rows.erase(std::remove_if(rows.begin(),rows.end(),[](int id){return id==2||id==3||(id>=265&&id<=268);}),rows.end());}
  auto& global=groups[0];
  for(auto& id:global)if(id==230)id=synthChip?dualChordMaster2:dualChordMaster1;
  std::vector<int> controls{dualOutput};
  controls.push_back(synthChip&&!six?dualChannel2:dualChannel1);
  controls.push_back(synthChip?dualMode2:dualMode1); // shared normal modes, independent Tracker
  controls.push_back(dualPanParameter(six?2:0,0));controls.push_back(dualPanParameter(six?2:0,1));
  global.insert(global.begin()+1,controls.begin(),controls.end());
 }
 if(tracker){
  for(int resource=0;resource<4;++resource){auto& rows=groups[size_t(5+resource)];rows.insert(rows.begin(),soundTrackerOwnerId(dual&&synthChip==1,resource));}
  // Each operator page owns its Pattern controls. The MIDI mode remains
  // chip-wide, and the existing ADSR/trigger/pedal/portamento remain local.
  for(int op=0;op<3;++op){
   auto& rows=groups[size_t(op+1)];
   const bool second=dual&&synthChip==1;
   std::array<int,7> ids=soundTrackerIds;
   for(auto& id:ids)id=soundTrackerOpId(id,second,op);
   rows.insert(rows.begin(),ids.begin(),ids.end());
   rows.insert(rows.begin(),soundTrackerEnableId(second,op));
  }
 }
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(fragmentMode){
  for(size_t g=0;g<groups.size();++g)if(isSynthGroup(int(g)))groups[g].clear();
  groups[0]={dualConfig,3,fragmentSelectId,fragmentRootId,fragmentOrderId,10,46,227,91,1001,1002,1003,1004,1005,1006,1007,1008,fragmentLoopStartId,fragmentLoopEndId,1009,1010,1011,1012,1013};
#if !defined(BISCOT_PORTABLE_PLAYER)
  groups[0].insert(groups[0].begin()+1,dawTransportTargetId);
#endif
  for(int id:groups[13])if(fragmentCrossControl(id))groups[12].push_back(id);else if(fragmentEnvControl(id))groups[size_t(fragmentEnvPage(id))].push_back(id);else if(fragmentLfoControl(id))groups[size_t(6+fragmentLfoPage(id))].push_back(id);else if(fragmentKeyFollowControl(id))groups[size_t(1+(id-fragmentKeyFollowBase)%3)].push_back(id);else if(fragmentFixedNoteControl(id))groups[size_t(1+(id-fragmentFixedNoteBase)%3)].push_back(id);else if(fragmentNoiseFollowControl(id))groups[size_t(1+(id-fragmentNoiseFollowBase)%3)].push_back(id);else if(id>=fragmentMixBase)groups[size_t(fragmentGroup(size_t(id-fragmentMixBase)))].push_back(id);else if(id==fragmentBpmDetectionId||id==fragmentBeatsId)groups[0].push_back(id);
  for(const auto& d:fragmentArpDefs)groups[9].push_back(d.index);
  fragmentChip=std::min(fragmentChip,proc.fragmentChipCount()-1);
 }
#endif
 if(groups[size_t(group)].empty())group=0;
 auto& rows=groups[size_t(group)];
 int target=soundTrackerCorrespondingChip(previous,dual&&synthChip==1);
 if(previous==dualMode1||previous==dualMode2||previous==3)target=modeId;
 else if(previous==dualChannel1||previous==dualChannel2)target=dual&&synthChip&&!six?dualChannel2:dualChannel1;
 else if(previous==dualChordMaster1||previous==dualChordMaster2||previous==230)target=dual?(synthChip?dualChordMaster2:dualChordMaster1):230;
 auto at=std::find(rows.begin(),rows.end(),target);
 if(at!=rows.end())lastSelected[size_t(group)]=int(at-rows.begin());
 else lastSelected[size_t(group)]=juce::jlimit(0,std::max(0,int(rows.size())-1),selected);
 return true;
}
juce::String BiscotEditor::synthChipPrefix() const{
 if(oplGridMode&&isSynthGroup(group))return "YM3812, ";
 return dualGridMode>0&&isSynthGroup(group)?juce::String("SID ")+juce::String(synthChip+1)+", ":juce::String{};
}
// The selected catalog ID is already the physical VST3 parameter ID.
// No new parameters and no changes to .biscot or REAPER project serialization.
juce::AudioProcessorParameter* BiscotEditor::selectedAutomationParameter() const{
 if(!juce::isPositiveAndBelow(group,(int)groups.size()) ||
    !juce::isPositiveAndBelow(selected,(int)groups[(size_t)group].size()))return nullptr;
 if(fragmentPage())return nullptr;
 const int id=currentIndex();
 if(fragmentLocalId(id))return nullptr;
 if(id==3&&proc.fragmentSynthMode())return proc.state.getParameter("sidFragmentSynthMode");
 if((id==3||id==dualMode1||id==dualMode2)&&editorValue(id)==trackerMidiMode)return proc.state.getParameter(BiscotProcessor::id(id==3?soundTrackerSingleMode:id==dualMode1?soundTrackerDualMode:soundTrackerDualMode2));
 if(id==dualMode2&&proc.param(soundTrackerDualMode)<=.5f)return proc.state.getParameter(BiscotProcessor::id(dualMode1));
 return proc.state.getParameter(BiscotProcessor::id(currentIndex()));
}
int BiscotEditor::getHostAutomationEnvelopeState(juce::AudioProcessorParameter* param) const{
#if defined(BISCOT_PORTABLE_PLAYER)
 // A portable Fragment editor is a Component, not an AudioProcessorEditor.
 // It has no DAW parameter envelope or AudioProcessorEditor host context.
 (void)param;
 return -1;
#else
 if(param==nullptr)return -1;
 if(proc.hasReaperEnvelopeApi())return proc.getReaperEnvelopeActive(param);
 auto* host=getHostContext();
 if(host==nullptr)return -1;
 auto menuContext=host->getContextMenuForParameter(param);
 if(menuContext==nullptr)return -1;
 const auto menu=menuContext->getEquivalentPopupMenu();
 juce::PopupMenu::MenuItemIterator iterator(menu,true);
 int matches=0,state=-1;
 while(iterator.next()){
  const auto& item=iterator.getItem();
  if(!item.isEnabled || !item.action || item.isSeparator || item.isSectionHeader)continue;
  const auto kind=classifyHostEnvelopeItem(item.text);
  if(kind==HostEnvelopeCommand::none)continue;
  if(++matches>1)return -1;
  state=kind==HostEnvelopeCommand::deactivate?1:kind==HostEnvelopeCommand::activate?0:-1;
 }
 return matches==1?state:-1;
#endif
}
bool BiscotEditor::syncAutomationIndicator(bool forceQuery){
 auto* param=selectedAutomationParameter();
 if(!forceQuery && param==observedAutomationParameter)return false;
 const int state=getHostAutomationEnvelopeState(param);
 if(param==observedAutomationParameter && state==observedAutomationState)return false;
 observedAutomationParameter=param;
 observedAutomationState=state;
 return true;
}
void BiscotEditor::updateAutomationAccessibilityNames(){
 if(!juce::isPositiveAndBelow(group,(int)groups.size()) ||
    !juce::isPositiveAndBelow(selected,(int)groups[(size_t)group].size()))return;
 const auto name=juce::String(currentDef().name)
   +(observedAutomationState==1?", Auto":"");
 value.setName("Value. "+name);
 edit.setName("Edit. "+name);
 updateShortcutHints();
}
bool BiscotEditor::toggleHostAutomationEnvelope(juce::AudioProcessorParameter* param,juce::Component& focused){
#if defined(BISCOT_PORTABLE_PLAYER)
 (void)param; (void)focused;
 return false;
#else
 if(param==nullptr)return false;
 bool success=false;
 if(proc.hasReaperEnvelopeApi()){
  success=proc.toggleReaperEnvelopeActive(param);
  if(!success){announce(focused,"Automation unavailable for this FX");return true;}
 }else{
  auto* host=getHostContext();
  if(host==nullptr)return false;
  auto menuContext=host->getContextMenuForParameter(param);
  if(menuContext==nullptr)return false;
  const auto menu=menuContext->getEquivalentPopupMenu();
  juce::PopupMenu::MenuItemIterator iterator(menu,true);
  std::function<void()> action;
  int matches=0;
  while(iterator.next()){
   const auto& item=iterator.getItem();
   if(!item.isEnabled || !item.action || item.isSeparator || item.isSectionHeader)continue;
   const auto kind=classifyHostEnvelopeItem(item.text);
   if(kind!=HostEnvelopeCommand::activate && kind!=HostEnvelopeCommand::deactivate)continue;
   if(++matches>1)break;
   action=item.action;
  }
  if(matches!=1 || !action)return false;
  action(); // Execute while host menu remains alive.
  success=true;
 }
 if(success){
  syncAutomationIndicator(true);
  updateAutomationAccessibilityNames();
  refreshLabels(true);
  // One UIA notification; do not force focus or make NVDA reread the role.
  announce(focused,labelFor(selected));
 }
 return success;
#endif
}
bool BiscotEditor::handleAutomationShortcut(const juce::KeyPress& key,juce::Component& source){
#if defined(BISCOT_PORTABLE_PLAYER)
 // Do not invoke DAW automation or send fake host parameter gestures.
 (void)key; (void)source;
 return false;
#else
 const auto chord=shortcuts::fromKey(key)!=shortcuts::disabledChord && shortcuts::fromKey(key)==shortcutSettings.get("automation");
 if(!chord)return false;
 if(shortcutEditor.isVisible() || aboutOpen || resetConfirming || (presetBrowser && presetBrowser->active()) ||
    (trackerPanel && trackerPanel->isVisible()) || (songPanel && songPanel->isVisible()) ||
    (libraryBrowser && libraryBrowser->isVisible()))return false;
 auto* param=selectedAutomationParameter();
 if(param==nullptr){announce(source,"No automatable parameter selected");return true;}
 if(toggleHostAutomationEnvelope(param,source))return true;
 announce(source,"Direct automation toggle unavailable. Last touched: "+param->getName(160));
 param->beginChangeGesture();
 param->setValueNotifyingHost(param->getValue());
 param->endChangeGesture();
 return true;
#endif
}
bool BiscotEditor::keyPressed(const juce::KeyPress& key,juce::Component* source){
 if(source==&digiOpen||source==&digiCurrent||source==&digiExport)return keyPressed(key);
 if(source!=&grid && source!=&value && source!=&edit)return false;
 const auto chord=shortcuts::fromKey(key);if(chord.code==juce::KeyPress::tabKey&&(chord.mods==0||chord.mods==shortcuts::shift))return handleKey(key,source==&edit?Control::edit:source==&value?Control::value:Control::grid);
 return handleAutomationShortcut(key,*source);
}
void BiscotEditor::pollAutomationIndicator(){
 if(!isShowing() || aboutOpen || resetConfirming ||
    (presetBrowser && presetBrowser->active()) ||
    (trackerPanel && trackerPanel->isVisible()) ||
    (songPanel && songPanel->isVisible()) ||
    (libraryBrowser && libraryBrowser->isVisible()))return;
 if(syncAutomationIndicator(true)){
  updateAutomationAccessibilityNames();
  refreshLabels(true);
 }
}
int BiscotEditor::effectiveFragmentId(int id)const{
 if(id==dawTransportTargetId)return id;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(fragmentCurveId(id))return fragmentCurveBase+effectiveFragmentId(id-fragmentCurveBase);
 if(fragmentArpControl(id))return id;
 if(fragmentControlPage()&&fragmentCrossControl(id))return fragmentCrossId(unsigned((id-fragmentCrossBase)%fragmentCrossStride),std::min(fragmentChip,proc.fragmentChipCount()-1));
 if(fragmentControlPage()&&fragmentEnvControl(id))return fragmentEnvForChip(id,std::min(fragmentChip,proc.fragmentChipCount()-1));
 if(fragmentControlPage()&&fragmentLfoControl(id))return fragmentLfoForChip(id,std::min(fragmentChip,proc.fragmentChipCount()-1));
 if(fragmentControlPage()&&fragmentFixedNoteControl(id))return fragmentFixedNoteId(unsigned((id-fragmentFixedNoteBase)%3),std::min(fragmentChip,proc.fragmentChipCount()-1));
 if(fragmentControlPage()&&fragmentKeyFollowControl(id))return fragmentKeyFollowId(unsigned((id-fragmentKeyFollowBase)%3),std::min(fragmentChip,proc.fragmentChipCount()-1));
 if(fragmentControlPage()&&fragmentNoiseFollowControl(id))return fragmentNoiseFollowId(unsigned((id-fragmentNoiseFollowBase)%3),std::min(fragmentChip,proc.fragmentChipCount()-1));
 if(fragmentControlPage()&&id>=fragmentMixBase)return fragmentMixBase+int(sidChipParameter(size_t(id-fragmentMixBase),std::min(fragmentChip,proc.fragmentChipCount()-1)));
#endif
 if(isSynthGroup(group)&&dualGridMode>0&&synthChip==1&&dualCopiesParameter(id))return dualSecondBase+id;
 return id;
}
int BiscotEditor::currentIndex() const {return effectiveFragmentId(groups[(size_t)group][(size_t)selected]);}
const ParameterDef& BiscotEditor::editorDef(int id){
 if(id==dawTransportTargetId)return dawTransportTargetDef;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(oplSynthParameter(id))return oplSynthDefs[size_t(id-oplSynthBase)];
#endif
 // Virtual fourth grid choice preserves the legacy host-normalized enum.
 #if defined(BISCOT_NATIVE_SID_PLAYER)
 static constexpr ParameterDef singleMode{3,"MIDI Mode",0,4,1,0,"All Operators Same Note|Chord Allocate 3 Mono Ops|MIDI Channels 1-3|Tracker|SID Fragments"};
#else
 static constexpr ParameterDef singleMode{3,"MIDI Mode",0,3,1,0,"All Operators Same Note|Chord Allocate 3 Mono Ops|MIDI Channels 1-3|Tracker"};
#endif
 static constexpr ParameterDef dualMode{dualMode1,"MIDI Mode",0,3,1,0,"Unison|Chord|Chord 6|Tracker"};
 static constexpr ParameterDef secondMode{dualMode2,"MIDI Mode",0,3,1,0,"Unison|Chord|Chord 6|Tracker"};
 if(id==3)return singleMode;if(id==dualMode1)return dualMode;if(id==dualMode2)return secondMode;
 if(dualLocalControl(id))return dualControls[size_t(id-dualConfig)];
 if(dualSecondParameter(id)){static const auto second=[](){auto defs=catalog;for(auto& d:defs)d.index+=dualSecondBase;return defs;}();return second[size_t(id-dualSecondBase-2)];}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 static const std::array<ParameterDef,16> extras{{
 {1000,"Fragment MIDI Channel",1,16,1,5,""},{1001,"Fragment Loop",0,1,1,1,"Off|On"},{1002,"Fragment Attack",0,5,.001f,0,""},{1003,"Fragment Hold",0,5,.001f,0,""},{1004,"Fragment Decay",0,5,.001f,0,""},{1005,"Fragment Sustain",0,100,1,100,""},{1006,"Fragment Release",0,5,.001f,.1f,""},{1007,"Fragment Start (seconds)",0,3600,.001f,0,""},{1008,"Fragment End (seconds)",0,3600,.001f,1,""},{1009,"Fragment Tune",-48,48,1,0,""},{1010,"Fragment Fine Tune",-100,100,.1f,0,""},{1011,"Fragment Pan",-100,100,1,0,""},{1012,"Fragment Velocity Sensitivity",0,100,1,0,""},{1013,"Fragment Trigger Mode",0,1,1,0,"Gate|One Shot"},{fragmentSelectId,"SID Fragment",0,65534,1,0,""},{fragmentRootId,"Fragment Root Note",0,127,1,60,""}}};
 if(id>=1000&&id<=fragmentRootId)return extras[size_t(id-1000)];
 static constexpr ParameterDef loopStart{fragmentLoopStartId,"Loop Start (seconds)",0,3600,.001f,0,""},loopEnd{fragmentLoopEndId,"Loop End (seconds)",0,3600,.001f,1,""};
 if(id==fragmentLoopStartId)return loopStart;if(id==fragmentLoopEndId)return loopEnd;
 static constexpr ParameterDef division{fragmentDivisionId,"Subslice Division",0,256,1,0,"Manual|2|4|6|8|10|12|14|16|18|20|22|24|26|28|30|32|34|36|38|40|42|44|46|48|50|52|54|56|58|60|62|64|66|68|70|72|74|76|78|80|82|84|86|88|90|92|94|96|98|100|102|104|106|108|110|112|114|116|118|120|122|124|126|128|130|132|134|136|138|140|142|144|146|148|150|152|154|156|158|160|162|164|166|168|170|172|174|176|178|180|182|184|186|188|190|192|194|196|198|200|202|204|206|208|210|212|214|216|218|220|222|224|226|228|230|232|234|236|238|240|242|244|246|248|250|252|254|256|258|260|262|264|266|268|270|272|274|276|278|280|282|284|286|288|290|292|294|296|298|300|302|304|306|308|310|312|314|316|318|320|322|324|326|328|330|332|334|336|338|340|342|344|346|348|350|352|354|356|358|360|362|364|366|368|370|372|374|376|378|380|382|384|386|388|390|392|394|396|398|400|402|404|406|408|410|412|414|416|418|420|422|424|426|428|430|432|434|436|438|440|442|444|446|448|450|452|454|456|458|460|462|464|466|468|470|472|474|476|478|480|482|484|486|488|490|492|494|496|498|500|502|504|506|508|510|512"};if(id==fragmentDivisionId)return division;
 static constexpr ParameterDef order{fragmentOrderId,"Subslice Playback Order",0,4,1,0,"Forward|Random|Random No Repeat|Reverse|Pendulum"};if(id==fragmentOrderId)return order;
 static constexpr ParameterDef detection{fragmentBpmDetectionId,"SID BPM Detection",0,2,1,0,"Manual|Auto|Beats"},beats{fragmentBeatsId,"Fragment Beats",.125f,1024.f,.125f,4.f,""};if(id==fragmentBpmDetectionId)return detection;if(id==fragmentBeatsId)return beats;
 static const auto curves=[](){std::array<ParameterDef,fragmentCurveLimit> defs{};for(size_t i=0;i<defs.size();++i)defs[i]={fragmentCurveBase+int(i),"Curve",0,6,1,0,"Square|Linear|Ease In|Ease Out|Smooth S|Exponential|Logarithmic"};return defs;}();
 if(fragmentCurveId(id))return curves[size_t(id-fragmentCurveBase)];
 static const auto follow=[](){std::array<ParameterDef,sidMaxChips*3> defs{};constexpr const char* names[]{"Op1 Noise Key Follow","Op2 Noise Key Follow","Op3 Noise Key Follow"};for(size_t i=0;i<defs.size();++i)defs[i]={fragmentNoiseFollowBase+int(i),names[i%3],0,1,1,0,"Chromatic|Fixed"};return defs;}();
 if(fragmentArpControl(id))return fragmentArpDefs[size_t(id-fragmentArpBase)];
 if(fragmentCrossControl(id))return fragmentCrossDefs[size_t(id-fragmentCrossBase)];
 if(fragmentEnvControl(id))return fragmentEnvDefs[size_t(id-fragmentEnvBase)];
 if(fragmentLfoControl(id))return fragmentLfoDefs[size_t(id-fragmentLfoBase)];
 static const auto key=[](){std::array<ParameterDef,sidMaxChips*3> defs{};constexpr const char* names[]{"Op1 Key Follow","Op2 Key Follow","Op3 Key Follow"};for(size_t i=0;i<defs.size();++i)defs[i]={fragmentKeyFollowBase+int(i),names[i%3],0,2,1,0,"Chromatic|Fixed|Fixed Note"};return defs;}();
 if(fragmentKeyFollowControl(id))return key[size_t(id-fragmentKeyFollowBase)];
 static const auto fixedNote=[](){std::array<ParameterDef,sidMaxChips*3> defs{};constexpr const char* names[]{"Op1 Fixed Note","Op2 Fixed Note","Op3 Fixed Note"};for(size_t i=0;i<defs.size();++i)defs[i]={fragmentFixedNoteBase+int(i),names[i%3],0,127,1,60,""};return defs;}();
 if(fragmentFixedNoteControl(id))return fixedNote[size_t(id-fragmentFixedNoteBase)];
 if(fragmentNoiseFollowControl(id))return follow[size_t(id-fragmentNoiseFollowBase)];
 static const auto mix=[](){std::array<ParameterDef,sidPlayerParameters.size()> defs{};for(size_t i=0;i<defs.size();++i){const auto& d=sidPlayerParameters[i];const auto* choices=sidPlayerChoices(d);constexpr const char* pitchNames[]{"Op1 Noise Pitch","Op2 Noise Pitch","Op3 Noise Pitch"};defs[i]={fragmentMixBase+int(i),sidIsNoisePitch(i)?pitchNames[size_t(d.page-2)]:d.name,fragmentMixMinimum(i),d.max,i==sidSourceBpmIndex?.001f:d.step,d.initial,choices?choices:""};}return defs;}();
 if(id>=fragmentMixBase&&id<fragmentMixBase+int(mix.size()))return mix[size_t(id-fragmentMixBase)];
#endif
 return catalog[size_t(id-2)];
}
const ParameterDef& BiscotEditor::currentDef() const {return editorDef(currentIndex());}
float BiscotEditor::editorValue(int id)const{
 if(fragmentPage()&&fragmentSubsliceEndpoint>0)return proc.fragmentSubsliceValue(id,fragmentSubsliceEndpoint);
 if(id==3&&proc.fragmentSynthMode())return float(fragmentMidiMode);
 if(id==3&&proc.param(soundTrackerSingleMode)>.5f)return float(trackerMidiMode);
 if(id==dualMode1||id==dualMode2){const auto modes=dualPerformanceModes(juce::roundToInt(proc.param(dualMode1)),juce::roundToInt(proc.param(dualMode2)),proc.param(soundTrackerDualMode)>.5f,proc.param(soundTrackerDualMode2)>.5f);return float(modes[size_t(id==dualMode2)]);}
 return proc.param(id);
}
juce::String BiscotEditor::soundTrackerPatternLabel(int id)const{
 const int slot=juce::roundToInt(proc.param(id));
 if(const auto* pattern=proc.trackerPatterns.find(slot))return juce::String(slot)+(pattern->name.empty()?juce::String{}:juce::String(", ")+juce::String::fromUTF8(pattern->name.c_str()));
 return juce::String(slot)+", Empty";
}
juce::String BiscotEditor::formatValue(int i) const{
 const auto& d=editorDef(i);const auto v=editorValue(i);
 if(i==fragmentSelectId)return juce::String(juce::roundToInt(v));
 if(i==fragmentBeatsId||i==fragmentMixBase+int(sidSourceBpmIndex))return juce::String(v,3);
 if(fragmentFixedNoteControl(i)){const int n=juce::roundToInt(v);return juce::String(n)+" ("+juce::MidiMessage::getMidiNoteName(n,true,true,4)+")";}
 if(fragmentNoiseVolumeId(i))return juce::String(v,1)+" dB";
 if(dualPanControl(i)){const int n=juce::roundToInt(v);return n==0?juce::String("Center"):juce::String(std::abs(n))+(n<0?"L":"R");}
 if(d.choices && d.choices[0]){
  juce::StringArray a;a.addTokens(juce::String(d.choices),"|","");
  const int index=juce::jlimit(0,a.size()-1,juce::roundToInt(v-std::min(0.f,d.low)));
  if(index<a.size())return a[index];
 }
 const int noiseId=dualSecondParameter(i)?i-dualSecondBase:i;
 if(liveWaveVolumeParameter(noiseId)||sidIsWaveVolume(size_t(std::max(0,i-fragmentMixBase))))return juce::String(v,1)+" dB";
 if(noiseId>=319&&noiseId<=321)return juce::String(v,1)+" dB";
 if((d.index>=231 && d.index<=233)||(d.index>=dualSecondBase+231&&d.index<=dualSecondBase+233))return juce::String(v,4);
 if(d.step>=1.f)return juce::String(juce::roundToInt(v));
 return juce::String(v,d.step>=0.1f?1:(d.step>=0.01f?2:3));
}
juce::String BiscotEditor::labelFor(int row) const{
 const int index=effectiveFragmentId(groups[(size_t)group][(size_t)row]);
 return (fragmentCurveId(index)?juce::String(editorDef(index-fragmentCurveBase).name)+" Curve":juce::String(editorDef(index).name))+", "+(index==275?proc.digiNoteLabel():index==fragmentSelectId?proc.fragmentLabel(juce::roundToInt(editorValue(index))):soundTrackerPatternId(index)?soundTrackerPatternLabel(index):formatValue(index))
  +((row==selected && observedAutomationParameter==selectedAutomationParameter() && observedAutomationState==1)?", Auto":"");
}
void BiscotEditor::populateGroup(){
 updateDualGroups();
 if(fragmentPage())rebuildFragmentPage();
 if(groups[size_t(group)].empty())group=0;
 proc.samplerAuditionPage.store(sectionLabel.isVisible()?(fragmentPage()?2:group==4?1:0):0);if(group!=4)proc.digiLearn.store(false);
 updating=true;grid.clear(juce::dontSendNotification);
 const auto& entries=groups[(size_t)group];
 for(int row=0;row<(int)entries.size();++row)grid.addItem(labelFor(row),row+1);
 selected=juce::jlimit(0,(int)entries.size()-1,lastSelected[(size_t)group]);
 grid.setSelectedId(selected+1,juce::dontSendNotification);
 sectionLabel.setText(sectionCaption(),juce::dontSendNotification);
 updating=false;selectedFromGrid();digiMappingOpen=false;proc.mappingListen.store(false);digiList.setName(fragmentPage()?"SID Fragments":"Digi Samples");digiList.setVisible(samplerPage()&&sectionLabel.isVisible());digiOpen.setVisible(group==4&&sectionLabel.isVisible()&&digiOpen.isEnabled());digiCurrent.setVisible(group==4&&sectionLabel.isVisible()&&digiCurrent.isEnabled());digiExport.setVisible(group==4&&sectionLabel.isVisible());refreshDigiList();updateSamplerControls();resized();repaint();
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
juce::File BiscotEditor::currentDigiSource() const{
 if(!proc.sidActive.load()||proc.sidIsCapturedItem())return {};
 const auto path=proc.state.state.getProperty("nativeSidPath").toString();
 if(!juce::File::isAbsolutePath(path))return {};
 const juce::File file(path);
 return file.existsAsFile()&&file.hasFileExtension("sid")?file:juce::File{};
}
void BiscotEditor::importCurrentDigi(){
 const auto file=currentDigiSource();if(file==juce::File{})return;
 if(digiChooser||digiImportStarting||proc.digiPendingJobs.load()>0||proc.digiCompletedJobs.load()!=digiImportSeen){announce(digiCurrent,"Digi import already running");return;}
 if(!proc.importDigiFile(file)){announce(digiCurrent,"Unable to start Digi import");return;}
 enterDigiAfterImport=false;digiImportFromPlayer=false;digiImportOriginGroup=group;
 digiImportSpeechAt=juce::Time::getMillisecondCounter();
 announce(digiCurrent,"Loading Digi samples");
}
void BiscotEditor::openDigiSamples(bool fromEmpty){
 if(digiChooser)return;
 if(digiImportStarting||proc.digiPendingJobs.load()>0||proc.digiCompletedJobs.load()!=digiImportSeen){auto* c=juce::Component::getCurrentlyFocusedComponent();announce(c&&isParentOf(c)?*c:static_cast<juce::Component&>(*this),"Digi import already running");return;}
 const bool fromPlayer=sidPanel&&sidPanel->isVisible();const int origin=group;
 const auto folderPreference=shortcuts::Settings::file().getSiblingFile("digi-open-folder.txt");
 const auto savedPath=folderPreference.loadFileAsString().trim();
 if(juce::File::isAbsolutePath(savedPath)){const juce::File saved(savedPath);if(saved.isDirectory())digiLastFolder=saved;}
 const auto initial=digiLastFolder.isDirectory()?digiLastFolder:juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
 digiChooser=std::make_unique<juce::FileChooser>("Open SID Samples",initial,"*.sid");
 digiChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<BiscotEditor>(this),fromEmpty,fromPlayer,origin](const juce::FileChooser& fc){
  if(!safe)return;const auto file=fc.getResult();
  juce::MessageManager::callAsync([safe,file,fromEmpty,fromPlayer,origin]{
   if(!safe)return;safe->digiChooser.reset();
   if(file.existsAsFile()){
    safe->digiLastFolder=file.getParentDirectory();
    const auto pref=shortcuts::Settings::file().getSiblingFile("digi-open-folder.txt");
    if(pref.getParentDirectory().createDirectory().wasOk())pref.replaceWithText(safe->digiLastFolder.getFullPathName());
   }
   if(!fromEmpty&&!safe->digiOpen.isShowing())return;
   if(!fromEmpty)safe->digiOpen.grabKeyboardFocus();if(file==juce::File{})return;
   safe->digiImportStarting=true;safe->startDigiImportAfterFocus(file,fromEmpty,fromPlayer,origin);
  });
 });
}
void BiscotEditor::startDigiImportAfterFocus(const juce::File& file,bool fromEmpty,bool fromPlayer,int origin,int attempt){
 // The native file chooser can steal or overwrite UIA notifications until
 // focus has returned to the editor. Do not start a fast import before the
 // loading message can be delivered from the restored focus.
 juce::Timer::callAfterDelay(attempt==0?180:75,[safe=juce::Component::SafePointer<BiscotEditor>(this),file,fromEmpty,fromPlayer,origin,attempt]{
  if(!safe)return;
  if(!fromEmpty&&!safe->digiOpen.isShowing()){safe->digiImportStarting=false;return;}
  auto* peer=safe->getPeer();auto* c=juce::Component::getCurrentlyFocusedComponent();
  if(peer&&peer->isFocused()&&!fromEmpty&&!safe->hasKeyboardFocus(true)){safe->digiOpen.grabKeyboardFocus();c=juce::Component::getCurrentlyFocusedComponent();}
  auto* target=c&&(c==safe.getComponent()||safe->isParentOf(c))?c:static_cast<juce::Component*>(safe.getComponent());
  auto* handler=target->getAccessibilityHandler();
  if(attempt<12&&safe->isShowing()&&(!peer||!peer->isFocused()||!safe->hasKeyboardFocus(true)||!handler||!handler->getNativeImplementation())){safe->startDigiImportAfterFocus(file,fromEmpty,fromPlayer,origin,attempt+1);return;}
  safe->digiImportStarting=false;safe->digiLastFolder=file.getParentDirectory();safe->digiImportSeen=safe->proc.digiCompletedJobs.load();safe->digiImportSpeechAt=juce::Time::getMillisecondCounter();
  const bool started=safe->proc.importDigiFile(file);safe->enterDigiAfterImport=started&&fromEmpty;safe->digiImportFromPlayer=fromPlayer;safe->digiImportOriginGroup=origin;
  if(safe->isShowing()&&peer&&peer->isFocused())announceToActiveScreenReader(*target,started?juce::String("Loading Digi samples"):juce::String("Unable to start Digi import"),true);
 });
}
void BiscotEditor::announceDigiImportResult(const juce::String& message,int attempt){
 juce::Timer::callAfterDelay(attempt==0?180:75,[safe=juce::Component::SafePointer<BiscotEditor>(this),message,attempt]{
  if(!safe||!safe->isShowing()||safe->digiChooser||safe->digiImportStarting)return;
  auto* peer=safe->getPeer();auto* c=juce::Component::getCurrentlyFocusedComponent();
  if(!peer||!peer->isFocused()||!c||(c!=safe.getComponent()&&!safe->isParentOf(c))){if(attempt<12)safe->announceDigiImportResult(message,attempt+1);return;}
  auto* handler=c->getAccessibilityHandler();if(!handler||!handler->getNativeImplementation()){if(attempt<12)safe->announceDigiImportResult(message,attempt+1);return;}
  announceToActiveScreenReader(*c,message,true);
 });
}
namespace {
juce::String digiImportMessage(int result,int count){
 return result>0?juce::String(result)+" new Digi samples. "+juce::String(count)+" in library":result==0?juce::String("No Digi samples found"):result==-2?juce::String("No new Digi samples, duplicates skipped"):result==-3?juce::String("Digi library memory limit reached"):juce::String("Unable to import SID samples");
}
}
#endif
void BiscotEditor::restoreDigiExportFocus(const juce::String& message){
 digiExportMenuOpen=false;if(!digiExport.isShowing())return;
 juce::Timer::callAfterDelay(100,[safe=juce::Component::SafePointer<BiscotEditor>(this),message]{if(!safe||!safe->digiExport.isShowing()||safe->digiExportMenuOpen)return;safe->digiExport.grabKeyboardFocus();safe->announce(safe->digiExport,message.isEmpty()?safe->digiExport.getButtonText():message+". "+safe->digiExport.getButtonText());});
}
void BiscotEditor::showDigiExportMenu(){
 if(digiExportJob){digiExportJob->signalThreadShouldExit();announce(digiExport,"Cancelling Digi export");return;}
 if(digiExportMenuOpen||digiExportChooser||digiMappingOpen)return;
 if(proc.digiCount()==0){restoreDigiExportFocus("No Digi samples");return;}
 digiExportMenuOpen=true;const bool mapped=proc.hasMappedDigi();juce::PopupMenu menu;menu.addSectionHeader("Digi Export");
 menu.addItem(1,"SoundFont SF2, 16 bit mono",mapped);menu.addItem(2,"SFZ with Samples folder",mapped);menu.addItem(3,"LSFX Instrument Project",mapped);menu.addItem(4,"Raw WAV, all samples");
 announceToActiveScreenReader(digiExport,"Digi Export format",true);juce::Component::SafePointer<BiscotEditor> safe(this);
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&digiExport),[safe](int result){if(!safe)return;if(result==0){safe->restoreDigiExportFocus();return;}if(result==1)safe->chooseDigiAddress(false);else safe->chooseDigiExportFolder(static_cast<DigiExportFormat>(result));});
}
namespace {
class DigiAddressDialog final : public KeyboardAlertWindow, private juce::ListBoxModel {
 struct AddressList final:juce::ListBox {
  DigiAddressDialog& dialog;
  explicit AddressList(DigiAddressDialog& d):juce::ListBox("Address"),dialog(d){}
  bool keyPressed(const juce::KeyPress& k)override{if(k.getModifiers().getRawFlags()==0){if(k.getKeyCode()==juce::KeyPress::returnKey){dialog.exitModalState(1);return true;}if(k.getKeyCode()==juce::KeyPress::escapeKey){dialog.exitModalState(0);return true;}}return juce::ListBox::keyPressed(k);}
 } list{*this};
 juce::String label;int count;
 int getNumRows()override{return count;}
 juce::String getNameForRow(int row)override{return label+" "+juce::String(row).paddedLeft('0',3);}
 void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected)override{if(selected)g.fillAll(juce::Colour(0xff365d82));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
 void selectedRowsChanged(int row)override{if(row>=0&&row<count){const auto text=getNameForRow(row);list.setTitle(text);if(list.hasKeyboardFocus(true))announceToActiveScreenReader(list,text);}}
public:
 DigiAddressDialog(juce::Component* parent,bool program):KeyboardAlertWindow(program?"SF2 Program":"SF2 Bank",program?"Choose program":"Choose bank",juce::MessageBoxIconType::NoIcon,parent),label(program?"Program":"Bank"),count(program?128:129){list.setModel(this);list.setName(label);list.setTitle(label+" 000");list.setRowHeight(24);list.setSize(300,240);list.setWantsKeyboardFocus(true);list.setMultipleSelectionEnabled(false);addCustomComponent(&list);addButton("OK",1,juce::KeyPress(juce::KeyPress::returnKey));addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));list.selectRow(0);}
 ~DigiAddressDialog()override{list.setModel(nullptr);removeCustomComponent(0);}
 int address()const{return list.getSelectedRow();}
 void focusList(){list.grabKeyboardFocus();announceToActiveScreenReader(list,"SF2 "+getNameForRow(list.getSelectedRow()),true);}
};
}
void BiscotEditor::chooseDigiAddress(bool program,int bank){
 auto* dialog=new DigiAddressDialog(this,program);juce::Component::SafePointer<BiscotEditor> safe(this);
 dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe,dialog,program,bank](int result){if(!safe)return;int n=dialog->address();juce::MessageManager::callAsync([safe,result,n,program,bank]{if(!safe)return;if(result!=1||n<0){safe->restoreDigiExportFocus();return;}if(program)safe->chooseDigiExportFolder(DigiExportFormat::sf2,bank,n);else safe->chooseDigiAddress(true,n);});}),true);dialog->focusList();
}
void BiscotEditor::chooseDigiExportFolder(DigiExportFormat format,int bank,int program){
 const auto initial=digiExportFolder.isDirectory()?digiExportFolder:juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
 digiExportChooser=std::make_unique<juce::FileChooser>("Choose Digi export folder",initial,juce::String());juce::Component::SafePointer<BiscotEditor> safe(this);
 digiExportChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectDirectories,[safe,format,bank,program](const juce::FileChooser& fc){if(!safe)return;auto target=fc.getResult();juce::MessageManager::callAsync([safe,target,format,bank,program]{if(!safe)return;safe->digiExportChooser.reset();if(!target.isDirectory()){safe->restoreDigiExportFocus();return;}safe->digiExportFolder=target;safe->digiExportJob=std::make_unique<DigiExportJob>(safe->proc.digiExportSnapshot(),float(safe->proc.param(274)*std::pow(10.,safe->proc.param(8)/20.)),format,target,bank,program);if(!safe->digiExportJob->startThread()){safe->digiExportJob.reset();safe->restoreDigiExportFocus("Cannot start Digi export");return;}safe->digiExport.setButtonText("Cancel Digi Export");safe->restoreDigiExportFocus("Digi export started");});});
}
void BiscotEditor::pollDigiExport(){if(digiExportJob&&!digiExportJob->isThreadRunning()){auto error=digiExportJob->error;auto folder=digiExportJob->folder;digiExportJob.reset();digiExport.setButtonText("Export Digi");if(digiExport.isShowing())announce(digiExport,error.isEmpty()?"Digi export complete. "+folder.getFullPathName():error);}}
int BiscotEditor::getNumRows(){return digiMappingOpen?3:int(digiRows.size());}
juce::String BiscotEditor::getNameForRow(int row){
 if(digiMappingOpen){static const char* names[]={"Original Key","Low Key","High Key"};return row>=0&&row<3?juce::String(names[row])+", "+juce::String(digiMapDraft[size_t(row)]):juce::String();}
 return row>=0&&row<int(digiRows.size())?((!fragmentPage()&&digiMarks.marked(row)?juce::String("Selected. "):juce::String())+(fragmentPage()?proc.fragmentLabel(digiRows[size_t(row)]):proc.digiSampleLabel(digiRows[size_t(row)]))):juce::String();
}
void BiscotEditor::paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool sel){if(sel)g.fillAll(juce::Colour(0xff365d82));else if(!fragmentPage()&&!digiMappingOpen&&digiMarks.marked(row))g.fillAll(juce::Colour(0xff25473a));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
void BiscotEditor::updateFragmentListTitle(bool entering){
 if(!samplerPage()||digiMappingOpen)return;
 const auto row=digiList.getSelectedRow();const auto text=row>=0&&row<getNumRows()?getNameForRow(row):juce::String("Empty");
 const auto old=digiList.getTitle();if(!entering&&(old==text||old=="List. "+text))return;
 const auto next=(entering?juce::String("List. "):juce::String())+text;
 if(old!=next)digiList.setTitle(next);
}
void BiscotEditor::DigiList::focusGained(FocusChangeType cause){
 owner.updateFragmentListTitle(true);juce::ListBox::focusGained(cause);
}
void BiscotEditor::focusFragmentList(){
 const bool already=digiList.hasKeyboardFocus(true);updateFragmentListTitle(true);digiList.grabKeyboardFocus();
 if(already)announce(digiList,"List. "+getNameForRow(digiList.getSelectedRow()));
}
void BiscotEditor::clearSamplerPreview(){digiPreviewArmed=fragmentPreviewArmed=false;proc.digiPreview.store(-2);proc.stopFragmentPreview();}
void BiscotEditor::toggleSamplerPreview(int slot,int action){
 if(fragmentPage()){
  if(action==2){fragmentPreviewArmed=true;proc.previewFragment(slot,2);}
  else if(fragmentPreviewArmed){fragmentPreviewArmed=false;if(action==1&&proc.fragmentStatus.load()>0)proc.previewFragment(slot,1);else proc.stopFragmentPreview();}
  else{fragmentPreviewArmed=true;proc.previewFragment(slot,action);}
 }else if(proc.digiSampleExists(slot)){digiPreviewArmed=!digiPreviewArmed;proc.digiPreview.store(digiPreviewArmed?slot:-2);}
}
void BiscotEditor::selectedRowsChanged(int row){
 const auto title=row>=0&&row<getNumRows()?getNameForRow(row):juce::String("Empty");
 const bool titleChanged=digiList.getTitle()!=title&&(digiMappingOpen||digiList.getTitle()!="List. "+title);if(titleChanged)digiList.setTitle(title);
 if(digiMappingOpen){proc.mappingTarget.store(row);proc.mappingListen.store(row>=0&&row<3&&digiList.hasKeyboardFocus(true));}
 if(digiListUpdating||row<0||row>=getNumRows()||!titleChanged)return;
 if(!digiMappingOpen){if(fragmentPage()){const int previous=proc.fragmentSelected.exchange(digiRows[size_t(row)]);if(previous!=digiRows[size_t(row)]){proc.stopFragmentPreview();if(fragmentSubsliceEndpoint){fragmentSubsliceEndpoint=0;populateGroup();}proc.seekFragmentPreview(digiRows[size_t(row)],proc.fragmentBounds(digiRows[size_t(row)],false)[0]);if(fragmentPreviewArmed)proc.previewFragment(digiRows[size_t(row)],2);}fragmentChip=std::min(fragmentChip,proc.fragmentChipCount()-1);sectionLabel.setText(sectionCaption(),juce::dontSendNotification);}else{const int previous=proc.digiSelected.load();proc.setDigiEditValue(275,float(digiRows[size_t(row)]));if(digiPreviewArmed&&previous!=digiRows[size_t(row)])proc.digiPreview.store(digiRows[size_t(row)]);}if(group==4||fragmentPage()){value.setValue(editorValue(currentIndex()),juce::dontSendNotification);refreshLabels(true);}}
 if(digiList.hasKeyboardFocus(true))announce(digiList,getNameForRow(row));
}
void BiscotEditor::applyMappingNotes(){
 if(!digiMappingOpen)return;
 bool changed=false;for(size_t i=0;i<3;++i){const int note=proc.mappingNotes[i].exchange(-1);if(note>=0&&note<=127){const int old=digiMapDraft[i];if(i==0&&digiMapDraft[1]==old&&digiMapDraft[2]==old)digiMapDraft[1]=digiMapDraft[2]=note;digiMapDraft[i]=note;changed=true;}}
 if(changed){selectedRowsChanged(digiList.getSelectedRow());digiList.repaint();}
}
void BiscotEditor::refreshDigiList(){
 if(digiMappingOpen)return;
 digiListUpdating=true;std::vector<int> rows;if(fragmentPage()){for(int i=0;i<proc.fragmentCount();++i)rows.push_back(i);}else for(int i=0;i<proc.digiLibrarySize();++i)if(proc.digiSampleExists(i))rows.push_back(i);
 if(rows!=digiRows){digiMarks.clear();digiRows=std::move(rows);digiMarks.resize(int(digiRows.size()));digiList.updateContent();}
 auto it=std::find(digiRows.begin(),digiRows.end(),fragmentPage()?proc.fragmentSelected.load():proc.digiSelected.load());
 if(it!=digiRows.end()){const int target=int(it-digiRows.begin());if(digiList.getSelectedRow()!=target)digiList.selectRow(target,true,true);}else if(!digiRows.empty()){if(fragmentPage())proc.fragmentSelected.store(digiRows.front());else proc.setDigiEditValue(275,float(digiRows.front()));if(digiList.getSelectedRow()!=0)digiList.selectRow(0,true,true);}else if(digiList.getSelectedRow()>=0)digiList.deselectAllRows();
 selectedRowsChanged(digiList.getSelectedRow());digiList.repaint();digiListUpdating=false;updateSamplerControls();
}
bool BiscotEditor::samplerGridAvailable()const{return !samplerPage()||(fragmentPage()?proc.fragmentCount()>0:proc.hasMappedDigi());}
void BiscotEditor::updateSamplerControls(){
 if(!sectionLabel.isVisible())return;
 if(samplerPage()&&!samplerGridAvailable())samplerGridOpen=false;
 const bool enabled=samplerGridAvailable()&&(!samplerPage()||samplerGridOpen);
 const bool layoutChanged=grid.isVisible()!=enabled;
 const bool moveFocus=!enabled&&(grid.hasKeyboardFocus(true)||value.hasKeyboardFocus(true)||edit.hasKeyboardFocus(true));
 grid.setVisible(enabled);value.setVisible(enabled);edit.setVisible(enabled);
 if(samplerPage()){
  const bool listArea=!samplerGridOpen||!samplerGridAvailable();
  digiList.setVisible(listArea);digiOpen.setVisible(listArea&&group==4&&digiOpen.isEnabled());digiCurrent.setVisible(listArea&&group==4&&digiCurrent.isEnabled());digiExport.setVisible(listArea&&group==4);
  editShortcuts.setVisible(false);hostClose.setVisible(false);
 }else{editShortcuts.setVisible(true);hostClose.setVisible(false);}
 if(moveFocus&&digiList.isShowing())digiList.grabKeyboardFocus();
 if(layoutChanged)resized();repaint();
}
void BiscotEditor::focusSamplerList(bool announceEnvironment){
 samplerGridOpen=false;updateSamplerControls();resized();
 if(announceEnvironment){const auto name=fragmentPage()?juce::String("SID Fragments"):juce::String("Digi Tune");digiList.grabKeyboardFocus();announce(digiList,name+". List. "+(digiList.getSelectedRow()>=0?getNameForRow(digiList.getSelectedRow()):juce::String("Empty")));}
 else focusFragmentList();
}
void BiscotEditor::samplerListTab(juce::Component* source,bool backwards){
 // Fragment list has only Grid as its Tab partner. Digi import/export
 // remains reachable from the list (reverse Tab when a grid exists).
 if(source==&digiList&&samplerGridAvailable()&&(!backwards||fragmentPage())){focus(Control::grid);return;}
 std::vector<juce::Component*> controls{&digiList,&digiOpen,&digiCurrent,&digiExport};
 controls.erase(std::remove_if(controls.begin(),controls.end(),[](auto* c){return !c->isShowing()||!c->isEnabled();}),controls.end());
 if(controls.size()<2)return;const auto it=std::find(controls.begin(),controls.end(),source);const int n=int(controls.size()),i=it==controls.end()?0:int(it-controls.begin());
 auto* target=controls[size_t((i+(backwards?n-1:1))%n)];if(target==&digiList)updateFragmentListTitle(true);target->grabKeyboardFocus();
}
void BiscotEditor::rememberSamplerLocation(){
 if(!samplerPage())return;auto& m=samplerLocations[fragmentPage()?1:0];m.grid=samplerGridOpen&&samplerGridAvailable();
 m.id=groups[size_t(group)].empty()?-1:groups[size_t(group)][size_t(selected)];
 m.control=edit.hasKeyboardFocus(true)?Control::edit:value.hasKeyboardFocus(true)?Control::value:Control::grid;
 if(fragmentPage()){m.page=fragmentAltPage;m.endpoint=fragmentSubsliceEndpoint;m.chip=fragmentChip;}
 const auto key="editorSampler"+juce::String(fragmentPage()?1:0);auto& state=proc.state.state;
 state.setProperty(juce::Identifier(key+"Grid"),m.grid,nullptr);state.setProperty(juce::Identifier(key+"Id"),m.id,nullptr);state.setProperty(juce::Identifier(key+"Page"),m.page,nullptr);state.setProperty(juce::Identifier(key+"Endpoint"),m.endpoint,nullptr);state.setProperty(juce::Identifier(key+"Chip"),int(m.chip),nullptr);state.setProperty(juce::Identifier(key+"Control"),int(m.control),nullptr);
}
void BiscotEditor::restoreSamplerLocation(){
 const auto m=samplerLocations[fragmentPage()?1:0];if(!m.grid||!samplerGridAvailable()){focusSamplerList(true);return;}
 const auto& rows=groups[size_t(group)];const auto it=std::find(rows.begin(),rows.end(),m.id);if(it!=rows.end()){grid.setSelectedId(int(it-rows.begin())+1,juce::dontSendNotification);selectedFromGrid();}
 focus(m.control);auto& destination=m.control==Control::edit?static_cast<juce::Component&>(edit):m.control==Control::value?static_cast<juce::Component&>(value):static_cast<juce::Component&>(grid);announce(destination,(fragmentPage()?juce::String("SID Fragments. "):juce::String("Digi Tune. "))+labelFor(selected));
}
void BiscotEditor::focusSampler(bool list){if(list)focusSamplerList(true);else restoreSamplerLocation();}
bool BiscotEditor::canEnterSampler(int target){return target==4||target==13;}
bool BiscotEditor::handleDigiListKey(const juce::KeyPress& k){
 if(shortcuts::isHostUndoKey(k))return false;
 using K=juce::KeyPress;const auto code=k.getKeyCode();const auto m=k.getModifiers();const int row=digiList.getSelectedRow(),n=getNumRows();
 if(m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&(code=='C'||code==K::F4Key)){requestHostClose();return true;}
 if(code==K::escapeKey&&digiMappingOpen){digiMappingOpen=false;proc.mappingListen.store(false);digiList.updateContent();refreshDigiList();announce(digiList,"Mapping cancelled. "+getNameForRow(digiList.getSelectedRow()));return true;}
 if(code==K::tabKey&&!m.isCtrlDown()&&!m.isAltDown()){if(!digiMappingOpen)samplerListTab(&digiList,m.isShiftDown());return true;}
 if(!digiMappingOpen&&fragmentPage()&&code==K::spaceKey){const auto chord=shortcuts::fromKey(k);if(chord.mods==0||chord.mods==shortcuts::ctrl||chord.mods==(shortcuts::ctrl|shortcuts::alt)){if(row>=0&&row<n)toggleSamplerPreview(digiRows[size_t(row)],chord.mods==0?0:chord.mods==shortcuts::ctrl?1:2);return true;}}
 if(code==K::spaceKey&&!m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&!digiMappingOpen){if(row>=0&&row<n)toggleSamplerPreview(digiRows[size_t(row)]);return true;}
 if(fragmentPage()&&!digiMappingOpen&&code==K::deleteKey&&m.getRawFlags()==0){if(row>=0&&row<n){fragmentSubsliceEndpoint=0;proc.removeFragment(digiRows[size_t(row)]);if(proc.fragmentCount()==0){populateGroup();focusSamplerList();announce(digiList,"Fragment removed. Empty");return true;}populateGroup();focusFragmentList();announce(digiList,"Fragment removed. "+getNameForRow(digiList.getSelectedRow()));}return true;}
 if(!fragmentPage()&&!digiMappingOpen){
  digiMarks.resize(n);if(!m.isShiftDown())digiMarks.endRange();
  auto speakMarks=[&]{digiList.repaint();digiList.setTitle(getNameForRow(digiList.getSelectedRow()));announce(digiList,getNameForRow(digiList.getSelectedRow()));};
  if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&code=='A'){digiMarks.all();speakMarks();return true;}
  if(m.isCtrlDown()&&!m.isAltDown()&&!m.isShiftDown()&&code==K::deleteKey){digiMarks.clear();speakMarks();return true;}
  if(m.isShiftDown()&&!m.isCtrlDown()&&!m.isAltDown()&&code==K::spaceKey){digiMarks.toggle(row);speakMarks();return true;}
  if(m.isShiftDown()&&!m.isCtrlDown()&&!m.isAltDown()&&(code==K::upKey||code==K::downKey)){const int target=digiMarks.extend(row,code==K::downKey?1:-1);if(target>=0&&target!=row)digiList.selectRow(target);speakMarks();return true;}
 }
 if(code==K::returnKey&&m.getRawFlags()==0){
#if defined(BISCOT_PORTABLE_PLAYER)
  if(fragmentPage())return true; // list Enter never opens MIDI mapping in portable
#endif
  if(row<0||row>=n)return true;
  if(!digiMappingOpen){digiMappingSlots.clear();if(!fragmentPage())for(int marked:digiMarks.rows())digiMappingSlots.push_back(digiRows[size_t(marked)]);digiMappingSlot=digiMappingSlots.empty()?digiRows[size_t(row)]:digiMappingSlots.front();digiMapDraft=fragmentPage()?proc.fragmentMapping(digiMappingSlot):proc.digiMapping(digiMappingSlot);for(auto& n:proc.mappingNotes)n.store(-1);digiMappingOpen=true;digiList.updateContent();digiList.selectRow(0);selectedRowsChanged(0);digiList.repaint();}
  else {applyMappingNotes();if(!fragmentPage()&&digiMappingSlots.size()>1){const int result=proc.concatenateDigiSamples(digiMappingSlots,digiMapDraft[0],digiMapDraft[1],digiMapDraft[2]);if(result<0){announce(digiList,result==-3?"Key range already mapped to another sample":result==-2?"Digi bank memory limit":"Invalid key range or sample selection");return true;}digiMarks.clear();}else if(!(fragmentPage()?proc.setFragmentMapping(digiMappingSlot,digiMapDraft[0],digiMapDraft[1],digiMapDraft[2]):proc.setDigiMapping(digiMappingSlot,digiMapDraft[0],digiMapDraft[1],digiMapDraft[2]))){announce(digiList,"Invalid key range. Low Key must not exceed High Key");return true;}else if(!fragmentPage()){proc.setDigiEditValue(275,float(digiMappingSlot));digiMarks.clear();}digiMappingSlots.clear();digiMappingOpen=false;proc.mappingListen.store(false);digiList.updateContent();refreshDigiList();announce(digiList,"Mapped. "+getNameForRow(digiList.getSelectedRow()));}return true;
 }
 if(digiMappingOpen&&row>=0&&row<3){
  const auto chord=shortcuts::fromKey(k);auto matches=[&](const char* id){return shortcutSettings.get(id)==chord;};
  auto& v=digiMapDraft[size_t(row)];int next=v;
  if(matches("up"))next++;else if(matches("down"))next--;else if(matches("largeUp"))next+=12;else if(matches("largeDown"))next-=12;else if(matches("maximum"))next=127;else if(matches("minimum"))next=0;else if(matches("fastUp"))next+=10;else if(matches("fastDown"))next-=10;
  else goto digiNavigation;
  next=std::clamp(next,0,127);if(next!=v){if(row==0&&digiMapDraft[1]==v&&digiMapDraft[2]==v)digiMapDraft[1]=digiMapDraft[2]=next;v=next;selectedRowsChanged(row);digiList.repaint();}return true;
 }
 digiNavigation:
 if(handleFragmentEditorKey(k,Control::grid))return true;
 if(!digiMappingOpen&&samplerGridOpen&&handleFragmentChipKey(k,Control::grid))return true;
 if(!m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey)){
  if(n>0){const int target=code==K::homeKey?0:code==K::endKey?n-1:std::clamp(row+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-8:8),0,n-1);if(target!=row)digiList.selectRow(target);}return true;
 }
 if(digiMappingOpen)return true;
 const auto chord=shortcuts::fromKey(k);
 if(chord.mods==shortcuts::ctrl&&code=='G'){focusSamplerList();return true;}
#if defined(BISCOT_PORTABLE_PLAYER)
 if(fragmentPage()&&(shortcutSettings.matches("sidCtlOpenTracker",chord)||chord==shortcuts::Chord{'S',shortcuts::ctrl|shortcuts::shift}))return handleKey(k,Control::grid);
#endif
 if(shortcutSettings.assigned(chord)>=0||shortcutSettings.original(chord)>=0||(samplerPage()&&code==K::escapeKey&&chord.mods==0)){if(handleKey(k,Control::grid))return true;}
 // Never pass unused navigation keys to JUCE's native ListBox, which can
 // select or announce the same row again at an edge.
 return code==K::upKey||code==K::downKey||code==K::leftKey||code==K::rightKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey;
}
void BiscotEditor::selectedFromGrid(){
 if(updating)return;
 const int n=grid.getSelectedId()-1;
 if(!juce::isPositiveAndBelow(n,(int)groups[(size_t)group].size()))return;
 selected=n;lastSelected[(size_t)group]=n;if(fragmentPage())fragmentPageRows[size_t(fragmentAltPage)]=n;
 rememberLocation();
 attachment.reset();value.onValueChange={};
 syncAutomationIndicator(true);
 const auto& d=currentDef();
 value.setRange(d.low,d.index==275?std::max(1,proc.digiLibrarySize()-1):d.index==fragmentSelectId?std::max(1,proc.fragmentCount()-1):d.high,d.step>0?d.step:0.001);
 // Native Value announces the same four-decimal duty cycle as Grid.
 const int noiseId=dualSecondParameter(d.index)?d.index-dualSecondBase:d.index;
 if(d.choices&&d.choices[0]){juce::StringArray labels;labels.addTokens(juce::String(d.choices),"|","");value.textFromValueFunction=[labels,low=std::min(0.f,d.low)](double v){return labels[juce::jlimit(0,labels.size()-1,juce::roundToInt(v-low))];};}
 else if(fragmentFixedNoteControl(d.index))value.textFromValueFunction=[](double v){const int n=juce::roundToInt(v);return juce::String(n)+" ("+juce::MidiMessage::getMidiNoteName(n,true,true,4)+")";};
 else if(d.index==fragmentSelectId)value.textFromValueFunction=[this](double v){return proc.fragmentLabel(juce::roundToInt(v));};
 else if(dualPanControl(d.index))value.textFromValueFunction=[](double v){const int n=juce::roundToInt(v);return n==0?juce::String("Center"):juce::String(std::abs(n))+(n<0?"L":"R");};
 else if((noiseId>=319&&noiseId<=321)||liveWaveVolumeParameter(noiseId)||fragmentNoiseVolumeId(d.index)||sidIsWaveVolume(size_t(std::max(0,d.index-fragmentMixBase))))value.textFromValueFunction=[](double v){return juce::String(v,1)+" dB";};
 else if((d.index>=231 && d.index<=233)||(d.index>=dualSecondBase+231&&d.index<=dualSecondBase+233))
  value.textFromValueFunction=[](double v){return juce::String(v,4);};
 else if(fragmentTimeBoundary(d.index)||d.index==fragmentBeatsId||d.index==fragmentMixBase+int(sidSourceBpmIndex))value.textFromValueFunction=[](double v){return juce::String(v,3);};
 else value.textFromValueFunction={};
 value.setValue(editorValue(d.index),juce::dontSendNotification);
 updateAutomationAccessibilityNames();
 edit.setText(formatValue(d.index),juce::dontSendNotification);
 if(d.index==3||isDigiLocalParameter(d.index)||fragmentLocalId(d.index)||dualLocalControl(d.index)){value.onValueChange=[this]{if(!updating)setValue(value.getValue(),false);};}
 else attachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state,BiscotProcessor::id(d.index),value);
 refreshLabels(true);
 repaint(drawingArea);
}
void BiscotEditor::refreshLabels(bool force){
 if(updating || (presetBrowser && presetBrowser->active()))return;
 bool changed=false;
 for(int i=0;i<(int)groups[(size_t)group].size();++i){
  const auto label=labelFor(i);
  if((force&&!samplerPage()) || label!=grid.getItemText(i)){
   grid.changeItemText(i+1,label);changed=true;
  }
 }
 if(changed){grid.setSelectedId(selected+1,juce::dontSendNotification);repaint(drawingArea);}
 if(currentIndex()==3||currentIndex()==dualMode1||currentIndex()==dualMode2){const auto current=editorValue(currentIndex());if(value.getValue()!=current)value.setValue(current,juce::dontSendNotification);}
 if(!edit.hasKeyboardFocus(true)){const auto text=formatValue(currentIndex());if(edit.getText()!=text)edit.setText(text,juce::dontSendNotification);}
}
void BiscotEditor::timerCallback(){
#if defined(BISCOT_PORTABLE_PLAYER)
 if(!isShowing())return;
#endif
 installHostUndoForwarder();
 pollDigiExport();
#if defined(BISCOT_NATIVE_SID_PLAYER)
 // Give even a direct, almost instantaneous import time to announce Loading
 // before changing the focused control. The worker itself is not delayed.
 const bool digiSpeechReady=juce::Time::getMillisecondCounter()-digiImportSpeechAt>=650u;
 const int importDone=proc.digiCompletedJobs.load();
 if(digiSpeechReady&&importDone!=digiImportSeen){
  digiImportSeen=importDone;const int result=proc.digiImportResult.load();
  const bool enter=std::exchange(enterDigiAfterImport,false);
  const bool inPlayer=sidPanel&&sidPanel->isVisible();
  if(enter&&inPlayer==digiImportFromPlayer&&group==digiImportOriginGroup&&sectionLabel.isVisible()!=inPlayer){
   if(result>0&&proc.digiCount()>0){if(inPlayer)openSamplerFromSidPlayer(4,true);else openSamplerPage(4);}
  }else if(!inPlayer&&group==4&&digiOpen.isShowing()){
   refreshDigiList();
   if(result>0&&(digiOpen.hasKeyboardFocus(true)||digiCurrent.hasKeyboardFocus(true)))digiList.grabKeyboardFocus();
  }
  // Check completion before the SID Player early return, including when
  // the user has left Digi while the worker was running.
  announceDigiImportResult(digiImportMessage(result,proc.digiCount()));
 }
 if(sidPanel&&sidPanel->isVisible()){sidPanel->refresh();return;}
 if(const auto message=proc.takeCaptureMessage();message.isNotEmpty())announce(grid,message);
#endif
 if(digiMappingOpen){const int row=digiList.getSelectedRow();proc.mappingTarget.store(row);proc.mappingListen.store(row>=0&&row<3&&digiList.hasKeyboardFocus(true));applyMappingNotes();}
 const int fr=proc.fragmentRevision.load();if(fr!=lastFragmentRevision){lastFragmentRevision=fr;if(fragmentControlPage()&&!digiMappingOpen){if(fragmentPage()&&fragmentSubsliceEndpoint&&!proc.fragmentSubsliceNumber(proc.fragmentSelected.load())){fragmentSubsliceEndpoint=0;populateGroup();}if(fragmentPage())refreshDigiList();fragmentChip=std::min(fragmentChip,proc.fragmentChipCount()-1);sectionLabel.setText(sectionCaption(),juce::dontSendNotification);if(currentIndex()==fragmentSelectId){const bool wasUpdating=updating;updating=true;value.setRange(0,std::max(1,proc.fragmentCount()-1),1);updating=wasUpdating;}value.setValue(editorValue(currentIndex()),juce::dontSendNotification);refreshLabels(true);}}
 const int fs=proc.fragmentStatus.load();if(fs!=lastFragmentStatus){lastFragmentStatus=fs;if(fragmentPage()&&fs<0)announce(digiList.hasKeyboardFocus(true)?static_cast<juce::Component&>(digiList):static_cast<juce::Component&>(grid),"Unable to prepare fragment");}
 const auto learned=proc.digiLearned.exchange(-1);
 if(learned>=0&&group==4){value.setValue(proc.param(currentIndex()),juce::dontSendNotification);refreshLabels(true);announce(samplerGridOpen?static_cast<juce::Component&>(grid):static_cast<juce::Component&>(digiList),"Digi sample "+proc.digiNoteLabel()+". "+labelFor(selected));}
 else if(learned==-2&&group==4)announce(samplerGridOpen?static_cast<juce::Component&>(grid):static_cast<juce::Component&>(digiList),"No Digi sample assigned to this note");
 const int revision=proc.digiRevision.load();if(revision!=lastDigiRevision){lastDigiRevision=revision;if(group==4){refreshDigiList();if(currentIndex()==275)value.setRange(0,std::max(1,proc.digiLibrarySize()-1),1);value.setValue(proc.param(currentIndex()),juce::dontSendNotification);refreshLabels(true);}}
 const auto chord=shortcutSettings.get("theme");
 if(themeKeyDown && (chord==shortcuts::disabledChord || !juce::KeyPress::isKeyCurrentlyDown(chord.code)))themeKeyDown=false;
 if(shortcutEditor.isVisible())return;
 if(isSynthGroup(group)&&!edit.hasKeyboardFocus(true)&&(!presetBrowser||!presetBrowser->active())&&sectionLabel.isVisible()&&updateDualGroups())populateGroup();
 pollAutomationIndicator();if(!presetBrowser || !presetBrowser->active())refreshLabels();
}
void BiscotEditor::select(int i){
 i=juce::jlimit(0,(int)groups[(size_t)group].size()-1,i);
 if(i==selected)return; // silent boundaries: no selection change, no speech
 // Native ComboBox selection remains silent to avoid duplicate screen reader
 // announcements. We explicitly announce only the NEW parameter and value.
 grid.setSelectedId(i+1,juce::dontSendNotification);
 selectedFromGrid();
 announce(grid,labelFor(selected));
}
void BiscotEditor::move(int rows,int cols){
 const int total=(int)groups[(size_t)group].size();
 const int col=selected/rowsPerColumn;
 const int newCol=col+cols;
 if(newCol<0 || newCol*rowsPerColumn>=total)return;
 int target=juce::jlimit(newCol*rowsPerColumn,juce::jmin(total-1,(newCol+1)*rowsPerColumn-1),selected+rows+cols*rowsPerColumn);
 select(target);
}
juce::String BiscotEditor::sectionCaption() const{
 if(oplGridMode&&isSynthGroup(group))return juce::String("YM3812 | ")+(group==0?"Global":group==1?"Voice "+juce::String(oplGridVoice+1):group==2?"MIDI Voice Groups":"Master")+(keyboardTheme()?" | Keyboard":"");
 auto caption=(group==4?juce::String("Digi Tune"):fragmentPage()?juce::String("SID Fragments | ")+groupNames[size_t(fragmentAltPage)]:groupNames[(size_t)group])+(keyboardTheme()?" | Keyboard":"");
 if(fragmentPage())caption+=(fragmentSubsliceEndpoint?juce::String(" | Subslice ")+juce::String(proc.fragmentSubsliceNumber(proc.fragmentSelected.load()))+" of "+juce::String(proc.fragmentSubsliceCount(proc.fragmentSelected.load()))+(fragmentSubsliceEndpoint==1?" Start":" End"):juce::String(" | Global"));
 if(fragmentControlPage()&&proc.fragmentChipCount()>1)return caption+" | SID "+juce::String(std::min(fragmentChip,proc.fragmentChipCount()-1)+1);
 if(samplerPage())return caption;
 if(fragmentSynthGridMode)return caption+" | SID Fragments";
 return caption+" ("+juce::String(group+1-(group>4?1:0))+"/12)"+(proc.dualSidEnabled()?juce::String(" | SID ")+juce::String(synthChip+1):juce::String{});
}
void BiscotEditor::rebuildFragmentPage(){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 auto& rows=groups[13];rows.clear();
 for(int id:baseGroups[13]){
#if defined(BISCOT_PORTABLE_PLAYER)
  if(id==1000||id==1012||id==1013)continue; // MIDI-only controls; Root Note remains a musical pitch reference.
#endif
  const int page=fragmentCrossControl(id)?12:fragmentEnvControl(id)?fragmentEnvPage(id):fragmentLfoControl(id)?6+fragmentLfoPage(id):fragmentKeyFollowControl(id)?1+(id-fragmentKeyFollowBase)%3:fragmentFixedNoteControl(id)?1+(id-fragmentFixedNoteBase)%3:fragmentNoiseFollowControl(id)?1+(id-fragmentNoiseFollowBase)%3:id>=fragmentMixBase?fragmentGroup(size_t(id-fragmentMixBase)):0;
  if(page==fragmentAltPage){
   if(!fragmentSubsliceEndpoint||fragmentTimeBoundary(id)||fragmentLaneEligible(id))rows.push_back(id);
   FragmentLaneSpec spec;if(fragmentSubsliceEndpoint&&fragmentLaneSpec(id,spec)&&!spec.discrete)rows.push_back(fragmentCurveBase+id);
  }
 }
 lastSelected[13]=std::clamp(fragmentPageRows[size_t(fragmentAltPage)],0,std::max(0,int(rows.size())-1));
#endif
}
void BiscotEditor::selectFragmentPage(int page){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(page==4||page==9||page==10||page==11||page<0||page>12||!samplerGridAvailable())return;
 if(page!=fragmentAltPage){
  if(page>=1&&page<=3&&fragmentAltPage>=1&&fragmentAltPage<=3)fragmentPageRows[size_t(page)]=selected;
  fragmentAltPage=page;parameterSearch.reset();populateGroup();
 }
 focus(Control::grid,true);announce(grid,sectionCaption()+". "+labelFor(selected));
#endif
}
void BiscotEditor::seekFragmentScope(double at){
 const int slot=proc.fragmentSelected.load();const auto b=proc.fragmentBounds(slot,fragmentSubsliceEndpoint!=0);
 const auto loop=proc.fragmentLoopRange(slot,fragmentSubsliceEndpoint!=0);
 proc.seekFragmentPreview(slot,at,fragmentSubsliceEndpoint?b[0]:-1.,fragmentSubsliceEndpoint?b[1]:-1.,fragmentSubsliceEndpoint?loop[0]:-1.,fragmentSubsliceEndpoint?loop[1]:-1.);
}
void BiscotEditor::setFragmentScope(int endpoint,double at){
 const auto& oldRows=groups[13];int raw=oldRows.empty()?1007:oldRows[size_t(std::clamp(selected,0,int(oldRows.size())-1))];
 if(!endpoint&&fragmentCurveId(raw))raw-=fragmentCurveBase;
 fragmentSubsliceEndpoint=endpoint;seekFragmentScope(at);rebuildFragmentPage();
 const auto it=std::find(groups[13].begin(),groups[13].end(),raw);if(it!=groups[13].end())fragmentPageRows[size_t(fragmentAltPage)]=int(it-groups[13].begin());
 populateGroup();
}
bool BiscotEditor::handleFragmentEditorKey(const juce::KeyPress& k,Control c){
 if(!fragmentPage())return false;
 const auto chord=shortcuts::fromKey(k);const auto code=k.getKeyCode();
 if(chord.mods==shortcuts::ctrl&&code=='G'){
  if(c==Control::edit&&!commitEdit())return true;
  if(digiMappingOpen){digiMappingOpen=false;proc.mappingListen.store(false);digiList.updateContent();refreshDigiList();}
  focusSamplerList();return true;
 }
 if(digiMappingOpen||c==Control::edit)return false;
 if(proc.fragmentCount()==0)return false;
 const int slot=proc.fragmentSelected.load();const auto Kleft=juce::KeyPress::leftKey,Kright=juce::KeyPress::rightKey;
 const auto speak=[&](const juce::String& text){announce(digiList.hasKeyboardFocus(true)?static_cast<juce::Component&>(digiList):static_cast<juce::Component&>(grid),text);};
 const auto localSpeech=[&](){speak("Subslice "+juce::String(proc.fragmentSubsliceNumber(slot))+" of "+juce::String(proc.fragmentSubsliceCount(slot))+(fragmentSubsliceEndpoint==1?" Start":" End"));};
 if(chord.mods==shortcuts::alt&&(code=='G'||code=='Q'||code=='W')){
  if(code=='G'&&fragmentSubsliceEndpoint){setFragmentScope(0,proc.fragmentCursor(slot));speak("Global");return true;}
  if(!proc.fragmentSubsliceRecall(slot)){speak("No subslice");return true;}
  const auto b=proc.fragmentBounds(slot,true);const bool end=code=='W';setFragmentScope(end?2:1,end?b[1]:b[0]);localSpeech();return true;
 }
 if(chord.mods==shortcuts::ctrl&&(code=='Q'||code=='W')){
  const bool end=code=='W';const double at=proc.fragmentCursor(slot);const bool local=fragmentSubsliceEndpoint!=0;
  if(!proc.fragmentSubsliceMark(slot,end,at,local)){speak("Invalid or overlapping subslice boundary");return true;}
  if(end||local){const auto b=proc.fragmentBounds(slot,true);setFragmentScope(fragmentSubsliceEndpoint?fragmentSubsliceEndpoint:1,local?at:b[0]);localSpeech();}else speak("Subslice Start, "+juce::String(at,3));return true;
 }
 if(chord.mods==shortcuts::ctrl&&(code==Kleft||code==Kright)){
  const auto b=proc.fragmentBounds(slot,fragmentSubsliceEndpoint!=0);const double at=std::clamp(proc.fragmentCursor(slot)+(code==Kleft?-.2:.2),b[0],b[1]);if(std::abs(at-proc.fragmentCursor(slot))>1.e-6)seekFragmentScope(at);return true;
 }
 if(chord.mods==(shortcuts::ctrl|shortcuts::alt)&&(code==Kleft||code==Kright)){
  if(proc.fragmentSubsliceNavigate(slot,code==Kleft?-1:1)){const auto b=proc.fragmentBounds(slot,true);setFragmentScope(fragmentSubsliceEndpoint?fragmentSubsliceEndpoint:1,b[0]);localSpeech();}return true;
 }
 if(fragmentSubsliceEndpoint&&chord.mods==shortcuts::shift&&code==juce::KeyPress::backspaceKey){
  if(grid.hasKeyboardFocus(true)&&proc.setFragmentSubsliceValue(currentIndex(),0,fragmentSubsliceEndpoint,true)){if(fragmentLoopBoundary(currentIndex()))seekFragmentScope(proc.fragmentCursor(slot));selectedFromGrid();refreshLabels(true);speak(fragmentLoopBoundary(currentIndex())?formatValue(currentIndex()):juce::String("Global value"));}return true;
 }
 if(fragmentSubsliceEndpoint){
  const auto complete=[this,slot](int action,double at){if(!proc.fragmentSubsliceArrange(slot,action,at)){if(action!=5&&action!=6)announce(grid,"Subslice edit unavailable");return;}if(action==0){announce(grid,"Subslice copied");return;}const bool has=proc.fragmentSubsliceNumber(slot)>0;const auto bounds=proc.fragmentBounds(slot,has);setFragmentScope(has?1:0,bounds[0]);if(fragmentPreviewArmed)proc.previewFragment(slot,2);announce(grid,has?"Subslice "+juce::String(proc.fragmentSubsliceNumber(slot))+" of "+juce::String(proc.fragmentSubsliceCount(slot)):juce::String("Global"));};
  if(chord.mods==shortcuts::ctrl&&code=='C'){complete(0,0.);return true;}
  if(chord.mods==(shortcuts::ctrl|shortcuts::shift)&&(code==Kleft||code==Kright)){complete(code==Kleft?5:6,0.);return true;}
  const bool cut=chord.mods==shortcuts::ctrl&&code=='X',paste=chord.mods==shortcuts::ctrl&&code=='V',remove=chord.mods==(shortcuts::ctrl|shortcuts::alt)&&code==juce::KeyPress::backspaceKey;
  if(cut||paste||remove){juce::PopupMenu menu;menu.addItem(1,paste?"Insert (shift right)":"Leave silence");menu.addItem(2,paste?"Overwrite":"Join edges");
   const auto at=proc.fragmentBounds(slot,true)[paste&&fragmentSubsliceEndpoint==2?1:0];const juce::Component::SafePointer<BiscotEditor> safe(this);
   menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&grid),[safe,slot,at,cut,paste,complete](int result){if(!safe||!result||!safe->fragmentPage()||safe->proc.fragmentSelected.load()!=slot)return;complete(paste?(result==1?3:4):cut?(result==1?1:2):(result==1?7:8),at);});return true;}
 }
 if(chord.mods==shortcuts::ctrl&&code=='C'){
  if(proc.copyFragment(proc.fragmentSelected.load()))announce(digiList.hasKeyboardFocus(true)?static_cast<juce::Component&>(digiList):static_cast<juce::Component&>(grid),"Fragment copied");return true;
 }
 if((chord.mods==shortcuts::ctrl||chord.mods==(shortcuts::ctrl|shortcuts::shift))&&code=='V'){
  const int slot=proc.pasteFragment();if(slot>=0){fragmentSubsliceEndpoint=0;populateGroup();focusSamplerList();}else announce(grid,slot==-2?"Fragment memory limit":"No fragment copied");return true;
 }
 return false;
}
void BiscotEditor::openSamplerPage(int target){
 if(target<0||target>=int(groups.size())||(target!=4&&target!=13))return;
 if(group==target){closeSamplerPage();return;}
 if(!canEnterSampler(target))return;
 if(isSynthGroup(group))synthReturnGroup=group;
 rememberSamplerLocation();clearSamplerPreview();samplerGridOpen=false;group=target;if(fragmentPage()){const auto& m=samplerLocations[1];fragmentAltPage=m.page;fragmentChip=std::min(m.chip,proc.fragmentChipCount()-1);fragmentSubsliceEndpoint=proc.fragmentSubsliceNumber(proc.fragmentSelected.load())>0?m.endpoint:0;seekFragmentScope(proc.fragmentCursor(proc.fragmentSelected.load()));}parameterSearch.reset();populateGroup();focusSampler();
}
void BiscotEditor::openFragmentFromTracker(int slot){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(proc.fragmentCount()==0){if(songPanel&&songPanel->isVisible())songPanel->announceLibraryResult("No SID Fragments");else if(trackerPanel)trackerPanel->announceLibraryResult("No SID Fragments");return;}
 if(slot>=0&&slot/45<proc.fragmentCount()){proc.fragmentSelected.store(slot/45);samplerLocations[1].chip=unsigned((slot%45)/3);}
 if(songPanel&&songPanel->isVisible()){songPanel->close();lastTrackerWasSong=true;}else if(trackerPanel){trackerPanel->suspendForSong();lastTrackerWasSong=false;}
 proc.state.state.setProperty("trackerLastMode",lastTrackerWasSong?1:0,nullptr);
 proc.setTrackerNativeMode(false);fragmentReturnToTracker=true;
 if(group==13)group=isSynthGroup(synthReturnGroup)?synthReturnGroup:0;
 showSynthWidgets(true);openSamplerPage(13);
#else
 (void)slot;
#endif
}
void BiscotEditor::closeSamplerPage(){
 if(!samplerPage())return;
#if defined(BISCOT_PORTABLE_PLAYER)
 closePortableFragments();if(onPortableFragmentClose)onPortableFragmentClose();return;
#endif
 if(fragmentReturnToTracker){fragmentReturnToTracker=false;rememberSamplerLocation();clearSamplerPreview();group=isSynthGroup(synthReturnGroup)?synthReturnGroup:0;openTracker(false);return;}
 rememberSamplerLocation();clearSamplerPreview();samplerGridOpen=false;
 group=isSynthGroup(synthReturnGroup)?synthReturnGroup:0;
 parameterSearch.reset();populateGroup();focus(Control::grid,true);
 announce(grid,(oplGridMode?sectionCaption():group==4?juce::String("Digi Tune"):groupNames[(size_t)group])+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));
}
void BiscotEditor::rememberOperatorRow(int next){
 if(oplGridMode)return;
 if(group<1||group>3||next<1||next>3||next==group)return;
 if(fragmentSynthGridMode){lastSelected[size_t(next)]=selected;return;}
 const juce::String name(currentDef().name),from="Op"+juce::String(group)+" ",to="Op"+juce::String(next)+" ";
 if(!name.startsWith(from))return;
 const auto wanted=to+name.substring(from.length());const auto& rows=groups[size_t(next)];
 for(size_t row=0;row<rows.size();++row)if(juce::String(editorDef(effectiveFragmentId(rows[row])).name)==wanted){lastSelected[size_t(next)]=int(row);return;}
}
void BiscotEditor::changeGroup(int dir){
 if(fragmentPage()){const std::array<int,9> pages{0,1,2,3,5,6,7,8,12};const auto it=std::find(pages.begin(),pages.end(),fragmentAltPage);if(it!=pages.end()){const int n=int(it-pages.begin())+dir;if(n>=0&&n<int(pages.size()))selectFragmentPage(pages[size_t(n)]);}return;}
 int next=adjacentSynthSection(group,dir);
 while(next!=group&&groups[size_t(next)].empty()){const int after=adjacentSynthSection(next,dir);if(after==next)return;next=after;}
 if(next==group)return;
 const bool wasList=digiList.hasKeyboardFocus(true)||digiOpen.hasKeyboardFocus(true);
 rememberOperatorRow(next);
 group=next;synthReturnGroup=group;parameterSearch.reset();populateGroup();if(wasList)focus(Control::grid,true);
 // One concise page announcement: no redundant value/title changes.
 announce(grid,(oplGridMode?sectionCaption():group==4?juce::String("Digi Tune"):groupNames[(size_t)group])+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));
}
void BiscotEditor::setValue(double x,bool announceChange){
 const auto& d=currentDef();
 const float val=juce::jlimit(d.low,d.high,(float)x);
 const auto previous=editorValue(d.index);
 if(samplerPage()&&val==previous){
  // Explicit numeric commits and resets still confirm the current value.
  if(edit.hasKeyboardFocus(true)){const auto text=formatValue(d.index);if(edit.getText()!=text)edit.setText(text,juce::dontSendNotification);}
  if(announceChange&&currentIndex()==fragmentSelectId)announce(grid,proc.fragmentLabel(juce::roundToInt(editorValue(fragmentSelectId))));
  else if(announceChange)announce(grid,currentIndex()==275?proc.digiNoteLabel():formatValue(currentIndex()));return;
 }
 #if defined(BISCOT_NATIVE_SID_PLAYER)
 if(fragmentPage()&&fragmentSubsliceEndpoint){
  if(d.index==1007||d.index==1008){if(proc.fragmentSubsliceMark(proc.fragmentSelected.load(),d.index==1008,x,true))seekFragmentScope(proc.fragmentCursor(proc.fragmentSelected.load()));}
  else if(proc.setFragmentSubsliceValue(d.index,juce::jlimit(double(d.low),double(d.high),x),fragmentSubsliceEndpoint)&&fragmentLoopBoundary(d.index))seekFragmentScope(proc.fragmentCursor(proc.fragmentSelected.load()));
 }else if(fragmentLocalId(d.index))proc.setFragmentValue(d.index,juce::jlimit(double(d.low),double(d.high),x));
 else
#endif
 if(d.index==3||d.index==dualMode1||d.index==dualMode2){
  const int flag=d.index==3?soundTrackerSingleMode:d.index==dualMode1?soundTrackerDualMode:soundTrackerDualMode2;
  const auto write=[&](int id,float v){if(auto* p=proc.state.getParameter(BiscotProcessor::id(id))){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}};
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(d.index==3){if(auto* p=proc.state.getParameter("sidFragmentSynthMode")){p->beginChangeGesture();p->setValueNotifyingHost(juce::roundToInt(val)==fragmentMidiMode?1.f:0.f);p->endChangeGesture();}}
  if(d.index==3&&juce::roundToInt(val)==fragmentMidiMode){write(flag,0.f);write(3,0.f);}
  else
#endif
  if(juce::roundToInt(val)==trackerMidiMode){
   if(d.index==dualMode1&&proc.param(soundTrackerDualMode2)<=.5f)write(dualMode2,std::min(proc.param(dualMode1),1.f));
   write(flag,1.f);
  }else if(d.index!=3&&juce::roundToInt(val)==2){write(dualMode1,2.f);write(soundTrackerDualMode,0.f);write(soundTrackerDualMode2,0.f);}
  else{write(d.index==dualMode2&&proc.param(soundTrackerDualMode)<=.5f?dualMode1:d.index,val);write(flag,0.f);}
 }else if(isDigiLocalParameter(d.index))proc.setDigiEditValue(d.index,val);
 else if(auto* p=proc.state.getParameter(BiscotProcessor::id(d.index))){
  p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(val));p->endChangeGesture();
 }
 const auto actual=editorValue(d.index);
 if((samplerPage()||fragmentControlPage())&&actual==previous){ // actual trim/parameter limit
  if(edit.hasKeyboardFocus(true)){const auto text=formatValue(d.index);if(edit.getText()!=text)edit.setText(text,juce::dontSendNotification);}
  if(value.getValue()!=actual)value.setValue(actual,juce::dontSendNotification);
  if(announceChange&&currentIndex()==fragmentSelectId)announce(grid,proc.fragmentLabel(juce::roundToInt(editorValue(fragmentSelectId))));
  else if(announceChange)announce(grid,currentIndex()==275?proc.digiNoteLabel():formatValue(currentIndex()));return;
 }
 value.setValue(actual,juce::dontSendNotification);
 edit.setText(formatValue(d.index),juce::dontSendNotification);refreshLabels(false);
 if(announceChange&&currentIndex()==fragmentSelectId)announce(grid,proc.fragmentLabel(juce::roundToInt(editorValue(fragmentSelectId))));
 else if(announceChange&&currentIndex()==soundTrackerPattern)announce(grid,soundTrackerPatternLabel());
 else if(announceChange&&soundTrackerPatternId(currentIndex()))announce(grid,soundTrackerPatternLabel(currentIndex()));
 else if(announceChange)announce(grid,currentIndex()==275?proc.digiNoteLabel():formatValue(currentIndex()));
 if((d.index==dualConfig||d.index==dualMode1||d.index==dualMode2||d.index==3)&&updateDualGroups())populateGroup();
 if((d.index==fragmentDivisionId||d.index==fragmentOrderId)&&fragmentPage()){const int slot=proc.fragmentSelected.load();seekFragmentScope(proc.fragmentBounds(slot,false)[0]);if(fragmentPreviewArmed)proc.previewFragment(slot,2);}
 if(d.index==fragmentSelectId){fragmentChip=std::min(fragmentChip,proc.fragmentChipCount()-1);populateGroup();}
 if(d.index==275&&digiPreviewArmed&&editorValue(d.index)!=previous)proc.digiPreview.store(juce::roundToInt(editorValue(d.index)));
}
void BiscotEditor::adjustValue(int direction,double multiplier){
 const auto& d=currentDef();
 const bool fragmentBoundary=fragmentTimeBoundary(d.index);
 const int stepIndex=fragmentBoundary?fragmentBoundaryStepIndex:stepScaleIndex;
 const double step=dualPanControl(d.index)?dualPanSteps[size_t(dualPanStepIndex)]:
  (d.choices[0] || d.step>=1.f)?1.0:juce::jmax((double)d.step,stepScales[(size_t)stepIndex]);
 double next=juce::jlimit((double)d.low,(double)d.high,(double)editorValue(d.index)+step*multiplier*direction);
 // Chord 6 is a shared mode; do not silently disable the other Tracker
 // merely by traversing the choices with the arrows.
 if((d.index==dualMode1||d.index==dualMode2)&&proc.param(d.index==dualMode1?soundTrackerDualMode2:soundTrackerDualMode)>.5f&&next==2.)next=direction>0?3.:1.;
 if(std::abs(next-editorValue(d.index))<0.0000001)return;
 if(samplerPage()||fragmentLocalId(d.index)){const auto before=editorValue(d.index);setValue(next,false);if(editorValue(d.index)!=before)announce(grid,currentIndex()==275?proc.digiNoteLabel():currentIndex()==fragmentSelectId?proc.fragmentLabel(juce::roundToInt(editorValue(fragmentSelectId))):formatValue(currentIndex()));}
 else setValue(next);
}
void BiscotEditor::boundary(bool maximum){
 const auto& d=currentDef();const auto next=maximum?(d.index==fragmentSelectId?float(std::max(0,proc.fragmentCount()-1)):d.high):d.low;
 if(samplerPage()||fragmentLocalId(d.index)){const auto before=editorValue(d.index);if(next==before)return;setValue(next,false);if(editorValue(d.index)!=before)announce(grid,currentIndex()==275?proc.digiNoteLabel():currentIndex()==fragmentSelectId?proc.fragmentLabel(juce::roundToInt(editorValue(fragmentSelectId))):formatValue(currentIndex()));}
 else setValue(next);
}
void BiscotEditor::changeStep(int direction){
 if(dualPanControl(currentIndex())){
  const int n=nextDualPanStep(dualPanStepIndex,direction);
  if(n==dualPanStepIndex)return;
  dualPanStepIndex=n;announce(grid,"Step "+juce::String(int(dualPanSteps[size_t(n)])));return;
 }
 const bool fragmentBoundary=fragmentTimeBoundary(currentIndex());
 auto& index=fragmentBoundary?fragmentBoundaryStepIndex:stepScaleIndex;
 const int n=juce::jlimit(0,(int)stepScales.size()-1,index+direction);
 if(n==index)return;
 index=n;announce(grid,"Step "+juce::String(stepScales[(size_t)index],3)+(fragmentBoundary?" seconds":""));
}
void BiscotEditor::resetValue(){
 if(fragmentLoopBoundary(currentIndex())){const auto b=proc.fragmentBounds(proc.fragmentSelected.load(),fragmentPage()&&fragmentSubsliceEndpoint!=0);setValue(b[currentIndex()==fragmentLoopEndId?1:0]);return;}
 setValue(currentDef().initial);
}
void BiscotEditor::enterEdit(){edit.setText(formatValue(currentIndex()),juce::dontSendNotification);focus(Control::edit);edit.selectAll();}
bool BiscotEditor::commitEdit(bool announceChange){
 const auto& d=currentDef();
 if(d.choices[0]){
  juce::StringArray labels;labels.addTokens(juce::String(d.choices),"|","");
  // StringArray has no indexOfIgnoreCase() in JUCE 8.
  // Preserve case-insensitive entry of named choices in the accessible editor.
  const auto entered=edit.getText().trim();
  int n=-1;
  for(int i=0;i<labels.size();++i){
   if(labels[i].equalsIgnoreCase(entered)){n=i;break;}
  }
  if(n<0)n=entered.getIntValue();else n+=int(std::min(0.f,d.low));
  setValue(n,announceChange);return true;
 }
 auto text=edit.getText().trim();
 if(fragmentFixedNoteControl(d.index)&&text==formatValue(d.index))text=text.upToFirstOccurrenceOf(" (",false,false);
 if(text.endsWithIgnoreCase(" dB"))text=text.dropLastCharacters(3).trim();
 if(dualPanControl(d.index)){if(text.equalsIgnoreCase("Center")){setValue(0,announceChange);return true;}if(text.endsWithIgnoreCase("L")){text="-"+text.dropLastCharacters(1);}else if(text.endsWithIgnoreCase("R"))text=text.dropLastCharacters(1);}
 if(text.isEmpty())return false;
 bool valid=true;
 for(int i=0;i<text.length();++i){const auto c=text[i];if(!juce::CharacterFunctions::isDigit(c) && c!='-' && c!='+' && c!='.' && c!=','){valid=false;break;}}
 if(!valid){announce(edit,"Invalid numeric value");return false;}
 setValue(text.replaceCharacter(',','.').getDoubleValue(),announceChange);return true;
}
void BiscotEditor::cancelEdit(){edit.setText(formatValue(currentIndex()),juce::dontSendNotification);}
void BiscotEditor::focus(Control c,bool deferred){
 if(samplerPage()&&!samplerGridAvailable()){if(digiList.isShowing())digiList.grabKeyboardFocus();return;}
 if(samplerPage()&&!samplerGridOpen){samplerGridOpen=true;updateSamplerControls();resized();}
 auto* destination=c==Control::grid?static_cast<juce::Component*>(&grid):c==Control::value?static_cast<juce::Component*>(&value):static_cast<juce::Component*>(&edit);
 auto action=[safe=juce::Component::SafePointer<BiscotEditor>(this),destination]{
  if(safe==nullptr||!destination->isShowing())return;
  destination->grabKeyboardFocus();
 };
 if(deferred)juce::MessageManager::callAsync(action);else action();
}
juce::Component* BiscotEditor::rememberedPageFocus(){
 if(samplerPage()&&samplerGridOpen&&samplerGridAvailable()){const auto c=samplerLocations[fragmentPage()?1:0].control;if(c==Control::edit)return &edit;if(c==Control::value)return &value;}
 if(samplerPage())return samplerGridOpen&&samplerGridAvailable()?static_cast<juce::Component*>(&grid):static_cast<juce::Component*>(&digiList);
 std::array<juce::Component*,9> controls{&grid,&value,&edit,&digiList,&digiOpen,&digiExport,&editShortcuts,&hostClose,&digiCurrent};
 const int index=int(proc.state.state.getProperty(juce::Identifier("editorFocus"+juce::String(group)),0));
 auto* c=controls[size_t(std::clamp(index,0,8))];
 if(c==&value||c==&edit)return &grid;
 if(c->isShowing()&&c->isEnabled())return c;
 return samplerPage()&&!samplerGridAvailable()?static_cast<juce::Component*>(&digiList):static_cast<juce::Component*>(&grid);
}
void BiscotEditor::restorePageFocus(){
 auto* c=rememberedPageFocus();juce::MessageManager::callAsync([safe=juce::Component::SafePointer<BiscotEditor>(this),c]{if(safe&&c->isShowing())c->grabKeyboardFocus();});
}
void BiscotEditor::focusOfChildComponentChanged(FocusChangeType){
 if(!focusMemoryReady||!sectionLabel.isVisible()||!isShowing())return;
 auto* c=juce::Component::getCurrentlyFocusedComponent();if(!c)return;
 std::array<juce::Component*,9> controls{&grid,&value,&edit,&digiList,&digiOpen,&digiExport,&editShortcuts,&hostClose,&digiCurrent};
 for(size_t i=0;i<controls.size();++i)if(c==controls[i]||controls[i]->isParentOf(c)){proc.state.state.setProperty(juce::Identifier("editorFocus"+juce::String(group)),int(i),nullptr);break;}
}
void BiscotEditor::initialFocus(){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){sidPanel->restoreAfterHostFocus();return;}
#endif
 if(shortcutEditor.isVisible() || aboutOpen || (libraryBrowser && libraryBrowser->isVisible()))return;
 if(trackerPanel&&trackerPanel->isVisible()){trackerPanel->restoreNativeFocus();return;}
 if(songPanel&&songPanel->isVisible()){songPanel->restoreNativeFocus();return;}
 if(initialFocusPending)return;
 initialFocusPending=true;
 // LB-303 pattern: do not hand off focus until the native UIA child exists.
 // A host often focuses the unnamed editor root first (NVDA: "unknown").
 juce::Timer::callAfterDelay(110,[safe=juce::Component::SafePointer<BiscotEditor>(this)]{
  if(safe==nullptr)return;safe->initialFocusPending=false;
  if(!safe->isShowing() || safe->shortcutEditor.isVisible() || (safe->presetBrowser && safe->presetBrowser->active()))return;
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  if(focused!=nullptr && focused!=safe.getComponent())return; // LB-303: never steal Value/Edit or REAPER focus
  if(auto* destination=safe->rememberedPageFocus();destination!=&safe->grid){if(safe->samplerPage()&&!safe->samplerGridOpen)safe->focusSamplerList(true);else destination->grabKeyboardFocus();return;}
  auto* peer=safe->getPeer();
  auto* handler=safe->grid.getAccessibilityHandler();
  if(peer==nullptr || !peer->isFocused() || handler==nullptr ||
     handler->getNativeImplementation()==nullptr){
   if(++safe->focusRetries<8)safe->initialFocus();
   return;
  }
  safe->focusRetries=0;
  safe->grid.hidePopup();
  juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
  safe->grid.grabKeyboardFocus();
  if(safe->grid.hasKeyboardFocus(false))handler->grabFocus();
  else if(++safe->focusRetries<8)safe->initialFocus();
  if(safe->grid.hasKeyboardFocus(false) && safe->keyboardTheme())safe->announce(safe->grid,"Keyboard");
 });
}
void BiscotEditor::focusGained(FocusChangeType){initialFocus();}
bool BiscotEditor::ownsTrackerUndo() const {
 return (trackerPanel&&trackerPanel->isVisible())||(songPanel&&songPanel->isVisible())||(libraryBrowser&&libraryBrowser->isVisible());
}
bool BiscotEditor::keyPressed(const juce::KeyPress& key){
 if(shortcuts::isHostUndoKey(key)){
 if(ownsTrackerUndo()){dispatchEditorKey(key);return true;}
#if JUCE_WINDOWS
  MSG msg{};msg.message=WM_KEYDOWN;msg.wParam='Z';msg.lParam=1|(LPARAM(MapVirtualKeyW('Z',MAPVK_VK_TO_VSC))<<16);msg.time=GetMessageTime();GetCursorPos(&msg.pt);
  if(proc.forwardReaperUndoKey(&msg))return true;
#endif
  return false;
 }
 // Native child controls and all internal shortcuts get first refusal. Only
 // the final editor boundary consumes the otherwise unused keys.
 if(isSynthGroup(group)&&(grid.hasKeyboardFocus(true)||value.hasKeyboardFocus(true))&&shortcuts::fromKey(key)==shortcuts::Chord{juce::KeyPress::spaceKey,0})return dispatchEditorKey(key);
 return finishEditorKey(*this,key,dispatchEditorKey(key));
}
bool BiscotEditor::keyStateChanged(bool isKeyDown){
 // The native peer also asks about key-state events. Do not mark the
 // reserved chord's key-down or key-up as handled at this boundary.
 const auto mods=juce::ModifierKeys::getCurrentModifiersRealtime().getRawFlags()&shortcuts::modifierMask;
 const bool zDown=juce::KeyPress::isKeyCurrentlyDown('Z');
 const bool hostUndoDown=zDown&&shortcuts::isHostUndoChord({'Z',mods});
 const bool release=hostUndoKeyHeld&&!zDown&&!isKeyDown;
 hostUndoKeyHeld=hostUndoDown||(hostUndoKeyHeld&&zDown);
 if((hostUndoDown||release)&&!ownsTrackerUndo())return false;
 return hasKeyboardFocus(true);
}
bool BiscotEditor::handleGlobalVolumeKey(const juce::KeyPress& key){
 const auto chord=shortcuts::fromKey(key);using K=juce::KeyPress;
 const bool up=chord==shortcuts::Chord{K::upKey,shortcuts::ctrl},down=chord==shortcuts::Chord{K::downKey,shortcuts::ctrl};
 if(!up&&!down)return false;
 const int current=proc.globalVolume(),next=monitorVolumeClamp(current+(up?1:-1)*monitorVolumeStep);if(next!=current){proc.setGlobalVolume(next);auto* focus=juce::Component::getCurrentlyFocusedComponent();announce(focus&&isParentOf(focus)?*focus:static_cast<juce::Component&>(grid),"Global Volume "+juce::String(next));}return true;
}
bool BiscotEditor::dispatchEditorKey(const juce::KeyPress& key){
 if(fragmentChipSelector&&fragmentChipSelector->isCurrentlyModal())return fragmentChipSelector->dispatchKey(key);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){
  if(sidPanel->handleKey(key,juce::Component::getCurrentlyFocusedComponent()))return true;
  return true; // SID Player owns its keyboard, including Escape during dialogs.
 }
#endif
 if(shortcutEditor.isVisible())return true;
 if(aboutOpen)return handleAboutKey(key);
 if(libraryBrowser && libraryBrowser->isVisible())return libraryBrowser->keyPressed(key);
 if(trackerPanel && trackerPanel->isVisible())return trackerPanel->keyPressed(key);
 if(songPanel && songPanel->isVisible())return songPanel->keyPressed(key);
 if(presetBrowser && presetBrowser->active())return presetBrowser->shortcut(key);
 if(!resetConfirming&&handleGlobalVolumeKey(key))return true;
 if(digiOpen.hasKeyboardFocus(true)){
  const auto code=key.getKeyCode();const auto mods=key.getModifiers();
  if(code==juce::KeyPress::tabKey&&!mods.isCtrlDown()&&!mods.isAltDown()){samplerListTab(&digiOpen,mods.isShiftDown());return true;}
  if(!mods.isCtrlDown()&&!mods.isAltDown()&&!mods.isShiftDown()&&(code==juce::KeyPress::returnKey||code==juce::KeyPress::spaceKey)){digiOpen.triggerClick();return true;}
 }
 if(digiCurrent.hasKeyboardFocus(true)){
  const auto code=key.getKeyCode();const auto mods=key.getModifiers();
  if(code==juce::KeyPress::tabKey&&!mods.isCtrlDown()&&!mods.isAltDown()){samplerListTab(&digiCurrent,mods.isShiftDown());return true;}
  if(mods.getRawFlags()==0&&(code==juce::KeyPress::returnKey||code==juce::KeyPress::spaceKey)){digiCurrent.triggerClick();return true;}
 }
 if(digiExport.hasKeyboardFocus(true)){
  const auto code=key.getKeyCode();const auto mods=key.getModifiers();
  if(code==juce::KeyPress::tabKey&&!mods.isCtrlDown()&&!mods.isAltDown()){samplerListTab(&digiExport,mods.isShiftDown());return true;}
  if(mods.getRawFlags()==0&&(code==juce::KeyPress::returnKey||code==juce::KeyPress::spaceKey)){showDigiExportMenu();return true;}
 }
 if(digiList.hasKeyboardFocus(true)&&handleDigiListKey(key))return true;
 const Control c=edit.hasKeyboardFocus(true)?Control::edit:value.hasKeyboardFocus(true)?Control::value:Control::grid;
 return handleKey(key,c);
}
void BiscotEditor::openAbout(){
 if(shortcutEditor.isVisible() || aboutOpen || resetConfirming || (presetBrowser && presetBrowser->active()) ||
    (libraryBrowser && libraryBrowser->isVisible()))return;
 aboutReturnFocus=juce::Component::getCurrentlyFocusedComponent();
 aboutOpen=true;
 for(auto* c:{static_cast<juce::Component*>(&aboutInfo),static_cast<juce::Component*>(&aboutProject),
              static_cast<juce::Component*>(&aboutContact),static_cast<juce::Component*>(&aboutClose)}){
  c->setVisible(true);c->toFront(false);
 }
 aboutInfo.setCaretPosition(0);
 juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
 aboutInfo.grabKeyboardFocus();
 if(auto* handler=aboutInfo.getAccessibilityHandler())handler->grabFocus();
 repaint();
}
void BiscotEditor::closeAbout(){
 if(!aboutOpen)return;
 aboutOpen=false;
 for(auto* c:{static_cast<juce::Component*>(&aboutInfo),static_cast<juce::Component*>(&aboutProject),
              static_cast<juce::Component*>(&aboutContact),static_cast<juce::Component*>(&aboutClose)})
  c->setVisible(false);
 if(trackerPanel&&trackerPanel->isVisible())trackerPanel->restoreNativeFocus();
 else if(songPanel&&songPanel->isVisible())songPanel->restoreNativeFocus();
 else if(auto* target=aboutReturnFocus.getComponent())target->grabKeyboardFocus();
 else focus(Control::grid,true);
 repaint();
}
// Match LJuno-116's accessible About text navigation.  Use JUCE's own
// caret/selection APIs so screen readers receive native selection events,
// without duplicate synthesized speech announcements.
bool BiscotEditor::navigateAboutText(const juce::KeyPress& key){
 const auto code=key.getKeyCode();
 const auto mods=key.getModifiers();
 const bool selecting=mods.isShiftDown();
 const bool byWordOrDocument=mods.isCtrlDown() || mods.isCommandDown();
 if(code==juce::KeyPress::leftKey){aboutInfo.moveCaretLeft(byWordOrDocument,selecting);return true;}
 if(code==juce::KeyPress::rightKey){aboutInfo.moveCaretRight(byWordOrDocument,selecting);return true;}
 if(code==juce::KeyPress::upKey){
  if(byWordOrDocument && selecting)aboutInfo.moveCaretToTop(true);
  else aboutInfo.moveCaretUp(selecting);
  return true;
 }
 if(code==juce::KeyPress::downKey){
  if(byWordOrDocument && selecting)aboutInfo.moveCaretToEnd(true);
  else aboutInfo.moveCaretDown(selecting);
  return true;
 }
 if(code==juce::KeyPress::homeKey){
  if(byWordOrDocument)aboutInfo.moveCaretToTop(selecting);
  else aboutInfo.moveCaretToStartOfLine(selecting);
  return true;
 }
 if(code==juce::KeyPress::endKey){
  if(byWordOrDocument)aboutInfo.moveCaretToEnd(selecting);
  else aboutInfo.moveCaretToEndOfLine(selecting);
  return true;
 }
 if(code==juce::KeyPress::pageUpKey){aboutInfo.pageUp(selecting);return true;}
 if(code==juce::KeyPress::pageDownKey){aboutInfo.pageDown(selecting);return true;}
 const auto lowerCode=juce::CharacterFunctions::toLowerCase(
   static_cast<juce::juce_wchar>(code));
 if(byWordOrDocument && lowerCode=='a'){aboutInfo.selectAll();return true;}
 if(byWordOrDocument && lowerCode=='c'){aboutInfo.copyToClipboard();return true;}
 return false;
}
bool BiscotEditor::handleAboutKey(const juce::KeyPress& key){
 if(shortcuts::isHostUndoKey(key))return false;
 if(!aboutOpen)return false;
 const auto code=key.getKeyCode();const auto mods=key.getModifiers();
 const auto ch=juce::CharacterFunctions::toLowerCase(key.getTextCharacter());
 if(code==juce::KeyPress::escapeKey || (mods.isAltDown() && ch=='c')){closeAbout();return true;}
 if(code==juce::KeyPress::tabKey){
  juce::Component* controls[]{&aboutInfo,&aboutProject,&aboutContact,&aboutClose};
  int current=0;
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  for(int i=0;i<4;++i)if(controls[i]==focused){current=i;break;}
  auto* target=controls[(current+(mods.isShiftDown()?3:1))%4];
  juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
  target->grabKeyboardFocus();
  if(auto* handler=target->getAccessibilityHandler())handler->grabFocus();
  return true;
 }
 if(aboutInfo.hasKeyboardFocus(false) && navigateAboutText(key))return true;
 if(code==juce::KeyPress::returnKey){
  if(aboutProject.hasKeyboardFocus(false)){aboutProject.onClick();return true;}
  if(aboutContact.hasKeyboardFocus(false)){aboutContact.onClick();return true;}
  if(aboutClose.hasKeyboardFocus(false)){closeAbout();return true;}
  if(aboutInfo.hasKeyboardFocus(false)){closeAbout();return true;}
  return true;
 }
 // About is modal.  Unrelated keys never reach the synthesizer.
 return true;
}
void BiscotEditor::openFactoryResetConfirmation(){
 if(resetConfirming)return;
 resetConfirming=true;resetChoiceYes=false;
 resetPrompt.setVisible(true);resetYes.setVisible(true);resetNo.setVisible(true);
 resetNo.toFront(false);resetYes.toFront(false);resetPrompt.toFront(false);
 resetNo.grabKeyboardFocus();
 announce(resetNo,"Initialize the entire synth, Pattern and Song banks? No selected. Y confirms, N or Escape cancels. Arrows choose; Enter confirms");
}
void BiscotEditor::finishFactoryReset(bool approved){
 if(!resetConfirming)return;
 resetConfirming=false;
 resetYes.setVisible(false);resetNo.setVisible(false);resetPrompt.setVisible(false);
 if(approved){
  proc.resetToFactoryState();
  lastTrackerWasSong=false;group=0;synthReturnGroup=0;selected=0;lastSelected.fill(0);
#if defined(BISCOT_NATIVE_SID_PLAYER)
  samplerGridOpen=false;
#endif
  if(trackerPanel)trackerPanel->restoreAfterPreset();
  if(songPanel)songPanel->restoreAfterPreset();
  populateGroup();refreshLabels(true);
 }
 focus(Control::grid,true);
 announce(grid,approved?(keyboardTheme()?"Biscot1 initialized to factory state, Keyboard":"Biscot1 initialized to factory state"):"Initialize cancelled");
}
bool BiscotEditor::handleFactoryResetKey(const juce::KeyPress& k){
 if(shortcuts::isHostUndoKey(k))return false;
 if(!resetConfirming)return false;
 const int code=k.getKeyCode();
 const auto ch=juce::CharacterFunctions::toLowerCase(k.getTextCharacter());
 if(code==juce::KeyPress::escapeKey || ch=='n'){finishFactoryReset(false);return true;}
 if(ch=='y'){finishFactoryReset(true);return true;}
 if(code==juce::KeyPress::upKey||code==juce::KeyPress::rightKey ||
    code==juce::KeyPress::downKey||code==juce::KeyPress::leftKey){
  resetChoiceYes=(code==juce::KeyPress::upKey||code==juce::KeyPress::rightKey);
  (resetChoiceYes?resetYes:resetNo).grabKeyboardFocus();
  announce(resetChoiceYes?static_cast<juce::Component&>(resetYes):static_cast<juce::Component&>(resetNo),
           resetChoiceYes?"Yes selected":"No selected");
  return true;
 }
 if(code==juce::KeyPress::returnKey){finishFactoryReset(resetChoiceYes);return true;}
 return true;
}
namespace {
juce::File keyboardThemeFile(){return shortcuts::Settings::file().getSiblingFile("keyboard-themes.xml");}
}
void BiscotEditor::loadKeyboardThemes(){
 keyboardThemes.fill(false);
 auto xml=juce::XmlDocument::parse(keyboardThemeFile());
 if(xml==nullptr || !xml->hasTagName("KEYBOARD_THEMES"))return;
 for(auto* child=xml->getFirstChildElement();child!=nullptr;child=child->getNextElement())
  if(child->hasTagName("SECTION"))for(size_t i=0;i<groupNames.size();++i)
   if(child->getStringAttribute("name")==groupNames[i])keyboardThemes[i]=child->getBoolAttribute("keyboard");
}
void BiscotEditor::toggleKeyboardTheme(){
 if(themeKeyDown)return;
 themeKeyDown=true;const bool next=!keyboardTheme();
 const auto file=keyboardThemeFile();
 // Merge the changed section into the latest preferences from other instances.
 loadKeyboardThemes();keyboardThemes[(size_t)group]=next;
 juce::XmlElement xml("KEYBOARD_THEMES");
 for(size_t i=0;i<groupNames.size();++i){auto* child=xml.createNewChildElement("SECTION");child->setAttribute("name",groupNames[i]);child->setAttribute("keyboard",keyboardThemes[i]);}
 const bool saved=file.getParentDirectory().createDirectory().wasOk() && file.replaceWithText(xml.toString());
 parameterSearch.reset();updateShortcutHints();
 sectionLabel.setText(sectionCaption(),juce::dontSendNotification);
 auto* focused=juce::Component::getCurrentlyFocusedComponent();
 announce(focused&&isParentOf(focused)?*focused:static_cast<juce::Component&>(grid),juce::String(keyboardTheme()?"Keyboard":"Standard")+(saved?"":". Could not save theme"));
 repaint();
}
void BiscotEditor::moveKeyboardBlock(int dir){
 const int target=parameterKeyboard::blockTarget(selected,dir,(int)groups[(size_t)group].size());
 if(target>=0)select(target);
}
void BiscotEditor::updateShortcutHints(){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel)sidPanel->updateShortcutHints();
#endif
 const auto hint=[this](const char* id){return shortcutSettings.hint(id);};
 grid.setDescription({});edit.setDescription({});
 auto desc=[&](const char* label,const char* id){const auto k=hint(id);return k.isEmpty()?juce::String{}:juce::String(label)+": "+k+" | ";};

#if defined(BISCOT_PORTABLE_PLAYER)
 instructions.setText(desc("SID Fragments","fragmentPage")+desc("Tracker","sidCtlOpenTracker")+desc("Save C64 project","save")+"Escape: Return",juce::dontSendNotification);return;
#endif
 instructions.setText("Grid / Value / Edit / Edit Shortcuts | "+desc("SID Player","sidPlayer")+desc("Digi Tune","digiPage")+desc("SID Fragments","fragmentPage")+desc("Section next","nextSection")+desc("Section previous","previousSection")+desc("Tracker","tracker")+desc("Presets","browser")+desc("Save","save")+desc("About","about")+desc("Theme","theme")+desc("Digi Learn","digiLearn"),juce::dontSendNotification);
}
bool BiscotEditor::HostCloseButton::keyPressed(const juce::KeyPress& k){
 const auto chord=shortcuts::fromKey(k);
 if(chord.code==juce::KeyPress::tabKey&&(chord.mods==0||chord.mods==shortcuts::shift)){
  if(owner.samplerPage())owner.samplerListTab(this,chord.mods==shortcuts::shift);
  else if(chord.mods==shortcuts::shift)owner.editShortcuts.grabKeyboardFocus();else owner.focus(Control::grid);return true;
 }
 if(chord.mods==shortcuts::alt&&(chord.code=='C'||chord.code==juce::KeyPress::F4Key)){owner.requestHostClose();return true;}
 if(chord.mods==0&&(chord.code==juce::KeyPress::returnKey||chord.code==juce::KeyPress::spaceKey)){owner.requestHostClose();return true;}
 if(chord.mods==0&&chord.code==juce::KeyPress::escapeKey)return owner.handleKey(k,Control::grid);
 return juce::TextButton::keyPressed(k);
}
bool BiscotEditor::ShortcutsButton::keyPressed(const juce::KeyPress& k){
 const auto chord=shortcuts::fromKey(k);
 if(chord.mods==shortcuts::alt&&(chord.code=='C'||chord.code==juce::KeyPress::F4Key)){owner.requestHostClose();return true;}
 if(chord.code==juce::KeyPress::tabKey&&(chord.mods==0||chord.mods==shortcuts::shift)){
  if(owner.samplerPage())owner.samplerListTab(this,chord.mods==shortcuts::shift);
  else{owner.focus(Control::grid);const auto hint=owner.shortcutSettings.hint("grid");if(hint.isNotEmpty())owner.announce(owner.grid,hint);}return true;
 }
 if(chord.mods==0&&(chord.code==juce::KeyPress::returnKey||chord.code==juce::KeyPress::spaceKey)){owner.openShortcutEditor();return true;}
 if((chord.mods==0&&chord.code==juce::KeyPress::escapeKey)||owner.shortcutSettings.assigned(chord)>=0||owner.shortcutSettings.original(chord)>=0)return owner.handleKey(k,Control::grid);
 return juce::TextButton::keyPressed(k);
}
void BiscotEditor::shortcutFile(bool save){
 juce::Component::SafePointer<BiscotEditor> safe(this);
 shortcutFileDialog(*this,shortcutSettings,save,[safe](const shortcuts::Settings& next){if(!safe||!next.save())return false;safe->shortcutSettings=next;safe->updateShortcutHints();return true;});
}
void BiscotEditor::openShortcutEditor(){
 if(shortcutEditor.isVisible() || aboutOpen || resetConfirming || (presetBrowser && presetBrowser->active()))return;
 shortcutSettings=shortcuts::Settings::load();updateShortcutHints();
 shortcutReturnWorkspace=0;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){shortcutReturnWorkspace=1;sidPanel->rememberHostLocation();sidPanel->setVisible(false);}
#endif
 if(trackerPanel&&trackerPanel->isVisible()){shortcutReturnWorkspace=2;trackerPanel->setVisible(false);}
 if(songPanel&&songPanel->isVisible()){shortcutReturnWorkspace=3;songPanel->setVisible(false);}
 showSynthWidgets(false);shortcutEditor.open(shortcutSettings);shortcutEditor.toFront(true);
}
void BiscotEditor::closeShortcutEditor(){
 shortcutEditor.setVisible(false);updateShortcutHints();
 const auto workspace=shortcutReturnWorkspace;shortcutReturnWorkspace=0;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(workspace==1&&sidPanel){sidPanel->setVisible(true);sidPanel->restoreMenuFocus();return;}
#endif
 if(workspace==2&&trackerPanel){trackerPanel->setVisible(true);trackerPanel->restoreNativeFocus();return;}
 if(workspace==3&&songPanel){songPanel->setVisible(true);songPanel->restoreNativeFocus();return;}
 showSynthWidgets(true);editShortcuts.grabKeyboardFocus();
}
bool BiscotEditor::handleFragmentChipKey(const juce::KeyPress& k,Control c){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(fragmentChipSelector&&fragmentChipSelector->isCurrentlyModal())return fragmentChipSelector->dispatchKey(k);
 #if !defined(BISCOT_PORTABLE_PLAYER)
 const auto chipChord=shortcuts::fromKey(k);
 if(oplGridMode&&isSynthGroup(group)&&group==1&&(shortcutSettings.matches("sidCtlChipSelector",chipChord)||shortcutSettings.matches("sidCtlVoicePrevious",chipChord))){
  if(c==Control::edit&&!commitEdit())return true;oplGridVoice=(oplGridVoice+9+(shortcutSettings.matches("sidCtlVoicePrevious",chipChord)?-1:1))%9;
  rebuildOplGroups();populateGroup();focus(Control::grid,true);announce(grid,sectionCaption()+". "+labelFor(selected));return true;
 }
 #endif
 if(isSynthGroup(group)&&shortcutSettings.matches("sidCtlChipSelector",shortcuts::fromKey(k))&&shortcutSettings.assigned(shortcuts::fromKey(k))<0){
 #if !defined(BISCOT_PORTABLE_PLAYER)
  if(c==Control::edit&&!commitEdit())return true;
  if(oplGridMode){oplGridMode=false;synthChip=0;dualGridMode=-1;group=0;populateGroup();focus(Control::grid,true);announce(grid,"SID 1. "+labelFor(selected));return true;}
  if(!fragmentSynthGridMode&&(!proc.dualSidEnabled()||synthChip==1)){oplGridMode=true;oplGridVoice=0;group=0;rebuildOplGroups();populateGroup();focus(Control::grid,true);announce(grid,sectionCaption()+". "+labelFor(selected));return true;}
 #endif
  if(fragmentSynthGridMode){
   if(c==Control::edit&&!commitEdit())return true;
   const auto n=proc.fragmentChipCount();if(n<=1)return true;fragmentChip=(fragmentChip+1)%n;parameterSearch.reset();populateGroup();focus(Control::grid,true);announce(grid,"SID "+juce::String(fragmentChip+1)+". "+labelFor(selected));return true;
  }
  if(!proc.dualSidEnabled())return true;
  if(c==Control::edit&&!commitEdit())return true;
  synthChip=1-synthChip;proc.state.state.setProperty("editorSynthChip",synthChip,nullptr);parameterSearch.reset();populateGroup();focus(Control::grid,true);announce(grid,"SID "+juce::String(synthChip+1)+". "+labelFor(selected));return true;
 }
 if(!fragmentPage())return false;
 const auto chord=shortcuts::fromKey(k);if(shortcutSettings.matches("sidCtlChipSelector",chord)){
  if(!samplerGridAvailable())return true;
  if(c==Control::edit&&!commitEdit())return true;
  const int fragment=proc.fragmentSelected.load();
  fragmentChipSelector=SidChipSelector::open(*this,int(proc.fragmentChipCount()),int(fragmentChip),[safe=juce::Component::SafePointer<BiscotEditor>(this),fragment](int next){
   if(!safe)return;safe->fragmentChipSelector=nullptr;
   if(!safe->fragmentPage()||fragment!=safe->proc.fragmentSelected.load()||!safe->samplerGridAvailable())return;
   if(next>=0&&unsigned(next)<safe->proc.fragmentChipCount()){
    safe->fragmentChip=unsigned(next);safe->parameterSearch.reset();safe->sectionLabel.setText(safe->sectionCaption(),juce::dontSendNotification);safe->selectedFromGrid();safe->refreshLabels(true);safe->focus(Control::grid,true);safe->announce(safe->grid,"SID "+juce::String(next+1)+" of "+juce::String(safe->proc.fragmentChipCount())+". "+safe->labelFor(safe->selected));
   }else safe->focus(Control::grid,true);
  });return true;
 }
#endif
 return false;
}
bool BiscotEditor::copyPasteOperator(bool paste){
 if(oplGridMode||group<1||group>3||fragmentSynthGridMode)return false;
 // Only parameters present in all three oscillator pages, matched by the
 // semantic name (not row number) and identical value domain.
 const auto prefix=[](int op){return juce::String("Op")+juce::String(op)+" ";};
 auto matching=[&](int op,const juce::String& suffix)->const ParameterDef*{
  const auto name=prefix(op)+suffix;
  for(int id:groups[size_t(op)])if(juce::String(catalog[size_t(id-2)].name)==name)return &catalog[size_t(id-2)];
  return nullptr;
 };
 if(!paste){operatorClipboard.clear();for(int id:groups[size_t(group)]){
  const auto& d=catalog[size_t(id-2)];const juce::String name(d.name);if(!name.startsWith(prefix(group)))continue;
  const auto suffix=name.substring(prefix(group).length());bool common=true;
  for(int op=1;op<=3;++op){const auto* other=matching(op,suffix);if(!other||other->low!=d.low||other->high!=d.high||other->step!=d.step||juce::String(other->choices)!=d.choices){common=false;break;}}
  if(common)if(auto* p=proc.state.getParameter(BiscotProcessor::id(effectiveFragmentId(id))))operatorClipboard.emplace_back(suffix,p->getValue());
 }announce(grid,"Operator "+juce::String(group)+" copied. "+juce::String(int(operatorClipboard.size()))+" parameters");return true;}
 if(operatorClipboard.empty()){announce(grid,"No operator copied");return true;}
 int changed=0;for(const auto& item:operatorClipboard)if(const auto* d=matching(group,item.first))if(auto* p=proc.state.getParameter(BiscotProcessor::id(effectiveFragmentId(d->index)))){p->beginChangeGesture();p->setValueNotifyingHost(item.second);p->endChangeGesture();++changed;}
 refreshLabels(true);announce(grid,"Operator "+juce::String(group)+" pasted. "+juce::String(changed)+" parameters");return true;
}
bool BiscotEditor::requestHostClose(){
#if defined(BISCOT_PORTABLE_PLAYER)
 closeSamplerPage();return true;
#endif

#if JUCE_WINDOWS
 // VST3 does not provide a portable editor-close request. Only close a
 // verified floating FX window; never post WM_CLOSE to the REAPER main window.
 if(auto* peer=getPeer())if(auto hwnd=static_cast<HWND>(peer->getNativeHandle())){
  const auto root=GetAncestor(hwnd,GA_ROOT);wchar_t titleText[1024]{},classText[256]{};
  if(root&&IsWindow(root)){GetWindowTextW(root,titleText,1024);GetClassNameW(root,classText,256);
   const juce::String caption(titleText),windowClass(classText);
   if(!windowClass.equalsIgnoreCase("REAPERwnd")&&(caption.startsWithIgnoreCase("FX:")||caption.startsWithIgnoreCase("VST3:")||caption.startsWithIgnoreCase("VST3i:")||caption.startsWithIgnoreCase("Biscot1 Synth"))){
#if defined(BISCOT_NATIVE_SID_PLAYER)
    if(sidPanel&&sidPanel->isVisible())sidPanel->rememberHostLocation();
#endif
    PostMessageW(root,WM_CLOSE,0,0);return true;}
  }
 }
#endif
 if(auto* c=juce::Component::getCurrentlyFocusedComponent())announce(*c,"Host window cannot be closed safely. Use the host close command");
 return false;
}
bool BiscotEditor::handleKey(const juce::KeyPress& k,Control c){
 if(fragmentChipSelector&&fragmentChipSelector->isCurrentlyModal())return fragmentChipSelector->dispatchKey(k);
 if(trackerPanel&&trackerPanel->isVisible())return trackerPanel->keyPressed(k);
 if(songPanel&&songPanel->isVisible())return songPanel->keyPressed(k);
 if(shortcuts::isHostUndoKey(k))return false;
 if(shortcutEditor.isVisible())return true;
 if(aboutOpen)return handleAboutKey(k);
 if(resetConfirming)return handleFactoryResetKey(k);
 if(presetBrowser && presetBrowser->active())return presetBrowser->shortcut(k);
 if(handleGlobalVolumeKey(k))return true;
 if((!samplerPage()||samplerGridOpen)&&handleFragmentChipKey(k,c))return true;
 const auto m=k.getModifiers();const int code=k.getKeyCode();
 const auto chord=shortcuts::fromKey(k);
 if(chord.mods==shortcuts::alt&&(code=='C'||code==juce::KeyPress::F4Key)){requestHostClose();return true;}
 const int assigned=shortcutSettings.assigned(chord);
 if(c!=Control::edit&&isSynthGroup(group)&&chord.mods==0&&code==juce::KeyPress::spaceKey)return proc.toggleReaperTransport();
 if(c==Control::value&&chord.mods==0&&code==juce::KeyPress::escapeKey){focus(Control::grid);return true;}
 if(c==Control::grid&&isSynthGroup(group)&&chord.mods==0&&code==juce::KeyPress::escapeKey)return requestHostClose();
 if(handleFragmentEditorKey(k,c))return true;
 if(group==4&&chord.mods==shortcuts::ctrl&&code=='G'){if(c==Control::edit&&!commitEdit(false))return true;focusSamplerList();return true;}
 if(c!=Control::edit&&assigned<0&&chord.mods==shortcuts::ctrl&&(code=='C'||code=='V')&&copyPasteOperator(code=='V'))return true;
 const auto matches=[&](const char* id){return assigned>=0 && assigned==shortcuts::indexOf(id);};
#if defined(BISCOT_PORTABLE_PLAYER)
 if(fragmentPage()){
  if(matches("save")||chord==shortcuts::Chord{'S',shortcuts::ctrl|shortcuts::shift}){if(c==Control::edit&&!commitEdit())return true;rememberSamplerLocation();if(chord.mods==(shortcuts::ctrl|shortcuts::shift)){if(onPortableFragmentSaveAs)onPortableFragmentSaveAs();}else if(onPortableFragmentSave)onPortableFragmentSave();return true;}
  if(matches("fragmentPage")||shortcutSettings.matches("sidPlayer",chord)){if(c==Control::edit&&!commitEdit())return true;closeSamplerPage();return true;}
  if(shortcutSettings.matches("sidCtlOpenTracker",chord)){if(c==Control::edit&&!commitEdit())return true;if(onPortableFragmentTracker)onPortableFragmentTracker();return true;}
  if(matches("digiPage")||matches("digiLearn")||matches("synthPatterns")||matches("tracker")||matches("browser")||matches("browserAlias")||matches("initialize")||matches("automation")||matches("about"))return true;
 }
#endif
 if(biscotParameterSearchCharacter(k)==0 || c==Control::edit || assigned>=0)parameterSearch.reset();
 if(group==4&&c!=Control::edit&&chord.mods==0&&code==juce::KeyPress::spaceKey){
  const int slot=proc.digiSelected.load();if(proc.digiSampleExists(slot))toggleSamplerPreview(slot);return true;
 }
 if(fragmentPage()&&c!=Control::edit&&code==juce::KeyPress::spaceKey&&(chord.mods==0||chord.mods==shortcuts::ctrl||chord.mods==(shortcuts::ctrl|shortcuts::alt))){
  toggleSamplerPreview(proc.fragmentSelected.load(),chord.mods==0?0:chord.mods==shortcuts::ctrl?1:2);return true;
 }
 if(matches("digiLearn")){if(c==Control::edit&&!commitEdit())return true;
  if(fragmentPage()){focusSamplerList();return true;}
  if(group!=4){openSamplerPage(4);}if(group!=4||!samplerGridAvailable())return true;const bool armed=!proc.digiLearn.load();proc.digiLearn.store(armed);announce(samplerGridOpen?static_cast<juce::Component&>(grid):static_cast<juce::Component&>(digiList),armed?juce::String("Digi learn: play a note on MIDI channel ")+juce::String(int(proc.param(273))):juce::String("Digi learn cancelled"));return true;}
 const auto directSection=[&]()->int {
  if(matches("synthPageGlobal"))return 0;
  if(matches("synthPageOp1"))return 1;
  if(matches("synthPageOp2"))return 2;
  if(matches("synthPageOp3"))return 3;
  if(matches("synthPageFilter"))return 5;
  if(matches("synthPageLfo1"))return 6;
  if(matches("synthPageLfo2"))return 7;
  if(matches("synthPageLfo3"))return 8;
  if(matches("synthPageArp"))return 9;
  if(matches("synthPageRing"))return 10;
  if(matches("synthPageOscEnv"))return 11;
  if(matches("synthPageLfoCross"))return 12;
  return -1;
 }();
 if(directSection>=0){
  if(samplerPage()&&!samplerGridOpen)return true;
  if(fragmentPage()){if(c==Control::edit&&!commitEdit())return true;selectFragmentPage(directSection);return true;}
  if(groups[size_t(directSection)].empty())return true;
  if(c==Control::edit&&!commitEdit())return true;
  if(group!=directSection){
   samplerGridOpen=false;
   rememberOperatorRow(directSection);
   group=directSection;synthReturnGroup=group;parameterSearch.reset();populateGroup();focus(Control::grid,true);announce(grid,(oplGridMode?sectionCaption():synthChipPrefix()+groupNames[size_t(group)])+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));}
  else{if(!grid.hasKeyboardFocus(true))focus(Control::grid,true);if(proc.dualSidEnabled()||oplGridMode)announce(grid,synthChipPrefix()+labelFor(selected));}
  return true;
 }
 if(matches("digiPage")||matches("fragmentPage")){if(c==Control::edit&&!commitEdit())return true;openSamplerPage(matches("digiPage")?4:13);return true;}
 if(samplerPage()&&chord.mods==0&&code==juce::KeyPress::escapeKey&&c!=Control::edit){closeSamplerPage();return true;}
 if(matches("automation")&&samplerPage()&&!samplerGridAvailable())return true;
 if(matches("automation"))return handleAutomationShortcut(k,c==Control::grid?static_cast<juce::Component&>(grid):c==Control::value?static_cast<juce::Component&>(value):static_cast<juce::Component&>(edit));
 if(matches("theme")){if(c==Control::edit){if(!commitEdit())return true;focus(Control::grid,true);}toggleKeyboardTheme();return true;}
 if(matches("about")){openAbout();return true;}
 if(matches("nextSection") || matches("previousSection") || matches("nextSectionAlias") || matches("previousSectionAlias")){
  if(samplerPage()&&!samplerGridOpen)return true;
  if(c==Control::edit && !commitEdit())return true;
  const int oldGroup=group;
  changeGroup(matches("nextSection") || matches("nextSectionAlias")?1:-1);
  if(c==Control::edit && group!=oldGroup)focus(Control::grid,true);
  return true;
 }
 if(matches("browser") || matches("browserAlias")){openPresetBrowser(false);return true;}
 if(matches("save")){if(c==Control::edit&&!commitEdit())return true;openPresetBrowser(true);return true;}
 if(matches("initialize")){openFactoryResetConfirmation();return true;}
 if(samplerPage()&&!samplerGridAvailable()&&(matches("grid")||matches("numeric")||matches("automation"))){digiList.grabKeyboardFocus();return true;}
 if(matches("grid")){if(!grid.hasKeyboardFocus(true))focus(Control::grid,c==Control::edit);return true;}
 if(matches("numeric")){if(!samplerPage()||samplerGridOpen)enterEdit();return true;}
 if(matches("tracker")){openTracker();return true;}
 if(matches("synthPatterns")){openSynthPatterns();return true;}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(matches("sidPlayer")){if(c==Control::edit&&!commitEdit())return true;openSidPlayer();return true;}
#endif
 if(samplerPage()&&(!samplerGridAvailable()||!samplerGridOpen))return false;
 if(matches("up") || matches("down")){
  const int dir=matches("up")?1:-1;
  if(keyboardTheme() && c!=Control::edit && !fragmentTimeBoundary(currentIndex()))moveKeyboardBlock(-dir);else adjustValue(dir,1);
  return true;
 }
 if(matches("fastUp") || matches("fastDown")){adjustValue(matches("fastUp")?1:-1,10);return true;}
 if(matches("stepDown") || matches("stepUp")){changeStep(matches("stepUp")?1:-1);return true;}
 if(matches("maximum") || matches("minimum")){boundary(matches("maximum"));return true;}
 if(matches("largeUp") || matches("largeDown")){adjustValue(matches("largeUp")?1:-1,40);return true;}
 if(c!=Control::edit){
  if(matches("first")){select(0);return true;}
  if(matches("last")){select((int)groups[(size_t)group].size()-1);return true;}
  if(matches("reset")){resetValue();return true;}
 }
 // A retired default must not fall through to the old action or the host.
 // Backspace and native text editing retain their text-editor meaning.
 if(c==Control::edit && ((chord.mods==0 && code==juce::KeyPress::backspaceKey) || ((matches("first") || matches("last") || assigned<0) && chord.mods==shortcuts::ctrl && (code==juce::KeyPress::homeKey || code==juce::KeyPress::endKey))))return false;
 if(shortcutSettings.original(chord)>=0)return true;
 if(c==Control::edit){
  if(chord.mods!=0 && chord.mods!=shortcuts::shift)return false;
  if(code==juce::KeyPress::escapeKey||code==juce::KeyPress::returnKey||code==juce::KeyPress::tabKey){
   if(!commitEdit(code!=juce::KeyPress::tabKey))return true;
   focus(code==juce::KeyPress::tabKey?Control::value:Control::grid,true);return true;
  }
  return false;
 }
 if(code==juce::KeyPress::tabKey && (chord.mods==0 || chord.mods==shortcuts::shift)){
  if(c==Control::grid){if(samplerPage()){if(samplerGridOpen)focusSamplerList();else samplerListTab(&digiList,m.isShiftDown());}else editShortcuts.grabKeyboardFocus();}
  else enterEdit();
  return true;
 }
 if(chord.mods==0 && code==juce::KeyPress::returnKey){focus(c==Control::grid?Control::value:Control::grid);return true;}
 if(chord.mods==0 && keyboardTheme()){
  const int offset=shortcuts::isFunctionKey(code)?-1:parameterKeyboard::keyOffset(code);
  if(offset>=0){const int target=parameterKeyboard::keyTarget(selected,offset,(int)groups[(size_t)group].size());if(target>=0){if(target==selected)announce(grid,labelFor(selected));else select(target);}return true;}
  if(code==juce::KeyPress::upKey){adjustValue(1,1);return true;}
  if(code==juce::KeyPress::downKey){adjustValue(-1,1);return true;}
  if(code==juce::KeyPress::leftKey){changeStep(-1);return true;}
  if(code==juce::KeyPress::rightKey){changeStep(1);return true;}
  if(code==juce::KeyPress::pageUpKey){adjustValue(1,40);return true;}
  if(code==juce::KeyPress::pageDownKey){adjustValue(-1,40);return true;}
  if(code==juce::KeyPress::homeKey){boundary(true);return true;}
  if(code==juce::KeyPress::endKey){boundary(false);return true;}
 }
 // Shifted search belongs to Standard only. Native text editing is unaffected.
 if(keyboardTheme() && biscotParameterSearchCharacter(k)!=0)return true;
 if(c==Control::grid || c==Control::value){
  if(const auto ch=biscotParameterSearchCharacter(k);ch!=0){
   const auto& entries=groups[(size_t)group];
   const int found=parameterSearch.next(
      (wchar_t)ch,selected,(int)entries.size(),m.isShiftDown()?-1:1,
      juce::Time::getMillisecondCounter(),[this,&entries](int n){
       return std::wstring(juce::String(editorDef(effectiveFragmentId(entries[(size_t)n])).name).trimStart().toWideCharPointer());
      });
   if(found>=0){
    if(found!=selected){
      select(found); // select() makes the ONE concise navigation announcement
    }else{
      // Repeated search on the current parameter remains audible.
      announce(c==Control::value?static_cast<juce::Component&>(value):static_cast<juce::Component&>(grid),labelFor(selected));
    }
   }
   return true; // prevent native ComboBox one-letter cycling
  }
 }
 if(chord.mods!=0 && (keyboardTheme() || chord.mods!=shortcuts::shift)){
  if(samplerPage()&&(code==juce::KeyPress::upKey||code==juce::KeyPress::downKey||code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::homeKey||code==juce::KeyPress::endKey||code==juce::KeyPress::pageUpKey||code==juce::KeyPress::pageDownKey))return true;
  return false;
 }
 if(c==Control::value){
  if(code==juce::KeyPress::upKey){adjustValue(1,1);return true;}
  if(code==juce::KeyPress::downKey){adjustValue(-1,1);return true;}
  if(code==juce::KeyPress::leftKey){changeStep(-1);return true;}
  if(code==juce::KeyPress::rightKey){changeStep(1);return true;}
  if(code==juce::KeyPress::pageUpKey){adjustValue(1,40);return true;}
  if(code==juce::KeyPress::pageDownKey){adjustValue(-1,40);return true;}
  if(code==juce::KeyPress::homeKey){boundary(true);return true;}
  if(code==juce::KeyPress::endKey){boundary(false);return true;}
  return false;
 }
 if(code==juce::KeyPress::upKey){move(-1,0);return true;}
 if(code==juce::KeyPress::downKey){move(1,0);return true;}
 if(code==juce::KeyPress::leftKey){move(0,-1);return true;}
 if(code==juce::KeyPress::rightKey){move(0,1);return true;}
 const int start=selected/rowsPerColumn*rowsPerColumn;
 if(code==juce::KeyPress::homeKey){select(start);return true;}
 if(code==juce::KeyPress::endKey){select(juce::jmin(start+rowsPerColumn-1,(int)groups[(size_t)group].size()-1));return true;}
 if(code==juce::KeyPress::pageUpKey){select(juce::jmax(start,selected-5));return true;}
 if(code==juce::KeyPress::pageDownKey){select(juce::jmin(juce::jmin(start+rowsPerColumn-1,(int)groups[(size_t)group].size()-1),selected+5));return true;}
 // Never return unhandled arrow keys to the host: REAPER could move focus out of VST.
 return false;
}
// The selection is part of the host-restored state, not an extra audio parameter.
void BiscotEditor::rememberLocation(){
 if(samplerPage()){
  proc.state.state.setProperty(juce::Identifier(fragmentPage()?"editorLastFragmentParameter":"editorLastDigiParameter"),groups[(size_t)group][(size_t)selected],nullptr);return;
 }
 const int index=groups[size_t(group)][size_t(selected)];synthReturnGroup=group;
 proc.state.state.setProperty(juce::Identifier("editorLastParameter"),index,nullptr);
}
void BiscotEditor::restoreLocation(){
 // A fresh instance starts at the first row of the first synth section,
 // regardless of the catalog ID or any future reordering.
 const int first=groups[0].front();
 const int previous=(int)proc.state.state.getProperty(juce::Identifier("editorLastParameter"),first);
 group=0;synthReturnGroup=0;selected=0;lastSelected.fill(0);
 for(int g=0;g<(int)groups.size();++g){
  const auto& entries=groups[(size_t)g];
  const bool synth=isSynthGroup(g);
  int wanted=synth?previous:(int)proc.state.state.getProperty(juce::Identifier(g==4?"editorLastDigiParameter":"editorLastFragmentParameter"),previous);
  if(g==13&&wanted>=1100&&wanted<fragmentMixBase)wanted=fragmentMixBase+wanted-1100;
  const auto found=std::find(entries.begin(),entries.end(),wanted);
  if(found!=entries.end()){
   lastSelected[(size_t)g]=(int)std::distance(entries.begin(),found);
   if(synth){group=g;synthReturnGroup=g;selected=lastSelected[(size_t)g];}
  }
 }
}
void BiscotEditor::showSynthWidgets(bool showing){
 proc.samplerAuditionPage.store(showing?(fragmentPage()?2:group==4?1:0):0);if(!showing)proc.digiLearn.store(false);
 for(auto* c:{static_cast<juce::Component*>(&title),static_cast<juce::Component*>(&sectionLabel),
              static_cast<juce::Component*>(&instructions),static_cast<juce::Component*>(&grid),
              static_cast<juce::Component*>(&value),static_cast<juce::Component*>(&edit),static_cast<juce::Component*>(&editShortcuts)})
  c->setVisible(showing);
 if(!showing){proc.mappingListen.store(false);if(digiMappingOpen){digiMappingOpen=false;digiList.updateContent();refreshDigiList();}}
 digiList.setVisible(showing&&(group==4||fragmentPage()));digiOpen.setVisible(showing&&group==4&&digiOpen.isEnabled());digiCurrent.setVisible(showing&&group==4&&digiCurrent.isEnabled());digiExport.setVisible(showing&&group==4);
 if(showing)updateSamplerControls();
 repaint();
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
void BiscotEditor::openSidPlayer(){
 if(!sidPanel || sidPanel->isVisible())return;
 if(isSynthGroup(group))synthReturnGroup=group;
 rememberSamplerLocation();clearSamplerPreview();samplerGridOpen=false;
 showSynthWidgets(false);sidPanel->activate();repaint();
}
void BiscotEditor::openSamplerFromSidPlayer(int target,bool list){
 if(!sidPanel||!sidPanel->isVisible()||(target!=4&&target!=13))return;
 if(!canEnterSampler(target))return;
 proc.setSidValue(sidTriggerIndex,0);proc.leaveSidMode();sidPanel->setVisible(false);
 samplerGridOpen=false;group=target;if(fragmentPage()){const auto& m=samplerLocations[1];fragmentAltPage=m.page;fragmentChip=std::min(m.chip,proc.fragmentChipCount()-1);fragmentSubsliceEndpoint=!list&&proc.fragmentSubsliceNumber(proc.fragmentSelected.load())>0?m.endpoint:0;seekFragmentScope(proc.fragmentCursor(proc.fragmentSelected.load()));}parameterSearch.reset();populateGroup();
 showSynthWidgets(true);focusSampler(list);
}
void BiscotEditor::closeSidPlayer(){
 proc.leaveSidMode();sidPanel->setVisible(false);samplerGridOpen=false;
 group=isSynthGroup(synthReturnGroup)?synthReturnGroup:0;parameterSearch.reset();populateGroup();showSynthWidgets(true);focus(Control::grid,true);
}
#endif
void BiscotEditor::openTracker(bool choose){
 if(!trackerPanel||(presetBrowser&&presetBrowser->active()))return;
 fragmentReturnToTracker=false;
 const bool ongoing=bool(proc.state.state.getProperty("c64TrackerProjectOpen",proc.state.state.getProperty("c64TrackerLastMode",false)));
 if(choose&&!ongoing){openC64TrackerSetup();return;}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){proc.leaveSidMode();sidPanel->setVisible(false);trackerReturnToPlayer=true;}
#endif
 proc.setTrackerNativeMode(true);
 lastTrackerWasSong=int(proc.state.state.getProperty("trackerLastMode",0))==1;
 proc.trackerNativeChip=proc.trackerNativeConfig.dual?unsigned(juce::jlimit(0,1,int(proc.state.state.getProperty("c64TrackerLastChip",0)))):0;
 proc.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);
 if(samplerPage()){rememberSamplerLocation();clearSamplerPreview();}
 trackerPanel->restoreAfterPreset(false);if(songPanel)songPanel->restoreAfterPreset(false);
 showSynthWidgets(false);
 if(lastTrackerWasSong&&songPanel)songPanel->open();else trackerPanel->open();
}
void BiscotEditor::openSynthPatterns(){
 if(!trackerPanel||(presetBrowser&&presetBrowser->active()))return;
 proc.setTrackerNativeMode(false);
 if(samplerPage()){rememberSamplerLocation();clearSamplerPreview();}
 trackerPanel->restoreAfterPreset(false);showSynthWidgets(false);trackerPanel->open();
}
void BiscotEditor::newC64TrackerProject(){
 if(!proc.trackerNativeMode||c64TrackerChooser||c64ExportOperation.active())return;
 auto safe=juce::Component::SafePointer<BiscotEditor>(this);
 confirmNewC64TrackerProject(*this,proc,biscotDataRoot().getChildFile("Tracker Projects"),c64TrackerChooser,
  [safe]{
   if(!safe)return;
   safe->trackerPanel->suspendForSong();safe->songPanel->close();
   safe->proc.resetC64TrackerProject();
   safe->lastTrackerWasSong=false;safe->trackerReturnToPlayer=false;
   safe->showSynthWidgets(true);
   safe->openC64TrackerSetup();
  },
  [safe](const juce::String& message){
   if(!safe||message.isEmpty())return;
   if(safe->songPanel->isVisible()){
    safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(message);
   }else{
    safe->trackerPanel->restoreNativeFocus();safe->trackerPanel->announceLibraryResult(message);
   }
  });
}
void BiscotEditor::openC64TrackerSetup(bool edit){
 auto* d=new KeyboardAlertWindow(edit?"Project Properties":"Commodore 64",juce::String{},juce::MessageBoxIconType::NoIcon,this);
 const auto c=proc.trackerNativeConfig;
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
 d->enterModalState(true,juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<BiscotEditor>(this),d,edit,c](int result){if(!safe)return;if(edit&&result!=1){if(safe->songPanel->isVisible())safe->songPanel->restoreNativeFocus();else safe->trackerPanel->restoreNativeFocus();return;}if(result!=1){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(safe->sidPanel&&safe->sidPanel->isVisible()){safe->sidPanel->activate();return;}
#endif
 safe->focus(Control::grid,true);return;}
  auto config=safe->proc.trackerNativeConfig;auto selected=[&](const char* id){return d->getComboBoxComponent(id)->getSelectedItemIndex()==1;};
  if(!edit)config.configureProjectMode(selected("projectMode")?c64tracker::Config::ProjectMode::musicCia:c64tracker::Config::ProjectMode::gameRaster,unsigned(juce::jlimit(1,4,d->getComboBoxComponent("engineSpeed")->getSelectedId())));config.dual=selected("chips");config.ntsc=selected("clock");config.model8580=selected("model1");config.second8580=selected("model2");
  config.title=d->getTextEditorContents("title").toStdString();config.author=d->getTextEditorContents("author").toStdString();config.released=d->getTextEditorContents("released").toStdString();const unsigned selectedFrames=unsigned(d->getComboBoxComponent("bpm")->getSelectedId());
  if(!edit||c.ntsc!=config.ntsc||selectedFrames!=c.nearestStepFrames(c.bpm)||c.nativeStepFrames)config.setNativeStepFrames(selectedFrames);
  if(edit){safe->proc.applyNativeTrackerProjectProperties(std::move(config));if(safe->songPanel->isVisible())safe->songPanel->restoreNativeFocus();else safe->trackerPanel->restoreNativeFocus();if(safe->songPanel->isVisible())safe->songPanel->announceLibraryResult("Project properties updated");else safe->trackerPanel->announceLibraryResult("Project properties updated");return;}
  config.fixedPatternGrid=true;safe->proc.trackerNativeConfig=std::move(config);
  safe->proc.setTrackerNativeMode(true);safe->proc.commitNativeTrackerState();safe->proc.state.state.setProperty("c64TrackerLastMode",true,nullptr);safe->proc.state.state.setProperty("c64TrackerProjectOpen",true,nullptr);safe->proc.state.state.setProperty("trackerLastMode",0,nullptr);safe->proc.state.state.setProperty("c64TrackerLastChip",0,nullptr);safe->lastTrackerWasSong=false;safe->openTracker(false);
 }),true);
 juce::MessageManager::callAsync([safe=juce::Component::SafePointer<KeyboardAlertWindow>(d),edit]{if(safe&&safe->isCurrentlyModal()){if(edit){if(auto* title=safe->getTextEditor("title"))title->grabKeyboardFocus();}else if(auto* combo=safe->getComboBoxComponent("chips"))combo->grabKeyboardFocus();}});
}
void BiscotEditor::openC64ProjectDialog(bool save){
 if(!proc.trackerNativeMode||c64TrackerChooser)return;
 const bool song=songPanel&&songPanel->isVisible();
 proc.stopNativeTracker();
 const auto directory=biscotDataRoot().getChildFile("Tracker Projects");directory.createDirectory();
 const juce::String key=save?"LastC64ProjectSave":"LastC64ProjectOpen";
 auto initial=c64DialogLocation(key,directory);
 if(save){if(initial.isDirectory())initial=initial.getChildFile("Project.biscot-c64project");else if(proc.c64SavedProjectFile==juce::File{})initial=initial.getSiblingFile("Project.biscot-c64project");}
 c64TrackerChooser=std::make_unique<juce::FileChooser>(save?"Save C64 project":"Load C64 project",initial,"*.biscot-c64project");
 const auto flags=juce::FileBrowserComponent::canSelectFiles|(save?juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::warnAboutOverwriting:juce::FileBrowserComponent::openMode);
 c64TrackerChooser->launchAsync(flags,[safe=juce::Component::SafePointer<BiscotEditor>(this),save,song,key](const juce::FileChooser& f){
  if(!safe)return;const auto file=f.getResult();
  juce::MessageManager::callAsync([safe,save,song,key,file]{
   if(!safe)return;safe->c64TrackerChooser.reset();
   const auto report=[&](const juce::String& message){if(song){safe->songPanel->restoreNativeFocus();if(message.isNotEmpty())safe->songPanel->announceLibraryResult(message);}else{safe->trackerPanel->restoreNativeFocus();if(message.isNotEmpty())safe->trackerPanel->announceLibraryResult(message);}};
   if(file==juce::File{}){report({});return;}
   if(save){const auto target=file.withFileExtension(".biscot-c64project");const bool ok=safe->proc.saveC64TrackerProject(target);if(ok)rememberC64Dialog(key,target);report(ok?juce::String("C64 project saved: ")+target.getFileName():juce::String("C64 project save failed"));return;}
   if(!safe->proc.loadC64TrackerProject(file)){report("Cannot open C64 project");return;}
   rememberC64Dialog(key,file);
   safe->trackerPanel->suspendForSong();safe->songPanel->close();safe->openTracker(false);
   if(safe->songPanel->isVisible())safe->songPanel->announceLibraryResult("C64 project loaded");else safe->trackerPanel->announceLibraryResult("C64 project loaded");
  });
 });
}
void BiscotEditor::openC64TrackerExport(int action){
 if(c64ExportOperation.active()||c64TrackerChooser)return;
 if(!proc.trackerNativeMode||!songPanel||!songPanel->isVisible())return;
 auto dispatch=[safe=juce::Component::SafePointer<BiscotEditor>(this)](int result){
  if(!safe)return;
  if(!result){safe->songPanel->restoreNativeFocus();return;}
  if(result==4||result==5){safe->openC64ProjectDialog(result==5);return;}
  if(result==12){safe->openC64TrackerSetup(true);return;}
  if(result==11){
   showC64GridDialog(*safe,safe->proc.trackerNativeConfig,[safe](int choice){
    if(!safe)return;
    if(choice)safe->proc.setNativeTrackerFixedGrid(choice==1);
    safe->songPanel->restoreNativeFocus();
    if(choice)safe->songPanel->announceLibraryResult(choice==1?"Fixed Pattern grid":"Legacy Pattern timing");
   });return;
  }
  if(result==10){
   showC64TempoDialog(*safe,safe->proc.trackerNativeConfig,[safe](unsigned frames){
    if(!safe)return;
    auto& config=safe->proc.trackerNativeConfig;
    if(config.validStepFrames(frames)){
     safe->proc.setNativeTrackerTempo(frames);
    }
    safe->songPanel->restoreNativeFocus();
    if(config.validStepFrames(frames))safe->songPanel->announceLibraryResult(c64TempoLabel(config,frames));
   });return;
  }
#if defined(BISCOT_NATIVE_SID_PLAYER)
  if(result==3){
   auto initial=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
   const auto previous=safe->proc.state.state.getProperty("c64TrackerOpenDirectory",safe->proc.state.state.getProperty("c64TrackerExportDirectory")).toString();
   if(previous.isNotEmpty()&&juce::File(previous).isDirectory())initial=juce::File(previous);
   const auto exported=safe->proc.state.state.getProperty("c64TrackerLastExportedSid").toString();if(exported.isNotEmpty()&&juce::File(exported).existsAsFile())initial=juce::File(exported);
   initial=c64DialogLocation("LastC64SidOpen",initial);
   safe->c64TrackerChooser=std::make_unique<juce::FileChooser>("Open SID in player",initial,"*.sid");
   safe->c64TrackerChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe](const juce::FileChooser& f){if(!safe)return;const auto file=f.getResult();juce::MessageManager::callAsync([safe,file]{if(!safe)return;safe->c64TrackerChooser.reset();if(!file.existsAsFile()){safe->songPanel->restoreNativeFocus();return;}rememberC64Dialog("LastC64SidOpen",file);safe->proc.state.state.setProperty("c64TrackerOpenDirectory",file.getParentDirectory().getFullPathName(),nullptr);safe->songPanel->close();safe->proc.setTrackerNativeMode(false);safe->trackerReturnToPlayer=false;safe->openSidPlayer();safe->sidPanel->importTrackerSid(file);});});return;
  }
#endif
  if(result!=7&&result!=9)return;
  const bool sidFormat=result==7;
  const auto profile=c64tracker::ExportProfile::fast;
  try{const auto stamp=safe->proc.nativeTrackerExportStamp();safe->c64ExportOperation.start(*safe,safe->proc.prepareNativeTrackerExport(profile),[safe,sidFormat,stamp](c64tracker::Program program,juce::String error){
   if(!safe)return;
   if(error.isNotEmpty()){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(error);return;}
   try{auto data=std::make_shared<std::vector<uint8_t>>(sidFormat?program.sid():program.prg());safe->proc.rememberNativeTrackerExportReport(stamp,program);const juce::String ext=sidFormat?"sid":"prg";const juce::String engine=program.profile==c64tracker::ExportProfile::legacy?juce::String{}:program.nativeMathKernel?juce::String(", mathematical kernel"):program.nativeLaneKernel?juce::String(", native modulation and independent streams"):program.nativeModulationKernel?juce::String(", shared modulation phases"):program.nativePhraseKernel?juce::String(", shared phrases"):juce::String(", register streams, mathematical kernel unavailable");
   auto name=juce::File::createLegalFileName(juce::String::fromUTF8(program.config.title.c_str()));if(name.isEmpty())name="Song";
   auto directory=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
   const auto previous=safe->proc.state.state.getProperty("c64TrackerExportDirectory").toString();if(previous.isNotEmpty()){juce::File saved(previous);if(saved.isDirectory())directory=saved;}
   directory=c64DialogLocation(ext=="sid"?"LastC64SidExport":"LastC64PrgExport",directory);if(!directory.isDirectory())directory=directory.getParentDirectory();
   safe->c64TrackerChooser=std::make_unique<juce::FileChooser>("Export Song arrangement",directory.getChildFile(name+"."+ext),"*."+ext);
   safe->c64TrackerChooser->launchAsync(juce::FileBrowserComponent::saveMode|juce::FileBrowserComponent::canSelectFiles|juce::FileBrowserComponent::warnAboutOverwriting,[safe,data,ext,engine](const juce::FileChooser& f){if(!safe)return;auto target=f.getResult();juce::MessageManager::callAsync([safe,data,ext,target,engine]{if(!safe)return;safe->c64TrackerChooser.reset();safe->songPanel->restoreNativeFocus();if(target==juce::File{})return;const bool ok=target.withFileExtension(ext).replaceWithData(data->data(),data->size());if(ok){rememberC64Dialog(ext=="sid"?"LastC64SidExport":"LastC64PrgExport",target.getParentDirectory());if(ext=="sid")rememberC64Dialog("LastC64SidOpen",target.withFileExtension(ext));safe->proc.state.state.setProperty("c64TrackerExportDirectory",target.getParentDirectory().getFullPathName(),nullptr);if(ext=="sid")safe->proc.state.state.setProperty("c64TrackerLastExportedSid",target.withFileExtension(ext).getFullPathName(),nullptr);}safe->songPanel->announceLibraryResult(ok?juce::String("Song arrangement exported")+engine:juce::String("Export failed"));});});
  }catch(const std::exception& e){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(juce::String(e.what()));}
  });}catch(const std::exception& e){safe->songPanel->restoreNativeFocus();safe->songPanel->announceLibraryResult(juce::String(e.what()));}
 };
 if(action){dispatch(action);return;}
 juce::PopupMenu menu;menu.addItem(7,"Export SID");menu.addItem(9,"Export PRG");
 menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(songPanel.get()),std::move(dispatch));
}
void BiscotEditor::openPresetBrowser(bool save){
 if(!presetBrowser)return;
 if(presetBrowser->active()){presetBrowser->close();return;}
 presetReturnControl=edit.hasKeyboardFocus(true)?Control::edit:(value.hasKeyboardFocus(true)?Control::value:Control::grid);
 presetReturnGroup=group;presetReturnSelection=selected;
 if(save)presetBrowser->saveAs();else presetBrowser->browse();
 if(presetBrowser->active())showSynthWidgets(false);else focusBackFromPreset();
}
void BiscotEditor::focusBackFromPreset(){
 if(presetBrowser && presetBrowser->active())return;
 if(songBrowserReturn){
  songBrowserReturn=false;
  if(songPanel){showSynthWidgets(false);songPanel->open();}
  return;
 }
 if(trackerBrowserReturn){
  trackerBrowserReturn=false;
  if(trackerPanel){showSynthWidgets(false);trackerPanel->open();}
  return;
 }
 showSynthWidgets(true);
 if((presetReturnGroup==4&&proc.digiCount()==0)||(presetReturnGroup==13&&proc.fragmentCount()==0)){group=presetReturnGroup;closeSamplerPage();return;}
 if(group!=presetReturnGroup){
  group=presetReturnGroup;lastSelected[(size_t)group]=presetReturnSelection;populateGroup();
 }else if(selected!=presetReturnSelection)select(presetReturnSelection);
 refreshLabels(true);rememberLocation();
 // Returning focus on the same UI message can leave ListBox as key recipient.
 focus(presetReturnControl,true);
 if(presetReturnControl==Control::grid){
  juce::Timer::callAfterDelay(70,[safe=juce::Component::SafePointer<BiscotEditor>(this)]{
   if(safe==nullptr || (safe->presetBrowser && safe->presetBrowser->active()))return;
   if(safe->value.hasKeyboardFocus(true) || safe->edit.hasKeyboardFocus(true)||!safe->grid.isShowing())return;
   safe->grid.hidePopup();
   safe->grid.grabKeyboardFocus();
  });
 }
}
void BiscotEditor::announce(juce::Component& source,const juce::String& text)const{
 // Do not setDescription(text): NVDA reads it AGAIN during later Tab / Alt+L.
 #if JUCE_WINDOWS
 if(!UiaClientsAreListening())return;
 if(auto* handler=source.getAccessibilityHandler()){
  auto* unk=reinterpret_cast<IUnknown*>(handler->getNativeImplementation());
  if(!unk)return;
  IRawElementProviderSimple* provider=nullptr;
  if(SUCCEEDED(unk->QueryInterface(__uuidof(IRawElementProviderSimple),reinterpret_cast<void**>(&provider)))){
   auto* msg=SysAllocString(text.toWideCharPointer());auto* activity=SysAllocString(L"Biscot1");
   UiaRaiseNotificationEvent(provider,NotificationKind_Other,NotificationProcessing_ImportantMostRecent,msg,activity);
   SysFreeString(msg);SysFreeString(activity);provider->Release();
  }
 }
 #else
 if(auto* a=source.getAccessibilityHandler())a->notifyAccessibilityEvent(juce::AccessibilityEvent::titleChanged);
 #endif
}
void BiscotEditor::resized(){
 auto area=getLocalBounds().reduced(17);
 title.setBounds(area.removeFromTop(35));
 sectionLabel.setBounds(area.removeFromTop(30));
 instructions.setBounds(area.removeFromBottom(30));
 area.removeFromBottom(8);
 auto controls=area.removeFromBottom(48);
 if(!samplerPage()){editShortcuts.setBounds(controls.removeFromRight(140));controls.removeFromRight(10);}
 edit.setBounds(controls.removeFromRight(160));controls.removeFromRight(10);
 value.setBounds(controls);
 area.removeFromBottom(14);
 grid.setBounds(area.removeFromTop(32));
 if(samplerPage()&&!samplerGridOpen){area.removeFromTop(5);if(digiOpen.isVisible()){auto buttons=area.removeFromTop(30);digiExport.setBounds(buttons.removeFromRight(160));buttons.removeFromRight(4);if(digiCurrent.isVisible()){digiCurrent.setBounds(buttons.removeFromRight(buttons.getWidth()/2));buttons.removeFromRight(4);}digiOpen.setBounds(buttons);area.removeFromTop(4);}else if(digiExport.isVisible())digiExport.setBounds(area.removeFromTop(30));digiList.setBounds(area.removeFromTop(std::max(0,area.getHeight())));}
 area.removeFromTop(10);drawingArea=area;
 shortcutEditor.setBounds(getLocalBounds().reduced(12));
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel)sidPanel->setBounds(getLocalBounds().reduced(12));
#endif
 if(presetBrowser)presetBrowser->setBounds(getLocalBounds().reduced(12));
 auto dialog=getLocalBounds().reduced(70);
 resetPrompt.setBounds(dialog.removeFromTop(48));
 auto buttons=dialog.removeFromTop(45);
 resetNo.setBounds(buttons.removeFromRight(120));
 buttons.removeFromRight(12);
 resetYes.setBounds(buttons.removeFromRight(120));
 if(trackerPanel)trackerPanel->setBounds(getLocalBounds().reduced(9));
 if(songPanel)songPanel->setBounds(getLocalBounds().reduced(9));
 if(libraryBrowser)libraryBrowser->setBounds(getLocalBounds().reduced(9));
 auto aboutArea=getLocalBounds().withSizeKeepingCentre(700,430);
 auto closeArea=aboutArea.removeFromBottom(42);aboutArea.removeFromBottom(8);
 auto contactArea=aboutArea.removeFromBottom(38);aboutArea.removeFromBottom(8);
 auto projectArea=aboutArea.removeFromBottom(38);aboutArea.removeFromBottom(8);
 aboutInfo.setBounds(aboutArea);aboutProject.setBounds(projectArea);
 aboutContact.setBounds(contactArea);
 aboutClose.setBounds(closeArea.withSizeKeepingCentre(140,36));
}
void BiscotEditor::paint(juce::Graphics& g){
 g.fillAll(background);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible())return;
#endif
 if(shortcutEditor.isVisible() || aboutOpen || (libraryBrowser && libraryBrowser->isVisible()))return;
 if(trackerPanel&&trackerPanel->isVisible()){trackerPanel->restoreNativeFocus();return;}
 if(songPanel&&songPanel->isVisible()){songPanel->restoreNativeFocus();return;}
 if(samplerPage()&&(!samplerGridAvailable()||!samplerGridOpen))return;
 const auto& entries=groups[(size_t)group];
 const int columns=((int)entries.size()+rowsPerColumn-1)/rowsPerColumn;
 if(columns<=0 || drawingArea.isEmpty())return;
 const int gap=8;
 const int w=(drawingArea.getWidth()-(columns-1)*gap)/columns;
 const int h=juce::jmax(24,juce::jmin(40,drawingArea.getHeight()/rowsPerColumn-4));
 for(int i=0;i<(int)entries.size();++i){
  const int col=i/rowsPerColumn, row=i%rowsPerColumn;
  auto r=juce::Rectangle<int>(drawingArea.getX()+col*(w+gap),drawingArea.getY()+row*(h+4),w,h);
  g.setColour(i==selected?juce::Colour(0xff365d82):juce::Colour(0xff222b38));g.fillRoundedRectangle(r.toFloat(),4.f);
  g.setColour(foreground);g.setFont(juce::Font(13.f));
  g.drawFittedText(labelFor(i),r.reduced(6,2),juce::Justification::centredLeft,1);
 }
}
}
