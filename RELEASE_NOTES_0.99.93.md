# Biscot1 Synth / Player 0.99.93

- Shared OPL2 analog-output reference coefficient changes from 0.09 to 0.30 (+10.46 dB). Calibrated against the sustained A4 unfiltered SID triangle and saw at unity mix, using a single full-level FM sine carrier.
- Affects the live MIDI YM3812 synth, native single-YM3812 AdLib files, SID FM-YAM and Original/Compare; master, voice gain, pan, velocity, register levels and envelope behavior remain unchanged.
- No changes to SID DSP, tracker, compiler, playlist or file decoding. No per-track normalization, dynamic gain or extra clipping.
- Existing OPL mixes may need compensation: set YM3812 Master to 30% of its former value for the previous FM amplitude. Internal float peaks may exceed unity, so adjust mix/output gain for headroom.
- Native regression: see Docs/0.99.93_VALIDATION.md. Windows VST3 and portable build and listening still require user validation.
- Ctrl+Alt+K switches keyboard theme; Edit Shortcuts remains available.
