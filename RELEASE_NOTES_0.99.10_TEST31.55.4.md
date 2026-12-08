# Biscot1 Synth / Player 0.99.10 TEST31.55.4

- Fix explicit Open Playlist reusing a stale in-memory tab instead of reading the selected file. Shared validated disk reader for both targets.
- Reload matching clean tabs in place. Preserve divergent copies with unknown or dirty status as detached tabs, so local edits cannot be silently discarded or overwrite the reopened file.
- On normal portable shutdown, record whether a named playlist is clean in the private session snapshot only. On startup, refresh clean playlists from their current local files if changed; preserve dirty and legacy snapshots. Undo/Redo never refreshes from disk. No automatic playlist file writes.
- Show the actual restored slice count in Info, for SID and captured Mix items.
- Same public playlist and multi-playlist formats; no changes to slice automation IDs, shortcuts, or sound algorithms. Update the standalone version string.
- Validation: 95 workflow Python checks; SidSliceContentTest with 30 densely automated intervals and stopped navigation at 44.1/48/96 kHz. Separately checked a user-provided playlist (not distributed): all 34 regions and 5,343 automation lanes accepted by the shared C++ region/automation model. Windows JUCE build and interactive cross-target open/session behavior not run locally.
