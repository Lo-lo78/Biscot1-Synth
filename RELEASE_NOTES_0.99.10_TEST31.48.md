# Biscot1 Synth 0.99.10 TEST31.48

- Player-only monitoring metronome, off by default. Ctrl+Shift+M toggles; a double press within approximately 320 ms opens accessible numeric settings without toggling. Customizable shortcut, shared with the FX area.
- Volume, meter numerator and denominator, subdivision, accent level (zero disables the accent), normal/accent pitch and click length. Settings are per instance and session-local, not serialized to playlist or synth presets.
- Uses BPM from the VST3 host on audio callbacks, with no change to SID speed. No manual BPM or PPQ synchronization; no audible click when no valid BPM has been received. The last valid BPM is retained if a later callback omits tempo. Click starts on a downbeat and resets when player playback stops, pauses or waits for a seek.
- Output Main only, after internal and hosted effects. Not part of offline playlist export, capture or synth processing; disabled when the host reports non-realtime rendering. Real-time host recording/rendering may include the audible monitoring click.
- New standalone metronome timing regression test added to CMake and CI; shortcut counts and tests updated.

Validation: the standalone C++ test passed at 44.1/48/96 kHz, including meter/subdivision timing, live BPM change, parameter packing, mute and disabling accents. All 93 existing Python workflow script invocations passed locally. Full Windows JUCE/VST3 compilation, REAPER tempo reporting while stopped, key handling, NVDA and audible monitoring remain to be tested.
