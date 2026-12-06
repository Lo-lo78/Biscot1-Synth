# Biscot1 Synth 0.99.10 TEST31.26

- Full independent VST3 chains per song, including slot identities, ordering, state, bypass and grid settings. Older shared racks are migrated in memory. New songs have empty slots. Song-specific export and routing are preserved.
- Playlist tabs: Ctrl+N appends, Ctrl+Tab / Ctrl+Shift+Tab switch without wrapping, Ctrl+F4 closes with Save / Discard / Cancel when dirty. External playlist files remain explicit-save only. Inactive tabs are part of the REAPER project state.
- Playlist title type-ahead follows classic Win32 ListView prefix and repeated-letter cycling with a 1000 ms per-key timeout. Digits and Space retain their original commands.
- New editable playlist shortcuts and portable type-ahead/tab-order regression test.
- VST3/REAPER/NVDA runtime and Windows build require verification.
