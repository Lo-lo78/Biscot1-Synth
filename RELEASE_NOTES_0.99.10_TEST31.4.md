# Biscot1 Synth 0.99.10 TEST31.4

Based on TEST31.3. No synthesis DSP or playlist schema changes.

- Unified ascending/descending grid value changes for all SID parameters, both themes, Global and Slice modes. Preserve fractional limits; suppress no-op announcements and fixed curve/choice step changes. Keyboard theme block navigation in the SID Player only now uses Alt+Shift+Page Up/Down.
- Ctrl+Alt+Left/Right navigates relative to the current source playhead when not looping, including a one-slice song and exact adjacent boundaries. When looping, it moves relative to the active slice.
- Ctrl+C copies, Ctrl+X cuts, Ctrl+V pastes one slice at the playhead; clipboard is per-instance RAM only. Duration, automation lanes, endpoint values and curves survive copying/cutting. No stale SID register trace is reused: a pasted slice captures the destination if imported later. Reject overlaps without mutation; exact adjacency allowed. Paste selects the new slice for editing and enables its loop like a newly marked slice. Cut disables loop and returns to Global. Native text editing and SID Information copy are retained.
- Existing playlist dirty/autosave handling stores all new/deleted intervals. Updated shortcut counts (123 total, 119 visible), shortcut migration and regression tests.
