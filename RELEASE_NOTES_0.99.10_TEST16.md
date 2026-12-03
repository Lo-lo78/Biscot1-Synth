# Biscot1 Synth 0.99.10 TEST16 — silent navigation boundaries

Based on TEST15.1. No DSP, filter, seek, MIDI routing, or automation ID changes.

- SID Player (Alt+P): navigation at the first/last item, grid edges and parameter/step limits does not repeat the current item or value. Playlist synchronization avoids reselecting an unchanged row; accessible row names retain the position and the entry prefix until an actual label change.
- Shift-range selection still marks the final or first row; only further presses that change neither the marks nor the current row are silent.
- Export choice lists consume navigation at their ends. Information text guards absolute document endpoints.
- SID Fragments (Alt+S) and the shared Digi Tune controls: suppress duplicate list title updates and unused native navigation; guard actual parameter limits, including captured Start/End. Unchanged fragment edits do not publish another bank revision or restart preparation. Repeated chip selection while the grid is already focused is silent.
- Explicit parameter recall in the Keyboard theme, numeric entry confirmation, and reset still announce; Tab cycles as before. Seek and actual row/parameter changes are announced as before.

Validation: the playlist range test now checks silent repeated presses at both ends; 82 distinct `verify_*.py` workflow scripts passed locally. Windows VST3 compilation and actual NVDA behavior still need verification.
