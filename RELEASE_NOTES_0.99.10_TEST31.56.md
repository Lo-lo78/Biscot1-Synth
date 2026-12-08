# Biscot1 0.99.10 TEST31.56


### TEST31.56 – Directional slice scrub and lighter transport

Ctrl+Shift+Left when entering from beyond a slice retains the logical editing cursor on the last playable frame, while the audible seek starts up to 120 ms before End so the tail can be heard before the loop wraps. Ctrl+Shift+Right enters at Start. An exact shared boundary can also be entered backwards. Subsequent presses retain the 200 ms step and silent boundaries.

Transport and slice navigation update recall metadata without rebuilding all automation lanes. Loading uses an immutable parameter-ID lookup; native seeking retains useful recent C64 machines in the rolling cache and avoids redundant warm-up controls. In the portable player, recognized navigation-only commands skip the per-key Undo workspace copy; periodic checkpoints and checkpoints before edits remain active. No playlist format or shortcut changes. Cold seeks still depend on the SID program.

Verification: all 95 workflow Python checks passed; SidSliceAutomationTest and SeekFastTest built and ran on Linux with the bundled C64 core. Windows JUCE build and interactive latency remain to be verified.
