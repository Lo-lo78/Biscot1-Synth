# Biscot1 Synth / Player — TEST32.44

Native Commodore 64 arrangement compiler, RAM sharing and accessible tracker navigation.

## F2 Song
- Ctrl+Down from the Repeat/Speed region enters Song End. Left/Right selects Song Repeat (1–256) or Next Song (Off, 0–99). Ctrl+Up returns to the preceding region. Key 4 also opens the global region.
- Both SID chips share the arrangement controls; the individual operator lanes and Pattern banks remain independent.
- Whole Song copy: Ctrl+Alt+Shift+C, or Ctrl+C outside a real Step. Ctrl+V pastes, retaining the destination name. Ctrl+Shift+V is a dedicated whole-Song paste. Dual SID copies both chips; Pattern references remain references to the bank.
- F1/F2 tracker command bindings are exposed in Edit Shortcuts, including clipboard, selection, navigation, monitor, transport and export. Text-entry controls retain their normal typing and editing behavior. Host Ctrl+Z/Ctrl+Shift+Z remain reserved.
- F2 range selection and several redundant boundary announcements no longer refresh the grid when the destination did not change.

## Native compiler
- Starts from the selected Song and follows Next Song until Off or the first revisited Song. The resulting PSID has one subsong. A finite chain ends; a revisited Song becomes a native loop target. Song Repeat uses a four-byte descriptor and an 8-bit additional-repeat counter, not duplicated music data.
- Pack the ordered SID register frames globally across reachable sections. Reuse matching records/sequences when economical; no unreachable Song is emitted. The native driver executes the same init/play routines in SID and PRG. Section initial register values are explicit; the chip is not reinitialized on transitions, but section-end Gate Off and local modulation reset are retained.
- Ctrl+T reports the actual compiled program RAM, including code, descriptors and private driver variables, and estimated current/peak CPU. RAM reporting uses the existing dirty/on-demand compilation path; the current usable C64 region is $0801–$9FFF. No hypothetical uncompressed RAM statistic.
- Native transport uses the arrangement; time scrub can traverse its finite representation (intro plus one cycle). No auto-follow of the active Song during a native loop in this build. Existing individual-Song frame limit remains; host preview expands repeat references up to 4,000,000 frames. Further work: compact host timeline, incremental compile cache, lane-independent encoding and continuous modulation at section joins. No claim of complete cross-voice deduplication.
- Existing saved BTS1 and Song Package V1 load with Song Repeat 1. BTS2/V2 is used only if a non-default Song Repeat is written.

## Validation
TrackerC64ProgramTest built and passed with the bundled libsidplayfp/reSIDfp on Linux. Tests execute the generated 6510 routines and verify actual SID register values for 256 repeats, non-initial loop target, finite stop, single/dual SID and PAL/NTSC. Existing ADSR, waveform gate, hard restart, compression and seek regression tests passed. Full Windows VST3/standalone JUCE compilation, NVDA interaction and physical C64 playback were not performed here.
