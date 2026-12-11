# 0.99.10 TEST31.78.3 — Initial grid focus, shared Dual Chord and independent drift

- Fresh synth instances select the first row of the first grid section (currently SID Configuration), not a hardcoded parameter ID. Existing remembered locations restore as before.
- Dual MIDI Mode is shared between both engines: Unison, Chord (three notes on each chip), or Chord 6 (alternating physical slots, SID 1 channel). In Unison and Chord each chip still has its own MIDI channel and Op1 Master. The old s3005 parameter remains in the host catalog, marked Legacy SID 2 MIDI Mode, but no longer controls routing. s3004 is authoritative; existing intentionally mixed mode patches now use its value for both engines.
- SID 2 uses a distinct deterministic random seed for each operator, from engine preparation and after Full Reset. The original seed formula for SID 1 and Single SID is unchanged. Individual levels and drift amounts are unchanged; no artificial widening or detuning.
- Player, tracker, panning defaults and routing are unchanged.

Validation: all 98 workflow Python checks completed locally; the two updated structural checks rerun successfully. JUCE-free DualSidSynthTest and SidMidiNoteStateTest compiled and passed with GCC. Full JUCE/MSVC build, actual audio and NVDA behavior in REAPER remain unverified.
