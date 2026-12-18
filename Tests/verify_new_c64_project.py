"""Static source contract for deliberate new-project reset in both C64 trackers.
Windows/JUCE UIA integration remains an on-device test.
"""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
read=lambda path:(r/path).read_text(encoding='utf-8')
proc=read('Source/PluginProcessor.cpp')
header=read('Source/TrackerProjectRestart.h')
plugin=read('Source/PluginEditor.cpp')
portable=read('Source/PortablePlayerMain.cpp')
panel=read('Source/TrackerPatternPanel.cpp')
song=read('Source/TrackerSongPanel.cpp')
for src in (panel,song):
 assert "shortcuts::fromKey(inputKey)==shortcuts::Chord{'I',shortcuts::ctrl|shortcuts::alt|shortcuts::shift}" in src
 assert 'if(onNewC64Project)onNewC64Project();return true;' in src
 assert src.index('if(onNewC64Project)onNewC64Project();return true;') < src.index('shortcuts::trackerActionKey(')
for src in (plugin,portable):
 assert 'onNewC64Project=songPanel->onNewC64Project=' in src
 assert 'confirmNewC64TrackerProject(*this,' in src
 assert 'resetC64TrackerProject();' in src
 assert 'openC64TrackerSetup();' in src
assert 'if(result==0){report("New project cancelled");return;}' in header
assert 'if(result==2){restart();return;}' in header
assert 'if(!processor.saveC64TrackerProject(saved))' in header
assert 'if(chosen==juce::File{}){report("New project cancelled");return;}' in header
assert 'if(!processor.saveC64TrackerProject(target))' in header
assert 'if(!safe)return;' in header
assert 'activeChooser.reset();' in header
assert 'restoreNativeTrackerState(juce::ValueTree("C64Tracker"));' in proc
assert 'restoreTrackerFragments({});' in proc
assert 'tree.setProperty("c64TrackerProjectOpen",false,nullptr);' in proc
assert 'const auto cache=trackerProjectFile()' in portable
assert 'cache.existsAsFile()&&!cache.deleteFile()' in portable
assert 'safe->trackerSetupDone=false;' in portable
print('OK: both trackers restart through the guarded Save/Don\'t save/Cancel flow, no stale portable recovery')
