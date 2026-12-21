"""Static wiring checks; the Windows/NVDA behavior still needs a manual test."""
from pathlib import Path
src=Path(__file__).resolve().parents[1]/"Source"
p=(src/"PluginProcessor.cpp").read_text()
ui=(src/"SidPlayerPanel.h").read_text()
app=(src/"PortablePlayerMain.cpp").read_text()
f2=(src/"TrackerSongPanel.cpp").read_text()
assert 'ensureExplorerSidPlaylist' in p
assert 'if(i!=sidPlaylistTabIndex())switchSidPlaylistTab(i)' in p
assert 'tree.setProperty("explorerOpenPlaylist",true' in p
assert 'copy.removeProperty("explorerOpenPlaylist",nullptr)' in p
assert 'const int firstAdded=appendAtEnd?oldCount:' in p
assert 'pendingExternalSids.add(file)' in app and 'panel.importExplorerSids(std::move(files))' in app
service=app.split('void serviceExternalSid(){',1)[1].split('void timerCallback()',1)[0]
assert 'processor.newSidPlaylist' not in service
assert 'proc.ensureExplorerSidPlaylist();finishTabChange();startSidImport(std::move(files),false,true)' in ui
assert 'laneTransposes' in f2 and '2*(i-start)+2' in f2
assert 'trackerSongTransposeMagic' in p
assert 's.laneTransposes[(size_t)lane][(size_t)i]:0)*(fine?100.:1.)' in p
assert 'trackerSongFineMagic' in p
assert 'if(hasTranspose)for(auto& n:trans)' in p
print("Explorer queue/one tab, append, session-only marker, F2 transpose persistence wiring passed")
