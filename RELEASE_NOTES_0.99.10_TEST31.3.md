# Biscot1 Synth 0.99.10 TEST31.3

Based on TEST31.2.

- Ctrl+Alt+Backspace confirms deletion of the selected slice and all its lanes, in both player and grid. The confirmation identifies the original interval and song. Existing imported fragments are not removed. Loop is disabled and global editing restored. Playlist saving follows the existing dirty/autosave path.
- Manual seeks and explicit slice boundary jumps set a per-song RAM-only return point. Space stops at this point and next Space resumes there. Internally a positioned stop uses Pause, while Ctrl+Space remains ordinary pause/resume at the current playhead. Host Off remains a normal stop.
- Changing song, ordinary stop and Ctrl+Backspace reset the scrub return point.
- Updated shortcut count and regression tests for deletion, session-only return point, and independent song selection. No synthesis DSP or playlist schema changes.
