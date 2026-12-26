"""0.99.94.2 UI integration guard; the JUCE folder test exercises real filesystem data."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
read=lambda p:(root/p).read_text(encoding="utf-8")
panel=read("Source/SidPlayerPanel.h"); proc=read("Source/PluginProcessor.cpp")
scan=read("Source/PlayerFolderImport.h")
assert "RangedDirectoryIterator(root,true,wildcard" in scan
assert "File::FollowSymlinks::no" in scan and "getParentDirectory().getFullPathName()" in scan
assert "safe->startSidFolderImport(folder)" in panel
assert "scanPlayerFolders(folder,playerMusicPattern()" in panel
assert "threadShouldExit()" in panel and "if(error.isEmpty()&&!cancelled)" in panel
assert "proc.commitSidFolders" in panel and "if(result.rows.empty())continue;" in proc
group=proc.split("juce::String BiscotProcessor::commitSidFolders",1)[1].split("juce::String BiscotProcessor::appendSidFiles",1)[0]
assert group.count("parkSidPlaylist();")==1 and group.count("selectSidEntry(")==1
assert "tabs.addChild(ready[i]" in group and "rememberCleanSidImport" in group
assert "sidImportUnchanged(tree)" in proc and "importCleanHash" in proc and "locked" in proc
assert "new PlaylistCloseAlert(slice?title" in panel
for name in ["Source/PluginEditor.cpp","Source/PortablePlayerMain.cpp"]:
    assert 'else if(auto* combo=safe->getComboBoxComponent("chips"))combo->grabKeyboardFocus();' in read(name)
for name in ["Source/TrackerPatternPanel.cpp","Source/TrackerSongPanel.cpp"]:
    s=read(name)
    assert s.count("handleTrackerNumericKeys(")>=2
    assert "jumpSizes[size_t(jumpIndex)]" in s
keys=read("Source/TrackerNumericEditorKeys.h")
assert "editor.setText(message,false)" in keys and "announceToActiveScreenReader(editor,message)" in keys
assert "PlayerFolderImportTest.exe" in read(".github/workflows/build-windows.yml")
print("OK 0.99.94.2 recursive music playlists, import baseline, modal cancellation and numeric editor integration")

# MSVC Portable C2247/C2248: the inherited private Timer name must never
# be used to resolve the static deferred accessibility announcement.
export=panel.split("class ExportChoiceDialog",1)[1]
assert "::biscot::deferSidPlayerAnnouncement(attempt==0?180:75" in export
assert "inline void deferSidPlayerAnnouncement" in panel.split("class SidPlayerPanel",1)[0]
assert "::juce::Timer::callAfterDelay(delayMs,std::move(callback))" in panel.split("class SidPlayerPanel",1)[0]
print("OK portable export announcement bypasses private Timer base lookup")
