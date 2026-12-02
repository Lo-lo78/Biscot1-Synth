# Native SID Player TEST18 — common sound DSP

- One musical mixed-Pulse oscillator and one noise-combination law for both synth and SID Player. Duty/model/mip AC calibration occurs before the envelope, with a tonal floor and ring-polarity correction; no audio AGC. OSC3 retains the uncompensated readback path.
- Main operator pages: Noise Combine (Off/On, default Off), preserving existing Wave enums.
- Main Filter page: Filter Resonance Boost 0–100%, default 0, using the same filter resonance offset/damping implementation as the player.
- Four append-only host parameters; legacy presets missing the controls get defaults. Mixed-wave synth presets deliberately change timbre/level; pure waves, transport and routing are unchanged.
- Windows VST3/NVDA and real SID listening tests still required.
