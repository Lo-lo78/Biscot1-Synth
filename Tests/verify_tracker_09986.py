"""Structural shortcut and focus wiring shared by VST3 and Portable."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
read = lambda path: (root / path).read_text(encoding="utf-8")
song = read("Source/TrackerSongPanel.cpp")
frame = read("Source/TrackerPatternPanel.cpp")
prefs = read("Source/ShortcutPreferences.h")
menu = read("Source/CommandMenus.h")
session = read("Source/TrackerC64Session.h")
order = song[song.index("std::vector<int> TrackerSongPanel::orderFields"):song.index("void TrackerSongPanel::suspendForLibrary")]
for token in ["Pattern Start", "Pattern End", "Pattern Length", "orderColumn(field)", "moveGroup(field", "Loop Target", "Loop Count", "orderPickerGroups()", "orderUsedTables", "orderPickerLabel", "orderOperatorSteps", "orderCurveSteps", "search.next", "toggleNativeTrackerMonitorMix"]:
    assert token in order, token
assert "orderRecord" not in song
assert 'orderMode=false;orderPicker=false;' in song
processor = read("Source/PluginProcessor.cpp")
engine = read("Source/TrackerC64Song.h")
assert "Song step is not reached in this arrangement" not in processor
for token in ["auditionOrderConfig", "remapAuditionOrderFrames", "ensureNativeTrackerSongArchive(sr,previewRow)"]:
    assert token in processor, token
for token in ["placeFixedLaneWindow", "applyOrderTableRules", "makeOrderCurvePlan", "entry.mix.variantKey()"]:
    assert token in engine, token
assert 'processor.trackerNativeMode?"Pattern copied":"Song copied"' in song
assert 'processor.trackerNativeMode?"Table copied":"Pattern copied"' in frame
assert '"songKeyMute", "Tracker Song: Toggle lane mute", {\'M\', 0}' in prefs
assert '"songKeySolo", "Tracker Song: Toggle lane solo", {\'S\', 0}' in prefs
assert 'trackerMix85' in prefs
f = frame[frame.index("bool TrackerPatternPanel::handleFrameEditor"):]
for token in ["frameParameterClipboard", "frameWholeClipboard", "parameterSearch.next", "biscotParameterSearchCharacter(input)", "ctrl?count-1", "frameEditorLength()-1", "pageUpKey", "pageDownKey", "framePicker=ctrl"]:
    assert token in f, token
assert menu.count('", submenu"') == 2
assert "hasMonitorHistory()" in session
print("OK: 0.99.86 F3 dynamic groups, monitor S/M, loop-safe audition, frame accessibility")
