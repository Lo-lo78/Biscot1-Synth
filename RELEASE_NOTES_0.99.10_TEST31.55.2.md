# Biscot1 Synth / Player 0.99.10 TEST31.55.2

- Route contextual Ctrl+C through the engine's explicit completed-slice selection, rather than a UI snapshot that can hide the selection during a pending Start.
- Both clipboard types can copy an explicitly selected completed slice while a separate unfinished Start remains pending. Copy never discards that marker; Cut still requires a completed edit.
- Keep marker bank synchronization independent of slice selection, including explicit navigation across songs. Ordinary song changes with the grid closed still enter Global.
- Normalize native ASCII Ctrl+C/V/X as well as shifted clipboard keys, preserving exact modifiers and custom assignments. Distinct content/settings diagnostic messages.
- No new shortcuts, file format or synthesis changes.
- Validation: 95 workflow Python checks; SidSliceContentTest; SidSliceAutomationTest with bundled native SID core at 44.1/48/96 kHz. Windows JUCE shortcut and interactive standalone tests remain pending.
