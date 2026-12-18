# TEST32.65 — Native C64 frame tempo

- Shared accessible non-editable BPM selector for new VST3 and portable C64 projects. PAL/NTSC choices correspond to integer video frames per sixteenth-note row within the previous 20–400 BPM range. Changing clock refreshes the choices and selects the nearest tempo.
- Save the integer frame count as optional `c64TrackerFramesPerStep` and retain `c64TrackerBPM` for compatibility. Legacy free-BPM projects retain their timing; explicit conversion via F2 Song, Shift+Enter, Project BPM. Cancel leaves existing projects intact.
- Use the exact integer base grid in native rendering/arrangement, Research math and Fragment preview length calculation. All existing musical offsets, speed modifiers, imported fragment timing, modulation and SID playback remain unchanged; fractional times from these controls still quantize to frames. No new compression backend or CPU reduction is claimed.
- Add a standalone native-tempo regression covering every offered PAL and NTSC tempo, compiled note boundaries and persistence, plus shared UI source guards. Both targets remain in Windows CI. Actual Windows/NVDA and hardware playback require validation.

Local verification: 78 native tempo choices (PAL/NTSC), 32 notes per choice, with exact spacing in the rendered source trace. The actual Fast 6510 verifier accepted representative PAL 6-frame and NTSC 8-frame exports. Existing Fragment controls C++ regression and all 103 configured Python CI invocations passed. Full JUCE/MSVC build and hardware were not run locally.
