# Biscot1 0.99.10 TEST31.57

## SID Player – organized export and native Explorer

Applies to the VST3 and standalone player through their shared export and UI code.

- The named render folder now contains `sid` and `audio`. Imported SID programs are copied unchanged to `sid`; captured clips and Mix sequences render audio without generating a fictitious executable SID. A copied multi-subsong SID retains its original header and all subsongs.
- All rendered audio files, including optional seven stereo outputs, are directly in `audio`. Existing output suffixes are retained; there are no per-song folders in this directory, so native Select All selects audio files only.
- Names start with the actual one-based playlist row, not the position in the selected export batch. For example, rows 3, 9 and 16 of a 25-song playlist produce prefixes `03 - `, `09 - ` and `16 - `. The minimum width is two digits, increasing with the full playlist size. The current-song inclusion rule and render order are unchanged.
- Play exported audio opens the operating system's file manager directly in `audio`, even for one file. No modal JUCE file picker or per-file launch. Selection, open/play commands and playback order are managed by the OS and associated media application.
- Existing format, sample rate, FX, fades, slice rendering, cancellation and non-overwriting render-folder behavior are retained.

Verification: the JUCE-free SidPlaylistSelectionTest compiled and passed on Linux, and the targeted export selection, shared FX controls and native SID player grid checks passed. Windows VST3/standalone compilation and live Explorer/NVDA behavior have not been tested here.
