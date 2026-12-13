# Biscot1 Synth 0.99.10 TEST32.18 — Digital noise synthesis

Single/Dual SID, Sound Tracker (6 then Enter), Song and SID Player (VST3/Portable) share a digital noise transformation and fusion core. Each of the 15 player chips has independent per-operator settings. Neutral pure noise stays unchanged, while combined noise waves intentionally sound different from TEST32.17. F9 Original retains the historic player law and bypasses new controls. No C64-visible register changes, additional oversampling, effects or RNG state.

| Control | Range / default | Function |
|---|---|---|
| Noise Volume | -60 to 0 dB / 0 | Pure noise gain; in mixed waves controls the significance of mutable bits, with -60 bypassing fusion. |
| Noise Density | 0–1 / 0 | Progressively suppress noise events; 1 is very sparse. |
| Noise Shape | 0–1 / 0 | Morph toward two-level irregular square. |
| Noise Periodicity | 0–1 / 0 | Morph toward a periodic square driven by the existing independent noise clock (16 clocks per oscillator cycle at neutral pitch). |
| Noise Bit Crush | 0–7 / 0 | Reduce the digital DAC from 8 to 1 bit. |
| Noise Bit Rotate | 0–7 / 0 | Circular bit rotation. |
| Noise Bit XOR | 0–255 / 0 | XOR mask. |
| Noise Interaction | AND / XOR / OR / XNOR / NAND / Multiply / Bit Replace; AND default | Fuse the tonal and noise values in one waveform, not a sum of independent generators. |
| Noise Duty | -49 to +49 / 0 | Periodic square duty offset in percent, active when Periodicity is nonzero. |

Noise Pitch and synth Noise Key Follow remain independent. Old Noise Combine switches are hidden in the grid, old saved On is converted to an explicit mixed waveform; historical VST3 IDs remain available. New IDs are append-only for host order, tracker and player. Alt+H announces SID number plus current parameter and value. Player fields use existing song/slice storage and live/offline/loop configuration; integer bit fields and interaction are discrete in slices.

Local validation: standalone oscillator, mixed-wave and neutral noise checks; Single/Dual/Tracker parameter reader, tracker transport and grid mapping checks. Windows VST3/Portable compilation, NVDA speech, listening and REAPER CPU measurements remain to be verified.
