# TEST32.22 — SID Fragment LFOs

- Includes TEST32.21 transport, operator navigation and Noise Key Follow changes.
- Three independent LFOs per captured chip, shared between Alt+S and the Single SID Fragments MIDI mode. The normal synth, tracker and SID Player DSP remain unchanged.
- LFO mode, rate, waveform, delay, smooth, phase, one shot and length, upper/lower squash, square PWM, phase drift and cycle, Lace, and LFO rate source/depth use the existing synth generator and ranges.
- Direct additive destinations: cutoff, operator pitch, pulse width, level and pan; per-operator noise pitch, density, shape, periodicity, duty and volume. All depth defaults are zero; older captures retain the unmodulated rendering path. Duty requires nonzero periodicity as before.
- Fragment-local parameters are stored per fragment/chip, not exposed to host automation. Alt+H keeps the selected chip; LFO sections in synth are F6–F8; in Alt+S they are appended to the existing grid.
- Adaptive control-rate updates (up to 16 output samples) preserve source timing and do not write the captured registers. LFO tempo follows the host during live playback. Internal trace loops preserve LFO phase; new triggers reset trigger/one-shot phase and restart delay. Free LFOs advance while rendering, not while silent.
- Per-operator AHDSR, filter envelope, additional Cross LFO routing matrix, Ring/Sync overrides and arpeggiator integration remain future work.
- Windows VST3, NVDA and CPU in REAPER require testing.
