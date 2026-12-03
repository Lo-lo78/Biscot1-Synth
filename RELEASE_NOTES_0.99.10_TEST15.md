# Biscot1 Synth 0.99.10 TEST15 — SIDId and HVSC information

Based on TEST14. No sound engine, parameter order, transport or seek changes.

- Alt+P, Alt+I: SID Information now identifies the first matching SIDId music player/tracker, and lists further matching signatures, with player author, name, release, comments and references where present in SIDId 1.09. These are signature matches, not proof of the tracker used or a per-subsong classification. Unknown files are marked Unidentified.
- The supplied SIDId 1.09 database is embedded in the binary; no separate program or download is required. Upstream files and license are retained in ThirdParty/SIDId. The Windows package includes the license in the VST3 Resources folder.
- Ctrl+T / Open Songlengths / STIL accepts Songlengths.md5 or STIL.txt. Importing Songlengths.md5 also imports sibling STIL.txt if present. If song lengths are already installed, importing STIL.txt alone is sufficient.
- The original HVSC path is recovered using the new/full-file MD5 (as used by the existing length database), then STIL's file-level text and the selected subsong's block are shown. No guess based on a filename alone. Local renamed copies keep the original HVSC metadata when their bytes are unchanged. HVSC databases are supplied by the user, not redistributed here.
- Signature results are cached per file MD5 (up to 512 entries per instance); HVSC indices are loaded lazily, refreshed on file changes or reimport. Matching and indexing occur when the Info panel is accessed, outside the audio and playlist locks. No signature scan while browsing the playlist normally or during audio processing.
- JUCE-free metadata regression test added to the Windows workflow. Local tests: SIDId reference CLI and the new matcher agreed on all four provided SID examples; the HVSC 85 database yielded 61,157 MD5 paths and 18,898 STIL entries. Windows VST3 build and NVDA behavior remain to be tested.
