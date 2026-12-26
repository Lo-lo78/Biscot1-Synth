# Biscot1 Synth / Player 0.99.95

26 December 2026 — based on 0.99.94.2 BuildFix.

- F2: forward/back physical SID operators and direct next/previous SID chip navigation. Existing nine-voice YM3812 cycle retained.
- F4: independent SID Chip Volume for up to fifteen SID chips, inclusive of Digi, and independent Yamaha master for hybrid songs. Song Volume retains the established whole-song parameter ID; Output Volume remains independent. New host parameters are appended after all previous IDs and indices, start at unity, support slice curves and apply to dry, auxiliary, delay-send and SID FX tap buses in live and offline rendering.
- Ctrl+Shift+F4: one content-aware Save / Discard / Cancel prompt for the complete Multi Playlist; clean locked imports and lock-only changes close without the prompt. Genuine edits including relocked edits are protected. Older unnamed lists without a baseline are handled conservatively. Closing does not delete managed files.
- Portable SID fragments: prioritize Enter capture over list editing, perform the successful handoff on the message loop and explicitly refresh/focus the fragment list. Saved slice markers can be captured again if the Portable fragment bank is empty. FM-YAM capture remains unsupported.
- C64 Tracker compiler, timing, MIDI synth and existing YM3812 calibration unchanged.

Windows CI and NVDA/REAPER verification are required before tagging.

Existing accessibility: Ctrl+Alt+K switches keyboard theme; File > Edit Shortcuts configures bindings. Alt+Shift+M opens the accessible menus.
