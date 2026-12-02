# Native SID Player TEST06 (Biscot1 0.99.9)

- Operator terminology consistent with the synth. Digi Volume 0–10000%, DSP ceiling raised only for Digi; other audio defaults and filter unchanged.
- Append multiple files, retain source folder and originating focus; native SID List after Subsong; Delete removes links, not managed files.
- Managed local SID copies and automatically saved named playlists in Documents/Biscot1-Synth/SIDPlayer. Project state stores links, selection and subsongs. Legacy embedded files migrate on load if copying succeeds.
- Persisted user-imported Songlengths.md5; full-file MD5 and per-subsong millisecond durations. Real-time playback advances from the selected item, then stops at the last. Unknown durations continue until stopped. Offline playback stops at the end of the selected SID; next-file loading is asynchronous to the audio thread.
- Escape / Close stops and returns to synth while retaining the playlist; closing the host editor while in SID mode does not interrupt host automation.
- Existing normalized Digi Volume automation may need recalibration after range expansion.
- Tests: standalone native DSP, full-content hash, duration parsing and exact sample-frame endpoint, native session at 44.1/48/96 kHz. Windows VST3/NVDA runtime testing still required.
