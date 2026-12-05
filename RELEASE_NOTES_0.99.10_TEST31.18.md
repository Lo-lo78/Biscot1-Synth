# Biscot1 Synth 0.99.10 TEST31.18

- Continuous live four-slot rack across Stop, Pause, seek, slice loops, and song transitions. Render silence into hosted FX and preserve latency histories and tails.
- Recall per-song exposed parameters in place on unchanged slot identities; serialize normalized values alongside opaque state. Legacy state can be decoded in a temporary instance without resetting the live rack.
- Keep explicit bypassed instances clocked on silence, without adding their output. MIDI synth audio remains outside the rack.
- Preserve independent offline export instances, current song/pause duration, and playlist explicit-save policy. No changes to TEST31.17 keyboard isolation.
- Structural FX changes and changed host audio configuration can still require preparation. Real VST3/REAPER testing required.
