# TEST31.9 — Explicit playlist persistence

- Removed playlist autosave, its timer, disk-write paths and shortcut. Legacy autosave flags are ignored and removed on explicit save.
- Ctrl+S updates the current named playlist, including an intentionally empty list; unnamed playlists prompt for a name. Ctrl+Shift+S creates a separate file and refuses existing names.
- Ctrl+N stops playback and creates an empty unnamed playlist without touching prior files. Number 0 announces the active playlist name even when empty.
- In-memory mix/slice capture and DAW project state remain intact.
- Static player and fragment regressions pass; Windows build and NVDA runtime testing remain pending.
