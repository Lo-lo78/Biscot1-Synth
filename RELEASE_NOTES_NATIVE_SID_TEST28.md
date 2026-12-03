# Biscot1 Synth 0.99.9 — TEST28

- Record live SID register traces for immediate cached slice loops, with no C64 preroll on repetition. Uncached or interrupted ranges retain the previous seek fallback.
- Separate editor audition contexts (Digi, Fragments, SID Player) from normal synth MIDI routing. Unmapped notes no longer get consumed just because a sample library exists.
- Playlist MIDI key ranges: Alt+Enter on the song list. Note On starts a whole SID; no transposition or Note Off stop. Loading runs on the message thread, not sample-accurately.
- Ctrl+Alt+S locks/unlocks a SID and hides its editable grid; Ctrl+Alt+Shift+S toggles playlist auto-save. Explicit Save As remains available. Default unlocked and auto-save on; application-level protection.
- Existing synth presets, captures, tracker, parameter IDs and DSP retained. Windows VST3/NVDA runtime testing pending.
