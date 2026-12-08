# TEST31.55.1 — Slice settings paste destination and keyboard dispatch

- Shared player: resolve Ctrl+Shift+C/V before native numeric Edit handling, preserving native Ctrl+C/V/X and configurable assignments. Normalize Windows ASCII control-character representations of those exact chords.
- Successful settings paste supersedes an unfinished Start marker in the destination. Failed paste preserves the draft and all existing slices. Keep exact adjacent boundaries within one audio frame instead of rounding across the boundary. Use the manual slice scrub cursor when present.
- Report specific destination failures (song End, Mix interval, sub-millisecond remainder, overlap, capacity). Mix settings still require existing source material inside one destination slice; no synthetic content or hosted FX state is copied.
- Regression checks: native and Mix paste, unfinished Start and failed paste preservation, fractional marker boundaries at 44.1/48/96 kHz, keyboard normalization and settings migration. Windows JUCE and NVDA runtime remain unverified locally.
