# Biscot1 Synth 0.99.10 TEST31.93

## SID Player optimization phase 6 — bounded register trace reuse

Reuse previously prepared native slice traces on a worker-side cache miss in the current region, including revisits after region-cache eviction. Key the existing bounded RAM bank by SHA-256 of the entire original SID file (not the HVSC tune MD5), subsong, host sample rate, exact slice boundaries, base mix and effective tempo. Keep the existing 32 MiB/256-entry bank limits. No new disk cache, no PCM cache and no saved-format changes.

For autonomous register playback, keep the next event deadline in a local variable and collect requested audio output pointers once per render call. Preserve all writes, including repeated writes at the same cycle, the previous clock interval partition, pending frames, scrub points, recorder timing and all 26 outputs. The reference render remains available for tests.

Native full-song PSID/RSID playback still executes the real C64. This release intentionally does not auto-promote native songs to register-only playback: no equivalence proof across CPU-visible SID reads, arbitrary control edits, Digi and unbounded tunes. All prior five player optimizations are included. Live MIDI and tracker DSP are untouched; autonomous fragment playback also uses the exact trace fast path.

Local Linux regression: 191,632 trace frames compared bit for bit with the prior sequencer, including recapture and scrub restore; native trace, multi-Digi and extended multi-SID (up to 15 chips) tests passed. Windows build, NVDA and REAPER CPU measurements remain to be verified.
