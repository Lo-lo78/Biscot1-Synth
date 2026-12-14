# Biscot1 Synth 0.99.10 — TEST32.24

Cumulative development test based on TEST32.23, including the previous fragment MIDI, LFO, AHDSR and Ring/Sync work.

## Tonal Key Follow

- Op1, Op2 and Op3 Key Follow: Chromatic (default) or Fixed. Fixed uses C4 as its reference, retaining Pitch, Fine Pitch, drift and pitch modulation, but ignoring MIDI note, portamento, pitch bend and arpeggiator pitch offsets for that tonal oscillator. Noise Key Follow remains independent: a Chromatic noise clock can still follow the played note while the tonal oscillator stays fixed. The fixed noise clock retains its own Pitch control.
- Available in Single and Dual SID synth and in Sound Tracker / Pattern / Song playback (OP Key Follow in the operator parameter picker, ID 3033 in the Pattern namespace). The tracker MIDI root transposition is excluded in Fixed. New host IDs 346–348 and their SID 2 copies are appended, not inserted into earlier host positions. Old presets default to Chromatic.

## SID Fragments

- F9 Arpeggiators: Fragment Arp Mode (Off, Up, Down, Pendulum, Held Order, Random), Rate, Octave Up/Down and Glide Depth. One MIDI arpeggiator controls the entire selected register capture, including all its chips; its clock does not retrigger the captured sequence on each step. The MIDI sustain and held-note pool are independent of the mapped Alt+S instrument. These controls are exposed in Single SID MIDI Mode SID Fragments only. SID Seq recording is not connected.
- F12 LFO Cross / Rate: three Cross LFO Source / Target / Depth routes per captured chip. Targets: cutoff, resonance, pitch, pulse width and level of each operator. The same routes are available in Alt+S, with independent storage per chip. Zero depth is neutral. OSC/ENV cross modulation is not included in this test.
- All new fragment settings are saved with the fragment. No change to the plain SID Player or to the original register data. No change to mapped Alt+S MIDI routing.

## Verification

100 distinct Python verification scripts from the Windows workflow passed in a local Python interpreter. Native C++ tests passed for fragment rendering (including cross LFO audio and arp clock), live oscillator 1x/adaptive transitions (384,000 frames), synth output routing (384,000 frames), live parameter access (494,592 Tracker comparisons), AHDSR Hold, Tracker Pattern Playback, Sound Tracker Performance and Tracker Cell Presentation. Fragment test linked the previously built native SID/filter libraries; no change to those libraries in this test. Full Windows VST3/portable build, host MIDI/NVDA behavior, audible glide and CPU measurements remain to be verified. No claim of native SID hardware export of the new controls.
