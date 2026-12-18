# TEST32.64

- The portable recovery file LastC64Project.xml is not treated as an explicit user project. After session recovery, the first manual Save asks for a filename. Internal recovery saves do not mark the user's project clean. Existing explicitly opened/saved project destinations are reused in the current session. A recovered session deliberately requires an explicit Save As/open rather than guessing an external destination.
- Pattern/Song initialization in both targets opens the first named project chooser after leaving the confirmation modal, only initializes after successful Save, and announces the saved filename. Missing destinations use a chooser. The VST full-preset Ctrl+S workflow remains unchanged.
- Official direct export retains the Research 10 mathematical path and explicit Legacy unchanged. The general stream path considers two additional encodings and selects a smaller verified candidate only if it reduces total RAM by at least 15% relative to the fastest candidate while staying at or below 12% nominal peak and 9% nominal mean CPU. Otherwise it retains the fastest verified candidate. These are selection thresholds, not guarantees for every arrangement.
- Existing BPMs are preserved. C64 timing is VBI based, not a list of mandatory BPMs. For a sixteenth-note grid, exact equal frame durations use BPM = 15 * frameRate / ticksPerStep. Fractional frame durations quantize to successive video frames. Do not silently round old projects or fragment BPM values.

## Offline verification

- Static portable fragments, portable player and keyboard boundary checks passed.
- TrackerC64NativeCompilerTest passed with synthetic single/dual PAL/NTSC finite/loop cases, 256 repeats, and existing Portamentio/Bassoloso2 projects. Portamentio 4 repeats remains 3112 bytes, mean 1741.06 cycles, peak 2321 cycles, 32764 ordered writes over 10000 Play calls, zero ZP reads/writes. Bassoloso2 remains 7917 bytes, so this is not universal math coverage.
- Replayed the provided JT PSID using a flat 6510 bus, captured 5168 ordered writes in 1606 calls (inferred from the duration trailer), and recompiled that flattened timeline. The selected candidate is 6271 bytes, mean 616.775 cycles, peak 2264 cycles; independent verifier confirmed the 5168 writes and memory contract. Source project export, audio equivalence and physical C64 playback were not tested. No project or SID belonging to the user is distributed in this source archive.
- Full Windows build and NVDA/filename dialogs remain to be tested.
