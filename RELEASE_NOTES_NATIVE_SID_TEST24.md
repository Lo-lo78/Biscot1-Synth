# Native SID Player TEST24 (0.99.9)

- Multiple sorted capture regions per current SID/subsong; reject overlaps, allow adjacent ranges.
- Ctrl+Q Start, Ctrl+W End (loop on), Ctrl+L toggle, Ctrl+Alt+Left/Right navigate; new commands customizable.
- Enter commits all unsaved regions with the current mixer snapshot and selected loop mode, without duplicates. Working markers remain navigable until file/subsong changes.
- Space auditions the selected fragment in Grid and Value; Start/End edits use millisecond precision and clamp at the other boundary. End updates during playback. Start and other edits apply upon preparation.
- Existing preset, playlist, transport, DSP and host parameter IDs unchanged. Preview looping still uses silent seeking and may have gaps. Windows VST3/NVDA require host testing.
