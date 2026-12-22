# Biscot1 0.99.84

Official release source for VST3 and Portable, following TEST32.76.2.

- Commodore 64 Tracker: independent SID Tables, deterministic new triggers, isolated ADSR and Hard Restart, frame-level Gate control and filter routing.
- F1 and Frame Editor: Filter Enable (Auto/Off/On), Filter Priority (0–15) and signed cutoff (−2047 to +2047 before modulation). F2 Filter Operators grants routing permission; Filter Owner resolves priority ties. Per-instrument filter envelopes continue independently; the hardware filter remains shared per SID.
- F3 operator and global transposition (0.01 semitone), cutoff offset, hardware master volume and curves, resolved before SID/PRG compilation.
- Direct tracker regions Ctrl+1/2/3, Ctrl+Up/Down bank navigation, nonempty steps, F3 selection, numeric labels and Table terminology.
- Alt+Shift+M announces Menu. Escape restores accessibility focus and announces the current control. Portable uses context-specific native window titles, a read-only About, and selectable MIDI note input.
- Tracker File menu: Open/Load, SID Fragments, Save, and Export with only SID and PRG. Legacy export is no longer exposed. The verified 6510 backends, CIA and Raster timing remain; no experimental audio smoothing or additional DSP.
- Ctrl+Alt+K remains the Keyboard theme command. Edit Shortcuts remains available.

Projects relying on inherited settings from earlier Tables may need explicit instrument settings. Windows build and real NVDA/hardware validation are required before tagging.

[English guide](BISCOT1_0.99.84_GUIDE_EN.md) · [Italian guide](BISCOT1_0.99.84_GUIDA_IT.md)
