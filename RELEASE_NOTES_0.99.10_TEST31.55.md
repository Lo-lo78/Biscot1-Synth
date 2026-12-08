# TEST31.55 — Separate slice settings clipboard and stopped navigation

- Shared player: Ctrl+Shift+C/V copies/pastes duration and all slice-eligible settings, independently of synthetic content Ctrl+C/V. Preserves endpoints, curves and curve domains. Native paste rejects overlapping intervals; Mix paste subdivides one existing slice without modifying trace material or total duration. No hosted plug-in state is copied.
- Immediate grid context refresh on song seek. Explicit slice navigation selects by index even during a pending seek, and requests source seeking without waiting for full loop preparation. Reset stale tail/advance state at slice Start. Global remains stable during ordinary playback; Mix stays slice-based.
- Shortcut catalog: 215 commands (211 visible editor rows); preserve older custom assignments. Updated JUCE test expectations and native text editing guard.
- Extended independent C++ slice content test covers settings-only paste, Mix subdivision, outside automation curves and stopped navigation. Windows builds and NVDA runtime remain unverified locally.
