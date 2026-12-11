# Biscot1 Synth 0.99.10 TEST31.92

## SID Player exact filter optimization phase 5

Use shared pure Biscot filter coefficient caches with independent stereo integrator histories. For reSIDfp, the player alone may remember a proved stationary state while the quantized input, cutoff, model, engine, resonance and routing are unchanged. Keep fractional filter clocks and all snapshot fields; invalidate stationary proofs on reset and restore. The live synth retains its existing DSP path. Local parity: 240,000 direct reSIDfp channel cases and 72,908 full player frames.

Windows build and REAPER CPU measurements remain to be verified.
