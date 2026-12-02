# Biscot1 Synth 0.99.9 — Native SID Player TEST05

UI-only revision of TEST04. No DSP, filter, gain, trigger, saved-state or parameter-ID changes.

- Native Grid / Value / Edit, eight rows per column like the main editor, with one parameter selected at a time.
- F1–F8 or Ctrl+Tab / Ctrl+Shift+Tab select sections with silent bounds.
- Grid arrows navigate; Alt+Up/Down edits; Alt+Shift+Up/Down fast edits; Alt+Left/Right step. Home/End column edges, Ctrl+Home/End section edges, Backspace reset. Enter Value; Alt+E Edit; Alt+L Grid.
- Tab/Shift+Tab cycles grid, value, edit, open, subsong (when enabled), transport and close controls. Ctrl+O opens; Ctrl+G focuses subsong. Up/Down changes subsong.
- Space toggles Play/Stop, Ctrl+Space Pause, Alt+Space Stop. Escape closes panel without unloading or stopping.
- Ctrl+Alt+A, Ctrl+Shift+A and the configured main Automation shortcut target the selected SID parameter, including SID Trigger.
- Child controls intercept navigation before JUCE's default ComboBox/Slider behavior. Actual NVDA focus and REAPER host automation require Windows verification.
