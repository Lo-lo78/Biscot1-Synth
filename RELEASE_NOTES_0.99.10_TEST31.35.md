# Biscot1 Synth 0.99.10 TEST31.35

- Fix the stale source-level Compare assertion in `Tests/verify_native_sid_player_grid.py`, which stopped the Windows workflow before compilation.
- Check the ordered audition flag update, hosted FX reset, internal delay clear, duration update and advance reset before the live reuse branch.
- No production source, DSP, preset or workflow changes relative to TEST31.34.
- All 93 Python checks invoked by the Windows workflow pass locally. The standalone C++ FX Delta regression passes all 126 configurations with `NDEBUG` enabled. Windows VST3 compilation and real hosted plugin behavior remain unverified locally.
