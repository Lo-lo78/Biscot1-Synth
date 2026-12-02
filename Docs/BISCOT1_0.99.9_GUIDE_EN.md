# Biscot1 Synth 0.99.9 — Accessibility guide

**30 November 2026 · Windows x64 VST3**

## Keyboard theme

Ctrl+Alt+K switches between Standard and Keyboard in the current parameter section. Each of the 12 sections remembers its own theme independently of presets and host projects: Global / MIDI, Operator 1–3, Filter, LFO 1–3, Arpeggiators, Ring / Sync, OSC / ENV Cross and LFO Cross / Rate. When entering a Keyboard section, the announcement includes Keyboard; Standard adds nothing. The selected parameter is unchanged when switching themes.

In Keyboard, Grid and Value use the same direct layout: 1–0, QWERTYUIOP, ASDFGHJKL, ZXCVBNM (36 parameters per block). Up/Down changes the value, Left/Right changes Step, Page Up/Down adjusts by 40 steps, Home/End sets maximum/minimum, Alt+Up/Down goes to the previous/next block, Backspace resets the parameter. Empty positions and block boundaries are silent. Alt+Shift+Up/Down retains the 10-step adjustment. Standard retains the original grid and incremental search. Numeric Edit remains a native text field.

## Edit Shortcuts

Tab cycles Grid, Value, Edit, Edit Shortcuts, then Grid; Shift+Tab reverses. Press Enter or Space on Edit Shortcuts. There is no dedicated shortcut for opening it. Up/Down selects and announces a command; Home/End and Page Up/Down navigate the list. Enter captures a new shortcut, Delete disables it, Alt+S searches by pressing a shortcut, Escape cancels capture or closes without saving. Reset selected and Reset all restore defaults; OK applies and saves, Cancel discards. Conflicting assignments are rejected. Grid and Edit shortcut hints and the main instructions reflect the actual assignments; disabled shortcuts have no hint.

27 main-window assignments are editable, including Ctrl+Alt+K, Ctrl+Shift+A (REAPER automation), Alt+L (Grid), Alt+E (numeric Edit), Alt+I (initialize), Alt+Q (tracker), Alt+B and Ctrl+O (preset browser), Alt+S (save), Alt+A (About), Alt+Shift+Left/Right and Ctrl+Shift+Tab/Ctrl+Tab (sections), Alt+arrow/Page/Home/End value and Step commands, Ctrl+Home/End and Backspace. Alternate section and browser shortcuts are separate assignments. Tab, native text editing, the 36 direct keys and plain navigation/adjustment arrows are fixed. Pattern, Song and library/preset browser internal shortcuts are unchanged. Shortcut changes apply to the main parameter window only.

Preferences are stored locally under Lo-lo78/Biscot1 Synth in the user application data directory (`shortcuts.xml`, `keyboard-themes.xml`).

## NVDA feedback

In the Edit Shortcuts list, NVDA+Up reads the current command and assigned shortcut. Tab from numeric Edit commits a valid value without repeating the parameter and value before the Edit Shortcuts button announcement. Shift+Tab and validation errors retain their previous behavior.

## Previous features and compatibility

All 0.99.7 audio, tracker, AHDSR Trigger, Ping Pong Pan and REAPER automation features are unchanged; see [0.99.7 guide](BISCOT1_0.99.7_GUIDE_EN.md). VST3 IDs and existing presets remain unchanged. About (default Alt+A) shows the release date and version. Verify the Windows build and NVDA before publishing `v0.99.9`, with `Biscot1-0.99.9-Windows-x64.zip` (and identical `.vst3.zip` alias if needed for the website).

### Experimental native SID player (TEST03)

Alt+P opens the player from the main parameter window. The 27 original assignments are preserved, plus the 28th customizable command, Open SID player. If Alt+P was already assigned, select another shortcut in Edit Shortcuts. Open SID, choose Subsong, then Play. Tab navigates transport and the master and three voice volume/mute controls. Escape closes and returns focus. Single-chip SID only; PSID recommended initially. Some RSID files require external ROMs not supported here. The C64 execution core is libsidplayfp 2.16.1; Biscot1 generates all audio. No MIDI conversion or reSID audio. Playback is exclusive of MIDI/tracker playback; no project persistence yet.
