# TEST32.63

- Export uses the TEST32.62 Fast compiler; Compact removed from the export menus. Legacy and PRG remain available. No change to 6510 code generation.
- Portable window identifies Tracker SID, Tracker Dual SID, or SID Fragments.
- Native Pattern and Song initialization protects unsaved project changes with Save / Don't save / Cancel. Save failure or cancellation prevents reset. Song initialization and section clear announce completion.
- Saved project comparison ignores active Pattern/Song cursor slots; new or host-restored projects without an explicit project save are treated conservatively as unsaved.
- Windows build and screen-reader testing pending.

Offline C++20 TrackerC64NativeCompilerTest passed with Portamentio and Bassoloso2. Portamentio four repeats: 3112 bytes, mean 1741.06 cycles, peak 2321 cycles, 32764 ordered writes over 10000 calls, zero ZP reads/writes. Bassoloso2 Fast remains 7917 bytes; no claim of general mathematical coverage.
