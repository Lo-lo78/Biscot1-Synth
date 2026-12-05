# Biscot1 Synth 0.99.10 TEST31.17

- Alt+Page Up/Down in Player FX Grid/Value adjusts by 40 steps.
- Final editor keyboard boundary absorbs unhandled keys without creating dummy shortcut assignments; unhandled plain Escape can still leave the main editor. Native Tab traversal is preserved.
- Dedicated modal keyboard boundary and explicit text-field Escape/Return callbacks cover Player trims, pauses, slice edits, playlist names, export and Digi address dialogs.
- No DSP, FX routing, automation, latency or playlist-format changes. The host can still intercept shortcuts before delivering them to the plugin; Windows/REAPER/NVDA runtime testing is required.
