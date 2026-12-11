# Biscot1 Synth 0.99.10 TEST31.89

## SID Player: exact static render controls — phase 2

Per-chip and per-voice exact-key caches reuse pitch ratios, noise ratios and filter I/O gain conversions. Unchanged voice ratios no longer recalculate digital frequency. All routing, register writes, seek restores and slice control application remain active.

Preserves all seven live synth optimization phases. Windows VST3 and REAPER performance require host validation.
