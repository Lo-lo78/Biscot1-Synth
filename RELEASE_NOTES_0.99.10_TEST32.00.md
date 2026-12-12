# Biscot1 Synth 0.99.10 TEST32.00

Bulk SID import performance follow-up to TEST31.99.

- Create the library directory and locked filter defaults once per batch.
- Reuse embedded duration metadata from the file already read by the import worker.
- Refresh lengths for new rows only; retain the full refresh and migration for new HVSC versions or explicit refreshes.
- Avoid scanning every one of the 1025 mix parameters for every portable undo comparison; fast-path identical snapshots and different row counts. Pause periodic history checkpoints during detached import preparation.
- Keep native chooser, asynchronous preparation, source copies, locks, manual lengths, modal HVSC installation and completion sound. No musical DSP changes.

Windows build and user-folder import speed/crash are not verified locally.
