# Biscot1 Synth 0.99.10 TEST13

Accessibility refinement, based on TEST12. No synthesis, export engine, seek, MIDI routing, automation indices or playlist storage changes.

- SID list rows append the 1-based position and total (e.g. `6 of 513`) to the accessible row name, after duration/lock/mapping. This also applies to the current-row title used by NVDA+Up. MIDI mapping field labels remain unchanged.
- After opening a SID or playlist, the list receives focus and a single explicit result includes the selected row. Empty successful playlists report Empty. Explicit notifications follow native focus rather than racing the host window announcement.
- Digi import waits for focus to return from the native chooser before announcing Loading Digi samples. The worker remains asynchronous. Very short imports defer the completion/focus transition to at least 650 ms after the start notification, and completion is checked before the SID Player early return.
- Audio Export and Audio Export Format are named modal choice lists with the first available item selected. Announce the name and current choice after native focus has settled. WAV remains the default. Unavailable current-song options are omitted when there is no active SID. Up/Down navigates, Enter confirms, Escape returns to Export Audio. Choices and format IDs are unchanged.

Verification: source-level regression checks; Windows VST3 and real NVDA speech still require testing.
