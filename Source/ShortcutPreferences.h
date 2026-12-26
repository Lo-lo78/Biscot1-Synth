// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PlayerPortablePaths.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <string_view>
#include <optional>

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
    Definition {"tracker", "Open Commodore 64 tracker", {'Q', alt}},
    Definition {"synthPatterns", "Open synth Pattern library", {'T', alt}},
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
#if defined(BISCOT_PORTABLE_PLAYER)
    Definition {"sidCtlOpenTracker", "SID Player: Open Commodore 64 tracker", {'Q', alt|shift}},
#endif
    Definition {"sidCtlOpen", "SID Player: Open SID", {'O', ctrl}},
    Definition {"sidCtlOpenFolder", "SID Player: Open SID Folder", {'O', ctrl|alt|shift}},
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
    Definition {"sidCtlPlaylistSetSaveCurrent", "SID Player: Save Multi Playlist", {'S', ctrl|alt}},
    Definition {"sidCtlPlaylistSetSave", "SID Player: Save Multi Playlist As", {'S', ctrl|alt|shift}},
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
    Definition {"sidCtlExport", "SID Player: Export Audio", {'E', alt | shift}},
    Definition {"sidCtlVarispeedDown", "SID Player: Decrease varispeed", disabledChord},
    Definition {"sidCtlVarispeedUp", "SID Player: Increase varispeed", disabledChord},
    Definition {"sidCtlScanDown", "SID Player: Decrease seek speed (legacy)", disabledChord},
    Definition {"sidCtlScanUp", "SID Player: Increase seek speed (legacy)", disabledChord},
    Definition {"sidCtlSeekStepDown", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekStepUp", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekLargeDown", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekLargeUp", "Retired seek step shortcut", disabledChord},
    Definition {"sidCtlSeekInterval", "SID Player: Set scrub zoom in seconds", {'V', alt}},
    Definition {"sidCtlScrubZoomIn", "SID Player: Increase scrub zoom", {'+', 0}},
    Definition {"sidCtlScrubZoomOut", "SID Player: Decrease scrub zoom", {'-', 0}},
    Definition {"sidCtlSongLoop", "SID Player: Temporary song loop", {'R', 0}},
    Definition {"sidCtlPlaylistLoop", "SID Player: Temporary playlist loop", {'R', ctrl}},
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
    Definition {"sidCtlJumpPosition", "SID Player: Position / double press to go to seconds", {'J', ctrl}},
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
    Definition {"sidCtlLock", "SID Player: Lock or unlock selected SIDs", {'L', ctrl | alt}},
    Definition {"sidCtlPlaylistNew", "SID Player: New Playlist", {'N', ctrl}},
    Definition {"sidCtlPlaylistNext", "SID Player: Next playlist", {K::tabKey, ctrl}},
    Definition {"sidCtlPlaylistPrevious", "SID Player: Previous playlist", {K::tabKey, ctrl | shift}},
    Definition {"sidCtlPlaylistClose", "SID Player: Close playlist", {K::F4Key, ctrl}},
    Definition {"sidCtlPlaylistCloseAll", "SID Player: Close all playlists", {K::F4Key, ctrl | shift}},
    Definition {"sidCtlCompare", "SID Player: Original / Compare", {K::F9Key, 0}},
    Definition {"sidCtlGridInfinite", "SID Player Grid: Infinite audition", {'M', ctrl}},
    Definition {"sidCtlMap", "Retired SID playlist MIDI mapping", disabledChord},
    Definition {"sidCtlPage1", "SID Player F1: Chip and transport", {K::F1Key, 0}},
    Definition {"sidCtlPage2", "SID Player F2: Operator / FM Voice", {K::F2Key, 0}},
    Definition {"sidCtlPage3", "SID Player F3: Effects", {K::F3Key, 0}},
    Definition {"sidCtlPage4", "SID Player F4: Master", {K::F4Key, 0}},
    Definition {"sidCtlPage5", "Retired SID section: Digi", {}},
    Definition {"sidCtlPage6", "Retired SID section: Filter", {}},
    Definition {"sidCtlPage7", "Retired SID section: Effects", {}},
    Definition {"sidCtlPage8", "Retired SID section: Master", {}},
    Definition {"sidCtlChipSelector", "Sound chip selector / next operator (F2) / next chip (F4)", {'H', alt}},
    Definition {"sidCtlVoicePrevious", "Previous operator or FM voice (F2) / previous chip (F4)", {'H', alt | shift}},
    Definition {"sidCtlChipNext", "Next SID chip, first operator (F2) / next chip (F4)", {'H', ctrl | alt}},
    Definition {"sidCtlChipPrevious", "Previous SID chip, first operator (F2) / previous chip (F4)", {'H', ctrl | alt | shift}},
    Definition {"sidCtlPagePrevious", "SID Player: Previous section", {K::leftKey, alt | shift}},
    Definition {"sidCtlPageNext", "SID Player: Next section", {K::rightKey, alt | shift}},
    Definition {"sidCtlPlayerBack", "SID Player List / Controls: Seek backward", {K::leftKey, 0}},
    Definition {"sidCtlPlayerForward", "SID Player List / Controls: Seek forward", {K::rightKey, 0}},
    Definition {"sidCtlVolumeUp", "SID Player: Output Volume up", {K::upKey, ctrl}},
    Definition {"sidCtlVolumeDown", "SID Player: Output Volume down", {K::downKey, ctrl}},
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
    Definition {"trackerPageOrder", "C64 Tracker: Song order", {K::F3Key, 0}},
    Definition {"trackerPagePlaybackMode", "C64 Tracker: Pattern / Song playback", {'P', alt}},
    Definition {"patSave", "Tracker Pattern: Save instrument preset", {'S', ctrl}},
    Definition {"patOpen", "Tracker Pattern: Open C64 project / tracker library", {'O', ctrl}},
    Definition {"patSavePatternFile", "Tracker Pattern: Export Pattern file", {'S', ctrl|alt|shift}},
    Definition {"patSavePreset", "Tracker Pattern: Open SID Fragments (C64) / Save synth preset", {'S', alt}},
    Definition {"songSave", "Tracker Song: Save current Song", {'S', ctrl}},
    Definition {"songSaveAll", "Tracker Song: Open SID Fragments (C64) / Save all Songs", {'S', alt}},
    Definition {"songOpen", "Tracker Song: Open C64 project / tracker library", {'O', ctrl}},
    Definition {"patKeyClose", "Tracker Pattern: Close tracker / picker", {K::escapeKey, 0}},
    Definition {"patKeyExit", "Tracker Pattern: Exit tracker", {'Q', alt}},
    Definition {"patKeyAbout", "Tracker Pattern: About", {'A', alt}},
    Definition {"patKeyMonitor", "Tracker Pattern: C64 monitor", {'T', ctrl}},
    Definition {"patKeyMonitorAlias", "Tracker Pattern: C64 monitor (alternate)", {'T', alt}},
    Definition {"patKeyChip", "Tracker Pattern: Switch SID chip", {'H', alt}},
    Definition {"patKeyScrubBack", "Tracker Pattern: C64 scrub backwards", {K::leftKey, ctrl|alt}},
    Definition {"patKeyScrubForward", "Tracker Pattern: C64 scrub forwards", {K::rightKey, ctrl|alt}},
    Definition {"patKeyRewind", "Tracker Pattern: C64 rewind", {K::spaceKey, ctrl|alt}},
    Definition {"patKeyScrubInterval", "Tracker Pattern: C64 scrub interval", {'V', alt}},
    Definition {"patKeyPlay", "Tracker Pattern: Play / Stop", {K::spaceKey, 0}},
    Definition {"patKeyPause", "Tracker Pattern: Play / Pause", {K::spaceKey, ctrl}},
    Definition {"patKeyPosition", "Tracker Pattern: Announce position", {K::tabKey, 0}},
    Definition {"patKeyGoSlot", "Tracker Pattern: Go to slot", {K::returnKey, ctrl}},
    Definition {"patKeyGoStep", "Tracker Pattern: Go to step", {'J', ctrl}},
    Definition {"patKeyRegionUp", "Tracker Table: Length / MIDI region", {'1', ctrl}},
    Definition {"patKeyRegionDown", "Tracker Table: Steps region", {'2', ctrl}},
    Definition {"patKeyRegionRepeat", "Tracker Table: Repeat / Speed region", {'3', ctrl}},
    Definition {"patKeySlotPrev", "Tracker Table: Previous slot", {K::upKey, ctrl}},
    Definition {"patKeySlotNext", "Tracker Table: Next slot", {K::downKey, ctrl}},
    Definition {"patKeyUndo", "Tracker Pattern: Undo tracker edit", {'Z', ctrl}},
    Definition {"patKeyRedo", "Tracker Pattern: Redo tracker edit", {'Z', ctrl|shift}},
    Definition {"patKeyCopy", "Tracker Pattern: Copy selection / parameter", {'C', ctrl}},
    Definition {"patKeyCut", "Tracker Pattern: Cut selection / parameter", {'X', ctrl}},
    Definition {"patKeyPaste", "Tracker Pattern: Paste clipboard", {'V', ctrl}},
    Definition {"patKeyCopyWhole", "Tracker Pattern: Copy entire Pattern", {'C', ctrl|alt|shift}},
    Definition {"patKeyClearWhole", "Tracker Pattern: Initialize entire Pattern", {K::deleteKey, ctrl|alt|shift}},
    Definition {"patKeyClearLane", "Tracker Pattern: Clear current section", {K::deleteKey, ctrl|shift}},
    Definition {"patKeyClearStep", "Tracker Pattern: Clear current step", {K::deleteKey, ctrl}},
    Definition {"patKeyDelete", "Tracker Pattern: Delete selection / parameter", {K::deleteKey, 0}},
    Definition {"patKeyReset", "Tracker Pattern: Reset value", {K::backspaceKey, 0}},
    Definition {"patKeySelectUp", "Tracker Pattern: Extend selection up", {K::upKey, shift}},
    Definition {"patKeySelectDown", "Tracker Pattern: Extend selection down", {K::downKey, shift}},
    Definition {"patKeySelectPageUp", "Tracker Pattern: Extend selection page up", {K::pageUpKey, shift}},
    Definition {"patKeySelectPageDown", "Tracker Pattern: Extend selection page down", {K::pageDownKey, shift}},
    Definition {"patKeyReorderLeft", "Tracker Pattern: Move parameter left", {K::leftKey, ctrl}},
    Definition {"patKeyReorderRight", "Tracker Pattern: Move parameter right", {K::rightKey, ctrl}},
    Definition {"patKeyEdit", "Tracker Pattern: Edit value", {'E', alt}},
    Definition {"patKeyValueUp", "Tracker Pattern: Increase value", {K::upKey, alt}},
    Definition {"patKeyValueDown", "Tracker Pattern: Decrease value", {K::downKey, alt}},
    Definition {"patKeyValuePageUp", "Tracker Pattern: Increase value (large)", {K::pageUpKey, alt}},
    Definition {"patKeyValuePageDown", "Tracker Pattern: Decrease value (large)", {K::pageDownKey, alt}},
    Definition {"patKeyValueMax", "Tracker Pattern: Maximum value", {K::homeKey, alt}},
    Definition {"patKeyValueMin", "Tracker Pattern: Minimum value", {K::endKey, alt}},
    Definition {"patKeyTempoUp", "Tracker: Next native BPM", {K::upKey, ctrl|alt|shift}},
    Definition {"patKeyTempoDown", "Tracker: Previous native BPM", {K::downKey, ctrl|alt|shift}},
    Definition {"patKeyProjectProperties", "Tracker: Project properties", {'P', ctrl|alt|shift}},
    Definition {"patKeyFrameEditor", "Tracker Table: Frame editor", {K::returnKey, ctrl|alt}},
    Definition {"patKeyEnter", "Tracker Pattern: Edit value / insert in picker", {K::returnKey, 0}},
    Definition {"patKeyAddParameter", "Tracker: Add parameter", {K::returnKey, alt}},
    Definition {"patKeyInsertKeep", "Tracker Pattern: Insert parameter and stay in picker", {K::returnKey, ctrl|shift}},
    Definition {"patKeyUp", "Tracker Pattern: Previous row / picker item", {K::upKey, 0}},
    Definition {"patKeyDown", "Tracker Pattern: Next row / picker item", {K::downKey, 0}},
    Definition {"patKeyLeft", "Tracker Pattern: Previous cell", {K::leftKey, 0}},
    Definition {"patKeyRight", "Tracker Pattern: Next cell", {K::rightKey, 0}},
    Definition {"patKeyPageUp", "Tracker Pattern: Previous page", {K::pageUpKey, 0}},
    Definition {"patKeyPageDown", "Tracker Pattern: Next page", {K::pageDownKey, 0}},
    Definition {"patKeyHome", "Tracker Pattern: First item in region", {K::homeKey, 0}},
    Definition {"patKeyEnd", "Tracker Pattern: Last item in region", {K::endKey, 0}},
    Definition {"patKeyPickerFirst", "Tracker Pattern: First picker parameter", {K::homeKey, ctrl}},
    Definition {"patKeyPickerLast", "Tracker Pattern: Last picker parameter", {K::endKey, ctrl}},
    Definition {"patKeySection1", "Tracker Pattern: Section 1", {'1', 0}},
    Definition {"patKeySection2", "Tracker Pattern: Section 2", {'2', 0}},
    Definition {"patKeySection3", "Tracker Pattern: Section 3", {'3', 0}},
    Definition {"patKeyCopyPattern", "Tracker Pattern: Copy entire Pattern across slots", {'C', ctrl|shift}},
    Definition {"patKeyPastePattern", "Tracker Pattern: Paste entire Pattern", {'V', ctrl|shift}},
    Definition {"patKeySamePrev", "Tracker Pattern: Previous step with same parameter", {K::pageUpKey, ctrl}},
    Definition {"patKeySameNext", "Tracker Pattern: Next step with same parameter", {K::pageDownKey, ctrl}},
    Definition {"patKeyNonemptyPrev", "Tracker Pattern: Previous nonempty step", {K::upKey, ctrl|alt}},
    Definition {"patKeyNonemptyNext", "Tracker Pattern: Next nonempty step", {K::downKey, ctrl|alt}},
    Definition {"patKeyJumpLess", "Tracker Pattern: Decrease value increment", {K::leftKey, alt}},
    Definition {"patKeyJumpMore", "Tracker Pattern: Increase value increment", {K::rightKey, alt}},
    Definition {"patKeyNextSection", "Tracker Pattern: Next picker section", {K::tabKey, ctrl}},
    Definition {"patKeyPrevSection", "Tracker Pattern: Previous picker section", {K::tabKey, ctrl|shift}},
    Definition {"patKeyLength", "Tracker Pattern: Edit Length", {'L', 0}},
    Definition {"patKeyMidi", "Tracker Pattern: Edit MIDI Note", {'M', 0}},
    Definition {"patKeyRecord", "Tracker Pattern: Edit step recording", {'S', 0}},
    Definition {"patKeyRelease", "Tracker Pattern: Edit release arpeggio", {'R', 0}},
    Definition {"patKeyRepeat", "Tracker Pattern: Edit Pattern Repeat", {'P', 0}},
    Definition {"patKeySpeed", "Tracker Pattern: Edit next Speed", {'D', 0}},
    Definition {"patKeySpeedPrev", "Tracker Pattern: Edit previous Speed", {'D', shift}},
    Definition {"patKeyTranspose", "Tracker Pattern: Edit next Transpose", {'T', 0}},
    Definition {"patKeyTransposePrev", "Tracker Pattern: Edit previous Transpose", {'T', shift}},
    Definition {"songKeyClose", "Tracker Song: Close tracker / picker", {K::escapeKey, 0}},
    Definition {"songKeyExit", "Tracker Song: Exit tracker", {'Q', alt}},
    Definition {"songKeyAbout", "Tracker Song: About", {'A', alt}},
    Definition {"songKeyMonitor", "Tracker Song: C64 monitor", {'T', ctrl}},
    Definition {"songKeyMonitorAlias", "Tracker Song: C64 monitor (alternate)", {'T', alt}},
    Definition {"songKeyChip", "Tracker Song: Switch SID chip", {'H', alt}},
    Definition {"songKeyScrubBack", "Tracker Song: C64 scrub backwards", {K::leftKey, ctrl|alt}},
    Definition {"songKeyScrubForward", "Tracker Song: C64 scrub forwards", {K::rightKey, ctrl|alt}},
    Definition {"songKeyRewind", "Tracker Song: C64 rewind", {K::spaceKey, ctrl|alt}},
    Definition {"songKeyScrubInterval", "Tracker Song: C64 scrub interval", {'V', alt}},
    Definition {"songKeyPlay", "Tracker Song: Play / Stop", {K::spaceKey, 0}},
    Definition {"songKeyPause", "Tracker Song: Play / Pause", {K::spaceKey, ctrl}},
    Definition {"songKeyPosition", "Tracker Song: Announce position", {K::tabKey, 0}},
    Definition {"songKeyGoSlot", "Tracker Song: Go to slot", {K::returnKey, ctrl}},
    Definition {"songKeyGoStep", "Tracker Song: Go to step", {'J', ctrl}},
    Definition {"songKeyNonemptyPrev", "Tracker Pattern: Previous nonempty step", {K::upKey, ctrl|alt}},
    Definition {"songKeyNonemptyNext", "Tracker Pattern: Next nonempty step", {K::downKey, ctrl|alt}},
    Definition {"songKeyRegionUp", "Tracker Pattern: Length / MIDI region", {'1', ctrl}},
    Definition {"songKeyRegionDown", "Tracker Pattern: Steps region", {'2', ctrl}},
    Definition {"songKeyRegionRepeat", "Tracker Pattern: Repeat / Speed region", {'3', ctrl}},
    Definition {"songKeySlotPrev", "Tracker Pattern: Previous slot", {K::upKey, ctrl}},
    Definition {"songKeySlotNext", "Tracker Pattern: Next slot", {K::downKey, ctrl}},
    Definition {"songKeyUndo", "Tracker Song: Undo tracker edit", {'Z', ctrl}},
    Definition {"songKeyRedo", "Tracker Song: Redo tracker edit", {'Z', ctrl|shift}},
    Definition {"songKeyCopy", "Tracker Song: Copy selection / parameter", {'C', ctrl}},
    Definition {"songKeyCut", "Tracker Song: Cut selection / parameter", {'X', ctrl}},
    Definition {"songKeyPaste", "Tracker Song: Paste clipboard", {'V', ctrl}},
    Definition {"songKeyCopyWhole", "Tracker Song: Copy entire Song", {'C', ctrl|alt|shift}},
    Definition {"songKeyClearWhole", "Tracker Song: Initialize entire Song", {K::deleteKey, ctrl|alt|shift}},
    Definition {"songKeyClearLane", "Tracker Song: Clear current section", {K::deleteKey, ctrl|shift}},
    Definition {"songKeyClearStep", "Tracker Song: Clear current step", {K::deleteKey, ctrl}},
    Definition {"songKeyDelete", "Tracker Song: Delete selection / parameter", {K::deleteKey, 0}},
    Definition {"songKeyReset", "Tracker Song: Reset value", {K::backspaceKey, 0}},
    Definition {"songKeySelectUp", "Tracker Song: Extend selection up", {K::upKey, shift}},
    Definition {"songKeySelectDown", "Tracker Song: Extend selection down", {K::downKey, shift}},
    Definition {"songKeySelectPageUp", "Tracker Song: Extend selection page up", {K::pageUpKey, shift}},
    Definition {"songKeySelectPageDown", "Tracker Song: Extend selection page down", {K::pageDownKey, shift}},
    Definition {"songKeyReorderLeft", "Tracker Song: Move parameter left", {K::leftKey, ctrl}},
    Definition {"songKeyReorderRight", "Tracker Song: Move parameter right", {K::rightKey, ctrl}},
    Definition {"songKeyEdit", "Tracker Song: Edit value", {'E', alt}},
    Definition {"songKeyJumpLess", "Tracker Song: Decrease value increment", {K::leftKey, alt}},
    Definition {"songKeyJumpMore", "Tracker Song: Increase value increment", {K::rightKey, alt}},
    Definition {"songKeyValueUp", "Tracker Song: Increase value", {K::upKey, alt}},
    Definition {"songKeyValueDown", "Tracker Song: Decrease value", {K::downKey, alt}},
    Definition {"songKeyValuePageUp", "Tracker Song: Increase value (large)", {K::pageUpKey, alt}},
    Definition {"songKeyValuePageDown", "Tracker Song: Decrease value (large)", {K::pageDownKey, alt}},
    Definition {"songKeyValueMax", "Tracker Song: Maximum value", {K::homeKey, alt}},
    Definition {"songKeyValueMin", "Tracker Song: Minimum value", {K::endKey, alt}},
    Definition {"songKeyTempoUp", "Tracker: Next native BPM", {K::upKey, ctrl|alt|shift}},
    Definition {"songKeyTempoDown", "Tracker: Previous native BPM", {K::downKey, ctrl|alt|shift}},
    Definition {"songKeyProjectProperties", "Tracker: Project properties", {'P', ctrl|alt|shift}},
    Definition {"songKeyEnter", "Tracker Song: Edit value / insert in picker", {K::returnKey, 0}},
    Definition {"songKeyAddParameter", "Tracker: Add parameter", {K::returnKey, alt}},
    Definition {"songKeyInsertKeep", "Tracker Song: Insert parameter and stay in picker", {K::returnKey, ctrl|shift}},
    Definition {"songKeyUp", "Tracker Song: Previous row / picker item", {K::upKey, 0}},
    Definition {"songKeyDown", "Tracker Song: Next row / picker item", {K::downKey, 0}},
    Definition {"songKeyLeft", "Tracker Song: Previous cell", {K::leftKey, 0}},
    Definition {"songKeyRight", "Tracker Song: Next cell", {K::rightKey, 0}},
    Definition {"songKeyPageUp", "Tracker Song: Previous page", {K::pageUpKey, 0}},
    Definition {"songKeyPageDown", "Tracker Song: Next page", {K::pageDownKey, 0}},
    Definition {"songKeyHome", "Tracker Song: First item in region", {K::homeKey, 0}},
    Definition {"songKeyEnd", "Tracker Song: Last item in region", {K::endKey, 0}},
    Definition {"songKeyPickerFirst", "Tracker Song: First picker parameter", {K::homeKey, ctrl}},
    Definition {"songKeyPickerLast", "Tracker Song: Last picker parameter", {K::endKey, ctrl}},
    Definition {"songKeySection1", "Tracker Song: Section 1", {'1', 0}},
    Definition {"songKeySection2", "Tracker Song: Section 2", {'2', 0}},
    Definition {"songKeySection3", "Tracker Song: Section 3", {'3', 0}},
    Definition {"songKeyPasteWhole", "Tracker Song: Paste entire Song", {'V', ctrl|shift}},
    Definition {"songKeyExport", "Tracker Song: Export SID / PRG", {K::returnKey, shift}},
    Definition {"songKeyRename", "Tracker Song: Rename Song", {'R', ctrl}},
    Definition {"songKeySection4", "Tracker Song: Song End / Global", {'4', 0}},
    Definition {"songKeyLength", "Tracker Song: Edit Length", {'L', 0}},
    Definition {"songKeyMidi", "Tracker Song: Edit MIDI Note", {'M', shift}},
    Definition {"songKeyRepeat", "Tracker Song: Edit lane Repeat", {'P', 0}},
    Definition {"songKeyRepeatAlias", "Tracker Pattern: Repeat (alias R)", {'R', 0}},
    Definition {"songKeySpeed", "Tracker Song: Edit Speed", {'D', 0}},
    Definition {"songKeySpeedAlias", "Tracker Song: Edit Speed (alternate)", {'S', shift}},
    Definition {"songKeyMute", "Tracker Song: Toggle lane mute", {'M', 0}},
    Definition {"songKeySolo", "Tracker Song: Toggle lane solo", {'S', 0}},
    Definition {"songKeyVolumeUp", "Tracker Song: Increase lane volume", {'+', 0}},
    Definition {"songKeyVolumeDown", "Tracker Song: Decrease lane volume", {'-', 0}},
};
inline Chord fromKey (const K& key)
{
    int code = key.getKeyCode();
    // JUCE's Windows key code can be uppercase for accented OEM keys.
    if(code==0xcc||key.getTextCharacter()==0xec)code=0xec;
    if(key.getTextCharacter()==0x27)code=0x27;
    int mods = key.getModifiers().getRawFlags() & modifierMask;
    if((mods&~shift)==0){if(key.getTextCharacter()=='+'||code==K::numberPadAdd){code='+';mods=0;}else if(key.getTextCharacter()=='-'||code==K::numberPadSubtract){code='-';mods=0;}}
    // Native Windows windows may report the clipboard control character as
    // the key code. Normalize plain and shifted clipboard chords without
    // changing their modifier identity.
    if(mods==ctrl||mods==(ctrl|shift)){
        if(code==3||(code==0&&key.getTextCharacter()==3))code='C';
        if(code==22||(code==0&&key.getTextCharacter()==22))code='V';
        if(code==24||(code==0&&key.getTextCharacter()==24))code='X';
        if(code==18||(code==0&&key.getTextCharacter()==18))code='R';
    }
    if (!(code >= K::F1Key && code <= K::F12Key) && code >= 'a' && code <= 'z') code -= 'a' - 'A';
    return {code, mods};
}
// These Windows Undo/Redo chords belong to the DAW outside tracker scopes.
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
    if(id=="sidCtlVoicePrevious"||id=="sidCtlChipNext"||id=="sidCtlChipPrevious"||id=="sidCtlSliceClear"||id=="sidCtlGridInfinite"||id=="sidCtlBack"||id=="sidCtlForward"||id=="sidCtlPrevFile"||id=="sidCtlNextFile")return sidGridScope;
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
inline bool retiredSeekCommand(size_t row){const std::string_view id=definitions[row].id;return id=="sidCtlPage5"||id=="sidCtlPage6"||id=="sidCtlPage7"||id=="sidCtlPage8"||id=="sidCtlScanDown"||id=="sidCtlScanUp"||id=="sidCtlMap"||id=="sidCtlTrim"||id=="sidCtlSeekStepDown"||id=="sidCtlSeekStepUp"||id=="sidCtlSeekLargeDown"||id=="sidCtlSeekLargeUp";}
inline int editorGroup(size_t row) { if(retiredSeekCommand(row))return -1;const auto scope=commandScope(row);return trackerScope(scope)?1:sidContext(scope)?2:0; }
inline bool playerScope(size_t row) { return sidContext(commandScope(row)); }
inline bool isFunctionKey (int code) { return code >= K::F1Key && code <= K::F12Key; }
inline bool assignable (Chord chord, int scope=synthScope)
{
    if (chord == disabledChord) return true;
    if (isHostUndoChord(chord)) return scope==patternScope||scope==songScope;
    // Preserve a legacy/custom rewind assignment if the new key is already taken.
    if(sidContext(scope)&&chord==Chord{K::backspaceKey,ctrl})return true;
    if ((chord.mods & ~modifierMask) != 0) return false;
    if(chord.code=='C'&&chord.mods==alt&&(scope==synthScope||sidContext(scope)))return false;
    // The existing command defaults are valid, including the few reserved navigation chords.
    for (size_t i=0;i<definitions.size();++i) if ((commandScope(i)==scope || (sidContext(commandScope(i))&&sidContext(scope))) && chord == definitions[i].original) return true;
    if(sidContext(scope) && chord.code=='E'&&chord.mods==alt) return false;
    if(trackerScope(scope)){
        if(chord.code==K::F4Key&&(chord.mods&alt))return false;
        if(isFunctionKey(chord.code))return true;
        const bool nav=chord.code==K::upKey||chord.code==K::downKey||chord.code==K::leftKey||chord.code==K::rightKey||chord.code==K::homeKey||chord.code==K::endKey||chord.code==K::pageUpKey||chord.code==K::pageDownKey||chord.code==K::returnKey||chord.code==K::escapeKey||chord.code==K::tabKey||chord.code==K::spaceKey||chord.code==K::deleteKey||chord.code==K::backspaceKey;
        if(nav)return true;
        return chord.code>=32&&chord.code<=126&&(chord.mods&(alt|ctrl|shift|command));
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
    void reset() {
        for (size_t i = 0; i < values.size(); ++i) values[i] = definitions[i].original;
        // Keep the stable action for the File menu and optional custom keys,
        // but do not assign Shift+Enter to native export by default.
        if(const auto row=indexOf("songKeyExport");row>=0)values[size_t(row)]=disabledChord;
    }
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
    static Settings load (const juce::File& location = file(),bool* valid=nullptr)
    {
        if(valid)*valid=false;Settings result;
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
            if(!xml->hasAttribute("trackerMenuExport84")&&std::string_view(definitions[size_t(row)].id)=="songKeyExport"&&chord==Chord{K::returnKey,shift})chord=disabledChord;
            if(!xml->hasAttribute("trackerRegion84")){
                const auto id=std::string_view(definitions[size_t(row)].id);
                for(const auto prefix:{std::string_view("patKey"),std::string_view("songKey")}){
                    if(!id.starts_with(prefix))continue;const auto tail=id.substr(prefix.size());
                    const bool migrated=(tail=="RegionUp"&&chord==Chord{K::upKey,ctrl})||(tail=="RegionDown"&&chord==Chord{K::downKey,ctrl})||
                        (tail=="SlotPrev"&&chord==Chord{K::upKey,ctrl|shift})||(tail=="SlotNext"&&chord==Chord{K::downKey,ctrl|shift})||
                        (prefix=="patKey"&&((tail=="SamePrev"&&chord==Chord{K::upKey,ctrl|alt})||(tail=="SameNext"&&chord==Chord{K::downKey,ctrl|alt})||
                        (tail=="NonemptyPrev"&&chord==Chord{K::pageUpKey,ctrl})||(tail=="NonemptyNext"&&chord==Chord{K::pageDownKey,ctrl})));
                    if(migrated)chord=definitions[size_t(row)].original;
                }
            }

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
            // Keep DAW Undo/Redo reserved outside the tracker and migrate old tracker defaults.
            const auto scope=commandScope(size_t(row));
            if(!xml->hasAttribute("trackerEnterKeys")&&(scope==patternScope||scope==songScope)){
                const std::string_view id=definitions[size_t(row)].id;
                if((id=="patKeyGoSlot"||id=="songKeyGoSlot")&&chord==Chord{K::returnKey,alt})chord={K::returnKey,ctrl};
                if((id=="patKeyInsertKeep"||id=="songKeyInsertKeep")&&chord==Chord{K::returnKey,ctrl})chord={K::returnKey,ctrl|shift};
            }
            if(!xml->hasAttribute("trackerContextUndo")&&(scope==patternScope||scope==songScope)){
                const std::string_view commandId=definitions[size_t(row)].id;
                if((commandId=="patKeyUndo"||commandId=="songKeyUndo")&&chord==Chord{'Z',ctrl|alt})chord={'Z',ctrl};
                if((commandId=="patKeyRedo"||commandId=="songKeyRedo")&&chord==Chord{'Z',ctrl|alt|shift})chord={'Z',ctrl|shift};
            }
            if(isHostUndoChord(chord)&&scope!=patternScope&&scope!=songScope)chord=disabledChord;
            if (! assignable (chord, commandScope(static_cast<size_t>(row)))) return Settings {};
            result.values[static_cast<size_t> (row)] = chord;
        }
#if defined(BISCOT_NATIVE_SID_PLAYER)
        if(!xml->hasAttribute("sidExportEKey")){
            const auto idx=size_t(indexOf("sidCtlExport"));
            if(result.values[idx]==Chord{'W',alt|shift}){
                bool busy=false;for(size_t i=0;i<result.values.size();++i)
                    if(i!=idx&&scopesOverlap(commandScope(i),commandScope(idx))&&result.values[i]==Chord{'E',alt|shift})busy=true;
                if(!busy)result.values[idx]=definitions[idx].original;
            }
        }
#endif
        if(!xml->hasAttribute("trackerMix85")){
            for(const auto& pair:std::array<std::array<const char*,2>,2>{{{{"songKeyMidi","songKeyMute"}},{{"songKeySpeedAlias","songKeySolo"}}}}){
                const auto a=size_t(indexOf(pair[0])),b=size_t(indexOf(pair[1]));const auto key=definitions[a].original.code;
                if(result.values[a]==Chord{key,0}&&result.values[b]==Chord{key,shift})std::swap(result.values[a],result.values[b]);
            }
        }
#if defined(BISCOT_NATIVE_SID_PLAYER)
        if(!xml->hasAttribute("sidMultiSaveKeys")){
            auto lock=size_t(indexOf("sidCtlLock")), save=size_t(indexOf("sidCtlPlaylistSetSaveCurrent"));
            if(result.values[lock]==Chord{'S',ctrl|alt}){
                bool busy=false;for(size_t i=0;i<result.values.size();++i)if(i!=lock&&scopesOverlap(commandScope(i),commandScope(lock))&&result.values[i]==Chord{'L',ctrl|alt})busy=true;
                if(!busy)result.values[lock]=Chord{'L',ctrl|alt};
            }
            for(size_t i=0;i<result.values.size();++i)if(i!=save&&scopesOverlap(commandScope(i),commandScope(save))&&result.values[i]==result.values[save])result.values[save]=disabledChord;
        }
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
        for(const auto* id:{"sidCtlTrim","sidCtlInfo","sidCtlExport","sidCtlVarispeedDown","sidCtlVarispeedUp","sidCtlScanDown","sidCtlScanUp","sidCtlSeekStepDown","sidCtlSeekStepUp","sidCtlSeekLargeDown","sidCtlSeekLargeUp","sidCtlSeekInterval","sidCtlScrubZoomIn","sidCtlScrubZoomOut","sidCtlSongLoop","sidCtlPlaylistLoop","sidCtlSliceSeekInterval","sidCtlReset","sidCtlCaptureStart","sidCtlCaptureEnd","sidCtlCaptureLoop","sidCtlCapturePrev","sidCtlCaptureNext","sidCtlCaptureNearestPrev","sidCtlCaptureNearestNext","sidCtlLock","sidCtlPlaylistNew","sidCtlPlaylistNext","sidCtlPlaylistPrevious","sidCtlPlaylistClose","sidCtlPlaylistCloseAll","sidCtlChipSelector","sidCtlVoicePrevious","sidCtlChipNext","sidCtlChipPrevious","sidCtlPlaylistSetOpen","sidCtlPlaylistSetSave","sidCtlListMoveUp","sidCtlListMoveDown","sidCtlCompare","sidCtlGridInfinite","sidCtlMap","sidCtlPlayerBack","sidCtlPlayerForward","sidCtlVolumeUp","sidCtlVolumeDown","sidCtlTheme","sidCtlSliceStart","sidCtlSliceEnd","sidCtlSliceGlobal","sidCtlSliceClear","sidCtlRewind","sidCtlJumpPosition","sidCtlMetronome","sidCtlJumpSliceStart","sidCtlJumpSliceEnd","sidCtlSplitSlice","sidCtlSliceSelectPrev","sidCtlSliceSelectNext","sidCtlSliceMerge","sidCtlSliceInfo","sidCtlDeleteSlice","sidCtlDeleteSliceContent","sidCtlSliceCopy","sidCtlSliceCut","sidCtlSlicePaste","sidCtlSliceSettingsCopy","sidCtlSliceSettingsPaste","sidCtlSliceBack","sidCtlSliceForward"}){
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
        for(const auto* id:{"patKeyFrameEditor","patKeyTempoUp","patKeyTempoDown","patKeyProjectProperties","songKeyTempoUp","songKeyTempoDown","songKeyProjectProperties"}){
            const auto idx=size_t(indexOf(id));bool explicitKey=false;
            for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")==id)explicitKey=true;
            if(!explicitKey)for(size_t i=0;i<result.values.size();++i)if(i!=idx&&scopesOverlap(commandScope(i),commandScope(idx))&&result.values[idx]!=disabledChord&&result.values[i]==result.values[idx]){result.values[idx]=disabledChord;break;}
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
        // A newly exposed tracker key must not overwrite an existing user assignment.
        for(size_t row=0;row<definitions.size();++row){
            const std::string_view id=definitions[row].id;if(!id.starts_with("patKey")&&!id.starts_with("songKey"))continue;
            bool explicitKey=false;for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")==definitions[row].id)explicitKey=true;
            if(explicitKey)continue;
            for(size_t i=0;i<result.values.size();++i)if(i!=row&&result.values[row]!=disabledChord&&scopesOverlap(commandScope(i),commandScope(row))&&result.values[row]==result.values[i]){result.values[row]=disabledChord;break;}
        }
#if defined(BISCOT_PORTABLE_PLAYER)
        {const auto row=size_t(indexOf("sidCtlOpenTracker"));bool explicitKey=false;
         for(auto* child=xml->getFirstChildElement();child;child=child->getNextElement())if(child->getStringAttribute("id")=="sidCtlOpenTracker")explicitKey=true;
         if(!explicitKey)for(size_t i=0;i<result.values.size();++i)if(i!=row&&scopesOverlap(commandScope(i),commandScope(row))&&result.values[i]==result.values[row]){result.values[row]=disabledChord;break;}}
#endif
        if(!xml->hasAttribute("trackerRegion84"))for(size_t row=0;row<definitions.size();++row){
            const auto id=std::string_view(definitions[row].id);
            if(!(id.starts_with("patKey")||id.starts_with("songKey"))||result.values[row]!=definitions[row].original)continue;
            if(id.find("Region")==std::string_view::npos&&id.find("Slot")==std::string_view::npos&&id.find("Nonempty")==std::string_view::npos&&id.find("Same")==std::string_view::npos)continue;
            for(size_t j=0;j<definitions.size();++j)if(j!=row&&scopesOverlap(commandScope(j),commandScope(row))&&result.values[j]==result.values[row]&&result.values[j]!=definitions[j].original){result.values[row]=disabledChord;break;}
        }
        // Validate the completed snapshot, so swapped keys load correctly.
        for (size_t i = 0; i < result.values.size(); ++i)
            for (size_t j = i + 1; j < result.values.size(); ++j)
                if (scopesOverlap(commandScope(i),commandScope(j)) && result.values[i] == result.values[j] && result.values[i] != disabledChord) return Settings {};
        if(valid)*valid=true;return result;
    }
    bool save (const juce::File& destination = file()) const
    {
        juce::XmlElement xml ("SHORTCUTS");
        xml.setAttribute("trackerMenuExport84",1);xml.setAttribute("trackerRegion84",1);xml.setAttribute("trackerContextUndo",1);xml.setAttribute("trackerEnterKeys",1);
        xml.setAttribute("trackerMix85",1);
        xml.setAttribute("globalMonitorKeys",1);
        xml.setAttribute("synthFunctionPages",1);
        xml.setAttribute("sidWorkspaceKeys",1);
        xml.setAttribute("sidMarkerKeys",1);
        xml.setAttribute("sidFxSharedKeys",1);
        xml.setAttribute("sidTransportKeys",1);
        xml.setAttribute("sidSeekKeys",1);
        xml.setAttribute("sidScrubStepKeys",1);
        xml.setAttribute("samplerPageKeys",1);
        xml.setAttribute("sidTrackKeys",1);xml.setAttribute("sidMultiSaveKeys",1);
        xml.setAttribute("sidSliceKeys",1);
        xml.setAttribute("sidExportEKey",1);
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
// Translate the configured chord into the stable factory action. A removed
// factory chord is consumed, so it cannot fall through to a hard-coded action.
inline std::optional<K> trackerActionKey(const Settings& settings,const K& input,int scope,bool picker){
 auto chord=fromKey(input);
 if(chord.mods&ctrl){const auto text=input.getTextCharacter();if((chord.code==3||chord.code==10||chord.code==18||chord.code==22||chord.code==24||chord.code==26)&&text==chord.code)chord.code='A'+chord.code-1;}
 const bool search=picker&&(chord.mods==0||chord.mods==shift)&&((chord.code>='A'&&chord.code<='Z')||(chord.code>='0'&&chord.code<='9'));
 if(search)return input;
 if(const int assigned=settings.assigned(chord,scope);assigned>=0)return toKey(definitions[size_t(assigned)].original);
 if(settings.original(chord,scope)>=0)return std::nullopt;
 return input;
}
}
