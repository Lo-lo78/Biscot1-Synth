# TEST31.71 — SID v5 stereo layout and dynamic chip selector

- Alt+H opens an embedded accessible chip list in the SID Player and SID Fragments. Only available chips are listed. Up/Down, Enter, Escape, silent boundaries. The previous Ctrl+F1/F2/F3 and Ctrl+Shift+F4 chip shortcuts are retired. Ctrl+F4 still closes the playlist. Locked songs remain read-only.
- All 16 v5 stereo layout/mode combinations are implemented in a capacity-independent mapper for 1–15 chips. Actual playback remains limited to four chips, without OPL. v1–v4 retain the legacy default mix.
- F8 SID Stereo Position (Original SID/Left/Center/Right) is appended to the per-chip parameter catalog without renumbering existing IDs. Original playback honors the author layout; Compare allows a discrete override. Explicit positions use 1/N headroom; L/R fold the stereo pair to the requested side; centered chips retain internal stereo modulation.
- Author stereo position is carried through captures, trace playback and offline rendering. BST8 stores the position; legacy traces remain readable.
- AGENTS.md and SID_FORMAT_ROADMAP.md document the remaining capacity expansion and OPL work. Both player and plugin share the selector and mixer implementation.

Validation: native C++ tests on synthetic v5 fixtures, all 16 four-chip audio configurations, 15-chip layout examples, checkpoint reuse, trace round-trip and legacy render/automation. Targeted source checks passed. Full Windows/MSVC and NVDA validation, real v5 compositions and full CI run remain outstanding.
