# Biscot1 Synth 0.99.10 TEST31.47

- Ctrl+J: direct position entry in seconds (integer or decimal), with millisecond precision, bounded seek and updated resume anchor.
- Mix markers cover the complete timeline, respecting physical segment boundaries and cropping existing automation without changing its curve domain. Local editing and per-fragment SID count replace Global editing for Mixes. Alt+G releases the loop without switching to Global.
- Physical-boundary navigation and rewind reuse captured initial states rather than requesting a background reconstruction; static and Square automation can use larger render blocks within boundaries. Ordinary playback retains the explicit editing selection.
- Enter on a Mix row captures all playable slices into Alt+S in timeline order, with their own register traces and SID configurations. Hosted FX are excluded. Alt+S retains the effective Start mix, not the continuous player automation lanes; the playlist retains those lanes.
- Physical trimming through Ctrl+Q/W, Mix Ctrl+X and physical compaction of ripple-deleted source data remain unsupported. Shared transport speed/tempo and hosted FX remain unchanged. Internal seeks can still require preparation.

Validation: all 93 Python workflow scripts passed. SidTraceTest and SidSliceAutomationTest compiled and passed on Linux against the existing native SID libraries. Exact 1/2/3 SID PAL/NTSC concatenation, boundary seek and rewind, Mix marker coverage, curve cropping, local selection and automation rendering tested at 44.1/48/96 kHz. Full Windows JUCE/VST3 compilation, host UI, NVDA and Alt+S integration remain to be tested.
