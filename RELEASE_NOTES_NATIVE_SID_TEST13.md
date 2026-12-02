# Biscot1 Synth 0.99.9 – Native SID Player TEST13

- Ctrl+Shift+A standard automation, Ctrl+Alt+A alternate. Ctrl+PageUp/Down adjusts speed in 1% steps, with scoped customizable shortcuts.
- F1: SID Transport Off/Pause/Play (old ID and 0/1 normalized endpoints retained), Song, Subsong, Seek, SID Speed, SID BPM Sync and SID Original BPM. Directional commands return to Idle before repeating. New IDs appended after all existing synth/player IDs. Per-song speed/BPM memories; transport and navigation commands excluded from mix recall.
- Speed is C64 varispeed, including pitch; BPM Sync uses host tempo divided by manually specified original tempo, with overall range 0.25x to 2x. Not automatic beat detection or phase alignment.
- Export WAV: selected subsong from start, current settings snapshot, finite length, host sample rate, stereo IEEE float 32-bit. Stereo sums the six buses; four isolated stereo passes retain effects and mute/solo and always write Op1, Op2, Op3, Digi. Nonlinear shared DSP means stems are not necessarily additive. No added delay tail or future DAW automation. Documents/Biscot1-Synth/Audio Export/<SID basename>/Render N. Cancellable worker, separate C64 instances.
- Tests: native C64 playback, stereo parity, isolated mute and pan, speed at 44.1/48/96 kHz, actual cycle-to-sample relationship, WAV writer. Windows VST3 and NVDA still need testing.
