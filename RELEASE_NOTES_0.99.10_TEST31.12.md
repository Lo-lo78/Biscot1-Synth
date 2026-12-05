# Biscot1 Synth 0.99.10 TEST31.12

- SID Player FX: F10 focuses a native Search VST3 edit field. Live case-insensitive filtering by module filename/path, with multiple search words. Down/Tab selects the results; Enter loads a unique match or focuses multiple matches. Escape returns to the FX grid. Original module IDs are retained after filtering; empty results cannot load a stale module.
- The global Player FX rack continues to be stored independently of projects and playlists in SIDPlayerFX.xml and restored on the processor message-thread timer after host preparation, even without the editor. Guard against saving or loading into an unprepared rack before restore.
- No changes to the audio path or playlist autosave. Source-level checks only; Windows/JUCE compilation and NVDA/third-party VST3 behavior still require validation.
