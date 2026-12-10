# 0.99.10 TEST31.61

- Accept raw decimal seconds from Ctrl+J directly in both playlist trim fields (Enter on a song), in both the VST3 and portable player.
- Preserve legacy M.SS, M:SS and optional milliseconds, and keep the existing empty-field and zero-Start semantics. A single dot followed by two digits retains M.SS; use three decimal digits or a comma for fractional seconds.
- Add C++ parser regressions for round-trip values, zero, invalid inputs, overflow and trim ordering. No changes to saved playlists, playback or seek implementation.
