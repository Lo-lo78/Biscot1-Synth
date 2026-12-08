"""Structural integration regression; Windows runtime testing remains necessary."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
def read(p): return (root / p).read_text(encoding='utf-8')
app = read('Source/PortablePlayerMain.cpp')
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
assert 'Biscot1-0.99.10-Windows-x64.zip' in workflow
assert 'Biscot1.Player.0.99.10.Windows.x64.Portable.zip' in workflow
assert workflow.index('name: Biscot1-0.99.10-Windows-x64') < workflow.index('name: Build portable Player')
print('OK portable Player source wiring (Windows runtime not tested)')

# TEST31.53: portable session and undo/redo; shared UI, not DAW undo interception.
assert 'LastSession.xml' in app and 'SidWorkspaceHistory<juce::ValueTree> history{24}' in app
assert 'loadSession();history.reset' in app and 'if(!saveSession())' in app
assert 'history.applied(redo' in app and 'sameSidWorkspaceEdits' in processor
assert 'if(shortcuts::isHostUndoKey(k))return false;' in panel
assert '&playlist,&info,&openButton,&loadPlaylistButton,&loadPlaylistSetButton,&savePlaylistButton,&exportButton,&listenExportButton' in panel
assert 'gridOpen=false' in panel and 'if(gridOpen){closeGrid();return;}' in panel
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
assert 'syncPlaylist(true);syncSongs();report(message)' in panel
assert 'if(syncMarkerBank()&&!preserveSliceSelection&&!gridOpen' in panel
assert 'proc.copySidSelection()' in key_handler
assert 'if(mods==ctrl||mods==(ctrl|shift))' in read('Source/ShortcutPreferences.h')
assert 'Slice settings: select a completed slice first' in processor
