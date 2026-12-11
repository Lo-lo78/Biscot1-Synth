# Biscot1 Synth 0.99.10 TEST31.77

Player keyboard corrections (VST3 and portable):

- Digits recall existing cue markers only; an empty marker reports “not set” without writing or seeking. Shift+digit alone creates/replaces it. Existing read-only protection remains.
- Escape explicitly cancels the unsaved-playlist close dialog, including host-forwarded keys. No save/discard on cancel.
- Direct section shortcuts announce the selected SID immediately before the parameter name and value, only on an unlocked multi-SID grid. Same-section direct shortcuts repeat the current row; adjacent navigation remains unchanged. Alt+H is inactive on single-SID or locked rows.
- No DSP, mixer, synth or tracker changes. Dual-SID live synth architecture remains a separate design decision.

Checks: source-level player grid, modal keyboard boundary, playlist set, FX shared controls, portable player and targeted regression checks. Windows build and NVDA verification remain pending.
