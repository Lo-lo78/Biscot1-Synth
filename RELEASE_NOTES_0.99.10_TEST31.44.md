# Biscot1 Synth 0.99.10 TEST31.44

Based on TEST31.43.1. SID Player only; no changes to SID synthesis or trace source formats.

- Silence (keep length) is now normal Master Volume automation, with both endpoints zero. Legacy silence markers migrate on load. The audio/FX mute derives from Master Volume rather than a destructive content flag. Ripple delete is retained.
- Explicit Global scope exits the loop, retains the last selected slice internally and no longer follows the playback cursor. Ordinary song scrubbing leaves local editing. Alt+Q/W recalls the last slice, seeking to its start when returning from Global. Local curve and endpoint writes are forbidden in Global.
- Ctrl+Q/W immediately opens the selected slice boundary dialog or captures a marker in Global. No double-press timer. Pending Start survives explicit slice navigation.
- Ctrl+Space records the actual or pending pause position as the new resume/stop anchor. Space keeps Play/Stop semantics, with positioned resume.
- Ctrl+P edits Intro and Tail. Intro is counted in host samples without advancing the SID, preserved during Pause and included in all audio exports. Normal manual seeks and slice audition skip Intro. Hosted FX are still clocked during Intro, with output muted.
- Playlist row names remain on the accessible list during content changes and dialog focus restoration.

Validation: all 93 Python workflow checks passed; standalone SidSliceContentTest and SidFxLatencyTest passed, including legacy mute migration and exact intro frame accounting. Full Windows VST3 compilation and REAPER/NVDA runtime testing remain outstanding.
