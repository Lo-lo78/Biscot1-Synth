# TEST31.10
- Delete skips locked SID playlist entries, including mixed selections. The processor enforces protection independently of the UI.
- Ctrl+Alt+S locks all marked songs if any are unlocked; if all are locked, unlocks all. Pause rows are ignored by this command.
- Ctrl+N still detaches the entire playlist without writing to disk. Explicit save only.
- Source-level player and fragment checks passed; Windows build and NVDA runtime not tested.
