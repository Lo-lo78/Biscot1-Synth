cmake_minimum_required(VERSION 3.22)
project(Biscot1 VERSION 0.99.94.2 LANGUAGES C CXX)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
include(FetchContent)
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(Biscot1
  COMPANY_NAME "Lo-lo"
  BUNDLE_ID "org.lolo.biscot1"
  PLUGIN_MANUFACTURER_CODE LoLo
  PLUGIN_CODE Bs01
  FORMATS VST3
  PRODUCT_NAME "Biscot1 Synth"
  DESCRIPTION "Biscot1 Synth - SID-inspired synthesis, tracker, SID player and synthetic sampling"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(Biscot1 PRIVATE Source/PluginProcessor.cpp Source/PluginProcessor.h Source/SidMidiNoteState.h Source/SidDigiSampler.h Source/SidSeqMemory.h Source/SidAmpEnvelope.h Source/SidPingPongPan.h Source/SidPitchGlideMotion.h Source/SidLfoCore.h Source/SidIdleSleep.h Source/SidLfoUsage.h Source/SidArpPoolCache.h Source/SidFilterLfoTrigger.h Source/SidArpSustain.h Source/SidArpReleasePool.h Source/SidQuantizedArp.h Source/SidArpTransport.h Source/PluginEditor.cpp Source/PluginEditor.h Source/ParameterCatalog.h Source/PitchBendRouting.h Source/SidOutputStage.h Source/SidFilterCore.h Source/SidWaveCore.h Source/IncrementalParameterSearch.h Source/ParameterSearchKey.h Source/PresetBrowser.cpp Source/PresetBrowser.h Source/PresetManager.cpp Source/PresetManager.h Source/PresetBrowserMemory.h Source/ScreenReaderAnnouncer.cpp Source/ScreenReaderAnnouncer.h Source/TrackerPatternBank.h Source/TrackerPatternText.h Source/TrackerPatternPlayback.h Source/SoundTrackerPerformance.h Source/TrackerShortcutKey.h Source/TrackerHeaderNavigation.h Source/TrackerCellPresentation.h Source/TrackerCellNavigation.h Source/TrackerParameterCatalog.h Source/TrackerPatternAutomation.h Source/TrackerPatternInsert.h Source/TrackerManualNumeric.h Source/TrackerPatternPanel.h Source/TrackerPatternPanel.cpp Source/TrackerSongBank.h Source/TrackerSongPackage.h Source/TrackerLibraryFileNames.h Source/TrackerSongPlayback.h Source/TrackerSongFxCore.h Source/TrackerSongParameters.h Source/TrackerSongPanel.h Source/TrackerSongPanel.cpp Source/BrowserIncrementalSearch.h Source/TrackerLibraryBrowser.h Source/TrackerLibraryBrowser.cpp Source/TrackerMidiRouting.h Source/TrackerStepRecording.h)
target_compile_features(Biscot1 PRIVATE cxx_std_20)
target_compile_definitions(Biscot1 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Biscot1 PRIVATE juce::juce_audio_utils juce::juce_cryptography juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# NVDA/UI Automation notifications, as in the user-provided LB-303 reference.
if(WIN32)
  target_link_libraries(Biscot1 PRIVATE Uiautomationcore OleAut32 Comctl32)
endif()

# Standalone DSP parity regression against numerical JSFX v2.38 reference.
add_executable(SidCoreStandaloneTest Tests/SidCoreStandaloneTest.cpp)
target_compile_features(SidCoreStandaloneTest PRIVATE cxx_std_20)

add_executable(DualSidSynthTest Tests/DualSidSynthTest.cpp)
target_compile_features(DualSidSynthTest PRIVATE cxx_std_20)
add_executable(SidLiveMemoTest Tests/SidLiveMemoTest.cpp)
target_compile_features(SidLiveMemoTest PRIVATE cxx_std_20)
add_executable(SidLiveParamAccessTest Tests/SidLiveParamAccessTest.cpp)
target_compile_features(SidLiveParamAccessTest PRIVATE cxx_std_20)
add_executable(SidLiveOscillator1xTest Tests/SidLiveOscillator1xTest.cpp)
target_compile_features(SidLiveOscillator1xTest PRIVATE cxx_std_20)
add_executable(SidLiveStaticTest Tests/SidLiveStaticTest.cpp)
target_compile_features(SidLiveStaticTest PRIVATE cxx_std_20)
add_executable(SidLiveEnvelopeLfoTest Tests/SidLiveEnvelopeLfoTest.cpp)
target_compile_features(SidLiveEnvelopeLfoTest PRIVATE cxx_std_20)
add_executable(SidLiveFilterOptimizationTest Tests/SidLiveFilterOptimizationTest.cpp)
target_compile_features(SidLiveFilterOptimizationTest PRIVATE cxx_std_20)
add_executable(SidLiveDualOptimizationTest Tests/SidLiveDualOptimizationTest.cpp)
target_compile_features(SidLiveDualOptimizationTest PRIVATE cxx_std_20)

add_executable(MonitorVolumeTest Tests/MonitorVolumeTest.cpp)
target_compile_features(MonitorVolumeTest PRIVATE cxx_std_20)

# Pitch Bend routing is isolated so all 16 MIDI channels can be tested without JUCE.
add_executable(PitchBendRoutingTest Tests/PitchBendRoutingTest.cpp)
target_compile_features(PitchBendRoutingTest PRIVATE cxx_std_20)

# Note-stack / legato / Chord Allocate routing parity tests require no JUCE.
add_executable(SidMidiNoteStateTest Tests/SidMidiNoteStateTest.cpp)
target_compile_features(SidMidiNoteStateTest PRIVATE cxx_std_20)

# JUCE-free regression of JSFX SID Seq's 128-position clocked memory.
add_executable(SidSeqMemoryTest Tests/SidSeqMemoryTest.cpp)
target_compile_features(SidSeqMemoryTest PRIVATE cxx_std_20)

# Independent regression test of all three ADSRs, CC64 latch/release semantics.
add_executable(SidAhdsrHoldTest Tests/SidAhdsrHoldTest.cpp)
target_compile_features(SidAhdsrHoldTest PRIVATE cxx_std_20)

# TEST0.2.48: gate-aware independent looping AHDSR Trigger for each operator.
add_executable(SidAhdsrTriggerTest Tests/SidAhdsrTriggerTest.cpp)
target_compile_features(SidAhdsrTriggerTest PRIVATE cxx_std_20)
add_executable(SidPingPongPanTest Tests/SidPingPongPanTest.cpp)
target_compile_features(SidPingPongPanTest PRIVATE cxx_std_20)
# TEST0.2.50: alternate at internal arp clock edges, including even-size chords.
add_executable(SidPingPongArpStepTest Tests/SidPingPongArpStepTest.cpp)
target_compile_features(SidPingPongArpStepTest PRIVATE cxx_std_20)
# TEST0.2.51: no 3ms pan-side leak on the first cyclic or MIDI Attack.
add_executable(SidPingPongAttackSyncTest Tests/SidPingPongAttackSyncTest.cpp)
target_compile_features(SidPingPongAttackSyncTest PRIVATE cxx_std_20)

# TEST0.2.52: Pan follows the precise pitch glide fraction at every sample.
add_executable(SidPitchGlidePanSyncTest Tests/SidPitchGlidePanSyncTest.cpp)
target_compile_features(SidPitchGlidePanSyncTest PRIVATE cxx_std_20)

# TEST0.2.47: audio-rate host automation while the MIDI gate is no longer held.
add_executable(SidLiveAutomationTest Tests/SidLiveAutomationTest.cpp)
target_compile_features(SidLiveAutomationTest PRIVATE cxx_std_20)
add_executable(SidSustainPedalTest Tests/SidSustainPedalTest.cpp)
target_compile_features(SidSustainPedalTest PRIVATE cxx_std_20)

# Sustain-held ARP pools and scoped Chord master must not regress.
add_executable(SidArpSustainTest Tests/SidArpSustainTest.cpp)
target_compile_features(SidArpSustainTest PRIVATE cxx_std_20)

# Clock-quantized classical ARP, musical Trigger / Legato and Release regression.
add_executable(SidQuantizedArpTest Tests/SidQuantizedArpTest.cpp)
target_compile_features(SidQuantizedArpTest PRIVATE cxx_std_20)

# Standalone natural-Release regression: classical arp and SID Seq must keep
# ticking after final Note Off and CC64-up, then stop at ADSR idle.
add_executable(SidArpReleaseTest Tests/SidArpReleaseTest.cpp)
target_compile_features(SidArpReleaseTest PRIVATE cxx_std_20)

# CC64-up must sound like releasing the same chord by hand: no arp root
# discontinuity, no clock reset, no alteration to the Release envelope.
add_executable(SidPedalReleaseContinuityTest Tests/SidPedalReleaseContinuityTest.cpp)
target_compile_features(SidPedalReleaseContinuityTest PRIVATE cxx_std_20)

# Point 3: JUCE-independent numerical and event-regression tests for JSFX 2.38
# filter ADSR, Trigger/Legato and all three LFOs (including One Shot recovery).
add_executable(SidFilterLfoParityTest Tests/SidFilterLfoParityTest.cpp)
target_compile_features(SidFilterLfoParityTest PRIVATE cxx_std_20)

# Point 4: true idle DSP suspension and independent LFO Square PWM regression.
add_executable(SidIdleAndSquarePwmTest Tests/SidIdleAndSquarePwmTest.cpp)
target_compile_features(SidIdleAndSquarePwmTest PRIVATE cxx_std_20)
add_executable(SidLfoLaceDriftTest Tests/SidLfoLaceDriftTest.cpp)
target_compile_features(SidLfoLaceDriftTest PRIVATE cxx_std_20)

# Regressions for zero-work idle and event-driven classical arp pool refresh.
add_executable(SidDeepIdleCpuTest Tests/SidDeepIdleCpuTest.cpp)
target_compile_features(SidDeepIdleCpuTest PRIVATE cxx_std_20)

# Initial native Pattern bank: completely independent of JUCE and the audio DSP.
add_executable(TrackerPatternBankTest Tests/TrackerPatternBankTest.cpp)
target_compile_features(TrackerPatternBankTest PRIVATE cxx_std_20)

# Regressions of F2 multi-character/word search, reverse cycling, and F1
# step clipboard that copies all three sections without shared references.
add_executable(TrackerSearchStepTest Tests/TrackerSearchStepTest.cpp)
target_compile_features(TrackerSearchStepTest PRIVATE cxx_std_20)
if(WIN32)
  target_link_libraries(TrackerSearchStepTest PRIVATE User32)
endif()

# Regression: Windows Ctrl+letter control characters must reach F1 clipboard commands.
add_executable(TrackerShortcutTest Tests/TrackerShortcutTest.cpp)
target_compile_features(TrackerShortcutTest PRIVATE cxx_std_20)

# TEST0.2.19 sample-clock Pattern preview/transport logic without JUCE.
add_executable(TrackerPatternPlaybackTest Tests/TrackerPatternPlaybackTest.cpp)
target_compile_features(TrackerPatternPlaybackTest PRIVATE cxx_std_20)
add_executable(SoundTrackerPerformanceTest Tests/SoundTrackerPerformanceTest.cpp)
target_compile_features(SoundTrackerPerformanceTest PRIVATE cxx_std_20)

# TEST0.2.19.2: enum-label parity and persistent logical F1 column across steps.
add_executable(TrackerCellPresentationTest Tests/TrackerCellPresentationTest.cpp)
target_compile_features(TrackerCellPresentationTest PRIVATE cxx_std_20)

# TEST0.2.19.2: actual F1 cursor selection semantics and same-param step searches.
add_executable(TrackerCellNavigationTest Tests/TrackerCellNavigationTest.cpp)
target_compile_features(TrackerCellNavigationTest PRIVATE cxx_std_20)

# TEST0.2.19.5: live value-edit preview follows Lua and preserves full playback.
add_executable(TrackerPatternEditAuditionTest Tests/TrackerPatternEditAuditionTest.cpp)
target_compile_features(TrackerPatternEditAuditionTest PRIVATE cxx_std_20)

# TEST0.2.19.5: locale-independent manual values are parsed identically in Release.
add_executable(TrackerManualNumericTest Tests/TrackerManualNumericTest.cpp)
target_compile_features(TrackerManualNumericTest PRIVATE cxx_std_20)
add_executable(PlayerFolderImportTest Tests/PlayerFolderImportTest.cpp)
target_compile_features(PlayerFolderImportTest PRIVATE cxx_std_20)
target_compile_definitions(PlayerFolderImportTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(PlayerFolderImportTest PRIVATE juce::juce_data_structures juce::juce_cryptography)

# TEST0.2.20: Lua 0.166 Previous Value / Curve / Resolution / Ratio and parameter insertion.
# TEST0.2.21: Enter opens parameter picker; Alt+E edits; Alt+Home max / Alt+End min.
add_executable(TrackerCurvePreviousTest Tests/TrackerCurvePreviousTest.cpp)
target_compile_features(TrackerCurvePreviousTest PRIVATE cxx_std_20)

# TEST0.2.21: Pattern MIDI triggers, SPSC step recording and Sub Notes/Release Arp.
add_executable(TrackerMidiFeaturesTest Tests/TrackerMidiFeaturesTest.cpp)
target_compile_features(TrackerMidiFeaturesTest PRIVATE cxx_std_20)

# TEST0.2.21.4: real manual Note-Off release chord (no pedal) and
# direct F1 header navigation including forward/reverse repeat cycling.
add_executable(SidArpReleaseLatchTest Tests/SidArpReleaseLatchTest.cpp)
target_compile_features(SidArpReleaseLatchTest PRIVATE cxx_std_20)
add_executable(TrackerHeaderNavigationTest Tests/TrackerHeaderNavigationTest.cpp)
target_compile_features(TrackerHeaderNavigationTest PRIVATE cxx_std_20)

# TEST0.2.21.4: insert/paste at current F1 cell; ordered Curve helpers.
add_executable(TrackerInsertionPositionTest Tests/TrackerInsertionPositionTest.cpp)
target_compile_features(TrackerInsertionPositionTest PRIVATE cxx_std_20)

# Native, portable Pattern-only library (.biscot1-pattern) format.
add_executable(TrackerPatternTextTest Tests/TrackerPatternTextTest.cpp)
target_compile_features(TrackerPatternTextTest PRIVATE cxx_std_20)

# TEST0.2.26: sparse 100-Song / three independent lane memory and F4 parameter groups.
# TEST0.2.26: sample-accurate three-lane Song transport and immutable Pattern clips.
add_executable(TrackerSongPlaybackTest Tests/TrackerSongPlaybackTest.cpp)
target_compile_features(TrackerSongPlaybackTest PRIVATE cxx_std_20)
add_executable(TrackerSongAdvancedTest Tests/TrackerSongAdvancedTest.cpp)
target_compile_features(TrackerSongAdvancedTest PRIVATE cxx_std_20)
add_executable(TrackerSongBankTest Tests/TrackerSongBankTest.cpp)
target_compile_features(TrackerSongBankTest PRIVATE cxx_std_20)

# TEST0.2.26: Song F2 editing history, parameter groups and clipboard operations.
add_executable(TrackerSongEditingTest Tests/TrackerSongEditingTest.cpp)
target_compile_features(TrackerSongEditingTest PRIVATE cxx_std_20)

# TEST0.2.26: complete Song 0 -> Song 1 transition and independent short previews.
add_executable(TrackerSongEndPreviewTest Tests/TrackerSongEndPreviewTest.cpp)
target_compile_features(TrackerSongEndPreviewTest PRIVATE cxx_std_20)

# TEST0.2.39: library preview must reproduce the unmodified three-lane Song timeline.
add_executable(TrackerSongRowAuditionFxTest Tests/TrackerSongRowAuditionFxTest.cpp)
target_compile_features(TrackerSongRowAuditionFxTest PRIVATE cxx_std_20)
add_executable(TrackerSongPingPongTest Tests/TrackerSongPingPongTest.cpp)
target_compile_features(TrackerSongPingPongTest PRIVATE cxx_std_20)
add_executable(TrackerSongLibraryPreviewTest Tests/TrackerSongLibraryPreviewTest.cpp)
target_compile_features(TrackerSongLibraryPreviewTest PRIVATE cxx_std_20)

add_executable(DigiExportTest Tests/DigiExportTest.cpp)
target_compile_features(DigiExportTest PRIVATE cxx_std_20)
add_executable(DigiElasticTest Tests/DigiElasticTest.cpp)
target_compile_features(DigiElasticTest PRIVATE cxx_std_20)
add_executable(SidMetadataTest Tests/SidMetadataTest.cpp)
target_compile_features(SidMetadataTest PRIVATE cxx_std_20)
add_executable(SidPlaylistSelectionTest Tests/SidPlaylistSelectionTest.cpp)
add_executable(SidPlaylistTypeAheadTest Tests/SidPlaylistTypeAheadTest.cpp)
target_compile_features(SidPlaylistTypeAheadTest PRIVATE cxx_std_20)
add_executable(SidFxLatencyTest Tests/SidFxLatencyTest.cpp)
target_compile_features(SidFxLatencyTest PRIVATE cxx_std_20)
add_executable(SidFxDeltaTest Tests/SidFxDeltaTest.cpp)
target_compile_features(SidFxDeltaTest PRIVATE cxx_std_20)
add_executable(SidSongFadeTest Tests/SidSongFadeTest.cpp)
target_compile_features(SidSongFadeTest PRIVATE cxx_std_20)
add_executable(SidSliceContentTest Tests/SidSliceContentTest.cpp)
target_compile_features(SidSliceContentTest PRIVATE cxx_std_20)
add_executable(SidFxSendTest Tests/SidFxSendTest.cpp)
target_compile_features(SidFxSendTest PRIVATE cxx_std_20)
target_compile_features(SidPlaylistSelectionTest PRIVATE cxx_std_20)
add_executable(BiscotParameterKeyboardTest Tests/ParameterKeyboardThemeTests.cpp)
target_compile_features(BiscotParameterKeyboardTest PRIVATE cxx_std_20)
add_executable(BiscotShortcutSettingsTest Tests/ShortcutSettingsTests.cpp)
target_compile_features(BiscotShortcutSettingsTest PRIVATE cxx_std_20)
target_compile_definitions(BiscotShortcutSettingsTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(BiscotShortcutSettingsTest PRIVATE juce::juce_gui_basics)

# Real reSIDfp analog filter circuits, independent of the C64 / oscillator core.
set(BISCOT_RESIDFP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/libsidplayfp/src/builders/residfp-builder/residfp)
set(RESID_BRANCH_HINTS 0)
set(HAVE_BUILTIN_EXPECT 0)
set(RESID_INLINING 0)
set(RESID_INLINE "")
configure_file(${BISCOT_RESIDFP_DIR}/siddefs-fp.h.in ${CMAKE_CURRENT_BINARY_DIR}/residfp/siddefs-fp.h @ONLY)
find_package(Threads REQUIRED)
add_library(BiscotResidFilter STATIC Source/SidResidFilter.cpp
  ${BISCOT_RESIDFP_DIR}/FilterModelConfig.cpp ${BISCOT_RESIDFP_DIR}/FilterModelConfig6581.cpp
  ${BISCOT_RESIDFP_DIR}/FilterModelConfig8580.cpp ${BISCOT_RESIDFP_DIR}/Integrator6581.cpp
  ${BISCOT_RESIDFP_DIR}/Integrator8580.cpp ${BISCOT_RESIDFP_DIR}/OpAmp.cpp
  ${BISCOT_RESIDFP_DIR}/Spline.cpp ${BISCOT_RESIDFP_DIR}/Dac.cpp)
set_target_properties(BiscotResidFilter PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(BiscotResidFilter PUBLIC cxx_std_20)
target_compile_definitions(BiscotResidFilter PRIVATE HAVE_CXX20 NOMINMAX)
target_include_directories(BiscotResidFilter PRIVATE ${BISCOT_RESIDFP_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/libsidplayfp/src ${CMAKE_CURRENT_BINARY_DIR}/residfp)
target_link_libraries(BiscotResidFilter PUBLIC Threads::Threads)
target_link_libraries(Biscot1 PRIVATE BiscotResidFilter)
add_executable(SidResidFilterTest Tests/SidResidFilterTest.cpp)
target_link_libraries(SidResidFilterTest PRIVATE BiscotResidFilter)
add_executable(SidResidFastPathTest Tests/SidResidFastPathTest.cpp)
target_compile_features(SidResidFastPathTest PRIVATE cxx_std_20)
target_compile_definitions(SidResidFastPathTest PRIVATE HAVE_CXX20 NOMINMAX)
target_include_directories(SidResidFastPathTest PRIVATE ${BISCOT_RESIDFP_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/libsidplayfp/src ${CMAKE_CURRENT_BINARY_DIR}/residfp)
target_link_libraries(SidResidFastPathTest PRIVATE BiscotResidFilter)
add_executable(SidPlayerShapeTest Tests/SidPlayerShapeTest.cpp)
target_compile_features(SidPlayerShapeTest PRIVATE cxx_std_20)
target_link_libraries(SidPlayerShapeTest PRIVATE BiscotResidFilter)
add_executable(SidSingleCoreTest Tests/SidSingleCoreTest.cpp)
target_compile_features(SidSingleCoreTest PRIVATE cxx_std_20)
target_link_libraries(SidSingleCoreTest PRIVATE BiscotResidFilter)

# Bundled C64 execution core, compiled with the same compiler and CRT as the plugin.
option(BISCOT_NATIVE_SID_PLAYER "Enable experimental native register-driven SID player" ON)
if(BISCOT_NATIVE_SID_PLAYER)
  # Match Biscot's /MT CRT with the static vcpkg dependencies.
  # static-md uses /MD and causes unresolved __imp_ CRT symbols at link time.
  if(MSVC AND DEFINED VCPKG_TARGET_TRIPLET AND VCPKG_TARGET_TRIPLET MATCHES "-static-md$")
    message(FATAL_ERROR "HVSC requires the x64-windows-static triplet (static CRT), not static-md.")
  endif()
  find_package(LibArchive REQUIRED)
  # CMake's LibArchive imported target may omit the Windows system dependency
  # used by archive_util.c for secure temporary names.
  add_library(BiscotHvscArchive INTERFACE)
  target_link_libraries(BiscotHvscArchive INTERFACE LibArchive::LibArchive)
  if(WIN32)
    target_link_libraries(BiscotHvscArchive INTERFACE bcrypt)
  endif()
  target_link_libraries(Biscot1 PRIVATE BiscotHvscArchive)
  add_executable(HvscArchiveTest Tests/HvscArchiveTest.cpp)
  target_compile_features(HvscArchiveTest PRIVATE cxx_std_20)
  target_link_libraries(HvscArchiveTest PRIVATE BiscotHvscArchive)
  if(WIN32)
    target_compile_definitions(Biscot1 PRIVATE LIBARCHIVE_STATIC)
    target_compile_definitions(HvscArchiveTest PRIVATE LIBARCHIVE_STATIC)
  endif()
  add_subdirectory(ThirdParty/libsidplayfp)
  target_link_libraries(BiscotC64 PUBLIC BiscotResidFilter)
  # Dedicated C64 Tracker: full reSIDfp, not Biscot's filter-only renderer.
  set(BISCOT_RESIDFP_BUILDER ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/libsidplayfp/src/builders/residfp-builder)
  target_sources(BiscotC64 PRIVATE
    ${BISCOT_RESIDFP_BUILDER}/residfp-builder.cpp ${BISCOT_RESIDFP_BUILDER}/residfp-emu.cpp
    ${BISCOT_RESIDFP_DIR}/SID.cpp ${BISCOT_RESIDFP_DIR}/EnvelopeGenerator.cpp
    ${BISCOT_RESIDFP_DIR}/ExternalFilter.cpp ${BISCOT_RESIDFP_DIR}/Filter.cpp
    ${BISCOT_RESIDFP_DIR}/Filter6581.cpp ${BISCOT_RESIDFP_DIR}/Filter8580.cpp
    ${BISCOT_RESIDFP_DIR}/WaveformCalculator.cpp ${BISCOT_RESIDFP_DIR}/WaveformGenerator.cpp
    ${BISCOT_RESIDFP_DIR}/resample/SincResampler.cpp)
  target_include_directories(BiscotC64 PUBLIC ${BISCOT_RESIDFP_DIR} ${CMAKE_CURRENT_BINARY_DIR}/residfp ${CMAKE_CURRENT_BINARY_DIR})
  target_compile_definitions(BiscotC64 PRIVATE VERSION="2.16.1")

  target_compile_definitions(Biscot1 PRIVATE BISCOT_NATIVE_SID_PLAYER=1 JUCE_PLUGINHOST_VST3=1)
  target_compile_definitions(BiscotShortcutSettingsTest PRIVATE BISCOT_NATIVE_SID_PLAYER=1)
  target_link_libraries(Biscot1 PRIVATE BiscotC64)
  add_executable(SidNativeWorkBenchmark EXCLUDE_FROM_ALL Tests/SidNativeWorkBenchmark.cpp)
  target_link_libraries(SidNativeWorkBenchmark PRIVATE BiscotC64)
  add_executable(SidContinuousAudioTest Tests/SidContinuousAudioTest.cpp)
  target_link_libraries(SidContinuousAudioTest PRIVATE BiscotC64 Threads::Threads)
  add_executable(SidExtendedMultiTest Tests/SidExtendedMultiTest.cpp)
  target_link_libraries(SidExtendedMultiTest PRIVATE BiscotC64)
  add_executable(DawPlayerPolicyTest Tests/DawPlayerPolicyTest.cpp)
  target_link_libraries(DawPlayerPolicyTest PRIVATE BiscotC64)
  add_executable(AdlibTimelineTest Tests/AdlibTimelineTest.cpp)
  target_link_libraries(AdlibTimelineTest PRIVATE BiscotC64)
  add_executable(OplPlayerSynthTest Tests/OplPlayerSynthTest.cpp)
  target_link_libraries(OplPlayerSynthTest PRIVATE BiscotC64)
  add_executable(SidV5Test Tests/SidV5Test.cpp)
  target_link_libraries(SidV5Test PRIVATE BiscotC64)
  add_executable(NativeSidSessionTest Tests/NativeSidSessionTest.cpp)
  target_link_libraries(NativeSidSessionTest PRIVATE BiscotC64)
  add_executable(SeekFastTest Tests/SeekFastTest.cpp)
  target_link_libraries(SeekFastTest PRIVATE BiscotC64)
  add_executable(SidDigiSamplerTest Tests/SidDigiSamplerTest.cpp)
  target_link_libraries(SidDigiSamplerTest PRIVATE BiscotC64)
  add_executable(SidOfflineRenderTest Tests/SidOfflineRenderTest.cpp)
  target_link_libraries(SidOfflineRenderTest PRIVATE BiscotC64)
  add_executable(SidSliceAutomationTest Tests/SidSliceAutomationTest.cpp)
  target_link_libraries(SidSliceAutomationTest PRIVATE BiscotC64)
  add_executable(SidPlaylistSourceRecoveryTest Tests/SidPlaylistSourceRecoveryTest.cpp)
  target_link_libraries(SidPlaylistSourceRecoveryTest PRIVATE BiscotC64)
  add_executable(SidPlaylistExportTest Tests/SidPlaylistExportTest.cpp)
  target_link_libraries(SidPlaylistExportTest PRIVATE BiscotC64)
  add_executable(TrackerC64TempoTest Tests/TrackerC64TempoTest.cpp)
  target_compile_features(TrackerC64TempoTest PRIVATE cxx_std_20)
  target_link_libraries(TrackerC64TempoTest PRIVATE BiscotC64)
  add_executable(TrackerC64FragmentControlsTest Tests/TrackerC64FragmentControlsTest.cpp)
  target_compile_features(TrackerC64FragmentControlsTest PRIVATE cxx_std_20)
  add_executable(TrackerC64ProgramTest Tests/TrackerC64ProgramTest.cpp)
  target_link_libraries(TrackerC64ProgramTest PRIVATE BiscotC64)
  add_executable(TrackerC64CycleTest Tests/TrackerC64CycleTest.cpp)
  target_link_libraries(TrackerC64CycleTest PRIVATE BiscotC64)
  add_executable(TrackerC64CompilerInputTest Tests/TrackerC64CompilerInputTest.cpp)
  target_include_directories(TrackerC64CompilerInputTest PRIVATE Source)
  target_link_libraries(TrackerC64CompilerInputTest PRIVATE BiscotC64)
  add_executable(TrackerC64NativeVerifyTest Tests/TrackerC64NativeVerifyTest.cpp)
  target_include_directories(TrackerC64NativeVerifyTest PRIVATE Source)
  target_link_libraries(TrackerC64NativeVerifyTest PRIVATE BiscotC64)
  add_executable(TrackerC64FixedGridTest Tests/TrackerC64FixedGridTest.cpp)
  target_include_directories(TrackerC64FixedGridTest PRIVATE Source)
  target_link_libraries(TrackerC64FixedGridTest PRIVATE BiscotC64)
  add_executable(TrackerC64ContinuousSongTest Tests/TrackerC64ContinuousSongTest.cpp)
  target_include_directories(TrackerC64ContinuousSongTest PRIVATE Source)
  target_link_libraries(TrackerC64ContinuousSongTest PRIVATE BiscotC64)
  add_executable(TrackerC64FrameEditorTest Tests/TrackerC64FrameEditorTest.cpp)
  target_include_directories(TrackerC64FrameEditorTest PRIVATE Source)
  target_link_libraries(TrackerC64FrameEditorTest PRIVATE BiscotC64)
  add_executable(TrackerC64InstrumentIsolationTest Tests/TrackerC64InstrumentIsolationTest.cpp)
  target_include_directories(TrackerC64InstrumentIsolationTest PRIVATE Source)
  target_link_libraries(TrackerC64InstrumentIsolationTest PRIVATE BiscotC64)
  add_executable(TrackerC64OrderGridTest Tests/TrackerC64OrderGridTest.cpp)
  target_include_directories(TrackerC64OrderGridTest PRIVATE Source)
  target_link_libraries(TrackerC64OrderGridTest PRIVATE BiscotC64)
  add_executable(TrackerC64ModulationTest Tests/TrackerC64ModulationTest.cpp)
  target_include_directories(TrackerC64ModulationTest PRIVATE Source)
  target_link_libraries(TrackerC64ModulationTest PRIVATE BiscotC64)
  add_executable(TrackerC64LaneCompilerTest Tests/TrackerC64LaneCompilerTest.cpp)
  target_include_directories(TrackerC64LaneCompilerTest PRIVATE Source)
  target_link_libraries(TrackerC64LaneCompilerTest PRIVATE BiscotC64)
  target_compile_definitions(TrackerC64LaneCompilerTest PRIVATE TEST_LANE_FULL_PLAYBACK)
  add_executable(TrackerC64PackingTest Tests/TrackerC64PackingTest.cpp)
  target_include_directories(TrackerC64PackingTest PRIVATE Source)
  target_link_libraries(TrackerC64PackingTest PRIVATE BiscotC64)
  add_executable(TrackerC64NativeCompilerTest Tests/TrackerC64NativeCompilerTest.cpp)
  target_include_directories(TrackerC64NativeCompilerTest PRIVATE Source)
  target_link_libraries(TrackerC64NativeCompilerTest PRIVATE BiscotC64)
  add_executable(TrackerC64NativePlaybackTest Tests/TrackerC64NativePlaybackTest.cpp)
  target_include_directories(TrackerC64NativePlaybackTest PRIVATE Source)
  target_link_libraries(TrackerC64NativePlaybackTest PRIVATE BiscotC64)
  add_executable(TrackerC64TransportTest Tests/TrackerC64TransportTest.cpp)
  target_include_directories(TrackerC64TransportTest PRIVATE Source)
  target_link_libraries(TrackerC64TransportTest PRIVATE BiscotC64)
  add_executable(TrackerC64MultispeedTest Tests/TrackerC64MultispeedTest.cpp)
  target_include_directories(TrackerC64MultispeedTest PRIVATE Source)
  target_link_libraries(TrackerC64MultispeedTest PRIVATE BiscotC64)
  add_executable(TrackerC64ProjectModeTest Tests/TrackerC64ProjectModeTest.cpp)
  target_include_directories(TrackerC64ProjectModeTest PRIVATE Source)
  target_link_libraries(TrackerC64ProjectModeTest PRIVATE BiscotC64)
  target_compile_definitions(TrackerC64CompilerInputTest PRIVATE TEST_GENERAL_NATIVE)
  add_executable(SidFragmentTest Tests/SidFragmentTest.cpp)
  target_link_libraries(SidFragmentTest PRIVATE BiscotC64)
  add_executable(SidMultiDigiTest Tests/SidMultiDigiTest.cpp)
  target_link_libraries(SidMultiDigiTest PRIVATE BiscotC64)
  add_executable(SidTraceTest Tests/SidTraceTest.cpp)
  target_link_libraries(SidTraceTest PRIVATE BiscotC64)
  add_executable(SidPlayerTraceCacheTest Tests/SidPlayerTraceCacheTest.cpp)
  target_compile_features(SidPlayerTraceCacheTest PRIVATE cxx_std_20)
  target_link_libraries(SidPlayerTraceCacheTest PRIVATE BiscotC64)
endif()
add_executable(SidRegisterSynthTest Tests/SidRegisterSynthTest.cpp)
target_compile_features(SidRegisterSynthTest PRIVATE cxx_std_20)
target_link_libraries(SidRegisterSynthTest PRIVATE BiscotResidFilter)
add_executable(SidPlayerOscillatorTest Tests/SidPlayerOscillatorTest.cpp)
target_compile_features(SidPlayerOscillatorTest PRIVATE cxx_std_20)
target_link_libraries(SidPlayerOscillatorTest PRIVATE BiscotResidFilter)
add_executable(SidPersonalLengthsTest Tests/SidPersonalLengthsTest.cpp)
target_compile_features(SidPersonalLengthsTest PRIVATE cxx_std_20)
add_executable(SynthOutputRoutingTest Tests/SynthOutputRoutingTest.cpp)
target_compile_features(SynthOutputRoutingTest PRIVATE cxx_std_20)

# Independent synth channel routing and per-song slice memory.
add_executable(SidPlayerSessionTest Tests/SidPlayerSessionTest.cpp)
target_compile_features(SidPlayerSessionTest PRIVATE cxx_std_20)

add_executable(SidEventPanTest Tests/SidEventPanTest.cpp)
target_compile_features(SidEventPanTest PRIVATE cxx_std_20)

add_executable(SidPlayerGridLayoutTest Tests/SidPlayerGridLayoutTest.cpp)
target_compile_features(SidPlayerGridLayoutTest PRIVATE cxx_std_20)
add_executable(SidMonitorMetronomeTest Tests/SidMonitorMetronomeTest.cpp)
target_compile_features(SidMonitorMetronomeTest PRIVATE cxx_std_20)

# TEST31.51: the portable player is a separate GUI host, not a second plugin.
# Build the existing implementation with a separate data-root policy.
if(WIN32 AND BISCOT_NATIVE_SID_PLAYER)
  # Fail fast on the real JUCE ValueTree listener before building either product.
  add_executable(PortableWorkspaceObserverTest Tests/PortableWorkspaceObserverTest.cpp)
  target_compile_features(PortableWorkspaceObserverTest PRIVATE cxx_std_20)
  target_compile_definitions(PortableWorkspaceObserverTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(PortableWorkspaceObserverTest PRIVATE juce::juce_data_structures)
  add_executable(BiscotPortableShortcutSettingsTest Tests/ShortcutSettingsTests.cpp)
  target_compile_features(BiscotPortableShortcutSettingsTest PRIVATE cxx_std_20)
  target_compile_definitions(BiscotPortableShortcutSettingsTest PRIVATE BISCOT_PORTABLE_PLAYER=1 BISCOT_NATIVE_SID_PLAYER=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(BiscotPortableShortcutSettingsTest PRIVATE juce::juce_gui_basics)
  juce_add_gui_app(Biscot1Player PRODUCT_NAME "Biscot1-Player" COMPANY_NAME "Lo-lo" BUNDLE_ID "org.lolo.biscot1player")
  set_target_properties(Biscot1Player PROPERTIES EXCLUDE_FROM_ALL TRUE)
  target_sources(Biscot1Player PRIVATE Source/PortablePlayerMain.cpp Source/PortableWorkspaceObserver.h Source/PortableFfmpegInstaller.h
    Source/PluginProcessor.cpp Source/ScreenReaderAnnouncer.cpp
    Source/PluginEditor.cpp Source/PresetManager.cpp Source/PresetBrowser.cpp Source/TrackerLibraryBrowser.cpp
    Source/TrackerPatternPanel.cpp Source/TrackerSongPanel.cpp)
  target_compile_features(Biscot1Player PRIVATE cxx_std_20)
  target_compile_definitions(Biscot1Player PRIVATE LIBARCHIVE_STATIC BISCOT_PORTABLE_PLAYER=1 BISCOT_NATIVE_SID_PLAYER=1
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_WASAPI=1 JUCE_ASIO=0 JUCE_DIRECTSOUND=0)
  target_link_libraries(Biscot1Player PRIVATE BiscotHvscArchive BiscotC64 BiscotResidFilter juce::juce_audio_utils juce::juce_cryptography
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags Uiautomationcore OleAut32 Comctl32)
endif()

add_executable(SidPlayerClockTest Tests/SidPlayerClockTest.cpp)
target_compile_features(SidPlayerClockTest PRIVATE cxx_std_20)
target_link_libraries(SidPlayerClockTest PRIVATE BiscotResidFilter)

add_executable(SidPlayerFilterTest Tests/SidPlayerFilterTest.cpp)
target_compile_features(SidPlayerFilterTest PRIVATE cxx_std_20)
target_link_libraries(SidPlayerFilterTest PRIVATE BiscotResidFilter)


# Optional AdPlug sequence decoders. Native direct-register formats do not need it.
option(BISCOT_ADPLUG "Enable additional AdPlug file decoders (installed LGPL library)" OFF)
if(BISCOT_NATIVE_SID_PLAYER AND BISCOT_ADPLUG)
  find_path(ADPLUG_INCLUDE_DIR adplug.h PATH_SUFFIXES adplug REQUIRED)
  find_path(BINIO_INCLUDE_DIR binio.h PATH_SUFFIXES libbinio REQUIRED)
  find_library(ADPLUG_LIBRARY NAMES adplug REQUIRED)
  find_library(BINIO_LIBRARY NAMES binio libbinio REQUIRED)
  foreach(t Biscot1 Biscot1Player)
    if(TARGET ${t})
      target_compile_definitions(${t} PRIVATE BISCOT_ADPLUG=1)
      target_include_directories(${t} PRIVATE ${ADPLUG_INCLUDE_DIR} ${BINIO_INCLUDE_DIR})
      target_link_libraries(${t} PRIVATE ${ADPLUG_LIBRARY} ${BINIO_LIBRARY})
    endif()
  endforeach()
endif()
