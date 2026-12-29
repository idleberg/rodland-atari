cmake_minimum_required(VERSION 3.24)
# before project(): else the binary needs the build machine's macOS. 11 is
# Apple Silicon's first. FORCE only over an empty one; a -D one stays.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()
# CXX is for SDL, which has some on Windows. Our own code is C.
project(rodland C CXX)

# Release unless asked otherwise.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# MSVC's runtime goes in the binary: else players need its redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# SDL3, static, for the playable executable only. Fetched before our C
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

if(MSVC)
  add_compile_options(/W4)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  # -fno-common, as GCC and LLVM clang default to: else Apple's linker warns
  # over the alignment of big tentative arrays, such as the emulated RAM
  add_compile_options(-Wall -Wextra -Wpedantic -fno-common)
endif()

# The game in a window.
add_executable(rodland WIN32 MACOSX_BUNDLE src/main.c)
target_link_libraries(rodland PRIVATE SDL3::SDL3-static)
if(APPLE)
  set_target_properties(rodland PROPERTIES OUTPUT_NAME Rod-Land
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/src/Info.plist.in)
endif()

enable_testing()
add_executable(test_smoke tests/test_smoke.c)
add_test(NAME smoke COMMAND test_smoke)
