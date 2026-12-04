# 0.99.10 TEST22 — standalone SID Player

Based on TEST17, not the experimental timeline branch. No host timeline following. Retains the continuous-audio fix.

- Retire playlist MIDI mapping and exclusive mode; keep old parameter IDs inert for compatibility. Synth, Digi and Fragments MIDI unchanged.
- Store slice markers and selection per playlist row, including subsongs, in project and playlist state. Ctrl+Alt+Left/Right navigate within the current row; Ctrl+Alt+Up/Down navigate between rows containing slices. Ordinary song changes disable looping. Trace buffers are not duplicated into playlist files.
- 48 local checkpoints at 125 ms spacing and 24 historical anchors in RAM for the current SID. No persistent seek files. Prepared-state seeking still requires a short C64 replay and analog warm-up. Cold seeking still requires emulation. More RAM is used; no promise of instantaneous cold seeks.
- Auto Save only writes existing named playlists; no generated playlist names.

Local tests: session/slice navigation, native player and fragment static checks, 20,000 randomized register intervals, native seek and fragment tests. Prepared checkpoint benchmark: single 2.85 ms, dual 4.43 ms, triple 4.97 ms; cold ~586/652/645 ms. These are isolated engine measurements, not host/UI latency. Windows VST3 and NVDA still require testing.
