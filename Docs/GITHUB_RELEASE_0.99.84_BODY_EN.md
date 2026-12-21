# Biscot1 0.99.84

First public-version candidate after TEST32.76.2. Shared VST3 and Portable source. No experimental click-removal DSP, no replacement of the verified 6510 backends.

- F3 operator-independent transposition, cutoff offset, hardware master volume and curves, stored with the order and resolved before compiling SID/PRG.
- Direct tracker regions Ctrl+1/2/3, Ctrl+Up/Down bank navigation, nonempty steps, F3 selection, numeric labels and Table terminology.
- Alt+Shift+M menu cancellation restores accessibility focus and speaks the current control. Portable context titles, read-only About, selectable MIDI note-input device.
- Single-tick micro audition uses smaller emulator batches; explicit Gate commands are protected from future Hard Restart preparation while their step is active. The hardware release remains intact.
- Existing native compiler profiles, CIA and Raster modes remain unchanged; read the current English and Italian guides. Ctrl+Alt+K remains the Keyboard theme command and Edit Shortcuts remains available.

Windows compilation and real NVDA/hardware validation are required before tagging.

[English guide](BISCOT1_0.99.84_GUIDE_EN.md) · [Italian guide](BISCOT1_0.99.84_GUIDA_IT.md)
