"""Structural integration regression; Windows runtime testing remains necessary."""
from pathlib import Path
from release_version_guard import release_version
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text(encoding='utf-8')
app = read('Source/PortablePlayerMain.cpp')
observer = read('Source/PortableWorkspaceObserver.h')
cmake = read('CMakeLists.txt')
workflow = read('.github/workflows/build-windows.yml')
paths = read('Source/PlayerPortablePaths.h')
processor = read('Source/PluginProcessor.cpp')
panel = read('Source/SidPlayerPanel.h')
assert 'WASAPIDeviceMode::shared)' in app and 'WASAPIDeviceMode::exclusive' not in app
assert 'devices.initialise(0,2,' in app and 'SidPlayerPanel panel{processor}' in app
assert 'processor.setPlayHead(nullptr)' in app and 'emptyMidi.clear();processor.processBlock' in app
assert 'panel.activate()' in app and 'BISCOT_PORTABLE_PLAYER=1' in cmake
assert 'currentExecutableFile' in paths and 'getRelativePathFrom(biscotDataRoot())' in paths
assert 'return biscotDataRoot().getChildFile("SIDPlayer")' in processor
assert 'portableSettings().getChildFile("shortcuts.xml")' in read('Source/ShortcutPreferences.h')
assert 'dialog->addTextEditor("bpm"' in panel and 'sidMetronomeBpm.store(tempo)' in panel
assert 'canSelectDirectories' in panel and 'dialog->addButton("Browse",2)' in panel
assert 'portableVstFolder()' in read('Source/SidPlayerFxPanel.h')
assert 'portableModule' in read('Source/SidPlayerFx.h')
assert 'portableFfmpegFile()' in read('Source/SidWavExport.h')
assert 'getChildFile("Tools")' in paths and 'getChildFile("ffmpeg.exe")' in paths
assert f"Biscot1-{release_version}-Windows-x64.zip" in workflow
assert f"Biscot1.Player.{release_version}.Windows.x64.Portable.zip" in workflow
assert workflow.index(f"name: Biscot1-{release_version}-Windows-x64") < workflow.index('name: Build portable Player')
print('OK portable Player source wiring (Windows runtime not tested)')

# TEST31.53: portable session and undo/redo; shared UI, not DAW undo interception.
assert 'LastSession.xml' in app and 'SidWorkspaceHistory<juce::ValueTree> history{24}' in app
assert 'loadSession();history.reset' in app and 'if(!saveSession())' in app
assert 'history.applied(redo' in app and 'sameSidWorkspaceEdits' in processor
assert 'if(shortcuts::isHostUndoKey(k))return false;' in panel
assert '&playlist,&info,&globalVolume,&openMenu,&saveMenu,&exportButton,&listenExportButton' in panel
assert 'gridOpen=false' in panel and 'if(gridOpen){closeGrid();return true;}' in panel
open_grid=panel.split('void openGrid(',1)[1].split('void toggleAutomation(',1)[0]
assert 'if(gridOpen&&source==&grid)return;' in open_grid and 'closeGrid()' not in open_grid
assert 'SIDPlayer/MultiPlaylists' in app

# TEST31.55.1: both windows dispatch the settings clipboard ahead of text editing.
key_handler = panel[panel.index('bool handleKey(const juce::KeyPress& k,'): ]
assert key_handler.index('settingsMatch("sidCtlSliceSettingsCopy")') < key_handler.index("if(source==&edit&&m==shortcuts::ctrl&&(code=='C'")
assert 'proc.copySidSliceSettings():proc.pasteSidSliceSettings()' in key_handler
assert "if(code==3||(code==0&&key.getTextCharacter()==3))code='C';" in read('Source/ShortcutPreferences.h')
assert "if(code==22||(code==0&&key.getTextCharacter()==22))code='V';" in read('Source/ShortcutPreferences.h')
assert 'settingsPasteStart(position,rate)' in processor and 'Pending Start replaced.' in processor
assert 'Invalid slice destination' not in processor

# TEST31.55.2: marker-bank refresh cannot implicitly clear a clipboard selection.
bank=panel.split('bool syncMarkerBank()',1)[1].split('bool fxOpen()',1)[0]
assert 'setSidSliceEditMode' not in bank
assert 'syncPlaylist(true);syncSongs();reportTransport(message)' in panel
assert 'if(syncMarkerBank()&&!preserveSliceSelection&&!gridOpen' not in panel
assert 'proc.copySidSelection()' in key_handler
assert 'if(mods==ctrl||mods==(ctrl|shift))' in read('Source/ShortcutPreferences.h')
assert 'Slice settings: select a completed slice first' in processor

# TEST31.55.4: explicit Open must read disk before resolving a cached tab.
reader=processor.split('static juce::ValueTree readSidPlaylistFile(',1)[1].split('static void detachSidPlaylistSetFile',1)[0]
assert 'juce::XmlDocument::parse(path)' in reader and 'validSidPlaylistLinks(tree)' in reader
opening=processor.split('BiscotProcessor::openSidPlaylist(const juce::File& path)',1)[1].split('BiscotProcessor::appendSidFiles',1)[0]
assert opening.index('readSidPlaylistFile(path,error)')<opening.index('for(int i=0;i<sidPlaylistTabCount();++i)')
assert 'return switchSidPlaylistTab(i);' not in opening
assert 'detachSidPlaylistSetFile(previous)' in opening and ' (previous copy)' in opening
assert 'tabs.addChild(tree,index,nullptr)' in opening and 'if(!replacedActive)parkSidPlaylist()' in opening
assert 'if(fromSession&&clean)' in processor and 'sessionDiskClean' in processor
assert 'processor.snapshotSidWorkspace(true)' in app and 'processor.restoreSidWorkspace(juce::ValueTree::fromXml(*xml),true)' in app
assert 'processor.restoreSidWorkspace(*target)' in app
assert 'Slices: "+juce::String(int(captureRegions.regions.size()))' in processor
print('OK explicit shared playlist disk reload, non-destructive divergent copy and startup-only clean refresh')

# TEST32.01: idle UI ticks must not copy any playlist or acquire the audio lock.
assert 'PortableWorkspaceObserver workspaceChanges{processor.state.state}' in app
assert 'root.addListener(this)' in observer and 'root.removeListener(this)' in observer
assert 'valueTreeChildRemoved' in observer and 'valueTreeChildOrderChanged' in observer
assert 'if(!changed&&!force)return;' in app and 'lastHistoryTick' not in app
assert app.index('if(!changed&&!force)return;') < app.index('history.checkpoint(processor.snapshotSidWorkspace()')
assert 'checkpointHistory(true,true);' in app and 'workspaceChanges.take();restoringHistory=false' in app
assert 'if(!explicitBoundary&&sidPlayerFx.revision()==sidFxCapturedRevision)return;' in processor
print('OK portable edit-driven undo; no periodic workspace copy when clean')

# TEST32.02: explicit JUCE StringRef resolves the MSVC C2593 overloads.
assert 'property=="' not in observer and observer.count('property==juce::StringRef(') == 8
assert '#include "PortableWorkspaceObserver.h"' in app
assert 'target_link_libraries(PortableWorkspaceObserverTest PRIVATE juce::juce_data_structures)' in cmake
assert workflow.index('name: Build portable workspace observer smoke test') < workflow.index('name: Build\n')
print('OK portable observer overload and early Windows smoke-test wiring')

# TEST32.49: both players enter the same native tracker; independent project storage.
assert 'if(id==10003){if(onOpenTracker)onOpenTracker();return;}' in panel
assert 'add(lengthButton,"HVSC");add(trackerButton,"Tracker")' in panel
assert 'panel.onOpenTracker=[this]{openTracker();}' in app
assert 'sidPanel->onOpenTracker=[this]{openTracker();}' in read('Source/PluginEditor.cpp')
assert 'LastC64Project.xml' in app and '*.biscot-c64project' in app
assert 'TrackerPatternPanel.cpp' in cmake and 'TrackerSongPanel.cpp' in cmake
assert 'processor.setTrackerNativeMode(true)' in app and 'void returnToPlayer()' in app
assert 'nativeSidEmbeddedLengthMs' in read('Source/SidV5Metadata.h')
print('OK native tracker entry points, separate portable project and SID duration wiring')
