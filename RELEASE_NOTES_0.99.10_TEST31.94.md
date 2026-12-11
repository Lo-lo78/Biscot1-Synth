# Biscot1 Synth 0.99.10 TEST31.94 — Idle callback work reduction

Based on TEST31.93. Reuse one fresh host playhead position within each audio callback, including Dual SID, SID Player and Song transport. Avoid reading the free-clock rate for inactive idle LFO modes. Skip Digi Tune bank/solo/output preparation when no MIDI, active voice or queued preview exists (after epoch reset); skip stopped SID Fragments preparation when no MIDI is present. Preparing or playing fragments, active sampler voices, FX tails and MIDI-bearing callbacks retain normal processing. No new DSP equations, preset IDs or tracker architecture changes. Windows host validation and CPU measurement remain outstanding.

Dual SID: if both engines sleep, no MIDI is present and neither auxiliary source enters rendering, advance both free clocks once and bypass all mixer/pan/bus preparation. Active auxiliary audio and MIDI event handling keep the existing path.
