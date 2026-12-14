# Biscot1 Synth 0.99.10 TEST32.28

Accessibility and focus refinements, based on TEST32.27. No DSP or preset format changes.

- Synth: ordinary Tab cycles between Grid and Edit Shortcuts. Alt+C remains available; Close is no longer a tab stop. Alt+L hint is announced on Tab rather than included in the persistent grid description.
- Synth, SID Fragments, Digi Tune, SID Player and player FX: Enter opens Value; Tab and Shift+Tab alternate Value and manual Edit; Enter or Escape returns to the selected parameter, committing the manual edit. Discrete choices announce their text. Player Value Page Up/Down changes the value, not the grid page.
- Empty fragment or player lists cannot open a parameter grid. Existing unassigned SID fragments remain editable; Digi Tune requires a mapped sample for its parameter grid. Fragment Tab alternates List/Grid when available; Digi import/export controls remain reachable.
- Player: Slice Start and Slice End exist only in the slice context, are not automation destinations, and successful edits announce the updated value. Global Volume follows Info. Open and Save As actions are grouped into two combo boxes; select with arrows, activate with Enter. Existing shortcuts and Ctrl+S remain available.
- Player FX retains its Return to SID Player action but no separate Close Plugin button.

Verification: 101 Python workflow scripts passed. Native SidPlayerGridLayoutTest and SidSliceContentTest passed. Full Windows JUCE build and NVDA/REAPER behavior still require verification.
