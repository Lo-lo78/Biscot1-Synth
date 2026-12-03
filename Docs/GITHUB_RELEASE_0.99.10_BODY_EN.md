# Biscot1 Synth 0.99.10

Release date: 3 December 2026 · Windows x64 VST3 · AGPL-3.0-or-later

This release consolidates the native SID work validated in TEST31. It adds several related musical environments to the existing accessible SID-inspired synth and Pattern/Song tracker.

## SID Player

- Alt+P opens the native player. Bundled libsidplayfp 2.16.1 runs the C64 program; Biscot1 generates audio. Single-chip support, with limitations for RSID files requiring external ROMs.
- Per-song mix, oscillator and filter controls, tempo, varispeed, BPM sync, silent seeking, subsongs and length databases. Playlist MIDI key ranges trigger songs without transposition.
- Song locks and optional playlist Auto Save; independent named playlists. Host SID transport automation works with the panel closed; Song and SID Play/Pause are mutually exclusive.
- Stereo or six-source multitrack float WAV export, independent of the live mix.

## Digi Tune and SID Fragments

- Alt+D opens Digi Tune: independently extract digital sample bursts from SID files, audition, map key ranges and edit per-sample playback, AHDSR and sustain loops. Extraction is heuristic.
- Alt+S opens SID Fragments: mark multiple slices in the player with Ctrl+Q/Ctrl+W, navigate with Ctrl+Alt+arrows, toggle loops with Ctrl+L and capture new regions with Enter.
- New fragments store initial chip state and cycle-timed register events, including Digi, rather than PCM or the original C64 program. Playback and prepared loops do not re-execute the C64. MIDI mapping, trimming and live sound editing are available. Legacy captures remain readable; recapture for autonomous playback. Fragment playback is monophonic.
- Complete presets include synth, Digi, fragments, mappings and tracker Patterns/Songs, even unmapped assets. Playlists are separate; host projects store both.

## Shared synthesis and routing

- Original reSID combined Pulse waveform tables for 6581/8580 in the shared synth/player DSP, bounded gain and no injected tonal carrier. Noise Combine, extended filter resonance and independent LP/BP/HP levels.
- Seven freely assignable stereo pairs, 1/2 through 13/14. SID delay receives all dry buses; its separate wet return can be routed to any pair. Exclusive routing can leave Main silent. Legacy duplicated synth routing remains available.

## Accessibility

- Separate Digi, Fragments and Player environments with context-aware return, focus memory and MIDI audition. Ctrl+Tab / Ctrl+Shift+Tab navigate only synth pages.
- Ctrl+S saves the complete preset in the synth/sampler context, or playlist in the player. Original tracker save commands retained.
- Edit Shortcuts: 100 configurable commands, grouped into General, Tracker and SID Player. Twelve direct synth page bindings are initially unassigned. Tracker F1/F2 and player F1–F8 are configurable. Ctrl+Alt+K switches Standard/Keyboard theme. NVDA row feedback and REAPER automation shortcuts retained.

## Compatibility and limitations

Back up existing projects and presets. Combined-wave presets may sound different. Earlier normalized output-choice and Digi gain automation may need review. New fragment/library formats are not backward-readable by older plugin versions. Capture is not audio recording or a cycle-perfect hardware emulator. Uncached or interrupted player slices may still require preparation. Dedicated Digi WAV/LSFX library export is not included.

## Documentation

- [English guide](https://github.com/Lo-lo78/Biscot1-Synth/blob/v0.99.10/Docs/BISCOT1_0.99.10_GUIDE_EN.md)
- [Guida italiana](https://github.com/Lo-lo78/Biscot1-Synth/blob/v0.99.10/Docs/BISCOT1_0.99.10_GUIDA_IT.md)
- [Previous release](https://github.com/Lo-lo78/Biscot1-Synth/blob/v0.99.10/RELEASE_NOTES_0.99.9.md)

GitHub tag: `v0.99.10`. Artifact: `Biscot1-0.99.10-Windows-x64.zip`. If needed for the website, use an identical `.vst3.zip` alias.

Website: https://lo-lo78.github.io/
Source: https://github.com/Lo-lo78/Biscot1-Synth
