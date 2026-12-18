# Biscot1 Synth 0.99.10 TEST32.61 — C64 Native Export

First integrated, general-purpose implementation of the new C64 export interface and zero-page-free engine. This is a development build, **not** the final optimized Research 10 migration. VST3 and portable use exactly the same offline worker, musical resolver, compiler and report.

## How to use
In the Commodore 64 Tracker, enter F2 Song and press Shift+Enter (or the configured Export command). The menu offers six explicit exports: SID or PRG, each Fast, Compact and Legacy. The existing Open SID and project commands remain. Fast uses direct 6510 writes and may change intra-frame register timing compared with Legacy. Compact selects the smallest RAM candidate among the new buffered implementations, preserving Legacy's nominal ordered write timing. Legacy retains the original TEST32.60 exporter and preview remains on its original quick backend. On an unsupported native arrangement, the worker reports an error, never silently switches to Legacy. Re-export by selecting Legacy explicitly if necessary.

Ctrl+T, Left/Right: the first five fields retain the preview RAM/CPU diagnostics. Field 6 reports the exact PSID size of the most recent successfully compiled export for the current project revision, or the Legacy preview estimate. Further fields report loaded RAM (excluding the PSID header), BSS including reserved alignment, distinct Zero Page bytes, measured mean and maximum CPU (nominal), and write timing. A stale report is not reused after a project edit. Legacy Zero Page and CPU are measured only when the measurement completes. Progress and cancel remain available during offline work.

## Engine and compatibility
- Typed musical input from the existing tracker resolver: retains the complete ordered frame stream, repeated values, HR/Gate/Test/ADSR events, exact section repeats, loop targets and duration.
- Generic register stream separation, exact modular constant/affine packets, biased residuals with first/second differences, immutable ROM substring sharing, common shape dictionary and optional specialized direct absolute SID-write blocks. Unused stream/decoder state is omitted where possible.
- Ordinary RAM below BASIC ROM; no Zero Page access by native Init/Play; BSS excluded from the loaded PSID/PRG and initialized by Init before use. PSID free-page range excludes both the image and BSS, reserving room for the host driver's relocation. Self-modifying code stays within the owned writable image. Standalone PRG BASIC SYS loader sets the processor port to map I/O/disable BASIC and polls the raster; this loader is not part of PSID Init/Play.
- Native candidate accepted only after actual bundled MOS6510 execution against the source, including complete ordered register/value parity, nominal CPU budget, poisoned BSS/ZP and re-Init on the same self-modified image. Compact additionally verifies first and adjacent ordered write cycles (40 + 28*n harness cycles). VBI timing is nominal; VIC/CIA stalls, analog SID behavior and IRQs are not modeled by the flat bus.
- No changes to the musical algorithms, native project format, Synth, regular SID Player or Digi Tune. No changes to shortcut IDs, editing, grids, focus/cursor logic or NVDA announcements other than new export labels and monitor fields.

## Actual benchmark results (GCC, local bundled MOS6510)
The 66-second Portamentio project was configured for four repeats (3335 Play frames, 32764 writes). Percentages use 19656 nominal PAL cycles/frame. BSS includes padding; loaded RAM = PSID bytes minus its 124-byte header. All values are bytes unless indicated otherwise.

| Portamentio | PSID | Loaded RAM | BSS | Total owned RAM | ZP | Mean CPU | Peak CPU |
|---|---:|---:|---:|---:|---:|---:|---:|
| Research 10 checkpoint | 3068 | 2944 | 73 | 3017 | 0 | 8.86% | 11.80% |
| TEST32.61 Fast | 13772 | 13648 | 114 | 13762 | 0 | 4.39% | 22.09% |
| TEST32.61 Compact | 9922 | 9798 | 497 | 10295 | 0 | 12.29% | 44.37% |

Fast changed the nominal cycle positions of all 32764 writes; Compact changed none. Both passed 10000 Play calls and re-Init. Bassoloso2: Fast 7917 SID bytes, 7907 RAM, BSS 114, mean 666.31 cycles, peak 3151; Compact 4570 SID bytes, 4919 RAM, BSS 473, mean 2188.63 cycles, peak 8408. Both zero-page-free. Full real libsidplayfp/reSIDfp playback reached all 3335 and 929 frames respectively, without render failure (both profiles). These are not PCM equivalence or listening tests.

The new engine also passed synthetic Single/Dual SID PAL/NTSC loop and finite arrangements, 256 repeats, more than 255 write shapes, 126 writes/frame, and 24 actual tracker fixtures covering linked/nonlinear Song chains, HR, modulation during release, automation and fragments. The Legacy resolution preflight reproduced 52 SID/PRG files byte-for-byte against frozen TEST32.60; Dajece comparison was binary-only because no editable Dajece project was supplied. The reference Research 10 and the earlier research work remain separate, not copied into the production engine as a song-specific exporter.

## Limitations and next work
The new engine is a generalized exact **register-stream** compiler, not yet a full note/LFO source-level compiler. It uses ideas from Luca's Research 07–10, not the specialized Portamentio generator. The size and peak CPU optimization targets for Portamentio are not met; Compact prioritizes RAM subject to preserving nominal timing, so on some small compositions it may use more RAM than Fast. Continue with source-level note/portamento/LFO tables, reusable mathematical kernels and reduction of section-entry peak cost. Explicit native limits include 254 section descriptors, 65534 stored frames per section, 126 writes per frame, writable RAM/driver reservation and a bounded verification budget. If an arrangement does not pass, export it via the explicitly selected Legacy profile rather than dropping musical data.

Local GCC standalone compilation, tests and libsidplayfp/reSIDfp playback were executed. There was no complete JUCE Windows/MSVC VST3 or portable build in the local environment, no NVDA runtime test and no real C64 hardware validation. GitHub Actions builds both products on a normal push, with new regression executables. Verify Fast sound (Gate, Test Bit, ADSR, Hard Restart) by listening and compare to Legacy and Compact before distributing a SID. Compact nominal timing equality does not guarantee bit-identical PCM in the full emulator or on real hardware. PRG machine execution on real hardware is not yet demonstrated.

Thanks to Luca for the foundational Research 07–10 optimizations: Zero Page, BSS, self-modifying code, direct SID stores, shared mathematical routines and musical data organization.
