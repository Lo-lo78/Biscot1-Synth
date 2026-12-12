# Biscot1 Synth 0.99.10 TEST32.01 — Portable Undo regression candidate

The maintainer confirmed the portable is fast in TEST31.52 and becomes slow in TEST31.53, which introduced the private workspace history and session restore. TEST32.00 still deep-copied all open playlists every 250 ms.

- Portable only: observe playlist tree mutations and coalesce the notifications into a pending checkpoint. No history snapshot or history-related audio/playlist lock on clean timer ticks. The 250 ms interval now only rate-limits actual pending edits; explicit keyboard edit boundaries flush prior mixer/region/FX changes.
- Ignore playback cursor and selection-only properties. Explicit Undo/Redo refreshes the current state before restoring a history target. Retain the 24-entry history limit, redo semantics, local session restoration and saved playlist behavior.
- Preserve detached bulk import, HVSC, portable independence, host Undo and musical DSP. No change to common audio paths.
- The C++ playlist regression exercises the change latch and Undo/Redo, including 18,000 clean ticks and a batch of 60,000 notifications; structural checks verify integration. The JUCE Windows listener and actual responsiveness are not yet runtime-verified. TEST31.52/53 full source snapshots were not available locally; their release notes and the user’s comparison support the diagnosis but do not constitute a Windows profile.
