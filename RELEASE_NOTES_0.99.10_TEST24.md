# Biscot1 Synth 0.99.10 TEST24

Based on TEST23. Standalone SID Player; no playlist MIDI or host timeline synchronization.

- Each playlist row stores its complete mix (including master and width), Seek Step, length mode, trims, lock and slice coordinates. Legacy shared length mode and seek step are migrated to existing rows. New rows start with independent defaults. Transport remains a command, not a saved mixer value.
- Grid/Value/Edit focus temporarily suspends finite playback end and automatic song advance. Ctrl+M explicitly enables the same editing mode. Leaving the grid restores the current song’s saved length behavior, including explicit End. The override does not change playlist data or render length.
- F9 toggles Original/Compare in the player. A UI-only SID Compare entry in F1 exposes the same switch without changing existing automation IDs. Original is read-only for mix and trims; it uses the original SID and factory playback defaults. The switch is retained when changing songs in the same playlist. Export and saving use the working mix even during Original. Toggling can trigger a seek/reconstruction and disables the active slice preview loop; markers are retained.
- Playlist metadata columns: Author, Released (company/year as provided by SID), filename without .sid, optional subsong, optional Start, optional End, duration, optional Locked, position. Outside the grid, keys 1–9 announce the corresponding existing field; missing optional fields consume no slot. Missing author/release are explicitly unknown. Existing rows acquire header metadata when refreshed.
- Removed Previous/Idle/Next and Seek commands from the parameter grid; dedicated shortcuts and legacy host parameter identifiers remain.
- TEST23 seek engine, synthesis and filter implementation unchanged. No cache files added.

Local validation: targeted source wiring, metadata/shortcut catalog, silent edges, and standalone SidPlayerSessionTest pass. Full Windows JUCE/VST3 build and NVDA runtime checks remain outstanding. Full cumulative Python suite was not completed in the available time.
