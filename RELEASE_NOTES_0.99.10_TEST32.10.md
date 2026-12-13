# Biscot1 Synth 0.99.10 TEST32.10 — Sound Tracker CPU optimization

Base: user-validated TEST32.09. No new parameters or changes to Pattern/Song editing, SID playback, fragments, presets, or MIDI routing.

## Changes

* Reuse the existing optimized live DSP template for MIDI-triggered Tracker, with separate Single and Dual parameter readers. Previously Tracker always selected the generic renderer, bypassing the previously tested live oscillator 1x, envelope/LFO, filter coefficient and Main routing optimizations.
* Preserve the previous generic reader's precedence: synthetic MIDI mode, forced Main routing on Dual, explicit Pattern override (including zero), underlying host parameter, then per-operator pitch transposition. Keep independent operator controls and sample-rate reads; no block-rate parameter quantization.
* Skip pitch glide calculation when the transposition has reached its target. Keep the existing portamento coefficient and moving glide arithmetic.
* Read tempo/speed/sync and Loop only at step boundaries, where the original transport consumes these values. Gate and fractional timing counters still advance every sample; pattern repeat speed and transpose, curve segment timing and existing legato/retrigger semantics are unchanged. Skip calculations for exhausted curve segments.
* The original generic Pattern/Song transport and adaptive Ring/Sync path remain available. No change to synth DSP equations, wave tables, filter models, or oversampling thresholds.

## Validation

All 101 Python workflow checks passed locally. Seven standalone C++ test programs passed: SidLiveParamAccessTest (439,296 exact Tracker parameter comparisons), SoundTrackerPerformanceTest (80,000 matching transport samples, 262 tempo reads in the test), SidLiveEnvelopeLfoTest, SidLiveOscillator1xTest, SidLiveFilterOptimizationTest, SynthOutputRoutingTest and DualSidSynthTest. Component-level comparisons cover exact sample/state equivalence; full-plugin bit identity is not yet demonstrated. Windows/MSVC compilation, REAPER playback, CPU measurements, and complete plugin audio comparison remain to be verified by the user. Retain TEST32.09 as the reference. Portable and VST3 About labels are synchronized.
