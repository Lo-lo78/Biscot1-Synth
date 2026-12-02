# Native SID Player TEST16

- Based on TEST15; no parameter IDs, transport, UI or routing changes.
- All three tonal combined-Pulse waves use consistent comparator polarity, a smooth tonal floor near the closed edge and bounded duty-dependent AC calibration. A shared table is measured once from Biscot1's mipmapped waveforms, per SID model. No signal-dependent AGC.
- Noise + Pulse retains a noise floor at the extremes; Noise + tonal + Pulse uses the calibrated tonal branch.
- Single waves, MIDI synth waveforms and original OSC3 readback unchanged. This is a deliberate musical calibration, not hardware-exact combined waveform behavior.
- Regression: all tonal combinations over 129 pulse widths and ten mips; all seven mixed Pulse masks at actual register widths, both SID models and 44.1/48/96 kHz.
