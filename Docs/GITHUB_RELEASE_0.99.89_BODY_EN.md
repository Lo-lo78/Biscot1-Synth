# Biscot1 Synth / Player 0.99.89

- Native Fast PSID/PRG export shares identical multi-section motifs (A/B/A/B) through the existing 8-bit section repeat counter; no duplicated playback data for exact repetitions.
- Independent voice/filter/tail lane dictionaries are planned from unique register-write sequences before their orders are mapped back to the original arrangement. Repeated or identical operators can reuse encoded material.
- Explicit offline Single SID Music CIA exports only. The 0.99.88 selection remains the fallback. Every new candidate must reduce both file size and RAM and pass the actual 6510 ordered-write verifier with no Zero Page access.
- New candidates may exchange modest CPU for space, bounded by 24% peak and 12% mean (or the previous measured value if higher, within the established absolute Music CIA limit).
- Exact tick count, original host timeline, loop entry, ordered writes, values and CIA rate retained. Intra-tick write cycles can differ. The musical resolver, decoder, playback/seek, project format, Game Raster, Dual SID and Compact are unchanged.
- Shared by VST3 and Portable. Ctrl+Alt+K switches keyboard theme; Edit Shortcuts remains available.

Validate Windows CI and NVDA before publishing.
