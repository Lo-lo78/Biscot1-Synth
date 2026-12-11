"""Check that the tested Dual SID pan helpers are wired into the live UI and DSP."""
from pathlib import Path
root = Path(__file__).resolve().parents[1]
editor = (root / "Source/PluginEditor.cpp").read_text(encoding="utf-8")
processor = (root / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")
assert 'controls.push_back(dualPanParameter(six?2:0,0));controls.push_back(dualPanParameter(six?2:0,1));' in editor
assert 'if(dualPanControl(i))' in editor
assert editor.count('if(dualPanControl(d.index))') >= 2
assert 'Development build: TEST31.78.5' in editor
assert 'dualPanControl(d.index)?dualPanSteps[size_t(dualPanStepIndex)]' in editor
assert 'nextDualPanStep(dualPanStepIndex,direction)' in editor
assert 'dualPanStepIndex=n;announce(grid,"Step "+juce::String(int(dualPanSteps[size_t(n)])))' in editor
assert 'param(dualPanParameter(mode1,0)),pan2=param(dualPanParameter(mode1,1))' in processor
assert 'dualSidPan(b[0],b[1],pan2)' in processor
assert 'dualSidPan(a[0]+mainOut.getSample(0,i),a[1]+mainOut.getSample(1,i),pan1)' in processor
print('OK: Dual SID pan step keyboard routing and centered Chord 6 mixer')
