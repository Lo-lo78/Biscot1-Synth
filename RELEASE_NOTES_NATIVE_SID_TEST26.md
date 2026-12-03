# TEST26 — Live SID fragment editing

- Fixes the TEST25 playback snapshot: the playing slot now follows its latest mixer, oscillator, Digi, filter, delay, routing, pitch, tempo, master, pan and AHDSR parameters. No Note On or emulator reconstruction for ordinary controls.
- End and Loop update live. Start still seeks in Space audition, or applies at the next loop/trigger for held MIDI notes. Envelope stages are not restarted. Existing asynchronous loop preparation can still produce gaps.
- Tracks original SID time across live speed changes, including already queued samples. Routing changes preserve the short pending queue and clear old delay history. Other controls retain their existing DSP behavior.
- Preset/playlist formats, parameter IDs, wave tables and filter algorithms unchanged.
- Standalone fragment, offline render and native session C++ tests passed at 44.1/48/96 kHz; actual Windows VST3/NVDA behavior remains to be verified.
