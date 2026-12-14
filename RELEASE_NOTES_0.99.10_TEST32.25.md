# 0.99.10 TEST32.25 — SID Fragment subslice editing, phase 1

- Alt+S always enters the fragment list, with the Player-style List prefix. Ctrl+G focuses the list, Alt+L focuses the grid. F1–F8 and F12 select available fragment pages. F2–F4 retain the equivalent operator row.
- Global Ctrl+C copies the complete fragment; Ctrl+Shift+V (also Ctrl+V in Global) appends an independent copy. The MIDI root is retained, but the new row is unmapped to prevent overlapping assignments.
- Ctrl+Left/Right moves the audition cursor by 200 ms. Space starts or stops audition. While playing, seek is prepared by the existing fragment worker; stopped seek is silent until playback. Global Ctrl+Q/W create a subslice from the cursor. In Subslice context, they edit the existing range; precise Start/End editing uses the General grid.
- Alt+G recalls the last selected subslice, or switches to Global at the current cursor. Alt+Q/W select Start/End automation and seek to the corresponding boundary. Ctrl+Alt+Left/Right selects adjacent subslices, with silent borders. Subslice audition loops. Shift+Backspace removes the selected local automation lane.
- Sparse local parameter lanes inherit global settings until edited. Continuous controls support the Player's seven curves. Local controls are evaluated during fragment rendering, including chromatic MIDI mode. Markers without lanes retain the existing audio path. Presets retain original trace data, markers and lanes. No PCM is stored.

## Not yet implemented

Actual temporal reordering of captured register events, cut/copy/paste of subslices, ripple editing, note replacement and the destructive All/Edit consolidation are intentionally not exposed yet. This phase only defines regions and local sound automation. It does not promise identical checkpoint state for every future rearranged region. Windows VST3 and NVDA validation remain necessary.
