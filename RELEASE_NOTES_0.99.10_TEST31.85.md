# 0.99.10 TEST31.85 — Live synth CPU optimization, phase 5

- Cumulative phases 1–4 from TEST31.81–31.84.
- Seven live envelopes per SID use stage-specific parameter reads. Idle reads none; Attack reads Hold only when reaching the peak; Hold, Sustain and Release read their own control. Attack and Decay reuse exact coefficients keyed by effective inputs and sample rate. AHDSR Trigger preserves the original state changes, including the Release sample on transition out of Sustain.
- Active live LFOs reuse exact phase increment and smoothing coefficient by effective input keys. The original arithmetic order, waveform, delay, squash, drift, lace, one-shot and random state transitions are retained. Parameter changes still take effect at audio rate. The generic tracker path and sampler keep their original ticks. No preset or host parameter ID changes.
- New SidLiveEnvelopeLfoTest compares 1,344,000 envelope frames and 384,000 LFO frames across 44.1/48/96/192 kHz, bit-exact for outputs and tested state, including live/generic transitions. Envelope parameter reads: 1,508,012 versus 6,720,000 in this test, not a whole-plugin CPU benchmark.
- Local GCC C++20 -O2: new test and 14 existing targeted regression executables passed. All 99 Python workflow checks passed. Windows compilation and actual REAPER CPU remain unverified. Bit-exact results apply only to tested DSP components.
