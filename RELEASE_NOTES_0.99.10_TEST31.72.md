# Biscot1 Synth 0.99.10 TEST31.72

Experimental player support for up to fifteen SID chips (45 oscillators), with standard v5 and legacy WebSID 0x004E explicit address/flag mappings. Applies to VST3 and portable player. Alt+H remains the dynamic chip selector. Author stereo positioning is retained, with individual Compare controls. The original 310 parameter identifiers are unchanged; 715 additional parameters provide SID 5–15 banks. Existing seven stereo buses remain shared. The live MIDI synth is unchanged.

Snapshot device state scales with the actual chip count. Generic mixing extends larger configurations; the existing smaller configurations are retained. No multicore rewrite or OPL support. PRG/D64 and other standalone DAC formats are deferred. Other unofficial extensions may require separate parsers.

Native tests: synthetic 10SID WebSID and 15SID v5 at 44.1, 48, 96 kHz, all chip counts 2–15, last-chip isolation, reusable snapshots, automation, capture and trace replay. Real user-supplied The Tuneful Eight (8SID RSID 0x004E) generated audio and register writes on all eight chips. Real fixture not included. Native regression tests passed; Windows/MSVC and NVDA checks remain necessary. See AGENTS.md and Docs/SID_FORMAT_ROADMAP.md for future work.

All 98 Python checks listed in the Windows workflow passed in the development environment.
