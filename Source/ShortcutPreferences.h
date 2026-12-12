// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PlayerPortablePaths.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <string_view>

namespace biscot::shortcuts
{
// Stable command IDs, not display names or row numbers, are persisted.
struct Chord
{
    int code = 0, mods = 0;
    bool operator== (const Chord&) const = default;
};
inline constexpr Chord disabledChord {};
constexpr int alt = juce::ModifierKeys::altModifier;
constexpr int ctrl = juce::ModifierKeys::ctrlModifier;
constexpr int shift = juce::ModifierKeys::shiftModifier;
constexpr int command = juce::ModifierKeys::commandModifier;
constexpr int modifierMask = alt | ctrl | shift | command;
using K = juce::KeyPress;
struct Definition { const char* id; const char* name; Chord original; };
inline const std::array definitions {
    Definition {"theme", "Toggle Standard / Keyboard theme", {'K', ctrl | alt}},
    Definition {"automation", "Toggle parameter automation", {'A', ctrl | shift}},
    Definition {"grid", "Focus parameter grid", {'L', alt}},
    Definition {"numeric", "Edit numeric value", {'E', alt}},
    Definition {"initialize", "Initialize synth", {'I', alt}},
    Definition {"tracker", "Open tracker", {'Q', alt}},
    Definition {"browser", "Open preset browser", {'B', alt}},
    Definition {"browserAlias", "Open preset browser (alternate)", {'O', ctrl}},
    Definition {"save", "Save preset", {'S', ctrl}},
    Definition {"digiPage", "Open Digi Tune", {'D', alt}},
    Definition {"about", "About", {'A', alt}},
    Definition {"nextSection", "Next section", {K::rightKey, alt | shift}},
    Definition {"previousSection", "Previous section", {K::leftKey, alt | shift}},
    Definition {"nextSectionAlias", "Next section (alternate)", {K::tabKey, ctrl}},
    Definition {"previousSectionAlias", "Previous section (alternate)", {K::tabKey, ctrl | shift}},
    Definition {"up", "Increase value / previous Keyboard block", {K::upKey, alt}},
    Definition {"down", "Decrease value / next Keyboard block", {K::downKey, alt}},
    Definition {"fastUp", "Increase value (fast)", {K::upKey, alt | shift}},
    Definition {"fastDown", "Decrease value (fast)", {K::downKey, alt | shift}},
    Definition {"stepDown", "Decrease Step", {K::leftKey, alt}},
    Definition {"stepUp", "Increase Step", {K::rightKey, alt}},
    Definition {"maximum", "Maximum value", {K::homeKey, alt}},
    Definition {"minimum", "Minimum value", {K::endKey, alt}},
    Definition {"largeUp", "Increase value (large)", {K::pageUpKey, alt}},
    Definition {"largeDown", "Decrease value (large)", {K::pageDownKey, alt}},
    Definition {"first", "First parameter", {K::homeKey, ctrl}},
    Definition {"last", "Last parameter", {K::endKey, ctrl}},
    Definition {"reset", "Reset parameter", {K::backspaceKey, 0}},
    Definition {"digiLearn", "Digi: learn sample note", {'M', alt}},
    Definition {"synthPageGlobal", "Synth page: Global / MIDI", {K::F1Key, 0}},
    Definition {"synthPageOp1", "Synth page: Operator 1", {K::F2Key, 0}},
    Definition {"synthPageOp2", "Synth page: Operator 2", {K::F3Key, 0}},
    Definition {"synthPageOp3", "Synth page: Operator 3", {K::F4Key, 0}},
    Definition {"synthPageFilter", "Synth page: Filter", {K::F5Key, 0}},
    Definition {"synthPageLfo1", "Synth page: LFO 1", {K::F6Key, 0}},
    Definition {"synthPageLfo2", "Synth page: LFO 2", {K::F7Key, 0}},
    Definition {"synthPageLfo3", "Synth page: LFO 3", {K::F8Key, 0}},
    Definition {"synthPageArp", "Synth page: Arpeggiators", {K::F9Key, 0}},
    Definition {"synthPageRing", "Synth page: Ring / Sync", {K::F10Key, 0}},
    Definition {"synthPageOscEnv", "Synth page: OSC / ENV Cross", {K::F11Key, 0}},
    Definition {"synthPageLfoCross", "Synth page: LFO Cross / Rate", {K::F12Key, 0}},
#if defined(BISCOT_NATIVE_SID_PLAYER)
    Definition {"fragmentPage", "Open SID Fragments", {'S', alt}},
    Definition {"sidPlayer", "Open SID player", {'P', alt}},
    Definition {"sidCtlOpen", "SID Player: Open SID", {'O', ctrl}},
    Definition {"sidCtlList", "SID Player: Focus SID List", {'G', ctrl}},
    Definition {"sidCtlTrim", "Retired SID trim shortcut", disabledChord},
    Definition {"sidCtlLengthMode", "SID Player: Focus Song Length Mode", disabledChord},
    Definition {"sidCtlPlay", "SID Player: Play / Stop", {K::spaceKey, 0}},
    Definition {"sidCtlPause", "SID Player: Play / Pause", {K::spaceKey, ctrl}},
    Definition {"sidCtlLengths", "SID Player: HVSC", {'T', ctrl}},
    Definition {"sidCtlPlaylistOpen", "SID Player: Open Playlist", {'O', alt}},
    Definition {"sidCtlPlaylistSetOpen", "SID Player: Open Multi Playlist", {'O', ctrl|alt}},
    Definition {"sidCtlPlaylistSave", "SID Player: Save Playlist", {'S', ctrl}},
    Definition {"sidCtlPlaylistSaveAs", "SID Player: Save Playlist As", {'S', ctrl|shift}},
    Definition {"sidCtlPlaylistSetSave", "SID Player: Save all playlists as set", {'S', ctrl|alt|shift}},
    Definition {"sidCtlPauseRow", "SID Player: Edit intro / tail", {'P', ctrl}},
    Definition {"sidCtlPlayerFx", "SID Player: Open playlist VST3 FX", {'F', alt}},
    Definition {"sidCtlToggle", "SID Player: Focus parameter grid", {'L', alt}},
    Definition {"sidCtlPrevFile", "SID Player Grid: Previous SID (optional)", disabledChord},
    Definition {"sidCtlNextFile", "SID Player Grid: Next SID (optional)", disabledChord},
    Definition {"sidCtlPrevSong", "SID Player: Previous track (alternate)", {K::upKey, ctrl | shift}},
    Definition {"sidCtlNextSong", "SID Player: Next track (alternate)", {K::downKey, ctrl | shift}},
    Definition {"sidCtlBack", "SID Player: Seek backward in song", {K::leftKey, ctrl}},
    Definition {"sidCtlForward", "SID Player: Seek forward in song", {K::rightKey, ctrl}},
    Definition {"sidCtlSliceBack", "SID Player: Seek backward inside slice", {K::leftKey, ctrl | shift}},
    Definition {"sidCtlSliceForward", "SID Player: Seek forward inside slice", {K::rightKey, ctrl | shift}},
    Definition {"sidCtlAuto", "SID Player: Toggle automation", {'A', ctrl | shift}},
    Definition {"sidCtlAutoAlias", "SID Player: Toggle automation (alternate)", {'A', ctrl | alt}},
    Definition {"sidCtlSlower", "SID Player: Slower tempo", {K::pageDownKey, ctrl}},
    Definition {"sidCtlFaster", "SID Player: Faster tempo", {K::pageUpKey, ctrl}},
    Definition {"sidCtlInfo", "SID Player: SID information", {'I', alt}},
    Definition {"sidCtlExport", "SID Player: Export Audio", {'W', alt | shift}},
    Definition {"sidCtlVarispeedDown", "SID Player: Decrease varispeed", disabledChord},
    Definition {"sidCtlVarispeedUp", "SID Player: Increase varispeed", disabledChord},
    Definition {"sidCtlScanDown", "SID Player: Decrease seek speed (legacy)", disabledChord},
    Definition {"sidCtlScanUp", "SID Player: Increase seek speed (legacy)", disabledChord},
    Definition {"sidCtlSeekStepDown", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekStepUp", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekLargeDown", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekLargeUp", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekInterval", "SID Player: Set seek interval in seconds", {'V', alt}},
    Definition {"sidCtlSliceSeekInterval", "SID Player: Set slice scrub interval in milliseconds", {'V', alt | shift}},
    Definition {"sidCtlReset", "SID Player: Reset parameter", {K::backspaceKey, 0}},
    Definition {"sidCtlCaptureStart", "SID Player: Capture Start", {'Q', ctrl}},
    Definition {"sidCtlCaptureEnd", "SID Player: Capture End", {'W', ctrl}},
    Definition {"sidCtlSliceStart", "SID Player: Edit Slice Start", {'Q', alt}},
    Definition {"sidCtlSliceEnd", "SID Player: Edit Slice End", {'W', alt}},
    Definition {"sidCtlSliceGlobal", "SID Player: Toggle Global / Slice", {'G', alt}},
    Definition {"sidCtlSliceClear", "SID Player Grid: Remove selected slice automation", {K::backspaceKey, shift}},
    Definition {"sidCtlRewind", "SID Player: Rewind to song start", {K::spaceKey, ctrl|alt}},
    Definition {"sidCtlJumpSliceStart", "SID Player: Go to Slice Start", {',', ctrl}},
    Definition {"sidCtlSplitSlice", "SID Player: Split selected slice at cursor", {'A', shift}},
    Definition {"sidCtlDeleteSlice", "SID Player: Delete selected slice", {K::backspaceKey, ctrl | alt}},
    Definition {"sidCtlDeleteSliceContent", "SID Player: Delete slice content", {K::backspaceKey, ctrl | alt | shift}},
    Definition {"sidCtlSliceCopy", "SID Player: Copy selected slice or global song", {'C', ctrl}},
    Definition {"sidCtlSliceCut", "SID Player: Cut selected slice or locked song", {'X', ctrl}},
    Definition {"sidCtlSlicePaste", "SID Player: Paste song (List) or slice at playhead", {'V', ctrl}},
    Definition {"sidCtlSliceSettingsCopy", "SID Player: Copy slice settings and duration", {'C', ctrl | shift}},
    Definition {"sidCtlSliceSettingsPaste", "SID Player: Paste slice settings at playhead", {'V', ctrl | shift}},
    Definition {"sidCtlMetronome", "SID Player: Metronome (double press for settings)", {'M', ctrl | shift}},
    Definition {"sidCtlJumpPosition", "SID Player: Go to position in seconds", {'J', ctrl}},
    Definition {"sidCtlMixRename", "SID Player: Rename Mix", {'R', alt}},
    Definition {"sidCtlJumpSliceEnd", "SID Player: Go to Slice End and exit loop", {'.', ctrl}},
    Definition {"sidCtlCaptureLoop", "SID Player: Toggle capture loop", {'L', ctrl}},
    Definition {"sidCtlCapturePrev", "SID Player: Previous capture region", {K::leftKey, ctrl | alt}},
    Definition {"sidCtlCaptureNext", "SID Player: Next capture region", {K::rightKey, ctrl | alt}},
    Definition {"sidCtlSliceSelectPrev", "SID Player: Extend slice selection left", {K::leftKey, ctrl | alt | shift}},
    Definition {"sidCtlSliceSelectNext", "SID Player: Extend slice selection right", {K::rightKey, ctrl | alt | shift}},
    Definition {"sidCtlSliceMerge", "SID Player: Merge selected adjacent slices", {'H', ctrl}},
    Definition {"sidCtlSliceInfo", "SID Player: Announce complete slice information", {'I', ctrl | alt}},
    Definition {"sidCtlCaptureNearestPrev", "SID Player: Previous song with slices", {K::upKey, ctrl | alt}},
    Definition {"sidCtlCaptureNearestNext", "SID Player: Next song with slices", {K::downKey, ctrl | alt}},
    Definition {"sidCtlLock", "SID Player: Lock or unlock selected SIDs", {'S', ctrl | alt}},
    Definition {"sidCtlPlaylistNew", "SID Player: New Playlist", {'N', ctrl}},
    Definition {"sidCtlPlaylistNext", "SID Player: Next playlist", {K::tabKey, ctrl}},
    Definition {"sidCtlPlaylistPrevious", "SID Player: Previous playlist", {K::tabKey, ctrl | shift}},
    Definition {"sidCtlPlaylistClose", "SID Player: Close playlist", {K::F4Key, ctrl}},
    Definition {"sidCtlCompare", "SID Player: Original / Compare", {K::F9Key, 0}},
    Definition {"sidCtlGridInfinite", "SID Player Grid: Infinite audition", {'M', ctrl}},
    Definition {"sidCtlMap", "Retired SID playlist MIDI mapping", disabledChord},
    Definition {"sidCtlPage1", "SID Player page: File and transport", {K::F1Key, 0}},
    Definition {"sidCtlPage2", "SID Player page: Operator 1", {K::F2Key, 0}},
    Definition {"sidCtlPage3", "SID Player page: Operator 2", {K::F3Key, 0}},
    Definition {"sidCtlPage4", "SID Player page: Operator 3", {K::F4Key, 0}},
    Definition {"sidCtlPage5", "SID Player page: Digi", {K::F5Key, 0}},
    Definition {"sidCtlPage6", "SID Player page: Filter", {K::F6Key, 0}},
    Definition {"sidCtlPage7", "SID Player page: Effects", {K::F7Key, 0}},
    Definition {"sidCtlPage8", "SID Player page: Master", {K::F8Key, 0}},
    Definition {"sidCtlChipSelector", "Synth / SID Player / Fragments: Select SID chip", {'H', alt}},
    Definition {"sidCtlPagePrevious", "SID Player: Previous section", {K::leftKey, alt | shift}},
    Definition {"sidCtlPageNext", "SID Player: Next section", {K::rightKey, alt | shift}},
    Definition {"sidCtlPlayerBack", "SID Player List / Controls: Seek backward", {K::leftKey, 0}},
    Definition {"sidCtlPlayerForward", "SID Player List / Controls: Seek forward", {K::rightKey, 0}},
    Definition {"sidCtlVolumeUp", "SID Player: Global Volume up", {K::upKey, ctrl}},
    Definition {"sidCtlVolumeDown", "SID Player: Global Volume down", {K::downKey, ctrl}},
    Definition {"sidCtlFade", "SID Player: Edit song or selected slice fades", {'I', ctrl}},
    Definition {"sidCtlFxSlot1", "Player FX: Select slot 1", {K::F1Key, 0}},
    Definition {"sidCtlFxSlot2", "Player FX: Select slot 2", {K::F2Key, 0}},
    Definition {"sidCtlFxSlot3", "Player FX: Select slot 3", {K::F3Key, 0}},
    Definition {"sidCtlFxSlot4", "Player FX: Select slot 4", {K::F4Key, 0}},
    Definition {"sidCtlFxRowsDown", "Player FX: Decrease column size", {K::F5Key, 0}},
    Definition {"sidCtlFxRowsUp", "Player FX: Increase column size", {K::F6Key, 0}},
    Definition {"sidCtlFxFind", "Player FX: Find installed VST3", {K::F10Key, 0}},
    Definition {"sidCtlFxPrev", "Player FX: Previous slot", {K::upKey, ctrl}},
    Definition {"sidCtlFxNext", "Player FX: Next slot", {K::downKey, ctrl}},
    Definition {"sidCtlFxMoveUp", "Player FX: Move slot up", {K::upKey, ctrl | shift}},
    Definition {"sidCtlFxMoveDown", "Player FX: Move slot down", {K::downKey, ctrl | shift}},
    Definition {"sidCtlFxMoveUpAlias", "Player FX: Move slot up (alternate)", {K::pageUpKey, ctrl}},
    Definition {"sidCtlFxMoveDownAlias", "Player FX: Move slot down (alternate)", {K::pageDownKey, ctrl}},
    Definition {"sidCtlFxBypass", "Player FX: Bypass", {'B', ctrl}},
    Definition {"sidCtlFxDelta", "Player FX: Delta Solo", {'D', ctrl}},
    Definition {"sidCtlFxClearDelta", "Player FX: Clear all Delta Solo", {'D', ctrl | shift}},
    Definition {"sidCtlFxCopy", "Player FX: Copy current slot", {'C', ctrl}},
    Definition {"sidCtlFxPaste", "Player FX: Paste into current slot", {'V', ctrl}},
    Definition {"sidCtlFxRemove", "Player FX: Remove FX", {K::deleteKey, 0}},
    Definition {"sidCtlFxNumeric", "Player FX: Edit numeric value", {'E', alt}},
    Definition {"sidCtlFxLargeUp", "Player FX: Increase value (large)", {K::pageUpKey, alt}},
    Definition {"sidCtlFxLargeDown", "Player FX: Decrease value (large)", {K::pageDownKey, alt}},
    Definition {"sidCtlFxReset", "Player FX: Reset parameter", {K::backspaceKey, 0}},
    Definition {"sidCtlListMark", "SID Player List: Toggle selection", {K::spaceKey, shift}},
    Definition {"sidCtlListRangeUp", "SID Player List: Extend selection up", {K::upKey, shift}},
    Definition {"sidCtlListRangeDown", "SID Player List: Extend selection down", {K::downKey, shift}},
    Definition {"sidCtlListAll", "SID Player List: Select all", {'A', ctrl}},
    Definition {"sidCtlListClear", "SID Player List: Clear selection", {K::deleteKey, ctrl}},
    Definition {"sidCtlListDelete", "SID Player List: Delete unprotected songs", {K::deleteKey, 0}},
    Definition {"sidCtlListMoveUp", "SID Player List: Move current song up", {K::upKey, alt}},
    Definition {"sidCtlListMoveDown", "SID Player List: Move current song down", {K::downKey, alt}},
    Definition {"sidCtlPlaylistName", "SID Player: Announce playlist name", {'0', ctrl}},
    Definition {"sidCtlMarker1", "SID Player: Go to marker 1", {'1', 0}},
    Definition {"sidCtlMarkerSet1", "SID Player: Set marker 1", {'1', shift}},
    Definition {"sidCtlMarker2", "SID Player: Go to marker 2", {'2', 0}},
    Definition {"sidCtlMarkerSet2", "SID Player: Set marker 2", {'2', shift}},
    Definition {"sidCtlMarker3", "SID Player: Go to marker 3", {'3', 0}},
    Definition {"sidCtlMarkerSet3", "SID Player: Set marker 3", {'3', shift}},
    Definition {"sidCtlMarker4", "SID Player: Go to marker 4", {'4', 0}},
    Definition {"sidCtlMarkerSet4", "SID Player: Set marker 4", {'4', shift}},
    Definition {"sidCtlMarker5", "SID Player: Go to marker 5", {'5', 0}},
    Definition {"sidCtlMarkerSet5", "SID Player: Set marker 5", {'5', shift}},
    Definition {"sidCtlMarker6", "SID Player: Go to marker 6", {'6', 0}},
    Definition {"sidCtlMarkerSet6", "SID Player: Set marker 6", {'6', shift}},
    Definition {"sidCtlMarker7", "SID Player: Go to marker 7", {'7', 0}},
    Definition {"sidCtlMarkerSet7", "SID Player: Set marker 7", {'7', shift}},
    Definition {"sidCtlMarker8", "SID Player: Go to marker 8", {'8', 0}},
    Definition {"sidCtlMarkerSet8", "SID Player: Set marker 8", {'8', shift}},
    Definition {"sidCtlMarker9", "SID Player: Go to marker 9", {'9', 0}},
    Definition {"sidCtlMarkerSet9", "SID Player: Set marker 9", {'9', shift}},
    Definition {"sidCtlMarker10", "SID Player: Go to marker 10", {'0', 0}},
    Definition {"sidCtlMarkerSet10", "SID Player: Set marker 10", {'0', shift}},
    Definition {"sidCtlInfo1", "SID Player: Announce File name", {'1', ctrl}},
    Definition {"sidCtlInfo2", "SID Player: Announce Author", {'2', ctrl}},
    Definition {"sidCtlInfo3", "SID Player: Announce Company", {'3', ctrl}},
    Definition {"sidCtlInfo4", "SID Player: Announce Subsong", {'4', ctrl}},
    Definition {"sidCtlInfo5", "SID Player: Announce Duration", {'5', ctrl}},
    Definition {"sidCtlInfo6", "SID Player: Announce Intro / Tail", {'6', ctrl}},
    Definition {"sidCtlInfo7", "SID Player: Announce Tail / Intro", {'7', ctrl}},
    Definition {"sidCtlInfo8", "SID Player: Announce Tracker", {'8', ctrl}},
    Definition {"sidCtlInfo9", "SID Player: Announce SID model", {'9', ctrl}},
    Definition {"sidCtlMarkerPrevBank", "SID Player: Previous marker bank", {0x27, 0}},
    Definition {"sidCtlMarkerNextBank", "SID Player: Next marker bank", {0xec, 0}},
    Definition {"sidCtlPositionInfo", "SID Player: Announce position", {0x27, ctrl}},
    Definition {"sidCtlRememberPosition", "SID Player: Remember song position", {'P', ctrl | alt}},
    Definition {"sidCtlFxValueUp", "Player FX: Increase value / previous Keyboard block", {K::upKey, alt}},
    Definition {"sidCtlFxValueDown", "Player FX: Decrease value / next Keyboard block", {K::downKey, alt}},
    Definition {"sidCtlFxFastUp", "Player FX: Increase value (fast)", {K::upKey, alt | shift}},
    Definition {"sidCtlFxFastDown", "Player FX: Decrease value (fast)", {K::downKey, alt | shift}},
    Definition {"sidCtlFxStepDown", "Player FX: Decrease Step", {K::leftKey, alt}},
    Definition {"sidCtlFxStepUp", "Player FX: Increase Step", {K::rightKey, alt}},
    Definition {"sidCtlFxMax", "Player FX: Maximum value", {K::homeKey, alt}},
    Definition {"sidCtlFxMin", "Player FX: Minimum value", {K::endKey, alt}},
    Definition {"sidCtlFxFirst", "Player FX: First parameter", {K::homeKey, ctrl}},
    Definition {"sidCtlFxLast", "Player FX: Last parameter", {K::endKey, ctrl}},
    Definition {"sidCtlTheme", "SID Player: Toggle Standard / Keyboard theme", {'K', ctrl | alt}},
#endif
    Definition {"trackerPagePattern", "Tracker page: Pattern", {K::F1Key, 0}},
    Definition {"trackerPageSong", "Tracker page: Song", {K::F2Key, 0}},
    Definition {"patSave", "Tracker Pattern: Save current Pattern", {'S', ctrl}},
    Definition {"patOpen", "Tracker Pattern: Open tracker library", {'O', ctrl}},
    Definition {"patSavePreset", "Tracker Pattern: Save synth preset", {'S', alt}},
    Definition {"songSave", "Tracker Song: Save current Song", {'S', ctrl}},
    Definition {"songSaveAll", "Tracker Song: Save all Songs", {'S', alt}},
    Definition {"songOpen", "Tracker Song: Open tracker library", {'O', ctrl}},
};
inline Chord fromKey (const K& key)
{
    int code = key.getKeyCode();
    // JUCE's Windows key code can be uppercase for accented OEM keys.
    if(code==0xcc||key.getTextCharacter()==0xec)code=0xec;
    if(key.getTextCharacter()==0x27)code=0x27;
    int mods = key.getModifiers().getRawFlags() & modifierMask;
    // Native Windows windows may report the clipboard control character as
    // the key code. Normalize plain and shifted clipboard chords without
    // changing their modifier identity.
    if(mods==ctrl||mods==(ctrl|shift)){
        if(code==3||(code==0&&key.getTextCharacter()==3))code='C';
        if(code==22||(code==0&&key.getTextCharacter()==22))code='V';
        if(code==24||(code==0&&key.getTextCharacter()==24))code='X';
    }
    if (!(code >= K::F1Key && code <= K::F12Key) && code >= 'a' && code <= 'z') code -= 'a' - 'A';
    return {code, mods};
}
// These exact Windows Undo/Redo chords belong to the DAW, not the plugin.
inline bool isHostUndoChord(Chord chord) {
    return chord.code=='Z' && (chord.mods==ctrl || chord.mods==(ctrl|shift));
}
inline bool isHostUndoKey(const K& key) {
    auto chord=fromKey(key);
    // Some Windows key translations report Ctrl+Z as ASCII SUB (26).
    if(chord.code==26 || key.getTextCharacter()==26)chord.code='Z';
    return isHostUndoChord(chord);
}
inline K toKey (Chord chord)
{
    auto character = chord.code >= K::F1Key && chord.code <= K::F12Key ? 0
                   : chord.code >= 'A' && chord.code <= 'Z' ? chord.code + 'a' - 'A'
                   : chord.code >= 32 && chord.code <= 126 ? chord.code : 0;
    return K (chord.code, juce::ModifierKeys (chord.mods), static_cast<juce::juce_wchar> (character));
}
inline juce::String name (Chord chord) { return chord == disabledChord ? juce::String ("Disabled") : toKey (chord).getTextDescription(); }
inline int indexOf (const char* id)
{
    for (size_t i = 0; i < definitions.size(); ++i)
        if (juce::String (definitions[i].id) == id) return static_cast<int> (i);
    return -1;
}
inline constexpr int synthScope=0, sidScope=1, patternScope=2, songScope=3, trackerNavScope=4, sidGridScope=5, sidPlayerAreaScope=6, sidFxScope=7, sidListScope=8, sidFxSharedScope=9;
inline bool sidContext(int scope){return scope==sidScope||scope==sidGridScope||scope==sidPlayerAreaScope||scope==sidFxScope||scope==sidListScope||scope==sidFxSharedScope;}
inline int commandScope(size_t row) {
    const juce::String id(definitions[row].id);
    if(id=="sidCtlSliceClear"||id=="sidCtlGridInfinite"||id=="sidCtlBack"||id=="sidCtlForward"||id=="sidCtlPrevFile"||id=="sidCtlNextFile")return sidGridScope;
    if(id=="sidCtlMetronome")return sidFxSharedScope;
    if(id=="sidCtlFxBypass"||id=="sidCtlFxDelta"||id=="sidCtlFxClearDelta")return sidFxSharedScope;
    if(id.startsWith("sidCtlFx"))return sidFxScope;
    if(id.startsWith("sidCtlList")&&id!="sidCtlList")return sidListScope;
    if(id=="sidCtlSeekLargeDown"||id=="sidCtlSeekLargeUp")return sidPlayerAreaScope;
    if(id=="sidCtlPlayerBack"||id=="sidCtlPlayerForward")return sidPlayerAreaScope;
    if(id.startsWith("sidCtl"))return sidScope;
    if(id.startsWith("trackerPage"))return trackerNavScope;
    if(id.startsWith("pat"))return patternScope;
    if(id.startsWith("song"))return songScope;
    return synthScope;
}
inline bool trackerScope(int scope) { return scope==patternScope || scope==songScope || scope==trackerNavScope; }
inline bool scopesOverlap(int a,int b) { if(a==sidFxSharedScope||b==sidFxSharedScope)return sidContext(a)&&sidContext(b);if(a==sidFxScope||b==sidFxScope)return a==b;if(a==sidListScope||b==sidListScope)return a==b||a==sidScope||b==sidScope||a==sidPlayerAreaScope||b==sidPlayerAreaScope;return a==b || (sidContext(a)&&sidContext(b)&&(a==sidScope||b==sidScope)) || (trackerScope(a)&&trackerScope(b)&&(a==trackerNavScope||b==trackerNavScope)); }
inline bool retiredSeekCommand(size_t row){const std::string_view id=definitions[row].id;return id=="sidCtlScanDown"||id=="sidCtlScanUp"||id=="sidCtlMap"||id=="sidCtlTrim"||id=="sidCtlSeekStepDown"||id=="sidCtlSeekStepUp"||id=="sidCtlSeekLargeDown"||id=="sidCtlSeekLargeUp";}
inline int editorGroup(size_t row) { if(retiredSeekCommand(row))return -1;const auto scope=commandScope(row);return trackerScope(scope)?1:sidContext(scope)?2:0; }
inline bool playerScope(size_t row) { return sidContext(commandScope(row)); }
inline bool isFunctionKey (int code) { return code >= K::F1Key && code <= K::F12Key; }
inline bool assignable (Chord chord, int scope=synthScope)
{
    if (chord == disabledChord) return true;
    if (isHostUndoChord(chord)) return false;
    // Preserve a legacy/custom rewind assignment if the new key is already taken.
    if(sidContext(scope)&&chord==Chord{K::backspaceKey,ctrl})return true;
    if ((chord.mods & ~modifierMask) != 0) return false;
    if(chord.code=='C'&&chord.mods==alt&&(scope==synthScope||sidContext(scope)))return false;
    // The existing command defaults are valid, including the few reserved navigation chords.
    for (size_t i=0;i<definitions.size();++i) if ((commandScope(i)==scope || (sidContext(commandScope(i))&&sidContext(scope))) && chord == definitions[i].original) return true;
    if(sidContext(scope) && chord.code=='E'&&chord.mods==alt) return false;
    // Tracker library bindings must not take over fixed editing/navigation keys.
    if(trackerScope(scope)){
        if(scope!=trackerNavScope && isFunctionKey(chord.code))return false;
        if((chord.mods&alt)&&juce::String("ABEQ").containsChar(static_cast<juce::juce_wchar>(chord.code)))return false;
        if((chord.mods&ctrl)&&juce::String("ACVXYZJR").containsChar(static_cast<juce::juce_wchar>(chord.code)))return false;
    }
    if (chord.code == K::F4Key && (chord.mods & alt)) return false;
    if (isFunctionKey (chord.code)) return true;
    const bool letter = chord.code >= 'A' && chord.code <= 'Z';
    const bool digit = chord.code >= '0' && chord.code <= '9';
    if (!(letter || digit) || !(chord.mods & (alt | ctrl | command))) return false;
    // Protect ordinary native text editing.
    if ((chord.mods == ctrl || chord.mods == command) && letter
        && juce::String ("ACVXYZ").containsChar (static_cast<juce::juce_wchar> (chord.code))) return false;
    return true;
}
class Settings
{
public:
    Settings() { reset(); }
    void reset() { for (size_t i = 0; i < values.size(); ++i) values[i] = definitions[i].original; }
    Chord get (int row) const { return values[static_cast<size_t> (row)]; }
    Chord get (const char* id) const { const auto row = indexOf (id); return row >= 0 ? get (row) : Chord {}; }
    juce::String hint (const char* id) const
    {
        const auto chord = get (id);
        return chord == disabledChord ? juce::String {} : name (chord);
    }
    int assigned (Chord chord, int scope = synthScope) const
    {
        if (chord == disabledChord) return -1;
        for (size_t i = 0; i < values.size(); ++i) if (scopesOverlap(commandScope(i),scope) && values[i] == chord) return static_cast<int> (i);
        return -1;
    }
    int original (Chord chord, int scope = synthScope) const
    {
        for (size_t i = 0; i < definitions.size(); ++i)
            if (scopesOverlap(commandScope(i),scope) && definitions[i].original == chord) return static_cast<int> (i);
        return -1;
    }
    bool matches(const char* id, Chord chord) const { return chord!=disabledChord && get(id)==chord; }
    int samplerPageForPlayer(Chord chord,int scope=sidScope) const
    {
        if (chord == disabledChord || assigned(chord,scope)>=0) return -1;
        if (matches("digiPage",chord)) return 4;
#if defined(BISCOT_NATIVE_SID_PLAYER)
        if (matches("fragmentPage",chord)) return 13;
#endif
        return -1;
    }
    juce::String change (int row, Chord chord)
    {
        if (! juce::isPositiveAndBelow (row, static_cast<int> (values.size()))) return "Select a command first";
        if(retiredSeekCommand(static_cast<size_t>(row)))return "Retired command";
        if (! assignable (chord, commandScope(static_cast<size_t>(row)))) return "Reserved or unsupported shortcut";
        const int conflict = assigned (chord, commandScope(static_cast<size_t>(row)));
        if (conflict >= 0 && conflict != row)
            return "Shortcut already used by " + juce::String (definitions[static_cast<size_t> (conflict)].name);
        values[static_cast<size_t> (row)] = chord;
        return {};
    }
    static juce::File file()
    {
        #if defined(BISCOT_PORTABLE_PLAYER)
        return portableSettings().getChildFile("shortcuts.xml");
#else
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Lo-lo78").getChildFile ("Biscot1 Synth").getChildFile ("shortcuts.xml");
#endif
    }
    static Settings load (const juce::File& location = file())
    {
        Settings result;
        auto xml = juce::XmlDocument::parse (location);
        if (xml == nullptr || ! xml->hasTagName ("SHORTCUTS")) return result;
        for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
        {
            if (! child->hasTagName ("KEY")) continue;
            const int row = indexOf (child->getStringAttribute ("id").toRawUTF8());
            if (row < 0) continue;
            // Obsolete seek-speed bindings must not invalidate the remaining settings.
            if (retiredSeekCommand(static_cast<size_t>(row))) continue;
            if (! child->hasAttribute ("code") || ! child->hasAttribute ("mods")) return Settings {};
            Chord chord {child->getIntAttribute ("code"), child->getIntAttribute ("mods")};
#if defined(BISCOT_NATIVE_SID_PLAYER)
            // Migrate old default varispeed chords BEFORE validation: they are
            // no longer assignable now that the seek-speed commands are retired.
            if (!xml->hasAttribute("sidSeekKeys")) {
                const std::string_view id = definitions[static_cast<size_t>(row)].id;
                if ((id == "sidCtlVarispeedDown" && chord == Chord{K::pageDownKey, ctrl | shift}) ||
                    (id == "sidCtlVarispeedUp" && chord == Chord{K::pageUpKey, ctrl | shift}))
                    chord = disabledChord;
            }
#endif
#if defined(BISCOT_NATIVE_SID_PLAYER)
            if(!xml->hasAttribute("globalMonitorKeys")){
                const std::string_view id=definitions[size_t(row)].id;
                if((id=="sidCtlPrevFile"&&chord==Chord{K::upKey,ctrl})||(id=="sidCtlNextFile"&&chord==Chord{K::downKey,ctrl}))chord=disabledChord;
            }
            if(!xml->hasAttribute("sidMarkerKeys")&&definitions[size_t(row)].id==std::string_view("sidCtlPlaylistName")&&chord==Chord{'0',0})chord=definitions[size_t(row)].original;
            if(!xml->hasAttribute("sidWorkspaceKeys")&&definitions[size_t(row)].id==std::string_view("sidCtlRewind")&&chord==Chord{K::backspaceKey,ctrl}){
                chord=definitions[size_t(row)].original;
                for(auto* other=xml->getFirstChildElement();other;other=other->getNextElement()){
                    const int idx=indexOf(other->getStringAttribute("id").toRawUTF8());
                    if(idx>=0&&idx!=row&&scopesOverlap(commandScope(size_t(idx)),sidScope)&&other->getIntAttribute("code")==chord.code&&other->getIntAttribute("mods")==chord.mods){chord=Chord{K::backspaceKey,ctrl};break;}
                }
            }
            if(!xml->hasAttribute("sidSliceKeys")&&definitions[size_t(row)].id==std::string_view("sidCtlExport")&&chord==Chord{'W',alt})chord=definitions[size_t(row)].original;
#endif
            if(!xml->hasAttribute("sidFxSharedKeys")&&definitions[size_t(row)].id==std::string_view("sidCtlLengthMode")&&chord==Chord{'D',ctrl})chord=disabledChord;
            if(!xml->hasAttribute("sidScrubStepKeys")){
                const std::string_view id=definitions[size_t(row)].id;
                if((id=="sidCtlSeekStepDown"&&chord==Chord{K::pageDownKey,alt})||(id=="sidCtlSeekStepUp"&&chord==Chord{K::pageUpKey,alt}))chord=definitions[size_t(row)].original;
            }
            if(!xml->hasAttribute("sidFxDeleteKey")&&definitions[size_t(row)].id==std::string_view("sidCtlFxRemove")&&chord==Chord{K::deleteKey,ctrl}){
                // Migrate the old factory binding only; preserve other custom keys.
                chord=definitions[size_t(row)].original;
                for(auto* other=xml->getFirstChildElement();other;other=other->getNextElement()){
                    const int idx=indexOf(other->getStringAttribute("id").toRawUTF8());
                    if(idx>=0&&idx!=row&&scopesOverlap(commandScope(size_t(idx)),sidFxScope)&&other->getIntAttribute("code")==K::deleteKey&&other->getIntAttribute("mods")==0){chord=Chord{K::deleteKey,ctrl};break;}
                }
            }
            if(!xml->hasAttribute("sidFxKeys")){
                const std::string_view id=definitions[size_t(row)].id;
                if(id=="sidCtlPlayerFx"&&chord==Chord{'V',alt})chord=definitions[size_t(row)].original;
                if(id=="sidCtlPauseRow"&&chord==Chord{'P',alt})chord=definitions[size_t(row)].original;
            }
            if(chord==Chord{'C',alt}&&(commandScope(size_t(row))==synthScope||sidContext(commandScope(size_t(row)))))chord=disabledChord;
            // Release old custom DAW Undo/Redo assignments without resetting the rest.
            if(isHostUndoChord(chord))chord=disabledChord;
            if (! assignable (chord, commandScope(static_cast<size_t>(row)))) return Settings {};
            result.values[static_cast<size_t> (row)] = chord;
        }
#if defined(BISCOT_NATIVE_SID_PLAYER)
        if(!xml->hasAttribute("sidTrackKeys")){
            const auto idx=static_cast<size_t>(indexOf("sidCtlList"));
            bool busy=false;for(size_t i=0;i<result.values.size();++i)if(i!=idx&&playerScope(i)&&result.values[i]==Chord{'G',ctrl})busy=true;
            if(result.values[idx]==Chord{'E',ctrl}&&!busy)result.values[idx]=Chord{'G',ctrl};
        }
        // A pre-player shortcuts.xml may already use Alt+P. Preserve existing
        // assignments and leave the new command disabled rather than reset all.
        const auto sidIndex=static_cast<size_t>(indexOf("sidPlayer"));
        bool sidExplicit=false;
        for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())
            if(child->getStringAttribute("id")=="sidPlayer")sidExplicit=true;
        const auto autoIndex=static_cast<size_t>(indexOf("sidCtlAuto")), aliasIndex=static_cast<size_t>(indexOf("sidCtlAutoAlias"));
        if(!xml->hasAttribute("sidTransportKeys")&&result.values[autoIndex]==Chord{'A',ctrl|alt}&&result.values[aliasIndex]==Chord{'A',ctrl|shift}){result.values[autoIndex]=definitions[autoIndex].original;result.values[aliasIndex]=definitions[aliasIndex].original;}
        for(size_t i=0;i<result.values.size();++i)if(retiredSeekCommand(i))result.values[i]=disabledChord;
        // A newly added default must never reset an older customized player map.
        for(const auto* id:{"sidCtlTrim","sidCtlInfo","sidCtlExport","sidCtlVarispeedDown","sidCtlVarispeedUp","sidCtlScanDown","sidCtlScanUp","sidCtlSeekStepDown","sidCtlSeekStepUp","sidCtlSeekLargeDown","sidCtlSeekLargeUp","sidCtlSeekInterval","sidCtlSliceSeekInterval","sidCtlReset","sidCtlCaptureStart","sidCtlCaptureEnd","sidCtlCaptureLoop","sidCtlCapturePrev","sidCtlCaptureNext","sidCtlCaptureNearestPrev","sidCtlCaptureNearestNext","sidCtlLock","sidCtlPlaylistNew","sidCtlPlaylistNext","sidCtlPlaylistPrevious","sidCtlPlaylistClose","sidCtlChipSelector","sidCtlPlaylistSetOpen","sidCtlPlaylistSetSave","sidCtlListMoveUp","sidCtlListMoveDown","sidCtlCompare","sidCtlGridInfinite","sidCtlMap","sidCtlPlayerBack","sidCtlPlayerForward","sidCtlVolumeUp","sidCtlVolumeDown","sidCtlTheme","sidCtlSliceStart","sidCtlSliceEnd","sidCtlSliceGlobal","sidCtlSliceClear","sidCtlRewind","sidCtlJumpPosition","sidCtlMetronome","sidCtlJumpSliceStart","sidCtlJumpSliceEnd","sidCtlSplitSlice","sidCtlSliceSelectPrev","sidCtlSliceSelectNext","sidCtlSliceMerge","sidCtlSliceInfo","sidCtlDeleteSlice","sidCtlDeleteSliceContent","sidCtlSliceCopy","sidCtlSliceCut","sidCtlSlicePaste","sidCtlSliceSettingsCopy","sidCtlSliceSettingsPaste","sidCtlSliceBack","sidCtlSliceForward"}){
            const auto idx=static_cast<size_t>(indexOf(id));bool explicitKey=false;
            for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")==id)explicitKey=true;
            if(!explicitKey)for(size_t i=0;i<result.values.size();++i)if(i!=idx&&scopesOverlap(commandScope(i),commandScope(idx))&&result.values[i]==result.values[idx]){result.values[idx]=disabledChord;break;}
        }
        if(!xml->hasAttribute("sidFxKeys"))for(const auto* id:{"sidCtlFade","sidCtlPlayerFx","sidCtlPauseRow","sidCtlListMark","sidCtlListRangeUp","sidCtlListRangeDown","sidCtlListAll","sidCtlListClear","sidCtlListDelete","sidCtlPlaylistName"}){
            const auto idx=size_t(indexOf(id));for(size_t i=0;i<result.values.size();++i)if(i!=idx&&scopesOverlap(commandScope(i),commandScope(idx))&&result.values[i]==result.values[idx]){result.values[idx]=disabledChord;break;}}
        // New FX clipboard defaults and shared FX controls must not invalidate older custom maps.
        if(!xml->hasAttribute("sidFxSharedKeys"))for(const auto* id:{"sidCtlFxCopy","sidCtlFxPaste","sidCtlFxBypass","sidCtlFxDelta","sidCtlFxClearDelta"}){
            const auto idx=size_t(indexOf(id));for(size_t i=0;i<result.values.size();++i)if(i!=idx&&scopesOverlap(commandScope(i),commandScope(idx))&&result.values[idx]!=disabledChord&&result.values[i]==result.values[idx]){result.values[idx]=disabledChord;break;}}
        if(!xml->hasAttribute("sidMarkerKeys"))for(size_t row=0;row<result.values.size();++row){
            const std::string_view id=definitions[row].id;
            if(!(id.starts_with("sidCtlMarker")||id=="sidCtlPositionInfo"||id=="sidCtlRememberPosition"||id=="sidCtlPlaylistName"||(id.starts_with("sidCtlInfo")&&id!="sidCtlInfo")))continue;
            bool explicitKey=false;for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")==definitions[row].id)explicitKey=true;
            if(explicitKey&&id!="sidCtlPlaylistName")continue;
            for(size_t i=0;i<result.values.size();++i)if(i!=row&&result.values[row]!=disabledChord&&scopesOverlap(commandScope(i),commandScope(row))&&result.values[i]==result.values[row]){result.values[row]=disabledChord;break;}
        }
        if(!xml->hasAttribute("globalMonitorKeys"))for(const auto* id:{"sidCtlVolumeUp","sidCtlVolumeDown"}){
            const auto idx=size_t(indexOf(id));result.values[idx]=definitions[idx].original;
            for(size_t i=0;i<result.values.size();++i)if(i!=idx&&scopesOverlap(commandScope(i),commandScope(idx))&&result.values[i]==result.values[idx])result.values[i]=disabledChord;
        }
        if(!sidExplicit)for(size_t i=0;i<result.values.size();++i)
            if(i!=sidIndex&&commandScope(i)==synthScope&&result.values[i]==result.values[sidIndex]){result.values[sidIndex]=disabledChord;break;}
#endif
        // Preserve old custom Alt+M mappings when introducing Digi learn.
        const auto digiIndex=static_cast<size_t>(indexOf("digiLearn"));bool digiExplicit=false;
        for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")=="digiLearn")digiExplicit=true;
        if(!digiExplicit)for(size_t i=0;i<result.values.size();++i)if(i!=digiIndex&&commandScope(i)==synthScope&&result.values[i]==result.values[digiIndex]){result.values[digiIndex]=disabledChord;break;}
        // Migrate the old default Save binding without losing unrelated custom keys.
        if(!xml->hasAttribute("samplerPageKeys")){
            auto save=static_cast<size_t>(indexOf("save"));
            bool busy=false;for(size_t i=0;i<result.values.size();++i)if(i!=save&&commandScope(i)==synthScope&&result.values[i]==Chord{'S',ctrl})busy=true;
            if(result.values[save]==Chord{'S',alt}&&!busy)result.values[save]=Chord{'S',ctrl};
            else if(result.values[save]==Chord{'S',ctrl}&&busy)result.values[save]=disabledChord;
            for(const auto* id:{"digiPage","fragmentPage"}){
                const int row=indexOf(id);if(row<0)continue;const auto idx=static_cast<size_t>(row);
                for(size_t i=0;i<result.values.size();++i)if(i!=idx&&commandScope(i)==synthScope&&result.values[i]==result.values[idx]){result.values[idx]=disabledChord;break;}
            }
        }
        // F1–F12 become factory synth pages. Keep explicit user custom keys,
        // and migrate the former disabled defaults only when the new key is free.
        for(size_t row=0;row<definitions.size();++row){
            if(!std::string_view(definitions[row].id).starts_with("synthPage"))continue;
            bool explicitKey=false;for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")==definitions[row].id)explicitKey=true;
            if(explicitKey&&(xml->hasAttribute("synthFunctionPages")||result.values[row]!=disabledChord))continue;
            const auto candidate=definitions[row].original;bool used=false;
            for(size_t j=0;j<result.values.size();++j)if(j!=row&&scopesOverlap(commandScope(row),commandScope(j))&&result.values[j]==candidate){used=true;break;}
            result.values[row]=used?disabledChord:candidate;
        }
        // Validate the completed snapshot, so swapped keys load correctly.
        for (size_t i = 0; i < result.values.size(); ++i)
            for (size_t j = i + 1; j < result.values.size(); ++j)
                if (scopesOverlap(commandScope(i),commandScope(j)) && result.values[i] == result.values[j] && result.values[i] != disabledChord) return Settings {};
        return result;
    }
    bool save (const juce::File& destination = file()) const
    {
        juce::XmlElement xml ("SHORTCUTS");
        xml.setAttribute("globalMonitorKeys",1);
        xml.setAttribute("synthFunctionPages",1);
        xml.setAttribute("sidWorkspaceKeys",1);
        xml.setAttribute("sidMarkerKeys",1);
        xml.setAttribute("sidFxSharedKeys",1);
        xml.setAttribute("sidTransportKeys",1);
        xml.setAttribute("sidSeekKeys",1);
        xml.setAttribute("sidScrubStepKeys",1);
        xml.setAttribute("samplerPageKeys",1);
        xml.setAttribute("sidTrackKeys",1);
        xml.setAttribute("sidSliceKeys",1);
        xml.setAttribute("sidFxKeys",1);
        xml.setAttribute("sidFxDeleteKey",1);
        for (size_t i = 0; i < values.size(); ++i)
        {
            auto* child = xml.createNewChildElement ("KEY");
            child->setAttribute ("id", definitions[i].id);
            child->setAttribute ("code", values[i].code);
            child->setAttribute ("mods", values[i].mods);
        }
        if (destination.getParentDirectory().createDirectory().failed()) return false;
        return destination.replaceWithText (xml.toString());
    }
private:
    std::array<Chord, definitions.size()> values {};
};
}
