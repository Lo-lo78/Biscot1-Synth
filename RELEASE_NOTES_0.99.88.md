# Biscot1 Synth / Player 0.99.88

- Native Fast PSID/PRG export: new offline-only static packing candidate with exact suffix/prefix overlap and optional subdivision of single-play sections.
- Repeated sections remain atomic; loop target is remapped, and original host timeline metadata is retained.
- Selection requires smaller file and RAM, exact ordered 6510 writes, zero Zero Page accesses, no increase in peak cycles and a bounded average. The 0.99.87 compiler remains the fallback.
- No new executable decoder, ring buffers, project format changes, or musical resolver changes. CIA clock and PSID/PRG format are unchanged. Intra-tick write cycles can differ.
- Single SID Music CIA only; Game Raster, Dual SID, Compact, small exports, preview and transport are unchanged.
- Shared by VST3 and Portable. Ctrl+Alt+K switches keyboard theme; Edit Shortcuts remains available.

Validate Windows CI and NVDA before publishing.
