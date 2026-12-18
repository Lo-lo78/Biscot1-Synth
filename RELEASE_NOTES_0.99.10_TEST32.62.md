# Biscot1 Synth 0.99.10 TEST32.62 – Mathematical C64 export, first integration

Fast and Compact now share a Research 10 mathematical kernel, selected from typed musical observations made during the existing arrangement resolution. The generated 6510 routines calculate the PWM/filter oscillator, portamento, triangular vibrato and shared sparse events. Corresponding register streams are not appended. Fast writes directly; Compact stages the same ordered writes at the Legacy nominal offsets. Both must pass the independent 6510 verifier, including zero Zero Page accesses, before selection. Legacy export is unchanged.

This is a **partial generalization**, not a universal mathematical compiler. Eligibility currently requires a finite repeated single-SID PAL Song with resolved release tail, no imported fragments, a supported shared sine routing and constant depths, the supported triangular vibrato and glide/grid shapes. The exact model is derived from source observations, not the project name or a prebuilt SID. Other musical structures, or a failed verification, use the TEST32.61 register-stream backend of the selected profile, never an implicit Legacy export. The export completion announcement and Ctrl+T SID size field identify the backend. No new shortcuts or menus.

## Measured in the integrated C++ regression test

| Project | Profile | SID bytes | Loaded bytes | BSS bytes | Mean cycles | Peak cycles |
|---|---|---:|---:|---:|---:|---:|
| Portamentio original | Fast | 3110 | 2986 | 73 | 1733.04 | 2321 |
| Portamentio original | Compact | 3228 | 3104 | 279 | 2515.88 | 3826 |
| Portamentio four repeats | Fast | 3112 | 2988 | 73 | 1741.06 | 2321 |
| Portamentio four repeats | Compact | 3230 | 3106 | 277 | 2534.65 | 3826 |
| Bassoloso2 (stream fallback) | Fast | 7917 | 7793 | 114 | 666.31 | 3151 |
| Bassoloso2 (stream fallback) | Compact | 4570 | 4446 | 473 | 2188.63 | 8408 |

PAL nominal percentages for four repeats: Fast 8.86% mean, 11.81% peak; Compact 12.90% mean, 19.46% peak. The extra 44 bytes in Fast versus Research 10 are the standalone PRG bootstrap included in the shared image. Compact is larger than Fast for this arrangement because it preserves nominal buffered timing. No RAM is borrowed from Zero Page by SID Init/Play. The PRG bootstrap is separate from those entry points.

The original and four-repeat projects passed exact register/value/order verification (16,772 and 32,764 writes respectively). Four-repeat stress test executed 10,000 calls for each profile, with zero Zero Page reads/writes. Compact matches nominal cycle offsets; Fast does not. This is not a PCM-equivalence or physical C64/IRQ/VIC-II test. Synthetic single/dual PAL/NTSC finite/loop, 126-write frames and 256-repeat regression tests passed using the existing stream fallback. Legacy duration metadata and loop properties checked in the same suite. GCC C++20 standalone regression built and run; full Windows VST3/Player and physical C64 not tested here. Private benchmark music is not shipped.

## Next step

Generalize the mathematical kernels independently across simpler/no-modulation patterns, other LFO routings, instrument changes, multi-Song, fragments, PAL/NTSC and dual SID. In particular Bassoloso2 still needs optimization. Do not equate this first successful integration with complete coverage.
