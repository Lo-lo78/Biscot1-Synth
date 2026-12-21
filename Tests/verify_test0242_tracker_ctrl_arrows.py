"""0.99.84: explicit regions, Ctrl+vertical slot navigation, nonempty steps."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
p=(root/'Source/TrackerPatternPanel.cpp').read_text(encoding='utf-8')
s=(root/'Source/TrackerSongPanel.cpp').read_text(encoding='utf-8')
k=(root/'Source/ShortcutPreferences.h').read_text(encoding='utf-8')
for source in (p,s):
    assert "setCursorRegion(code-'1')" in source
    assert "code>='1'&&code<='3'" in source
assert 'jumpToPattern(next)' in p
assert 'changeSong(processor.trackerEditSongs().activeSong+' in s
assert 'jumpToNonemptyStep(code==juce::KeyPress::upKey?-1:1)' in p
assert 'step&&!step->empty()' in s
for prefix in ('pat','song'):
    for name in ('RegionUp','RegionDown','RegionRepeat','SlotPrev','SlotNext'):
        assert f'"{prefix}Key{name}"' in k
assert 'trackerRegion84' in k
print('OK: direct regions, slot changes and skip-empty navigation')
