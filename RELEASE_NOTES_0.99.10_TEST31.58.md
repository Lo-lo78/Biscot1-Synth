# Biscot1 0.99.10 TEST31.58

## SID Player – export layout and default slice curve

Shared by the VST3 and standalone player.

- Stereo Mix: audio files directly in the render's `audio` folder.
- Seven Stereo Outputs: one numbered song folder directly under `audio`, containing its seven output files.
- Stereo and Outputs: `audio/stereo` holds the stereo mixes; `audio/multitrack` holds one numbered folder per song with the seven output files inside. Applies to every supported format, including FFmpeg conversions.
- Original playlist numbers remain in folder and file names. The `sid` folder remains separate and unchanged. Play exported audio opens the native file manager at `audio`, including for combined exports; navigate into the desired subfolder to select files.
- New slice automation lanes default to Square on every eligible parameter, including all physical SID chips. The unassigned curve displayed in the grid also starts at Square. Existing explicitly saved curves, copied automation and the historical Linear fallback for stored lanes missing a curve are preserved. No changes to fade or tracker curves.

Verification: Linux C++ playlist selection/layout and slice content/default curve tests passed; the targeted source-level export, player grid and shared FX checks passed. Windows build and live export/NVDA behavior have not been tested here.
