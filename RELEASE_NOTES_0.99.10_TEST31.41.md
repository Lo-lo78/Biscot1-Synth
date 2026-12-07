# Biscot1 Synth 0.99.10 TEST31.41

- Fix first-edit slice automation endpoint isolation (including Mute and Solo).
- Commit and announce slice markers immediately; retain the 250 ms double-press window solely for the numeric editor.
- Route only Ctrl+Z and Ctrl+Shift+Z to the REAPER Main action keymap on Windows via host API and a scoped native peer subclass.
- Retain two seek-cache configurations for Original/Compare, preserve trace scrub checkpoints, prioritize nearby reverse targets and increase the idle prefetch budget. Cold seek latency remains source/cache-dependent.
- Put Noise Character in F1 and independent Noise Pitch for each operator/chip in F2–F4. Append eight parameter IDs, migrate older shared values and lanes, keep existing IDs.
- New synth instances default to Biscot 8580 Warm; player defaults and explicit stored choices are retained. For 6581, the Warm selector uses the original nonlinear Biscot 6581 path.
- Retune the original 6581 cutoff with a register-space response table, substeps and digital prewarp; no replacement by reSIDfp. Reference: bundled reSIDfp 6581 Default, PAL 985248 Hz, 96 kHz, resonance 15, one routed voice, coherent small-signal BP measurement. Reference curve is not a physical R4 measurement. Nyquist limits apply; high-end and low-end spectral agreement is approximate. The original filter's saturation, topology, mode blend and resonance character are retained. Previous 6581 mixes can sound different.
- Update both guides, preserve release history.

## Local verification

Seven standalone C++ test programs passed on Linux: SidCoreStandaloneTest, SidRegisterSynthTest, SidResidFilterTest, SidSliceAutomationTest, SeekFastTest, SidTraceTest, SidOfflineRenderTest. Added endpoint isolation, independent noise pitch and 6581 response regressions. Native player, keyboard boundary, FX sends, fragment, playlist sets, focus/tail, catalog, noise clock and build configuration static checks passed. Full Windows JUCE/VST3 build and live REAPER/NVDA keyboard, focus, and latency testing not performed here.
