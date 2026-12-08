# Biscot1 Synth / Player 0.99.10 TEST31.55.3

- Fix Ctrl+Q/W resolving an existing completed slice even in Global at the playhead, or when an explicitly selected slice is awaiting a seek.
- Both commands open the existing Start/End dialog, focusing the requested boundary. Preserve lane values and curves, allow shortening and extending, reject overlap or reversed boundaries atomically.
- Keep unrelated pending Starts; only discard a pending Start if a confirmed resize covers it. Preserve the exact adjacent-capture workflow when a pending interval can end at the next slice Start.
- Show the completed explicit selection in the parameter grid even with a separate pending Start. Use the same selection for endpoint/curve edits.
- Invalidate scrub checkpoints on boundary changes; retain the captured position within the new boundaries. Preserve exact legacy shared boundaries. Mix physical boundaries remain fixed.
- No shortcut catalog changes, no DSP algorithm changes. Shared VST3 and portable Player code.
- Validation: 95 workflow Python checks; SidSliceContentTest (new marker-dispatch/resize cases); SidSliceAutomationTest with existing bundled SID/filter libraries at 44.1/48/96 kHz. Windows JUCE build and NVDA interaction not run locally.
