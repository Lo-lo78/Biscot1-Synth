from pathlib import Path
root=Path(__file__).resolve().parents[1]
def read(n):return (root/'Source'/n).read_text(encoding='utf-8')
p=read('PluginProcessor.cpp')
assert 'c64TrackerEngineSpeed' in p and 'out.writeInt(int(c.engineMultiplier()))' in p
assert 'setNativeTrackerPlaybackMode(!nativeTrackerSongMode)' in p
assert 'cfg.engineMultiplier()>1&&!preview.fits()' in p
for n,proc in [('PluginEditor.cpp','proc'),('PortablePlayerMain.cpp','processor')]:
 s=read(n)
 assert 'addC64EngineSpeedSelector(*d,c)' in s
 assert 'config.engineSpeed=unsigned' in s
 assert f'if(!{proc}.trackerNativeMode||!{proc}.trackerNativeConfig.fixedPatternGrid)trackerPanel->setCursorRegion' in s
 assert f'if(!{proc}.trackerNativeMode||!{proc}.trackerNativeConfig.fixedPatternGrid)songPanel->setCursorRegion' in s
f1=read('TrackerPatternPanel.cpp');f2=read('TrackerSongPanel.cpp')
assert 'void TrackerPatternPanel::open(){\n if(processor.trackerNativeMode)processor.setNativeTrackerPlaybackMode(false)' in f1
assert 'void TrackerSongPanel::open(){\n if(processor.trackerNativeMode)processor.setNativeTrackerPlaybackMode(false)' in f2
assert 'if(!orderMode)processor.setNativeTrackerPlaybackMode(true)' in f2
assert 'if(!processor.nativeTrackerSongMode){processor.toggleNativeTrackerPlaybackMode()' not in f2
assert 'col==0?"Length":"Engine Speed"' in f2 and 'orderRow<0?2:7' in f2
assert 'setNativeTrackerEngineSpeed(speed)' in f2
assert 'orderMode=false;processor.setNativeTrackerPlaybackMode(false);changeSong(slot)' in f2
print('Global Engine Speed persistence, VST/Portable controls, independent F1/F2 cursor wiring and manual Alt+P verified statically')
