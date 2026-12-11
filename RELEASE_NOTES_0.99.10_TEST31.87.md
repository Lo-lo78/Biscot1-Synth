# 0.99.10 TEST31.87 — Live Dual SID optimization, phase 7

- Cumulative phases 1–6 from TEST31.81–31.86.
- Share a single immutable waveform bank per live synth pair, prepared outside processBlock. Avoid preparing and storing a duplicate bank for the second chip; preserve independent oscillator and modulation state, per-voice pulse caches, filters and output stages.
- SID 2 uses the dedicated Dual specialization rather than repeating generic tracker/Song dispatch checks. SID 1 retains the existing fallback and thread-local context; MIDI allocation and sample offsets unchanged.
- Prepare pure pan coefficients once at the original block snapshot cadence. Access bus samples through write pointers; retain exact mixer arithmetic, shared Digi/Fragments and Separate SID Outputs. Short-circuit idle blockers without changing quiet-counter logic or free LFO advancement.
- Keep both processor objects to avoid a high-risk DSP ownership refactor before host profiling. No parameter IDs or defaults changed. Native player, standalone player behavior and tracker arithmetic unchanged.
- New SidLiveDualOptimizationTest: bitwise comparison of all 61,470 table entries, 384,000 mixer/pan, oscillator and idle-state cases. Historical DSP source fingerprint retained. Windows VST3 compilation and actual REAPER CPU still need verification.
- Local verification: all 99 Python workflow checks and 12 targeted C++20 GCC -O2 executables passed (11 prior tests and the new Dual optimization test).
