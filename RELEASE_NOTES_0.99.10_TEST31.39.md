# Biscot1 Synth 0.99.10 TEST31.39

- Add continuous Noise Character and noise-only pitch controls to SID Player F8 Master; preserve the former sound at defaults and keep hardware readback and tonal oscillator pitch unchanged.
- Share both controls across the song's SID chips, with slice automation, offline rendering, and playlist persistence.
- Preserve noise generator state in native/trace checkpoints; BST7 trace serialization reads BST1–BST6.
- Ctrl+W on the next slice Start targets the preceding slice and allows exact adjacency without overlaps or an artificial gap.
- Extend native DSP, trace-format and slice regression tests, and update both guides.
