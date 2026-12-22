# Biscot1 Synth and Player 0.99.84 — operation and accessibility guide

## Common controls
VST3: Alt+Q opens Tracker, Alt+P Player, Alt+S SID Fragments, Alt+D Digi Tune. Portable: Alt+Shift+Q opens Tracker.
Alt+Shift+M opens all menus; the redundant Alt+Shift+F fixed binding is removed. Escape returns focus and announces the current item. Menu labels include the current shortcuts; File > Edit Shortcuts changes them. Ctrl+Alt+K selects Standard/Keyboard themes in supported grids. Portable About uses a read-only multiline editor with caret navigation. The Portable window title identifies the Tracker page and slot/step; VST3 announces Tracker on entry.

## C64 Tracker
Ctrl+Alt+Shift+I creates a project. Choose Game - Raster (1x) or Music - CIA (1x–4x, black-screen music-only PRG), PAL/NTSC, SID hardware and native BPM. Project mode and engine multiplier are fixed at creation; Ctrl+Alt+Shift+P edits allowed properties. Ctrl+Alt+Shift+Up/Down selects the next/previous supported BPM. Use newly created native projects when testing audio parity.

F1 SID Table describes sound events. F2 Pattern triggers Tables on the common musical grid across three independent lanes; empty cells do not stop the current Table. New events replace earlier events regardless of release. F3 Song arranges Patterns. Alt+P toggles Pattern/Song playback; F1/F2 select Pattern mode, F3 selects Song mode. Space plays/stops, Ctrl+Space plays/pauses, Ctrl+Alt+Left/Right scrubs, Ctrl+Alt+Space rewinds. Alt+Shift+M, File > Export SID / PRG, opens the export dialog. Ctrl+T opens the C64 monitor.

- Ctrl+1 Length/settings, Ctrl+2 Steps (main region), Ctrl+3 Repeat/Speed/Transpose in F1/F2 only.
- Ctrl+Up/Down selects previous/next Table or Pattern. Ctrl+Alt+Up/Down skips empty steps. All F3 rows have fixed fields. F1 Ctrl+PageUp/PageDown searches the same parameter.
- Up/Down steps, Left/Right parameters, Alt+Up/Down value, Alt+Left/Right increment. Ctrl+Left/Right reorders F1/F2 parameters.
- Enter edits; Alt+Enter adds a parameter in F1/F2. Ctrl+Enter jumps to Table/Pattern number or opens the F3 selected Pattern. Ctrl+J jumps to a step, including F3. Shift+Up/Down or Shift+PageUp/PageDown selects steps; Ctrl+C/X/V copies/cuts/pastes; Delete clears selected F3 rows.
- L edits Length; R edits Repeat. The requested field name is spoken before numeric entry. Escape restores the current position.
- Ctrl+Alt+Enter in F1 opens Frame Editor. Up/Down auditions one engine tick; Space auditions the full step. Gate Off changes hardware Gate at the programmed tick; the hardware envelope's Release remains audible. Choose waveform Off or a suitable Release for a sharp cut.
- Portable: File > MIDI input device (Tracker), or Project > MIDI note input; choose a device. Note On enters notes into F1 steps while the grid has focus, never into F2/F3 or the Player.

## F3 Song mix
Each fixed-field row contains Pattern, Repeat, Transpose Op1/Op2/Op3 (−96 to +96 semitones), Speed, Loop Target/Count, Song End, Cutoff Offset, Master Volume and Curve. In Dual SID the same numbered operator of both chips receives that transpose.
Cutoff Offset (−2047 to +2047, neutral 0) adds to the resolved SID cutoff including LFO and envelope, before clamping to 0–2047. Each chip still has one shared filter.
Master Volume (0–15, neutral 15) scales the Pattern's hardware volume without changing $D418 filter-mode bits. Curve (−100 to +100, zero square) uses the existing curve shape from the current row to the next across all repeats of the current row, for cutoff and master; transpose stays fixed per row. To fade out, set master 15 and Curve 100 on the source row and master 0 on the next row; reverse levels for fade-in. Terminal rows hold the final value. Hardware volume remains 4-bit; no artificial audio smoothing.

## SID Player / Portable
Tab cycles list and active grid; Alt+L opens grid. Ctrl+O opens SID; new files are locked; Ctrl+Alt+L toggles lock. Ctrl+Tab cycles playlists, Ctrl+N creates one, Ctrl+F4 closes it. Ctrl+S saves playlist, Ctrl+Shift+S saves as, Ctrl+Alt+S saves multi-playlist, Ctrl+Alt+Shift+S saves multi-playlist as. Explorer imports accumulate in their dedicated playlist. Space play/stop, Ctrl+Space play/pause. Alt+Shift+M exposes current commands including audio settings, MIDI device, export and About. MIDI input is for Tracker F1 entry only.
The [extended historical guide](BISCOT1_0.99.10_GUIDE_EN.md) documents other synth, sampling, effect and slice functions. This current guide supersedes its older Tracker, menu, transport and playlist instructions.

## Release
Version 0.99.84, GitHub tag v0.99.84 after successful Windows validation.
