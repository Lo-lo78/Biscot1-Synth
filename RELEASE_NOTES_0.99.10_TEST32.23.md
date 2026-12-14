# Biscot1 Synth 0.99.10 TEST32.23

Based on TEST32.22, including its transport, noise follow and fragment LFO updates.

- Three independent AHDSR amplitude envelopes per captured SID, with Original, Multiply and Replace modes. Gate source is the captured operator; the existing global MIDI envelope remains separate.
- Filter AHDSR with signed cutoff depth and combined captured operator gate; the filter remains governed by captured routing/mode and existing offsets.
- Per-operator Ring Modulation and Hard Sync, Original/Off/On. Audio oscillator control is separate from raw SID state; TEST-held and waveform-free digital events remain protected.
- 31 fragment-local controls per chip, 465 across 15 chips. Shared Alt+S and Single SID Fragments grids; F2–F4 operators, F5 filter, Alt+H selects chip. No host parameter ID changes. Old captures load neutral.
- Envelopes advance per rendered sample and reset on captured rewind. The original gate sequence remains intact.

Verified locally: SidFragmentTest (including actual audio difference, block partition and deterministic rewind), SidRegisterSynthTest (Ring/Sync and raw phase/noise/ADSR independence, filter envelope), SidSingleCoreTest (reference cycle versus optimized render, all rates/models/engines), verify_sid_fragments.py and verify_edit_shortcuts_focus_speech.py. Full Python workflow run did not finish in the local execution window. Windows VST3/portable build, listening, NVDA and CPU still require verification. Arpeggiator and complete cross-modulation matrix are not implemented in this phase.
