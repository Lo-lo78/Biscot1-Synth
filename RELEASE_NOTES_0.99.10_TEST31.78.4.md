# 0.99.10 TEST31.78.4 — Dual pan steps and centered Chord 6

- SID 1 Pan and SID 2 Pan respond to the normal step shortcuts, with a shared dedicated integer step selection: 1, 2, 5, 10, 20 percent (default 1). The selected step is used by normal and accelerated value adjustment, with silent step boundaries. Other parameters retain their previous behavior.
- In Chord 6, both chip-wide pans are effectively centered; their rows are hidden in the grid and saved pan settings remain untouched. Returning to Unison or Chord restores the saved positions (factory 100L/100R). Individual operator panning, modulation, alternate allocation, normalization and audio output routing are unchanged. No artificial widening or additional gain adjustment.
- Single SID, player and tracker are unchanged.

Validation: all 98 existing workflow Python scripts passed, plus the new Dual SID pan wiring check. JUCE-free DualSidSynthTest and SidMidiNoteStateTest compiled and passed with GCC. Full JUCE/MSVC build, actual audio and NVDA behavior in REAPER remain unverified.
