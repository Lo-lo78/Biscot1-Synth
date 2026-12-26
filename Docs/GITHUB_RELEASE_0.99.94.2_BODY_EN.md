# Biscot1 Synth / Player 0.99.94.2 — DAW transport and Player accessibility

## 0.99.94.2
- Open Folder searches recursively and opens one playlist per directory containing supported, successfully decoded SID/AdLib music. Existing tabs are retained; no empty tabs or symlink traversal. Ctrl+O still imports into the current playlist. Cancellation prevents publishing the new playlists; any already prepared local copies remain in the library.
- Ctrl+F4 closes an unchanged, locked import without prompting. Genuine edits still prompt even after relocking. Older unsaved imports without a baseline retain the conservative prompt.
- Escape cancels Fade and other ordinary Player dialogs and restores focus. An open combo-box dropdown dismisses first.
- New C64 project starts at SID Configuration. Tracker uses its own BPM even when selected as DAW transport target.
- In numeric F1/F2/F3 and frame editors, Up/Down increase/decrease, Page Up/Down use five increments, Home/End select minimum/maximum. The current grid increment is respected. Type directly, Enter to apply, Escape to cancel; text-name fields remain unchanged.

- F1 DAW Transport Target (Synth default, Player, Tracker) is shared across synth chip/mode choices. A saved project restores its choice; instrument presets do not change it. Host Play/Stop is independent of panel selection. Tracker prepares the complete C64 F3 arrangement from the beginning in the existing worker. Local playback stays available when the DAW is stopped.
- Alt+Shift+E exports audio in both players. Successful export announces its path with Open exported audio folder / Cancel; Tab cycles and Escape returns to the playlist. Existing custom shortcuts are preserved.
- Seek announcements are suppressed during playback, restored at Stop/Pause. Ctrl+J reads position, double press opens precise jump; Ctrl+0–9 reads info, double press copies the same field. Auto-repeat is not a double press.
- File > OPL Archive opens the publisher's current full release page (https://opl.wafflenet.com/). No automatic archive download.
- AdLib info includes available GD3 metadata, format, clock, loop and samples; mixed SID/FM-YAM details identify the SID player via SIDId and describe the FM hardware independently. Recover old missing tags by reimporting original files.
- No changes to SID/OPL audio algorithms, gain calibration, C64 compiler or playlist format compatibility. No new decoder formats.
- Ctrl+Alt+K switches keyboard theme; Edit Shortcuts remains available.
- Native C64 DAW playback uses asynchronous preparation, not sample-accurate DAW position sync or validated offline rendering. Windows build, NVDA and DAW integration require validation.
