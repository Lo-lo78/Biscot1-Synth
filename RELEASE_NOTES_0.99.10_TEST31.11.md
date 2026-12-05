# TEST31.11 — Experimental global SID Player FX rack
- Four stereo VST3 effects in series after the player master, not in the live synth, tracker or sampler signal paths.
- Alt+V opens accessible Grid/Value/Edit; F10 installed VST3 modules, Ctrl+Up/Down switches slot, Ctrl+Shift+Up/Down and Ctrl+Page Up/Down reorder, Ctrl+B bypass, Ctrl+Delete remove.
- Global per-user XML persistence of plugin descriptions, order, states and bypass; independent of all playlist files, with no change to explicit-only playlist saving or locked-row protection.
- Sum reported latency for player mode, zero on leaving. Independent export instances, fixed-latency frame crop and zero-input drain; unchanged exported frame count. Stereo export only, separate stems dry. Live multi-output alignment, exact audible scrub and dynamic host PDC still need testing.
- Source-level native player and fragment regressions pass; standalone latency crop tested in 480 configurations and playlist selection test passes. Windows build, NVDA and commercial VST3 runtime not verified here (JUCE dependencies unavailable locally).
