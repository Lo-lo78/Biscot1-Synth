# Biscot1 Synth 0.99.9 — Native SID Player TEST04

The SID player still runs C64 code through libsidplayfp 2.16.1 and generates sound with Biscot1's own waveform, filter and analog output cores. The regular synthesizer, tracker and established parameter IDs are unchanged.

## Player navigation and automation

Alt+P opens the player. F1 File/Transport, F2 Voice 1, F3 Voice 2, F4 Voice 3, F5 Digi, F6 Filter, F7 Effects, F8 Master. Up/Down selects a control, Left/Right edits by one step, Ctrl+Left/Right by ten steps, Home/End goes to the first/last control. Tab/Shift+Tab cycles inside the current section. Enter toggles switches or opens numeric editing; Enter commits, Escape cancels. Backspace resets the focused parameter. Ctrl+Shift+A toggles its REAPER automation envelope when the host API is available. Escape closes only the panel. Use Unload SID in F1 to return the audio engine to normal synthesizer mode.

The 47 SID parameters are appended to the host parameter layout. SID Trigger Off/On is a gate: while the host transport runs, Off-to-On starts from the beginning of the selected subsong; On-to-Off stops, and restarting the host while the gate is On starts the subsong again. Manual Play/Pause/Stop is independent. Trigger timing is at process-block boundaries, not sample-accurate or timeline-seek synchronized. Restart after playback uses libsidplayfp reset and may have a short CPU cost. The loaded SID bytes, path label, selected subsong and mixer parameter values are saved in the project/preset state. Closing the editor does not unload the SID. Changes to host sample rate rebuild the player from embedded bytes.

## Sound controls

Voice 1–3 each have gain, mute, solo, pan, octave, transpose, fine tune, waveform override (Original SID by default) and pulse-width offset. Mute/Solo affect audio only; oscillators, envelope clocks, sync and ring modulation continue. A separate raw phase/noise state preserves the original CPU oscillator readback when changing pitch or waveform. Cutoff and resonance offsets are relative to the live SID register values. Filter mode, routing and chip-model override are optional. Stereo uses two shared Biscot1 filters, one per output side, preserving the centered mix architecture rather than implementing independent filters for every voice. F7 has global delay (milliseconds or tempo division, feedback, additive mix, ping-pong); F8 has master gain and stereo width. Individual delay sends are not included in this iteration.

## Digi lane

The independent fourth mixer lane controls the additive $D418 volume-DAC contribution, with Volume 0–400%, Mute, Solo, Pan and 8580 Digi Boost. The boost defaults to On, raising the approximate 8580 DAC coefficient from 0.005 to 0.08 (16x amplitude, approximately +24 dB) without changing the 6581 coefficient. The DAC signal is averaged across C64 cycles within each output sample. Turn boost Off for the previous quiet 8580 response. The original D418 volume modulation of the melodic voices remains active even when the digi lane is muted. Digi techniques using oscillator PWM, test bits, other registers or separate hardware are not necessarily isolatable as a fourth track. This is a mixer lane, not another SID oscillator or a separate host output bus.

## Validation

Standalone C++ tests cover PSID execution through the Biscot1 backend at 44.1/48/96 kHz, deterministic restart, stereo voice pan, mute, digi boost, digi mute/pan, and unchanged original OSC3 readback under remix controls. The 79 existing workflow Python regression checks pass. Windows VST3 compilation and real REAPER/NVDA navigation/automation must still be verified.
