# Biscot1 Synth 0.99.10 TEST31.73

Single-core SID DSP optimization, shared by VST3 and portable player. No new threading, latency, quality modes, filter equations, mix normalization or live MIDI synth changes.

* Exact digital clock jumps between audio samples (same oscillator, noise, ADSR, TEST, sync and register-read behavior). The per-cycle DAC and sample phase accumulation order is retained.
* Reuse identical left/right filter work only when the input and actual histories match, copying the resulting state to the other channel. Divergent channels keep independent processing. No reduced filter clock or sampling rate.
* Add `SidSingleCoreTest` to Windows CI, comparing all 26 audio channels bit-for-bit against cycle-by-cycle rendering, plus snapshots and register reads. Tested on Linux at 44.1/48/96 kHz, both models and filter engines 0/1/5/6 (24 combinations, 6000 write/clock intervals each).
* Native regression executables passed: SidV5Test, SidExtendedMultiTest (including real user-supplied eight-chip tune), NativeSidSessionTest, SidSliceAutomationTest, SidOfflineRenderTest, SidPlayerGridLayoutTest, SidPlayerSessionTest. Windows VST3/portable build and real-time NVDA/REAPER behavior still need user verification.

Linux Release (GCC -O3), 48 kHz, reSIDfp Default, all sources on Main, 256-frame render blocks for about 3 seconds of audio; wall-clock times include hashing 26 outputs. Baseline 31.72 vs 31.73 in seconds: 10 WebSID 2.55/1.20, 10 v5 2.48/1.31, 15 WebSID 3.72/1.89, 15 v5 4.37/1.82, The Tuneful Eight 2.58/0.97. All five output hashes matched their baseline. Timing varies by machine and load; these are not DAW CPU measurements. Real music and diagnostic SID files are not included in the source archive. Mixer gain adjustment is deferred to keep this comparison controlled.
