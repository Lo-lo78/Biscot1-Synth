# Biscot1 integration: C64 execution sources; the separate reSIDfp filter-only target is declared in the root CMakeLists.txt.
set(LIB_MAJOR 2)
set(LIB_MINOR 16)
set(LIB_LEVEL 1)
configure_file(src/sidplayfp/sidversion.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/sidplayfp/sidversion.h @ONLY)
add_library(BiscotC64 STATIC
  src/EventScheduler.cpp
  src/player.cpp
  src/psiddrv.cpp
  src/mixer.cpp
  src/reloc65.cpp
  src/simpleMixer.cpp
  src/sidemu.cpp
  src/c64/c64.cpp
  src/c64/mmu.cpp
  src/c64/VIC_II/mos656x.cpp
  src/c64/CPU/mos6510.cpp
  src/c64/CPU/mos6510debug.cpp
  src/c64/CIA/interrupt.cpp
  src/c64/CIA/mos652x.cpp
  src/c64/CIA/SerialPort.cpp
  src/c64/CIA/timer.cpp
  src/c64/CIA/tod.cpp
  src/sidplayfp/sidplayfp.cpp
  src/sidplayfp/sidbuilder.cpp
  src/sidplayfp/SidConfig.cpp
  src/sidplayfp/SidInfo.cpp
  src/sidplayfp/SidTune.cpp
  src/sidplayfp/SidTuneInfo.cpp
  src/sidtune/MUS.cpp
  src/sidtune/p00.cpp
  src/sidtune/prg.cpp
  src/sidtune/PSID.cpp
  src/sidtune/SidTuneBase.cpp
  src/sidtune/SidTuneTools.cpp
  src/utils/iniParser.cpp
  src/utils/md5Factory.cpp
  src/utils/SidDatabase.cpp
  src/utils/MD5/MD5.cpp
)
set_target_properties(BiscotC64 PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(BiscotC64 PUBLIC cxx_std_20)
target_compile_definitions(BiscotC64 PUBLIC HAVE_CXX20 PRIVATE PACKAGE_NAME="libsidplayfp" PACKAGE_VERSION="2.16.1" PACKAGE_URL="https://github.com/libsidplayfp/libsidplayfp/")
target_include_directories(BiscotC64 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR}/generated/sidplayfp ${CMAKE_CURRENT_BINARY_DIR}/generated)
if(MSVC)
  target_compile_definitions(BiscotC64 PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(BiscotC64 PRIVATE /Zc:__cplusplus)
endif()
