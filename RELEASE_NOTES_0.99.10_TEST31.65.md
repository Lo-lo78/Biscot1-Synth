# Biscot1 Synth / Player 0.99.10 TEST31.65

- VST3 Global Volume is the final output gain delivered to the DAW in both real-time and non-realtime processing. Host bounces, freezes and recordings therefore use the same gain as normal playback. Biscot1 internal SID/audio export still uses its separate renderer and ignores Global Volume.
- Plain Up/Down on the focused Global Volume slider changes it by five points, including host-forwarded keys; the configured Ctrl+Up/Down shortcuts remain available elsewhere in the synth and SID player, with existing FX/tracker shortcuts unchanged.
- Retain the 80 default, 0–100 linear range, 5 ms ramp and separate last-used VST3/portable preferences, shared within each process, not per song or DAW project. No new automatable parameter.
- No changes to the portable output processing, SID engine, transport, automation or export menu.
