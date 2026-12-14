# TEST32.21 — Fragment noise key follow and synth transport

- Plain Space on the synth grid/value toggles the REAPER transport using its native action; the Alt+S and Alt+D audition shortcuts are unchanged.
- Changing operator pages keeps the corresponding parameter: row in MIDI Mode SID Fragments, matching parameter name in the regular synth.
- Noise Pitch is labelled with its operator; its existing +/-24-semitone range is retained.
- Noise Key Follow: Chromatic (existing behavior) or Fixed (C4-referenced independent digital clock, with Noise Pitch offset). Per fragment, per chip, per operator, saved with the fragment. Existing captures default to Chromatic.
- No new host automation IDs or player mixer parameters. LFO and cross modulation integration deferred.
- Full Windows VST3 and NVDA behavior require host validation.
