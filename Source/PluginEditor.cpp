#include "PluginEditor.h"
#include <algorithm>
#include <cmath>
#include <utility>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <Windows.h>
 #include <UIAutomation.h>
 #include <oleauto.h>
#endif

namespace biscot {
namespace {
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
constexpr int rowsPerColumn=8;
const juce::Colour foreground=juce::Colour(0xffe5edf6);
const juce::Colour background=juce::Colour(0xff171b26);
constexpr auto biscotVersion="0.99.9";
constexpr auto biscotReleaseDate="30 November 2026";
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
}
void BiscotEditor::NumericEdit::focusGained(FocusChangeType why) {
 juce::TextEditor::focusGained(why);
 selectAll();
}
BiscotEditor::BiscotEditor(BiscotProcessor& p):juce::AudioProcessorEditor(p),grid(*this),value(*this),edit(*this),proc(p),presetManager(p){
 setFocusContainerType(juce::Component::FocusContainerType::keyboardFocusContainer);
 setWantsKeyboardFocus(true);
 createGroups();
 loadKeyboardThemes();
 title.setText("Biscot1 Synth - VST3 0.99.9",juce::dontSendNotification);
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
 value.setTextBoxStyle(juce::Slider::TextBoxRight,false,130,25);
 value.setWantsKeyboardFocus(true);value.setTitle({});value.setDescription({});value.setExplicitFocusOrder(4);addAndMakeVisible(value);
 edit.addKeyListener(this);edit.setMultiLine(false);edit.setName("Edit");edit.setTitle({});edit.setDescription({});edit.setWantsKeyboardFocus(true);edit.setExplicitFocusOrder(5);addAndMakeVisible(edit);
 editShortcuts.setWantsKeyboardFocus(true);editShortcuts.setExplicitFocusOrder(6);
 editShortcuts.onClick=[this]{openShortcutEditor();};addAndMakeVisible(editShortcuts);
 digiOpen.setWantsKeyboardFocus(true);digiOpen.setExplicitFocusOrder(2);digiOpen.addKeyListener(this);addChildComponent(digiOpen);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 digiImportSeen=proc.digiCompletedJobs.load();digiOpen.onClick=[this]{openDigiSamples();};
#else
 digiOpen.setEnabled(false);
#endif
 addChildComponent(shortcutEditor);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 sidPanel=std::make_unique<SidPlayerPanel>(proc);addChildComponent(*sidPanel);
 sidPanel->shortcutSettings=&shortcutSettings;
 sidPanel->onClose=[this]{closeSidPlayer();};
 sidPanel->onOpenSampler=[this](int target){openSamplerFromSidPlayer(target);};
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
  +"\nRelease date: "+biscotReleaseDate
  +"\nNew in 0.99.9: persistent per-section Keyboard theme (default Ctrl+Alt+K) and customizable shortcuts (Edit Shortcuts after Edit). NVDA current-row reading and silent numeric Edit to Edit Shortcuts Tab navigation."
  +"\nTEST31: seven freely assignable stereo pairs (1/2 through 13/14). SID Delay is fed by every dry bus and its wet return is exclusive; fully separated export has silent Main and Delay on 13/14. Existing routing indices/defaults unchanged; older normalized host routing envelopes may need reassignment."
  +"\nTEST30.2: Alt+D and Alt+S also open Digi Tune / SID Fragments from the SID Player. Escape or the same shortcut returns to the originating environment. Alt+P returns directly to the player. Local customized player shortcuts retain priority. Tracker shortcuts unchanged."
 +"\nTEST30: Edit Shortcuts is grouped into General, Tracker and SID Player. Left/Right switches groups, Up/Down selects commands. All 12 synth page shortcuts start unassigned; tracker Pattern/Song defaults F1/F2 and SID Player pages F1-F8 are editable. Existing assignments and save contexts remain unchanged."
  +"\nTEST29: Alt+D opens Digi Tune; Alt+S opens SID Fragments. Escape or the same shortcut returns to the last synth section. Ctrl+Tab / Ctrl+Shift+Tab only browse synth sections. Ctrl+S saves the entire synth preset (including Digi, fragments and tracker); in Alt+P it saves the playlist with MIDI mapping. TEST29.1: original tracker saves restored (F1/F2 Ctrl+S, F2 Alt+S all Songs, F1 Alt+S preset); tracker save/open commands are independently customizable in Edit Shortcuts. Tracker shortcuts remain independent."
  +"\nTEST28: Live SID slice recording and cached loops; temporary Digi/Fragments keyboard audition, normal synth restored outside those pages. Alt+Enter maps playlist songs to MIDI keys; Ctrl+Alt+S locks/unlocks a SID, Ctrl+Alt+Shift+S toggles playlist autosave. Locked songs remain playable."
  +"\nTEST27: Autonomous SID Fragments capture chip state and cycle-timed register writes, including Digi. No original SID program or PCM in new fragments. Capture worker scans once; playback and prepared loops do not re-execute C64. Trim within captured region; recapture older fragments for fast playback."
  +"\nTEST26: SID Fragments live editing during audition and held MIDI notes: operator/Digi mix, filter, delay, output routing, tempo, varispeed, pitch, pan and AHDSR. Start applies to the next loop for held MIDI; preview Start edits seek immediately. No retrigger for ordinary edits."
  +"\nTEST25: Ctrl+Alt+Left/Right navigate ordered SID slices; Ctrl+Alt+Up/Down find the closest previous/next slice from the playhead. Silent boundaries, no focus change. Multiple captures share one embedded SID source per file in presets; legacy presets remain readable."
  +"\nTEST24.1: SID Fragments Start/End independent 0.100 second step (adjustable to 0.001), precise numeric entry, Start refreshes the current audition and End updates live. Multiple captures and marker navigation unchanged."
  +"\nTEST24: multiple non-overlapping SID capture regions. Ctrl+Q Start, Ctrl+W End and loop preview, Ctrl+L toggle loop, Ctrl+Alt+Left/Right previous/next region (silent edges), Enter captures all new regions without duplicates. With loop off, regions act as markers. Ordinary seek outside the region disables preview looping. Grid/Value Space auditions the selected fragment. Start/End millisecond editing; End applies during playback, Start at next preparation. Pending markers are session-only for the current SID/subsong; saved fragments belong to presets."
  +"\nTEST23: SID Player Ctrl+Q Start, Ctrl+W End and loop preview, Ctrl+L toggle loop, Enter capture. Alt+S SID Fragments grid: all captures in synth presets, not playlists; MIDI channel 5, Space audition, Enter map, Delete remove; Low/High Key accept MIDI notes in Digi and Fragments. Synthetic SID code and mixer snapshot, not PCM. Monophonic first implementation, worker preparation may delay playback and loop."
  +"\nFrom 0.99.7: independent Op1-3 AHDSR Trigger switches and signed Op1-3 Ping Pong Pan (-1 to +1)."
  +"\nPing Pong follows MIDI Attack, SID Seq and classical arpeggiator steps, including 2/4/6/8-note chords."
  +"\nStereo transitions follow the exact Portamento and Arp Glide pitch movement; hard attacks switch immediately."
  +"\nHold and Release follow live automation during the current envelope stage; Op Drift and Noise Character update live."
  +"\nFrom 0.99.6: seven AHDSR Hold stages (0-5 s, default zero), and REAPER Ctrl+Shift+A active automation."
  +"\nCtrl+Shift+A preserves existing automation points; NVDA announces , Auto when active."
  +"\nFrom 0.99.5: LFO Phase Drift and Lace on all three LFOs."
#if defined(BISCOT_NATIVE_SID_PLAYER)
  +"\nExperimental Native SID Player TEST22: Alt+P focuses Open SID on first entry and restores the exact last player control and grid parameter thereafter. Alt+L toggles Grid / Player with separate focus memories. F1-F8 or Alt+Shift+Left/Right sections. Ctrl+O adds SID files and focuses the current SID List row; Alt+O opens a playlist and announces its selected row; Alt+I focuses read-only SID Information after the list (Ctrl+C copies all metadata); Ctrl+G Subsong; Ctrl+E list (title, subsong count, duration; Delete removes links); Ctrl+D length mode. Space Play/Stop, Ctrl+Space Pause, Ctrl+T Songlengths, Alt+O Open Playlist, Ctrl+S Save Playlist As. Ctrl+Up/Down changes SID, Ctrl+Shift+Up/Down changes subsong, Ctrl+Left/Right seeks silently using the adjustable Seek Step (1-60 seconds, default 5) and coalesced worker requests; these preserve focus and play state. Escape returns to synth and stops SID. TEST23.2: Song Tracker and SID Transport are mutually exclusive in Play or Pause. Stop/Off releases ownership; simultaneous requests from idle favour Song. TEST23.1: DAW automation can start the loaded SID with the player closed; Off/Pause/Play and the host transport do not open the editor. Ctrl+Shift+A automation (Ctrl+Alt+A alternate). Backspace resets Grid/Value. F1: SID Transport Off/Pause/Play (host automation retains 0=Off, 0.5=Pause, 1=Play), Song, Subsong, Seek, SID Varispeed, SID BPM Sync, SID Original BPM, SID Tempo. Ctrl+PageUp/Down changes Tempo by 1%; Ctrl+Shift+PageUp/Down changes Seek Speed (1-64x, default 32x) by 1x; Alt+PageUp/Down changes Seek Step by 1 second. Varispeed remains in F1; its former default shortcuts are now unassigned. Alt+W Export WAV. Export WAV asks for a render name and creates Stereo and/or Multitrack subfolders in Documents/Biscot1-Synth/Audio Export/<SID>/<render name>. Multitrack captures six real stereo outputs simultaneously (Delay 13/14, Op1 3/4, Op2 5/6, Op3 7/8, Filter 9/10, Digi 11/12) without changes to live routing. Delay receives all five split sources and is wet only. Finite song length required. BPM sync uses the manually specified original BPM and compensates oscillator pitch; Digi volume-DAC samples can still change pitch. Varispeed intentionally changes tempo and pitch. The adjustable silent scan clock defaults to 32x output sampling ratio; actual execution is CPU-dependent. Backward seek reconstructs C64 state from the beginning, with approximate analogue history. Player shortcuts editable independently in Edit Shortcuts. Song Length Mode: Database, Manual (Enter on SID List/Subsong to edit), Infinite. Open Songlengths imports lengths into Songlengths_User.tsv. Open Playlist, Save Playlist As. Managed copies in Documents/Biscot1-Synth/SIDPlayer. libsidplayfp executes C64 code; Biscot1 generates audio. Current-row accessibility, decimal Cutoff Offset (0.01%), per-playlist-entry mixer memories. TEST22: MIDI synth and SID Player use the original reSID 6581/8580 combined Pulse waveform tables, with pulse comparator masking, bounded gain (up to 4x) and no injected tonal carrier. Naturally silent duty ranges remain silent. Noise Combine uses the same new tonal base but retains the Biscot noise approximation. Mixed Pulse OSC3 lookup uses raw table values without musical gain. Pure waveforms unchanged. Filter Resonance Boost in the main Filter page uses the same extended resonance law as SID Resonance Offset (0-100%, default 0). Independent filter Low/Band/High Pass Volume in the synth and player (0-400%, defaults 100/150/125). TEST09: restore the exact control after file dialogs; stronger positive SID Resonance Offset. TEST10: exclusive Op1/Op2/Op3/Filter/Digi/Delay Output choices (1/2 to 13/14), all default 1/2; shared destinations sum; per-song recall and automation. Delay receives all dry buses; its wet return is separately assignable. Filtered operators follow Filter Output. Enable the required host buses. TEST11: main synth Op1/Op2/Op3 Output and Filter Output Routing, seven selectable stereo pairs; default Stereo / Routing is exclusive, Legacy Multichannel retains the older duplicated stems. Wet delay is a SID Player source. TEST21: Open SID Samples in Digi imports the selected file independently of SID Player. Digi sample library between Grid and Value in the Digi page (variable-size bank; default MIDI channel 4). Space auditions a sample on Main; Enter on a sample edits Original Key, Low Key, High Key; Alt+arrows/Page/Home/End adjust keys, Enter commits, Escape cancels. AHDSR and sustain loop per sample; Note Off exits loop. Alt+M selects the sample mapped to a MIDI note. Mapped and unmapped samples belong to synth presets, not playlists."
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
  refreshLabels(true);if(trackerPanel)trackerPanel->restoreAfterPreset();if(songPanel)songPanel->restoreAfterPreset();};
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
 songPanel->onLibraryBrowser=[this]{
  songPanel->suspendForLibrary();libraryBrowser->open(TrackerLibraryBrowser::Mode::songs);
 };
 songPanel->onPattern=[this]{
  lastTrackerWasSong=false;proc.state.state.setProperty(juce::Identifier("trackerLastMode"),0,nullptr);
  showSynthWidgets(false);if(trackerPanel){trackerPanel->setCursorRegion(songPanel->cursorRegion());trackerPanel->open();}};
 songPanel->onExit=[this]{songPanel->setVisible(false);showSynthWidgets(true);focus(Control::grid,true);};
 songPanel->onPresetBrowser=[this](bool save){
  songBrowserReturn=true;songPanel->close();
  showSynthWidgets(true);openPresetBrowser(save);
 };
 trackerPanel->onOpenSong=[this]{
  if(!songPanel)return;
  trackerPanel->suspendForSong();
  lastTrackerWasSong=true;
  songPanel->setCursorRegion(trackerPanel->cursorRegion());
  proc.state.state.setProperty(juce::Identifier("trackerLastMode"),1,nullptr);
  songPanel->open();
 };
 trackerPanel->onClose=[this]{showSynthWidgets(true);focus(Control::grid,true);};
 trackerPanel->onPresetBrowser=[this](bool save){
  trackerBrowserReturn=true;trackerPanel->setVisible(false);
  showSynthWidgets(true);openPresetBrowser(save);
 };
 setSize(940,610);
 lastTrackerWasSong=(int)proc.state.state.getProperty(juce::Identifier("trackerLastMode"),0)==1;
 restoreLocation();
 populateGroup();
 startTimerHz(8);
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(proc.sidMode.load()&&proc.sidActive.load()){sidReturnGroup=group;showSynthWidgets(false);sidPanel->setVisible(true);}
#endif
 // No eager focus handoff: REAPER announces its own FX window once.
 // As soon as the editor receives keyboard focus, initialFocus() selects Grid.
}
BiscotEditor::~BiscotEditor(){
 stopTimer();proc.samplerAuditionPage.store(0);proc.mappingListen.store(false);digiList.setModel(nullptr);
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
  if(i>=273)g=12;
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
 // TEST18: adjacent to each existing Wave control; do not extend its enum.
 for(int op=0;op<3;++op){auto& page=groups[(size_t)(1+op)];const int extra=270+op;
  page.erase(std::remove(page.begin(),page.end(),extra),page.end());
  const auto pos=std::find(page.begin(),page.end(),22+op);
  page.insert(pos==page.end()?pos:pos+1,extra);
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
 for(int id=1000;id<=1013;++id)groups[13].push_back(id);
 for(size_t page=1;page<=8;++page)for(size_t i=0;i<sidPlayerParameters.size();++i)if(sidIsMixParameter(i)&&sidPlayerParameters[i].page==int(page))groups[13].push_back(1100+int(i));
#endif
}
// The selected catalog ID is already the physical VST3 parameter ID.
// No new parameters and no changes to .biscot or REAPER project serialization.
juce::AudioProcessorParameter* BiscotEditor::selectedAutomationParameter() const{
 if(!juce::isPositiveAndBelow(group,(int)groups.size()) ||
    !juce::isPositiveAndBelow(selected,(int)groups[(size_t)group].size()))return nullptr;
 if(fragmentPage())return nullptr;
 return proc.state.getParameter(BiscotProcessor::id(currentIndex()));
}
int BiscotEditor::getHostAutomationEnvelopeState(juce::AudioProcessorParameter* param) const{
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
}
bool BiscotEditor::handleAutomationShortcut(const juce::KeyPress& key,juce::Component& source){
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
}
bool BiscotEditor::keyPressed(const juce::KeyPress& key,juce::Component* source){
 if(source==&digiOpen)return keyPressed(key);
 if(source!=&grid && source!=&value && source!=&edit)return false;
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
int BiscotEditor::currentIndex() const {return groups[(size_t)group][(size_t)selected];}
const ParameterDef& BiscotEditor::editorDef(int id){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 static const std::array<ParameterDef,14> extras{{
 {1000,"Fragment MIDI Channel",1,16,1,5,""},{1001,"Fragment Loop",0,1,1,1,"Off|On"},{1002,"Fragment Attack",0,5,.001f,0,""},{1003,"Fragment Hold",0,5,.001f,0,""},{1004,"Fragment Decay",0,5,.001f,0,""},{1005,"Fragment Sustain",0,100,1,100,""},{1006,"Fragment Release",0,5,.001f,.1f,""},{1007,"Fragment Start (seconds)",0,3600,.001f,0,""},{1008,"Fragment End (seconds)",0,3600,.001f,1,""},{1009,"Fragment Tune",-48,48,1,0,""},{1010,"Fragment Fine Tune",-100,100,.1f,0,""},{1011,"Fragment Pan",-100,100,1,0,""},{1012,"Fragment Velocity Sensitivity",0,100,1,0,""},{1013,"Fragment Trigger Mode",0,1,1,0,"Gate|One Shot"}}};
 if(id>=1000&&id<=1013)return extras[size_t(id-1000)];
 static const auto mix=[](){std::array<ParameterDef,sidPlayerParameters.size()> defs{};for(size_t i=0;i<defs.size();++i){const auto& d=sidPlayerParameters[i];const auto* choices=sidPlayerChoices(d);defs[i]={1100+int(i),d.name,d.min,d.max,d.step,d.initial,choices?choices:""};}return defs;}();
 if(id>=1100&&id<1100+int(mix.size()))return mix[size_t(id-1100)];
#endif
 return catalog[size_t(id-2)];
}
const ParameterDef& BiscotEditor::currentDef() const {return editorDef(currentIndex());}
juce::String BiscotEditor::formatValue(int i) const{
 const auto& d=editorDef(i);const auto v=proc.param(i);
 if(d.choices && d.choices[0]){
  juce::StringArray a;a.addTokens(juce::String(d.choices),"|","");
  const int index=juce::jlimit(0,a.size()-1,juce::roundToInt(v));
  if(index<a.size())return a[index];
 }
 if((d.index>=231 && d.index<=233))return juce::String(v,4);
 if(d.step>=1.f)return juce::String(juce::roundToInt(v));
 return juce::String(v,d.step>=0.1f?1:(d.step>=0.01f?2:3));
}
juce::String BiscotEditor::labelFor(int row) const{
 const int index=groups[(size_t)group][(size_t)row];
 return juce::String(editorDef(index).name)+", "+(index==275?proc.digiNoteLabel():formatValue(index))
  +((row==selected && observedAutomationParameter==selectedAutomationParameter() && observedAutomationState==1)?", Auto":"");
}
void BiscotEditor::populateGroup(){
 proc.samplerAuditionPage.store(grid.isVisible()?(fragmentPage()?2:group==4?1:0):0);if(group!=4)proc.digiLearn.store(false);
 updating=true;grid.clear(juce::dontSendNotification);
 const auto& entries=groups[(size_t)group];
 for(int row=0;row<(int)entries.size();++row)grid.addItem(labelFor(row),row+1);
 selected=juce::jlimit(0,(int)entries.size()-1,lastSelected[(size_t)group]);
 grid.setSelectedId(selected+1,juce::dontSendNotification);
 sectionLabel.setText(sectionCaption(),juce::dontSendNotification);
 updating=false;selectedFromGrid();digiMappingOpen=false;proc.mappingListen.store(false);digiList.setName(fragmentPage()?"SID Fragments":"Digi Samples");digiList.setVisible((group==4||fragmentPage())&&grid.isVisible());digiOpen.setVisible(group==4&&grid.isVisible()&&digiOpen.isEnabled());refreshDigiList();resized();repaint();
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
void BiscotEditor::openDigiSamples(){
 if(digiChooser)return;
 if(proc.digiPendingJobs.load()>0){announce(digiOpen,"Digi import already running");return;}
 const auto initial=digiLastFolder.isDirectory()?digiLastFolder:juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
 digiChooser=std::make_unique<juce::FileChooser>("Open SID Samples",initial,"*.sid");
 digiChooser->launchAsync(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,[safe=juce::Component::SafePointer<BiscotEditor>(this)](const juce::FileChooser& fc){
  if(!safe)return;const auto file=fc.getResult();
  juce::MessageManager::callAsync([safe,file]{if(!safe)return;safe->digiChooser.reset();if(!safe->digiOpen.isShowing())return;safe->digiOpen.grabKeyboardFocus();if(file==juce::File{})return;safe->digiLastFolder=file.getParentDirectory();safe->announce(safe->digiOpen,safe->proc.importDigiFile(file)?juce::String("Scanning SID for Digi samples"):juce::String("Unable to start Digi import"));});
 });
}
#endif
int BiscotEditor::getNumRows(){return digiMappingOpen?3:int(digiRows.size());}
juce::String BiscotEditor::getNameForRow(int row){
 if(digiMappingOpen){static const char* names[]={"Original Key","Low Key","High Key"};return row>=0&&row<3?juce::String(names[row])+", "+juce::String(digiMapDraft[size_t(row)]):juce::String();}
 return row>=0&&row<int(digiRows.size())?(fragmentPage()?proc.fragmentLabel(digiRows[size_t(row)]):proc.digiSampleLabel(digiRows[size_t(row)])):juce::String();
}
void BiscotEditor::paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool sel){if(sel)g.fillAll(juce::Colour(0xff365d82));g.setColour(juce::Colours::white);g.drawFittedText(getNameForRow(row),4,0,w-8,h,juce::Justification::centredLeft,1);}
void BiscotEditor::selectedRowsChanged(int row){
 digiList.setTitle(row>=0&&row<getNumRows()?getNameForRow(row):juce::String(fragmentPage()?"SID Fragments, empty":"Digi Samples, empty"));
 if(digiMappingOpen){proc.mappingTarget.store(row-1);proc.mappingListen.store((row==1||row==2)&&digiList.hasKeyboardFocus(true));}
 if(digiListUpdating||row<0||row>=getNumRows())return;
 if(!digiMappingOpen){if(fragmentPage())proc.fragmentSelected.store(digiRows[size_t(row)]);else proc.setDigiEditValue(275,float(digiRows[size_t(row)]));if(group==4||fragmentPage()){value.setValue(proc.param(currentIndex()),juce::dontSendNotification);refreshLabels(true);}}
 if(digiList.hasKeyboardFocus(true))announce(digiList,getNameForRow(row));
}
void BiscotEditor::applyMappingNotes(){
 if(!digiMappingOpen)return;
 bool changed=false;for(size_t i=0;i<2;++i){const int note=proc.mappingNotes[i].exchange(-1);if(note>=0&&note<=127){digiMapDraft[i+1]=note;changed=true;}}
 if(changed){selectedRowsChanged(digiList.getSelectedRow());digiList.repaint();}
}
void BiscotEditor::refreshDigiList(){
 if(digiMappingOpen)return;
 digiListUpdating=true;std::vector<int> rows;if(fragmentPage()){for(int i=0;i<proc.fragmentCount();++i)rows.push_back(i);}else for(int i=0;i<proc.digiLibrarySize();++i)if(proc.digiSampleExists(i))rows.push_back(i);
 if(rows!=digiRows){digiRows=std::move(rows);digiList.updateContent();}
 auto it=std::find(digiRows.begin(),digiRows.end(),fragmentPage()?proc.fragmentSelected.load():proc.digiSelected.load());
 if(it!=digiRows.end())digiList.selectRow(int(it-digiRows.begin()),true,true);else if(!digiRows.empty()){if(fragmentPage())proc.fragmentSelected.store(digiRows.front());else proc.setDigiEditValue(275,float(digiRows.front()));digiList.selectRow(0,true,true);}else digiList.deselectAllRows();
 selectedRowsChanged(digiList.getSelectedRow());digiList.repaint();digiListUpdating=false;
}
bool BiscotEditor::handleDigiListKey(const juce::KeyPress& k){
 using K=juce::KeyPress;const auto code=k.getKeyCode();const auto m=k.getModifiers();const int row=digiList.getSelectedRow(),n=getNumRows();
 if(code==K::escapeKey&&digiMappingOpen){digiMappingOpen=false;proc.mappingListen.store(false);digiList.updateContent();refreshDigiList();announce(digiList,"Mapping cancelled. "+getNameForRow(digiList.getSelectedRow()));return true;}
 if(code==K::tabKey&&!m.isCtrlDown()&&!m.isAltDown()){if(digiMappingOpen)return true;if(m.isShiftDown()&&digiOpen.isShowing())digiOpen.grabKeyboardFocus();else focus(m.isShiftDown()?Control::grid:Control::value);return true;}
 if(code==K::spaceKey&&!m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&!digiMappingOpen){if(row>=0&&row<n){if(fragmentPage())proc.previewFragment(digiRows[size_t(row)]);else proc.digiPreview.store(digiRows[size_t(row)]);}return true;}
 if(fragmentPage()&&!digiMappingOpen&&code==K::deleteKey&&m.getRawFlags()==0){if(row>=0&&row<n){proc.removeFragment(digiRows[size_t(row)]);refreshDigiList();announce(digiList,"Fragment removed. "+getNameForRow(digiList.getSelectedRow()));}return true;}
 if(code==K::returnKey&&m.getRawFlags()==0){
  if(row<0||row>=n)return true;
  if(!digiMappingOpen){digiMappingSlot=digiRows[size_t(row)];digiMapDraft=fragmentPage()?proc.fragmentMapping(digiMappingSlot):proc.digiMapping(digiMappingSlot);for(auto& n:proc.mappingNotes)n.store(-1);digiMappingOpen=true;digiList.updateContent();digiList.selectRow(0);selectedRowsChanged(0);digiList.repaint();}
  else {applyMappingNotes();if(!(fragmentPage()?proc.setFragmentMapping(digiMappingSlot,digiMapDraft[0],digiMapDraft[1],digiMapDraft[2]):proc.setDigiMapping(digiMappingSlot,digiMapDraft[0],digiMapDraft[1],digiMapDraft[2]))){announce(digiList,"Invalid key range. Low Key must not exceed High Key");return true;}digiMappingOpen=false;proc.mappingListen.store(false);digiList.updateContent();refreshDigiList();announce(digiList,"Mapped. "+getNameForRow(digiList.getSelectedRow()));}return true;
 }
 if(digiMappingOpen&&row>=0&&row<3){
  const auto chord=shortcuts::fromKey(k);auto matches=[&](const char* id){return shortcutSettings.get(id)==chord;};
  auto& v=digiMapDraft[size_t(row)];int next=v;
  if(matches("up"))next++;else if(matches("down"))next--;else if(matches("largeUp"))next+=12;else if(matches("largeDown"))next-=12;else if(matches("maximum"))next=127;else if(matches("minimum"))next=0;else if(matches("fastUp"))next+=10;else if(matches("fastDown"))next-=10;
  else goto digiNavigation;
  next=std::clamp(next,0,127);if(next!=v){if(row==0&&digiMapDraft[1]==v&&digiMapDraft[2]==v)digiMapDraft[1]=digiMapDraft[2]=next;v=next;selectedRowsChanged(row);digiList.repaint();}return true;
 }
 digiNavigation:
 if(!m.isAltDown()&&!m.isCtrlDown()&&!m.isShiftDown()&&(code==K::upKey||code==K::downKey||code==K::homeKey||code==K::endKey||code==K::pageUpKey||code==K::pageDownKey)){
  if(n>0){const int target=code==K::homeKey?0:code==K::endKey?n-1:std::clamp(row+(code==K::upKey?-1:code==K::downKey?1:code==K::pageUpKey?-8:8),0,n-1);if(target!=row)digiList.selectRow(target);}return true;
 }
 if(digiMappingOpen)return true;
 const auto chord=shortcuts::fromKey(k);
 if(shortcutSettings.assigned(chord)>=0||shortcutSettings.original(chord)>=0||(samplerPage()&&code==K::escapeKey&&chord.mods==0))return handleKey(k,Control::grid);
 if((code==K::leftKey||code==K::rightKey)&&!m.isCtrlDown()&&!m.isAltDown())return true;
 return false;
}
void BiscotEditor::selectedFromGrid(){
 if(updating)return;
 const int n=grid.getSelectedId()-1;
 if(!juce::isPositiveAndBelow(n,(int)groups[(size_t)group].size()))return;
 selected=n;lastSelected[(size_t)group]=n;
 rememberLocation();
 attachment.reset();value.onValueChange={};
 syncAutomationIndicator(true);
 const auto& d=currentDef();
 value.setRange(d.low,d.index==275?std::max(1,proc.digiLibrarySize()-1):d.high,d.step>0?d.step:0.001);
 // Native Value announces the same four-decimal duty cycle as Grid.
 if((d.index>=231 && d.index<=233))
  value.textFromValueFunction=[](double v){return juce::String(v,4);};
 else if(d.index==1007||d.index==1008)value.textFromValueFunction=[](double v){return juce::String(v,3);};
 else value.textFromValueFunction={};
 value.setValue(proc.param(d.index),juce::dontSendNotification);
 updateAutomationAccessibilityNames();
 edit.setText(formatValue(d.index),juce::dontSendNotification);
 if(d.index>=275){value.onValueChange=[this]{if(!updating)setValue(value.getValue(),false);};}
 else attachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state,BiscotProcessor::id(d.index),value);
 refreshLabels(true);
 repaint(drawingArea);
}
void BiscotEditor::refreshLabels(bool force){
 if(updating || (presetBrowser && presetBrowser->active()))return;
 bool changed=false;
 for(int i=0;i<(int)groups[(size_t)group].size();++i){
  const auto label=labelFor(i);
  if(force || label!=grid.getItemText(i)){
   grid.changeItemText(i+1,label);changed=true;
  }
 }
 if(changed){grid.setSelectedId(selected+1,juce::dontSendNotification);repaint(drawingArea);}
 if(!edit.hasKeyboardFocus(true))edit.setText(formatValue(currentIndex()),juce::dontSendNotification);
}
void BiscotEditor::timerCallback(){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){sidPanel->refresh();return;}
#endif
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(const auto message=proc.takeCaptureMessage();message.isNotEmpty())announce(grid,message);
 const int importDone=proc.digiCompletedJobs.load();
 if(importDone!=digiImportSeen){digiImportSeen=importDone;const int result=proc.digiImportResult.load();
  if(group==4&&digiOpen.isShowing()){
   refreshDigiList();
   if(result>0&&digiOpen.hasKeyboardFocus(true))digiList.grabKeyboardFocus();
   const auto message=result>0?juce::String(result)+" new Digi samples. "+juce::String(proc.digiCount())+" in library":result==0?juce::String("No Digi samples found"):result==-2?juce::String("No new Digi samples, duplicates skipped"):result==-3?juce::String("Digi library memory limit reached"):juce::String("Unable to import SID samples");
   announce(digiList.hasKeyboardFocus(true)?static_cast<juce::Component&>(digiList):static_cast<juce::Component&>(digiOpen),message);
  }
 }
#endif
 if(digiMappingOpen){const int row=digiList.getSelectedRow();proc.mappingTarget.store(row-1);proc.mappingListen.store((row==1||row==2)&&digiList.hasKeyboardFocus(true));applyMappingNotes();}
 const int fr=proc.fragmentRevision.load();if(fr!=lastFragmentRevision){lastFragmentRevision=fr;if(fragmentPage()&&!digiMappingOpen){refreshDigiList();value.setValue(proc.param(currentIndex()),juce::dontSendNotification);refreshLabels(true);}}
 const int fs=proc.fragmentStatus.load();if(fs!=lastFragmentStatus){lastFragmentStatus=fs;if(fragmentPage()&&digiList.hasKeyboardFocus(true)&&fs<0)announce(digiList,"Unable to prepare fragment");}
 const auto learned=proc.digiLearned.exchange(-1);
 if(learned>=0&&group==4){value.setValue(proc.param(currentIndex()),juce::dontSendNotification);refreshLabels(true);announce(grid,"Digi sample "+proc.digiNoteLabel()+". "+labelFor(selected));}
 else if(learned==-2&&group==4)announce(grid,"No Digi sample assigned to this note");
 const int revision=proc.digiRevision.load();if(revision!=lastDigiRevision){lastDigiRevision=revision;if(group==4){refreshDigiList();if(currentIndex()==275)value.setRange(0,std::max(1,proc.digiLibrarySize()-1),1);value.setValue(proc.param(currentIndex()),juce::dontSendNotification);refreshLabels(true);}}
 const auto chord=shortcutSettings.get("theme");
 if(themeKeyDown && (chord==shortcuts::disabledChord || !juce::KeyPress::isKeyCurrentlyDown(chord.code)))themeKeyDown=false;
 if(shortcutEditor.isVisible())return;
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
 auto caption=(group==4?juce::String("Digi Tune"):groupNames[(size_t)group])+(keyboardTheme()?" | Keyboard":"");
 if(samplerPage())return caption;
 return caption+" ("+juce::String(group+1-(group>4?1:0))+"/12)";
}
void BiscotEditor::openSamplerPage(int target){
 if(target<0||target>=int(groups.size())||(target!=4&&target!=13))return;
 if(group==target){closeSamplerPage();return;}
 if(isSynthGroup(group))synthReturnGroup=group;
 group=target;parameterSearch.reset();populateGroup();focus(Control::grid,true);
 announce(grid,(group==4?juce::String("Digi Tune"):groupNames[(size_t)group])+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));
}
void BiscotEditor::closeSamplerPage(){
 if(!samplerPage())return;
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(samplerReturnsToPlayer){resumeSidPlayer();return;}
#endif
 group=isSynthGroup(synthReturnGroup)?synthReturnGroup:0;
 parameterSearch.reset();populateGroup();focus(Control::grid,true);
 announce(grid,(group==4?juce::String("Digi Tune"):groupNames[(size_t)group])+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));
}
void BiscotEditor::changeGroup(int dir){
 const int next=adjacentSynthSection(group,dir);
 if(next==group)return;
 const bool wasList=digiList.hasKeyboardFocus(true)||digiOpen.hasKeyboardFocus(true);
 group=next;synthReturnGroup=group;parameterSearch.reset();populateGroup();if(wasList)focus(Control::grid,true);
 // One concise page announcement: no redundant value/title changes.
 announce(grid,(group==4?juce::String("Digi Tune"):groupNames[(size_t)group])+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));
}
void BiscotEditor::setValue(double x,bool announceChange){
 const auto& d=currentDef();
 const float val=juce::jlimit(d.low,d.high,(float)x);
 #if defined(BISCOT_NATIVE_SID_PLAYER)
 if(d.index>=1000)proc.setFragmentValue(d.index,juce::jlimit(double(d.low),double(d.high),x));
 else
#endif
 if(d.index>=275)proc.setDigiEditValue(d.index,val);
 else if(auto* p=proc.state.getParameter(BiscotProcessor::id(d.index))){
  p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(val));p->endChangeGesture();
 }
 value.setValue(proc.param(d.index),juce::dontSendNotification);
 edit.setText(formatValue(d.index),juce::dontSendNotification);refreshLabels(false);
 if(announceChange)announce(grid,labelFor(selected));
}
void BiscotEditor::adjustValue(int direction,double multiplier){
 const auto& d=currentDef();
 const bool fragmentBoundary=d.index==1007||d.index==1008;
 const int stepIndex=fragmentBoundary?fragmentBoundaryStepIndex:stepScaleIndex;
 const double step=(d.choices[0] || d.step>=1.f)?1.0:juce::jmax((double)d.step,stepScales[(size_t)stepIndex]);
 const double next=juce::jlimit((double)d.low,(double)d.high,(double)proc.param(d.index)+step*multiplier*direction);
 if(std::abs(next-proc.param(d.index))<0.0000001)return;
 setValue(next);
}
void BiscotEditor::boundary(bool maximum){setValue(maximum?currentDef().high:currentDef().low);}
void BiscotEditor::changeStep(int direction){
 const bool fragmentBoundary=currentIndex()==1007||currentIndex()==1008;
 auto& index=fragmentBoundary?fragmentBoundaryStepIndex:stepScaleIndex;
 const int n=juce::jlimit(0,(int)stepScales.size()-1,index+direction);
 if(n==index)return;
 index=n;announce(grid,"Step "+juce::String(stepScales[(size_t)index],3)+(fragmentBoundary?" seconds":""));
}
void BiscotEditor::resetValue(){setValue(currentDef().initial);}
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
  if(n<0)n=entered.getIntValue();
  setValue(n,announceChange);return true;
 }
 const juce::String text=edit.getText().trim();
 if(text.isEmpty())return false;
 bool valid=true;
 for(int i=0;i<text.length();++i){const auto c=text[i];if(!juce::CharacterFunctions::isDigit(c) && c!='-' && c!='+' && c!='.' && c!=','){valid=false;break;}}
 if(!valid){announce(edit,"Invalid numeric value");return false;}
 setValue(text.replaceCharacter(',','.').getDoubleValue(),announceChange);return true;
}
void BiscotEditor::cancelEdit(){edit.setText(formatValue(currentIndex()),juce::dontSendNotification);}
void BiscotEditor::focus(Control c,bool deferred){
 auto* destination=c==Control::grid?static_cast<juce::Component*>(&grid):c==Control::value?static_cast<juce::Component*>(&value):static_cast<juce::Component*>(&edit);
 auto action=[safe=juce::Component::SafePointer<BiscotEditor>(this),destination]{
  if(safe==nullptr)return;
  destination->grabKeyboardFocus();
 };
 if(deferred)juce::MessageManager::callAsync(action);else action();
}
void BiscotEditor::initialFocus(){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){if(!sidPanel->hasKeyboardFocus(true))sidPanel->restoreAfterHostFocus();return;}
#endif
 if(shortcutEditor.isVisible() || aboutOpen || (libraryBrowser && libraryBrowser->isVisible()) || (trackerPanel && trackerPanel->isVisible()) || (songPanel && songPanel->isVisible()))return;
 if(initialFocusPending)return;
 initialFocusPending=true;
 // LB-303 pattern: do not hand off focus until the native UIA child exists.
 // A host often focuses the unnamed editor root first (NVDA: "unknown").
 juce::Timer::callAfterDelay(110,[safe=juce::Component::SafePointer<BiscotEditor>(this)]{
  if(safe==nullptr)return;safe->initialFocusPending=false;
  if(!safe->isShowing() || safe->shortcutEditor.isVisible() || (safe->presetBrowser && safe->presetBrowser->active()))return;
  auto* focused=juce::Component::getCurrentlyFocusedComponent();
  if(focused!=nullptr && focused!=safe.getComponent())return; // LB-303: never steal Value/Edit or REAPER focus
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
bool BiscotEditor::keyPressed(const juce::KeyPress& key){
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(sidPanel&&sidPanel->isVisible()){
  if(sidPanel->handleKey(key,juce::Component::getCurrentlyFocusedComponent()))return true;
  const auto code=key.getKeyCode();
  // Final host boundary: never let unhandled navigation arrows escape this panel.
  return code==juce::KeyPress::upKey||code==juce::KeyPress::downKey||code==juce::KeyPress::leftKey||code==juce::KeyPress::rightKey||code==juce::KeyPress::tabKey;
 }
#endif
 if(shortcutEditor.isVisible())return true;
 if(aboutOpen)return handleAboutKey(key);
 if(libraryBrowser && libraryBrowser->isVisible())return libraryBrowser->keyPressed(key);
 if(trackerPanel && trackerPanel->isVisible())return trackerPanel->keyPressed(key);
 if(songPanel && songPanel->isVisible())return songPanel->keyPressed(key);
 if(presetBrowser && presetBrowser->active())return presetBrowser->shortcut(key);
 if(digiOpen.hasKeyboardFocus(true)){
  const auto code=key.getKeyCode();const auto mods=key.getModifiers();
  if(code==juce::KeyPress::tabKey&&!mods.isCtrlDown()&&!mods.isAltDown()){if(mods.isShiftDown())focus(Control::grid);else digiList.grabKeyboardFocus();return true;}
  if(!mods.isCtrlDown()&&!mods.isAltDown()&&!mods.isShiftDown()&&(code==juce::KeyPress::returnKey||code==juce::KeyPress::spaceKey)){digiOpen.triggerClick();return true;}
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
 if(auto* target=aboutReturnFocus.getComponent())target->grabKeyboardFocus();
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
  samplerReturnsToPlayer=false;sidReturnGroup=0;
#endif
  if(trackerPanel)trackerPanel->restoreAfterPreset();
  if(songPanel)songPanel->restoreAfterPreset();
  populateGroup();refreshLabels(true);
 }
 focus(Control::grid,true);
 announce(grid,approved?(keyboardTheme()?"Biscot1 initialized to factory state, Keyboard":"Biscot1 initialized to factory state"):"Initialize cancelled");
}
bool BiscotEditor::handleFactoryResetKey(const juce::KeyPress& k){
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
 announce(grid,juce::String(keyboardTheme()?"Keyboard":"Standard")+(saved?"":". Could not save theme"));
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
 grid.setDescription(hint("grid"));edit.setDescription(hint("numeric"));
 auto desc=[&](const char* label,const char* id){const auto k=hint(id);return k.isEmpty()?juce::String{}:juce::String(label)+": "+k+" | ";};
 instructions.setText("Grid / Value / Edit / Edit Shortcuts | "+desc("SID Player","sidPlayer")+desc("Digi Tune","digiPage")+desc("SID Fragments","fragmentPage")+desc("Section next","nextSection")+desc("Section previous","previousSection")+desc("Tracker","tracker")+desc("Presets","browser")+desc("Save","save")+desc("About","about")+desc("Theme","theme")+desc("Digi Learn","digiLearn"),juce::dontSendNotification);
}
bool BiscotEditor::ShortcutsButton::keyPressed(const juce::KeyPress& k){
 const auto chord=shortcuts::fromKey(k);
 if(chord.code==juce::KeyPress::tabKey && (chord.mods==0 || chord.mods==shortcuts::shift)){
  owner.focus(chord.mods==shortcuts::shift?Control::edit:Control::grid);return true;
 }
 if(chord.mods==0 && (chord.code==juce::KeyPress::returnKey || chord.code==juce::KeyPress::spaceKey)){owner.openShortcutEditor();return true;}
 if((owner.samplerPage()&&chord.mods==0&&chord.code==juce::KeyPress::escapeKey)||owner.shortcutSettings.assigned(chord)>=0 || owner.shortcutSettings.original(chord)>=0)return owner.handleKey(k,Control::grid);
 return juce::TextButton::keyPressed(k);
}
void BiscotEditor::openShortcutEditor(){
 if(shortcutEditor.isVisible() || aboutOpen || resetConfirming || (presetBrowser && presetBrowser->active()))return;
 shortcutSettings=shortcuts::Settings::load();updateShortcutHints();
 showSynthWidgets(false);shortcutEditor.open(shortcutSettings);
}
void BiscotEditor::closeShortcutEditor(){
 shortcutEditor.setVisible(false);showSynthWidgets(true);updateShortcutHints();
 editShortcuts.grabKeyboardFocus();
}
bool BiscotEditor::handleKey(const juce::KeyPress& k,Control c){
 if(shortcutEditor.isVisible())return true;
 if(aboutOpen)return handleAboutKey(k);
 if(resetConfirming)return handleFactoryResetKey(k);
 if(presetBrowser && presetBrowser->active())return presetBrowser->shortcut(k);
 const auto m=k.getModifiers();const int code=k.getKeyCode();
 const auto chord=shortcuts::fromKey(k);
 const int assigned=shortcutSettings.assigned(chord);
 const auto matches=[&](const char* id){return assigned>=0 && assigned==shortcuts::indexOf(id);};
 if(biscotParameterSearchCharacter(k)==0 || c==Control::edit || assigned>=0)parameterSearch.reset();
 if(fragmentPage()&&c!=Control::edit&&chord.mods==0&&code==juce::KeyPress::spaceKey){
  proc.previewFragment(proc.fragmentSelected.load());return true;
 }
 if(matches("digiLearn")){if(c==Control::edit&&!commitEdit())return true;
  if(fragmentPage()){digiList.grabKeyboardFocus();announce(digiList,"Select a fragment and press Enter to map its keys");return true;}
  if(group!=4){openSamplerPage(4);}focus(Control::grid,true);const bool armed=!proc.digiLearn.load();proc.digiLearn.store(armed);announce(grid,armed?juce::String("Digi learn: play a note on MIDI channel ")+juce::String(int(proc.param(273))):juce::String("Digi learn cancelled"));return true;}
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
  if(c==Control::edit&&!commitEdit())return true;
  if(group!=directSection){
#if defined(BISCOT_NATIVE_SID_PLAYER)
   samplerReturnsToPlayer=false;
#endif
   group=directSection;synthReturnGroup=group;parameterSearch.reset();populateGroup();focus(Control::grid,true);announce(grid,groupNames[size_t(group)]+(keyboardTheme()?", Keyboard. ":". ")+labelFor(selected));}
  else if(!grid.hasKeyboardFocus(true))focus(Control::grid,true);
  return true;
 }
 if(matches("digiPage")||matches("fragmentPage")){if(c==Control::edit&&!commitEdit())return true;openSamplerPage(matches("digiPage")?4:13);return true;}
 if(samplerPage()&&chord.mods==0&&code==juce::KeyPress::escapeKey&&c!=Control::edit){closeSamplerPage();return true;}
 if(matches("automation"))return handleAutomationShortcut(k,c==Control::grid?static_cast<juce::Component&>(grid):c==Control::value?static_cast<juce::Component&>(value):static_cast<juce::Component&>(edit));
 if(matches("theme")){if(c==Control::edit){if(!commitEdit())return true;focus(Control::grid,true);}toggleKeyboardTheme();return true;}
 if(matches("about")){openAbout();return true;}
 if(matches("nextSection") || matches("previousSection") || matches("nextSectionAlias") || matches("previousSectionAlias")){
  if(c==Control::edit && !commitEdit())return true;
  const int oldGroup=group;
  changeGroup(matches("nextSection") || matches("nextSectionAlias")?1:-1);
  if(c==Control::edit && group!=oldGroup)focus(Control::grid,true);
  return true;
 }
 if(matches("browser") || matches("browserAlias")){openPresetBrowser(false);return true;}
 if(matches("save")){if(c==Control::edit&&!commitEdit())return true;openPresetBrowser(true);return true;}
 if(matches("initialize")){openFactoryResetConfirmation();return true;}
 if(matches("grid")){if(!grid.hasKeyboardFocus(true))focus(Control::grid,c==Control::edit);return true;}
 if(matches("numeric")){enterEdit();return true;}
 if(matches("tracker")){openTracker();return true;}
#if defined(BISCOT_NATIVE_SID_PLAYER)
 if(matches("sidPlayer")){if(c==Control::edit&&!commitEdit())return true;openSidPlayer();return true;}
#endif
 if(matches("up") || matches("down")){
  const int dir=matches("up")?1:-1;
  if(keyboardTheme() && c!=Control::edit && currentIndex()!=1007 && currentIndex()!=1008)moveKeyboardBlock(-dir);else adjustValue(dir,1);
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
  if(code==juce::KeyPress::escapeKey){cancelEdit();focus(Control::grid,true);return true;}
  if(code==juce::KeyPress::returnKey || code==juce::KeyPress::tabKey){
   const bool goingToShortcuts=code==juce::KeyPress::tabKey && !m.isShiftDown();
   // Commit normally, but do not announce the previous parameter over the
   // native focus announcement of the Edit Shortcuts button.
   if(!commitEdit(!goingToShortcuts))return true;
   if(goingToShortcuts)editShortcuts.grabKeyboardFocus();
   else focus(code==juce::KeyPress::tabKey && m.isShiftDown()?Control::value:Control::grid,true);return true;
  }
  return false;
 }
 if(code==juce::KeyPress::tabKey && (chord.mods==0 || chord.mods==shortcuts::shift)){
  if(c==Control::grid){if(m.isShiftDown())editShortcuts.grabKeyboardFocus();else if(group==4||fragmentPage()){if(digiOpen.isShowing())digiOpen.grabKeyboardFocus();else digiList.grabKeyboardFocus();}else focus(Control::value); }
  else if(m.isShiftDown()&&(group==4||fragmentPage()))digiList.grabKeyboardFocus();else focus(m.isShiftDown()?Control::grid:Control::edit);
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
       return std::wstring(juce::String(editorDef(entries[(size_t)n]).name).trimStart().toWideCharPointer());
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
 if(chord.mods!=0 && (keyboardTheme() || chord.mods!=shortcuts::shift))return false;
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
  proc.state.state.setProperty(juce::Identifier(fragmentPage()?"editorLastFragmentParameter":"editorLastDigiParameter"),currentIndex(),nullptr);return;
 }
 const int index=currentIndex();synthReturnGroup=group;
 proc.state.state.setProperty(juce::Identifier("editorLastParameter"),index,nullptr);
}
void BiscotEditor::restoreLocation(){
 const int previous=(int)proc.state.state.getProperty(juce::Identifier("editorLastParameter"),2);
 for(int g=0;g<(int)groups.size();++g){
  const auto& entries=groups[(size_t)g];
  const bool synth=isSynthGroup(g);
  const int wanted=synth?previous:(int)proc.state.state.getProperty(juce::Identifier(g==4?"editorLastDigiParameter":"editorLastFragmentParameter"),previous);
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
 digiList.setVisible(showing&&(group==4||fragmentPage()));digiOpen.setVisible(showing&&group==4&&digiOpen.isEnabled());
 repaint();
}
#if defined(BISCOT_NATIVE_SID_PLAYER)
void BiscotEditor::openSidPlayer(){
 if(!sidPanel || sidPanel->isVisible())return;
 if(samplerReturnsToPlayer){resumeSidPlayer();return;}
 // Remember the actual origin, including either sampler page.
 sidReturnGroup=group;sidReturnFocus=juce::Component::getCurrentlyFocusedComponent();
 showSynthWidgets(false);sidPanel->activate();repaint();
}
void BiscotEditor::openSamplerFromSidPlayer(int target){
 if(!sidPanel||!sidPanel->isVisible()||(target!=4&&target!=13))return;
 // A temporary visit uses the same transport exit policy as Escape, so MIDI
 // audition cannot be intercepted by the player. Keep its saved UI location.
 proc.setSidValue(sidTriggerIndex,0);proc.leaveSidMode();sidPanel->setVisible(false);
 samplerReturnsToPlayer=true;group=target;parameterSearch.reset();populateGroup();
 showSynthWidgets(true);focus(Control::grid,true);
 announce(grid,sectionCaption()+". "+labelFor(selected));
}
void BiscotEditor::resumeSidPlayer(){
 if(!sidPanel||!samplerReturnsToPlayer)return;
 samplerReturnsToPlayer=false;showSynthWidgets(false);sidPanel->activate();repaint();
}
void BiscotEditor::closeSidPlayer(){
 proc.leaveSidMode();sidPanel->setVisible(false);
 samplerReturnsToPlayer=false;
 group=juce::jlimit(0,int(groups.size())-1,sidReturnGroup);parameterSearch.reset();populateGroup();showSynthWidgets(true);
 if(sidReturnFocus!=nullptr&&sidReturnFocus->isShowing())sidReturnFocus->grabKeyboardFocus();else focus(Control::grid);
}
#endif
void BiscotEditor::openTracker(){
 if(!trackerPanel)return;
 if(presetBrowser && presetBrowser->active())return;
 showSynthWidgets(false);
 if(lastTrackerWasSong && songPanel)songPanel->open();
 else trackerPanel->open();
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
 if(group!=presetReturnGroup){
  group=presetReturnGroup;lastSelected[(size_t)group]=presetReturnSelection;populateGroup();
 }else if(selected!=presetReturnSelection)select(presetReturnSelection);
 refreshLabels(true);rememberLocation();
 // Returning focus on the same UI message can leave ListBox as key recipient.
 focus(presetReturnControl,true);
 if(presetReturnControl==Control::grid){
  juce::Timer::callAfterDelay(70,[safe=juce::Component::SafePointer<BiscotEditor>(this)]{
   if(safe==nullptr || (safe->presetBrowser && safe->presetBrowser->active()))return;
   if(safe->value.hasKeyboardFocus(true) || safe->edit.hasKeyboardFocus(true))return;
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
 editShortcuts.setBounds(controls.removeFromRight(140));controls.removeFromRight(10);
 edit.setBounds(controls.removeFromRight(160));controls.removeFromRight(10);
 value.setBounds(controls);
 area.removeFromBottom(14);
 grid.setBounds(area.removeFromTop(32));
 if(group==4||fragmentPage()){area.removeFromTop(5);if(digiOpen.isVisible()){digiOpen.setBounds(area.removeFromTop(30));area.removeFromTop(4);}digiList.setBounds(area.removeFromTop(98));}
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
 if(shortcutEditor.isVisible() || aboutOpen || (libraryBrowser && libraryBrowser->isVisible()) || (trackerPanel && trackerPanel->isVisible()) || (songPanel && songPanel->isVisible()))return;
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
