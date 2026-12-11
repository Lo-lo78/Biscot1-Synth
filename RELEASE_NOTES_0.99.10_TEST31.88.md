# Biscot1 Synth 0.99.10 TEST31.88

## SID Player: exact Main routing and multi-chip mixer — phase 1

Main-only exclusive routing bypasses the seven-bus mixer; native frames carry an exact routing tag so six known-zero auxiliary pairs can skip matrix summing, while delay and FX taps remain in the queue. Multi-trace rendering skips unrequested pairs, retaining both sides when needed for stereo panning.

Preserves all seven live synth optimization phases. Windows VST3 and REAPER performance require host validation.
