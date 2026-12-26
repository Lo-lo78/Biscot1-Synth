"""Check real rack wiring and keep both shortcut-count tests consistent."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
rack=(root/'Source/SidPlayerFx.h').read_text()
panel=(root/'Source/SidPlayerFxPanel.h').read_text()
cpp=(root/'Tests/ShortcutSettingsTests.cpp').read_text()
shortcuts=(root/'Source/ShortcutPreferences.h').read_text()
ids=re.findall(r'Definition\s*\{\s*"([^"]+)"',shortcuts)
assert len(ids)==len(set(ids))==399
assert "sidCtlOpenTracker" in ids
ids.remove("sidCtlOpenTracker")
assert f'definitions.size() == {len(ids)}' in cpp
retired={'sidCtlPage5','sidCtlPage6','sidCtlPage7','sidCtlPage8','sidCtlScanDown','sidCtlScanUp','sidCtlMap','sidCtlTrim','sidCtlSeekStepDown','sidCtlSeekStepUp','sidCtlSeekLargeDown','sidCtlSeekLargeUp'}
groups=[0,0,0]
for id in ids:
    if id not in retired:
        groups[2 if id.startswith('sidCtl') else 1 if id.startswith(('trackerPage','pat','song')) else 0]+=1
assert f'counts[0]=={groups[0]}&&counts[1]=={groups[1]}&&counts[2]=={groups[2]}' in cpp
for token in ('matches("sidCtlFxDelta")', 'matches("sidCtlFxClearDelta")', 'fx.toggleDelta(slot)', 'fx.clearDelta()'):
    assert token in panel, token
assert 'bool delta=false;SidFxDelta deltaHistory' in rack
assert 'delta' not in rack.split('struct Saved {')[1].split('};')[0]
assert 'if(s.saved.bypass)s.delta=false' in rack
assert 's.deltaHistory.prepare(block,offline?own:std::max(own,SidFxDelta::reserveLatency))' in rack
assert 's.deltaHistory.reset();s.sendHistory.reset();if(offline&&s.instance)s.instance->reset();' in rack
assert 'const bool aligned=s.deltaHistory.capture(' in rack
assert rack.index('s.deltaHistory.capture(')<rack.index('s.instance->processBlock(view,emptyMidi)')<rack.index('s.deltaHistory.subtract(')
assert 'else if(audition&&aligned&&stable)' in rack
assert 'std::make_unique<SidPlayerFx>(true)' in rack
assert 'std::swap(rack[size_t(from)],rack[size_t(to)])' in rack
print('OK: Delta key handling, per-insert latency alignment, runtime-only state, export isolation, shortcut counts')
