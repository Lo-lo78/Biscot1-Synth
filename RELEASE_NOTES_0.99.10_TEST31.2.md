# Biscot1 Synth 0.99.10 TEST31.2

Based on TEST31.1 (including its shortcut-test fix).

- Ctrl+Comma seeks to the selected slice Start, preserving the loop setting.
- Ctrl+Period seeks to the exclusive End, disables looping, exits cached trace audition, pauses the player and restores global editing.
- The exact End remains available for Ctrl+Q while paused, so a new slice can start directly at the previous End even when it is between audio frames. No artificial gap or changes to existing boundaries.
- Both commands are configurable in Edit Shortcuts and work in the player area and parameter grid.
- Added regression checks for adjacent markers, legacy fractional millisecond boundaries and shortcut assignments; updated command counts.
- No DSP, playlist format or automation-curve changes.
