# Biscot1 Synth 0.99.10 TEST31.16

- Four player FX slots now have song-specific Off (Insert)/Send modes and independent Op1, Op2, Op3, Digi Tune and Filter sends (0–200%, default 100%).
- F7 uses the existing accessible grid, with unavailable Send levels in Insert mode. All 24 controls are appended host parameters and support the existing slice automation.
- Independent source taps preserve native dry output, native delay and separate-output routing. Send effects should be wet-only.
- Dry and source signals are aligned to hosted latency, including preceding inserts; stereo export uses the same routing and rejects unstable latency.
- Song and slice settings follow FX identity on reorder. External REAPER automation remains slot-number based. No playlist autosave.
- Tests: native C64 and register DSP, offline render, slice and trace tests; new FX send routing and latency checks. Windows VST3/NVDA runtime testing remains required.
