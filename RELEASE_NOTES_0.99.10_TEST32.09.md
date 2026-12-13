# TEST32.09 — Independent Dual SID Sound Tracker

- Two independent MIDI-triggered Pattern transports using the existing synth engines and shared compiled Pattern bank; per-chip Pattern, root, transpose, loop, speed, sync and BPM.
- Same or different existing MIDI channels. Existing per-chip synth trigger, pedal and portamento control each phrase. Hybrid Tracker / Unison or Chord; Chord 6 remains a shared mode and excludes Tracker.
- New append-only IDs 3024–3031. Legacy shared Tracker states initialize both Pattern settings from the previous shared settings. Existing normal mode IDs and ranges are unchanged.
- No changes to the Pattern/Song editor, Pattern format, player, or optimized normal synth render path.
- Windows build, NVDA and audio validation still required.
