# 0.99.10 TEST31.97 — HVSC native menu and collection safeguards

Ctrl+T and the existing Length Database button are now HVSC: status, download/install, check, cancel and Open HVSC using the existing native chooser. Old manual database import controls removed; previously imported documents remain readable. Each player keeps its own data root. Full 7z replacement uses staging, validation, read-only files, rollback and safe extraction. Read-only is best effort, not a guarantee against native Windows copy/rename/delete. No changes to SID copy/lock logic, tracker or DSP. Archive, metadata, length and targeted structural tests passed. The live version API, full real corpus and Windows GUI/build are not tested. Updates download the full collection, not incremental archives.

Windows build and real HVSC download not tested locally. No DSP changes.
