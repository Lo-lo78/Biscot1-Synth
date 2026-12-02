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

### Experimental SID Player TEST11

Alt+P opens the player with the main synthesizer's Grid / Value / Edit controls. F1 SID Trigger; F2–F4 Operator 1/2/3 (Op1/Op2/Op3); F5 Digi; F6 Filter; F7 Delay; F8 Master. Ctrl+Tab / Ctrl+Shift+Tab change sections with silent boundaries. Arrows navigate; Alt+Up/Down adjusts, Alt+Shift+Up/Down adjusts ten steps, Alt+Left/Right changes step, Home/End select column endpoints, Ctrl+Home/End section endpoints. Backspace resets. Enter focuses Value; Alt+E focuses Edit. Ctrl+Alt+A or Ctrl+Shift+A (or customized Automation) toggles the selected REAPER envelope.

Tab cycles Grid, Value, Edit, Open SID, Subsong (when available), SID List, Song Length Mode, Play/Stop, Pause, Stop, Open Songlengths, Open Playlist, Save Playlist As, Close SID Player. Ctrl+O appends multiple SID files; the chooser remembers the last accepted source directory and returns focus to the originating control. Ctrl+G focuses Subsong; Up/Down selects. In SID List, Up/Down selects files; Delete removes a link, never the copied SID. Space starts/stops at the current selection, Ctrl+Space pauses, Alt+Space stops. Escape or Close SID Player stops playback, restores synth mode and preserves the list. Reopen Alt+P to enable SID mode; automation works with the GUI closed if SID mode is left active.

Managed copies are stored in Documents/Biscot1-Synth/SIDPlayer/SID without overwriting different files. Playlists are automatically saved to SIDPlayer/Playlists; Open Playlist and Save Playlist As allow named libraries. Project state stores relative links, chosen subsongs, selection, mode and 56 parameters rather than embedded SID bytes. Old embedded SID projects are migrated if copying succeeds. Open Songlengths retains HVSC as a source and imports lengths for each subsong in the playlist into SIDPlayer/Songlengths_User.tsv. New SID imports look up the source automatically. Manual edits are kept separately and never overwritten by HVSC. Song Length Mode: Database uses imported lengths, Manual uses personal lengths if available (otherwise imported lengths), Infinite ignores lengths. In Manual mode, Enter on SID List or Subsong opens Song length: type 5.23 (5 minutes 23 seconds) or 5:23, Enter saves, Escape cancels and restores focus. Lengths follow file titles and subsong numbers; fractional seconds are preserved. Dynamic loop detection is not yet implemented. The full-file MD5 identifies the selected subsong's millisecond duration independent of the filename. Real-time playback advances to the next listed file on expiry and stops after the last; unknown lengths continue until Stop. Each list item plays its selected subsong, not every subsong. Next-file loading uses the message thread, so there may be a short gap; offline export stops after the selected SID. 

F5 Digi Volume now extends to 10000% (default 100%); only the digi gain ceiling was expanded. High values can exceed 0 dBFS; reduce Master Volume. Existing normalized Digi Volume automation may need adjustment. Operator gain, filter, waveforms, and delay remain unchanged. Biscot1 generates the audio. SID Trigger Off/On/Off starts and stops the selected SID at audio-block boundaries in SID mode.


#### TEST08: tune-specific mixer and filter
Each playlist row stores its own 55 sound settings (all player parameters except SID Trigger), including operator, digi, filter, delay and master controls. Settings are captured on selection changes, playlist save, project save and when leaving the player; changes are also saved automatically after a short quiet interval. Selecting another subsong of the same playlist row keeps its settings. New rows start at defaults. Old projects retain the current row mix; other legacy rows use defaults. Host automation may override recalled values. NVDA read-current-line uses the current row accessible title. Cutoff Offset accepts comma or dot decimals and has a 0.01% base step. F6 and the normal synth Filter page have separate Low Pass, Band Pass and High Pass Volume (0–400%, defaults 100/150/125); LP at 100% is unchanged. Register-mode Saw+Pulse uses the SID pulse polarity and calibrated gain; MIDI synth waveform is unchanged.

#### TEST09: focus restoration, resonance and outputs
After an open/save dialog the previous control is restored, including on cancellation. Positive player resonance offsets further reduce damping beyond the original register limit; zero preserves the previous sound. The filter must be enabled and at least one operator routed to it.
#### TEST10: free SID Player audio routing
Grid choices: Op1 Output (F2), Op2 Output (F3), Op3 Output (F4), Digi Output (F5), Filter Output (F6), Delay Output (F7). Each chooses 1/2, 3/4, 5/6, 7/8, 9/10 or 11/12; all default to 1/2. Sources assigned to the same pair sum before the analogue output stage. A moved source is no longer duplicated on Main. Unfiltered operators follow their Op Output; the shared filter follows Filter Output. Delay receives only the Main-assigned signal, and its wet return follows Delay Output; dry routing changes clear the delay history to avoid leakage into Main. Master Volume and Stereo Width affect all pairs. Six new automatable choices are stored per playlist row and in project state. Enable all six stereo buses in the host to maintain channel numbering; disabled destinations do not fall back to Main. Older projects without these controls default to 1/2.


#### TEST11: free MIDI synth output routing
In the main grid, Op1, Op2 and Op3 sections have their respective Op Output choices. Filter has Filter Output Routing, distinct from Filter Output gain. Each chooses 1/2 through 11/12. Global Audio Mode = Stereo / Routing (default) makes routing exclusive: sources sum before the analogue stage, with no automatic Main duplication. All four choices default to 1/2. Filtered operators follow the shared filter. Master Volume applies to all pairs. Four appended parameters are automatable and stored in .biscot presets and DAW projects. Audio Mode = Legacy Multichannel retains the original duplicated fixed stems for old projects; select Stereo / Routing for the new routing. Enable the required host buses. Independent Digi and Delay Output are currently SID Player sources only; the MIDI synth has no separate Digi generator yet.
