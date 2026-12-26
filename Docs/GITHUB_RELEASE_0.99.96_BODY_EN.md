# Biscot1 Synth / Player 0.99.96

26 December 2026 — based on 0.99.95.

- Unified F4 master grid with all present SID chip volumes, Yamaha volume on FM songs, Song Volume and stereo controls; correct numeric speech for SID Chip Volume.
- F1 Sound Chip has silent, non-cyclic bounds and actual Home/End limits.
- Yamaha F3: 36 real independent stereo voice sends, four FX slots by nine OPL2 channels. Default 0% preserves prior mixes; Send mode honors voice/master gain, pan, mute and solo. Audio export uses the same taps. Rhythm mode follows the nine YM3812 channel grouping (paired percussion voices stay in their hardware channel).
- R repeats the selected song until selection changes; Ctrl+R repeats the open playlist until toggled or closed. Both are runtime only, even when locked, and require a finite song end. The same-song repeat restarts the existing session; other playlist transitions follow the existing player path. No export repeats.
- Ctrl+F4 is silent once no playlists remain.
- Scrub zoom: plus/minus, 0.001–30.000 seconds, 1/2/5 ladder. Alt+V manually edits up to three decimals. The separate slice scrub interval and retired host seek IDs are preserved.
- Tracker, 6510 compiler, stored mixer gain calibration and MIDI synth unchanged.

Windows CI and NVDA/REAPER verification are required before tagging.
Ctrl+Alt+K switches keyboard theme; File > Edit Shortcuts configures commands. Alt+Shift+M opens menus.
