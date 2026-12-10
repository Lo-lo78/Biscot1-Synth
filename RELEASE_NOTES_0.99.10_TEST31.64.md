# Biscot1 Synth / Player 0.99.10 TEST31.64

- Global Volume (80 default, 0–100, five-point steps): a final monitoring-only gain with 5 ms smoothing, shared by instances within each process and persisted separately for VST3 and portable. It is not a host parameter or playlist/project property. Portable gain follows the stereo fold-down; VST3 gain follows processing on all output buses and is bypassed during host-declared non-realtime rendering. Internal exports are independent. Unmarked realtime host renders/recordings necessarily receive the live output.
- Ctrl+Up/Down changes Global Volume in the SID list and parameter grid, including locked/Original songs and with no SID loaded; the old factory grid song-navigation assignment is removed. Global Volume follows the SID list in Tab order. The main synth editor also uses Ctrl+Up/Down. Dedicated FX and tracker navigation remain unchanged.
- VST3 Export now uses an accessible in-editor list rather than a separate window; the portable retains the existing modal list. Formats, mode order, folder layout and export engine are unchanged.
- No change to SID emulation, automations, internal levels, effect settings or transport.
