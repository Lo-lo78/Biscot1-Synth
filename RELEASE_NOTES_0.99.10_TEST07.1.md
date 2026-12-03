# Biscot1 Synth 0.99.10 TEST07.1 — compiler hotfix

- Fix MSVC C2440 in ShortcutPreferences.h: skip retired seek-speed bindings in Settings::load instead of returning an error string.
- Regression test for legacy retired bindings, including incomplete legacy entries and preservation of a reused custom shortcut.
- No DSP, player seek, MIDI, UI or VST3 parameter changes from TEST07.
- Windows compilation and JUCE runtime tests remain to be verified.
