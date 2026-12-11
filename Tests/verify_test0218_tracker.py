from release_version_guard import release_version, release_test, release_cmake, release_artifact
from audio_reference import restore_test3180_live_memo, without_native_song_fx, restore_legacy_sid_noise_dsp, restore_legacy_ahdsr_dsp, restore_live_automation_dsp, restore_test10_synth_routing, restore_test17_shared_pwm
"""TEST0.2.21: first native F1/F2 tracker; preserve trusted synth/audio code."""
from pathlib import Path
import hashlib,re
root=Path(__file__).resolve().parents[1]
source=(root/'Source/PluginProcessor.cpp').read_text()
editor=(root/'Source/PluginEditor.cpp').read_text()
header=(root/'Source/PluginProcessor.h').read_text()
panel=(root/'Source/TrackerPatternPanel.cpp').read_text()
model=(root/'Source/TrackerPatternBank.h').read_text()
workflow=(root/'.github/workflows/build-windows.yml').read_text()
assert release_test in editor and release_test in workflow
assert 'if(matches("tracker")){openTracker();return true;}' in editor
assert 'trackerPanel->open();' in editor
assert 'Alt+Q' in (root/'Source/PluginEditor.cpp').read_text()
assert 'std::map<int,TrackerPattern> patterns;' in model
assert 'maxPatterns=1000,maxSteps=1024,maxCells=128' in model
assert 'return createIgnoredAccessibilityHandler(*this);' in panel
assert 'trackerPatternsV1' in source
assert 'const juce::Identifier trackerStateKey{"trackerPatternsV1"};' in source
assert 'constexpr juce::Identifier' not in source # MSVC C2131: Identifier ctor is not constexpr
assert 'void BiscotProcessor::commitTrackerState()' in source
assert 'state.replaceState(tree)' in source and 'trackerPatterns=std::move(restored)' in source
assert 'onPresetBrowser' in editor
assert 'Tests/TrackerPatternBankTest.cpp' in (root/'CMakeLists.txt').read_text()
assert 'TrackerPatternBankTest.exe' in workflow
assert (root/'Reference/LegacyTracker/Biscot1_Tracker_0.166.jsfx').exists()
assert (root/'Reference/LegacyTracker/Biscot1_TrackerControl_0.166.lua').exists()
assert (root/'Reference/LegacyTracker/Biscot1_Tracker_Project_Startup_Loader_0.166.lua').exists()
assert len(re.findall(r'^ \{\d+,"', (root/'Source/TrackerParameterCatalog.h').read_text(), re.M))>=106
assert 'paramHeight' in panel and 'bindings.matches("trackerPagePattern",shortcut)' in panel
# Preserve the original synth/MIDI baseline, allowing only the separately
# fingerprint-verified SID noise-clock experiment (see audio_reference.py).
for begin,end,expected in [
 ('void BiscotProcessor::renderOne(','void BiscotProcessor::advanceIdleLfos(', 'd6e631be7980f9840d4c44e30b3dd6bd02c632f8cb5ea6df40297c0aa6e27914'),

]:
 fragment=source[source.index(begin):source.index(end)]
 assert 'if(songMixActive)oscOut[(size_t)i]*=songMixer[(size_t)i];' in fragment
 assert hashlib.sha256(without_native_song_fx(restore_legacy_sid_noise_dsp(restore_legacy_ahdsr_dsp(restore_live_automation_dsp(restore_test10_synth_routing(restore_test17_shared_pwm(restore_test3180_live_memo(fragment))))))).encode()).hexdigest()==expected
assert 'sidLatchArpReleasePool(' in source and 'rebuildArpPools(true);return;' in source
print('OK: native tracker F1/F2, persistent Pattern data, original MIDI and DSP preserved')
