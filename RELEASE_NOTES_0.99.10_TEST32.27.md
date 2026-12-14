# TEST32.27 — Unified keyboard focus and fragment transport

Based on TEST32.26. No new synthesis or capture formats.

- Alt+S and Alt+D open their list, announce SID Fragments or Digi Tune and List, including when empty. Escape or the same shortcut returns to the synth (Escape in numeric edit first cancels that edit). Alt+P opens the SID Player from these main pages; from the VST3 Player it returns to the synth. Opening a sampler from the Player exits its playback mode.
- Alt+L opens the parameter grid; Ctrl+G closes it and returns to the list. Ordinary Tab on the list visits only list-side controls. The isolated sampler/Player grid no longer leads to the list with Tab. Synth Grid Tab goes to Edit Shortcuts, then Close plugin, then Grid. Enter on Grid opens Value; Tab from Value opens manual Edit; Enter commits and returns to Grid. Shift+Tab from Edit commits and returns to Value. Player FX ordinary Tab skips Value/Edit too.
- Fragment preview has an independent resume anchor and advancing playhead. Space stops without replacing the anchor; Ctrl+Space pauses at the current position; Ctrl+Alt+Space starts playback at the context Start. Ctrl+Left/Right scrubs; marker keys read the advancing position while playing.
- Player F1 contains UI-only Slice Start and Slice End (seconds, millisecond resolution). Use Ctrl+Q/W to create or mark boundaries immediately; edit the selected slice numerically through the grid rather than the old marker dialog. Locked, Original and fixed Mix boundary restrictions remain.
- No change to subslice arrangement or All/Edit consolidation. Windows build and NVDA/REAPER behavior require verification.
