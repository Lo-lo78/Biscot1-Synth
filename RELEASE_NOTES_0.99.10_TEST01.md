# Biscot1 Synth 0.99.10 — TEST01

Based on the public 0.99.10 release.

- Ctrl+Page Up/Down (tempo), Alt+Page Up/Down (seek step), and Ctrl+Shift+Page Up/Down (seek speed) are now limited to the Player area. Grid/Value/Edit swallow these modified Page keys without changing any parameter. Their custom bindings are also scoped to the Player area. Plain Page Up/Down is unchanged.
- Ctrl+Space toggles Play/Pause, resumes from the current position, and starts playback from Off. Its shortcut ID and host transport values are unchanged.
- Updated About, English and Italian guides, and shortcut labels.
- No DSP, tracker, preset, playlist, or output routing changes.

Validation: all 82 workflow Python checks passed, including new source-level checks for the scoped keys and transport toggle. Windows VST3 compilation and NVDA runtime verification remain pending.
