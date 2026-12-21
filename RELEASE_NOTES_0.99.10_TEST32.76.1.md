# TEST32.76.1 — VST3 menu callback build fix

The Windows build log for TEST32.76 (run 136986579539) contained 15 C++ errors
(C2065/C3861/C2039) about onShortcutEdit, onMenuAbout and onShortcutFile.
SidPlayerPanel provided these three callbacks only when the portable build
macro was defined, yet both product variants now use the new menu callbacks.

Moved only these three declarations outside the portable-only conditional.
Audio Settings and the portable workspace history hooks remain portable-only.
No changes to the tracker, 6510 compiler, PSID/PRG export, DSP, shortcuts,
playlist behavior or other features from TEST32.76. Development build updated
in both products. Added source regression and compiled a small C++ smoke test
of the actual callback declarations for both macro configurations.

A complete Windows VST3/Portable rebuild is still required.
