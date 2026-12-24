# Biscot1 Synth / Player 0.99.90

- Native Fast PSID/PRG deep export searches shared block IDs, compact repeat counts, one-byte WAITs and reusable multi-tick macros with their own repeat counters.
- Independent voice streams can use relative SID register addresses, allowing identical sequences on different voices to share their data. Packet arguments can share identical values or pack two exact 4-bit values into one byte.
- Explicit offline Single SID Music CIA exports only. The complete 0.99.89 candidate remains the fallback. Every new candidate must reduce both file size and RAM and pass the actual 6510 ordered-write verifier with no Zero Page access. CPU budget unchanged (24% peak, 12% mean or prior measured value if higher within the established absolute Music CIA limit).
- Exact tick count, original host timeline, loop entry, ordered writes, values and CIA rate retained. Intra-tick write cycles can differ. The musical resolver, preview/seek, project format, Game Raster, Dual SID and Compact are unchanged.
- Shared by VST3 and Portable. Ctrl+Alt+K switches keyboard theme; Edit Shortcuts remains available.

Validate Windows CI and NVDA before publishing.
