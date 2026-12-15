# TEST32.43 — C64 cursor, transport and ADSR

- Moving to a Pattern or Song step sets the next manual playback origin, stops full playback and auditions only the selected cell. It never requests a transport seek.
- Space starts from the selected origin and stops full playback; Ctrl+Space is the separate pause/resume command. Explicit temporal scrub remains independent.
- Native ADSR values use hardware nibbles (0–15), including reset defaults. Native audition preserves the programmed release tail rather than cutting it at 350 ms. Waveform Gate intentionally bypasses the normal envelope articulation.
- VST3 and portable player build identifiers updated together.
- Added source-level transport wiring checks and native ADSR register and audio regression tests.
- Windows/MSVC and live NVDA interaction still require verification.
