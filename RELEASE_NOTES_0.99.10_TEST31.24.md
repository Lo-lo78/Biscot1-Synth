# Biscot1 Synth 0.99.10 TEST31.24

- Independent bounded slice scrub cursor; directional entry across gaps, skipping ripple deletions.
- Page Up/Down adjusts song seek step by 1 second; Alt+Page by 5 seconds. Existing 1–60 second range retained. Alt+Shift+Page retains the large Player parameter adjustment; dedicated FX-grid bindings retain priority. Two new editable commands and legacy shortcut migration.
- Capture positions remain tied to the first keypress; shorter double-press window (250 ms). Native checkpoint seek precedes full trace preparation when the trace is not ready.
- Added directional and cursor regression checks; no changes to playlist file format, rendering, or VST3 routing.
