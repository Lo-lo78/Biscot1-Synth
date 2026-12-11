# 0.99.10 TEST31.82 — Live synth CPU optimization, phase 2

- Includes TEST31.81 live parameter access optimization.
- Introduces a dedicated live 1x oscillator pass when no effective Ring or Sync flag is set, in both Single and Dual SID. Eliminates MSB checks, source oscillator reads, redundant oversampling divisions and substep dispatch in this case.
- Adds a specialized 1x table waveform reader. Preserves waveform interpolation, reSID combined Pulse table rendering, both noise clocks and seed histories, TEST, PWM, sample-rate parameter reads, old phase and noise character updates.
- The adaptive 2x/4x/8x/16x reference loop and generic tracker path retain their original oscillator arithmetic. No native SID Player or slice processing changes. No parameter ID or preset changes.
- SidLiveOscillator1xTest compares 384,000 chip frames with the original loop at 44.1/48/96/192 kHz, including two independent banks, waveform/PWM/noise changes, TEST, inactive and releasing voices, and transitions to and from adaptive oversampling. All output and oscillator/noise state comparisons passed bit-for-bit with GCC -O2. The test is included in Windows CI.
- All 99 Python workflow checks passed; SidCoreStandaloneTest, SidLiveMemoTest, SidLiveParamAccessTest and DualSidSynthTest passed locally with GCC -O2. Historical DSP guards retained. Full Windows JUCE VST3 build and REAPER audio/CPU measurements remain to be performed. No whole-plugin bit-perfect or CPU improvement claim is made before host verification.
