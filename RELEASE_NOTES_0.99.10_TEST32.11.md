# Biscot1 Synth 0.99.10 TEST32.11 — Independent operator Patterns

Based on TEST32.10 (CPU optimization, not yet tested by the user in Windows).

- One Pattern transport per operator: three in Single, six in Dual. Shared immutable Pattern bank, existing interpreter and optimized live DSP.
- F1 MIDI Mode Tracker enables the new controls on F2/F3/F4. Pattern Enable Off plays normal MIDI notes; On runs the selected Pattern, independently of other operators. Existing Trigger/Legato, Sustain and Portamento remain in use.
- Generic OP automation is mapped to the destination voice; shared filter and LFO parameters use lowest-operator priority when written by multiple Patterns. Explicit filter routing remains explicit.
- Alt+H preserves the equivalent current parameter across chips, when present.
- Old host IDs/ranges remain; new IDs are appended. Old Tracker presets retain Op1 selection; Op2/3 are initially normal synthesis, not the previous shared-note Pattern behavior.
- Pattern/Song editors, SID Player, Fragments and DSP equations remain unchanged.

Validation: the standalone SoundTrackerPerformanceTest passed with six independent clocks, parameter mapping, focus-ID correspondence and 80,000 matching transport samples. Windows VST3 compilation, REAPER playback, NVDA and CPU comparison remain necessary.

All 101 Python workflow checks passed. DualSidSynthTest and SidLiveParamAccessTest also passed, including 439,296 exact Tracker parameter comparisons.
