"""Check that the tested Dual SID pan helpers are wired into the live UI and DSP."""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
editor = (root / "Source/PluginEditor.cpp").read_text(encoding="utf-8")
processor = (root / "Source/PluginProcessor.cpp").read_text(encoding="utf-8")
assert 'controls.push_back(dualPanParameter(six?2:0,0));controls.push_back(dualPanParameter(six?2:0,1));' in editor
assert 'if(dualPanControl(i))' in editor
assert editor.count('if(dualPanControl(d.index))') >= 2
# Derive the current development build from the portable entry point rather
# than pinning this unrelated DSP regression test to an old build number.
portable = (root / "Source/PortablePlayerMain.cpp").read_text(encoding="utf-8")
match = re.search(r'getApplicationVersion\(\)\s+override\s*\{\s*return "[0-9.]+ (TEST[0-9.]+)";', portable)
assert match, "Missing portable development build ID"
assert f'Development build: {match.group(1)}"' in editor, "VST3 and portable build IDs differ"
assert 'dualPanControl(d.index)?dualPanSteps[size_t(dualPanStepIndex)]' in editor
assert 'nextDualPanStep(dualPanStepIndex,direction)' in editor
assert 'dualPanStepIndex=n;announce(grid,"Step "+juce::String(int(dualPanSteps[size_t(n)])))' in editor
assert 'DualSidPanCoefficients::prepare(param(dualPanParameter(mode1,0)))' in processor
assert 'DualSidPanCoefficients::prepare(param(dualPanParameter(mode1,1)))' in processor
assert 'pan2.apply(b[0],b[1])' in processor
assert 'pan1.apply(a[0]+mainL[i],a[1]+mainR[i])' in processor
print('OK: Dual SID pan step keyboard routing and centered Chord 6 mixer')
