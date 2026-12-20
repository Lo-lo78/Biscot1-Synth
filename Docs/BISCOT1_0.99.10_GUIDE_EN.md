# Biscot1 Synth 0.99.10 — User and accessibility guide

**3 December 2026 · Windows x64 VST3**

## Five musical environments

Biscot1 is a SID-inspired instrument with five related environments: the MIDI synth, Pattern/Song tracker (Alt+Q), SID Player (Alt+P), Digi Tune (Alt+D) and SID Fragments (Alt+S). The player executes the original C64 program through libsidplayfp 2.16.1; Biscot1 generates the audio. Digi Tune recovers PCM samples, while SID Fragments captures synthesis state and timed register writes instead of recording audio. One to three SID chips supported (PSID v2–v4 and supported RSID files); some RSID files require external ROMs not supported here.

- From Alt+P, Alt+D opens Digi Tune and Alt+S opens SID Fragments. Escape or the same shortcut returns to the player, with its previous parameter and focus. Alt+P also returns directly to the player.
- Entering the player from the synth or either sampler page makes Escape return to that origin. Sampler pages opened from the synth return to the synth. Switching between Digi and Fragments retains the origin.
- Temporarily leaving the player stops transport as Escape does, allowing sampler MIDI audition; playlist and captured fragments are retained. Ctrl+S remains context-sensitive. General sampler bindings are reused inside the player unless an existing custom local player binding occupies the same chord. Tracker behavior is unchanged.

## Synth navigation and Keyboard theme

Ctrl+Alt+K switches between Standard and Keyboard in the current parameter section. Each of the 12 sections remembers its own theme independently of presets and host projects: Global / MIDI, Operator 1–3, Filter, LFO 1–3, Arpeggiators, Ring / Sync, OSC / ENV Cross and LFO Cross / Rate. When entering a Keyboard section, the announcement includes Keyboard; Standard adds nothing. The selected parameter is unchanged when switching themes.

In Keyboard, Grid and Value use the same direct layout: 1–0, QWERTYUIOP, ASDFGHJKL, ZXCVBNM (36 parameters per block). Up/Down changes the value, Left/Right changes Step, Page Up/Down adjusts by 40 steps, Home/End sets maximum/minimum, Alt+Up/Down goes to the previous/next block, Backspace resets the parameter. Empty positions and block boundaries are silent. Alt+Shift+Up/Down retains the 10-step adjustment. Standard retains the original grid and incremental search. Numeric Edit remains a native text field.

## Edit Shortcuts and NVDA

Tab cycles Grid, Value, Edit, Edit Shortcuts, then Grid; Shift+Tab reverses. Press Enter or Space on Edit Shortcuts. There is no dedicated shortcut for opening it. Up/Down selects and announces a command; Home/End and Page Up/Down navigate the list. Enter captures a new shortcut, Delete disables it, Alt+S searches by pressing a shortcut, Escape cancels capture or closes without saving. Reset selected and Reset all restore defaults; OK applies and saves, Cancel discards. Conflicting assignments are rejected. Grid and Edit shortcut hints and the main instructions reflect the actual assignments; disabled shortcuts have no hint.

Main-window assignments are editable, including Ctrl+Alt+K, Ctrl+Shift+A (REAPER automation), Alt+L (Grid), Alt+E (numeric Edit), Alt+I (initialize), Alt+Q (tracker), Alt+B and Ctrl+O (preset browser), Ctrl+S (save), Alt+D (Digi Tune), Alt+S (SID Fragments), Alt+A (About), Alt+Shift+Left/Right and Ctrl+Shift+Tab/Ctrl+Tab (sections), Alt+arrow/Page/Home/End value and Step commands, Ctrl+Home/End and Backspace. Alternate section and browser shortcuts are separate assignments. Tab, native text editing, the 36 direct keys and plain navigation/adjustment arrows are fixed. Tracker library save/open commands are customizable separately for F1 and F2; SID Player also has independent assignments.

Preferences are stored locally under Lo-lo78/Biscot1 Synth in the user application data directory (`shortcuts.xml`, `keyboard-themes.xml`).

- In Edit Shortcuts, Left/Right switches General, Tracker and SID Player; Up/Down browses the selected group. Each group remembers its selected row; boundaries are silent. Enter assigns, Delete disables, Alt+S searches by chord (current context first), OK saves all groups.
- General includes all twelve direct synth section commands, initially Unassigned. Existing Digi Tune and SID Fragments commands stay assigned to Alt+D and Alt+S. Tracker Pattern and Song navigation defaults to F1/F2; SID Player direct page keys default to F1–F8, and previous/next section defaults to Alt+Shift+Left/Right. All are editable.
- Contextual saving and other existing shortcuts are unchanged. Shared tracker navigation keys cannot conflict with either Pattern or Song commands.

In the Edit Shortcuts list, NVDA+Up reads the current command and assigned shortcut. Tab from numeric Edit commits a valid value without repeating the parameter and value before the Edit Shortcuts button announcement. Shift+Tab and validation errors retain their previous behavior.

There are 100 editable commands with native SID support: General 43, Tracker 8, SID Player 49. All 12 direct synth section bindings initially have no assigned key.

## Synth, tracker and preset saving

- Ctrl+Tab / Ctrl+Shift+Tab and Alt+Shift+Left/Right browse the 12 synth sections only, skipping Digi and SID Fragments. Alt+D opens Digi Tune; Alt+S opens SID Fragments. Escape or the same shortcut returns to the originating environment. Each page retains its parameter selection. MIDI audition follows the active page.
- Ctrl+S in synth, Digi or SID Fragments saves the complete `.biscot` preset, including samples, captures, MIDI maps, Patterns and Songs, excluding the playlist. In Alt+P, Ctrl+S saves the playlist including MIDI song mappings, mix and locks. F1–F8 and Alt+Shift+Left/Right navigate player sections.
- Tracker Ctrl+S exports the current Pattern/Song; F2 Alt+S exports all Songs, while F1 Alt+S saves the preset as before. Ctrl+O opens the tracker library. These six commands are independently customizable in Edit Shortcuts for F1 and F2. Alt+D/Alt+S do not open sampler pages from the tracker. The tracker parameter picker's internal navigation is unchanged. Alt+D, Alt+S and Ctrl+S are configurable in the main window; old conflicting custom bindings are preserved.

See the [0.99.7 guide](BISCOT1_0.99.7_GUIDE_EN.md) for AHDSR Trigger, Ping Pong Pan, live envelope changes and REAPER automation. All remain available. Ctrl+Shift+A toggles the selected REAPER envelope active state without deleting points. Alt+A opens About. Alt+B opens the preset browser.

## SID Player: navigation, files and duration

Alt+P opens the player with the main synthesizer's Grid / Value / Edit controls. F1 SID Transport; F2–F4 Operator 1/2/3 (Op1/Op2/Op3); F5 Digi; F6 Filter; F7 Delay; F8 Master. F1–F8 or Alt+Shift+Left/Right change sections with silent boundaries. Arrows navigate; Alt+Up/Down adjusts, Alt+Shift+Up/Down adjusts ten steps, Alt+Left/Right changes step, Home/End select column endpoints, Ctrl+Home/End section endpoints. Backspace resets. Enter focuses Value; Alt+E focuses Edit. Ctrl+Shift+A (Ctrl+Alt+A alternate) (or customized Automation) toggles the selected REAPER envelope.

**TEST29 – SID Player event pan.** In Alt+P, use Alt+L to reach Grid if needed, then F2, F3 or F4. Immediately after each operator Pan: Auto Ping Pong Pan (-100..100), Auto Pan Curve (0..100), Envelope Ping Pong Pan (-100..100), Envelope Pan Curve (0..100). Defaults are zero. Every rising Gate consumes the next global sign, including repeated events on the same operator and events with zero modulation depth. Pitch and waveform changes with no Gate edge do not count. Curve zero is immediate; nonzero Auto Curve sweeps from the center and oscillates while held, freezing on Gate release. Nonzero Envelope Curve follows the native SID ADSR; zero is fixed alternating pan. Both contributions are added to base Pan, before the shared filter and delay sends. Settings are saved per song and used by stereo and stem exports. Original temporarily bypasses them. Multi-SID files have one shared three-operator counter per physical chip. Auto pan follows source SID time, including silent seek. New fragments retain trigger ages and signs; old fragments lack the pre-cut Gate history.

**TEST31.4 – Grid, navigation and slice clipboard.** In Grid/Value Alt+Up/Down increases/decreases, Alt+Home/End sets maximum/minimum, Alt+Page Up/Down changes by 40 steps; all edges are silent in Global and Slice Start/End. TEST31.5 restores the original Keyboard theme: plain Up/Down adjusts the value and Alt+Up/Down changes blocks, exactly as in the main synth. Standard uses Alt+Up/Down to adjust values. Ctrl+Alt+Left/Right finds slices relative to the playhead, even when there is only one. From TEST31.43 Ctrl+C captures a standalone slice and Ctrl+V appends it as a new row in the active playlist, preserving duration, automation endpoints and curves. Ctrl+X removes the original marker only when the capture is ready. The per-instance clipboard is RAM-only and survives song changes. Native text editing is preserved.

**SID Player slice automation (updated in TEST31.29).** F2–F8 show Automation Curve rows only in local Slice Start/End mode (Alt+Q/W), not in Global (Alt+G). All SID chips use the same rule.

**TEST31.6 – Slice loops and scrub.** Alt+Q/W retains the Start/End context across all audio pages F2-F8 (including F6 Filter), until Alt+G or a manual seek outside the slice. The player prepares a temporary RAM register source with initial SID state and timed writes, then rewinds it without a C64 seek on every repetition. The source can be reused by Alt+S; full-song playback still runs the original SID continuously. Initial preparation and uncached seeks can take time; delay tails remain continuous. The seek cache prioritizes a longer reverse checkpoint ladder. No grid theme or shortcut changes.

**TEST31.3 – Delete slice and scrub return.** Ctrl+Alt+Backspace confirms removal of the selected slice and its automation, without removing imported fragments. Loop is disabled and global editing restored. After a manual seek, Space stops and returns to the last seek point; Space starts there again. Ctrl+Backspace and changing tracks restore normal Play/Stop from the song start. The scrub point is RAM-only; positioned stop uses Pause internally. Ctrl+Space still pauses at the current playhead.

**TEST31.2 – Slice boundary navigation.** Ctrl+Comma goes to the selected slice Start without changing the loop setting. Ctrl+Period seeks to the exclusive End, turns looping off and pauses. Ctrl+Q can then mark a new Start exactly at the previous End, with no gap; resume with Space and mark End with Ctrl+W. Both shortcuts are editable and do not alter existing markers or automation.

**TEST31 – Slice automation.** Ctrl+Q / Ctrl+W mark Start / End in Global; with a selected slice they immediately open the millisecond-precision boundary dialog. Alt+Q edits Start, Alt+W edits End, Alt+G restores global editing. Ctrl+Backspace disables loop and rewinds to song Start. Curve rows follow each sound parameter in F2–F8: Square (holds Start until End; the next slice or global mix takes over at the boundary), Linear, Ease In, Ease Out, Smooth S, Exponential, Logarithmic. Discrete parameters use Square only. From TEST31.58, new automation lanes on every eligible parameter default to Square; existing saved curves are unchanged. From TEST31.41, the first local edit changes only the selected endpoint; the other starts at the global song value. Shift+Backspace removes a lane. Values outside slices follow the current global mix. Per-song storage and audio export include the curves; fragment capture remains a static mix snapshot. Enter in the Player area captures new slices. Export moved to Alt+Shift+W. See TEST31 release notes for timing and seek limits.

Alt+P focuses Open SID on first entry; subsequent entries restore the exact last control and grid parameter, including editor recreation in the same instance. Tab cycles Grid, Value, Edit, Open SID, SID List, Global Volume, SID Information, Song Length Mode, HVSC, Open Playlist, Save Playlist As, Export Audio. Ctrl+O appends one or more SID files, selects the last successfully added file and focuses its playlist row. Cancel or an import with no new files returns to the originating control. Existing Play/Pause/Stop state is preserved as in normal list navigation. Opening a playlist with Alt+O restores the selected playlist row and announces Playlist opened followed by the file, optional subsong, duration and position (for example 6 of 513). Ctrl+O announces SID opened followed by the current row. The position is always at the end of the accessible row name, including arrow navigation and NVDA+Up. Other dialogs retain the previous focus. Alt+I focuses SID Information, a read-only text field after SID List; Ctrl+C copies the complete metadata. Ctrl+G focuses the unified SID List, Song Length Mode is reachable with Tab. Each subsong is an independent track with its own name, duration and optional Start/End. Space toggles Play/Stop; Ctrl+Space toggles Play/Pause. Ctrl+T opens the HVSC menu, Alt+O opens a playlist, Ctrl+S saves a named playlist. Escape stops the SID and returns to the originating environment without removing the list. host SID Transport works with the panel closed. A new Play edge or a new host playback pass with Play selected restarts the loaded SID. Off releases the synth when the panel is closed. Escape stops the current command without opening windows. In Grid/Value/Edit, Ctrl+Up/Down selects the previous/next track and Ctrl+Left/Right seeks; outside those controls, Ctrl+Up/Down changes the current unlocked song volume and Left/Right seeks. Ctrl+Shift+Up/Down also navigates the unified tracks. Seeking proceeds by Seek Step (1–60 seconds, default 5); repeated commands update the target during an independent worker scan. The SID source is silent during seeking; hosted FX tails may remain audible. Playback resumes only if already playing. Seeking runs the C64 at full available CPU speed without audio generation, warming the regular DSP during the final 40 ms. Actual speed depends on CPU and tune. The configured Start is prepared when idle, on row selection and after Stop; Play reuses the prepared state. Backward seeking restores the closest prepared C64 checkpoint when available; otherwise it reconstructs from the beginning. Up to 72 complete C64 states are kept in RAM: 48 local checkpoints spaced 125 ms apart and 24 historical anchors. Analogue history is approximate during accelerated scanning. Delay history is cleared. Alt+L switches Grid/Player with independent focus memory. Entering Grid or SID Information announces Grid or Info; entering SID List prefixes the current row with List, not repeated on row navigation. Ctrl+Alt+K toggles Keyboard theme in the player, Digi Tune and SID Fragments; the theme is remembered per page or section. The 54 player commands are separately customizable in Edit Shortcuts, including F1-F8. Main-window assignments are preserved.

Managed copies are stored in Documents/Biscot1-Synth/SIDPlayer/SID without overwriting different files. Named playlists are saved to SIDPlayer/Playlists (explicit save only); Open Playlist and Save Playlist As allow named libraries. Project state stores relative links, chosen subsongs, selection, mode and 65 parameters rather than embedded SID bytes. Old embedded SID projects are migrated if copying succeeds. The installed HVSC collection supplies its official durations automatically. Previously imported documents remain available as an offline fallback. Database is the default for new rows, Manual is an editable duration on the selected unlocked row, and Infinite ignores the database. Select Manual in Song Length Mode to edit its duration. Enter saves; Escape cancels. Start and End remain separate trim controls. Dynamic loop detection is not yet implemented. The full-file MD5 identifies the selected subsong's millisecond duration independent of the filename. Real-time playback advances to the next listed file on expiry and stops after the last; unknown lengths continue until Stop. Each list item plays its selected subsong, not every subsong. Next-file loading uses the message thread, so there may be a short gap; audio export can include the entire playlist. 

In the player, F2/F3/F4 Operator Volume is 0–400% (default 100%) for each SID. Direct navigation between the three operator pages keeps the same parameter, including slice automation. F7 FX has five columns: Delay, FX 1, FX 2, FX 3, FX 4. In Standard theme, horizontal arrows change columns and vertical arrows stay within the current column. F5 Digi Volume remains 0–10000% (default 100%). With Biscot filters, 100% equals the former 2000% (20x gain), including WAV exports; reSIDfp is unchanged. The synth and DG Tune sampler are unchanged. Existing compensated Digi values may need division by 20; high gain can clip. Normalized host automation for operator volume may change due to the wider range. The 6581 Dirtier retains the Biscot filter, with a darker cutoff curve referenced to reSIDfp Dark. SID Transport Off/Pause/Play starts, pauses and stops the selected SID at audio-block boundaries, even with the panel closed.

## Playlist MIDI maps and locks

- Alt+Enter on the SID list opens Original Key, Low Key, High Key. Choose a row and play a MIDI note to set it; Enter commits, Escape cancels, Delete unmaps. Overlapping ranges are rejected. Notes start the entire song without pitch transposition; Note Off does not stop it. Space stops playback (starts when stopped). Song mappings act only in Alt+P.
- Ctrl+Alt+S locks/unlocks the selected SIDs. Ctrl+S updates the current file or asks for a name if unnamed. Ctrl+Shift+S creates a new file without overwriting existing files. Ctrl+N opens an empty playlist tab without altering the previous playlist. Ctrl+Tab / Ctrl+Shift+Tab switch to the next / previous playlist with silent edges. Ctrl+F4 closes the current playlist and prompts Save / Discard / Cancel if modified. In the player area, 0 announces its name and tab position. Automatic playlist saving has been removed.

## Transport, tempo and audio export

Song Transport and SID Transport are mutually exclusive: Play and Pause reserve transport, Off/Stop releases it. Simultaneous idle requests favour Song. Conflicting automation is blocked in the audio engine; the rejected parameter is reset on the message thread. The DAW envelope itself may still show its programmed value. SID Transport now orders Off, Pause, Play in both the grid and host, with its existing ID and normalized values unchanged.

F1 contains SID Transport (Off/Pause/Play in the grid), Song, Seek, SID Varispeed and SID Tempo (-75%..+100%, default 0%), SID BPM Sync (Off/On, default Off), and SID Original BPM (20..300, default 120). All are host parameters. Ctrl+PageUp/Down changes Tempo by ±1%; Page Up/Down changes Seek Step by ±1 second and Alt+Page Up/Down by ±5 seconds, without moving focus, in the Player area and Grid/Value. These four shortcuts are editable. Ctrl+Page tempo changes remain Player-area only. In Grid/Value, Alt+Shift+Page adjusts the selected parameter by 40 steps (one position for SID Transport). Numeric Edit and Info retain their text keys; Alt+F retains its own FX-grid commands. Ctrl+Space toggles Play/Pause in either area and resumes without restarting; from Off it starts playback. Varispeed remains in the grid; old Seek Speed commands are retired. Backspace resets Grid/Value; in numeric Edit it deletes a character. Varispeed changes tempo and pitch and preserves the old sidSpeed ID; Tempo changes C64 execution speed while compensating the three oscillators’ frequencies (volume-DAC Digi samples can still change pitch). Sync applies host BPM / SID Original BPM to Tempo. The resulting speed is the product of both factors, each clamped to 0.25x..2x. Settings are remembered per song and applied in WAV export. Sync does not automatically detect BPM or beat phase. Ctrl+Shift+A remains the automation standard. Return Song/Subsong/Seek to Idle before repeating the direction; navigation is not sample-accurate in host offline rendering. Pause retains position; Play resumes from Pause and restarts from Off.

Export Audio (Alt+Shift+W) renders marked songs plus the current song, without duplicates, in playlist order. Shift+Space marks a song, Shift+arrows a range, Ctrl+A all, Ctrl+Delete clears marks; without marks only the current song is rendered. Three-level menu: Stereo and Outputs, Stereo Mix or Seven Stereo Outputs; WAV 32-bit float, AIFF 24-bit PCM, FLAC 24-bit, MP3 320 kbps or AAC M4A 256 kbps; sample rate. Up/Down selects; Right or Enter enters; Left or Backspace returns to the parent. Only Enter on a sample rate confirms and opens the render-name dialog; Escape cancels. WAV, AIFF and FLAC: 44.1, 48, 88.2, 96, 176.4, 192 kHz; MP3 and AAC: 44.1 or 48 kHz. SID and hosted FX render directly at the selected rate, independent of the host. Last confirmed rate per format is retained within the instance. FLAC, MP3 and AAC require FFmpeg (PATH, BISCOT_FFMPEG or Documents/Biscot1-Synth/Tools/ffmpeg.exe). Each song keeps its own mix, FX, slices, trim and pause as an export tail. The named render folder contains `sid` (unchanged copies of imported SID programs) and `audio` (Stereo Mix: files directly in `audio`; Seven Stereo Outputs: one subfolder per numbered song; Stereo and Outputs: `audio/stereo` for mixes and `audio/multitrack` with one subfolder per numbered song for the seven outputs). Filenames start with the actual one-based playlist position, with at least two digits and padding based on the full playlist length, even when only some rows are exported. Play exported audio opens the real operating-system file manager in `audio`; selection and playback use the system and its associated audio application. Captured clips and Mix rows have audio only; the original SID copy contains all its original subsongs, not the modified render. Destination Documents/Biscot1-Synth/Audio Export/<SID name or Playlist>/<render name>, without overwriting. WAV RF64 above 4 GB; AIFF limited to 4 GB. No normalization; integer PCM and compressed formats can clip. Closing the editor cancels the job.

From TEST31.66, Alt+V sets the seek interval (1–60 seconds, default 5), outside F1 and held in RAM per instance across songs. Seek Speed is removed from the grid; its old VST3 parameter remains only for compatibility and has no effect. The grid orders Off, Pause, Play; normalized host values stay 0=Off, 1=Play, 0.5=Pause to preserve previous envelopes.

## Per-song mixer and filters

Each playlist row stores its own sound settings, including operator, digi, filter, delay and master controls. Settings are captured on selection changes, playlist save, project save and when leaving the player; external playlist files are written only by explicit Save or Save As. Selecting another subsong of the same playlist row keeps its settings. New rows start at defaults. Old projects retain the current row mix; other legacy rows use defaults. Host automation may override recalled values. NVDA read-current-line uses the current row accessible title. Cutoff Offset accepts comma or dot decimals and has a 0.01% base step. F6 and the normal synth Filter page have separate Low Pass, Band Pass and High Pass Volume (0–400%, defaults 100/150/125); LP at 100% is unchanged. Both engines use the shared combined waveform core.

After an open/save dialog the previous control is restored, including on cancellation. Positive player resonance offsets further reduce damping beyond the original register limit; zero preserves the previous sound. The filter must be enabled and at least one operator routed to it.

## Shared synthesis and combined waveforms

The MIDI synth and SID Player use original reSID 6581/8580 tables for Triangle + Pulse, Saw + Pulse and Triangle + Saw + Pulse, with pulse comparator masking and bounded compensation (up to 4x). No injected tonal carrier; naturally silent duty ranges stay silent. Noise Combine uses the new tonal base with Biscot noise approximation. OSC3 mixed-wave lookup uses raw tables without musical gain. Pure waveforms are unchanged. Existing mixed-wave presets may sound different. Filter Resonance Boost (0–100%, default 0) in the synth uses the same positive resonance extension as the player. Low Pass, Band Pass and High Pass Volume are independently adjustable (0–400%, defaults 100/150/125).

## Digi Tune: digital sample library

Digi Tune opens with Alt+D. After choosing a file, Loading Digi samples is announced on both first entry and subsequent imports. Completion announces the number of new samples and the library total or an error. SID Player F5 still controls the tune DAC. Open SID Samples in the main Digi page explicitly scans the chosen file only (first 300 seconds of the default subsong). Player Open SID and playlists never import samples. The dynamic library appends distinct samples without automatic MIDI mapping, with a safety ceiling of 65536 entries and 64 MiB PCM; each segment is up to two seconds at 22050 Hz. Waveform matching rejects identical and near-identical bursts. Recovery remains heuristic and can capture fragments of a continuous digital stream rather than original sample assets.

In Digi, Tab from Grid focuses Open SID Samples, Digi Samples, then Value and Edit. Up/Down selects entries; Space previews on Main even when unmapped. Enter opens Original Key, Low Key and High Key. Up/Down selects the field, Alt+Up/Down adjusts by one semitone, Alt+Page Up/Down by one octave, Alt+Home maximum, Alt+End minimum. Enter commits from any field; Escape cancels. Overlapping ranges use the first matching library entry. Alt+M selects the sample mapped to the played MIDI note. Default MIDI channel is 4; existing saved channel settings remain. Per-sample settings include AHDSR (seconds, Sustain percent), Loop Off by default, Loop Start/End in percent. Note Off exits the sustain loop and starts Release toward End (Start in reverse). Presets store every sample, mapped or not, and its settings; playlist remains independent and DAW projects store both. Legacy mapped banks migrate with their old notes. Per-sample edits remain local rather than host automation proxies.

Play a MIDI note with Original Key, Low Key or High Key focused to set that field. The visible Digi page temporarily dedicates the keyboard to Digi audition; leaving restores normal channel assignments. Digi Output supports 13/14. Tab from the Digi list reaches Export Digi. Choose SF2 mono 16-bit PCM (two successive bank/program lists), SFZ with a Samples folder, self-contained LSFX .lsfx-instrument, or Raw WAVs. Choose a destination; a new subfolder is created. The first three export MIDI mappings and compatible settings; Raw WAVs exports all original samples, including unmapped ones. Instrument PCM includes Start/End and Reverse edits; raw WAVs remain unchanged. Envelope and one-shot differences between engines and Biscot-specific settings cannot be reproduced exactly.

## SID Fragments: capture and slice navigation

In the player, Ctrl+Q sets a new Start, Ctrl+W completes a region and enables loop preview. Regions are sorted by position: adjacent boundaries are allowed, overlaps rejected. Ctrl+Alt+Left/Right selects and seeks to the previous/next region, with silent boundaries and unchanged focus. Ctrl+L toggles looping of the current region; when off, regions act as markers. A normal seek outside all regions turns looping off. Enter adds all unsaved regions to SID Fragments with the current player settings, without duplicating already saved regions. Markers are remembered per playlist row (file and subsong), and saved with the playlist and project. Normal song changes leave looping off. Escape stops loop preview. In SID Fragments, Space also auditions/stops from Grid and Value. Start/End edits use millisecond precision and cannot cross the other boundary; End updates during playback, Start on next preparation. Cached live slices loop from their recorded state; interrupted or uncached regions may still need silent seeking.

Ctrl+Alt+Left/Right traverses slices relative to the playhead (or the selected slice when looping). Ctrl+Alt+Up/Down changes to the previous/next song containing slices, skips empty rows and seeks to its remembered slice. Silent boundaries; focus unchanged. Ctrl+Left/Right seeks the whole song and disables the slice loop (ordinary Left/Right in Player controls is the same). Ctrl+Shift+Left/Right scrubs inside a completed slice (200 ms by default, adjustable with Alt+Shift+V from 100 to 5000 ms), enables its loop and holds the manual cursor at either boundary independently of audible loop wrapping. Outside a slice, Left enters the previous slice at its last sample and Right enters the next at its first sample; ripple cuts are skipped. Ctrl+Space freezes the current or pending seek position and announces it; Space after a scrub returns to the scrub position, retaining the chosen loop mode. Ctrl+Q and Ctrl+W create new non-overlapping regions; Ctrl+L toggles looping; Enter commits all new regions only with SID List focus, never on a button.

Ctrl+Q/Ctrl+W and Enter in the player are unchanged. Enter processes all unsaved regions on a worker, using cached traces when available or scanning the source; wait for the capture completion announcement before saving the preset. New fragments contain initial chip state and cycle-timed SID register writes (including D418 Digi), not the original SID program or rendered PCM. MIDI and loop playback do not execute the C64; sound parameters remain live-editable. Start/End trim within the captured region; recapture to extend it. Legacy fragments are still readable with their old playback path; recapture them for the new engine. Encoded trace data is limited to 32 MiB per library. Delay tails from before Start are not stored, and analog history may differ at other sample rates. One monophonic fragment voice, with worker-based Note On preparation.

Ctrl+Q records live state and timed writes while the player sounds; Ctrl+W closes the region and enables cached looping. Pending regions are not stored in the preset; Enter commits all new regions. Wait for the completion announcement before saving.

## SID Fragments: mapping, trimming and live editing

Alt+S opens the fragment page. Tab reaches the list; Space auditions/stops from List, Grid or Value; Enter on a list row edits Original/Low/High Key; Delete removes it. Play a MIDI note with Original Key, Low Key or High Key focused to set that field. MIDI channel 5 by default. All captures (including unmapped ones) are embedded in presets.

In SID Fragments, Start and End have their own 0.100-second adjustment step, changeable with Alt+Left/Right down to 0.001 s. Alt+Up/Down adjusts the selected boundary even in Keyboard theme; Value also accepts Up/Down. Alt+E accepts decimal seconds. During Space audition, changing Start prepares the new position; End updates during playback. Player capture and batch marker navigation remain unchanged.

While auditioning with Space or holding a MIDI note, edit the playing fragment: Op1–3, Digi, filter, delay, master, routing, tempo, varispeed, Tune, Fine Tune, pan, velocity sensitivity and AHDSR update without retriggering. Envelope edits apply to the relevant stage without restarting it. End and Loop update during playback. Start edits during Space audition prepare the new position; for held MIDI notes the new Start applies on the next loop or trigger. New autonomous fragments restore their captured state for looping; preparation is worker-based.

## Seven stereo output pairs

Grid choices: Op1 Output (F2), Op2 Output (F3), Op3 Output (F4), Digi Output (F5), Filter Output Routing (F6), Delay Output (F7). Each chooses 1/2, 3/4, 5/6, 7/8, 9/10, 11/12 or 13/14; all default to 1/2. Sources assigned to the same pair sum before the analogue output stage. A moved source is no longer duplicated on Main. Unfiltered operators follow their Op Output; the shared filter follows Filter Output Routing. Delay receives the sum of all dry destination buses (including disabled host destinations), and its wet return follows Delay Output; dry routing changes clear the delay history to avoid leakage into Main. Master Volume and Stereo Width affect all pairs. Six new automatable choices are stored per playlist row and in project state. Enable all seven stereo buses in the host to maintain channel numbering; disabled destinations do not fall back to Main. Older projects without these controls default to 1/2.

In the main grid, Op1, Op2 and Op3 sections have their respective Op Output choices. Filter has Filter Output Routing, distinct from Filter Output gain. Each chooses 1/2 through 13/14. Global Audio Mode = Stereo / Routing (default) makes routing exclusive: sources sum before the analogue stage, with no automatic Main duplication. All four choices default to 1/2. Filtered operators follow the shared filter. Master Volume applies to all pairs. Four appended parameters are automatable and stored in .biscot presets and DAW projects. Audio Mode = Legacy Multichannel retains the original duplicated fixed stems for old projects; select Stereo / Routing for the new routing. Enable the required host buses. Digi Tune has its own sample output routing; independent Delay Output is available for SID Player and fragments.

Every existing output selector now has seven destinations. All six SID sources can be assigned independently, or summed on the same pair; Main is silent if no source or wet return is assigned there. Multitrack export writes all seven actual output pairs using the current routing. In the host enable the additional 13/14 bus. Existing raw routing indices and defaults are unchanged. Existing DAW automation envelopes for routing choices may need adjustment because the normalized choice range expanded. Previously captured BST1 fragments are readable; new saves use BST2 to include the extra pair output state. Legacy duplicated synth mode is unchanged.

## Compatibility and release

Back up presets and DAW projects. Older presets and legacy SID fragments remain readable, but new BST2 captures and newer library formats are not intended for older plugin versions. Re-capture legacy fragments for fast independent playback. Old normalized routing/Digi gain automation may need review. The visible keyboard audition mode does not delete mappings. The native player, synthetic fragments and Digi extraction are subject to the limitations described above; not a cycle-perfect hardware emulator.

GitHub tag `v0.99.10`; Windows archive `Biscot1-0.99.10-Windows-x64.zip`. If needed for the website, attach an identical `.vst3.zip` alias. [Release notes](../RELEASE_NOTES_0.99.10.md).


## TEST03 — Filter gain and sampler entry

SID Player F6 now includes Filter Input (-36 to +36 dB, 0.1 dB step) before the shared filter and Filter Output (-36 to +36 dB, 0.01 dB step) after the combined LP/BP/HP signal. Both default to 0 dB. Filter Output Routing remains the stereo destination selector. The new gains are host-automatable, stored per song and applied in fragment playback and WAV export. Existing presets and playlists without the new fields use neutral gain.

Alt+S with an empty library stays closed. Alt+D with an empty library opens Open SID Samples directly; cancelling or importing no samples does not open Digi Tune. A populated library with no MIDI mapping shows the list only, hiding Grid, Value and Edit (Open SID Samples and Edit Shortcuts remain available as appropriate). Completing a mapping enables the grid. Normal entry with existing mappings retains the last parameter selection. All three mapping fields, Original Key, Low Key and High Key, accept a played MIDI note while focused. Enter commits; Escape cancels.

After Enter captures new regions in the player, successful completion automatically opens the SID Fragments list at the current newly captured region, or the last new region if the current one was already saved. It does not focus the grid. Escape or Alt+S returns to the player, with the normal stopped-transport exit policy.


## TEST23 — reverse seek and parallel prefetch

Alt+P retains its shortcuts. The RAM-only cache holds up to 48 local and 48 historical checkpoints. Prefetch favours successive reverse destinations; on systems with at least four logical CPUs a second scan lane prepares historical checkpoints, limited to one additional lane per process. The extra lane pauses during explicit seeks, and speculative work is duty-cycle limited during playback. Silent hard-sync oscillator scanning jumps between sync events while preserving the digital state. No PCM prerender, disk cache, additional parameters or DAW timeline following. More RAM and background CPU are used; a cold seek still requires C64 execution, especially for complex SID programs.

## TEST22 — standalone player

The player no longer responds to MIDI notes or provides Alt+Enter note mapping. SID Transport retains Off/Pause/Play; the playlist does not follow the host timeline. Synth, Digi Tune and SID Fragments retain their MIDI routing. External playlist files are never updated automatically.

### TEST09: multiple SID chips and digital playback

Alt+H selects the desired SID in the same accessible grid. Only chips declared by the loaded tune can be selected. F1–F8 retain their existing page meanings; operator, Digi and filter pages address the selected chip. Transport, seek, delay and master controls are shared. Each chip has independent voice/Digi routing, pan, mute and synthesis settings; additional parameters are appended for DAW automation. Default positioning is left/right for two chips and left/centre/right for three. D418 digitized playback is improved and THCM voice-3 held-DAC playback is supported. Digital THCM samples are part of operator 3 rather than D418 Digi. Multi-chip fragment capture and Digi extraction are supported as described in TEST10 below; existing single-chip traces remain readable. Multitrack export respects each chip’s routing.

### TEST10: Digi sample banks and multi-SID fragments

Alt+D, Open SID Samples first recognizes the validated packed Pollytracker and THCM sample-table layouts and reads their original individual PCM samples before the player's mixer. The Pollytracker layout stores unsigned six-bit samples; the THCM table layout stores unsigned eight-bit samples. The samples are resampled into the existing 22050 Hz library at nominal reference rates (8000 and 8363 Hz respectively); original MOD loop metadata and song-specific pitches are not imported. Exact duplicate PCM is skipped. Unknown layouts fall back to capture of D418 (four-bit) and THCM DAC writes (eight-bit), per SID and per oscillator as applicable, for up to 300 source seconds per subsong. Mixed DAC streams cannot always be separated into their original instruments; other digi encoding techniques may require additional decoders. Up to ten seconds per stored sample and 64 MiB total PCM library.

Alt+P: select Start (Ctrl+Q) and End (Ctrl+W), then Enter. Multi-SID regions are captured in one C64 pass on the worker, with synchronized register traces for each chip and common timing. Alt+S: map the new fragment as usual. Alt+H selects the available chip grid; the same editable shortcuts are shared with the SID Player. Each chip has independent voice, Digi, filter and routing settings. Trim, envelope, transpose, master, tempo and effects remain common to the fragment. All chips sound together on one MIDI note (channel 5 by default), with autonomous loop rewind. Single-chip live capture remains unchanged; multi-chip capture uses the worker and native seek for player audition. Presets retain all traces and mix settings, within the existing combined 32 MiB trace budget. Older single-chip fragments remain readable.

## TEST11 — playlist multi-selection

In the Alt+P list, Ctrl+A marks all tracks; Shift+Space toggles the current track. Marked rows have a Selected prefix; unmarked rows have none. Shift+Up/Down extends a range and reversing direction contracts it while preserving previous marks. Releasing Shift retains the marks. Ctrl+Delete clears all marks. Delete removes marked rows, or the current row when none are marked, skipping locked tracks. Ctrl+Alt+S locks all marked songs if any is unlocked; if all are locked, it unlocks them. Managed SID files are not deleted from disk. Successful explicit playlist saving clears the marks. These keys are fixed in the list; grid and mapping editor behaviour is unchanged.

## TEST14 — Filter Engine

In the synth Global grid, Filter Engine follows Model and defaults to Biscot. In the SID Player (Alt+P), F6 exposes SID Filter Engine after SID Model. Its default is reSIDfp Default. With Original SID selected, the source chip determines the 6581/8580 family. Alt+H chooses each available chip independently. The same engine selection is available in SID Fragments (Alt+S).

Choices: Biscot, reSIDfp Default, reSIDfp Bright, reSIDfp Dark, reSIDfp Very Bright, reSIDfp Very Dark; TEST31.32 adds Biscot 8580 Warm. These are five curves per chip family, not calibrated physical revision names. Filter Input, Filter Output and master controls remain available. No automatic level matching. Old locked songs and old fragments retain Biscot; unlocked legacy songs migrate to reSIDfp unless an explicit engine was saved. New fragments retain the captured filter state. The original Biscot oscillators and envelopes are not replaced. reSIDfp may require more CPU.


### TEST15 — tracker identification and HVSC information

In Alt+P, press Alt+I to open Info. Music Player / Tracker (SIDId) shows the first signature match, with player name, author, release and other available information. Additional SIDId match identifies other music or digital routines. Unidentified means no signature matched. The scanner identifies code in the entire SID file, not necessarily the exact tracker of each subsong.

Ctrl+T opens HVSC. Install and update only after confirmation; Open HVSC opens the existing native SID file chooser in the collection. All documents are retained. Info automatically reads STIL, BUGlist and exact matched Musicians records when available. The standalone stores its collection next to its executable in the portable data root; VST3 stores its own in Documents/Biscot1-Synth/SIDPlayer/HVSC. The collection files are marked read-only, not an absolute restriction on copying, deletion or renaming in the Windows dialog. Official terms: https://hvsc.de/downloads. Updates replace the entire collection rather than applying incremental patches.

### TEST16 — silent boundaries

In Alt+P and Alt+S, navigation beyond the first/last item, grid edges and value limits does not repeat the current item. This also covers actual fragment Start/End limits, mapping lists and audio export menus. Shift+arrow still speaks when the marks change, including the final row. Tab cycling, playlist positions and explicit Keyboard-theme parameter recall remain unchanged.

### TEST17 — continuous SID playback

Ordinary playback no longer deliberately drops an audio block when the session mutex is busy. Speculative checkpoint maintenance is kept outside the audio lock and uses shorter work slices while playing. At 100% master and stereo width with delay off, the output mixer leaves the native float samples unchanged. Explicit seeks and song changes may still interrupt the signal. Audio-interface underruns and differences from the original analog chip are not covered by the bitwise block-partition test.


## TEST24 — Per-song mix, Infinite and comparison
In Alt+P each song/subsong retains its mix, Master Volume, length mode and trims. Grid, Value and Edit focus temporarily enables Infinite playback, preventing automatic track changes. Ctrl+M explicitly recalls this behavior. Leaving the grid restores the saved duration behavior.

F9 (or SID Compare in F1) toggles Original and Compare. Original uses factory defaults and is read-only for the mix and trims. Save and export use the working mix, and changing songs in the same playlist retains the audition mode. Toggling can require a seek and disables the active slice preview loop without deleting markers.

Outside the grid, 1 reads author, 2 the SID Released field (company/year where supplied), 3 the filename without .sid. Subsequent digits read the existing optional Subsong, Start, End, duration, Locked and position fields in order. Missing optional fields do not occupy a slot. Digits without a field are silent.

## TEST25.1 — Concise playlist announcements
The list and NVDA current-row reading announce only the extensionless name, subsong if applicable, duration and position. Selected remains the prefix for marked rows. Number keys retain all dynamic metadata fields, including author, Released, trim and lock.


## TEST27 — Playlist, pan and Digi Tune

Ctrl+P in Player inserts or edits a trailing pause (decimal seconds from 0.000, no fixed upper limit). The pause appears in the song row and is edited with Ctrl+P. Delay can decay during the tail. Playlist export creates a named folder (editable), with imported SID originals in `sid` and stereo-only files directly in `audio`, multitrack-only outputs in per-song folders, and combined exports split into `audio/stereo` and `audio/multitrack` (per-song subfolders). Each pause belongs to the preceding song. Four independent delay sends: Op1, Op2, Op3 and Digi Tune. Auto pan and envelope pan have independent amounts and curves per operator; only trigger polarity is global. Alt+D marks samples with Shift+Space, ranges with Shift+arrows, all with Ctrl+A, clears with Ctrl+Delete. Enter maps Original/Low/High Key; marked original PCM samples are concatenated in list order, retaining the sources. The resulting sample exports as one. Overlapping selected source mappings are removed; unrelated conflicts are rejected.

## TEST28 — Digi Tune audition, envelope depths and elastic audio

Space auditions the selected sample from List, Grid or Value without moving focus. Open SID Samples remembers the last selected directory across REAPER sessions. New per-sample parameters: Digi Envelope Pan Depth (-100/+100), Digi Envelope Volume Depth (0–100%, default 100), Digi Envelope Pitch Depth (-48/+48 semitones), Digi Time Stretch (25–400%, default 100), Digi Pitch Shift (-24/+24 semitones). All depths follow the existing AHDSR; at zero volume depth the gate still ends the voice. Traditional Tune/Fine Tune remain resampling. Stretch at 200% doubles duration at unchanged pitch; Pitch Shift +12 raises one octave without changing duration. The controls combine non-destructively; extreme ratios and very short samples may exhibit granular artifacts. Presets save all five edits. SF2/SFZ/LSFX bake static elastic changes into PCM; dynamic pan/pitch depths are native-only, and intermediate volume depth is approximated through sustain. Raw WAV stays unprocessed.

## TEST31.11 — Player FX (experimental VST3 hosting)

Alt+F opens the current song FX parameter grid, including locked songs. An empty playlist has no song FX grid. Four serial stereo inserts after the player mixer, delay and master. MIDI synth, tracker and sampler never enter the rack. The player master and stereo file export are processed; separately exported stems remain dry of these inserts.

- Ctrl+Up/Down: previous/next slot, including empty slots; cursor and Step are independent per effect.
- Ctrl+Shift+Up/Down or Ctrl+Page Up/Down: reorder the selected FX.
- F10 (TEST31.12): find VST3 modules in standard locations and focus Search VST3. Type one or more words from the module name or path (case-insensitive). Tab or Down moves to filtered results; Enter in the search field loads a unique match or focuses multiple results. Select a module with arrows and Enter; if it contains multiple effects, select the type and press Enter. Escape returns from search to the parameter grid. Browse VST3 supports nonstandard locations.
- Ctrl+B: bypass. Delete: remove the current FX slot (never the song).
- Ctrl+D: Delta Solo on the current insert (input delayed by the VST3 reported latency minus processed output). Ctrl+Shift+D: clear all deltas. Delta follows the insert when reordered, is cleared on bypass, and is not saved or applied to exports. Other FX remain in the chain. Dry history supports up to 262144 samples of latency per insert; if latency changes within a block, that block remains normally processed to avoid an unaligned subtraction. Delta does not change the total reported host latency.
- Ten-row parameter columns with silent edges; arrows, Home/End, Page Up/Down, Ctrl+Home/End and incremental search. Enter switches Grid/Value. Alt+Up/Down changes value, Alt+Left/Right changes Step, Alt+Shift+Up/Down uses larger steps, Backspace resets, Alt+E edits using the effect's own textual conversion.
- Space in Grid/Value plays/stops; Ctrl+Space plays/pauses. Escape leaves Edit or returns to the player without stopping playback.

TEST31.26: Each song owns its entire four-slot rack. New songs start with empty slots. Plugin identities, order, VST3 state, bypass, grid settings and routing belong to the song. Reordering, removing or replacing an effect does not affect other songs. Older shared-topology playlists are migrated in memory, preserving prior settings but assigning independent identities. Ctrl+S or Ctrl+Shift+S saves the FX with the playlist. The previous global SIDPlayerFX.xml is not read or written. A missing active plugin blocks stereo export rather than silently bypassing it.

Active FX latency is summed and reported to REAPER in player mode; leaving the player restores zero reported latency. Stereo export uses independent instances, processes pre-Start audio, discards the initial latency and drains the final samples to keep the original duration. A changing latency during export is rejected. Reverb tails beyond the configured pause are not automatically added. Live PDC changes and audible seek/scrub timing require real-host tests; separate live outputs are not delay-aligned by this initial implementation. Supports stereo-input/stereo-output VST3 effects without sidechain, not instruments. Plugin compatibility, licensing and text conversions depend on the plugin. Structural changes and saving plugin state may briefly interrupt audio. Invisible Limiter and NVDA have not yet been runtime-tested.

Stop, Pause, seek and loop never reset the current song's hosted VST3s. During SID silence the rack continues processing, preserving tails and latency histories. Changing songs recalls the independent rack, replacing instances with different identities and initialising latency compensation. The previous song's configured Tail is processed before advancing. A busy rack does not consume SID audio. Each stereo export file uses independent offline FX state.


### TEST31.16 — SID Player VST3 insert and send routing

F7 (Effects) in the song grid adds 24 parameters: for each of the four slots, **FX n Send Mode** (Off (Insert) / Send, default Off) and five independent source levels (Op1, Op2, Op3, Digi Tune, Filter), 0–200%, default 100%. Off preserves the existing insert behavior; Ctrl+B in Alt+F is the real bypass. In Insert mode, send levels are announced as unavailable and cannot be edited in the grid. In Send mode configure the hosted VST3 to 100% Wet (Dry 0%); its return is summed once into the stereo master and subsequent inserts process it. Operator taps are post volume/mute/pan and pre shared filter, Filter is the SID filter output and Digi Tune is the DAC. With multiple SIDs, the five levels apply to the corresponding aggregated sources. Separate outputs do not include VST3 returns.

All 24 controls are regular player parameters, stored per song, with slice Start/End/Curve automation (discrete mode) and REAPER automation. Reordering FX preserves the per-song settings and slice lanes by FX identity. External REAPER envelopes remain associated with slot-number parameter IDs. Removal/replacement resets the affected slot to defaults. Ctrl+S and Ctrl+Shift+S save; Ctrl+N starts a new playlist, without autosave. Stereo export uses identical routing and aligns each return to the master (preceding FX latency and own VST3 latency). Send Delta Solo isolates the polarity-inverted return for audition only. Song and pause durations are unchanged; no automatic extra tail. If latency changes during a Send processing block, export is aborted to avoid misalignment.

### TEST31.17 — Plugin keyboard boundary and dialogs

In Alt+F, Alt+Page Up/Down increases/decreases the current parameter by 40 steps in both Grid and Value, with silent value limits. Unassigned keys delivered to Biscot's editor are consumed across its environments, without dummy assignments in Edit Shortcuts. Existing commands, text editing, Tab and screen reader commands are retained. Escape first closes the active internal page or dialog; when unhandled on the main editor it remains available to leave the plugin. This is not a global keyboard hook: host or OS shortcuts intercepted before delivery to the plugin are outside its control.

In the Player, Ctrl+G focuses the list. Enter on an unlocked song row opens Start and End (unless a capture is ready); The pause appears in the song row before its position. Ctrl+P is the default editable shortcut for the trailing pause. Escape cancels these dialogs even from a focused text field, as well as slice boundary, playlist name, export and other modal choices. Native file dialogs keep their OS keyboard handling.

### TEST31.18 — Continuous hosted FX

The rack receives audio blocks even while the player is stopped. In Send mode source sends are silent during transport gaps and returns retain the last effective routing mode, including slice automation. Explicit bypass excludes the return but keeps the instance processing silent input. Outside the player the rack remains loaded and clocked with silence, never processing MIDI synth notes. Biscot’s built-in delay behavior is unchanged. FX format v3 also stores normalized parameter values; older opaque-state-only memories may require a temporary decoding instance, without resetting the live VST3. Changing songs or playlists, removing/replacing an effect or changing the host audio configuration can require fresh instances or preparation. Individual exported files remain independent and do not automatically include tails from other tracks. Actual continuity also depends on the hosted VST3 and the host delivering audio callbacks.

### TEST31.19 — Shared Player/FX controls, operator clipboard and Compare

Alt+F shares the configured Player commands for transport, song scrub (Ctrl+Left/Right), slice scrub (Ctrl+Shift+Left/Right), previous/next slice (Ctrl+Alt+Left/Right), boundary jumps, loop, capture and F9. Press Alt+F again to return to the previous Player control, as with Escape from the FX grid. Commands opening a Player page or dialog return to the Player first. Dedicated FX commands retain precedence: Ctrl+Up/Down selects an FX, Ctrl+Shift+Up/Down or Ctrl+Page Up/Down reorders it, Ctrl+B/D controls bypass/delta, and Alt+Page Up/Down adjusts the parameter. The SID grid now uses Ctrl+Up/Down for Global Volume; dedicated FX slot navigation is unchanged. Slice automation still targets Player parameters, not hosted VST3 parameters.

Close plugin (Alt+C) requests closure of a safely recognised floating Windows FX window; Alt+F4 uses the same request if delivered to the plugin. Escape from the Player returns to the synth. Player focus, including Ctrl+G, is retained by the processor and restored when the editor reopens. Alt+C is reserved in Synth/Player; any old assignment of this chord is disabled without resetting the other bindings. Unrecognised host windows must be closed by the host.

In Synth Operator 1/2/3 pages, Ctrl+C copies and Ctrl+V pastes parameters common to all three operators, matched by semantic name and domain. Operator-specific controls are untouched; text editing retains its native clipboard. The value clipboard belongs to the editor.

F9 avoids rebuilding the C64 machine when the position, pitch and timing remain compatible, without an active capture/trace loop or pending seek. Incompatible changes retain the safe seek path, so switching time can still depend on position. No hosted FX reset is introduced. REAPER/NVDA and real SID playback testing remain necessary.

### TEST31.20 — Exact focus, Escape and export tail
Escape in the synth closes the recognized floating FX window (Edit cancels first); Escape in the player returns to the synth. Alt+C and Alt+F4 record the active control before closing. Reopening the same instance restores the panel, page, parameter, playlist/current row or FX slot and control. Host window initialization no longer replaces the remembered control with the first button. Transient dialogs are not recreated. Ctrl+P is the customizable pause command. Enter decimal seconds to millisecond precision, e.g. 12.750. No fixed two-second maximum; numeric and audio-format limits still apply. The SID ends at End, and the pause is also the rendered file tail: delay and hosted FX process the tail using the last effective mix, including automated sends. Latency is drained without adding it to the duration. 0.000 adds no tail. Explicit-only playlist saving is unchanged.

### TEST31.22 – Song fades and independent FX grids

Ctrl+P edits the pause/tail; Alt+P is no longer the pause shortcut (it still opens the Player from the synth). Ctrl+I opens Fade In seconds, Fade In Curve, Fade Out seconds, Fade Out Curve, OK, Cancel. Default durations 0.000, curves Linear; additional curves Ease In, Ease Out, Smooth S and Equal Power. Durations are source-song time, relative to Start/End. A finite End is needed for Fade Out. In Compare and internal rendering, the fade attenuates the dry source, delay sends and VST3 sends before effects, preserving their tails. Original audition is unaffected. Settings are per song and saved explicitly with the playlist.

Alt+F replaces Alt+V. In the FX grid F1–F4 directly select slots, F5 decreases and F6 increases rows per column (1–36, default 10). F7/F8 do not open song pages; F9 Compare and F10 VST3 search remain available. Each occupied FX retains its grid size, cursor and step in the individual song rack, including after reordering. FX commands and list selection commands have their own editable scopes in the SID Player group of Edit Shortcuts. Old default pause/FX shortcuts are migrated; conflicting existing custom bindings are preserved. Dialogs use explicit focus order; Escape cancels. No automatic playlist saving.

### TEST31.23 — Slice content edits and concise dialogs

Ctrl+Alt+Shift+Backspace inside a completed slice opens Delete content. Choose Silence (keep length) or Ripple delete (join). Tab reaches OK and Cancel; Escape cancels. The source SID is never modified. Markers and automation keep original SID source coordinates; edits are persisted only by explicit playlist saving. Ctrl+Alt+Backspace removes the marker and its automation, restoring its original content. Original audition ignores cuts. Compare and export apply them; a long live ripple edit may require a seek, whereas export omits the removed frames. Hosted effects remain online. Tail (Ctrl+P) retains the previous pause/export-tail behavior. Fade in/out, Start/End and Slice start/end dialogs use concise field labels; a new slice start requires only Slice start, while a completed interval has both fields.

### TEST31.24 — Bounded scrub and faster capture
The manual slice scrub cursor holds at either edge independently of the audible loop. Outside a slice, Ctrl+Shift+Left/Right enters the nearest playable slice in that direction at its adjacent edge. Ctrl+Left/Right continues to use the song Seek Step (1–60 seconds); Alt+V sets it in a numeric dialog; the old Page shortcuts are retired. In song and FX Grid/Value, Alt+Page adjusts the parameter by 40 steps, never the scrub. Alt+Shift+Page is unused. From TEST31.44, Ctrl+Q/W marks immediately in Global and opens the boundary dialog immediately in a selected slice. New capture and scrub seeks without a ready trace use the existing native seek worker and checkpoint cache first; the full loop trace is prepared separately. Actual seek speed depends on the tune and available cache. Dedicated FX-grid bindings retain priority.


### TEST31.26 — Playlist tabs and incremental title search

Ctrl+N appends an empty tab. Ctrl+Tab / Ctrl+Shift+Tab switch to the next / previous tab with silent non-cyclic boundaries. Ctrl+F4 closes the tab; if unsaved or modified, choose Save, Discard or Cancel. Save on an unnamed list opens Save As. Closing the last tab leaves an empty list. Opening an already-open playlist switches to it; another file reuses an empty unnamed tab or opens a new tab. Switching stops playback and recalls the destination list's current song. Number 0 announces the active playlist name and tab position. No automatic external playlist writes; the REAPER project stores inactive tabs as well.

In the Ctrl+G list, title type-ahead follows classic Windows ListView behavior. Each letter renews the 1000 ms timeout; repeated identical letters cycle matching initials, and a different letter turns the entire sequence into a prefix. After the timeout a new search starts. Matching is case-insensitive from the beginning of the title; the list is not filtered or reordered. Existing digit and Space commands remain unchanged. Ctrl+Tab, Ctrl+Shift+Tab and Ctrl+F4 are editable in Edit Shortcuts.

**TEST31.27 – Song clipboard and playlist sets.** In SID List (Ctrl+G), Ctrl+C copies only the current song, even when other songs are marked. Ctrl+V appends an independent copy to the active playlist and selects it. Mix, trim, fades, tail, lock, slices, automation and FX chain are preserved (with new insert identities). In the Grid Ctrl+C/V copy/paste standalone slices; in Alt+F they copy/paste FX slots; text fields retain their native clipboard. The song clipboard is per-instance RAM and survives tab changes. Ctrl+Alt+Shift+S opens Save Playlist Set and saves all tabs in their current order, including their selected songs and active tab, to one `.biscot-sidset` file in Documents/Biscot1-Synth/SIDPlayer/Playlists/Playlist Sets. It does not overwrite existing files, save individual playlists or change their names or dirty status. Alt+O also opens a set: its tabs are appended without removing open lists (an empty unnamed tab may be reused), restoring the saved active tab. Loaded lists are independent copies with their original display names, disconnected from original individual files; Ctrl+S requests a new filename. Native SID files remain library references; synthetic clips are embedded from TEST31.43. No autosave.

**TEST31.28 – Reorder songs.** In SID List (Ctrl+G), Alt+Up/Down moves only the current song one position, including locked songs and when other songs are marked. Focus follows the song, marks follow their rows, and boundaries are silent. The SID and FX are not reloaded. Alt+arrows in parameter grids retain their original functions. Both commands are in Edit Shortcuts. The new order is written only on an explicit save.

### TEST31.29 – FX clipboard, original audition and render review

In Alt+F, Ctrl+C copies the current FX slot (VST3, state, parameters, bypass and grid settings); Ctrl+V pastes into the current slot in any song or playlist. The clipboard is per-instance and RAM-only. A pasted slot is independent; the source song's send settings and automation are not copied. Replacing a slot follows the normal FX replacement logic. Ctrl+B, Ctrl+D and Ctrl+Shift+D also operate on the last selected slot in the song list and song grid without moving focus. Song Length Mode remains accessible by Tab. Text fields retain native editing. F9 Original outputs the dry signal aligned to the total rack latency, clocking each hosted FX with independent silent input (both Insert and Send) and discarding its output. F9 cuts previous tails at both audition transitions, resets each hosted FX and clears the internal delay and audition histories. The new path fills its lookahead at the unchanged rack latency (a brief silent interval is possible); saved bypass flags remain unchanged and export uses the song mix. Global (Alt+G) hides slice curves, while Alt+Q/W displays them for the local slice. Page Up/Down in song Grid/Value navigates within the column; in the list it navigates rows. Alt+Page still adjusts the parameter by 40 steps. Alt+F retains its own Page behaviour. Play exported audio, after Export Audio, opens the last successful render in the system default audio app; if there are multiple files, a chooser opens. The last export folder is remembered per instance, not on disk.

### TEST31.30 – Slice scrub and position after confirmation

Confirming Slice Start/End preserves the position captured before the dialog, clamped to the first or last playable frame if necessary, instead of jumping to Start. Ctrl+Shift+Left/Right moves by the configured interval (200 ms by default) with silent boundaries. At normal playback speed the seek worker reuses RAM-only SID sequencer checkpoints approximately every 100 ms; changes to mix, automation or source invalidate the checkpoints. Playlist storage and grid shortcuts are unchanged.

Ctrl+Z and Ctrl+Shift+Z are reserved for DAW Undo/Redo while navigating the plugin; they cannot be assigned in Edit Shortcuts. Tracker Pattern and Song internal Undo/Redo now use Ctrl+Alt+Z and Ctrl+Alt+Shift+Z. Text fields retain local Undo/Redo and modal dialogs retain keyboard protection. Actual forwarding of unhandled shortcuts depends on the host.


### TEST31.32 – Biscot 8580 Warm and cutoff calibration

In the synth Global grid, Filter Engine (after Model) offers a seventh choice, **Biscot 8580 Warm**. In the SID Player use Alt+L, F6, SID Filter Engine; the option also applies to SID 2/3 (Alt+H) and SID Fragments. Classic Biscot retains its voicing, resonance and mode mix; its 8580 cutoff now follows the approximately linear 7 Hz/register law measured from reSIDfp Default at PAL clock. Fixed Euler substeps and digital centre-frequency correction extend the high cutoff range safely. In TEST31.32 the classic Biscot 6581 and the five reSIDfp curves were unchanged; TEST31.41 calibrates the classic 6581.

Warm is a separate native Biscot filter, with two TPT integrators and three functional stages (LP/BP/HP), not a four-pole filter. The 8580 calibration follows reSIDfp centres and resonance, with a gentle low shelf, smooth saturation and pure LP/BP/HP taps, without the classic model's added BP leakage into LP. Warm selects 8580 filter voicing regardless of Model; Model still controls oscillator and output-stage character. Existing cutoff, resonance, gain, routing, LFO and automation controls remain available. No additional reported host latency.

The existing six raw engine IDs and parameter IDs are unchanged; presets and playlists retain their choice. Existing classic Biscot 8580 mixes will sound different due to the requested calibration. Existing DAW normalized automation of the Filter Engine selector may require editing because the choice count changes from six to seven. New fragments tag the filter engine in BST6 state; BST1–BST5 remain readable. Switching filter engines clears incompatible filter history without restarting the C64 CPU. This is a first musical voicing, not an exact analog circuit replica.


**TEST31.36 – Slice boundary correction (historical behavior, superseded by TEST31.44).** With an active slice, Ctrl+Q updates Start and Ctrl+W updates End at the manual scrub cursor (or playhead when not scrubbing), without creating another slice. Automation and content edits are preserved. Reversed or overlapping boundaries are rejected. Double presses retain the numeric dialog; outside slices in Global mode Ctrl+Q starts a new region. Ctrl+Period still permits adjacent regions.


**TEST31.37 – FX Delete, per-song slice recall and scrub.** In Alt+F, Delete removes only the current VST3 slot; text fields retain native Delete. The former Ctrl+Delete default migrates unless a custom binding conflicts. Each song remembers its active slice, Start/End context and loop; returning seeks to that slice Start. Global remains Global. Recall does not start stopped transport. Scrub retains 200 ms steps and uses up to 512 checkpoints approximately 50 ms apart at normal speed, with less repeated work in the seek worker. Navigation data is persisted only on explicit playlist save.

**TEST31.38 – Silent SID transport.** Space (Play/Stop), Ctrl+Space (Play/Pause), song scrub and slice scrub no longer announce successful transport operations, including from Alt+F. Errors remain spoken. The Play/Stop button is removed from the Player and Tab order; shortcuts and the host transport parameter remain available. Seek Step changes and explicit slice navigation remain announced. The Play exported audio button is unchanged in this test (see TEST31.57 for native file manager behavior).

**TEST31.39 – Player noise and adjacent slices.** In TEST31.39, Alt+L, F8 Master, Noise Character (0–1, step 0.001) blends Biscot's clean noise (0) with the 23-bit SID noise register (1, default to preserve previous playback). Noise Pitch (−24/+24 semitones, step 0.1, default 0) changes only the noise clock, including SID waveform tables alternating noise and tonal waves. In that version both controls were shared; from TEST31.41 Noise Pitch is independent per operator and chip. Original restores the reference settings. Ctrl+W at the next slice's Start closes the preceding slice at exactly that boundary, without gaps or overlaps, retaining its automation. Settings are persisted by explicit playlist saves.

**TEST31.40 – Pending Start and adjacent slices.** Ctrl+Q in a free interval retains the pending Start when Ctrl+Alt+Right/Left navigates to an existing slice. Navigation pins the exact destination Start independently of the audible loop. Ctrl+W completes the pending slice first; its End may exactly match the next slice Start. Slice scrubbing and boundary jumps do not discard the pending capture. An invalid End retains the pending Start for another attempt.


### TEST31.41 – Endpoints, keyboard, scrubbing and 6581 calibration

- Independent Start/End from the first edit, including Mute/Solo.
- Ctrl+Q/W commits the marker and triggers speech on the first press. A second press within 250 ms opens the numeric editor for the committed marker; Escape keeps the first edit.
- Ctrl+Z and Ctrl+Shift+Z are forwarded to REAPER’s Main keymap on Windows through its host API; other keys are not forwarded.
- Two seek-cache configurations retain Original/Compare checkpoints, with additional nearby reverse prefetch. Cold seeks still depend on the SID program.
- Alt+L F1: common Noise Character; F2/F3/F4: independent Noise Pitch (−24/+24 semitones), including SID 2/3. Legacy shared pitch values migrate to each operator. F8 is reserved for master controls.
- New synth instances default to Biscot 8580 Warm. 6581 Dirtier retains the original Biscot filter, with cutoff calibrated against the bundled reSIDfp 6581 Default measured response; digital substeps and prewarp preserve the usable high cutoff range and nonzero minimum. Saturation, mode blend, resonance character and topology remain Biscot. Not a measurement of a physical R4 chip.


## TEST31.43 – Autonomous SID playlist slices

Ctrl+Q/W mark a slice. The worker prepares its SID register traces and initial state for loop playback and scrubbing. In the grid, Ctrl+C copies the selected slice. If capture is pending, Capturing slice is followed by Slice copied. Ctrl+G focuses the list, Ctrl+Tab changes playlists, and Ctrl+V appends an autonomous row starting at zero. Alt+Up/Down reorders it. Copying an autonomous row also excludes the Alt+F VST3 slots. Ctrl+X removes only the original marker if its trace is ready, not musical content.

Each clip contains one to three SID traces, initial state, register writes, mix settings and automation, not PCM or a C64 program. Internal delay settings are retained, but delay-buffer history and hosted VST3 instances are not. Playback and Alt+S recapture do not require the original SID file. Explicit playlist/set saves embed the clips. Prepared native slices use a bounded RAM cache. Limits: 32 MiB per trace group and 64 MiB per playlist/set file. Transitions use the existing playlist transport; gapless playback and splicing inside a single song row are not guaranteed/provided. Audio export remains one render per row. Analogue history follows the existing Alt+S capture approximations.


**TEST31.44 – Stable Global, editable silent slices, Intro and playlist focus.** Alt+G exits the loop and deselects the local grid while remembering the last selected slice. Playback and normal scrubbing do not switch editing scope; stored automation still plays. Alt+Q/W recalls the last slice and seeks to its Start when entering from Global. Ctrl+Q/W opens the Start/End numeric dialog immediately for a selected slice; in Global it marks a new region. Ctrl+Alt+Shift+Backspace, Silence, sets both SID Master Volume endpoints to zero as ordinary automation; Ripple delete is unchanged. Legacy silent regions migrate to this lane. Ctrl+Space updates the manual resume anchor to the exact paused position; Space resumes from that point and manual Stop returns to the anchor. Scrubbing moves the anchor. Ctrl+P opens Intro and Tail in seconds with three decimals. Intro adds silence without consuming the SID source; pausing preserves the remaining intro and manual seeking skips it. Export adds identical leading silence on all outputs. Playlist accessibility focus is reinforced on content changes and dialog return.

**TEST31.45 – Slice selection and copy.** Ctrl+Alt+Left/Right moves by slice index when a slice is explicitly selected, even when stopped or loop audition is off. Global and Ctrl+Period retain cursor-relative navigation. Borders are silent. Selecting a slice immediately activates Slice Start in the grid, independently of focus. Ctrl+C copies the selected slice even from the list; in Global it copies the current song. Ctrl+V in the list appends the clipboard content as a new row. Alt+G clears the editing selection without forgetting it. Alt+F and text fields retain their own clipboard behaviour.

### TEST31.46 — SID Mix editing

Player activation focuses the playlist list. Copy a selected slice with Ctrl+C. Paste with Ctrl+V in an empty playlist to create a Mix. In an existing Mix, scrub to the desired insertion cursor (Ctrl+L to disable looping if needed), then paste. The cursor advances to the end of the inserted fragment, so another paste appends there. Pasting into an ordinary finite SID creates a derived Mix row while retaining the original. Rewind to the song start and press Space to listen from the beginning. Alt+R renames only unlocked Mix rows; the Mix prefix remains fixed. Save the playlist with Ctrl+S or Ctrl+Shift+S.

Each segment embeds its own register trace and initial SID state; no original SID files or PCM are required. Child engines are prepared on load. Local audio controls and automation are retained; the Mix owns its own Alt+F chain. Tempo and speed are common to the Mix. Initial limits: 128 segments, 32 MiB encoded traces, one hour, millisecond timeline. Copying across multiple Mix segments and direct Alt+S from a Mix are not yet supported. Preparing the first Mix from a long SID can take time; destinations with ripple deletions are rejected. Hard cuts can cause natural audio discontinuities; no automatic fade is imposed.

### TEST31.47 — Precise seek and local Mix slices

Ctrl+J opens a single Position, seconds field containing the current position to three decimal places. Enter 28 for 28.000 seconds, or 28.125 for 28 seconds and 125 milliseconds. Enter confirms and Esc cancels. The seek is bounded by the song and updates the resume anchor.

A Mix exposes a continuous sequence of local slices, including fragments with different one-, two- or three-SID configurations. The grid exposes the chips of the selected fragment, with no Global editing context for a Mix. Ctrl+L toggles loop playback and retains local editing. Alt+G does not change the Mix. Scrubbing and Ctrl+J select the reached slice; ordinary playback does not automatically change the editing selection. Physical-boundary navigation directly restores captured states. Tempo, speed and the Alt+F chain remain common to the Mix.

Enter on a Mix row captures all playable slices in timeline order into Alt+S. Captures retain synthetic register traces, chip count and effective Start mix; Alt+S does not yet support the player's continuous Start/End automation lanes. Hosted VST3 slots are excluded. Full automation stays in the playlist. Physical segment boundaries cannot yet be edited with Ctrl+Q/W and Mix Ctrl+X is not implemented. Ripple Delete skips a region in playback without physically compacting the source data.

### TEST31.48 — Monitoring metronome

Ctrl+Shift+M toggles the player metronome. Press the same shortcut twice quickly (within about 320 ms) to open the settings without changing the On/Off state. The shortcut is editable in Edit Shortcuts and works in the FX grid; opening the dialog from Alt+F returns to the player.

Numeric fields: Volume (0–1000%, default 100), Beats per bar (1–32, default 4), Beat unit (1, 2, 4, 8, 16, default 4), Subdivisions per beat (1–8, default 1), Accent (0 disables the accent, default 150%, maximum 200%), Beat pitch (100–4000 Hz, default 1000), Accent pitch (100–4000 Hz, default 1600), Click length (1–100 ms, default 20). Tab moves between fields, Enter applies, Escape cancels. Host BPM is displayed when opening the dialog but cannot be edited here.

The click follows the host-reported BPM during independent player playback, without changing SID speed. The downbeat starts with monitoring; it is not locked to host PPQ position. Pause, stop and seeks requiring preparation reset the phase. The click is added only to Main after effects, never to SID data, stems, captures or internal export. It is also suppressed when the host reports non-realtime rendering. Disable it before realtime DAW recording/rendering. Settings and On/Off are session-local to the instance, not saved in playlists or presets. The click defaults to off.


TEST31.49: in a Mix, Delete Slice and Ripple Delete remove the synthetic traces and automation, closing the timeline. Deleting the last slice removes the Mix row. Silence keeps its duration; old ripple-only regions are compacted on the next deletion. Monitoring metronome volume now reaches 1000%, default 100%; high settings may clip the output.

TEST31.50: the player remembers a source cursor in seconds for each song or Mix, including across playlist tabs. Escape closes the player without resetting the cursor; reopening focuses the list, and Space plays from the remembered position. Explicit playlist and REAPER project saves include the position; cursor-only movement does not mark the playlist as edited. Automatic progression starts the next song at its beginning. Play at the exclusive final boundary restarts playback; the first Mix slice at frame zero is handled like later boundaries.

## Portable Biscot1 Player (TEST31.51)

Extract the complete Biscot1-Player folder and launch Biscot1-Player.exe. The playlist receives initial focus. Audio Settings selects the output device; WASAPI Shared is the only backend. All seven logical pairs are summed for stereo monitoring, with split offline export unchanged. MIDI, synth, tracker and Alt+S/Alt+D capture editors are not exposed; Alt+Q/W remain Player slice endpoint commands. Copy the complete existing SIDPlayer folder alongside the EXE to reuse its SID library, playlists and databases. Settings and Audio Export are local; no playlist autosave. VST3 Folder provides a path field and Browse button; the default is the VST3 directory beside the EXE. F10 in Alt+F searches the current folder and installed effects. Third-party plug-ins may have their own licensing and data requirements. Double Ctrl+Shift+M opens the BPM (default 120) and metronome settings; single press toggles monitoring. On first launch, if FFmpeg is missing, the Player automatically downloads the Gyan Windows Essentials release over HTTPS, verifies its SHA-256 checksum, and installs the three programs and licence in Tools/FFmpeg. Screen reader announcements indicate start and completion; the Player remains usable during download. Restart after a failure to retry. An existing manual Tools/ffmpeg.exe is still accepted. FLAC/MP3/AAC are available once setup completes; WAV/AIFF are always native. The Synth VST3 is unchanged.

## TEST31.53 — Player and portable session

The parameter grid starts closed in both products. Alt+L opens/focuses it; Ctrl+G or Escape closes it and focuses the playlist (since TEST32.05). Alt+P returns to the synth in the VST3. With the grid closed, Tab traverses the list, information, Open SID (Ctrl+O), Open Playlist (Alt+O), Open Multi Playlist (Ctrl+Alt+O), Save Playlist As (Ctrl+Shift+S), Export Audio (Alt+Shift+W), Play exported audio, Database and the remaining controls. The open grid adds its parameter controls to the cycle. Ctrl+Alt+Space replaces Ctrl+Backspace for rewind.

Single playlists use SIDPlayer/Playlists and .biscot-sidplaylist. Ctrl+Alt+Shift+S saves all open lists to SIDPlayer/MultiPlaylists as .biscot-sidmultiplaylist; Ctrl+Alt+O opens a group, adding its lists to the existing workspace. Legacy .biscot-sidset files can still be opened by browsing to their old location.

Standalone only: Ctrl+Z and Ctrl+Shift+Z undo and redo workspace edits (up to 24 in-memory snapshots; rapid edits may be grouped). Restoring history stops playback and focuses the list. On normal exit, Settings/LastSession.xml stores open lists, active list, selected rows, cursor positions and unsaved edits without overwriting named playlists. Startup restores the workspace stopped, with the grid closed. Undo history is not persisted. The VST3 leaves Undo/Redo to REAPER and does not create this session file.

## TEST31.54 — Cue markers, position and information

In both builds, Ctrl+Alt+P toggles last-position recall for the current song or Mix (default Off). Manual song/tab changes start at zero or explicit trim Start unless the row opts in. Reopening the project/portable session still restores the active position; automatic progression always starts at the beginning. From TEST31.66 Alt+G toggles Global/Slice even with the grid closed. Alt+L preserves the context; a Mix remains slice-based.

Digits 1–9 and 0 recall the ten cue slots in the current bank; an empty slot reports that the marker is not set, an occupied slot seeks. Only Shift+digit sets or replaces a marker. Apostrophe (') selects the previous bank; ì selects the next bank, up to 100 banks of ten, with silent boundaries. A song change resets to the first bank. Markers are per-row playlist data, absolute source seconds; they do not automatically move with structural Mix edits. In the Keyboard-theme parameter grid the digits retain direct parameter navigation; use the list or Standard theme for marker digits. Native numeric text entry is preserved.

Ctrl+1 file name; Ctrl+2 author; Ctrl+3 company/Released header; Ctrl+4 subsong; Ctrl+5 duration; Ctrl+6 Intro, or Tail if no Intro; Ctrl+7 Tail when both exist; Ctrl+8 SIDId tracker; Ctrl+9 chip count and model(s), current Mix fragment; Ctrl+0 playlist name; Ctrl+apostrophe source time and row position. New commands are available in Edit Shortcuts.

## TEST31.54.1 — Playlist announcement

In both VST3 and portable Player, NVDA+Up reads the current row without repeating Ctrl+G. The configured list-focus shortcut is announced only when entering the list with Tab or Shift+Tab, not during navigation or shortcut recall.

## TEST31.55 — Slice settings clipboard and navigation

Ctrl+C/V retains the synthetic content clipboard (Mix). Ctrl+Shift+C copies the selected slice's duration and all slice-eligible grid settings, including static values, Start/End and curve domains, into a separate clipboard. Ctrl+Shift+V applies a copy at the current song or Mix cursor without copying SID registers, audio or the four Alt+F plug-in states. Start is the paste position; End is offset by the copied duration. Ordinary SID songs reject overlap with an existing slice. In a Mix, the interval must fit within a single existing destination slice, which is subdivided as necessary, preserving source material, total duration and the outside automation segments. Song-wide transport controls are not copied. Both shortcuts are customizable in Edit Shortcuts.

Ctrl+Left/Right immediately refreshes the editing context after seeking: Global for ordinary SID songs, current slice for Mixes (no Global). Ctrl+Alt+Left/Right navigates from the cursor in Global and subsequently from the selected slice index, including while stopped or during audio preparation. Navigation queues the seek directly; loop preparation can follow in the worker. Boundaries remain silent. Both VST3 and portable Player share this behavior.


## TEST31.55.1 — Slice settings paste

Ctrl+Shift+C/V is a Player command even in the numeric grid field; Ctrl+C/V/X remains native text editing there. A successful paste supersedes an unfinished Start marker; a failed paste leaves it and the existing slices unchanged. Adjacent boundaries retain their original precision. Error messages distinguish overlaps, song End, missing Mix material and too-short remainder slices. In a Mix, settings must fit inside existing source material within one slice; no audio is added.

### TEST31.55.2 – Selected slice clipboard
Ctrl+C uses the engine's completed slice selection directly, independently of grid visibility and pending audio seeks. Ctrl+Shift+C copies only duration and settings. Explicit navigation to a completed slice enables both copy commands even if another Start marker is pending; copying preserves that pending marker. In Global, Ctrl+C still copies the whole song. Marker bank updates do not change the slice selection; navigation to slices in other songs preserves the explicit selection. Content and settings copy errors are distinct. Plain Ctrl+C/V/X remain text commands in the numeric editor.

### TEST31.55.3 – Editing the current slice Start and End
Ctrl+Q and Ctrl+W resolve a completed selected slice independently of focus and asynchronous seeking. In Global, when the cursor is inside a completed slice, the shortcuts also open that slice's existing boundary dialog (focus on Start or End respectively). Tab switches fields; Enter confirms while retaining all automation lanes of that slice. Both boundaries can be extended or shortened without creating a new slice or overlapping another interval. Outside slices, with no active selection, Ctrl+Q sets a new Start and Ctrl+W completes it. A separate unfinished Start remains available during editing and is discarded only if a confirmed resize covers it. Ctrl+W still completes a valid pending interval exactly at the following slice Start. Global remains stable during playback. Physical Mix boundaries remain fixed as in previous versions. Applies to VST3 and portable Player.

### TEST31.55.4 – Playlist interoperability and explicit reopening
VST3 and portable Player use the same playlist format and disk reader. Open Playlist (Alt+O) always reads the selected file, even if its tab is already open. An unchanged tab is replaced; a divergent copy whose clean status cannot be established is preserved in a separate tab named `(previous copy)` and detached from the original file, which is not overwritten. The Player's local session still saves every tab and its cursor. On the next startup, only playlists known to have no unsaved local edits may be refreshed from disk; local changes and unclassified legacy sessions are preserved. Undo/Redo restores the actual history snapshot, never an externally changed file. The Info field reports `Slices: N`, the actual number of slices restored by the engine, including Mixes. The original managed SID files and used VST3 effects must be available to both installations; SIDPlayer layout and playlist formats are unchanged.


### TEST31.56 – Directional slice scrub and lighter transport

Ctrl+Shift+Left when entering from beyond a slice retains the logical editing cursor on the last playable frame, while the audible seek starts up to 120 ms before End so the tail can be heard before the loop wraps. Ctrl+Shift+Right enters at Start. An exact shared boundary can also be entered backwards. Subsequent presses use the configured step (200 ms by default) and silent boundaries.

Transport and slice navigation update recall metadata without rebuilding all automation lanes. Loading uses an immutable parameter-ID lookup; native seeking retains useful recent C64 machines in the rolling cache and avoids redundant warm-up controls. In the portable player, recognized navigation-only commands skip the per-key Undo workspace copy; periodic checkpoints and checkpoints before edits remain active. No playlist format or shortcut changes. Cold seeks still depend on the SID program.


### TEST31.57 – Organized export and native file manager

Both VST3 and standalone share the same export: original SID copies in `sid`, rendered stereo and/or numbered stems in `audio`. Row numbers use the full playlist positions (for example 03, 09, 16); no renumbering of the selected subset. Play exported audio opens the audio folder in Explorer on Windows even when it contains only one file. Native Ctrl+Space, Ctrl+A, Shift selection and Open/Play are handled by Windows and the associated player. Mix and captured clips do not produce artificial SID files.

### TEST31.58 – Audio export folders and Square slice defaults

Stereo Mix writes directly into `audio`. Seven Stereo Outputs writes one numbered song folder under `audio`, with all seven output files inside. Stereo and Outputs writes mixes into `audio/stereo` and song folders into `audio/multitrack`. Play exported audio still opens the native file manager at `audio`; enter the desired subfolder for combined or multitrack exports. Original playlist numbering and the separate `sid` folder remain. New slice automation lanes default to Square on all eligible parameters, including additional SID chips; explicit existing curves and the legacy Linear fallback for stored lanes without a curve are preserved. Song fades and tracker automation are unchanged.


### TEST31.59 – Stereo-first export and contextual fades

The first export menu level is Stereo Mix (stereo only), Seven Stereo Outputs (multitrack only), then Stereo and Outputs (both). Format and sample-rate submenus are unchanged. Ctrl+I opens the same four fade fields for the selected completed slice, with a numbered title such as Slice 3 Fades. In Global it edits the song fade as before. Slice durations are measured on the slice source clock; the default is 0.000 seconds, Linear. Local and song fades multiply, and are applied to source and sends before delay and hosted FX, keeping effect tails. Original audition bypasses the fades. The slice fade is independent of Master Volume automation and follows slice copy/paste, playlist and workspace storage, and audio export. Structural Mix cropping preserves the existing fade envelope; confirming a new fade dialog reanchors it to the current slice.

### TEST31.60 – Split selected slice

Shift+A divides the selected completed slice at the current manual scrub cursor (or playback position). Both resulting intervals must be at least one millisecond long. The right-hand slice is selected in Start mode and the cursor remains at the split. Existing automation and fades are cropped to retain the original envelope; the audio source and other slices are not moved. The command is configurable in Edit Shortcuts. Save the playlist normally to retain the edit.

### TEST31.61 – Decimal seconds for song Start and End

Enter on a playlist row opens Start and End. Both accept the exact value copied from the Ctrl+J Position, seconds field: for example `253.720` equals `4:13.720` and `4.13.720`. The existing notation `7.57` still means 7 minutes and 57 seconds; use three decimal digits with a point (`7.570`) or a decimal comma (`7,57`) for raw fractional seconds. Integer seconds (`253`), zero for Start and an empty field for the automatic value are also accepted. Existing bounds and End > Start validation remain unchanged. No playlist format or seek engine changes.

### TEST31.62 – Experimental native SID transport index

Native SID playback now builds a reusable in-memory timeline of C64 machine states. Ordinary seek shortcuts are unchanged. The worker indexes the current tune in one forward pass, typically with a 200 ms interval (larger for long tunes); unchanged RAM pages are shared and snapshots can be restored repeatedly. A first jump outside indexed history can still require scanning. The normal audio warm-up and FX latency remain. Changes to tune, sample rate or machine-affecting seek settings can require rebuilding the index. Captured clips and Mix items retain their existing transport. This is experimental and does not store a rendered WAV or write an index to disk.

### TEST31.63 – Faster Original/Compare and Remember Position

F9 retains independent indexes for Original and Compare whenever pitch, noise pitch or tempo differs. The worker prewarms the inactive configuration, prioritizing the current cursor. Ctrl+Alt+P updates the Remember Position flag and, on enabling, the cursor; normal timer/save handling persists automation rather than serializing it on the keystroke. A third RAM index retains the last visited native SID configuration; reuse requires identical file bytes, subsong and machine configuration. Playlist position recall semantics are unchanged. Cold seeks, changed machine settings and external FX latency can still incur delay. No shortcut or playlist format changes.

### TEST31.64 — Global Volume and accessible VST3 export

The **Global Volume** slider immediately follows the SID List in Tab order. Up/Down changes it by five points, Ctrl+Up/Down does the same from the SID List, Grid, Value, Edit and normal synth editor. The default is 80 on a 0–100 linear-amplitude scale. The SID Master Volume remains editable/automatable in its original grid. Global Volume is only a final listening gain; it is not in the parameter catalog, song, slice, preset, DAW state, workspace or internal export plan. The VST3 applies it after all processing on all enabled output buses, including DAW recordings and offline renders (since TEST31.65). Biscot1 internal exports remain independent. The portable applies it after summing the seven stereo buses and before WASAPI Shared. Changes ramp for 5 ms without a limiter or compressor. Each build remembers its last volume in a separate GlobalVolume.txt preference (portable Settings; VST3 application-data folder), never in a song. The old factory Ctrl+Up/Down song navigation is removed from the SID grid; the dedicated FX slot and tracker navigation shortcuts remain unchanged. The VST3 Export mode/format/rate list is now embedded in the host editor, with native list focus and keyboard/screen-reader announcements; the portable keeps the existing modal choice list. Right/Enter opens a submenu, Left returns, Escape cancels. No change to export formats or folder layout.


**TEST31.66 – Grid feedback and transport.** Value edits speak only the formatted value; navigation retains the complete parameter/context label. Alt+G toggles Global and Slice Start in the list, grid and FX area; leaving the slice preserves the cursor. Re-entry selects the slice containing the cursor, or recalls the last selected slice at its Start. Alt+Q/W still chooses Start/End. Mix has no global musical parameter context: Ctrl+L toggles its loop and Alt+G does not change it. Alt+V opens Seek interval (1–60 seconds, default 5, per-instance RAM); Enter confirms and Escape cancels. List Left/Right and Ctrl+Left/Right share this interval. Ctrl+Shift+Left/Right uses the slice interval set with Alt+Shift+V. Grid Alt+Page still adjusts parameter values.


**TEST31.67 – Slice scrub.** Alt+Shift+V opens a millisecond field, range 100–5000, default 200. Enter confirms, Escape cancels. The interval stays in per-instance RAM, independent of Alt+V, songs and playlists. Ctrl+Shift+Left/Right respects slice boundaries. Ctrl+L toggles loop including Mix; Alt+G leaves Mix looping unchanged and reports that Global is unavailable.


**TEST31.68 – Automatic protection on import.** Ctrl+O / Open SID adds each newly imported SID and subsong locked. Ctrl+Alt+S unlocks selected rows for editing or deletion. Normal filter defaults are preserved; existing playlists, clipboard copies and Mix items retain their existing lock behavior.

**TEST31.69 – True read-only lock.** Locked SID and Mix rows play their complete saved working version, including slices, automation, fades, trim, intro/tail, content edits and hosted VST3 effects. F9, Alt+L and Alt+F are unavailable; musical settings, boundaries, markers and effects cannot be changed. Ctrl+Alt+S unlocks. In SID List, Ctrl+C copies the complete locked song, Ctrl+X explicitly cuts it, and Ctrl+V pastes it into any playlist with its lock and settings intact. Delete still protects locked rows. Alt+Up/Down reorders them. Ctrl+A followed by Ctrl+Alt+S locks all rows if any are unlocked; repeat to unlock all. Playback, normal seek, listening loops, Global Volume and export remain available. Existing effects and automation stay active.

### TEST31.70 — Experimental SID v5
Initial support for up to four chips. Alt+H also selects SID 4 when present; Ctrl+F4 still closes the playlist. Files requiring more than four chips or OPL are not supported. From TEST31.71 v5 stereo hints are interpreted; the existing seven output buses remain. Embedded lengths are a fallback when HVSC has no duration. See `Docs/SID_FORMAT_ROADMAP.md`.

### TEST31.71 — SID selector and v5 stereo

Alt+H opens an accessible list of chips actually present in the player or fragment. Up/Down selects with silent boundaries; Enter confirms and opens the chip grid; Escape cancels. The four old chip shortcuts are retired; Ctrl+F4 still closes the playlist. F8 exposes SID Stereo Position: Original SID (default), Left, Center, Right. Original follows the v5 author layout; Compare allows overrides. All 16 layout/mode combinations are implemented for up to 15 chips in the layout function, but playback remains limited to four chips, without OPL. Legacy files retain their previous positioning. The read-only lock prevents access to the player grid.


### TEST31.72 — Up to 15 SIDs and legacy WebSID

The player supports up to 15 chips (45 oscillators), in both SID v5 and the experimental WebSID 0x004E extension. Alt+H shows only chips present and opens their grid; parameters and automation are independent. The seven stereo output buses remain shared. Live MIDI synth is unchanged. OPL, PRG/D64 and other standalone DAC formats are future work. Experimental support does not guarantee every nonstandard variant.

### TEST31.73 — Single-core SID DSP optimization

Audible rendering advances digital state exactly between sample boundaries and shares stereo filter work only when input and history are identical. The full 15-chip/45-oscillator capacity, filter equations and mix calibration are retained. No new settings, shortcuts or audio worker threads. Applies to SID player, capture and render; live MIDI synthesis is unchanged. Repeat the 10/15 SID CPU benchmarks with identical host buffer and sample-rate settings.

### TEST31.74 — Multi-SID mixer calibration

For v5 and WebSID explicit stereo layouts, one common gain is derived from the busiest output side, counting centered chips on both sides. Balanced 4/8/10-chip stereo tunes gain about 6 dB versus TEST31.73. Legacy PSID/RSID v1–v4 mixing is unchanged. No added compressor, limiter or dynamic normalization. User stereo overrides do not change other chips' gain; extreme Compare settings may require extra headroom. TEST31.73 CPU optimizations are retained.

### TEST31.75 — Exact reSIDfp filter optimization
Shared nominal 6581 current lookup and exact stationary-state skipping for both models. No new parameter, unchanged calibration, latency and scrub.

### TEST31.76 — libsidplayfp reference mixer calibration

Supersedes TEST31.74's conservative gain law. One SID stays unchanged; traditional dual and triple SID use the libsidplayfp stereo matrix scaled by 1/sqrt(2) and 1/sqrt(3). Explicit v5 and WebSID layouts use 1/sqrt(number of contributing chips) independently on each side, counting centered chips on both sides. Coefficients use the upstream Q16 precision. The matrix applies to playback, capture replay, outputs, sends and export. Compare pan edits leave other chips' gains fixed; an otherwise empty side uses unity if a chip is moved there. No added limiter or clipping in the float mixer. Peaks can exceed 0 dBFS: check headroom before integer export. Global Volume stays separate (100 unity, default 80). Existing saved multi-SID songs can be louder, without changes to saved parameters. This aligns mixer coefficients, not absolute waveform identity with another emulator.

### TEST31.77 — Player keyboard corrections
Digits only recall cue markers; Shift+digit is the only create/replace command. Escape cancels the unsaved-playlist close prompt. Direct grid section keys include the selected SID before the parameter name and value only on an unlocked multi-SID grid. Alt+H is inactive for a single SID or locked row.

## TEST31.78 — Live Dual SID

F1 SID Configuration: Single SID (default, legacy engine and routing) or Dual SID. Independent parameter banks; Alt+H selects the chip, F1–F12 select its sections. Both MIDI channels default to 1; chip pans default to 100L/100R. Post-mix pan preserves the internal stereo at center, folds contributions to the selected side at the extremes. Stereo Mix or Separate SID Outputs (1/2 and 3/4, enable the second bus in the host; otherwise use the main mix). Since TEST31.78.3, MIDI Mode is shared between both chips (Unison, Chord or Chord 6); their MIDI channels remain independent in Unison/Chord. Chord 6 uses SID 1 MIDI channel and alternates the six slots across chips. Since TEST31.78.5 both chip-wide pans remain visible and editable in Chord 6, using a separate bank with Center defaults. Unison/Chord retain their own saved positions. About reports the exact development build. Operator pan and modulation remain available. SID Pan uses integer steps 1, 2, 5, 10, 20 via the usual step shortcuts, with a shared step selection for the two SID pans. The first grid row is the initial focus of a fresh instance; subsequent openings restore the saved location. SID 2 has independent deterministic drift seeds from the first Note On, including Full Reset. Since TEST31.78.1, Dual Chord and Chord 6 default to Op1 Master independently on each SID: all three operators follow their own chip’s Op1 level, amp ADSR, portamento, PWM and pedal switch. Stored individual values are preserved; select Independent to use them. Unison and Single SID are unchanged. Chord 6 uses the same per-chip mix normalization as Chord. Digi Tune and Fragments share SID 1 in live Dual, with legacy editor/preview routing. Tracker remains Single SID. No automatic limiter; summed signal can peak higher. Added parameters are saved in presets and projects.


### TEST31.79 — Player Escape and CPU
Ctrl+F4 on an edited playlist opens Save/Discard/Cancel; Escape cancels without writing or closing. The filter memoizes only proven exact equilibrium states with unchanged inputs and coefficients. Native rendering avoids unused PCM16 conversion and reuses the routing matrix for each render. No quality, latency or Dual SID parameter changes.


### TEST31.80 — Synth Chord and CPU
Single SID Chord defaults to Op1 Master; saved Independent presets remain unchanged. Exact pitch, gain, portamento and filter coefficient reuse; stereo filter sharing only for identical input and history. Player DSP restored to 31.78.5, Escape fix retained.

### TEST31.81 — Synth CPU optimization, phase 1
Direct live parameter reads for Single and Dual SID, preserving sample-rate automation; Op1 Master sharing is resolved once per sample. Tracker retains the generic path. DSP equations, routing and the player are unchanged.

### TEST31.82 — Synth CPU optimization, phase 2
The Single and Dual live synth use a dedicated 1x oscillator path when all effective Ring and Sync controls are off. Both noise clocks, phase histories, PWM, TEST, combined wave tables and sample-rate automation are preserved. Ring/Sync retain the original adaptive 2x–16x loop; tracker and native player DSP retain their original paths.

### TEST31.83 — Synth CPU optimization, phase 3
Live Main-only routing bypasses the seven-bus mixer in Single SID and each internal Dual SID engine. Sample-rate route automation, independent analog output histories, Separate SID Outputs, legacy duplicated stems and custom routing remain intact. Unused auxiliary channels stay at the block-cleared value. Tracker, Digi Tune, Fragments and native player processing are unchanged.

### TEST31.84 — Synth CPU optimization, phase 4
The synth pitch memo now retains the exact frequency and phase increment together. The live 1x combined Pulse table path caches DC correction and RMS compensation by exact waveform, SID model and pulse width; its phase-dependent aperture integral remains sample-rate. Dynamic pitch and PWM, Ring/Sync, tracker arithmetic and native player processing are preserved. The tuning memo is also used by the generic synth renderer with unchanged arithmetic.

### TEST31.85 — Synth CPU optimization, phase 5
Live Single and Dual paths read only the controls needed by the current stage of the seven envelopes per chip. Attack and Decay reuse exact coefficients until effective values or sample rate change. Hold, Release, Sustain and AHDSR Trigger retain the original transitions and audio-rate automation. Active LFOs memoize phase increment and smoothing coefficient using exact keys; modulation, One Shot, Delay, Drift and Lace remain unchanged. Tracker and sampler keep their original processing paths.

### TEST31.86 — Synth CPU optimization, phase 6
Biscot filters cache cutoff, resonance and sample-rate dependencies separately; Warm also retains the original TPT denominator and output gain. Native filters keep all substeps, Newton prewarp, losses and saturation. Live Single/Dual share only pure coefficients across stereo channels within each chip, not divergent audio states. Tracker retains per-channel caches; reSIDfp and native SID Player remain unchanged. Audio-rate automation and presets are preserved.

### TEST31.87 — Synth CPU optimization, phase 7
Both live engines share a single immutable prepared waveform bank. Voice, noise, LFO, envelope, filter and output-stage histories remain independent. The Dual mixer prepares pan coefficients once per block (the existing pan snapshot cadence) and uses direct bus pointers. SID 2 uses the dedicated Dual path; SID 1 retains the generic fallback. Idle detection short-circuits held-key, gate and pedal-latch blockers. MIDI routing, presets, native player and tracker remain unchanged; host CPU still requires REAPER measurement.

### TEST31.88 — SID Player CPU, phase 1

Main-only exclusive routing bypasses the seven-bus mixer; native frames carry an exact routing tag so six known-zero auxiliary pairs can skip matrix summing, while delay and FX taps remain in the queue. Multi-trace rendering skips unrequested pairs, retaining both sides when needed for stereo panning.

### TEST31.89 — SID Player CPU, phase 2

Per-chip and per-voice exact-key caches reuse pitch ratios, noise ratios and filter I/O gain conversions. Unchanged voice ratios no longer recalculate digital frequency. All routing, register writes, seek restores and slice control application remain active.

### TEST31.90 — SID Player CPU, phase 3

Waveform-specific audio paths compute noise, pulse width and Ring source only when needed; cache audio phase increments and combined Pulse correction without Ring/Sync. Digital stepping, OSC3 readback, Digi and seek state remain unchanged. Live MIDI synth and tracker unchanged; CPU savings require REAPER measurement.

### TEST31.91 — SID Player exact digital clock phase 4

Skip unused Hard Sync edge calculations for short non-sync intervals. Jump integral sample phases directly between frame boundaries when exact; preserve the original order of nonzero DAC additions and use the original loop for fractional phases. No digital clock is skipped. Synth and tracker unchanged.

### TEST31.92 — SID Player exact filter optimization phase 5

Use shared pure Biscot filter coefficient caches with independent stereo integrator histories. For reSIDfp, the player alone may remember a proved stationary state while the quantized input, cutoff, model, engine, resonance and routing are unchanged. Keep fractional filter clocks and all snapshot fields; invalidate stationary proofs on reset and restore. The live synth retains its existing DSP path. Local parity: 240,000 direct reSIDfp channel cases and 72,908 full player frames.

### TEST31.93 — SID Player phase 6: exact register trace reuse

The existing bounded RAM slice bank can now be consulted again when an interval must be prepared. Its key distinguishes the full original file, subsong, host sample rate, slice bounds, base mix and effective tempo. Autonomous register playback caches the next event deadline and requested output pointers per render call, preserving all timed writes and audio states. Full-song native PSID/RSID execution remains the authoritative playback path; no automatic register-only replacement or PCM cache. All six player optimization releases are cumulative. Windows/host CPU measurements are still required.

### TEST31.94 — Idle callback work reduction

One fresh host transport snapshot per audio callback; stopped MIDI-free Digi Tune and SID Fragments skip unused rendering preparation. Free LFO clocks, MIDI wakeup, pending previews and FX tails remain supported. No new controls or preset format changes. Windows host CPU measurements remain necessary.
When both Dual SID engines sleep and no MIDI or auxiliary rendering is needed, the silent mixer and pan loop are bypassed.


### TEST31.95 — HVSC installation and version checks

Automatic asynchronous version checks on player activation; opt-in download of a full 7z collection, staged extraction and rollback. VST3 and portable use their own SIDPlayer/HVSC. Ctrl+T opens the HVSC menu; legacy database import remains temporarily available. Updates currently replace the complete collection, not incremental patches. Archive unit tests passed on Linux.


### TEST31.96 — HVSC document and length integration

Read Songlengths.md5 and STIL directly from the installed HVSC DOCUMENTS folder; preserve earlier imported documents as fallback. Refresh cached official lengths after version changes; row-specific Manual duration and Infinite remain independent. Info includes exact-match musician source records and BUGlist comments when available. Musician matching tested against synthetic fixtures only. Linux metadata and personal-length unit tests passed.


### TEST31.97 — HVSC native menu and collection safeguards

Ctrl+T and the existing Length Database button are now HVSC: status, download/install, check, cancel and Open HVSC using the existing native chooser. Old manual database import controls removed; previously imported documents remain readable. Each player keeps its own data root. Full 7z replacement uses staging, validation, read-only files, rollback and safe extraction. Read-only is best effort, not a guarantee against native Windows copy/rename/delete. No changes to SID copy/lock logic, tracker or DSP. Archive, metadata, length and targeted structural tests passed. The live version API, full real corpus and Windows GUI/build are not tested. Updates download the full collection, not incremental archives.

### TEST31.98 — HVSC Windows linker fix

Windows linker fix: libarchive and dependencies use the static /MT CRT, explicit BCrypt linkage, and an early HVSC archive link test before the full build. No player or DSP behavior changes.


### TEST31.99 — Modal downloads and bulk SID import

HVSC downloads and updates open an accessible modal progress dialog. The percentage is based on the actual HTTP Content-Length when available; extraction reports completed archive entries, then installation and database preparation. Escape or Cancel requests cancellation; the dialog remains until cleanup finishes. Open HVSC is not offered before a validated installation or while an installation/update is running. On success a short two-note cue uses Biscot's own band-limited Pulse waveform, independent of the musical state, and the screen reader announces completion. The portable FFmpeg installer uses the same progress and completion notification. The cue requires an active audio callback and is excluded from offline rendering.

Ctrl+O and the Windows native chooser remain unchanged. After the chooser closes, a separate worker reads and copies selected SID files and prepares independent subsong rows. The UI publishes the rows and refreshes the database once; selection and lock behavior are unchanged. Invalid files are skipped. Cancelling an import does not add rows; already created SID library copies are retained. The candidate fix targets the reported Ctrl+A multi-file crash; the exact Windows crash has not been reproduced. Full native Windows GUI and NVDA verification remains necessary.

### TEST32.00 — Faster bulk SID import

Normal imports refresh durations only for newly added rows. A new HVSC version or an explicit refresh still checks the entire playlist. The import worker reuses the already-read file bytes for embedded duration metadata. Portable undo history avoids repeated work during bulk preparation and compares sparse mix settings. File copying, locked defaults and modal HVSC download behavior are unchanged.

### TEST32.01 — Edit-driven portable history

The idle timer no longer copies every playlist once per 250 ms. A workspace observer marks relevant playlist tree changes, including row insertion/removal/reordering, mixer, slice and FX edits; notifications coalesce into history updates only when needed. Cursor and selection changes do not create undo entries. Ctrl+Z, Ctrl+Shift+Z, 24 in-memory snapshots, private session restore and explicit saves remain available. Host undo and musical DSP are unchanged. The local gate test verifies 18,000 idle ticks with no captures and coalescing of 60,000 notifications. Windows portable performance still requires runtime verification.


### TEST32.02
Windows compile fix for the portable Undo observer; behavior unchanged from TEST32.01.


### TEST32.03 — Shared playlist source recovery

Both products keep independent SID libraries and HVSC collections. If a normal playlist SID cannot be read, Biscot tries related names (including collision-numbered copies) in the current library, then the current collection's Songlengths.md5 path. The candidate must match the saved SID MD5 and subsong. The original source is copied into the current private library; no existing different file is overwritten and no other installation is searched. Mix, FX, slices and manual lengths are preserved. Normal readable files use the previous path. If recovery is impossible, restore the original SID in the corresponding SID folder; the playlist itself does not contain ordinary SID binaries. No change to Undo/Redo or the DSP.

### TEST32.04 — CI guard fix

The Dual SID pan check derives the development build ID from the portable entry point and verifies the About label. No functional changes from TEST32.03.

### TEST32.05 — Extended filter gains and listening to locked slices
Filter Input and Filter Output now span -36 to +36 dB (steps 0.1 and 0.01 dB respectively), for the live synth (both chips), tracker catalog, player (all 15 chips) and captured/printed SID audio. Parameter IDs and default 0 dB remain unchanged. Existing absolute dB values remain valid; host automation stored as normalized positions may change its effective gain and should be checked.

Alt+L opens or focuses the parameter grid only for unlocked songs; Ctrl+G returns to the list and closes the grid. Alt+G toggles Global/Slice without opening the grid. When unlocked, it announces the context followed by the selected parameter and its value, e.g. Global song. Op2 Volume, 303 %. Locked items announce only the listening context, with the grid and FX editing unavailable. Ctrl+Alt+Left/Right navigates existing slices without turning on loop playback; Ctrl+L toggles loop and the choice is retained on horizontal navigation. With loop off, slices act as markers and their saved automation/fades still play. Alt+G to Global or whole-song seek leaves the loop. Mix retains its local-only context. Musical edits remain forbidden while locked.

### TEST32.06 — Slice speech and merge

- Ctrl+Alt+Left/Right: slice number in List, Start context and current parameter/value in Grid.
- Alt+Q/W: Start/End context with current parameter/value in Grid; Ctrl+Alt+I: full slice number, count, boundaries, loop and content mode.
- Ctrl+Alt+Shift+Left/Right: extend or contract contiguous slice selection (silent at gaps); Ctrl+H: merge into leftmost slice, retaining its automation lanes, curve domains and fades. No source audio is removed by the merge; no later lanes are retained. The loop retains its current state.
- Locked or Original items cannot be merged. Merging across distinct Mix trace source boundaries or between different content modes is rejected to preserve capture and ripple semantics. Selection is transient and not saved.
- Shared player implementation; no synth or tracker DSP, playlist schema or portable history changes.

## TEST32.08: Tracker MIDI mode

In the synth F1 grid, select Tracker as the final MIDI Mode for Single or Dual SID. Select the Tracker Pattern slot, root note (60 = C4), transpose, loop, speed, tempo sync and free BPM. Play MIDI notes to start and transpose the pattern. Existing Op1 Mode Trigger controls whether a new key restarts (Trigger) or continues (Legato) the phrase; existing Op1 Sustain Pedal controls whether CC64 holds the phrase transport. The existing per-operator portamento and envelope controls remain available. Dual mode uses SID 1's MIDI channel and reference phrase controls. Compiled Pattern parameter IDs are used directly without OP remapping: current generic OP cells address Op1, and filter/LFO cells retain their original destinations. All oscillators remain available; unprogrammed parameters remain under synth control. The current Pattern Editor has one generic note/operator lane, not three independent lanes; Song Editor lanes are not imported. The existing pattern bank is saved in plugin state.

TEST32.08 removes the three redundant TEST32.07 controls and restores the silent forward Tab path to Edit Shortcuts while retaining explicit Pattern name announcements. Retired IDs are reserved and not exposed to the host.

## TEST32.09: independent Dual SID Tracker
In Dual SID, use Alt+H to select SID 1 or SID 2, then F1 for that chip’s Global grid. Select Tracker in the MIDI Mode of each chip, then choose its Pattern, Root Note, Transpose, Loop, Speed, Tempo Sync and BPM. Each chip has its own existing MIDI channel, trigger, pedal, portamento, Pattern clock and key state. Same channels layer the two Patterns; different channels play independently. One chip can use Tracker and the other Unison or Chord. Chord 6 is a shared six-voice mode, incompatible with Tracker; select it after leaving Tracker on both chips (or explicitly enter mode 2). The Pattern library and editor remain unchanged.

## TEST32.10: Sound Tracker CPU optimization

MIDI Tracker now reuses the established Single and Dual SID DSP optimizations, through a dedicated reader preserving Pattern override priority and per-operator transposition. Transport still advances every sample; BPM and Loop are read at step boundaries. Controls, Patterns, Songs and player are unchanged. REAPER CPU and audio comparisons with TEST32.09 remain required.


## TEST32.11: independent operator Patterns

Select MIDI Mode Tracker in F1. The Op1 (F2), Op2 (F3) and Op3 (F4) pages have Tracker Pattern Enable, Pattern, Root Note, Transpose, Loop, Speed, Tempo Sync and BPM. Enable Off plays ordinary MIDI notes; On runs the assigned Pattern. Enable changes take effect at the next MIDI phrase. Each operator uses its existing Mode Trigger, Sustain Pedal and Portamento. In Dual SID, Alt+H retains the current parameter when available on the other chip; up to six Patterns can play at once, using the existing chip MIDI channels. Generic OP Pattern columns address the destination operator. Filter and LFO generators are shared per chip. TEST32.12 uses Song-style ownership (see below). The Pattern/Song editors and library are unchanged. TEST32.09/32.10 patches retain Op1's Pattern selection; Op2 and Op3 initially use ordinary synthesis, so previous multi-OP Tracker patches may need new assignments. No change to SID Fragments, player or Pattern resolution.

## TEST32.12: filter and LFO resource ownership

In Tracker MIDI Mode, F6 Filter contains Filter Owner; F7, F8 and F9 contain LFO1, LFO2 and LFO3 Owner. Select Op1, Op2 or Op3 independently for each SID. The Song Editor rule is reused: a sole claimant automatically controls the resource; for multiple claimants, the preferred owner wins if it is a claimant, otherwise the first claimant wins. Operator LFO depths remain independent. Use the existing Op1/2/3 To Filter switches for filter routing; as in Song, Pattern cells do not override the shared routing. Filter Owner also selects the filter note reference. Song Editor and stored Song data remain unchanged.

## TEST32.13: player sound shaping
In the live Dual SID synth, Alt+H toggles the two chips directly, keeping the corresponding parameter. In the player the dynamic selector remains. F2–F4: Pan Scale and Mode (Gate + Pitch / Pitch / Held Pitch) next to Pan; Pulse Width Depth next to Offset; Triangle, Saw, Pulse and Noise Replace next to Waveform. F6: Filter Cutoff Depth. Depth is 100% original, 0% fixed midpoint, negative inverted; existing offsets remain. Pan Scale is signed, positive bass-left/treble-right, C4 centre. Replacement choices affect only the source waveform bits, not a subsequent replacement. Full Waveform override takes priority. F9 Original bypasses the new edits. All controls use the existing song/slice storage. New BST9 traces read in TEST32.13 and later; earlier trace formats remain readable.

## TEST32.14: exact replacement of all waveforms
F2–F4, after Waveform: fifteen Replace selectors, one for each nonempty combination of the Triangle, Saw, Pulse and Noise bits. Original SID preserves that exact combination; another choice replaces it with the selected waveform. Replacements always inspect the original mask: Triangle + Pulse set to Saw is not further processed by Saw Replace. The four TEST32.13 single-wave selectors now affect only their exact single waveform, not combined waveforms; set the new combination selectors explicitly to reproduce any earlier combined-wave edits. Full Waveform override takes priority, F9 Original bypasses the edits, and selective replacement still protects the digital TEST-held pulse. Independent per operator and chip, with existing song and slice automation storage. No BST9 format change.

## TEST32.15: all 15 live synth and tracker waveforms
F2–F4: the existing Wave control has seven appended combinations with Noise, for a total of 15 choices per operator in Single and Dual SID. The tracker OP Wave (parameter selection with 6, Enter) uses the same names and range. The eight existing indices remain unchanged. The new choices reuse the musical Noise Combine law; the older Noise Combine switch remains available and does not apply the mix twice. Previously saved raw enum values and Pattern IDs remain unchanged; host automation saved as normalized Wave values may require remapping because the choice range grew. The player retains its separate waveform mapping. These are musical Biscot combinations, not a claim of literal hardware noise behavior.

## TEST32.16: fine player cutoff controls
F6: SID Cutoff Offset and Filter Cutoff Depth use 0.001% minimum steps and three decimal digits, including slice edits. Coarser steps remain selectable using the existing keyboard commands. Ranges, defaults and IDs are unchanged. Biscot filters accept fractional cutoff; reSIDfp retains 11-bit SID register quantization.

## TEST32.17: synth Noise Pitch and Noise Key Follow
In F2/F3/F4, immediately after Wave, every operator of both SIDs has Noise Pitch (-48.0 to +48.0 semitones, 0.1 step, default 0) and Noise Key Follow (Chromatic, Fixed; default Chromatic). Chromatic follows the effective oscillator pitch including modulation; Fixed uses C4 as its reference and ignores played notes, bend and tonal modulation. Noise Pitch affects both noise clocks without changing tonal phase. The increment is capped at 0.45 of sample rate, as for the tonal oscillators. Noise Character remains global to each chip. Legacy Noise Combine remains available for older patches. In the tracker (6, Enter) select OP Noise Pitch and OP Noise Key Follow; these work in Sound Tracker Patterns and Song Editor lanes. No player changes.

## TEST32.18: digital noise synthesis
See [TEST32.18 release notes](../RELEASE_NOTES_0.99.10_TEST32.18.md) for all nine controls, ranges, interaction modes, tracker access, player automation and the Original audition bypass.

## TEST32.20: SID Fragments in the synth
In Single SID choose MIDI Mode: SID Fragments after Tracker. Select any Alt+S register capture, even unmapped. Fragment Root Note sets the original MIDI pitch (60 = C4). Play on MIDI channel 1. Alt+H cycles captured chips and announces the parameter and value. Fragment controls are shared with Alt+S, including all nine digital noise controls per operator. Channels 4 and 5 remain independent. Legacy descriptors require recapture. Synth LFOs, arpeggiator and per-operator AHDSR are not yet wired.

### TEST32.22 — SID Fragment LFOs
In Single SID Fragments MIDI mode use F6, F7, F8 for the three LFOs and Alt+H to select the chip. Alt+S exposes the same controls at the end of the grid. Pitch, PWM, level, pan, cutoff and six noise depths per operator are stored per fragment/chip. Zero depths preserve the unmodulated sound; Noise Duty requires Periodicity. Trigger/One Shot restart on a new trigger, not at every loop.

### TEST32.23 — SID Fragment envelopes and oscillator interaction
In Single SID / SID Fragments, the three operator pages (F2–F4) include Envelope Mode (Original, Multiply, Replace), Attack, Hold, Decay, Sustain, Release, Ring Modulation and Hard Sync (Original, Off, On). These controls are also available in Alt+S and are saved per fragment and per captured SID. Alt+H selects the chip. Multiply shapes the captured envelope; Replace substitutes the Biscot AHDSR, triggered by the captured operator Gate. Filter Envelope (F5) has On/Off, AHDSR and bipolar Envelope Depth in percent of the cutoff register range; it follows the combined captured Gate of the three voices. The original filter routing and mode remain in force. Original/Off defaults preserve the original capture. TEST-held and waveform-free digital events keep the captured amplitude and control bits. Internal rewinds restart the added envelopes from the captured gate state. Ring/Sync uses the existing SID oscillator topology; original raw OSC3/ENV3 readback remains unchanged. This test does not yet include the synth arpeggiator or the complete cross-modulation matrix.

### TEST32.24 — Tonal key follow, fragment arpeggiator and Cross LFO

Single and Dual SID synth: Op1/2/3 Key Follow (next to Pitch) is independent of Noise Key Follow. Chromatic preserves the previous behavior. Fixed uses C4 as reference, retaining Pitch, Fine Pitch and pitch modulation while omitting MIDI note, portamento, bend and tonal arpeggiator offsets. Tracker operator picker: OP Key Follow. In SID Fragments MIDI mode, F9 opens the capture-wide arpeggiator (Off, Up, Down, Pendulum, Held Order, Random; Rate, Octave Up/Down, Glide Depth). F12 opens three Cross LFO Source / Target / Depth routes per chip, also available in Alt+S. Alt+H continues to select the chip; the arpeggiator controls the complete capture. Fragment SID Seq and OSC/ENV Cross are not implemented yet.

## TEST32.27 — Navigation and transport (supersedes earlier marker and Tab instructions)

Alt+S/D enter the list and announce the environment. Ctrl+G returns to the list; Alt+L opens the grid. List Tab skips the grid. Grid Enter opens Value, Value Tab opens Edit, Enter commits. Ordinary synth Tab skips Value/Edit. Escape or the same Alt+S/D returns to the synth; Alt+P opens the Player and returns from the VST3 Player to the synth.

Alt+S: Space restarts from the last scrub/pause anchor; Ctrl+Space captures the pause position; Ctrl+Alt+Space restarts at context Start. In the Player Ctrl+Q/W set markers directly. F1 Slice Start/End edits the selected slice numerically; the old marker dialogs are removed.

### TEST32.29 — Fragment tempo and oscillator controls
In F1, set SID Original BPM to match the captured sequence and enable SID BPM Sync. The fragment follows subsequent host tempo changes without retriggering; existing speed limits apply. Op1/2/3 Key Follow in the operator pages is independent of Noise Key Follow. Fixed preserves captured internal pitch movement but excludes keyboard transposition. None before Original SID silences the operator, or the selected original waveform mask in a replacement row. The original trace is retained.

### TEST32.30 — Player waveform None
F2–F4: Waveform and all fifteen exact Replace selectors per operator now include None before Original SID, for all chips and for Global and Slice. None silences the entire operator in Waveform or only the specified original waveform in Replace (existing TEST/THCM protection remains). Old playlist and slice values are retained; existing normalized host waveform automation may need remapping. F9 Original is unchanged.

## TEST32.55: C64 project interchange and filter

In the VST3, open the C64 tracker with Alt+Q and use Ctrl+O in Pattern or F2 Song to load a `.biscot-c64project` created by the Player. In F2 Song, Shift+Enter offers Export SID, Export PRG, Load C64 project and Save C64 project (plus Open SID when available). Ctrl+S continues to save the complete Biscot1 preset; REAPER host state remains independent. Native projects include the native banks, SID settings and embedded Fragments; loading replaces the current native project and shared Fragment library, not the extended Synth Song bank. Portable Ctrl+O/Ctrl+S are unchanged.

In the native tracker, cutoff modulation continues while unfiltered operators play. Local Pitch/PWM destinations do not claim a shared LFO generator, and cutoff-depth ownership is separate from generator ownership. Filter Owner and Filter Operators remain independent.

## TEST32.56: C64 export and monitor
In the Commodore 64 tracker, Ctrl+T opens the monitor. Left/Right navigate six fields with silent edges. The last field, SID file size, reports the compiled PSID size in KB (1024 bytes) and bytes, including the 124-byte header, and flags non-exportable programs. The compiler may select new exact native recurrence and shared phrase programs; previous decoders and nominal ordered SID write timing are preserved. No project or musical parameter changes.

### TEST32.57 — SID Fragments in the portable Player

Alt+Shift+Q opens the Commodore 64 Tracker from the portable Player. Customize Open Commodore 64 tracker in the SID Player group of Edit Shortcuts; Alt+Q and Alt+W retain the existing Player Slice Start/End commands. Alt+S opens the complete shared SID Fragment editor from Player or Tracker; a completed capture opens its new list item. Ctrl+G returns to the list, Alt+L opens the grid, Space auditions, Escape returns to the originating workspace. List Enter does not map MIDI notes in portable; grid Enter still edits values. No Synth or Digi Tune workspace is added. Musical controls, subslices, automation and chip selection are shared with VST3; synchronized preview uses the C64 tracker BPM.

Player Ctrl+S saves a playlist. Tracker/Fragment Ctrl+S saves the entire `.biscot-c64project`, including embedded unused Fragments, while Ctrl+Shift+S chooses another filename. Tracker Ctrl+O loads the project; F2 Shift+Enter provides Load/Save/Save As and SID/PRG export. Playlist documents stay separate. VST3 preset saving and MIDI mapping are unchanged. The TEST32.56 music compiler is unchanged.

### TEST32.58 — deep C64 export

In F2, Shift+Enter, Export SID or Export PRG runs the deeper search for smaller representations and verifies them on the emulated 6510. The dialog announces stage/attempt percentages, not estimated time remaining. Escape or Cancel requests cancellation. The normal save chooser opens when compilation succeeds. Tracker playback retains the fast compiler. Ctrl+T reports a preliminary SID size estimate or the exact last compiled export size while the project remains unchanged.

### TEST32.59 native musical export
Deep SID/PRG export additionally tests shared note/instrument operands and native LFO phase programs. It retains the previous verified result whenever smaller or more suitable for CPU headroom. The progress dialog and Ctrl+T SID size field retain their existing behavior. No new shortcuts or project formats.

### TEST32.60 offline ROM phrases
Deep export can reuse exact per-register phrases. The previous encodings remain available; the candidate must pass the nominal 6510 bus verification and CPU budget. No shortcut changes.

### TEST32.61: C64 export profiles

In C64 Tracker, F2 Song, Shift+Enter: Export uses the official direct-write compiler; Export PRG uses the same engine. Legacy remains an explicit alternative. The mathematical kernel is not yet available for every project; the export announcement identifies the register-stream backend when used. Whole Pattern/Song initialization prompts to save unsaved C64 projects. Cancel or save failure prevents initialization.

Ctrl+T, Left/Right: the five preview fields are followed by compiled PSID size, loaded RAM, BSS (including alignment and total RAM), Zero Page, mean CPU, peak CPU and write timing. Exact figures refer to the current revision's most recently compiled export and name the profile. CPU measurements are nominal 6510 cycles, excluding VIC-II/IRQ stalls. Edges remain silent, Escape restores the previous focus; export progress and Cancel remain. Research 10 size/peak targets are not yet reached; listen and test on hardware before publishing native SID files. See RELEASE_NOTES_0.99.10_TEST32.61.md.

### C64 Tracker: native BPM (TEST32.65)

New projects use a non-editable BPM combo box. Each choice shows BPM and an integer number of video frames per sixteenth-note step. Choices follow the selected PAL or NTSC clock within the existing 20–400 BPM range; changing the clock updates the list. PAL 125.31 BPM (six frames) is the nearest native choice to 120; 107.41 is seven frames. The stored frame count, not the rounded display, determines exact tempo. Native Pattern, Song, preview and Export share the same grid.

Existing projects keep their previous BPM. Convert explicitly via F2 Song, Shift+Enter, Project BPM; choose the tempo and confirm, then save. Cancel leaves the project unchanged. Intentional offsets, speed multipliers, Fragment durations and modulations remain independent and may still need video-frame quantization. Synth, Player and Fragment Original BPM are unchanged.

### New C64 project (TEST32.66)

In F1 Pattern or F2 Song (VST3 and portable Player), press **Ctrl+Alt+Shift+I** for Save / Don't save / Cancel. Save reuses the named C64 project, or asks for a filename when unnamed. Don't save discards the current C64 project; Cancel or Escape leaves it untouched. Cancelling or failing Save prevents the restart. After Save or Don't save, configure Single/Dual SID, PAL/NTSC, chip models, Title, Author, Released, and native frame BPM. Old Patterns, Songs and SID Fragments do not carry into the new project. Portable recovery no longer restores the abandoned C64 workspace; named project files remain on disk.

### C64 Tracker — TEST32.67: F1 SID Table, F2 Pattern, F3 Song

Fixed grid gives F2 a common, deterministic time grid across lanes. SID Table speed changes the Table duration, not the F2 cell duration. Empty cells leave the Table running; a new trigger replaces it on the same voice. Space plays the Table in F1 or current Pattern in F2. F3 opens the Song order: `0x4, 1, 0x2` plays Pattern 0 four times, Pattern 1 once and Pattern 0 twice. Loop position is 1-based (0 means no loop). Tab navigates fields and Apply, Apply and play song, Cancel. F2 Shift+Enter exports the Song as SID/PRG and offers Pattern timing. Fixed grid is the default, also for older projects without a timing flag; Legacy timing is an explicit comparison option. Continuous modulation state across sections remains under development.

### C64 Tracker — TEST32.68: Pattern/Song transport
Alt+P in F1 or F2 toggles Pattern Mode and Song Mode. Pattern Mode is the
default: Space plays the SID Table (F1) or current Pattern (F2). In Song Mode
Space plays the F3 arrangement, Ctrl+Space pauses/resumes and transport
commands target the Song. Cell navigation does not seek the Song; an edit
may stop it. F3 Apply and play song selects Song Mode. In F3 enter e.g.
`0x2, 1x3, 0`: Pattern 0 twice, Pattern 1 three times, Pattern 0 once.
Loop position is 1-based; 0 ends playback after the last Pattern.
F2 fixed grid no longer exposes the old global Song End/Off/Repeat cells.
Delete on Transpose restores the Table's original pitch; Speed is per voice.
Pattern and repeat boundaries retain the clock and running voices.

### C64 Tracker — TEST32.70: unified editor

F1 is SID Table, F2 Pattern, F3 Song. Enter edits a value, Alt+Enter opens
the F1/F2 parameter picker, Ctrl+Enter opens the Table/Pattern number.
Inside the picker, Enter inserts and returns; Ctrl+Enter or Ctrl+Shift+Enter
inserts and stays. Alt+Left/Right changes the value increment (1, 5, 10,
15, 20), Alt+Up/Down changes the value. Ctrl+Left/Right reorders F1/F2
parameters. Horizontal navigation speaks only parameter and value.

F3 is a fixed-column grid. L edits Length (1–100); Ctrl+Up/Down switches
between Length and steps. Each row has Pattern (0–99), Repeat (1–256),
Transpose (semitones), Speed (0.25x upwards, at least one frame per step),
Loop Target (-1 = Off, or any previous/current row), Loop Count (1 = one
visit, 2 = two total visits, 0 = Infinite), Song End (0 = Off, 1 = On).
Repeat is processed first, Song End overrides looping. Ctrl+Enter opens
the selected Pattern in F2. Space plays the entire Song from F3;
Alt+P toggles Pattern/Song Mode in the editors. Shift+Enter exports SID/PRG.
Opening an associated SID from Windows Explorer uses a fresh playlist if
the current playlist is not empty and starts playback. Existing playlists
are preserved.

## Commodore 64 Tracker — TEST32.72

F1 SID Table; F2 Pattern; F3 Song. Ctrl+Alt+Enter on an F1 step enters Frame Editor. Up/Down selects frame, Left/Right parameter; Alt+Enter opens the picker; Enter inserts/edits. Ctrl+Shift+Enter inserts and keeps the picker open. Alt+Up/Down adjusts value, Alt+Left/Right increment, Ctrl+Left/Right reorders. Ctrl+C/X/V copies/cuts/pastes a frame, Delete removes a parameter, Ctrl+Z/Ctrl+Shift+Z undo/redo. Space auditions/stops the step; Escape returns. Curve before a Pitch, Pulse Width or Cutoff value interpolates towards a later target in the same step. TEST controls the actual SID bit, not an instant noise seed reset. First version supports monophonic Table rows.

Ctrl+Alt+Shift+Up/Down moves between adjacent available native BPMs (stops playback). Ctrl+Alt+Shift+P opens Project Properties to edit title, author, released, clock, SID model(s) and BPM without resetting the composition. Chip count is locked after creation. Save As changes the filename. See TEST32.72 release notes for details and limitations.

### TEST32.73 — Frame audition and Song position
In the F1 Frame Editor (Ctrl+Alt+Enter), Up/Down auditions the selected
hardware video frame, Space auditions the full isolated Table step.
In F3, Up/Down positions the Song transport at the chosen order row,
Space starts/stops at its anchor, Ctrl+Space pauses/resumes.
Ctrl+Alt+Left/Right seeks by seconds, Ctrl+Alt+Space rewinds.
Host-only C64 and full reSIDfp checkpoints make previously indexed
locations faster to seek; the first seek to an unindexed area may
take longer. Checkpoints are not exported with the SID/PRG.

### TEST32.74 — Global Engine Speed

In F3, Ctrl+Up opens the Length header; Right selects Engine Speed. Enter to type 1, 2, 3 or 4, or Alt+Up/Down to change it. Ctrl+Down returns to the Song row. The same setting appears in New Project and Project Properties (Ctrl+Alt+Shift+P).

At unchanged BPM, 2x/3x/4x double/triple/quadruple the editable ticks in F1 (Ctrl+Alt+Enter). Local Table, Pattern and Song Speed remain independent musical speed controls. Engine Speed is shared by the entire project including SID/PRG export (CIA Timer A at 2–4x). Extra tick updates can require more RAM and CPU. At 1x the VBI driver remains unchanged. Entering F1/F2 selects Pattern Mode; entering F3 selects Song Mode. Alt+P still toggles manually. F1 and F2 retain independent cursor positions.

### TEST32.75 — Fast export with native modulation

There are no new shortcuts or parameters. Export SID or PRG with Fast
as before, from either VST3 or the portable player. For larger single-SID
multispeed projects the compiler compares the existing representations
against a new independent-stream backend with exact triangular PWM,
packed filter phases and native 6510 packets. The new representation
wins only after ordered MOS6510 verification, at least 10% RAM savings,
at most 24% nominal tick peak and 12% mean. The report announces
"native modulation and independent streams" if selected. Otherwise the
previous backend is retained. Engine Speed, BPM, F1/F2/F3 and saved
project semantics do not change.

### TEST32.76 — project modes and menus (supersedes TEST32.74 Engine Speed editing)

New C64 Project: Game - Raster (fixed 1x) or Music - CIA (1x, 2x, 3x, 4x). Choose before composing; Engine Speed in F3 is read-only. Music PRG blanks the screen; PSID does not touch VIC-II. BPM remains unchanged. Fast compares exact operator representations and keeps the verified best candidate.

Player and Tracker: Alt+Shift+F opens File, Alt+Shift+M opens all menu headings unless custom bindings occupy them. Labels show the current shortcuts; Tracker workspace controls remain. Player Tab moves between list and open grid. Ctrl+Tab and Ctrl+Shift+Tab wrap and announce number/name. Ctrl+Alt+L locks/unlocks; Ctrl+Alt+S saves Multi Playlist, Ctrl+Alt+Shift+S saves as a new set. Explorer SID is the single cumulative temporary list, remembered between sessions until closed. Portable Project > MIDI note input selects a device or Off. In F1 MIDI Note On enters notes; Step Recording advances normally. No MIDI input to the audio player or F2/F3.
