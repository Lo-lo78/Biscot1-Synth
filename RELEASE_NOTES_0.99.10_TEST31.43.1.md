# Biscot1 Synth 0.99.10 TEST31.43.1

CI-only correction to TEST31.43. The native SID player grid regression check now verifies the frame-accurate playback boundary used by the autonomous synthetic slice engine, rather than expecting the removed millisecond-only local variable. Retains the checks for ordinary SID durations, grid hold, and seek bounds. No C++ source, sound engine, playlist format, or workflow changes.
