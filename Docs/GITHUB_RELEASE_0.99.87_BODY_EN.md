# Biscot1 Synth / Player 0.99.87

- Persistent F3 Song transport checkpoints for each reachable order row, plus periodic scrub positions. Full 6510, CIA, SID, pending audio and dither state is restored, not just registers.
- One background scanner, reused across seeks and F1/F2/F3 navigation. Real project edits invalidate the archive; the selected row and urgent seeks are prioritized.
- Independent preview archive for rows skipped by musical End or Loop. Stop, pause, cursor and rewind retain their existing semantics.
- Host RAM only: no changes to the musical resolver, timing, exported PSID/PRG or 6510 code. Shared by VST3 and Portable.

Ctrl+Alt+K switches keyboard theme. Edit Shortcuts remains available.

Validate Windows CI and NVDA before publishing.
