# Biscot1 Synth / Player 0.99.92

- Native single-OPL2 AdLib register streams: IMF/WLF/ADLIB, DRO 2.0, RAW, VGM/VGZ and internal BOPL in the existing player. Existing SID and FM-YAM unchanged.
- Optional AdPlug/libbinio decoder integration for D00, RAD, AMD, HSC, CMF, ROL, A2M and additional documented formats; requires compatible installed libraries, not in standard build.
- Explorer and Tracker use separate reusable automatic playlists.
- F1 Sound Chip, F2 voices, F3 effects, F4 master and F9 compare preserved. Ctrl+Alt+K theme; Edit Shortcuts remains available.
- Native AdlibTimelineTest passed on Linux with synthetic IMF/DRO/RAW/VGM plus audio, mute, seek state and offline output. Windows JUCE, VGZ, optional AdPlug and NVDA require validation before tagging. No OPL3 or original DOS loop preservation. C64 Tracker/compiler unchanged.
