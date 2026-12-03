# TEST30.1 — Restore SID song-length regression fixture

Windows TEST30 built successfully but NativeSidSessionTest failed on the song-length checks. The fixture had been accidentally overwritten with RIFF/WAVE output since TEST28. Restore the exact TEST27 text fixture, reject optional WAV export destinations without a .wav extension, and report invalid database inputs and duration mismatches explicitly. No production code, shortcuts, preset format, or DSP changes.

Local validation: 82 Python workflow checks passed; native session and offline render tests rebuilt and passed at 44.1/48/96 kHz. Invalid .md5 output was refused; a valid WAV export left the fixture unchanged. Existing identical native fragment, trace and Digi test binaries also passed. Windows CI re-run required.
