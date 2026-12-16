# Biscot1 0.99.10 TEST32.55

Based on the Windows-tested TEST32.54 BuildFix3. Retain all cycle-aware 6510 compiler, memory and CI fixes.

## Native C64 project interchange

- VST3 Alt+Q tracker: Ctrl+O (Pattern or Song, using existing customizable open bindings) loads the portable `.biscot-c64project` format. In F2 Song, Shift+Enter retains SID/PRG export and Open SID and adds Load C64 project / Save C64 project.
- Ctrl+S in the VST3 still saves the full Biscot1 preset; REAPER host-state serialization is unchanged. The portable keeps its existing Ctrl+O/Ctrl+S project workflow.
- Both products use the same processor-level C64Tracker XML codec, including the two native Pattern/Song banks, chip/clock/model/tempo settings, cursor properties and embedded SID Fragments. Existing portable projects retain the same format. The extended Synth Song bank is deliberately excluded. Project import replaces the current C64 project and the shared Fragment library; invalid Pattern/Song banks are rejected before replacement. The existing Fragment decoder and project size limits are retained.
- File chooser remembers the open/save locations separately in the existing Tracker Projects directory and restores tracker focus on dismissal.

## Native C64 filter/LFO

A routing-only Pattern and a local pitch/PWM LFO destination no longer compete with real shared-filter/generator parameters. Native cutoff-depth ownership is resolved separately from shared LFO generator ownership, preferring the resolved Filter Owner among competing depth claimants; Song automation takes priority for that destination. Explicit Filter Owner, Filter Operators and LFO Owner remain independent. Trigger/One Shot note triggers use the resolved generator owner rather than the configured preference before ownership is known. No new hardware resources, changes to extended Synth DSP or changes to the cycle-aware packer.

Regression: filtered bass (operator 3) with two unfiltered voices, independent pitch/PWM modulation, automatic/explicit Filter Owner and routing, PAL/NTSC and Single/Dual SID. Compare every cutoff value against the isolated bass and require continuing pitch/PWM and cutoff motion. The initial regression fails on TEST32.54 BuildFix3 and passes on TEST32.55. The regression is called by TrackerC64ProgramTest in CI.

Local validation: 102 pipeline Python checks passed; C++ TrackerC64ProgramTest (including the new regression), TrackerC64CycleTest and TrackerC64FragmentControlsTest passed with the bundled 6510/reSIDfp core. Windows VST3/portable build, actual bidirectional file dialogs and NVDA/REAPER behavior still require runtime validation.
