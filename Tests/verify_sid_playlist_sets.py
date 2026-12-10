"""Static regression checks for the contextual song clipboard and explicit set I/O."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
p=(r/'Source/PluginProcessor.cpp').read_text(); h=(r/'Source/PluginProcessor.h').read_text(); ui=(r/'Source/SidPlayerPanel.h').read_text(); keys=(r/'Source/ShortcutPreferences.h').read_text()
def body(name,next_name): return p.split('BiscotProcessor::'+name+'(',1)[1].split('BiscotProcessor::'+next_name+'(',1)[0]
copy=body('copySidPlaylistSong','pasteSidPlaylistSong'); paste=body('pasteSidPlaylistSong','moveSidPlaylistSong'); move=body('moveSidPlaylistSong','saveSidPlaylistSet'); save=body('saveSidPlaylistSet','openSidPlaylistSet'); load=body('openSidPlaylistSet','openSidPlaylist')
assert 'storeSidRegions();captureSidMix()' in copy and 'entry.createCopy()' in copy and 'sidRowMode(entry,tree)' in copy
assert 'sidPlaylistSongClipboard.createCopy()' in paste and 'tree.addChild(entry,-1,nullptr)' in paste and 'selectSidEntry(row)' in paste and 'juce::Uuid()' in paste
assert 'sidPlaylistTabCount()' in save and 'sidPlaylistTabTree(i)' in save and 'detachSidPlaylistSetFile(copy)' in save
assert 'dest.exists()' in save and 'saveSidPlaylist(' not in save and 'rememberSavedSidPlaylist()' not in save
assert load.index('validSidPlaylistLinks')<load.index('parkSidPlaylist()') and 'offset+active' in load
assert 'sidRoot().getChildFile("MultiPlaylists")' in h
assert 'listMatches("sidCtlSliceCopy")' in ui and 'listMatches("sidCtlSlicePaste")' in ui and 'proc.copySidSelection()' in ui and 'proc.pasteSidPlaylistSong()' in ui
assert 'proc.copySidSlice(true)' in ui and 'proc.pasteSidSlice()' in ui
assert '*.biscot-sidmultiplaylist;*.biscot-sidset' in ui and 'matches("sidCtlPlaylistSetSave")' in ui
assert '"sidCtlPlaylistSetSave", "SID Player: Save all playlists as set", {\'S\', ctrl|alt|shift}' in keys
assert '"sidCtlAutosave"' not in keys
print('OK: contextual song clipboard, independent set snapshots, validation and tab order')

# Reordering preserves the live song and its state, without implicit disk I/O.
assert 'bool moveSidPlaylistSong(int direction);' in h
assert move.index('storeSidRegions();captureSidMix()') < move.index('tree.moveChild(row,next,nullptr)')
assert 'tree.setProperty("selected",next,nullptr)' in move and 'sidLoadedRow.store(next)' in move
assert 'selectSidEntry(' not in move and 'saveSidPlaylist(' not in move and 'loadNativeSid(' not in move
assert 'if(next<0||next>=count)return false' in move
assert 'listMatches("sidCtlListMoveUp")' in ui and 'listMatches("sidCtlListMoveDown")' in ui
assert 'preserved.swapRows(from,from+direction);syncPlaylist()' in ui
assert '"sidCtlListMoveUp", "SID Player List: Move current song up", {K::upKey, alt}' in keys
assert '"sidCtlListMoveDown", "SID Player List: Move current song down", {K::downKey, alt}' in keys
print('OK: list-only song reorder, silent boundaries, live row and marks retained')

# TEST31.43: copying a completed slice must embed a register source, not a
# reference to the original tune or just the lanes. Both playlist types use
# the same decoder, and the hosted FX chain is deliberately excluded.
clipcopy=body('copySidSlice','pasteSidSlice'); clippaste=body('pasteSidSlice','toggleFragmentLoop')
assert 'r->previewTraces' in clipcopy and 'captureSidPlaylistClip(' in clipcopy and 'clip->lanes=r->lanes' in clipcopy
assert 'writeSidMix(sequence)' in clippaste and 'encodeSidTrace(*t)' in p and '.sidclip' in clippaste and 'SIDMixSource' in p
assert 'sidMixFullLanes(clip->mix,clip->lanes)' in clippaste and 'lane.curve' in clippaste and 'lane.start' in clippaste and 'lane.end' in clippaste
assert 'fxState' not in clippaste and 'sidClipboardIsSlice)return pasteSidSlice()' in paste
assert 'sidPlaylistSongClipboard.removeProperty("fxState"' not in copy
assert 'readSidClip(entry)' in p and 'SidNativeSession>(std::move(traces),rate,1)' in p
assert 'sidPreparedSliceBank.find(' in p and 'sidPreparedSliceBank.put(' in p
assert 'SidOfflineRender>(t.traces' in (r/'Source/SidWavExport.h').read_text()
print('OK: autonomous SID slice clipboard, full mix and automation, embedded trace validation, no hosted FX state')

# TEST31.45: both list and grid respect an explicit slice selection, not focus.
assert ui.count('proc.copySidSelection()')==2
context_copy=body('copySidSelection','copySidSlice')
assert 'captureRegions.clipboardRegion()!=nullptr' in context_copy and 'selected?copySidSlice(false):copySidPlaylistSong()' in context_copy
assert 'captureRegions.clipboardRegion()' in clipcopy and 'cut&&captureRegions.draft>=0' in clipcopy
assert 'if(matches("sidCtlSliceCut"))report(proc.copySidSlice(true))' in ui
assert 'listMatches("sidCtlSliceCut")&&proc.sidEntryLocked()' in ui and 'proc.cutSidPlaylistSong()' in ui
native_clipboard="if(source==&edit&&m==shortcuts::ctrl&&(code=='C'||code=='X'||code=='V'))return false;"
assert native_clipboard in ui
assert ui.index('settingsMatch("sidCtlSliceSettingsCopy")')<ui.index(native_clipboard)
assert 'settingsMatch("sidCtlSliceSettingsPaste")' in ui
assert 'proc.copySidSliceSettings():proc.pasteSidSliceSettings()' in ui
print('OK: selected slice has clipboard priority in list and grid; native edit and FX remain separate')

assert 'sidSliceMarkPosition()' in clippaste and 'std::clamp(int(std::llround(at*1000.)),from,to)' in clippaste
assert 'sequence.push_back({clip->traces,ms})' in clippaste and 'sequence.insert(sequence.end(),after.begin(),after.end())' in clippaste
assert 'captureRegions.endCursor=(at+ms)/1000.' in clippaste
assert 'existingMix?old.createCopy()' in clippaste and 'hasTarget?oldRow+1' in clippaste
assert 'readSidMix(e)' in p and 't.sequence' in p and 'SidOfflineRender>(t.sequence' in (r/'Source/SidWavExport.h').read_text()
assert 'sidMixAppendMarkers' in clippaste and 'curveFrom' in clippaste and 'curveTo' in clippaste
assert 'Only Mix items can be renamed' in p and '"Mix - "+text' in p and 'matches("sidCtlMixRename")' in ui
print('OK: Mix cursor insertion, embedded segments, independent row and rename, offline export wiring')
