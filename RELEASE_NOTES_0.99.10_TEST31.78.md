# 0.99.10 TEST31.78 — Live Dual SID

Based on TEST31.77. Single SID is the default with the legacy routing and DSP. Dual SID has two independent three-operator engines with separate filter and modulation states. Both MIDI channels default to 1, chip pans to 100L and 100R. Unison and Chord are per chip, Chord 6 assigns six slots on SID 1 MIDI channel in alternating chip order. Preserve operator levels; enable Op1 Master or raise Op2/3 for six audible voices. In Chord 6 the arpeggiator follows per-operator assignment rather than the old per-chip chord pool.

Post-mix stereo field pan retains all source contributions and is identity at center. Stereo Mix or separate SID pairs 1/2, 3/4 (enable the latter in host; fallback to mix if disabled). Digi Tune and Fragments are shared on SID 1 in live Dual; sampler editing/audition and legacy Single output routing are retained. The tracker and native player DSP are unchanged; they take priority over live Dual playback. No added limiter, so manage combined headroom.

F1–F12 factory synth sections, Alt+H chip selector, dual-only SID prefix on direct section navigation. Existing custom shortcuts are preserved when compatible. New host parameters are appended; missing Dual controls in older presets restore factory Single SID defaults.

Validation: standalone C++ test passed with Release flags (defaults, stereo pan, six-slot note assignment, stealing and duplicate release). Static verification scripts completed so far passed after updating the old factory shortcut expectation. Full Windows/JUCE compilation and DAW integration, MIDI and NVDA behavior not verified locally; JUCE unavailable in the environment. This is a development test, not a release.
