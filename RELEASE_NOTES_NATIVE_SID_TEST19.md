# Biscot1 Synth 0.99.9 Native SID Player TEST19

## TEST19 — MIDI Digi sampler

The main grid has a Digi section between Op3 and Filter. F5 in the SID Player retains the original DAC controls. Importing SID files starts independent $D418 burst extraction from each default subsong (up to 180 seconds per file). Alt+M in the player scans the current subsong (known duration up to 600 seconds, or 300 seconds if unknown). Existing samples are retained; identical or near-identical bursts are deduplicated. Up to 80 MIDI notes (48–127), each containing up to two seconds of reconstructed 22050 Hz PCM. This is heuristic recovery of volume-register playback, not lossless extraction of sample assets; other Digi techniques may not be separable.

The sampler uses MIDI channel 2 by default (1–16 selectable). With a populated bank, external MIDI on that channel belongs to Digi; tracker-internal notes remain unchanged. Alt+M in the main synth learns the next MIDI note on that channel, or select Digi Sample Note directly. Global Digi MIDI Channel and Digi Master Volume are host parameters. Per-note Volume, Mute, Solo, Pan, Tune, Fine Tune, Output, Start, End, Reverse and One Shot/Gate are local independently saved edits, not shared host-automation proxies. Backspace resets the selected edit. Both Alt+M actions are independently customizable.

Synth Alt+S saves a self-contained .biscot preset including sample PCM and per-note settings, excluding the SID playlist. Loading a synth preset leaves the playlist intact. Player Ctrl+S saves playlist links and player settings, not the sample bank. DAW project state retains both. Finish extraction before saving a preset. Imported samples may be subject to the source recording's rights.
