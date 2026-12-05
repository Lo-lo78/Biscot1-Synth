# Biscot1 Synth 0.99.10 TEST31.15

- Replace the global Player FX file with a playlist-owned four-slot topology and individual song state/bypass memory, using stable insert identities. Ctrl+N and legacy playlists without FX data start empty. The old global FX file is neither read nor overwritten.
- Capture changes before switching rows, saving, exporting or serializing the host project. No automatic playlist file writes. Insert moves retain each song's state; replacement/removal changes the common topology. New inserts inherit their first captured settings until edited per song.
- Restore fresh live VST3 instances before playing a different song. Keep Grid cursor and Step for surviving insert IDs. Refresh the visible FX grid when the song changes.
- On transport reset, mute only the reported latency interval while processing the real input, rather than dropping the first input frames. Acquire the rack before advancing the SID source; if the rack is busy or loading, the source does not advance. Explicit seeks also request a reset.
- Each stereo export track uses an independent offline chain with that song's settings and existing exact latency cropping/draining. Tracks without active FX need no offline rack. Delta remains audition-only. MIDI synth, tracker, sampler and separately exported stems remain unaffected.
- Validate real VST3 startup/reset, dynamic REAPER PDC and NVDA in Windows. Large playlist exports instantiate the active per-song chains before starting the worker, so preparation and memory cost grow with playlist size.
