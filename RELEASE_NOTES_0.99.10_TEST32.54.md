# Biscot1 Synth and Player 0.99.10 TEST32.54

## Cycle-aware native 6510 output

The existing compiler precomputes ordered register events and can compress them with raw blocks, dictionaries, affine ramps, and independent register programs. TEST32.53 staged some pairs, but decoder complexity still affected when the SID was first written in a play call. TEST32.54 separates decoding from hardware output for every representation, including raw pairs and ramps.

- Init clears SID hardware as before and prepares tick zero. Each Play emits the prepared ordered pairs, advances the tick counter, and prepares the next tick. The last tick is emitted before stopping; an empty tick remains a real tick. Section repeats and jumps prefetch without adding an extra tick. Multiple writes to the same register are preserved, not collapsed to a single ghost-register value.
- The queue resides in image RAM. Indexed reads cannot cross a memory page, so the common writer has a nominal interval of 28 6510 cycles between adjacent writes. All decoder variants share this writer. No original imported sub-frame timestamps are reconstructed; the native Song compiler and Fragment conversion still quantize source events to video ticks. VIC-II DMA and external interrupts can stretch elapsed hardware time. This is not a claim of waveform identity with TEST32.53 or captured SIDs.
- `Config::bufferedWrites=false` retains the previous driver as a source-level A/B reference. The default is buffered for both preview and exported PSID/PRG; no saved project format changes.
- Independent register programs use sparse block headers: only streams consumed in the block are reset and loaded. The old dense header remains in the reference path. A soft 25% estimated peak target now guides automatic selection across representations; if no candidate can achieve it, lower peak is preferred among fitting candidates. The existing independent-stream 80% ceiling remains. RAM is still minimized among candidates within the target; the optimizer is not a global proof of minimum CPU/RAM.
- CPU estimates account for the next tick's decoding and the current tick's output. Ctrl+T additionally measures actual emitted MOS6510 instructions on demand, on a flat bus, and reports nominal peak and mean for the full initial timeline (plus loop continuation for peak). Current nominal values are available for the matching playing image. The diagnostic is bounded to 65,534 timeline ticks and 12 million CPU events; it falls back to the estimate if not complete. It excludes caller overhead, VIC-II contention, interrupts and other game code. The monitor retains the conservative estimate for budget checks. No measurement runs in the audio callback.
- RAM limit and mapping remain $0801 through $CFFF, including queue and state. No new Zero Page addresses. The player still requires the existing fixed Zero Page range and is not relocatable game music. Standalone PRG and PSID use the same Init/Play routines. The full source-level note/instrument/wave/pulse/filter/speed-table compiler remains future work.

## Reference research

GoatTracker 2.76 describes per-channel buffering and a full-buffered mode that outputs prepared SID data before new musical processing. Its packer specializes the emitted player and eliminates unused/duplicate musical data. Biscot1 independently implements an ordered queue rather than copying the GoatTracker player, preserving repeated writes and the current compositional model.

- https://sources.debian.org/src/goattracker/2.76%2Bds-2/readme.txt/ (sections 5, 5.1 and 6)
- https://github.com/leafo/goattracker2/blob/master/src/player.s
- https://github.com/leafo/goattracker2/blob/master/src/greloc.c
- https://github.com/libsidplayfp/readSID/blob/main/SID_file_format.txt

## Validation

`TrackerC64CycleTest` runs emitted bytes on the bundled cycle-exact MOS6510, logs actual SID bus stores, compares five representations and the TEST32.53 reference across PAL/NTSC and Single/Dual SID, and checks the nominal 28-cycle interval, repeated writes, empty ticks, loop and finite termination, max 252-byte queue and shape-only blocks. It also checks the bounded cycle measurement used by Ctrl+T. This test is wired into Windows CI.

`TrackerC64ProgramTest` ran with actual bundled C64/reSIDfp playback: register readback, repeat/loop, 256 repeats, banked RAM, independent streams, modulation/release, Hard Restart, routing, fragment playback, 396 envelope phases, RMS and exact seek checks passed on Linux. `TrackerC64FragmentControlsTest`, `SidPlayerShapeTest`, `SidResidFastPathTest`, `SidResidFilterTest`, and `SidSingleCoreTest` also passed. All 102 Python CI scripts passed during development. Full JUCE/MSVC build, remaining C++ suite, NVDA and physical C64 tests were not run in this environment.

The 6,000-tick synthetic Single SID fixture uses 1,580 bytes in the selected independent representation (versus 33,069 bytes for the buffered dictionary/affine representation; TEST32.53 release notes reported 1,565 bytes for its independent version). This is a deliberate periodic fixture and not a complete song. Prova 6, Upgrade and Alloyrun were not attached: their RAM, CPU and original timing were not re-measured. No claim is made of GoatTracker-level compression on arbitrary music.

### Measured A/B fixture (390 stored ticks, 780 calls including loops)

Independent register-program decoder, same ordered inputs, block size 255. CPU values below include the test harness's 12-cycle JSR/marker overhead; the Ctrl+T diagnostic subtracts it. PAL and NTSC run the same code, so raw cycle counts match.

| Configuration | TEST32.53 RAM | TEST32.54 RAM | TEST32.53 peak cycles | TEST32.54 peak cycles |
| --- | ---: | ---: | ---: | ---: |
| Single SID | 1662 | 1584 | 3579 | 2677 |
| Dual SID | 2258 | 1997 | 5336 | 3105 |

Other representations can be more efficient for this particular fixture: the staged dictionary/affine driver uses 876 bytes and 885 peak cycles for Single SID, 921 bytes and 994 peak cycles for Dual SID. These are measurements of actual emitted machine code on a flat bus, not C64 raster utilization. The test validates all ordered register writes against the previous driver, and the new driver's write timestamps across all representations. All 102 Python CI scripts also passed after the version and compiler changes.

## TEST32.54 Windows build correction (2026-12-16)

The TEST32.53 GitHub Actions log reported MSVC C1060 (compiler heap exhaustion) in `SidTraceScrubCache.h` while compiling PluginProcessor, TrackerLibraryBrowser, TrackerPatternPanel and TrackerSongPanel. The same cache existed in the first TEST32.54 package. Replace its 512-element nested aggregate with a fixed-size vector constructed once, outside the audio callback. This preserves all checkpoint values, capacity, 50 ms interval, invalidation and lookup semantics without runtime resizing or callback allocations. The Windows CI now explicitly selects the x64-host compiler, limits full/portable build project concurrency to two and disables parallel CL compilation through MSBuild properties. This may increase build time; it does not change release optimization flags, audio or the 6510 generator.

Local Linux C++ build and execution of `SidTraceTest` with `Experiments/SidPlayer/TestTone.sid` passed, including bit-identical scrub continuation and invalidation for nine sample-rate/chip combinations, native Digi events and Mix replay. The native player grid Python check also passed. MSVC itself was not available locally: the next Windows CI run is required to confirm the C1060 correction.

## BuildFix2: CI guard compatibility

The second Windows log stopped before CMake configuration: `verify_hvsc_integration.py` searched for the old exact `--parallel 4` full-build command and raised `ValueError: substring not found`. The test now locates the full build regardless of its parallelism and optional MSBuild flags, and checks that both the HVSC smoke build and execution precede it. The Windows configuration test also guards the x64 host compiler and bounded concurrency for both full and portable production builds. All 102 Python workflow checks passed locally (run in batches). No C++ source, DSP, 6510 generator or build command changed relative to BuildFix. MSVC compilation is not yet verified.

## BuildFix3: sparse Song step capacity

The third Windows log (`logs_134867020057.zip`) confirms the full VST3 build completed without C1060 and the actual 6510/reSIDfp and ordered bus-cycle tests passed. It then stopped at `TrackerSongBankTest.exe` with exit code 1. Reproduced locally on the identical TEST32.53/BuildFix2 Song bank and catalogue: inserting the 129th native automation cell (ID 20018, Fragment Start) failed because the 131-cell catalogue exceeded the old 128-cell sparse-step limit. Raise `maxSongStepCells` to 256, also used by the BTS3 binary Song bank loader. No fixed-size audio array or file format change. The test now inserts the complete catalogue and 18 legacy groups in one sparse step, checks duplicate rejection and exclusive Pattern/Fragment selection, and reports assertion line and expression in Release. This is a real model correction, not a bypass of CI.

Local validation after the correction: 102/102 Python workflow checks and 51/51 C++ test executions compiled with GCC C++20, `-O2 -DNDEBUG` (all 44 executables starting at TrackerSongBankTest through the last workflow C++ test, plus seven additional Song/Fragment regressions). Windows-specific branches, full final MSVC rebuild, artifact packaging and the separate portable build are not validated locally. No changes to the native compiler, DSP, UI or workflow relative to BuildFix2.
