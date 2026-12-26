# Biscot1 Synth / SID Player — standing maintainer instructions

The owner wants Biscot1 to remain contemporary as a SID playback instrument, not frozen at historical PSID/RSID v4. Whenever undertaking SID compatibility work, check the current upstream format specification and recent real-world files before changing code. The goal is faithful execution of the composition with a choice of historical or contemporary synthesis, not forced sonic identity.

Read [Docs/SID_FORMAT_ROADMAP.md](Docs/SID_FORMAT_ROADMAP.md) before touching the parser, chip capacity, C64 snapshots, transport, mixer, automation, import or export. Preserve the fast reusable checkpoint architecture and backward compatibility of stored parameter IDs. Do not silently drop unsupported chips or interpret v5 bytes using v4 semantics. Do not advertise complete v5 support until actually verified. Keep the VST3 and portable player in sync; preserve keyboard-only NVDA workflow, read-only locks, playlist data and existing exports. Changes to live synth polyphony, hardware interfaces, tracker or OPL are separate tasks unless explicitly requested. Test both 1–3 chip legacy tunes and modern configurations, with real fixtures when available. Run native and Windows CI tests and document what was actually tested.

Keep Alt+H as the single dynamic chip selector for player and SID fragments; never allocate individual shortcuts for each chip. Preserve author v5 stereo layouts by default and the independent Compare override. The engine and layout mapper now support up to 15 chips, including legacy WebSID 0x004E. Preserve the existing 310 parameter identifiers and appended banks. Verify timing, memory and CPU with real multi-SID music before further optimizations; preserve reusable per-chip snapshots and the seven shared output buses. Do not equate 45 SID oscillators with live synth MIDI polyphony. OPL, other DAC/file formats, and live synth expansion are separate future tasks.

TEST31.73 audible digital stepping reuses the exact silent jump code while retaining cycle-ordered DAC/sample phase sums. The stereo filter fast path requires identical inputs AND histories and maintains both histories. Keep the cycle-by-cycle reference and bit-exact regression test; do not exchange clock accuracy for performance. Benchmark the same 10/15-chip fixtures before considering multiple audio workers. Mixer calibration is a separate task.

TEST31.76 supersedes TEST31.74's conservative mixer law. Match upstream libsidplayfp SimpleMixer Q16 gain coefficients (floor(65536/sqrt(N))/65536), legacy 1–3 chip stereo matrix and independent author-side counts for explicit v5 and WebSID positions. Preserve single-SID gain, fixed author-based gain under Compare edits, and the same matrix on native/trace buses, sends and taps. An empty author side stays silent in Original, but uses unity for a custom pan to that side. Retain centered chip internal stereo and fold side-positioned pairs as before. No dynamic normalization, added limiter or final integer clipping in the floating-point mix. Do not equate reference coefficients with absolute waveform identity or guaranteed peak safety. Document changes against upstream simpleMixer.h/.cpp.

TEST31.75: shared rounded default 6581 VCR table and snake factor, original formula for all non-default ranges. Skip remaining filter clocks only if the first clock leaves both complete integrator states and feedback voltages identical, with unchanged input and coefficients. Preserve exact state, phase and audio; never use an amplitude threshold or approximate convergence. Keep SidResidFastPathTest and real-tune benchmarks.

TEST31.78 live Dual SID: preserve legacy Single SID routing and host IDs. Append-only Dual controls 3000–3007 and SID 2 bank 4000+legacy ID. F1–F12 factory synth sections, Alt+H chip selection, dual-only SID speech. Both channels default 1, chip pan -100/+100, post-mix stereo field translation, two output pairs only. Chord 6 alternates chip and operator using SID 1 channel; honor independent operator levels or Op1 Master. Digi/Fragments shared on SID 1; tracker stays legacy single SID. Do not mix the live Dual routing with native SID playback or tracker compilation.

TEST31.78.1: live Dual Chord and Chord 6 default to Op1 Master independently for each chip, using appended host IDs 3008/3009 after the complete TEST31.78 parameter bank. Preserve legacy Single SID s230 default and stored Op2/3 parameters. Independent mode remains available per chip. Chord 6 uses legacy Chord normalization per chip; MIDI Channels 1–3 in Single retains original normalization. Do not write operator levels on MIDI mode transitions.

TEST31.78.3: fresh synth editor uses groups[0].front() rather than any hardcoded parameter ID; remembered locations remain authoritative. Dual MIDI Mode is shared by both chips (s3004); s3005 is retained as a legacy host parameter but no longer controls routing. Physical channels remain separate in Unison/Chord. SID 2 has independent deterministic random seeds from prepare and Full Reset; legacy SID 1 seeds and Single SID DSP remain unchanged. Preserve per-chip Op1 Master and stored operator values.

TEST31.78.4: SID Pan controls use a shared dedicated integer step selector (1/2/5/10/20), not the legacy integer-value fixed increment. Chord 6 uses centered chip-wide post-mix pans, without writing the stored values; hide those two controls only in Chord 6. Preserve individual operator pan, modulation, alternate allocation, normalization, Separate SID Outputs and Single SID behavior.

TEST31.78.5: supersede hidden Chord 6 pans with a separate visible, editable bank (append-only host IDs 3010/3011, default 0). UI and DSP select the same IDs via dualPanParameter; Unison/Chord retain 3006/3007 and previous positions. No host parameter writes on mode switches. Include exact development build ID in About for binary verification.

TEST31.79: playlist close Escape is handled directly at the modal and child controls; scoped Windows physical key fallback only while focused/topmost. Preserve Cancel result 0. Memoize reSID equilibrium only after exact equality of both integrator states and feedback voltages, with same normalized input, count, resonance, cutoff/model/curve; invalidate on reset/restore/changes, and disable for non-default 6581 range. Native SID float frames are the actual audio; retain the libsidplayfp short buffer contract but do not calculate unused PCM16. Matrix reuse is limited to a render call. Never call player.mix() with the native builder. Benchmark with all chips using reSIDfp, compare all 26 float outputs and retain cycle-by-cycle reference. No audible approximations or live synth MIDI/parameter changes.

TEST31.80: supersede TEST31.79 player CPU experiments by restoring TEST31.78.5 native rendering and reSID solver; retain modal Escape. Live synth only: cache pitch, portamento, gain and Biscot filter coefficients by exact input bits; share stereo filter only with identical input and complete state, copy history and split on any divergence. Keep Single Chord Op1 Master factory default (s230), preserve explicitly saved Independent presets. No tracker or player audio approximation.

TEST31.81: phase 1 live synth parameter access. Select generic/Single/Dual once per rendered sample; tracker override precedence and Song processing retain generic reads. Direct readers accept only synth catalog IDs, not Digi local or fragment IDs. Dual retains substituted MIDI mode and zero legacy routing IDs with independent chip parameter pointers. Resolve Op1 Master once per live sample. No block-rate parameter cache or DSP equation changes; preserve historical DSP fingerprint guards and run SidLiveParamAccessTest. Windows VST3 CPU must be measured in the host.
TEST31.82: phase 2 live synth only. Specialized 1x path only when all effective Ring/Sync flags are false; preserve phase and both noise histories, TEST and waveform table arithmetic. Retain the adaptive reference loop and generic tracker path. Keep SidLiveOscillator1xTest bit-exact comparisons including transitions back to 1x; no host CPU claims before Windows testing.
TEST31.83: phase 3 live Main-only routing. Preserve the sample-rate routing snapshot, all route-change resets, original float summation order and independent output amplifier histories. The render return flag means auxiliary scratch is not output; skip auxiliary stores and peak scan only on that path. Dual internal routes are forced Main but final chip pans and Separate SID Outputs remain unchanged. Preserve tracker generic, legacy stems, Digi and Fragments. Keep bit-exact SynthOutputRoutingTest and historical DSP guards.
TEST31.84: phase 4 exact static tuning reuse: memoize Hz and phase increment together by effective pitch/sample rate. Live 1x combined Pulse only: per-operator cache of DC correction and RMS gain keyed by waveform, model and clamped pulse width; preserve the aperture integral, adaptive reference and generic tracker arithmetic. Keep SidLiveStaticTest and all previous regression tests. No CPU improvement claims until measured in REAPER.

TEST31.85: phase 5 live-only envelope stage-specific reads and exact Attack/Decay coefficient reuse. Preserve generic tracker and sampler ticks; AHDSR Trigger reads Release once on transition from Sustain, Hold duration remains live, no envelope update at block rate. Exact LFO phase-increment and smoothing memo keys include effective inputs and sample rate. Retain all LFO states, wave arithmetic, Lace ordering and idle clock behavior. Keep SidLiveEnvelopeLfoTest and historical DSP fingerprint checks. No full-plugin bit-perfect or host CPU claim before Windows testing.

TEST31.86: phase 6 exact Biscot filter dependency caches. Preserve sample-rate cutoff/resonance automation, original TPT division, saturation, native Euler substeps and Newton prewarp. Share only pure coefficients per live chip, not divergent channel states; generic tracker retains separate per-channel caches. Keep SidLiveFilterOptimizationTest and previous DSP parity checks. Do not modify native player or reSIDfp. Actual Windows host CPU remains unverified.

TEST31.87: phase 7 conservative live Dual architecture. Share only immutable prepared waveform tables per host pair; preserve independent states and existing two-engine ownership. Prepare table bank in prepareToPlay/prepareSynthEngine, not in audio callbacks. SID 2 is private synth-only and may dispatch directly to Dual renderOne; retain SID 1 generic fallback and thread-local MIDI context. Pan coefficients are block-rate as before; preserve float summation, Digi/Fragments, separate outputs and idle transitions. Keep SidLiveDualOptimizationTest and historical fingerprint guards. No full processor bit-perfect or host CPU claim without Windows testing.

TEST31.88: Main-only exclusive routing bypasses the seven-bus mixer; native frames carry an exact routing tag so six known-zero auxiliary pairs can skip matrix summing, while delay and FX taps remain in the queue. Multi-trace rendering skips unrequested pairs, retaining both sides when needed for stereo panning. Preserve the live MIDI synth from TEST31.87; no changes to keyboard bindings or saved formats.

TEST31.89: Per-chip and per-voice exact-key caches reuse pitch ratios, noise ratios and filter I/O gain conversions. Unchanged voice ratios no longer recalculate digital frequency. All routing, register writes, seek restores and slice control application remain active. Preserve the live MIDI synth from TEST31.87; no changes to keyboard bindings or saved formats.

TEST31.90: native/trace register oscillator phase 3. Cache audio phase increments by exact scaled frequency and playback rate; invalidate on reset/prepare. Compute waveform inputs only where consumed; use existing exact table-only and combined Pulse correction path when Ring/Sync are inactive, with independent per-voice caches. Original CPU-visible oscillator readback and all digital clock/noise/envelope stepping unchanged. Retain the reference and SidPlayerOscillatorTest. Live MIDI DSP and tracker remain unchanged.

TEST31.91: Skip unused Hard Sync edge calculations for short non-sync intervals. Jump integral sample phases directly between frame boundaries when exact; preserve the original order of nonzero DAC additions and use the original loop for fractional phases. No digital clock is skipped. Synth and tracker unchanged.

TEST31.92: Use shared pure Biscot filter coefficient caches with independent stereo integrator histories. For reSIDfp, the player alone may remember a proved stationary state while the quantized input, cutoff, model, engine, resonance and routing are unchanged. Keep fractional filter clocks and all snapshot fields; invalidate stationary proofs on reset and restore. The live synth retains its existing DSP path. Local parity: 240,000 direct reSIDfp channel cases and 72,908 full player frames.

TEST31.93: phase 6 conservative trace reuse. Preserve native continuous C64 execution; never automatically substitute register-only playback for arbitrary PSID/RSID. Existing RAM slice bank additionally keys full-source SHA-256 and effective tempo and is consulted by the seek worker on a preview miss; retain its existing bounds. Trace render uses a per-call next event deadline and requested output list, with unchanged clock partition, write order, snapshots, pending frames and recorder semantics. Keep SidPlayerTraceCacheTest reference and native trace/multi-Digi/extended multi-SID regressions. Live synth and tracker DSP unchanged. Windows and host CPU unverified.

TEST31.94: idle-only work reduction and coherent host position snapshot per callback. Preserve MIDI offsets, pending previews, epoch resets, free LFO phase, Song transport ownership and always-online SID FX. Do not equate static guards with full Windows host validation. Tracker Dual SID and SID export are separate subsequent tasks.

TEST31.99: HVSC/FFmpeg progress remains modal through successful install or cancellation cleanup. Keep Open HVSC absent during installation; use real percentage or extracted-entry count. Never add download cues to SID source or offline exports; reuse immutable Biscot Pulse tables. Prepare detached bulk import rows off the native chooser callback and publish only on the message thread. Preserve copied source files, subsong ordering, locks, manual durations and existing Windows chooser. Verify Ctrl+A with the actual reported folder before claiming the crash is resolved.

TEST32.00: ordinary bulk appends refresh only the appended range; retain full migration on explicit refresh or HVSC version changes. Reuse embedded lengths from the detached worker; no repeated file reads for missing HVSC entries in newly imported rows. Preserve locked filter defaults and exact playlist history normalization; use sparse property comparisons and pause periodic portable snapshots while import preparation is in progress. Do not claim Windows crash or performance resolution without host reproduction.

TEST32.01: portable-only edit-driven workspace history. Observe playlist mutations, coalesce bulk notifications, ignore cursor/selection properties, and checkpoint only pending changes (or explicit Undo/Redo). Rate-limit asynchronous edits rather than snapshotting unchanged workspaces. Flush active mixer/regions at keyboard boundaries, check FX revisions without a lock on clean UI ticks. Keep 24 entries, private session format, host undo and DSP unchanged. Runtime performance must be confirmed on Windows.

TEST32.02: keep explicit juce::StringRef comparisons in PortableWorkspaceObserver to avoid MSVC C2593. Compile and run the real JUCE observer smoke test before the full Windows build. Preserve TEST32.01 history behavior.

TEST32.03: shared exceptional playlist source recovery only for missing/unreadable normal SID files, with exact saved new-format SID MD5 and subsong checks. Preserve independent VST3/portable roots, existing local copies, playlist fields, and the normal readable-source fast path. Use related local names then current HVSC index; do not recursively scan the HVSC corpus or borrow from other installs. Preserve edit-driven Undo, DSP and import behavior. Test real SidTune MD5 and reject invalid index paths. Runtime Windows validation is required.

TEST32.05: extend Filter Input/Output to -36/+36 dB in synth/tracker and all SID player banks, including both cached and reference gain conversions. Preserve IDs, steps and default; host-normalized automation may need review. Alt+L is open/focus grid only; Ctrl+G returns to list and closes grid. Alt+G reports context plus the selected parameter/value for unlocked songs; never opens editing when locked. Locked songs permit existing slice navigation and loop audition but no mutation. Horizontal slice navigation preserves loop state; global exit and whole-song seek leave the loop. Keep both products in sync and preserve portable Undo optimization.

## TEST32.07 Sound Tracker
Keep Pattern and Song editors independent. The live synth MIDI mode plays a whole existing Pattern, not a Song. Preserve old MIDI mode host IDs and normalization; use appended flags 3022/3023. The generic OP lane maps to the selected target, with all oscillators available; only explicit Pattern cells override controls. Do not quantize Extended patterns for a future Native SID compiler. Keep normal render paths and Player independent.

## TEST32.08 Sound Tracker correction
Supersede TEST32.07 OP target remapping: use the exact compiled Pattern synth IDs, as in trackerApplyStep. Current generic OP cells address Op1; do not pretend the current Pattern format contains independent Song lanes. Remove redundant host/UI controls 3015, 3020, 3021, reserve IDs without exposing parameters; use existing SID 1 Op1 Mode Trigger and Sustain Pedal for the phrase transport. Retain the individual DSP controls, Pattern and Song editors, original parameter IDs and normal synth paths. Preserve silent forward Tab from numeric Edit and separate explicit Pattern-name speech.

## TEST32.10 Sound Tracker CPU
The TEST32.09 MIDI-triggered Tracker voice now selects trackerSingle/trackerDual in the existing live DSP template. Preserve exact parameter precedence (internal MIDI mode, forced Main routing on Dual, explicit Pattern value, host value, per-OP pitch shift), independent OP controls, and sample-rate automation. Reuse the already audited 1x oscillator, AHDSR/LFO, filter coefficient and Main routing optimizations; retain adaptive Ring/Sync and old generic Pattern/Song preview. Read tempo/loop at the exact step boundary, leave fractional sample counters unchanged; skip settled pitch glides and exhausted curve segments. No new parameter IDs, editor or player changes. Measure CPU in REAPER and compare audio against TEST32.09 before further optimization.

TEST32.11: three independent SoundTracker lanes per live chip, unchanged editor/Pattern bank, OP-local mapping of generic columns, explicit filter routing, deterministic lowest-OP shared override priority and key-follow. Preserve old Op1 host IDs; append only. Pattern Enable Off plays normal MIDI notes; changes latch at next phrase. Alt+H keeps equivalent parameter. Preserve TEST32.10 exact DSP paths and validate REAPER CPU, playback and accessibility separately.

TEST32.12: replace TEST32.11 lowest-OP priority for filter and LFO generators with the existing trackerSongResolveOwner policy and independently saved preferred owners for each SID. Use existing synth Op1/2/3 To Filter switches instead of adding a second routing mask. Keep Song Editor and Song playback intact, retain OP-local LFO depth mapping and optimized DSP paths, and refresh shared ownership on phrase changes and block-boundary preference changes, not per sample.

TEST32.13: direct Alt+H toggle in live Dual SID only; retain dynamic player/fragment selector. Append 22 per-chip shaping parameters after all existing host parameters. Depths are audio-only around register midpoint; selective wave replacement is simultaneous on original bits (full override wins); protect TEST-held digital pulse. Pan Scale uses raw frequency, logarithmic C4 ±3 octaves, latch on rising gate or follow/hold as selected. Preserve gate/held frequency in native seek and trace snapshots (BST9; read older traces). All defaults neutral, preserve original raw C64 reads, per-song and slice paths. Ring/Sync overrides deferred.

TEST32.14: supersede TEST32.13 component-bit substitution with an exact original-mask lookup (15 nonempty waveforms; zero remains Original/no replacement). Append 495 IDs after all 1355 prior player IDs; keep all old indices and host positions, and add combined controls to each operator grid in SID mask order. No chaining, no implicit single-bit substitution in a mixed waveform, preserve full Waveform priority and TEST-held digital pulse protection. Shared lookup construction for live, offline and loop preparation; retain cached 16-entry mapping and raw C64 reads. No new trace format or synth DSP change. Previous TEST32.13 combined-wave component edits need explicit new selector values.

TEST32.15: expand the existing live Op1/2/3 Wave enums and tracker OP Wave ID 2004 from eight to fifteen choices, append only (0–7 unchanged). Use the existing musical Noise Combine law in both live oscillator paths; explicit mixed-noise choices are not combined a second time by the legacy switch. Use the same tonal base for adaptive Ring/Sync energy compensation. Player waveform numbering and raw SID readback unchanged. APVTS stored raw enum indices preserved; old normalized host Wave automation may require remapping because the range changed. Keep expanded oscillator and tracker regression tests.

TEST32.16: player F6 cutoff offset and cutoff depth use 0.001% steps on all 15 chips, three decimal digits in grid/edit/speech; expanded coarse keyboard steps only for these two parameters. Preserve IDs, ranges, defaults, slice curves and filter algorithms. reSIDfp still rounds the transformed register to 11 bits; Biscot filters accept fractional cutoff.

TEST32.17: append synth IDs 313–318 and their SID 2 copies (4313–4318) after all existing host parameters. Tracker IDs 3020/3021 are in the separate Pattern namespace and map to generic Op1 synth IDs 313/316; expand automation storage and allow only those additional generic IDs, map per lane in Song and Sound Tracker. Fixed noise clock references C4, Chromatic offset zero returns the previous increment exactly. Use the existing two noise clocks on both oscillator paths. Do not share noise controls across Chord operators or modify Noise Character, legacy Noise Combine or player. Keep historic DSP checks via exact reversal of the new clock dispatch, and verify independent tonal phase and fixed clock behavior.

TEST32.18: one shared digital noise synthesis/fusion before the envelope in live and player paths, neutral pure noise identity, legacy Original audition, no extra RNG or clock state. Preserve all prior host positions; append new per-operator IDs after TEST32.17. Legacy Noise Combine IDs retained, hidden from grid, stored On migrated to explicit waveform. Apply player controls in live, offline and loop configuration. Validate Windows products, NVDA, listening and CPU before claiming runtime success.

TEST32.23: Fragment-only AHDSR Original/Multiply/Replace per operator, shared captured-gate filter AHDSR with bipolar depth, Ring/Sync Original/Off/On using separate audio control bits. Preserve raw SID phase/noise, register readback, TEST/THCM held digital output and saved IDs; no host parameter changes. Append fragment-local 17000+ controls and save per chip. Reset added envelopes at trace rewind, do not restart on host block boundaries. Keep plain player and normal synth default paths neutral. Test native register, fragment, single-core reference; Windows/NVDA and CPU remain runtime checks.

TEST32.24: append tonal Key Follow host IDs 346–348 and Dual copies only after all older host controls; default Chromatic retains the exact previous tuning, Fixed uses C4 with pitch controls and modulation, independent chromatic noise clock. Pattern ID 3033 (separate namespace) maps to 346 and OP lane copies, extend automation slots without renumbering. Fragment Cross LFO routes use local 18000+ IDs (three per chip); fragment MIDI-only shared arpeggiator 18200+ uses the existing quantized arp clock, preserves the captured timeline, and does not expose SID Seq or OSC/ENV routes. Preserve old fragment data, mapped Alt+S channel and plain Player. Native tests and Python scripts passed; Windows host and CPU not yet verified.

TEST32.31: preserve legacy Fixed and noise independence; append fragment-local Fixed Note and separate full/subslice loop markers. Trace sustain checkpoint distinct from retrigger checkpoint. Persistent list audition is an editor mode, not a MIDI voice; stop only preview when toggled. No new player parameters or host IDs.

TEST32.32: fragment tempo continuity. Pure BPM edits use timing-only render updates; retain the captured source cursor and DSP state. Preserve active fragment voices during same-rate host preparation during playback. Only infer same-note MIDI chase at a BPM change with discontinuous host position or same-rate reprepare, BPM Sync On, exactly one identical Off/On pair at sample zero; do not suppress panic, pedal, new notes or ordinary note triggers. Retain all TEST32.31 controls and full Windows workflow. Native regression does not reproduce REAPER host callbacks.

TEST32.39: C64 compiled register block reuse (exact ordered writes, no approximate merging), private 16-bit tick observation, conservative CPU budget, C64-only MIDI ownership while editing, existing Pattern and Song audition calls routed to 6510/reSIDfp. No changes to the Synth/Player DSP or export gain. Calibrated monitor gains 4.4073 / 3.6055 for 8580 / 6581. Preserve full workflow and verify Windows/NVDA/MIDI latency.

TEST32.40: supersede TEST32.39 monitor gain reference with Player Original/F9 dry PSID playback, fixed model coefficients 2.57937 (6581), 2.96206 (8580), calibrated on four waveforms/three octaves. Dual monitor uses the existing Player legacy stereo matrix, raw per-chip rendering and exports unchanged. No per-note gain, limiting, new parameter or Player DSP edits. Keep full workflow and test real songs in REAPER.

### TEST32.41
Native C64 Trigger Mode, per-voice hard restart preparation, waveform gate, frame-rate modulation envelopes, native filter routing and LFO cross modulation. Preserve normal SID semantics and exported register values; no Hold or separate sequencer. Global navigation digits except text editing, setup Escape/OK focus, independent temporal preview seek. See RELEASE_NOTES_0.99.10_TEST32.41.md. Preserve full VST3 and portable player build/test workflow.

### TEST32.44 native arrangement
Native F2 Song End has global Song Repeat (1–256) and Next Song (Off/0–99). Compile reachable Songs to a single PSID subsong; detect cycles and use native descriptor jumps/counters. Ctrl+T uses compiled RAM, not an uncompressed estimate. Preserve silent grid borders, manual transport anchor and Step preview separation. All exposed tracker action bindings belong in Edit Shortcuts. See RELEASE_NOTES_0.99.10_TEST32.44.md for tests and current limitations.

TEST32.45: explicit native Song Filter Owner/Operators override competing Pattern/fragment routing independently per SID; retain standalone Pattern routing. Native HR controls imply Hard Restart only in absence of explicit OP Trigger Mode. Preserve stored values and tied gates. Prepare AD/SR before Gate off; on HR note-on write temporary equal A/D (both musical Attack), Gate, real AD if different, then SR. Preserve ordered register records in compressed 6510 output; no emulator-only reset. Test digital envelope phase sweep and actual 6510/reSIDfp playback; three HR frames recommended for full discharge at PAL/NTSC, timing and hardware verification still necessary.

TEST32.46: Native C64 tracker Release continues modulation after Gate-off and lane end, retaining shared resource ownership when no new claimant exists. Explicit Song Filter Owner/Operators and LFO Owner commands remain authoritative independently of routing and Pattern contents. Generate terminal modulation register writes using the existing frame compiler and nominal hardware Release duration plus margin; static tails need no extra image bytes. For arrangements, append a terminal tail once after the final repeat only, never between linked Songs or in loops. No new parameter IDs; no changes to live Synth/Player DSP, hard-restart sequence or transport. Native poly overlays may retain release only when the physical voice is free; backing/new active voices have priority. Independent section state remains a limitation across Song boundaries; imported fragment traces keep their original handling. Validate Windows/NVDA and physical SID separately.

TEST32.47: Native F2 Song automation uses the same hardware-compatible F1 catalog (synth cells plus Curve, Resolution, Ratio, Previous value), separate sparse Song IDs and BTS3 bank serialization; continue reading BTS1/BTS2. Continuous Transpose is additive and opts in via a standalone Transpose or a Curve/Previous marker with Transpose; preserve old clip-only behavior otherwise. Song automation uses the row grid during long Patterns, keeps existing clip timing, overrides only explicitly inserted parameters, and resets at lane-repeat boundaries. Explicit filter/LFO owners and independent routing remain authoritative. No new transport bindings or live/Player DSP changes. Preserve native compiler and monitor parity and legacy Extended Song package. Isolated row preview and raw imported fragment overrides remain limited; do not claim physical SID or NVDA validation without testing.

## TEST32.48 preservation rules
- Keep native C64 Alt+Q projects separate from chromatic synth Patterns Alt+T and their focus/cursor state.
- Native C64 export must not include software waveform gain parameters. Preserve original SID register playback; waveform override choices must not change imported SID data.
- Native repeat and next-Song boundaries must not insert extra musical frames for hard restart. Legato must preserve the ongoing envelope; hard restart is an explicit distinct trigger behavior.
- Open SID/Folder inserts immediately after current row, plays first newly imported item, and uses independent dialog path memory. Tracker Open SID uses a fresh playlist without deleting prior tabs.

TEST32.48.1: supersede TEST32.48 mixed Noise restriction in software contexts. Restore 0..14 Synth Pattern waveform and -1..15 Player/Fragment choices, all source-mask replacements and stable IDs. Only native Alt+Q C64 Pattern/Song catalogs exclude Noise mixtures and software waveform gains. Preserve original SID playback and all existing gain controls.

TEST32.49: native finite PSID exports include a private checked duration in 20 bytes of loaded data (counted by RAM monitor); standard PSID header and musical register stream unchanged. Loop exports have no finite duration. Player Database mode uses the embedded length, Infinite mode remains intentional. Add Tracker after HVSC in plugin and portable; preserve Player Alt+Q as Slice Start. Portable exposes native F1/F2 only, with separate C64 project XML persistence and SID/PRG export; no synth or fragment pages. Windows/NVDA runtime still needs validation.

TEST32.50: native Fragment Song cells 20000 onward, sparse BTS3 storage. Preserve old IDs; only explicit per-row overrides modify the imported voice. BPM sync/tempo affect source-frame scheduling without pitch changes; varispeed also scales frequency. Fragment Beats overrides BPM-derived duration. No software waveform volume or artificial mixed noise controls in native C64 catalog. See release notes for unsupported software-only controls and video-frame quantization.

## TEST32.51
Tracker F1/F2 own configurable Ctrl+Z/Ctrl+Shift+Z; do not forward these to REAPER while the tracker is active. Preserve per-slot history on normal reopen; clear it on preset/project replacement. Native Dual SID Song history records both banks. Alt+S opens the existing Fragment editor in the plugin and a reduced control dialog in the portable. Portable C64 project storage includes SIDFragments. Native import shares source-time region automation with the MIDI Fragment renderer and compiles compatible LFO and filter-envelope changes into register writes. Preserve the hardware/soft-DSP boundary and do not claim exact native reproduction of software-only effects or playback orders.

TEST32.52: native C64 optimizer stage one. Preserve the legacy candidate and compare complete image sizes including workspace and CPU estimates. Shared ordered register templates may stage pairs to preserve nominal intra-frame spacing for ADSR/control; do not claim identical cycle timings or audio. Native affine blocks require exact ordered byte sequences and safe distinct registers, reset at each entry. Extend contiguous image to $CFFF with a banked play wrapper only when crossing $A000; restore $01 and flags, keep I/O/KERNAL visible. Host writesAt() is the format-independent diagnostic, not direct raw record indexing. Keep dedicated actual 6510 register-readback tests and conservative CPU bounds. No UI/transport changes. Physical hardware and Windows build unverified.

TEST32.53: second native optimizer stage, independent per-register occurrence programs and ordered shape stream. Preserve ordered repeated register writes, exact modulo-256 affine and predictive values, 16-bit affine/cyclic occurrence counts and 16-bit block duration. Independent stream state resets on block entry/repeat/jump. Stage pairs before SID writes; do not claim cycle-exact audio. Compare complete image including RAM workspace and conservative per-command cycle estimates, keep earlier variants when new RAM savings are small or estimated peak exceeds 80%. Bound new optimizer search; do not reject larger/irregular songs solely because the new representation is ineligible. Keep real 6510 readback tests including >255 counts and section loops in PAL/NTSC and Single/Dual SID. No UI/transport changes. Full source-level instrument/note compiler, physical hardware/raster validation and game memory relocation remain separate work.

TEST32.54: cycle-aware ordered FIFO for every native register decoder. Init prefetches the first tick (no musical writes); Play emits the prepared ordered pairs before decoding the next tick. Preserve repeated register writes, empty ticks, finite end and section repeats/jumps without an added frame. Page-safe queue and fixed nominal 28-cycle pair interval; never claim identical timing to the original imported fragment or uninterrupted real hardware timing (VIC-II/IRQ may stall the CPU). Config::bufferedWrites=false is the old direct/staged decoder reference, not a user-facing option. Independent stream blocks only reset active streams. Prefer CPU headroom (25% estimated peak target) before further RAM savings, keep the 80% independent-stream ceiling. Ctrl+T on-demand measurement executes actual emitted instructions on bundled MOS6510 with a bounded flat bus; nominal peak/mean are not real raster costs, partial results must never be shown as complete. Keep estimates for admission and fallback, and no diagnostic execution on the audio thread. Preserve native project format, shortcuts, Synth/Player DSP and transport. No note/instrument compiler, arbitrary original fragment sub-frame timing or game relocation yet. See TEST32.54 release notes and actual bus-cycle regression.

TEST32.54 Windows build correction: MSVC C1060 in SidTraceScrubCache.h was reported from four concurrent translation units in TEST32.53. Use a vector initialized to capacity 512 once at construction instead of a giant nested aggregate. Never resize or allocate checkpoint storage from the audio thread; keep 50 ms bucket, invalidation and exact restore semantics. CI uses x64-host MSVC, at most two concurrent projects and serial CL compilation for full and portable builds. Keep release optimization, native compiler and DSP unchanged. SidTraceTest passed locally; confirm MSVC on Windows before claiming the build fixed.

TEST32.54 BuildFix2: the next Windows CI stopped before compilation in verify_hvsc_integration.py because the assertion searched for the old literal --parallel 4. Match the full build step independently of its job count, keep the HVSC link smoke build and executable before it, and guard x64-host and bounded project/CL concurrency in verify_build_configuration.py. All 102 workflow Python invocations passed locally after this correction. No source/DSP or production build command changes; MSVC execution still needs CI validation.

TEST32.54 BuildFix3: the subsequent Windows log confirmed the full VST3 build and native 6510/reSIDfp and bus-cycle tests passed, then failed TrackerSongBankTest. The unchanged TEST32.53/54 Song bank capped sparse steps at 128 while the native automation catalogue now contains 131 cells. Raise the shared insertion and BTS3 binary-load ceiling to 256, retaining sparse storage and all IDs. Keep the exhaustive catalogue insertion test, legacy group coexistence, duplicate rejection and Pattern/Fragment exclusivity; print the failed expression and line in Release builds. All 102 Python CI invocations and 51 local GCC Release C++ test executions passed, including every executable from the failed Song bank test to the end of the CI test sequence and seven additional regressions. Windows-only paths, final packaging and portable build still require CI. No native compiler or DSP changes.

## TEST32.55 C64 project interchange and shared modulation
Keep the common processor-level C64Tracker XML codec for portable and VST3, preserving existing `.biscot-c64project` compatibility, two native banks and embedded SIDFragments. Reject invalid banks before replacing the native project. Do not copy the extended Synth Song bank. Ctrl+O in native Pattern/Song uses the project loader; VST3 Ctrl+S remains full preset save, F2 Shift+Enter adds native Load/Save alongside SID/PRG export. Preserve host state, keyboard focus, shortcut IDs and portable workflow. Native-only ownership: routing-only claims are fallback, OP pitch/PWM depths cannot claim LFO generators, cutoff-depth claims are independent of generator ownership, and Song automation overrides Pattern depth. Prefer Filter Owner among competing cutoff depths; trigger LFO from the resolved generator owner. Keep explicit owners/mask independent, separate chips, release modulation and cycle-aware compiler intact. Run the new TrackerC64FilterOwnershipRegression via TrackerC64ProgramTest and preserve all previous CI checks. Windows/NVDA and real project interchange require runtime validation.

### TEST32.56 native occurrence programs
- Keep the TEST32.55 musical trace, including filter ownership, release, gate/ADSR order and repeated register writes, as the exact reference. Native occurrence streams may use modulo-256 first/second differences, exact periodic tails, packed residuals and shared immutable phrases. Never approximate a modulation to save memory.
- Keep the previous exact backends available; compare conservative peak cycles and image size before choosing the new backend. Preserve the buffered writer and the nominal timing regression on the emulated 6510 bus. The native backend is not yet a source-level note/instrument compiler.
- Ctrl+T in the C64 tracker has six fields. The final field reports the exact PSID size (124-byte header plus compiled RAM image) in bytes and 1024-byte KB, and reports when the program cannot be exported. Preserve existing navigation and CPU diagnostics.

### TEST32.57 portable SID Fragment workspace
- Reuse the VST3 BiscotEditor Fragment list/grid and its subslice/preview handlers in the portable as a child Component; do not instantiate the Synth, Digi Tune or a second SID Player/Tracker. Portable list Enter is consumed without MIDI mapping; numeric grid Enter remains unchanged. Hide MIDI Channel, Velocity Sensitivity and MIDI Trigger Mode in the portable, retaining Root Note and all musical controls. Preserve the same embedded Fragment data format and tracker BPM for audition.
- Portable Alt+Shift+Q opens Tracker through the new stable `sidCtlOpenTracker` command (SID Player shortcut group); do not change Alt+Q / Alt+W slice commands or VST3 shortcuts. Preserve prior user assignments when migrating the new default. Alt+S opens the shared Fragment editor, including after successful asynchronous capture and from native tracker Pattern/Song. Escape returns to the previous workspace; retain its SID chip and cursor. Portable playlist saves remain separate from native C64 project saves. Tracker/Fragment Ctrl+S saves the selected native project (chooser if not yet named); Ctrl+Shift+S chooses a new name. Store Fragment editor cursor properties as optional native project metadata, and keep embedded captures even if unused. No note/compiler/decoder changes.
- Windows workflow defaults to shared regression executables plus portable Player only; manual workflow_dispatch `build_vst3: true` additionally builds/packages VST3. Preserve all common Python/C++ checks, x64 compiler host and bounded CL concurrency. New portable shortcut C++ variant and static integration guard must run in CI. Local checks are source guards, not Windows/NVDA runtime verification.

### TEST32.58 verified deep offline export
- Preserve TEST32.57 portable workspace and TEST32.56 fast preview compiler. Deep offline export/monitor size cache must not alter musical trace, native register ownership, hard restart, release or source formats. Discover exact phrase matches across/within sections; use exact or light-tick block boundaries without inserting or deleting musical frames. Compare full image sizes, retain old backend, validate actual emitted 6510 ordered values and nominal first/adjacent write cycles, end/loop, and CPU peak before accepting a new smaller candidate. Flat-bus nominal only, not hardware/VIC timing. Search and verification budgets are bounded; incomplete candidates are not accepted. No source-level note/instrument compiler yet.
- Shared VST3/Player worker owns a frozen copy of native banks and converted fragments. Never access live processor/JUCE state from worker; cancel at progress checkpoints, keep normal playback fast, show accessible stage/attempt percent and existing save chooser only on successful compile. Ctrl+T preliminary estimate is explicitly labeled until a matching export revision has an exact size. Restore both-products CI by default, retain manual Player-only option and all shared tests.

### TEST32.59 native musical export invariants
Keep the fast playback and TEST32.58 offline representations. Native musical operands originate in resolved Pattern/Song state; phase prediction uses source LFO clocks and exact exceptions/residuals. Never accept a newly generated backend on size alone: verify actual 6510 ordered values and nominal timing, and retain the established CPU/size fallback. No new approximation of modulation, no collapsed duplicate Gate/Test writes, no interface or file-format changes. Keep both Windows products in default CI. The current backend is hybrid and still uses the rendered timeline as timing/reference, not a fully source-level sequencer. See TEST32.59 release notes and TrackerC64CycleTest.

### TEST32.59 BuildFix portable host automation boundary
Windows CI built and uploaded VST3 and passed the native 6510/reSIDfp and cycle tests, then failed compiling the portable PluginEditor.cpp with MSVC C3861 at the two getHostContext() calls. The portable shared Fragment editor inherits juce::Component, not juce::AudioProcessorEditor. Compile the host menu classifier, host envelope queries/toggle and DAW automation gestures only in the hosted editor; portable queries return unavailable, and toggles/shortcut handling return false. Preserve the native Fragment automation/curves and the VST3 host branch unchanged. Extend the existing portable source guard. Both product targets and all CI tests remain enabled. This correction was checked locally using the 103 Python CI invocations and a minimal C++ compile/run of the extracted portable methods, not a complete JUCE/MSVC build.

### TEST32.60 ROM phrase backend (experimental)
Preserve TEST32.59 BuildFix, existing fast/deep candidates and CPU gate. Native stream mode 7 uses exact immutable ROM phrases, length plus relative offset; no replay RAM, no approximated glide or dropped writes. Emit the extra decoder only if used; verify ordered bus timing, section repeats and loops before admitting a smaller candidate. The original source project for portamentio was not supplied, so the trace reconstruction is not a source-level portamento compiler. Keep both Windows products and all tests enabled. See TEST32.60 notes for actual test scope and limitations.

### Migrazione C64 fase 1 (preparazione, versione produzione ancora TEST32.60)
Read Docs/C64_MIGRAZIONE_FASE1.md and the preflight log before extending
the new compiler. NativeResolvedInput is the independent source reference;
do not reintroduce a project-specific CSV or probe edit. New offline
source observers use borrowed views, local ticks before HR, and explicit
Song/section provenance. Preserve all duplicate Gate/Test/ADSR writes and
boundary preparation. Never use a candidate's own decoded diagnostics as
the sole verification reference. No new profile is enabled yet. Keep
Legacy explicit and unchanged; do not silently fall back when Compact/Fast
are unsupported. The first native verifier deliberately restricts its
memory contract to ordinary writable RAM below BASIC ROM, with explicit
PSID driver free pages excluding BSS; do not call it a hardware proof.
Do not use the test-only project parser in production or publish private
benchmarks. Do not bump TEST32.61 before a generalized executable backend
and documented tests are ready. Keep both Windows products in sync.

### TEST32.61 generalized native export
Fast and Compact are now explicit offline SID/PRG profiles in the same VST3 and
portable worker; Legacy remains the independent TEST32.60 backend and quick
preview. Never silently fall back to Legacy. Preserve the typed source
resolver, exact ordered SID writes, section repeats/loops and duration, and
validate the actual emitted 6510 instructions against the source before
acceptance, including re-Init, BSS/driver reservation, and Zero Page reads
and writes. Compact additionally preserves nominal buffered cycles; Fast
direct writes may change intra-frame gate/test timing. Ctrl+T reports
profile-specific measured export diagnostics for a matching revision only.
Do not declare the Research 10 size/peak targets reached (see measured
release notes); optimize using source-level mathematical operands next.
No project-format, keyboard-grid, Synth/Player/Digi changes. Always run new
standalone and reSIDfp regression tests for both profiles; keep private
benchmark projects out of release archives. Windows build, NVDA and hardware
validation are still required.

### TEST32.65 native C64 tempo
New C64 projects choose non-editable BPM presets corresponding to integer
PAL/NTSC frames per sixteenth-note row within the established BPM range.
Keep the integer frame count authoritative in native compilation and the
full derived BPM for modulation and compatibility. Legacy projects with no
frame count retain their old BPM until explicitly converted via Project BPM.
Do not globally quantize intentional Pattern speed, offset or Fragment
timing; do not modify Synth/Player tempo controls. Keep the shared
KeyboardAlertWindow selector and regression in both product builds.

### TEST32.67 fixed grid and reusable 6510 phrases
C64 F1 = SID Table, F2 = Pattern, F3 = explicit Song order. All automatic
production loads without a timing flag now use the fixed grid by user
decision. Never reintroduce serial clip-length timing into F2. Empty cells
leave a running Table alone; new triggers replace the same voice.
Keep musical intent and trace verification distinct. Fast phrase kernel
compresses the resolved ordered writes and uses repeat counters, not a fully
generalized source-level modulation interpreter. It must remain zero-page
free and pass actual 6510 trace equivalence. Continue work on preserving
modulation/gate state across F2 boundaries before claiming full fidelity.
Keep private benchmark files and temporary local export helpers out of the
source ZIP. Build and test both VST3 and portable on Windows.

## TEST32.68 checkpoint
Fixed-grid F3 now resolves consecutive finite Pattern occurrences on one
absolute clock; never reset gate, LFO, envelope or Table runtime merely
because an order entry changes. Only explicit musical commands should
interrupt a voice. Keep the legacy resolver separate. Pattern-local
automation can change at its own boundary. Alt+P mode is shared between F1
and F2, defaults to Pattern Mode, and must be announced accessibly. The
phrase kernel now has nine BSS bytes and preserves Zero Page. Run
TrackerC64ContinuousSongTest in addition to the earlier preflight; do not
infer PCM equality or physical PAL raster safety from ordered SID writes.
The user's private recordings/projects and candidate historic binaries
remain outside version control.

## TEST32.69 checkpoint
Fast phrase data compression now supports mixed-value templates, bounded
value clustering, exact variable-size phrase discovery, and immutable byte
record aliasing. Never elide ordered Gate, TEST or ADSR writes. Collision
hashes are not proof of equality: compare the full token sequence.
The packed bytes are immutable, and aliases only share identical data,
never SMC operands or BSS. Preserve the 9-byte RAM/zero-page-free contract.
For tiny packed images avoid page-crossing backward branches whose CPU dummy
read would touch undeclared RAM. Every emitted candidate must pass the
independent ordered MOS6510 verifier, including poisoned re-init.
No changes to musical resolution, tracker transport, Legacy or Compact.
Keep private input projects and exports outside the source archive.

## TEST32.70 checkpoint
F3 is a real order grid, with per-occurrence semitone transpose and global
Pattern speed, repeat, finite/backward/infinite loops and positive Song End.
Keep F2's three-lane deterministic grid and don't clear voices at Pattern
boundaries. Persist F3 order fields independently of the banks.
Fast adaptive WAIT and longer exact phrases must retain the 32.69 candidate
and win on RAM with non-increasing measured peak/mean cycles, and pass the
ordered 6510 verifier. CMP already establishes carry on both WAIT paths
(readBlock preserves it); retain fallback and zero-page-free contract.
F1/F2 Enter edit, Alt+Enter picker, Ctrl+Enter slot; F3 Ctrl+Enter opens F2.
Keep private inputs out of the source archive; test portable/NVDA on Windows.

## TEST32.71 checkpoint
Fast may use shared exact periodic PWM/cutoff value tables with literal
exceptions. The phase advances on all Play calls, including WAIT; it
resets only on the exact stored-section transition/repetition. No SID
write may be dropped, inserted or reordered. Compare independently
executed MOS6510 against the original resolved input (never virtual
registers); keep original TEST32.70 candidates, material RAM savings
and the existing Fast cycle budget. This is not a general source-level
LFO/curve interpreter. The BSS register span can vary; Zero Page remains 0.
F2 Speed/Transpose pairs are per operator/lane repeat, additive and
independent of F3; persist BTS4 and Song package V3 when needed.
Explorer's single dedicated playlist is identified by a session
ValueTree marker, not display name; ordinary saved playlist files do
not export that marker. Queue all incoming files and append at the end;
normal Open retains insertion after selection. Never overwrite saved
playlists automatically. Run TrackerC64ModulationTest plus previous
suites. Private project/SID samples are never part of source releases.
Windows, NVDA and hardware validation remain required.

TEST32.72: preserve TEST32.71 Fast/Legacy exporter paths, frame clock and shared phase compression. A new onset takes precedence over an old release or overlay; explicit legato with a held gate remains a tie. Hard Restart preparation must not erase a preceding onset or explicit hardware-frame command. F1 sparse native frame editing (BTP2 only if needed; BTP1 unchanged otherwise; text V2 only when used) is initially monophonic and operates at PAL/NTSC video-frame resolution. Keep existing row timeline and F2/F3 speed; retain, but do not execute, commands beyond shortened step duration. Use SID register values, genuine TEST bit, no fake noise reseeding. Ctrl+Alt+Enter enters/leaves Frame Editor; Ctrl+Alt+Shift+Up/Down changes adjacent integer-frame BPM, Ctrl+Alt+Shift+P reuses project setup without resetting banks or changing chip count. Both VST3 and portable share the panel and native compiler. Keep TrackerC64FrameEditorTest and real project trace/size/cycle comparisons. Do not claim physical noise identity, hardware testing or Windows/NVDA validation without actually performing them.

## TEST32.73 checkpoint
F1 Frame Editor cursor micro-auditions only its chosen video frame; Space
still auditions the entire isolated Table step. Preserve preceding SID
state and never fake Noise or Gate. F3 vertical row movement sets the
first reachable absolute order occurrence including repetitions, speed,
loops and preparation. An unreachable row must not start another row.
Space starts/stops at the manual anchor; Ctrl+Space resumes actual
position. Reuse the compiled Program and host-only C64SeekState checkpoints
with complete reSIDfp state and pending audio burst; no PCM cache and no
changes to the SID/PRG contents, C64 cycle budget or project format.
Checkpoints are bounded and must remain valid after the scanner dies.
Run TrackerC64TransportTest (exact audio, PAL/NTSC, both models, dual,
loops, order positions and frame preview) plus prior tests. Do not claim
Windows/NVDA or physical C64 tests unless performed.

## TEST32.74 checkpoint
Project-wide Engine Speed is saved as c64TrackerEngineSpeed (default 1),
not multiplied into BPM or local repeat speed. Config::videoFrameRate and
nativeStepFrames define the musical grid; frameRate and cyclesPerFrame
define actual engine ticks. PAL 1x VBI export byte-for-byte unchanged;
higher speeds use CIA1 Timer A in PSID Init after core Init, and CIA
underflow polling in standalone PRG. Native verifier accepts only the
specific timer setup during Init/re-init and retains ordered SID, RAM,
BSS and ZP proof. Reserve 10% of nominal tick plus 128 cycles at >1x.
Do not claim physical hardware validation. F1 sparse frames retain tick
indices; no rescaling of explicit events, 1024 frame bound. Hard Restart
lead preserves video-frame time. F1/F2 cursor positions remain separate
on page switches in fixed C64 grid. F1/F2 enter Pattern Mode, F3 Song
Mode; Alt+P manual mode remains respected. No audio cache or automatic
downgrade of engine speed. TrackerC64MultispeedTest must run in CI along
with earlier native tests and 1x source SID byte regression.

## TEST32.75 checkpoint
Keep the TEST32.74 clock, musical resolver, project format, preview and
Fast/Compact/Legacy representations. The additional Fast backend is
eligible for single SID multispeed, existing RAM >=4096 bytes, 64–50000
stored ticks, and only with independently verified ordered writes,
zero-page-free execution, >=10% RAM saving, <=24% nominal tick peak and
<=12% mean. It emits two chronological streams (voice prefix, filter/tail)
without moving a single write across another; descending/interleaved
writes are kept in the final stream. Full-range dictionary tokens and
native dense packets coexist with exact Q8 triangle and cutoff phase
generators. Preserve literal exceptions and never infer or remove a
Gate/TEST/ADSR write. Reset both stream continuations and generators on
the actual stored section boundary/repetition; advance phase over WAIT.
Do not apply extended tokens to the older phrase emitter. The default
planner must remain byte-identical to TEST32.74. The balanced profile
uses native threshold 14, not the smaller, higher-peak lab variant.
Run TrackerC64LaneCompilerTest including PAL/NTSC, actual CIA playback
and standalone PRG, finite and loop/repetition, poisoned reinit, and
small-program fallback. Reference private 2x project: 11992 SID bytes,
11870 PRG bytes, 50 BSS, 934.754 mean / 2004 peak cycles, 33675 ordered
writes, 5223 calls including terminal verification. No private projects
or experimental exports in the source ZIP. Never equate frame-ordered
trace equivalence with exact within-tick write cycles or physical sound.

## TEST32.76
See Docs/TEST32.76_PASSAGGIO_AGENTE.md. Project Mode and engine multiplier fixed at creation; Game Raster 1x, Music CIA 1–4x with black-screen standalone PRG only. Shared immutable stream orders and exact phase rows, independent mutable playback state. Preserve Gate/TEST order, verified SID writes, zero-page safety, exact musical BPM. New candidate must reduce RAM and pass CPU verification; retain previous backend otherwise. Portable note entry is F1 only; no MIDI playback routing. Menus show current configured shortcuts. Do not claim Windows/NVDA validation without actually running it.

TEST32.76.1: keep SidPlayerPanel onShortcutEdit, onMenuAbout and onShortcutFile
outside BISCOT_PORTABLE_PLAYER. Menu callbacks belong to both products;
onAudioSettings and portable history callbacks remain guarded. Keep the
verify_test32761_menu_callbacks.py regression. No DSP/compiler changes.

TEST32.76.2: preserve strict visible-row counts (44 Synth, 171 Tracker,
163 VST3 Player / 164 Portable Player; eight retired entries excluded).
When adding/removing command IDs, update both real runtime assertions and
run verify_shortcut_catalog_counts.py before full Windows builds. Both actual
JUCE shortcut tests now run before the long build. No DSP/compiler changes.

## 0.99.84 release candidate (from TEST32.76.2)
Preserve the validated native timing, data stream compilers, clock and export
verification. F3 mixer mixes at musical resolve time (same source for preview
and exports); per-operator transpose is static per order entry; signed cutoff
sum and 0..15 master scale may interpolate across order entries and their
repeats, before SID register quantization. Default values are neutral. Keep
TEST32.76.2 project-order parsing compatible; legacy global transpose remains
readable. Explicit frame Gate overrides must not be preempted by preparation
for the next step. A hardware Gate Off releases the envelope, not instant mute.
Ctrl+1/2/3 are regions (F3 1/2 only), Ctrl+Up/Down slot, Ctrl+Alt+Up/Down
nonempty steps. Menu dismissal must restore keyboard and accessibility focus
and announce actual position. Alt+Shift+M is the single default all-menu entry;
Portable MIDI input is selectable and reserved for F1 note entry. Preserve
custom shortcuts. The Portable About dialog is read-only and navigable.
Run ordered-write, multispeed and transport regressions. Real Windows/NVDA
focus and MIDI-device selection are still to be checked after user compilation.
See Docs/BISCOT1_0.99.84_GUIDA_IT.md and GUIDE_EN counterpart.


### 0.99.84 official release — instrument isolation and native filter
- A Table trigger starts independent instrument settings, even after an unfinished ADSR/release. Internal Table steps retain state. Hard Restart preparation respects the exact frame Gate mode/command and timing. Waveform Gate must retain the hardware precharge unless explicitly retriggering.
- Native control IDs 3058/3059 and frame IDs are append-only. Filter Enable Auto/Off/On and Filter Priority 0..15 are per logical instrument; cutoff is signed before modulation/clamp. F2 Filter Operators is permission, not forced routing; Filter Owner breaks priority ties. Active filtered voices take precedence over release-only voices and a still-sounding underlying instrument retains its evolving filter envelope.
- Verify TrackerC64InstrumentIsolationTest (linked to actual 6510 verification) in CI. Do not package private projects or SID captures.
- File actions open/load and save are separate from Export; expose only verified Fast SID and PRG, not Legacy export. Portable Tracker title follows the actual workspace; VST speaks Tracker on entry. Menu cancellation restores and announces the focused control.

### 0.99.86: F3 modular arrangement
- Preserve the fixed shared F2 grid. F3 Pattern range crops the whole pattern; independent operator ranges intersect it without moving other lanes. A zero operator length explicitly silences that lane. No retroactive trigger before Start.
- F3 Alt+Enter offers only actual Table source IDs in the selected Pattern, per SID, plus independent operator ranges and sequential curve groups. Resolve Table replacements simultaneously on a temporary copy; never edit F1/F2. Neutral inserted groups must remain byte-identical.
- F3 Loop Target/Count and Song End define the actual export traversal. For an unreachable selected row compile a temporary audition suffix, remap row offsets, invalidate old seek checkpoints, and leave the real Song/export unmodified. Keep transport anchors and manual Play/Stop semantics.
- S/M are monitor-only; R remains a Repeat alias in F1/F2, never records on F3. Migrate 0.99.85 stored masks to explicit zero-length operator windows (legacy project sound may differ).
- Curves have Shape, Start, End, Length; consecutive ordered segments share the transition toward the next F3 row, and Length 0 terminates. The start of a new extra segment follows the previous end unless explicitly moved. Curve groups affect only subsequent cutoff/master fields. Preserve exact legacy default progress.
- Both VST3 and Portable share the editor and native resolver. No new 6510 routines, host parameter IDs or shortcut IDs. Keep 6510 ordered-write verification and source tests; Windows build/NVDA and real SID listening remain separate validation.

0.99.87: F3 transport uses persistent SongSeekArchive with immutable copied
compile inputs, one cancellable background scan, pinned exact order-row
checkpoints and bounded periodic checkpoints with shared machine pages.
Preserve banks across F1/F2/F3 and Stop; invalidate by canonical project,
fragment revision, sample rate, and legacy start slot. A stopped row move
sets a logical cursor only; urgent Play/scrub waits for the single scanner
or uses its existing checkpoints. Keep separate suffix audition for skipped
rows, no musical changes. Do not write host checkpoints into project/PSID/PRG.
Retain real C64/reSIDfp, pending sample burst, dither and clean monitor state.
See Docs/0.99.87_VALIDATION.md and TrackerC64TransportTest.


### 0.99.88: offline static SID packing
Preserve the complete 0.99.87 compiler as fallback. Only explicit Fast export
for single-SID Music CIA arrangements may try the new bounded overlap packing
and single-play section subdivision. Repeats remain atomic, remap loop
section, retain original host timeline, verify all writes on actual 6510
including init, loops and re-init. Require smaller SID and RAM, no peak
increase, mean no more than old +1 percentage point and absolute budget.
No new decoder, no Zero Page, no source changes to musical resolver, no
preview/transport search or user project format changes. Never bundle private
music fixtures. See TrackerC64PackingTest and Docs/0.99.88_VALIDATION.md.

### 0.99.89: repeat-aware offline SID packing
Use foldRepeatedSectionMotifs for exact multi-section motifs without crossing
loop entry; the existing repeat count is reused. Plan distinct operator lane
section bodies once, then remap orders. Only explicit Fast single-SID Music
CIA export. Verify against original timeline, no Zero Page, preserve host
metadata. Smaller SID and RAM required; CPU may trade up to 24% peak / 12%
mean or previous measured value if higher within the existing absolute
budget. Keep full prior selection as fallback. No musical resolver, CIA,
transport, project format or decoder change. No private project fixtures
in source archive. See TrackerC64PackingTest and Docs/0.99.89_VALIDATION.md.

### 0.99.90: deeper exact native packing
Keep 0.99.89 as full fallback. Single SID Music CIA explicit Fast export
may try compact shared block IDs, short waits, bounded exact token macro
dictionary with repeat counters, relative operator writes and shared/nibble
packet arguments. Only select a smaller file and RAM, verified against the
original timeline on actual 6510 with zero ZP and the previous CPU budget.
Keep all mutable continuation state per lane, reset macro count and wait
at section boundaries; never reorder Gate/TEST or filter writes. No change
to project, preview, CIA, transport or other export modes. See
TrackerC64PackingTest and Docs/0.99.90_VALIDATION.md.

### 0.99.91: FM-YAM Player and parallel YM3812 Synth
Keep the 0.99.90 C64 Tracker and exporter unchanged. The native musical FM
model in BiscotOpl2.h is shared by the FM-YAM player and OplMidiSynth; it is
not a cycle-exact hardware emulator. Preserve existing player and synth IDs;
FM player rows append after the legacy catalog, FM synth host IDs use 60000+.
The VST3 FM engine is default Off and reserves MIDI 7–15 only when On.
F1 Sound Chip, F2 voice cycling Alt+H / Alt+Shift+H, F3 Effects, F4 Master,
F9 global Compare/Original. FM checkpoints must preserve chip state while
retaining the current mix; normal SID checkpoints must not allocate FM state.
Do not silently flatten FM-YAM to SID-only register captures or fragments.
See OplPlayerSynthTest and Docs/0.99.91_VALIDATION.md. Windows compile,
NVDA/navigation, listening and DAW tests are required before tagging.

### 0.99.92: AdLib register streams and automatic playlists
Native AdlibTimeline / AdlibImport decode bounded single-OPL2 streams to managed BOPL; never label them SID. Decoder formats and limitations in current guides. Optional external AdPlug is build-gated, not validated or bundled. No C64 tracker/compiler changes. Both automatic lists have independent stable role flags, append at end, retain state across sessions, strip flags from named copies, and are recreated after explicit closure. Test AdlibTimelineTest and native older SID tests before release.

### 0.99.94: DAW routing and accessible Player transport

Shared host selector s61000, default Synth; append after existing host IDs. Only the chosen environment gets DAW Play/Stop, regardless of UI. Keep local transports when host stopped, old parameter IDs and preset-only loads do not reset target. Native F3 uses existing asynchronous checkpoint/seek worker; never compile on the audio thread or imply sample-accurate/offline DAW sync. In Player, ordinary seek is silent while playing and speaks when paused/stopped. Ctrl+J and Ctrl+0–9 use separate press/release within 550 ms; auto-repeat is excluded. Alt+Shift+E replaces former export default without overwriting conflicting custom keys. Export completion is a two-button modal with explicit list focus return. OPL Archive uses publisher's stable release page, no automatic music fetch. GD3 metadata is retained on import without changing BOPL or gain; do not invent FM tracker identification. See Docs/0.99.94_VALIDATION.md.

### 0.99.94.2: recursive collections and accessible numeric editing
Open Folder scans the local directory tree in a cancellable worker, without
following symbolic links. Group by immediate parent (one tab per folder with
successfully decoded tracks), alphabetize by folder name, keep existing tabs,
park only once, and select the first imported track. Ordinary Open Files still
uses the current playlist, and Explorer/Tracker automatic roles remain separate.
The importCleanHash is a private session baseline over the normalized playlist,
not a new music format. Never infer cleanliness from locked flags alone; genuine
changes survive relocking and an older unsaved playlist without a baseline
retains a save prompt. Strip the baseline from named exports. Player ordinary
alerts use the existing scoped modal Escape fallback, not a global hook; active
worker dialogs retain cancellation semantics. In F1/F2/F3 and Frame Editor,
plain arrows/page/home/end change only the numeric text buffer; Enter commits,
Escape cancels. Respect actual bounds and discrete choices; names and existing
shortcuts remain unchanged. Project setup starts at SID Configuration. DAW
Tracker playback stays on its own BPM. No DSP, C64 compiler, clock or resolver
change. See Docs/0.99.94.2_VALIDATION.md.

### 0.99.95: physical chip mixer and close-all
Player F2 walks physical operators without wrapping across SID boundaries; Ctrl+Alt+H / Ctrl+Alt+Shift+H jump to first operator of the adjacent SID. Keep YM3812's existing voice cycle. F4 chooses a chip and exposes independent SID Chip Volume and (on hybrid files) YM3812 Master Volume. Existing sidMaster ID is Song Volume. Append new per-chip gain parameters after ALL prior host parameters. Apply to SID's render buses including Digi, sends and taps, before adding FM. Unity must be bit-exact and Original bypasses working gains. Captured sessions and offline export use same controls. Do not change Tracker/6510 engine or FM calibration. Ctrl+Shift+F4 checks all tabs against content baseline, creates one Multi Playlist save prompt only when dirty; lock-only changes are ignored, relocked musical edits retained. Preserve disk files. Portable Return captures from the playlist; successful capture opens the new fragment list on the message loop, and refreshes the selected slot. FM-YAM fragments remain prohibited. Validate Windows/NVDA before publishing.


### 0.99.96: Yamaha sends and transient transport
Keep all 0.99.95 host IDs; append 36 FM send parameters at the end. Separate nine stereo YM3812 taps from the unchanged 26-channel physical SID frame. Default FM sends zero to preserve older mixes. F4 is a common master view, not a chip-specific parameter page. Song repeat and playlist repeat are RAM-only by row/tab identity, never tree properties. Millisecond transport zoom 1–30000 ms, independent slice scrub; keep hidden legacy seek IDs. Preserve C64 and MIDI synth.
