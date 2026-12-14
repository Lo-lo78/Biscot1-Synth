# TEST32.20 — SID Fragments MIDI mode (experimental)

Based on TEST32.18 Build Fix 2; excludes the discarded TEST32.19 changes.

- Single SID MIDI Mode: SID Fragments, after Tracker. Select a register capture from Alt+S, even if unmapped. Fragment Root Note defines chromatic pitch, default C4 (MIDI 60). MIDI channel 1, monophonic performance voice; existing mapped instruments retain channels 4 and 5 by default.
- Alt+H cycles the available captured chips in the synth grid (up to 15), announcing chip, parameter and value. Alt+S keeps its chip selector. Both editors share fragment sound settings.
- All nine digital noise controls per operator, Noise Character/Pitch, selective waveform replacement and supported player mix controls are available. Global fragment AHDSR, loop, pan, trim, velocity, Op1 legato/trigger, portamento, sustain pedal and pitch bend are connected. Original register events remain the source of the sound.
- Legacy whole-program descriptors must be recaptured as register traces for the new mode. LFO, cross-modulation, synth arpeggiator and independent synth operator AHDSR are not yet connected. No Dual SID Fragments mode. Fragment controls are stored with the capture rather than exposed as new host automation IDs.
- Full Windows VST3 build, NVDA and audio/CPU validation are required. The initial selected trace is prepared asynchronously; simultaneous mapped-fragment and synth-fragment playback can increase CPU use.
