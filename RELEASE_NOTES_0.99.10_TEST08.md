# Biscot1 Synth 0.99.10 TEST08

- Fast reverse seek using up to eight independent C64 checkpoint sessions, prepared off the audio callback in bounded background batches. The closest usable state is restored before the target, with normal final DSP warm-up. No PCM cache, no changes to normal playback DSP. A cold seek without a suitable checkpoint still scans from the start.
- Native fixture benchmark: seeking to 60 seconds took about 635 ms cold and 50 ms from a prepared checkpoint near 55 seconds. Audio matched between these two test runs; results depend on tune and CPU.
- Player list entry prefixes the current row with `List.`; subsequent row navigation uses the ordinary name. Grid and Info retain their short announcements.
- Grid/Value/Edit: Ctrl+Left/Right seek, Ctrl+Up/Down previous/next track. Other player controls: Left/Right seek, Ctrl+Up/Down current song volume (locked songs protected). Separate editable shortcut scopes; existing shortcut IDs retained.
- Ctrl+Alt+K Standard/Keyboard theme in SID Player, Digi Tune and SID Fragments, with per-page/section persistence. Standard grid unchanged.
- Local native and shortcut regression tests; full Windows VST3 and NVDA behavior require host verification.
