# Biscot1 Synth 0.99.10 TEST07.2 — shortcut migration fix

- Migrate the former Ctrl+Shift+PageUp/PageDown default varispeed bindings before validating shortcut assignments, preserving other custom shortcuts and ignoring retired seek speed bindings.
- Regression checks cover both legacy directions and report the exact failing source line.
- Local C++ shortcut logic test with a lightweight JUCE API shim: TEST07.1 reproduced one failure; TEST07.2 returned zero failures with and without native SID support. Static player, fragment and shortcut accessibility checks passed. Actual JUCE/MSVC build and runtime tests remain to be verified on GitHub.
- No DSP, player seek, MIDI, UI or VST3 parameter changes from TEST07.1.
