cmake_minimum_required(VERSION 3.24)
# before project(): else the binary needs the build machine's macOS. 11 is
# Apple Silicon's first. FORCE only over an empty one; a -D one stays.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()
# CXX is for ymfm and for SDL, which has some on Windows. Our own code is C, but for ym.cpp.
project(rodland C CXX)

# Release unless asked otherwise.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# MSVC's runtime goes in the binary: else players need its redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# SDL3, static, for the playable executable and the dev tools. Fetched before our C
# standard and warning flags: SDL's warnings aren't ours to fix.
include(FetchContent)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.4.18.tar.gz
  URL_HASH SHA256=c4b08b950bd29d83caae0ab8d884298d27046a9d30700fb42841c50992665c90)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(SDL3)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/W4)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  # -fno-common, as GCC and LLVM clang default to: else Apple's linker warns
  # over the alignment of big tentative arrays, such as the emulated RAM
  add_compile_options(-Wall -Wextra -Wpedantic -fno-common)
endif()

# The game's memory, and the disk image loader that fills it at launch (ADR 0002). The extract
# tool writes it out for the RE tools.
set(DISK_SOURCES src/disk.c src/sha256.c src/mem.c)
add_library(disk STATIC ${DISK_SOURCES})
target_include_directories(disk PUBLIC src)
add_executable(extract tools/extract.c)
target_link_libraries(extract PRIVATE disk SDL3::SDL3-static)

# Musashi (ADR 0005), for the hybrid dev build, the tests and the tools; nothing that ships links
# it. Upstream has no tags, so it's pinned to a commit.
FetchContent_Declare(musashi
  URL https://github.com/kstenerud/Musashi/archive/313ebf1bd9f4d0d93341eb5ce21fd8a119e9dbdd.tar.gz
  URL_HASH SHA256=8bed9e28e7e5377256d41aff80a99c9e917a24e7392d9219e1c45c40ad4000e5)
FetchContent_MakeAvailable(musashi)
add_executable(m68kmake ${musashi_SOURCE_DIR}/m68kmake.c)
set(MUSASHI_GEN ${CMAKE_BINARY_DIR}/musashi)
file(MAKE_DIRECTORY ${MUSASHI_GEN})
add_custom_command(OUTPUT ${MUSASHI_GEN}/m68kops.c ${MUSASHI_GEN}/m68kops.h
  COMMAND m68kmake ${MUSASHI_GEN} ${musashi_SOURCE_DIR}/m68k_in.c
  DEPENDS m68kmake ${musashi_SOURCE_DIR}/m68k_in.c)
add_library(musashi STATIC ${musashi_SOURCE_DIR}/m68kcpu.c ${MUSASHI_GEN}/m68kops.c
  ${musashi_SOURCE_DIR}/m68kdasm.c ${musashi_SOURCE_DIR}/softfloat/softfloat.c)
target_include_directories(musashi SYSTEM PUBLIC ${musashi_SOURCE_DIR} ${MUSASHI_GEN})
# Musashi's own warnings aren't ours to fix
if(MSVC)
  target_compile_options(m68kmake PRIVATE /w)
  target_compile_options(musashi PRIVATE /w)
else()
  target_compile_options(m68kmake PRIVATE -w)
  target_compile_options(musashi PRIVATE -w)
  target_link_libraries(musashi PUBLIC m)
endif()
# m68k_execute setjmps for bus errors on every call, and Apple's setjmp saves
# the signal mask, two syscalls per instruction: 4 times slower hybrid
if(APPLE)
  target_compile_definitions(musashi PRIVATE setjmp=_setjmp longjmp=_longjmp)
endif()

add_executable(dis tools/dis.c)
target_link_libraries(dis PRIVATE disk musashi)

# The packed reference (ADR 0007), with miniz. The release zip is the amalgamated miniz.c with no
# build files.
FetchContent_Declare(miniz
  URL https://github.com/richgel999/miniz/releases/download/3.1.2/miniz-3.1.2.zip
  URL_HASH SHA256=f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a)
FetchContent_MakeAvailable(miniz)
add_library(miniz STATIC ${miniz_SOURCE_DIR}/miniz.c)
target_include_directories(miniz SYSTEM PUBLIC ${miniz_SOURCE_DIR})
if(MSVC)
  target_compile_options(miniz PRIVATE /w)
else()
  target_compile_options(miniz PRIVATE -w)
endif()
add_library(ref STATIC tools/ref.c)
target_include_directories(ref PUBLIC tools)
target_link_libraries(ref PRIVATE miniz)
add_executable(pack tools/pack.c)
target_link_libraries(pack PRIVATE ref)

# The display (ADR 0004)
add_library(video STATIC src/video.c)
target_include_directories(video PUBLIC src)

# ymfm, for the sound chip, behind our C interface: the only C++ here. Upstream has no tags or build
# files, so it's pinned to a commit, and only what the chip needs is built.
FetchContent_Declare(ymfm
  URL https://github.com/aaronsgiles/ymfm/archive/7c14828549bcfc0fde5347aa32518eb25386d68b.tar.gz
  URL_HASH SHA256=d7d4d005bbf0b26ee00eae20609db08b5775e9071e1f47e79e1f1d0d53e10460)
FetchContent_MakeAvailable(ymfm)
add_library(ymfm STATIC ${ymfm_SOURCE_DIR}/src/ymfm_misc.cpp ${ymfm_SOURCE_DIR}/src/ymfm_ssg.cpp)
target_include_directories(ymfm SYSTEM PUBLIC ${ymfm_SOURCE_DIR}/src)
if(MSVC)
  target_compile_options(ymfm PRIVATE /w)
else()
  target_compile_options(ymfm PRIVATE -w)
endif()
add_library(ym STATIC src/ym.cpp)
target_include_directories(ym PUBLIC src)
target_link_libraries(ym PRIVATE ymfm)

# minicoro, for the scheduler (ADR 0006). Header only.
FetchContent_Declare(minicoro
  URL https://raw.githubusercontent.com/edubart/minicoro/v0.1.3/minicoro.h
  URL_HASH SHA256=476c8f593a46eaa6d12fef397de738317a5c9a0566b3abcd9cbe5985822c4a11
  DOWNLOAD_NO_EXTRACT TRUE)
FetchContent_MakeAvailable(minicoro)

# The translated game, and the Atari around its CPU (src/machine.h), which both hosts have.
add_library(game OBJECT src/machine.c src/traps.c src/sched.c src/core.c
  src/frame.c src/bank.c src/flow.c src/level.c src/object.c src/player.c src/enemy.c src/bonus.c src/hud.c src/gfx.c src/music.c)
target_include_directories(game SYSTEM PRIVATE ${minicoro_SOURCE_DIR})
# The two hosts (src/host.h). A program links one of them: the hybrid dev build's (ADR 0005), which
# never ships, or the release build's, which is all C.
add_library(hybrid STATIC src/hybrid.c src/original.c src/timing.c $<TARGET_OBJECTS:game>)
target_link_libraries(hybrid PUBLIC disk musashi video)
add_library(release STATIC src/release.c $<TARGET_OBJECTS:game>)
target_link_libraries(release PUBLIC disk video)
# Counts the charges of translated code (ADR 0008).
add_executable(charges tools/charges.c src/timing.c)
target_include_directories(charges PRIVATE src)
target_link_libraries(charges PRIVATE disk musashi)
add_executable(parity tools/parity.c)
target_link_libraries(parity PRIVATE hybrid ref SDL3::SDL3-static)
# What the port still lacks, from what ran in parity and the differential tests.
add_executable(coverage tools/coverage.c)
target_link_libraries(coverage PRIVATE hybrid)

# Hatari runs (mise.toml), on macOS and Linux only.
if(NOT WIN32)
  add_executable(capture tools/capture.c)
  # loaded into Hatari, never linked. libfixrand.so on macOS too, so mise.toml has one name for it
  add_library(fixrand SHARED tools/fixrand.c)
  target_link_libraries(fixrand PRIVATE ${CMAKE_DL_LIBS})
  if(APPLE)
    target_link_options(fixrand PRIVATE -Wl,-U,_SDL_PollEvent -Wl,-U,_SDL_GetModState) # Hatari's
  endif()
  set_target_properties(fixrand PROPERTIES SUFFIX .so)
endif()

# Netplay (ADR 0011). It has no SDL, so its test links nothing else.
add_library(net STATIC src/net.c)
target_include_directories(net PUBLIC src)
if(WIN32)
  target_link_libraries(net PUBLIC ws2_32)
endif()

# The shell (ADR 0010), around the game on whichever host the program links.
add_library(shell STATIC src/shell.c src/launcher.c src/inputlog.c src/audio.c)
target_link_libraries(shell PUBLIC disk video net SDL3::SDL3-static PRIVATE ym)

# The game in a window: dev play, on the hybrid, and rodland, which is what ships.
add_executable(rodland_dev src/main.c)
target_link_libraries(rodland_dev PRIVATE shell hybrid)
add_executable(rodland WIN32 MACOSX_BUNDLE src/main.c)
target_link_libraries(rodland PRIVATE shell release)
if(APPLE)
  # the app has the notices inside, so that they travel with it
  set(NOTICES THIRD-PARTY-NOTICES.txt LICENSE.md)
  target_sources(rodland PRIVATE ${NOTICES})
  set_source_files_properties(${NOTICES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(rodland PROPERTIES OUTPUT_NAME Rod-Land
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/src/Info.plist.in)
endif()

enable_testing()
add_executable(test_mem tests/test_mem.c)
target_link_libraries(test_mem PRIVATE disk)
add_test(NAME mem COMMAND test_mem)
# The disk image is untrusted, so the loader is built into its test, with AddressSanitizer.
add_executable(test_disk tests/test_disk.c ${DISK_SOURCES})
target_include_directories(test_disk PRIVATE src)
if(NOT MSVC)
  target_compile_options(test_disk PRIVATE -fsanitize=address)
  target_link_options(test_disk PRIVATE -fsanitize=address)
endif()
add_test(NAME disk COMMAND test_disk)
add_test(NAME disk_data COMMAND test_disk data)
# 77: no RODLAND_DISK, as in CI (ADR 0002)
set_tests_properties(disk_data PROPERTIES SKIP_RETURN_CODE 77)
add_executable(test_dis tests/test_dis.c)
target_link_libraries(test_dis PRIVATE disk musashi)
# in a folder of its own, for the files it makes up
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test_dis_files)
add_test(NAME dis COMMAND test_dis WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/test_dis_files)
# with traps of its own, in place of src/traps.c
add_executable(test_coverage tests/test_coverage.c src/timing.c)
target_include_directories(test_coverage PRIVATE src)
target_link_libraries(test_coverage PRIVATE disk musashi)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test_coverage_files)
add_test(NAME coverage COMMAND test_coverage WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/test_coverage_files)
add_executable(test_ref tests/test_ref.c)
target_link_libraries(test_ref PRIVATE ref miniz)
add_test(NAME ref COMMAND test_ref $<TARGET_FILE:pack>)
if(NOT WIN32)
  add_executable(test_capture tests/test_capture.c)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test_capture_files)
  add_test(NAME capture COMMAND test_capture WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/test_capture_files)
endif()
add_executable(test_ym tests/test_ym.c)
target_link_libraries(test_ym PRIVATE ym)
if(NOT MSVC)
  target_link_libraries(test_ym PRIVATE m)
endif()
add_test(NAME ym COMMAND test_ym)
add_executable(test_net tests/test_net.c)
target_link_libraries(test_net PRIVATE net)
add_test(NAME net COMMAND test_net)
add_executable(test_shell tests/test_shell.c)
target_link_libraries(test_shell PRIVATE shell release)
add_test(NAME shell COMMAND test_shell)
add_test(NAME shell_data COMMAND test_shell data)
# they share test_shell_files
set_tests_properties(shell shell_data PROPERTIES RESOURCE_LOCK test_shell_files)
# the shell takes no notice of it
set_tests_properties(shell PROPERTIES ENVIRONMENT "RODLAND_DISK=/not/the/disk/image")
add_executable(test_hybrid tests/test_hybrid.c)
target_link_libraries(test_hybrid PRIVATE hybrid)
add_test(NAME hybrid COMMAND test_hybrid)
add_test(NAME hybrid_data COMMAND test_hybrid data)
# with tasks of its own, in place of src/traps.c
add_executable(test_sched tests/test_sched.c src/hybrid.c src/machine.c src/timing.c src/sched.c)
target_include_directories(test_sched PRIVATE src)
target_include_directories(test_sched SYSTEM PRIVATE ${minicoro_SOURCE_DIR})
target_link_libraries(test_sched PRIVATE disk musashi video)
add_test(NAME sched COMMAND test_sched)
add_executable(test_game tests/test_game.c)
target_link_libraries(test_game PRIVATE hybrid)
# in parts, because all of it takes minutes
foreach(part RANGE 7)
  add_test(NAME game_data_${part} COMMAND test_game ${part} 8)
  set_tests_properties(game_data_${part} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()
# Nothing of Musashi's is in what ships. Its names all start with m68k.
if(NOT MSVC)
  add_test(NAME release_symbols COMMAND ${CMAKE_NM} $<TARGET_FILE:rodland>)
  set_tests_properties(release_symbols PROPERTIES FAIL_REGULAR_EXPRESSION "m68k")
endif()
# The release build's host against the hybrid: in an empty memory, and with the inputs of every run.
add_executable(frames_hybrid tests/test_release.c)
target_link_libraries(frames_hybrid PRIVATE hybrid)
add_executable(test_release tests/test_release.c)
target_link_libraries(test_release PRIVATE release)
add_test(NAME release_empty COMMAND test_release --against $<TARGET_FILE:frames_hybrid>)
file(GLOB logs CONFIGURE_DEPENDS tests/fixtures/*.log)
foreach(log ${logs})
  get_filename_component(run ${log} NAME_WE)
  add_test(NAME release_${run}
    COMMAND test_release --against $<TARGET_FILE:frames_hybrid> ${log} work/ref/${run}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  set_tests_properties(release_${run} PROPERTIES SKIP_RETURN_CODE 77 PROCESSORS 2)
endforeach()
# The game against a reference (ADR 0007), over 3,000 frames. The second one changes a byte at a
# frame that isn't settled, and wants it named at the next that is. 77: no disk image or no
# reference, as in CI (ADR 0002)
add_test(NAME parity COMMAND parity tests/fixtures/attract.log work/ref/attract
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
add_test(NAME parity_poke COMMAND parity --poke 125 31C4 tests/fixtures/attract.log work/ref/attract
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
foreach(run one-player two-player extra)
  add_test(NAME parity_${run} COMMAND parity tests/fixtures/${run}.log work/ref/${run}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endforeach()
# With everything on Musashi that's in C, and with only one routine.
foreach(name all SpriteDraw32)
  add_test(NAME parity_original_${name}
    COMMAND parity --original ${name} tests/fixtures/attract.log work/ref/attract
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endforeach()
# With one of them turned back, the C frontier is the frame before it first runs. FreeMem has MemMerge
# in its trap.
add_test(NAME parity_frontier
  COMMAND parity --original MemMerge tests/fixtures/attract.log work/ref/attract
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# With one of the game's inputs changed, from right to left, parity fails a frame later.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS tests/fixtures/one-player.log)
file(READ tests/fixtures/one-player.log changed)
string(REPLACE "JOY 2750 00 08" "JOY 2750 00 04" changed "${changed}")
file(WRITE ${CMAKE_BINARY_DIR}/changed.log "${changed}")
add_test(NAME parity_input COMMAND parity ${CMAKE_BINARY_DIR}/changed.log work/ref/one-player
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
# On the port's own clock, every frame of the game gets the ticks that it has in Hatari (ADR 0008).
add_test(NAME parity_no_sync
  COMMAND parity --no-sync tests/fixtures/one-player.log work/ref/one-player
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(hybrid_data shell_data parity parity_poke parity_one-player parity_two-player parity_extra
  parity_input parity_original_all parity_original_SpriteDraw32 parity_frontier parity_no_sync PROPERTIES SKIP_RETURN_CODE 77)
set_tests_properties(parity_input PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 2751: \\$0124DD, JoyPort1\\+\\$1 differs")
set_tests_properties(parity_no_sync PROPERTIES
  PASS_REGULAR_EXPRESSION "every frame has the reference's ticks")
set_tests_properties(parity_frontier PROPERTIES
  PASS_REGULAR_EXPRESSION "C frontier is frame 0, and then Musashi ran \\$005ACC, FreeMem\\+\\$0")
set_tests_properties(parity_poke PROPERTIES
  PASS_REGULAR_EXPRESSION "frame 135: \\$0031C4, BonusPaths\\+\\$0 differs")
