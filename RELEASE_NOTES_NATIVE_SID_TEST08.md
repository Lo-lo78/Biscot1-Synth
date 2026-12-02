# Native SID Player TEST08 — 0.99.9

- Saw+Pulse: register playback uses the SID pulse comparator polarity, DC correction and a conservative gain trim. Other synth waveforms unchanged.
- Accessible current row title on SID List, like Edit Shortcuts.
- Cutoff Offset: 0.01% increment, decimal edit with comma/dot.
- Per-playlist-row mixer/effect settings stored in playlist XML and DAW state, excluding SID Trigger.
- Independent LP/BP/HP mode gains in both synth and player (0–400%; defaults 100/150/125). LP unity path unchanged; BP/HP intentionally raised for older presets.
- Existing host IDs/order retained; new parameters appended. Host automation may override recalled settings.
- Standalone DSP and native C64 playback tests passed. Windows VST3/NVDA and playlist state round-trip need host validation.
