# Biscot1 0.99.9 Native SID Player TEST14

- Named exports, with collision-safe render folders and Stereo / Multitrack subfolders.
- Stereo, multitrack, or both in one job. All WAVs use the requested render name, with numbered source labels for multitrack.
- Real simultaneous output capture: Op1 3/4, Op2 5/6, Op3 7/8, Filter 9/10, Digi 11/12. 1/2 is a dedicated wet-only Delay file. All six files are written even for silent sources. No isolated operator re-renders or temporary host parameter writes.
- Original mute, solo, modulation, shared filter, mixer, speed and master preserved. Wet delay is written separately on 1/2, with a send from all five separated dry sources. Separate nonlinear amplifiers can make the sum differ from the original stereo mix.
- No DSP core, parameter IDs, shortcuts, or playlist-state changes.
