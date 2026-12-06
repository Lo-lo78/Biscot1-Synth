# Biscot1 Synth 0.99.10 TEST31.33

- In live F9 Original audition, clock each hosted FX with independent zero input, never source, send or upstream wet audio. Discard its processed output and retain the latency-aligned rack dry monitor.
- Keep instances online, stored bypass/Delta settings intact and offline export unchanged. Pre-existing tails decay without new input; very short Original auditions may leave a residual pre-switch tail.
- Extend the existing shared-controls source regression to check the silent input path. No pan or filter DSP changes.
