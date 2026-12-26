# Biscot1 Synth and Player 0.99.96 — operation and accessibility guide

## 0.99.96
- F1 Sound Chip stops silently at the first/last present chip. Home/End select those actual boundaries.
- Yamaha F3: nine individual stereo voice sends per each of four FX slots (0–200%, default 0 to preserve existing mixes), enabled in Send mode. Live, slice automation and audio export use the same taps.
- F4 lists all present SID chip volumes, YM3812 volume when present, Song Volume and stereo controls independent of F1 selection. SID Chip Volume is spoken numerically. Output Volume remains the independent final gain. Alt+H / Alt+Shift+H select the chip's volume.
- R temporarily repeats the selected song, even if locked; changing song clears it. Ctrl+R temporarily repeats the current playlist, even if all rows are locked. The flag is scoped to the open tab, not serialized. A known/manual finite end is required; configured intro/tail remain applicable. Repeat does not affect audio export.
- Ctrl+F4 reports the final close once; additional presses on an empty workspace are silent.
- Plus/minus increase/decrease the scrub interval using the 1/2/5 millisecond-to-second ladder from 0.001 to 30.000 seconds. Alt+V enters any interval with up to three decimals (decimal point or comma). Default 5.000 seconds. Alt+Shift+V retains independent slice scrub.
- C64 tracker/compiler, MIDI synth and calibration unchanged.

## 0.99.95
- Ctrl+Shift+F4 closes every playlist and leaves one empty list. Actual unsaved content changes trigger one Save / Discard / Cancel prompt for the Multi Playlist; lock/unlock alone is not an edit. Disk files are never deleted. Old lists with an unknown baseline retain a conservative prompt.
- F2: Alt+H / Alt+Shift+H move forward/back across physical SID operators 1–3, 4–6, through 45, with silent boundaries. Ctrl+Alt+H / Ctrl+Alt+Shift+H jump directly to the first operator of the next/previous SID chip. YM3812 keeps its nine-voice cycle; F1 keeps its chip selector.
- F4: Alt+H / Alt+Shift+H choose the next/previous chip (the Ctrl+Alt variants also work). SID Chip Volume 0–200%, default 100%, adjusts all three voices and Digi of the selected SID without changing Yamaha. Hybrid songs also show YM3812 Master Volume. Song Volume is the former whole-song volume; Output Volume remains the final application/plugin gain. F9 Original bypasses all working mixer changes. Song storage, slice automation and audio export use the same controls. No SID register or $D418 change.
- Portable: define a slice and press Enter in the playlist. Successful capture opens SID Fragments with the newly captured item selected; Alt+S accesses the same bank. FM-YAM fragment capture remains explicitly unsupported.
- C64 engine, SID/PRG compiler and MIDI synth are unchanged.

## 0.99.94.2
- Open Folder searches recursively and opens one playlist per directory containing supported, successfully decoded SID/AdLib music. Existing tabs are retained; no empty tabs or symlink traversal. Ctrl+O still imports into the current playlist. Cancellation prevents publishing the new playlists; any already prepared local copies remain in the library.
- Ctrl+F4 closes an unchanged, locked import without prompting. Genuine edits still prompt even after relocking. Older unsaved imports without a baseline retain the conservative prompt.
- Escape cancels Fade and other ordinary Player dialogs and restores focus. An open combo-box dropdown dismisses first.
- New C64 project starts at SID Configuration. Tracker uses its own BPM even when selected as DAW transport target.
- In numeric F1/F2/F3 and frame editors, Up/Down increase/decrease, Page Up/Down use five increments, Home/End select minimum/maximum. The current grid increment is respected. Type directly, Enter to apply, Escape to cancel; text-name fields remain unchanged.

## Common controls
VST3: Alt+Q opens Tracker, Alt+P Player, Alt+S SID Fragments, Alt+D Digi Tune. Portable: Alt+Shift+Q opens Tracker.
Alt+Shift+M opens all menus; the redundant Alt+Shift+F fixed binding is removed. Escape returns focus and announces the current item. Menu labels include the current shortcuts; File > Edit Shortcuts changes them. Ctrl+Alt+K selects Standard/Keyboard themes in supported grids. Portable About uses a read-only multiline editor with caret navigation. The Portable window title identifies the Tracker page and slot/step; VST3 announces Tracker on entry.

## C64 Tracker
Ctrl+Alt+Shift+I creates a project. Choose Game - Raster (1x) or Music - CIA (1x–4x, black-screen music-only PRG), PAL/NTSC, SID hardware and native BPM. Project mode and engine multiplier are fixed at creation; Ctrl+Alt+Shift+P edits allowed properties. Ctrl+Alt+Shift+Up/Down selects the next/previous supported BPM. Use newly created native projects when testing audio parity.

F1 SID Table describes sound events. F2 Pattern triggers Tables on the common musical grid across three independent lanes; empty cells do not stop the current Table. New events replace earlier events regardless of release. F3 Song arranges Patterns. Alt+P toggles Pattern/Song playback; F1/F2 select Pattern mode, F3 selects Song mode. Space plays/stops, Ctrl+Space plays/pauses, Ctrl+Alt+Left/Right scrubs, Ctrl+Alt+Space rewinds. Alt+Shift+M, File > Export > Export SID or Export PRG, uses the verified native compiler. File is ordered as Open SID, Load C64 project, Load Shortcuts, Open SID Fragments, Save C64 project (and Save as in Portable), Save Shortcuts, Export and Edit Shortcuts. Ctrl+T opens the C64 monitor.

- Ctrl+1 Length/settings, Ctrl+2 Steps (main region), Ctrl+3 Repeat/Speed/Transpose in F1/F2 only.
- Ctrl+Up/Down selects previous/next Table or Pattern. Ctrl+Alt+Up/Down skips empty steps. All F3 rows have fixed fields. F1 Ctrl+PageUp/PageDown searches the same parameter.
- Up/Down steps, Left/Right parameters, Alt+Up/Down value, Alt+Left/Right increment. Ctrl+Left/Right reorders F1/F2/F3 parameters and groups.
- Enter edits; Alt+Enter adds a parameter in F1/F2/F3. Ctrl+Enter jumps to Table/Pattern number or opens the F3 selected Pattern. Ctrl+J jumps to a step, including F3. Shift+Up/Down or Shift+PageUp/PageDown selects steps; Ctrl+C/X/V copies/cuts/pastes; Delete removes an optional F3 group; Ctrl+Delete clears the row. Delete still clears selected rows.
- L edits Length; P or R edits Repeat in F1/F2. In F3 only P edits Repeat. The requested field name is spoken before numeric entry. Escape restores the current position.
- Ctrl+Alt+Enter in F1 opens Frame Editor. Up/Down auditions one engine tick; Space auditions the full step. Gate Off takes effect at the programmed tick: normal Gate modes release the hardware envelope; Waveform Gate modes disable the waveform while retaining the precharged hardware Gate. A new trigger does not wait for Release to finish.
- Portable: Project > MIDI note input; choose a device. Note On enters notes into F1 steps while the grid has focus, never into F2/F3 or the Player.

## Native SID filter and independent instruments (F1 / Frame Editor)
Each Table starts with its own instrument state: ADSR, Hard Restart, waveform and filter do not leak from the previous Table. Steps within a Table retain state. Filter Enable: Auto (use the filter when the Table requests it), Off (always dry), On (filtered). Filter Priority: 0–15, highest wins. Both controls are also available in the Frame Editor (Ctrl+Alt+Enter). When filtered instruments overlap, the winner controls the shared chip filter. F2 Filter Owner breaks ties; an active instrument takes precedence over a release-only instrument. Each sounding instrument's filter envelope advances independently; a still-active bass resumes filter control when a higher-priority kick ends.

F2 Filter Operators only grants permission to use the filter. It does not force dry drums into a bass filter. Set drum Tables to Filter Enable Off for dry percussion, bass On, and authorize the operator in F2. Each physical SID has one filter, so simultaneously routed voices share the response. Table and frame Filter Cutoff accept −2047 to +2047 before modulation; the hardware value is still clamped to 0–2047. Older projects relying on implicit instrument state may sound different; explicitly set the desired Table controls.

## F3 Song mix
Each fixed-field row contains Pattern, Pattern Start, Pattern End, Pattern Length, Repeat, Transpose Op1/Op2/Op3 and Global Transpose (−96 to +96 semitones, 0.01 resolution; global adds to each operator), Speed, Loop Target, Loop Count, Song End, Cutoff Offset, Master Volume and Curve 1 (Start, End, Length). In Dual SID the same numbered operator of both chips receives that transpose.
Cutoff Offset (−2047 to +2047, neutral 0) adds to the resolved SID cutoff including LFO and envelope, before clamping to 0–2047. Each chip still has one shared filter.
Master Volume (0–15, neutral 15) scales the Pattern's hardware volume without changing $D418 filter-mode bits. Curve (−100 to +100, zero square) uses the existing curve shape from the current row to the next across all repeats of the current row, for cutoff and master only if these follow Curve in the row; transpose stays fixed per row. To fade out, set master 15 and Curve 100 on the source row and master 0 on the next row; reverse levels for fade-in. Terminal rows hold the final value. Hardware volume remains 4-bit; no artificial audio smoothing.

### Modular F3 arrangement
Pattern Start and End are inclusive zero-based positions in the repeated F2 grid; End -1 (Auto) follows the full Pattern. Pattern Length changes End; Ctrl+Left/Right moves the group. Repeat repeats the selected range. No retroactive trigger is created. Loop Target -1 (Off) continues; 0 and above select an earlier or current Song row. Loop Count 0 is infinite, 1 does not repeat, 2–256 are total passes. Song End On stops. Rows skipped by a Loop or End can still be auditioned from a temporary arrangement starting there; the export retains the original musical path. Ctrl+Alt+Space rewinds.
- Alt+Enter opens the searchable parameter group picker. Enter inserts/selects; Ctrl+Shift+Enter inserts and stays. Arrows, PageUp/Down, Home/End, Ctrl+Home/End and incremental search work as in F1/F2. Ctrl+Left/Right moves an entire group.
- Operator 1/2/3 Start, End, Length (per SID): inclusive original positions in the lane, including F2 repeats. Positions outside the interval are silent, without shifting the other operators. End -1 Auto; Length 0 or End -2 disables that operator for the row. F3 Repeat repeats the windows. Delete removes the group and restores the entire lane.
- SID Table N Enable / Replace: only distinct source Table IDs used in the current Pattern are offered, separately per SID. Enable Off removes that Table trigger like an empty cell (an earlier event can continue). Replace -1 Original or an existing Table slot; Alt+Up/Down cycles valid slots. Replacements apply simultaneously, not recursively. Partial Table ranges are retained and clamped to the replacement, full ranges use the full replacement. A deleted replacement falls back to the original. F1 and F2 are unchanged. Delete removes the override.
- Curve 1 has Shape (−100…100), Start, End, Length. The default spans the entire F3 playback range including repeats, with zero-based positions relative to that range. Shorten End, then add Curve 2, 3 etc. in Alt+Enter. A new segment begins after the previous End when at least two steps remain. Active segments share the transition toward the next row's values in proportion to their lengths, holding across gaps. Shape 0 does not interpolate, Length 0 terminates the chain. Curves only affect cutoff/master fields following their groups. Delete on Curve 2 or later removes that and later curves.
- 1/2/3 selects the operator; Alt+H selects the SID. S/M are monitor-only in F2/F3. R no longer records on F3. Use operator Length 0 or Table Enable Off for exported arrangements. Old recorded mixer states are migrated to zero-length operator windows. Shift+M edits MIDI note and Shift+S speed (D remains available).
Frame Editor: Home/End reach the first/last frame; Ctrl+C/X/V copy/cut/paste one parameter; Ctrl+Shift+C/X/V operate on the whole frame. Alt+Enter opens the same searchable parameter grid navigation as F1 (Ctrl+Home/End first/last parameter, Home/End column edges, PageUp/Down, arrows, type to search). Ctrl+Shift+Enter inserts and stays in the picker.

## SID Player / Portable
Tab cycles list and active grid; Alt+L opens grid. Ctrl+O opens SID; new files are locked; Ctrl+Alt+L toggles lock. Ctrl+Tab cycles playlists, Ctrl+N creates one, Ctrl+F4 closes it; Ctrl+Shift+F4 closes all playlists. Ctrl+S saves playlist, Ctrl+Shift+S saves as, Ctrl+Alt+S saves multi-playlist, Ctrl+Alt+Shift+S saves multi-playlist as. Explorer imports accumulate in their dedicated playlist. Space play/stop, Ctrl+Space play/pause. Alt+Shift+M exposes current commands including audio settings, MIDI device, export and About. MIDI input is for Tracker F1 entry only.
The [extended historical guide](BISCOT1_0.99.10_GUIDE_EN.md) documents other synth, sampling, effect and slice functions. This current guide supersedes its older Tracker, menu, transport and playlist instructions.

## YM3812 / FM-YAM (0.99.91)
- Open PSID or RSID v5 with the FM-YAM flag like any SID. Info identifies the YM3812.
- Unlock (Ctrl+Alt+L), then Alt+L to open the grid. F1: Sound Chip is first; choose SID 1...N or YM3812. Alt+H in F1/F3 opens the chip selector; F4 selects the next chip. F1 includes transport, plus Digi and Filter for SID.
- F2: one SID operator or FM voice; Alt+H next, Alt+Shift+H previous, advancing across SID chips or cycling FM voices. Each FM voice exposes two operators (multiplier, total level, ADSR, waveform, KSL, KSR, sustain mode, vibrato, tremolo) plus volume, pan, mute, solo, transpose, algorithm, feedback and FM depth. Original (-1) follows C64 register writes. F3 is existing Effects; F4 is Master and FM master. F9 globally switches Compare/Original for SID and FM. Audio export includes FM on Main, not nine separate FM stems. YM3812 Delay Send controls internal FM delay. SID per-source VST3 sends do not control FM; inserts process the mix.
- VST3 Synth: Alt+H cycles SID 1, SID 2 if enabled, and YM3812. F1 YM3812 Synth = On (default Off). F2 edits voices 1–9 with Alt+H / Alt+Shift+H; F3 selects MIDI groups and mode, F4 master. Return to F1 and Alt+H to return to SID. Channels 7–15 are reserved for FM only while enabled; existing 1–6 remain available. Layouts: 9, 5+4, 3+3+3, 2+2+2+2+1, 1×9 or Custom. Custom allocates in channel order up to nine total physical voices; Voices fields apply only to Custom. Poly allocates independent notes using the first slot's patch; Unison uses the same note and patch across a group; Layer uses the same note with independent timbres. Pan and transpose remain independent; sustain and ±2 semitone pitch bend. Rhythm uses the last three voices as paired percussion.
- Limitations: floating-point musical FM model, not cycle-exact Yamaha emulation. Envelopes, feedback and rhythm are approximate. FM seek snapshots are supported; the first seek can wait. FM loops use the native seek path instead of SID-only trace cache. FM register slice copy/cut and SID Fragment capture are explicitly unavailable. Tracker C64 and SID/PRG export are unchanged. Portable plays FM-YAM; MIDI FM synthesis is in VST3.

## Release
Version 0.99.96, GitHub tag v0.99.96 after successful Windows validation.

## Indexed Song transport (0.99.87)

F3 prepares full C64 and SID emulator checkpoints in a background worker, including every reachable Song row. Moving a stopped cursor no longer renders the Song prefix. Play and scrub restore the nearest checkpoint; the selected row has preparation priority. Switching to F1/F2 and back retains the index while the project is unchanged. Actual musical edits rebuild the index, so a first distant seek can still wait for preparation. Rows skipped by End/Loop remain independently auditionable with a separate preview archive. These states live in host RAM only; no project, PSID or PRG data is added.

## SID/PRG compiler (0.99.90)

Explicit Fast Single SID Music CIA export compares compact block IDs,
one-byte waits, repeat-counted multi-tick macros, relative operator
register addresses and exact shared/nibble packet operands. Select only
smaller file/RAM candidates that pass the actual 6510 ordered-write
verifier and the existing CPU budget. Ticks, values and loop entry remain
exact; sub-tick write cycles may differ. The 0.99.89 candidate remains
the fallback. Offline export may take longer. Game Raster, Dual SID,
Compact, preview and transport remain unchanged.

## DOS AdLib (0.99.92)
Ctrl+O imports SID and AdLib in the same playlist. Pure AdLib selects YM3812 in F1; F2/F3/F4 and F9 retain their existing meaning. Files are decoded to a managed `.bopl` register stream, not a C64 SID; stereo WAV export uses Biscot FM, and the companion export is BOPL, not the original DOS module. No FM register fragments. The original loop is not retained (one pass).

Built-in decoders: `.imf`, `.wlf`, `.adlib` (IMF streams only; fixed 560 Hz except WLF 700 Hz), `.dro` (DOSBox 2.0 uncompressed single OPL2), `.raw` (RdosPlay RAWADATA single OPL2), `.vgm` / `.vgz` (pure YM3812 write/wait/end commands), internal `.bopl`. VGZ is decompressed by JUCE with a 32 MiB limit. Unsupported chips/commands are rejected.

Additional optional AdPlug decoders: `.d00`, `.rad`, `.amd`, `.hsc`, `.cmf`, `.rol`, `.a2m` and additional formats listed in `Source/AdlibImport.h`. Require installed AdPlug and libbinio and CMake `-DBISCOT_ADPLUG=ON`; NOT included in the standard build or tested locally. ROL may need its BNK bank. Single YM3812 only, no OPL3. AdPlug subsongs become separate BOPL items.

Automatic Explorer and Tracker playlists are separate, append new imports and play the new entry. Saving a named copy strips the automatic role; closing the automatic playlist deletes it and a new one is created on the next import. Existing manual tabs are not merged or deleted.

## YM3812 calibration (0.99.93)

The shared OPL2 reference gain increases by 10.46 dB (0.30 instead of 0.09) across Player, FM-YAM and live MIDI synth, including Original/Compare. Existing master/voice values are unchanged. Previously hand-compensated OPL mixes may need their YM3812 Master set to 30% of its former value. No per-track normalization or new limiter; floating-point mix peaks can exceed 0 dBFS. Adjust mix levels when necessary.


## DAW transport and accessible Player (0.99.94.2)

- VST3 Synth F1: DAW Transport Target = Synth (default), Player or Tracker. One shared project parameter in SID, Dual SID, YM3812 and Single SID Fragments mode. Host Play/Stop is routed independently of which window is visible; Synth includes ordinary MIDI, Digi Tune, SID Fragments and enabled YM3812 MIDI. A loaded playlist does not start on host Play in Synth mode. When the host is stopped, local Player and Tracker controls remain available. Player starts the selected track on host Play unless its explicit SID Transport is Pause; subsequent automation edges are respected. Tracker starts its complete C64 F3 arrangement from the beginning, using the existing background preparation and checkpoints. Legacy Tracker Song Select/Transport remain available in Tracker mode. Native Tracker start is asynchronous, not DAW sample-accurate or an offline-render guarantee.
- Alt+Shift+E replaces Alt+Shift+W for audio export (a saved custom binding is kept; old default migrates if free). After successful export, the path is announced, Tab or Shift+Tab cycles Open exported audio folder and Cancel. Escape/Cancel returns to the playlist.
- The transport does not announce ordinary seek positions during playback. When stopped or paused, Left/Right from the list, Ctrl+Left/Right, Ctrl+Shift+Left/Right inside a slice, rewind and ordinary boundary jumps announce their position. Grid parameter navigation and explicit information requests remain spoken. Ctrl+J once announces the position; twice within 550 ms opens precise seconds entry. Ctrl+0–9 once announces its information; twice copies that text. Hold/auto-repeat does not count as a second press.
- File > OPL Archive: latest release / full ZIP opens https://opl.wafflenet.com/ in the system browser; the publisher's page locates the current archive, without a hardcoded release or automatic music download.
- Alt+I includes available VGM/VGZ GD3 tags, original format/clock, source sample and loop information, and YM3812 hardware details. Mixed FM-YAM SIDs keep SIDId identification of the C64 player and describe the FM chip and I/O addresses separately. A register stream does not necessarily identify its originating tracker. Existing managed BOPL files without original source metadata must be reimported from the original file to recover tags. No new format decoder or audio gain change.
