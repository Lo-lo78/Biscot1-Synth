# Biscot1 0.99.9 — Native SID Player TEST07

- Song Length Mode: Database, Manual, Infinite, persisted in project and playlist.
- Manual-only Enter on SID List or Subsong opens an accessible duration field; M.SS or M:SS, optional milliseconds. Enter saves, Escape cancels; focus returns to the originating control.
- Each row and subsong exposes its own duration; the list uses the selected/default subsong, not the sum of all subsongs.
- The HVSC source remains available for future imports. Imported durations and personal overrides are stored separately per full-file MD5 and subsong in SIDPlayer/Songlengths_User.tsv. HVSC imports never overwrite manual values. Manual mode falls back to the imported duration until edited.
- No DSP or parameter-ID changes. Unknown durations remain unlimited. Dynamic loop analysis is not implemented in this test.
- Standalone duration parser/storage regression added to Windows CI.
