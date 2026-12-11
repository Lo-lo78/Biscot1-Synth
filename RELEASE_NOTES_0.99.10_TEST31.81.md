# 0.99.10 TEST31.81 — Live synth CPU optimization, phase 1

- Specialize the live Single and Dual SID parameter readers. Remove the per-read player/fragment/Digi/Tracker dispatch from the live DSP, including filter and LFO calculations. Retain the original generic reader for tracker overrides, tracker release and Song rendering.
- Resolve Chord Op1 Master sharing once per live sample, keeping both chip banks independent and the legacy Dual routing/MIDI substitutions intact.
- Keep atomic parameter reads at audio rate; no block snapshots, changes to DSP equations, parameter IDs, preset defaults, oversampling or routing. MIDI events and native player/standalone DSP are unchanged.
- Added `SidLiveParamAccessTest` to the Windows Release workflow. The test verifies both chip banks, live updates and shared controls against the original access rules. Existing historical DSP fingerprints are retained, excluding only the audited access adapter.
- Local verification: all 99 Python workflow checks passed; C++ standalone tests run with GCC. Full JUCE Windows VST3 compilation and REAPER audio/CPU testing are still required; no host performance improvement is claimed yet.
