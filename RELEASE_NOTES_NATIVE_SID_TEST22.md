# TEST22 — Measured combined Pulse waveforms

- Replace TEST18 synthetic tonal-floor compensation with the original reSID P_T, PS_ and PST waveform data already bundled in libsidplayfp 2.16.1. Copyright Dag Lem, GPL-2.0-or-later; upstream notices remain intact.
- Shared MIDI and SID Player path, with PWM comparator, bounded AC gain (up to 4x) and sample-aperture averaging. No added triangle/saw carrier. Raw mixed Pulse register readback uses the table without musical gain; cycle-accurate reSID pipeline/DAC and noise lockup are not reproduced.
- Actual silent duty ranges remain silent. The existing noise combination approximation uses the updated tonal base. Single waves, non-Pulse combinations, filter, presets, parameters and Digi library structure are unchanged. Existing mixed-wave presets may sound different.
- Standalone DSP and register synth tests cover measured fixtures, no carrier, variable PWM, raw table readback and finite output.
