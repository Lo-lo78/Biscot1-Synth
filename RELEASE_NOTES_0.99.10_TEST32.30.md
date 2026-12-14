# TEST32.30 — Player waveform None

- All 720 Player waveform and exact replacement controls (15 chips, three operators, 16 controls each) now offer None before Original SID, including slice automation.
- Raw values remain 0 (Original) and 1–15 (SID masks), with -1 for None. Old playlist values and slice endpoints are unchanged. Existing normalized host waveform automation may need remapping because of the extra step.
- Full Waveform None uses the same audio mute path as SID Fragments; exact replacement None suppresses only that original waveform mask, respecting existing TEST/THCM protection. Original audition is unchanged. Live, offline and loop preparation use the same semantics.
- Fix shared register-renderer replacement limit: sentinel 16 (None) was incorrectly clamped to 15 (All) in TEST32.29.
- No new parameters or changes to the Synth/Tracker. Windows build and NVDA listening tests remain pending.
