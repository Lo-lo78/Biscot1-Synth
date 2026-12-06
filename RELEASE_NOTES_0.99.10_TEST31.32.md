# Biscot1 Synth 0.99.10 TEST31.32

- Calibrate the classic Biscot 8580 cutoff to the bundled reSIDfp Default measured BP centres (approximately 7 Hz/register); keep the classic voicing and resonance mix. Fixed Euler substeps and digital centre-frequency correction preserve the upper range.
- Keep the original Biscot 6581 DSP and all five reSIDfp curves unchanged.
- Add **Biscot 8580 Warm** as engine 6, available in the main synth, per-chip SID Player, fragments and offline rendering. Two TPT integrators, pure LP/BP/HP taps, 8580-inspired resonance, subtle low shelf and smooth saturation. Warm always uses 8580 filter voicing; oscillator and output model remain independently selected.
- Preserve existing engine IDs, parameters and defaults. Existing normalized host automation of the engine selector may need editing because the choice range expands; retuned classic 8580 presets intentionally change sound.
- Save the filter engine in BST6 synthetic trace snapshots while reading BST1–BST5. Avoid restoring incompatible Euler/TPT history across engine changes.
- Extend native filter regressions for centre frequency, roll-off, rapid modulation, independent gains and exact Warm state restore. Windows/JUCE compilation and musical audition remain to be verified.
