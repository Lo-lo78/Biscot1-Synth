# Biscot1 0.99.9 — Native SID Player TEST03 (experimental, NOT a release)

Goal: the C64 executes the original tune; ONLY Biscot1 produces its audio.
No MIDI conversion or audio from reSID/reSIDfp. The earlier reference WAV renderer
has been removed from this experiment. Existing instrument parameters, presets,
trackers, plug-in ID, public release number are unchanged. CI now builds the bundled C64 core.

## Architecture

- `Source/SidRegisterSynth.h`: direct register writes, three 24-bit phases,
  frequency words, 12-bit PWM, gate, hard sync/ring, TEST, noise LFSR, approximate
  cycle-clocked SID ADSR (including the missed comparison delay), routing,
  voice 3 off, master DAC, per-voice mixer. The original Biscot1 `SidWaveCore`,
  `SidFilterCore`, `SidOutputStage` are used for audio. No other synth.
- `Source/SidNativeSession.h`: original custom backend for the INTERNAL
  libsidplayfp 2.16.1 API (`sidemu`, `sidbuilder`); clocks the native chip
  before each register access; installs one device; consumes its buffers only.
- `Source/SidPlayerPanel.h`: native JUCE controls, Alt+P in main synth when
  available (customizable in Edit Shortcuts); Open SID, Subsong, Play, Pause,
  Stop, master and three volume sliders, three mutes, Close/Escape.
  Mute is at the audio mix, never a modification of the register stream or
  oscillator/envelope clock. Close stops the SID and returns focus to the prior
  synth control; closing the plug-in editor also stops the SID in this test.
- The player uses the main stereo bus (dual mono). It is exclusive while a tune
  is loaded: ordinary MIDI and tracker/song playback are stopped. No project
  serialization yet. Host sample-rate changes close the current SID session.
- PAL/NTSC and chip model are selected by libsidplayfp from the file metadata;
  unknown defaults PAL and 6581. Supports only single-chip tunes in this test.

## TEST03 status and build

The complete supplied libsidplayfp 2.16.1 source distribution is preserved in
`ThirdParty/libsidplayfp`, with upstream license and notices. Our CMake target
`BiscotC64` compiles the C64 engine and tune loader only, not the reSID or
reSIDfp synthesizer builders. The Windows GitHub workflow enables the native
player explicitly; the default CMake configuration also enables it. There are
no separately installed libraries or external DLLs required for this feature.

The standalone C++ test exercises the actual PSID loader, emulated CPU and
native Biscot1 audio, at 44.1, 48 and 96 kHz, including the three voice mutes.
All four standalone tests pass on Linux. Windows VST3, REAPER and NVDA still
require verification. No external Commodore ROMs are included or loaded.

From the source root, using CMake with a C++20 compiler:

```
cmake -S Experiments/SidPlayer -B sid-native-tests
cmake --build sid-native-tests --config Release
ctest --test-dir sid-native-tests -C Release --output-on-failure
```

The fixture `Experiments/SidPlayer/TestTone.sid` is a synthetic PSID file,
not a commercial tune. Use single-chip PSID tunes for the first REAPER tests.

## Fidelity limitations

No claim of bit/cycle-exact SID audio. Digital event ordering is designed to
follow the C64 scheduler, but waveform sampling, OSC3/ENV3 readback, bus decay,
TEST/noise interaction, envelope pipelines, combined-waveform lockups, PWM
polarity for combined shapes, and high-rate DAC digis are still approximations.
Some RSID/BASIC tunes require external ROMs not provided or loaded by TEST03.
No multi-SID, seeking or song-length database. Rework of the ADSR/readback
logic against reSIDfp tests can improve behavior without using its audio.

Credits: libsidplayfp (GPL-2.0-or-later) and its contributors for the C64 runtime
and backend API; reSID/reSIDfp for documentation and comparison. Biscot1 retains
its AGPL-3.0-or-later licensing. Include upstream notices and complete corresponding
source if distributing a linked build. See upstream COPYING and AUTHORS.
