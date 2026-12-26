# Biscot1 Synth / Player 0.99.91

First native YM3812 / OPL2 musical-engine release.
- PSID/RSID v5 FM-YAM execution alongside existing SID chips in the VST3 and portable player.
- Shared FM register/DSP model, nine 2-operator voices, per-voice mix and patch overrides, compare/original, native seek and stereo audio export.
- Four player grid sections: F1 Sound Chip/transport, F2 Operator/Voice (Alt+H / Alt+Shift+H), F3 Effects, F4 Master; F9 remains global.
- VST3 parallel FM synth with configurable MIDI 7–15 groups and Poly/Unison/Layer. Off by default. Existing host parameters are unchanged; new parameters are appended.
- Tracker and native compiler remain unchanged from 0.99.90.
- Updated accessible About, English/Italian guides, menus and Edit Shortcuts. Ctrl+Alt+K remains the keyboard theme switch.
- Known limits: musical rather than cycle-exact OPL2, approximate rhythm/envelopes/feedback; no register fragments or self-contained slice traces for FM, no individual FM output stems. Native checkpoint seeking and audio export available. Windows CI and NVDA listening validation required before release/tag.

