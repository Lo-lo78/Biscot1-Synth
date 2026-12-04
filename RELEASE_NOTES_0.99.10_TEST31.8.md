# Biscot1 Synth 0.99.10 TEST31.8

Based on TEST31.7. SID Player only.

- Enter imports pending slices into Alt+S only when keyboard focus is inside the SID playlist, not on its pause row or any button. Export Audio and all other buttons keep their own activation.
- Ctrl+Left/Right (and the existing Player-area Left/Right aliases) seeks the song with the existing Seek Step and always exits the slice loop.
- Ctrl+Shift+Left/Right are two configurable slice-only scrub commands, using 100 ms steps, bounded to the half-open current slice. No action outside a completed slice. Silent boundaries. The temporary register trace is reused when possible; the seek worker prepares the source if needed and falls back to native seeking if preparation fails.
- Ctrl+Space freezes playback synchronously at the current or requested source frame, announces the position and resumes at that position. Space after a scrub returns to its anchor, maintaining the active loop for slice scrubs. Song changes reset the RAM-only anchor as before.
- Existing Standard/Keyboard navigation, automation lanes, DSP, playlist format and fragment storage unchanged. 125 shortcut definitions, 121 visible entries.

Validation: Linux standalone SidSliceAutomationTest (44.1/48/96 kHz), static SID Player/grid, fragment and release-metadata checks. Full Windows VST3/JUCE compilation and NVDA interaction remain to be verified. Backward trace seeking may still need to replay the interval from its Start, and the initial trace can take time to prepare.
