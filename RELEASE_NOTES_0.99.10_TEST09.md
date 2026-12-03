# Biscot1 Synth 0.99.10 TEST09

- Native C64 playback of one, two or three SID chips; independent register synths, voice/Digi settings, mutes and bus routing.
- Ctrl+F1/F2/F3 selects available chips in the existing player grid; F1–F8 pages and existing automation IDs remain unchanged.
- D418 digitized playback improvements for TEST-held pulse voices, and voice-3 THCM held-DAC support with state preservation in seek and trace.
- Multi-chip playback, checkpoints and offline rendering use the same C64 program and independent chip settings.
- New native regression test for multi-chip output isolation, offline rendering, seek and THCM. Four supplied SID files tested for ten seconds of finite nonzero output; the first Bad Coords audio starts only after its original C64 initialization. No reference-hardware fidelity comparison was performed.
- Existing single-chip traces remain readable. Multi-chip fragment capture and Digi extraction are not implemented. WAV stems combine corresponding voices across chips.
- Windows VST3 compilation and screen-reader operation remain to be verified.
