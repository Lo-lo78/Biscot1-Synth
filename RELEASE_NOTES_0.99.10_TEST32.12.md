# Biscot1 Synth 0.99.10 TEST32.12

- Reuse the Song Editor's existing `trackerSongResolveOwner` rule for the three independent Sound Tracker lanes per chip. A sole claimant wins automatically; competing patterns use the preferred owner if available, otherwise the first claimant.
- Filter Owner (F6), LFO1 Owner (F7), LFO2 Owner (F8), LFO3 Owner (F9), choices Op1/Op2/Op3, independent for SID 1/2. Appended IDs 3066–3073. Alt+H maps corresponding controls.
- Route operators with the existing Op1/2/3 To Filter switches, not an additional Filter Operators mask. Like Song playback, Pattern routing cells are not applied in this mode.
- Shared filter key reference and filter/LFO triggers use the resolved owners. OP-specific modulation depths remain independently mapped. Shared-resource claims are precomputed, owner resolution occurs on phrase changes or at block boundaries; do not lower time resolution.
- Preserve the original Song editor/playback, Pattern bank, live DSP optimizations, player and fragments. No new synthesis engines.

Validation: SoundTrackerPerformanceTest, TrackerSongAdvancedTest, SidLiveParamAccessTest (439296 comparisons) and DualSidSynthTest passed with Clang locally. Targeted static Python checks (Song engine, filter/LFO, dual pan, focus speech, release version consistency) passed. Full Python suite exceeded execution time; Windows compilation, host CPU and audible behavior remain unverified. Final MIDI event ordering adjustment reviewed statically, not run in a complete VST3 host.
