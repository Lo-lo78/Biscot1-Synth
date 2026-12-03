# TEST25 — SID slice navigation and shared source storage

- Ctrl+Alt+Left/Right: previous/next selected slice in chronological order.
- Ctrl+Alt+Up/Down: nearest previous/next slice relative to the playhead, including pending seeks; skips the current slice when inside it. Silent boundaries and unchanged focus. Customizable in Edit Shortcuts.
- Existing Ctrl+Q/W, Ctrl+L, Enter batch capture and normal Ctrl+Left/Right time seeking remain unchanged.
- Distinct embedded SID programs are shared by all fragments that use them. Presets now store a source table and per-fragment references. Older embedded-SID presets remain readable. Earlier builds cannot read the new source-table layout; keep an older preset copy when downgrading.
- No DSP or trim changes. Technical limits remain 65535 regions/fragments, 16 MiB of distinct SID programs, and 3600-second capture timeline.
- Standalone test: 1000 ordered non-overlapping slices, nearest navigation from gaps, shared source including repeated 32 KiB data, original fragment resynthesis at 44.1/48/96 kHz. JUCE/Windows preset reload and NVDA still require host testing.
