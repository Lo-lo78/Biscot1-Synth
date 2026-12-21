# TEST32.76.2 — Shortcut catalogue verification

The Windows log for TEST32.76.1 (run 137010773735) confirms that the VST3
compiled and linked successfully. The build job stopped later in the runtime
shortcut settings test: ShortcutSettingsTests.cpp:225, one failed check.
The Portable application's build step had not yet been reached.

TEST32.76 introduced the new visible Save Multi Playlist action but the old
visible editor-row count remained in both target variants of the test. The
actual counts, checked by compiling the real preprocessed catalogue and
grouping expressions in a small standalone C++ smoke test, are:

- VST3: 386 command definitions; 44 Synth, 171 Tracker, 163 visible Player.
- Portable: 387 definitions; 44 Synth, 171 Tracker, 164 visible Player.
- Synth-only: 213 definitions; 42 Synth, 171 Tracker, 0 Player.
- Eight retired seek items are hidden in both native Player variants.

Corrected the two expected counts without disabling the checks. Added an
early static catalogue guard and moved the existing two real JUCE shortcut
settings build/run steps to before the full Windows build. This allows future
shortcut regression failures to stop the job early. All 109 static checks
passed locally. The complete Windows runtime suite and Portable build still
need to run.

No functional production source changes from TEST32.76.1: only the two
development build labels change. Tracker, SID/PRG compiler, DSP, playlist
and menu behavior remain unchanged.
