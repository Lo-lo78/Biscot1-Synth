# TEST21 — Independent Digi sample import

- Main Digi page: Open SID Samples, before Digi Samples. Imports only the selected SID's default subsong (bounded 300-second scan). Announces new samples, no samples, duplicates, or failure.
- No automatic extraction on player import; removed player Extract Digi command. Existing synth MIDI learn remains Alt+M.
- Dynamic sample library independent of MIDI keys 0–127. Explicit imports append nonduplicate segments. Safety limits: 65536 entries and 64 MiB PCM; preset size limit 256 MiB.
- Preset stores all sample PCM, including unmapped entries, mapping and per-sample settings. Legacy DigiBank versions 1 and 2 supported. Player playlist remains independent. Host state stores both.
- Extraction still identifies D418 bursts heuristically; it is not exact source sample recovery.
