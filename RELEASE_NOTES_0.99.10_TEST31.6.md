# Biscot1 Synth 0.99.10 TEST31.6

- SID Player: preserve explicit Slice Start/End editing across F2–F8, including all filter controls and all physical SID chips. Standard and Keyboard controls are unchanged.
- Prepare temporary register traces on the seek worker, reuse cached earlier C64 checkpoints, and keep reusable trace sources in RAM. Rewind the same register state within the audio buffer at the half-open slice boundary. No permanent fragment is created; Alt+S may reuse the temporary source. Continuous song playback remains native. Delay tails are not forcibly reset at every wrap.
- Reverse scrub: prioritize a longer sequence of backward checkpoints, retain long-range history, recycle redundant local checkpoints and shorten seek-worker lock intervals.
- Added regression checks for all-page curve rows, exact frame boundaries, register capture during silent scanning, deterministic Digi replay and 1/2/3 SID replay, and backward checkpoint coverage.

## Validation and limits

Standalone Linux tests: SidSliceAutomationTest, SidTraceTest, SidMultiDigiTest and SeekFastTest passed. At 44.1/48/96 kHz the temporary Digi source matched 645 native timed writes and reproduced identical dry samples with different render block sizes. The first preparation and uncached seeks are not instantaneous; analog state after a silent scan is warmed rather than reconstructed from every preceding audio frame. A trace beyond the memory budget falls back to native seek. Full VST3 Windows build and NVDA behavior require host validation.
