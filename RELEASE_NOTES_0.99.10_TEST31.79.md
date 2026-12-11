# Biscot1 Synth 0.99.10 TEST31.79

- Playlist close (Ctrl+F4): Escape now has a listener on the actual modal and each child control, plus a focused/topmost Windows-only physical key fallback. Cancellation leaves playlist and edits intact. Windows/NVDA behavior still needs practical verification.
- reSIDfp: reuse a demonstrated exact fixed point across samples with unchanged integer input, resistor count, resonance, model, curve and cutoff. All capacitor states, voltage taps and fractional clock remain exact. Non-default 6581 range uses the previous solver. The cache is derived and is not serialized.
- Native player: skip unused conversion of float frames to mono PCM16; preserve buffer presence and sample count for libsidplayfp cycle playback. No code calls the legacy PCM mixer. Reuse unchanged mix coefficients for each render call; pending audio and float mix order are untouched.
- No approximations, new latency, resampling, mixer changes or changes to live Dual SID controls. The experimental inline solver was discarded because performance gains were inconsistent.

## Offline benchmark (Linux GCC 14 Release)

Same 240128 samples at 48 kHz, reSIDfp Default enabled on all chips, Main routing, 26 float channels hashed. Mean of two runs per build, including hash and output copy overhead. The six input files were supplied by the user or synthetic fixtures; none is redistributed. Times are not REAPER CPU percentages.

| Fixture | TEST31.78.5 seconds | TEST31.79 seconds | Time saved | Matching hash |
|---|---:|---:|---:|---|
| A-D Hammer 4SID | 0.919 | 0.865 | 5.8% | 95edeabe32548f6f |
| The Tuneful Eight 8SID | 0.890 | 0.893 | -0.4% | a6c3f571dc7e5e4a |
| 10SID WebSID | 1.852 | 1.763 | 4.8% | d32763c875e67d45 |
| 10SID v5 | 1.915 | 1.855 | 3.1% | d32763c875e67d45 |
| 15SID WebSID | 2.706 | 2.628 | 2.9% | 1b1a2e38caf22b97 |
| 15SID v5 | 2.685 | 2.640 | 1.7% | 1b1a2e38caf22b97 |

Reproduce using the optional `SidNativeWorkBenchmark` CMake target (copy the test to the prior source and compile it against that version as well). Variability is significant, particularly on the 8580; no universal speedup claimed. Exact per-cycle filter state and per-frame output comparisons passed in SidResidFastPathTest and SidSingleCoreTest. SidExtendedMultiTest and SidV5Test passed. Full Windows VST3/portable build and NVDA testing remain outstanding.
