# SID compatibility roadmap — December 2026 / TEST31.70

Authoritative reference: https://github.com/libsidplayfp/readSID/blob/main/SID_file_format.txt (revision dated 2026-10-09 at time of implementation). Check the current revision when returning to this code. SID v5 is an extension of PSID/RSID, not a fourth address appended to v4. It describes up to 15 chips depending on mapping configuration, and optionally FM OPL. The format permits implementations to support a subset.

## First implementation (experimental, four chips)

- Vendored `PSID.cpp` reads v5 count/config at +7A and optional SID2 base at +7B. Generate subsequent addresses using the defined step pattern and I/O gaps. Reject unsupported count above four or OPL instead of silently playing a partial tune. All v5 SIDs use the model indicated by the common flag. v1–v4 retain the old mapping semantics.
- Optional embedded BCD song lengths are validated and excluded from C64 payload. Use them as fallback when the external HVSC database has no length; preserve existing personal overrides. Raw file hash and original SID export include the original metadata. Variable metadata fields are read with fixed-width fallback.
- `Source/SidChipCapacity.h` is the player capacity, synchronized with vendored `Mixer::MAX_SIDS`. Native builders, snapshots, seek keys, capture, trace sessions, grid and player controls now have a fourth slot. Existing parameter IDs and indices 0–241 are unchanged; SID4 is appended. Ctrl+Shift+F4 opens SID4; Ctrl+F4 remains close playlist. Do not confuse three voices per chip with the number of chips.
- The current four-chip stereo mix uses alternating L/R with crossfeed and normalization; the v5 panning hints are not implemented. Seven existing output buses retain their meaning (shared by chips); do not imply twelve independent hardware outs. Existing chip layouts retain their previous mixing law.
- The C64/engine unit test uses a synthetic PSID v5 playing only the fourth chip, tests reusable snapshots, parsing, metadata and v4 compatibility. This does not certify every real v5 tune, RSID runtime case, Windows/NVDA behavior or every export/capture path.

## Future maintainer checklist

1. Re-read upstream format and current libsidplayfp changes, inspect real v5 examples and HVSC adoption; use licensed fixtures or user-supplied tunes. Verify PSID and RSID, PAL/NTSC, multiple subsongs, Digi and all mapping modes. Verify v5 panning/model fields and lengths against independent players.
2. Before increasing count beyond four, audit every fixed chip array and loop: C64 extra-SID mapping, mixer, buffers, seek snapshot and keys, capture/trace persistence, MIDI/Digi capture, grid, automation IDs, routing and export. Preserve stored parameter IDs and old playlist behavior. Consider dynamic chip banks and accessible chip selector, while keeping existing shortcuts.
3. Keep transport snapshots reusable, audio-equivalent to a cold run, and bounded in memory. Measure real latency with complex multi-SID music. Do not replace editable playback with a PCM cache.
4. Add OPL only as a distinct, correctly timed chip with its own register mapping, snapshot strategy and DSP. Do not accept OPL-required files until implemented. Hardware SID interfaces and other engines are future independent work.
5. Report exact support and limitations in guides and release notes; run native tests, CI on MSVC and practical NVDA checks for both products. Never mark the format complete based only on a synthetic test.
