# Biscot1 Synth 0.99.10 TEST32.35

- Subslice Division retains Manual and the original indices, now extending to 512 in steps of two. The existing 1 ms minimum source-time region length still applies; 512 divisions require at least 0.512 seconds. The active arrangement alone is serialized.
- The selected register fragment is prepared on the existing worker before MIDI performance. Mapped ordered fragments use a bounded reusable prepared-voice cache; when ready they rewind and start at the incoming MIDI sample offset. Cache misses use the existing asynchronous worker. The cache uses actual chip counts and an approximate 64 MiB mapped-voice budget. No PCM is stored. New selections/edits and sample-rate changes may need initial preparation; actual Windows host latency remains to be verified.
- SID BPM Detection (Manual, Auto, Beats) and Fragment Beats are global, non-automatable controls. Manual preserves SID Original BPM. Auto estimates a beat count from rising Gate events, exact source duration and the current DAW BPM prior. Without reliable events it fits duration to the host prior. The estimate can be ambiguous, including half/double tempos. Beats uses 60 * beats / original duration, with the existing 20–300 BPM limit. Editing Original BPM switches to Manual; editing Beats switches to Beats. Calculated BPM is stored, not re-estimated on host tempo changes. Changing the active fragment bounds may recalibrate. BPM Sync still controls whether the host tempo is followed.
- Alt+S and Alt+D recall their own grid/list and parameter position, including fragment page, chip, and Global/Subslice scope, with safe fallback if the stored row is unavailable. New capture entry remains list-first. Alt+P is unchanged.
- No host parameter renumbering, no changes to the Player tempo controls or full Windows build workflow.

## Local verification

Native SidFragmentTest (512 KiB stack), including 512 divisions, synthetic 125 BPM calibration, and prepared reverse restart; SidSingleCoreTest. JUCE/Windows build, actual REAPER MIDI latency and NVDA focus require host testing.
