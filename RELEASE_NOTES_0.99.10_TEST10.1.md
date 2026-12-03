# Biscot1 Synth 0.99.10 TEST10.1

- Fix MSVC C2760/C3878/C2059 in PluginProcessor.cpp: rename SidSeekCache::near to hasCheckpointNear to avoid the Windows SDK legacy near macro. Update seek regression test and source-level guard.
- No DSP, MIDI, Digi extraction or fragment behavior changes.
