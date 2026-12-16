# Biscot1 Synth and Player 0.99.10 TEST32.53

Second stage of the GoatTracker-inspired C64 optimizer. The existing raw, ordered dictionary and whole-frame affine formats remain available. No changes to the UI, synth DSP, player transport, project format or shortcuts.

## Independent native register programs

- A single 6510 tick follows an ordered register-shape program. Each SID register has its own occurrence stream and private cursor; independent musical effects no longer have to form identical complete frames to share their data.
- Literal sequences, cyclic tables and affine sequences are selected by a host-side byte-cost packer. Long cyclic and affine commands use 16-bit occurrence counts (up to 65,535). The 6510 updates accumulators or reuses the same table instead of storing the result of every tick. Block duration is independently 16-bit; all stream state resets at block entry, including repeats and jumps.
- For nonperiodic smooth values, first- or second-order modulo-256 differences use a 15-entry residual dictionary and nibble indices, with exact literal escapes. Identical encoded streams are shared across registers and blocks. This is lossless at the ordered-register level, including multiple writes to the same register in a tick.
- The 6510 stages the ordered pairs before hardware output. Decoding can change the position of writes within the tick; do not claim cycle-identical audio or physical SID verification.
- RAM reporting includes interpreter, tables, stack-independent workspace and executable image. CPU figures are conservative software estimates, not actual raster-cycle measurements. The independent variant is selected only when it fits, its estimated peak is below 80% of a frame, and it saves more than 128 bytes versus the best available previous variant (or makes an otherwise unexportable tune fit). The compiler compares block sizes and retains the old path for small or expensive traces. The new search is bounded to 65,534 stored ticks, 500,000 writes and 128 distinct ordered register shapes; larger/more varied inputs keep the previous optimizer. Existing extended 51,199-byte memory range is unchanged.

## Benchmarks

User-supplied Prova 6 was reconstructed from its existing PSID trace (528 stored ticks, 932 played ticks) with the same section repetitions. TEST32.51: 7,241 PSID bytes; TEST32.52: 3,801; TEST32.53: 3,625 (3,501 bytes loaded image). The new result was executed through the bundled 6510/reSIDfp emulator and all 932 tick-end register states verified. Host decoding retains ordered values. The estimate for the new peak is 58.08% PAL, compared to approximately 13.50% for the previous packed benchmark; the saving trades RAM for CPU and is not yet a game-CPU optimization. The original source project was not available, so this is not a reconstruction of its high-level instruments or LFO settings.

A synthetic 6,000-tick (~120 s PAL) test combines six independent periodic register streams and interleaved control/ADSR events. Previous staged dictionary image: 33,004 bytes; independent image: 1,565 bytes (including code/workspace). With two additional independent streams on SID 2: 44,008 to 2,110 bytes. These are deliberately periodic regression fixtures, not complete compositions; a complex or imported fragment need not achieve these ratios.

## Remaining work

Native high-level note/instrument/order-list compilation from the tracker source, general LFO waveform synthesis, independent filter/voice effect engines, exact physical/raster timing and relocatable game-music memory placement remain separate tasks. TEST32.53 introduces a native independent-stream representation, not a complete GoatTracker-style source compiler. Windows VST3/portable build and physical C64 playback are unverified.
