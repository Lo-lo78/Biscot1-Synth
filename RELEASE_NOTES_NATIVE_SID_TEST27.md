# TEST27 — Autonomous synthetic SID fragments

- Capture the chip snapshot and cycle-timed register writes only inside each selected region, including D418 Digi. No SID program or PCM retained for new fragments.
- Capture once on a cancellable worker; all marked intervals are collected in one pass. Completion is announced in the player or main editor.
- Reconstruct using the existing register-driven Biscot1 DSP, including combined waves, filter, routing, tempo and effects. Live edits remain supported. Prepared loops rewind the register cursor and initial chip state without an emulator seek or worker request; edited Start prepares a new trim checkpoint.
- Preset storage uses a versioned little-endian trace codec; old source-based descriptors are still readable. New traces cannot be read by older versions. Recapture legacy fragments to use the autonomous engine.
- Start and End are constrained to the actual captured interval. To expand beyond it, capture again in the player. A combined 32 MiB trace payload limit prevents unbounded preset growth.
- Note On still uses the existing single-voice preparation worker; no claim of sample-accurate MIDI onset. Capture uses the selected current mixer settings, not historical host automation. Delay history before Start is not retained; initial filter/output state at a different sample rate is approximate. No changes to the main synthesis tone or SID Player transport.

Local validation: six C++ programs passed (SidTraceTest, SidFragmentTest, NativeSidSessionTest, SidOfflineRenderTest, SidDigiSamplerTest, SidRegisterSynthTest). SidTraceTest includes a late cut at 30 seconds, codec round trip, loop rewind, trim checkpoint, live edits, actual C64 volume DAC writes, exclusion of gaps and cancellation. Windows JUCE/VST3 and NVDA still need verification.
