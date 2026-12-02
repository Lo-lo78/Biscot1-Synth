# Native SID Player TEST12 — 0.99.9

- Open SID is the initial focus. Successful SID imports focus the playlist; cancelled dialogs retain prior focus.
- Playlist rows: title, subsong count, current subsong duration.
- Alt+L toggles Grid/Player, remembering the previous focus in each area.
- 18 scoped customizable commands in Edit Shortcuts. Main-window bindings stay independent. Pause is keyboard-only; Stop and Close buttons removed.
- Ctrl+Up/Down selects file; Ctrl+Shift+Up/Down selects subsong without moving focus. Play/stop state retained.
- Ctrl+Left/Right seeks 5 seconds by silently executing the C64. Backward seeking resets and replays in bounded timer chunks. Delay tail cleared.
- Existing DSP, parameter IDs, preset and per-song mix serialization unchanged.
- Native C++ tests cover discard/restart seeking, register synth, lengths and output routing. Windows VST3/NVDA still require real host verification.
