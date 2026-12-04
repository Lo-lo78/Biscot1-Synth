# Biscot1 Synth 0.99.10 TEST26

Experimental source build based on TEST25.1.

- SID Player: Ctrl+S writes the current playlist, regardless of Auto Save. Ctrl+Shift+S or Save Playlist As opens a name dialog with preselected text. New named playlists are saved in Playlists (or the current file's folder); existing unrelated names are protected from accidental overwrite.
- Alt+P in the player area inserts/edits a pause before the selected SID, 0 to 2 seconds. It is not a grid command. Pause rows support Enter, Delete and numbered information (1 type, 2 duration, 3 position). The pause is stored with the following song and included in whole-playlist audio export. Alt+T trim is retired; Enter remains.
- Three independent delay sends are in SID FX. They feed the existing stereo delay from pre-filter voice signals, not from the mixed output; the dry signal and its routing are unchanged. The send controls are shared across chips in multi-SID files. Digi is not sent to delay by these controls.
- New synth parameters (per operator): Auto Ping Pong Pan, Auto Pan Curve, Envelope Ping Pong Pan and Envelope Pan Curve. Amount -100 to +100; 0 disables the modulation. Curve 0 is an immediate alternate-side pan. Auto curve >0 starts centrally and cycles as long as held; speed increases to 20 Hz. Envelope curve >0 follows the envelope with an adjustable shape. All operators share event polarity; simultaneous operators on one event share direction. With either new amount enabled the legacy pan is replaced to keep the centre reference; when both are zero the old pan path remains. Existing host parameter indices are preserved.
- UI remembers SID panel/control, sampler page/control, and tracker panel/cursor. In-progress tracker numeric dialogs are not restored on editor recreation.
- Digi gain: no speculative change to filter calibration without an affected SID file; the direct D418 signal already bypasses the selected filter. Windows VST3/NVDA verification is still required.
