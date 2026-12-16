# Biscot1 Synth and Player 0.99.10 TEST32.48.1

- Restore all extended mixed Noise waveform choices in the software Synth Patterns (Alt+T), SID Player and SID Fragments, including individual waveform replacements, host parameter bounds, and discrete automation. Preserve all IDs, existing waveform gains and original SID playback.
- Native Commodore 64 Tracker (Alt+Q) alone retains the restricted waveform catalog: the eight original choices plus Off, with no software waveform gains. No changes to the native compiler, transport, timing or audio DSP.
- Previously clamped saved values cannot be automatically recovered from an already overwritten preset/playlist.
- All 102 Python CI checks passed (101 unchanged, one updated to verify shared choice labels and rerun); C++ waveform replacement, gain, fragment automation and tracker cell presentation tests passed. Windows build and NVDA still require testing.
