# TEST32.56 — Native occurrence programs and SID size monitor

Based on TEST32.55. Adds an exact alternative 6510 backend that reconstructs per-occurrence streams using first/second-order modular recurrences, periodic tails, packed dictionary/direct residuals and exceptional literals. Reuses identical immutable data and phrases, splits near-identical repeated sections at exact differences, and specializes constant/aliased writes. The existing ordered buffer and previous decoders remain available. No change to tracker musical evaluation or project format. Selection uses the existing conservative 25% peak CPU target and a minimum 64-byte saving for the additional candidate.

A supplied musical benchmark (not bundled) produces a PSID of 3956 bytes instead of 5350, a 26.06% saving. RAM image: 3832 vs 5226 bytes. All 7991 ordered bus writes, including nominal cycle offsets, match TEST32.55. Measured nominal PAL peak: 4517 vs 2483 cycles; mean: 2405.07 vs 1091.43 cycles over 929 ticks. This is a RAM/CPU tradeoff, not a CPU speedup. Measurements exclude VIC-II contention and host interrupts. The 1 KB goal and source-level note/instrument compilation are not yet achieved.

Ctrl+T adds a sixth accessible field for the exact PSID file size (bytes and KB, 1024 bytes per KB). The same compiled arrangement is used to calculate the size; invalid RAM/CPU budgets are reported. Existing fields and navigation remain unchanged. No new shortcut or file format.

The cycle regression exercises both native field strategies with Single/Dual SID, PAL/NTSC, repeated and empty writes, arrangement transitions and measured CPU bounds. Windows build, NVDA and physical C64 playback remain to be verified.
