cmake_minimum_required(VERSION 3.16)
project(aharoni_games C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
# For clang-tidy: make lint reads build/compile_commands.json.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Keep assert in every build: it guards the renderer against bad page numbers and scroll positions.
foreach(config RELEASE RELWITHDEBINFO MINSIZEREL)
  string(REGEX REPLACE "[-/]DNDEBUG" "" CMAKE_C_FLAGS_${config} "${CMAKE_C_FLAGS_${config}}")
endforeach()

option(GAMES_SANITIZE "Build with the address and undefined-behaviour sanitizers" OFF)
if(GAMES_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
  add_link_options(-fsanitize=address,undefined)
endif()

# Warnings are errors in project code only, never in third_party.
function(games_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
    if(CMAKE_C_COMPILER_ID STREQUAL GNU)
      # Messages are cut to fit their buffer on purpose.
      target_compile_options(${target} PRIVATE -Wno-format-truncation)
    endif()
  endif()
endfunction()

add_library(games_third_party STATIC third_party/stb/stb_image.c third_party/stb/stb_image_write.c
  third_party/cjson/cJSON.c)
if(MSVC)
  target_compile_definitions(games_third_party PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_link_libraries(games_third_party PUBLIC m)
endif()

# Apart from the others: only a game with music for the AdLib links it.
add_library(games_emu8950 STATIC third_party/emu8950/emu8950.c third_party/emu8950/emuadpcm.c)
if(MSVC)
  target_compile_definitions(games_emu8950 PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_link_libraries(games_emu8950 PUBLIC m)
  if(GAMES_SANITIZE)
    target_compile_options(games_emu8950 PRIVATE -fno-sanitize=shift) # it shifts negative numbers to the left
  endif()
endif()

file(GLOB common_sources CONFIGURE_DEPENDS src/common/*.c)
add_library(games_common STATIC ${common_sources})
# src for the code itself, the root for third_party/ and tests/
target_include_directories(games_common PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR})
target_link_libraries(games_common PUBLIC games_third_party)
games_set_warnings(games_common)

# A program from C files, which are named from the project's root in every CMakeLists.txt.
function(games_add_executable name library)
  set(sources ${ARGN})
  list(TRANSFORM sources PREPEND ${CMAKE_SOURCE_DIR}/)
  add_executable(${name} ${sources})
  target_link_libraries(${name} PRIVATE ${library})
  games_set_warnings(${name})
endfunction()

enable_testing()

# A test program. It runs in the build folder of the CMakeLists.txt that adds it, so games do not share its files.
function(games_add_test name library)
  games_add_executable(${name} ${library} ${ARGN})
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endfunction()

# SDL3: the installed one if there is one, else built from source and linked statically.
find_package(SDL3 3.2 CONFIG QUIET)
if(NOT SDL3_FOUND)
  message(STATUS "SDL3 not installed: downloading it")
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  # X11 extras the game has no use for; without their headers SDL would refuse to configure.
  set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "" FORCE)
  set(SDL_X11_XTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.22
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL3)
endif()

# A program with a window: the C files, the SDL host and the folder functions.
function(games_add_program name library)
  games_add_executable(${name} ${library} ${ARGN} src/host/files.c src/host/speaker.c src/host/sdl/host_sdl.c
    src/host/sdl/picture_sdl.c src/host/sdl/mouse_sdl.c src/host/sdl/scaling.c src/host/sdl/window_keys.c
    src/host/sdl/sound_sdl.c
    src/host/sdl/scan_codes.c)
  target_compile_definitions(${name} PRIVATE HOST_USE_SDL_MAIN)
  target_link_libraries(${name} PRIVATE SDL3::SDL3)
endfunction()

# The same with its own sound driver (host.h).
function(games_add_music_program name library)
  games_add_program(${name} ${library} ${ARGN} src/host/chips.c src/host/sdl/driver_sdl.c)
  target_link_libraries(${name} PRIVATE games_emu8950)
endfunction()

games_add_test(test_speaker games_common tests/common/test_speaker.c src/host/speaker.c)
games_add_test(test_adlib games_common tests/common/test_adlib.c)
games_add_test(test_chips games_common tests/common/test_chips.c src/host/chips.c)
target_link_libraries(test_chips PRIVATE games_emu8950)
games_add_test(test_driver_sdl games_common tests/common/test_driver_sdl.c src/host/chips.c src/host/sdl/driver_sdl.c)
target_link_libraries(test_driver_sdl PRIVATE games_emu8950 SDL3::SDL3)
games_add_test(test_key_decoder games_common tests/common/test_key_decoder.c src/host/dos/key_decoder.c)
games_add_test(test_mouse_events games_common tests/common/test_mouse_events.c src/host/dos/mouse_events.c)
games_add_test(test_picture_size games_common tests/common/test_picture_size.c src/host/headless/host_headless.c)
games_add_test(test_palette games_common tests/common/test_palette.c)
games_add_test(test_sha256 games_common tests/common/test_sha256.c)
games_add_test(test_random games_common tests/common/test_random.c)
games_add_test(test_pacer games_common tests/common/test_pacer.c)
games_add_test(test_notice games_common tests/common/test_notice.c)
games_add_test(test_files games_common tests/common/test_files.c src/host/files.c)
games_add_test(test_folder_swap games_common tests/common/test_folder_swap.c src/host/files.c)
games_add_test(test_manifest games_common tests/common/test_manifest.c)
games_add_test(test_art_folder games_common tests/common/test_art_folder.c src/host/files.c)
games_add_test(test_known_files games_common tests/common/test_known_files.c src/host/files.c)
games_add_test(test_art_writer games_common tests/common/test_art_writer.c src/host/files.c)
games_add_test(test_scan_codes games_common tests/common/test_scan_codes.c src/host/sdl/scan_codes.c)
target_link_libraries(test_scan_codes PRIVATE SDL3::SDL3)
games_add_test(test_scaling games_common tests/common/test_scaling.c src/host/sdl/scaling.c)
games_add_test(test_picture_sdl games_common tests/common/test_picture_sdl.c src/host/sdl/picture_sdl.c
  src/host/sdl/scaling.c)
target_link_libraries(test_picture_sdl PRIVATE SDL3::SDL3)
games_add_test(test_window_keys games_common tests/common/test_window_keys.c src/host/sdl/window_keys.c
  src/host/sdl/scan_codes.c)
target_link_libraries(test_window_keys PRIVATE SDL3::SDL3)
games_add_test(test_host_sdl games_common tests/common/test_host_sdl.c src/host/sdl/host_sdl.c src/host/sdl/picture_sdl.c
  src/host/sdl/scaling.c src/host/sdl/window_keys.c src/host/sdl/scan_codes.c src/host/sdl/sound_sdl.c src/host/sdl/mouse_sdl.c
  src/host/speaker.c)
target_link_libraries(test_host_sdl PRIVATE SDL3::SDL3)

games_add_test(test_mouse_sdl games_common tests/common/test_mouse_sdl.c src/host/sdl/mouse_sdl.c
  src/host/sdl/scaling.c)
target_link_libraries(test_mouse_sdl PRIVATE SDL3::SDL3)
games_add_test(test_headless_mouse games_common tests/common/test_headless_mouse.c
  src/host/headless/host_headless.c)

# Some tests load files that a Python script wrote; without Python they are left out.
find_package(Python3 3.11 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME make_png_fixtures COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/common/make_png_fixtures.py
    ${CMAKE_CURRENT_BINARY_DIR}/png_fixtures)
  set_tests_properties(make_png_fixtures PROPERTIES FIXTURES_SETUP png_fixtures)
  games_add_test(test_indexed_png games_common tests/common/test_indexed_png.c)
  set_tests_properties(test_indexed_png PROPERTIES FIXTURES_REQUIRED png_fixtures)
endif()

# The games.
add_subdirectory(src/superkof)
add_subdirectory(src/skate)
add_subdirectory(src/isle)
