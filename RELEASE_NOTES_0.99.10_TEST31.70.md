# TEST31.70 — Experimental SID v5 playback, four chips

Both VST3 and portable: first four-chip SID v5 playback implementation, including native checkpoints, SID4 grid (Ctrl+Shift+F4), new appended parameter bank, metadata parsing and embedded duration fallback. Old parameter IDs and chip layouts are preserved. No change to synth voice count. Files requiring more than four SIDs or FM OPL are explicitly rejected. v5 panning hints are not implemented; existing output bus count is unchanged. See AGENTS.md and Docs/SID_FORMAT_ROADMAP.md for future compatibility work and scope.
