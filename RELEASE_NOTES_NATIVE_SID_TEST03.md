# Biscot1 0.99.9 — Native SID Player TEST03

Experimental test build, not a public release. Alt+P is enabled in the normal Windows build. The complete supplied libsidplayfp 2.16.1 source is vendored; only the C64 engine and tune loader are compiled into BiscotC64. No reSID/reSIDfp synthesis code is linked. The original Biscot1 synth/parameter tree and tracker are retained.

Open SID, select Subsong, Play, Pause, Stop; master and three voice volume/mute controls. Escape returns to the previous control and stops playback. Alt+P is editable in Edit Shortcuts; previously assigned Alt+P is preserved and the new action left unassigned in case of conflict.

Verified locally on Linux: 79 existing workflow Python checks; all four standalone C++ tests including actual synthetic PSID execution through the bundled C64 core at 44.1, 48 and 96 kHz and voice mute. Windows VST3 and NVDA/REAPER are not locally verified. TestTone.sid is included. This is a first single-chip experiment, not a claim of full SID compatibility. External C64 ROMs are not supplied, some RSIDs need them, and digital quirks and high-rate digis remain approximations. No project persistence or multiple SID chips yet. See Experiments/SidPlayer/README.md.
