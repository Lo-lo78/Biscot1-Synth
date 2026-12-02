# Native SID Player TEST17

- Seek is silent on all buses until the worker reaches the requested position; queued scan samples are discarded before playback resumes.
- F1 Seek Speed (1–64x, default 32x) and Seek Step (1–60 seconds, default 5). Ctrl+Shift+PageUp/Down and Alt+PageUp/Down adjust these settings; editable independently. Varispeed remains in the grid.
- Backspace resets Grid/Value; numeric Edit retains native deletion.
- Off/Play/Pause grid ordering, original normalized host values retained for automation compatibility.
- Alt+P restores last exact player control and per-section parameter after first entry, including editor recreation in the same instance.
- New parameters append to host order and are project-level transport settings. No changes to synth sound, WAV export or per-song mix.
