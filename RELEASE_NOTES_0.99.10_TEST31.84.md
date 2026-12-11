# 0.99.10 TEST31.84 — Live synth CPU optimization, phase 4

- Cumulative phases 1–3 from TEST31.81–31.83.
- Cache the exact Hz-to-phase division in the existing pitch memo, invalidated by effective pitch or sample rate changes. Generic synth renderer uses the same numerically unchanged memo.
- Live 1x combined Pulse forms (5–7): per-operator exact memo for DC correction and RMS gain keyed by waveform, SID model and clamped width. Keep phase-dependent aperture integration every sample and the adaptive/generic reference paths. No block-rate sampling, changes to waveform equations, preset IDs or native player processing.
- New SidLiveStaticTest verifies 384,000 operator frames across 44.1/48/96/192 kHz, static and dynamic pitch/PWM, independent chips, waveforms and models, with bit-identical tuning and combined-wave samples. The 195,000 tuning recomputations match the test's exact key changes.
- Local GCC C++20 -O2: SidLiveStaticTest, SidLiveOscillator1xTest, SidLiveMemoTest, SidLiveParamAccessTest, SynthOutputRoutingTest, DualSidSynthTest and SidCoreStandaloneTest passed. All 99 Python workflow checks passed. Windows build and actual REAPER CPU not verified. Bit-exact results apply only to the tested DSP components.
