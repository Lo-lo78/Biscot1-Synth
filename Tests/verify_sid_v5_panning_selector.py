from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=root/'Source'
read=lambda name:(source/name).read_text(encoding='utf-8')
shortcuts=read('ShortcutPreferences.h')
assert 'Definition {"sidCtlChipSelector"' in shortcuts
assert "{'H', alt}" in shortcuts
for i in range(1,5):
    assert f'"sidCtlChip{i}"' not in shortcuts
panel=read('SidPlayerPanel.h')
assert 'void openChipSelector' in panel and 'SidChipSelector::open(*this,int(availableChips())' in panel
assert 'if(proc.sidEntryLocked()){report("SID locked. Grid unavailable");return;}' in panel
assert 'sameBoundarySong(entry,song)&&!safe->proc.sidEntryLocked()' in panel
assert 'chipSelector->dispatchKey(k)' in panel
editor=read('PluginEditor.cpp')
assert 'SidChipSelector::open(*this,int(proc.fragmentChipCount())' in editor
assert 'fragmentChipSelector->dispatchKey(key)' in editor
assert 'sidFormatMaxChips=15' in read('SidV5Panning.h')
assert 'authorPositions=sidV5Positions(chips,headerFlags())' in read('SidNativeSession.h')
assert 'sidPositionOverride(positionOverrides[k],authorPositions[k])' in read('SidMultiTraceSession.h')
assert 'setAuthorPosition' in read('SidTrace.h')
assert 'sidStereoPositionIndex' in read('SidOfflineRender.h')
print('OK TEST31.71: dynamic SID selector, read-only guard, author stereo and trace/render wiring')
