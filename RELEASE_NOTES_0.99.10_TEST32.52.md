# Biscot1 Synth and Player 0.99.10 TEST32.52

First stage of the native C64 music optimizer, inspired by GoatTracker's shared tables and incremental effects. The compiler compares complete executable sizes against the existing ordered register stream and selects the smallest CPU-budget-compatible representation. No new UI settings or parameters.

- Shared ordered register templates with constant values factored out.
- Optional staged templates, including ADSR/control writes, replayed in the original order at nominal raw-pair spacing. Their decoding latency within a tick may differ; no bit-identical audio or cycle-exact timing claim.
- Native 6510 byte-affine sequences use an initial value and an increment, instead of storing every intermediate frame. Only exact sequences with safe, distinct registers are eligible; 8-bit wrapping is preserved. Scratch state resets at each block entry and repeat.
- PSID/PRG music image can occupy $0801–$CFFF (51,199 bytes). Large programs bank out BASIC during play and restore the caller's $01 and interrupt flags. I/O and KERNAL remain visible; no use of RAM beneath I/O or KERNAL. Existing zero-page locations remain in use; dictionary additionally uses $F9/$FA. Relocatable game-specific export is not yet implemented.
- Host-only ordered frame decoder supports both formats. RAM and conservative cycle estimates include code, data and scratch storage.

Benchmark: the supplied Prova 6 PSID (7,241 bytes) was reconstructed as the same 528 stored frames / 932 played frames and recompressed to 3,801 bytes (3,677 bytes loaded RAM, including the duration metadata). All ordered register writes were compared at host level and the 932 played frames were checked against actual 6510/reSIDfp register readback. Estimated peak CPU 13.50% PAL. This is a recompression of the exported trace, not a reconstruction of its source project.

Native C64 regression executable passed, including dedicated dictionary/affine and >38 KB RAM tests, PAL/NTSC, single/dual SID, repeat/loop, hard restart and seek. Windows build and physical C64 playback remain unverified. A full note/instrument/order-list compiler, independent modulation streams and configurable game-music memory placement remain future architectural work.
