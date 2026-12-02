# Biscot1 0.99.9 — Native SID Player TEST02 (experimental, NOT a release)

Goal: the C64 executes the original tune; ONLY Biscot1 produces its audio.
No MIDI conversion or audio from reSID/reSIDfp. The earlier reference WAV renderer
has been removed from this experiment. Existing instrument parameters, presets,
trackers, plug-in ID, public release number and CI are unchanged.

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

## Status / blockers

The standalone native DSP and register decoder tests are runnable without JUCE or
libsidplayfp. The full backend and VST3 panel have NOT been compiled or run with
the upstream library / JUCE in the current environment. No Windows, REAPER or
NVDA test yet. This is not a GitHub-ready SID-player release.

Full upstream source could not be downloaded in the current environment.
Required: libsidplayfp **2.16.1**, not a different ABI, and a matching static build
with the internal headers and generated headers. Sources:

- https://sourceforge.net/projects/sidplay-residfp/files/libsidplayfp/2.16/libsidplayfp-2.16.1.tar.gz/download
- https://deb.debian.org/debian/pool/main/libs/libsidplayfp/libsidplayfp_2.16.1.orig.tar.gz
- https://github.com/libsidplayfp/libsidplayfp/tree/v2.16.1

The option `BISCOT_NATIVE_SID_PLAYER` is OFF by default to avoid breaking the
existing public workflow. Do not publish this ZIP as a tested release. For the
next build, vendor/build the dependency with the same compiler, platform and
runtime as the VST3; ordinary installed public headers are insufficient.
The static build may need additional dependency libraries and platform-specific
static linkage defines. No dependency or ROM binary is bundled here.

## Standalone regression test

From the source root, using CMake with a C++20 compiler:

```
cmake -S Experiments/SidPlayer -B sid-native-tests
cmake --build sid-native-tests --config Release
ctest --test-dir sid-native-tests -C Release --output-on-failure
```

Once the upstream 2.16.1 static library and its source/build trees are prepared,
configure with these cache variables in either the above CMake (CLI) or the root
CMake (VST3):

```
-DBISCOT_NATIVE_SID_PLAYER=ON
-DBISCOT_SIDPLAYFP_SOURCE=<libsidplayfp-source-root>
-DBISCOT_SIDPLAYFP_BUILD=<libsidplayfp-configured-build-root>
-DBISCOT_SIDPLAYFP_STATIC=<matching-static-library>
-DBISCOT_SIDPLAYFP_EXTRA_LIBRARIES=<if-needed>
```

CLI smoke test after successful linking: `NativeSidRender TestTone.sid test.wav 10`.
The fixture is a synthetic PSID file generated for the earlier experiment, not a
commercial tune. For authentic testing, use single-chip PSID and RSID examples,
including timer-driven songs, fast PWM, hard sync/ring, combined waveforms,
register readback, filter modulation and volume-register digis.

## Fidelity limitations

No claim of bit/cycle-exact SID audio. Digital event ordering is designed to
follow the C64 scheduler, but waveform sampling, OSC3/ENV3 readback, bus decay,
TEST/noise interaction, envelope pipelines, combined-waveform lockups, PWM
polarity for combined shapes, and high-rate DAC digis are still approximations.
Some RSID/BASIC tunes require external ROMs not provided or loaded by TEST02.
No multi-SID, seeking or song-length database. Rework of the ADSR/readback
logic against reSIDfp tests can improve behavior without using its audio.

Credits: libsidplayfp (GPL-2.0-or-later) and its contributors for the C64 runtime
and backend API; reSID/reSIDfp for documentation and comparison. Biscot1 retains
its AGPL-3.0-or-later licensing. Include upstream notices and complete corresponding
source if distributing a linked build. See upstream COPYING and AUTHORS.
