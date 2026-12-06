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
assert 'sidPlaylistFolder().getChildFile("Playlist Sets")' in h
assert 'listMatches("sidCtlSliceCopy")' in ui and 'listMatches("sidCtlSlicePaste")' in ui and 'proc.copySidPlaylistSong()' in ui and 'proc.pasteSidPlaylistSong()' in ui
assert 'proc.copySidSlice(' in ui and 'proc.pasteSidSlice()' in ui
assert '*.biscot-sidplaylist;*.biscot-sidset' in ui and 'matches("sidCtlPlaylistSetSave")' in ui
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
