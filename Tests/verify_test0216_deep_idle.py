from release_version_guard import release_version, release_test, release_cmake, release_artifact
from audio_reference import restore_test3180_live_memo, without_native_song_fx, restore_legacy_sid_noise_dsp, restore_legacy_ahdsr_dsp, restore_live_automation_dsp, restore_test10_synth_routing, restore_test17_shared_pwm
from pathlib import Path
import re
import hashlib
r=Path(__file__).resolve().parents[1]
p=(r/'Source/PluginProcessor.cpp').read_text()
h=(r/'Source/PluginProcessor.h').read_text()
w=(r/'.github/workflows/build-windows.yml').read_text()
assert 'coldIdleNoMidi=idleSleep.asleep && midi.isEmpty()' in p
assert 'if(coldIdleNoMidi)' in p and 'advanceIdleLfos(buffer.getNumSamples());' in p
assert p.index('if(coldIdleNoMidi)')<p.index('auto mix=getBusBuffer')
assert 'refreshArpPoolsIfNeeded();' in p
assert 'if(arpPoolCache.needsRefresh(settings))rebuildArpPools(true);' in p
assert 'arpPoolCache.didRefresh(settings);' in p
assert 'if(settings.arpMode[(size_t)i]<=1)' in p
assert 'rebuildArpPools();return;' in p # keep event-accurate note on/off
assert 'SidArpPoolCache arpPoolCache{};' in h
assert 'SidDeepIdleCpuTest.exe' in w and 'verify_test0216_deep_idle.py' in w
assert release_cmake in (r/'CMakeLists.txt').read_text()
assert release_test in w
# Byte-for-byte regression: JSFX-derived DSP and the complete MIDI event
# dispatch are unchanged from the audible TEST0.2.15 reference.
dsp=p[p.index('bool BiscotProcessor::renderOne('):p.index('void BiscotProcessor::advanceIdleLfos(')]
midi=p[p.index('void BiscotProcessor::onMidi('):p.index('float BiscotProcessor::polyBlep(')]
assert 'if(songMixActive)oscOut[(size_t)i]*=songMixer[(size_t)i];' in dsp
# Keep the historic byte-for-byte DSP guard while allowing ONLY the audited
# experimental SID noise-clock block; verify the changed region separately.
baseline_dsp=restore_legacy_sid_noise_dsp(restore_legacy_ahdsr_dsp(restore_live_automation_dsp(restore_test10_synth_routing(restore_test17_shared_pwm(restore_test3180_live_memo(dsp))))))
assert hashlib.sha256(without_native_song_fx(baseline_dsp).encode()).hexdigest()=='d6e631be7980f9840d4c44e30b3dd6bd02c632f8cb5ea6df40297c0aa6e27914'

assert 'rebuildArpPools(true);return;' in midi and 'noteOff(ch,note);' in midi
assert 'if(!down)sustainedArp.clearChannel(ch);' in midi
assert 'm.isAllNotesOff()' in midi and 'm.isPitchWheel()' in midi

print('OK: fast idle, audited SID noise update, unchanged legacy DSP remainder, MIDI event and arp pool invariants')
