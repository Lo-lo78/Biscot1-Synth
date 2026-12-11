# 0.99.10 TEST31.78.2 — CI regression guard compatibility

Based on TEST31.78.1; no C++ source, DSP, UI or MIDI routing changes. The Windows job stopped in verify_test026_note_stack.py before compilation because its exact source assertion expected the pre-Dual legato expression. Verify the current scoped expression instead. The two historic DSP checksum guards also needed to restore the single, audited Dual Chord normalization expression before computing the original hash; no original checksum was changed and no other DSP code is excluded. DualSidSynthTest checks the normalization truth table; SidMidiNoteStateTest checks note-stack behavior.

Validation: all 98 workflow Python scripts run locally; standalone DualSidSynthTest and SidMidiNoteStateTest compiled and passed with GCC. Full JUCE/MSVC build and real-time host/NVDA tests remain unverified.
