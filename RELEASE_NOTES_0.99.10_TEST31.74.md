# Biscot1 Synth 0.99.10 TEST31.74

Multi-SID stereo calibration on top of the TEST31.73 exact single-core optimization, shared by VST3 and portable player.

- Preserve traditional PSID/RSID v1–v4 default mix coefficients and the synthesis/filter calibration.
- Explicit v5/WebSID layout gain is `1/max(L+C,R+C)`, where L, C, R count author positions. Previously `1/N`. Common denominator preserves left/right balance; centered-only layouts are unchanged. Balanced 4/8/10-chip stereo increases by 6.02 dB, 15 chips split 8/7 by 5.46 dB.
- Static gain derived from the author layout, independent of pan overrides, mute and audio content. Same matrix for live/trace playback, main, stems, sends and taps. No added dynamics processing or extra latency. User overrides or boosted signals may exceed nominal headroom.
- Linux native SidV5Test and SidExtendedMultiTest passed, including all 240 v5 layout/count combinations, exact legacy coefficients, 10/15-chip rendering, snapshot, slice and trace replay at 44.1/48/96 kHz, and the user-supplied eight-chip tune. Windows build and listening/CPU measurements in REAPER remain to be verified. No musical SID files redistributed.

References: https://github.com/libsidplayfp/readSID/blob/main/SID_file_format.txt (position assignments, no numerical gain requirement); https://github.com/wothke/websid/blob/master/src/sid.cpp (different stereo and mono gain scaling). The Biscot1 coefficient is a local design choice, not a mandated standard.
