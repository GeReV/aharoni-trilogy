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

file(GLOB common_sources CONFIGURE_DEPENDS src/common/*.c)
add_library(games_common STATIC ${common_sources})
# src for the code itself, the root for third_party/ and tests/
target_include_directories(games_common PUBLIC ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR})
target_link_libraries(games_common PUBLIC games_third_party)
games_set_warnings(games_common)

file(GLOB superkof_sources CONFIGURE_DEPENDS src/render/*.c src/game/*.c src/extract/*.c)
add_library(superkof_game STATIC ${superkof_sources})
target_link_libraries(superkof_game PUBLIC games_common)
games_set_warnings(superkof_game)

enable_testing()

# A test program linked with a library. It runs in the build folder of the CMakeLists.txt that adds it.
function(games_add_test name library)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE ${library})
  games_set_warnings(${name})
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endfunction()

games_add_test(test_speaker games_common tests/common/test_speaker.c src/host/speaker.c)
games_add_test(test_key_decoder games_common tests/common/test_key_decoder.c src/host/dos/key_decoder.c)
games_add_test(test_tone_player superkof_game tests/c/test_tone_player.c src/host/dos/tone_player.c)
games_add_test(test_tunes superkof_game tests/c/test_tunes.c)
games_add_test(test_sound superkof_game tests/c/test_sound.c src/host/headless/host_headless.c)
games_add_test(test_palette games_common tests/common/test_palette.c)
games_add_test(test_render superkof_game tests/c/test_render.c)
games_add_test(test_scene superkof_game tests/c/test_scene.c)
games_add_test(test_game_core superkof_game tests/c/test_game_core.c)
games_add_test(test_hud superkof_game tests/c/test_hud.c)
games_add_test(test_sha256 games_common tests/common/test_sha256.c)
games_add_test(test_files games_common tests/common/test_files.c src/host/files.c)
games_add_test(test_extract superkof_game tests/c/test_extract.c src/host/files.c)
games_add_test(test_scores superkof_game tests/c/test_scores.c)
games_add_test(test_ahead superkof_game tests/c/test_ahead.c src/host/headless/host_headless.c)
games_add_test(test_pacer superkof_game tests/c/test_pacer.c)
games_add_test(test_motion superkof_game tests/c/test_motion.c src/host/headless/host_headless.c)
games_add_test(test_notice superkof_game tests/c/test_notice.c src/host/headless/host_headless.c)
games_add_test(test_title superkof_game tests/c/test_title.c src/host/headless/host_headless.c)
games_add_test(test_quick superkof_game tests/c/test_quick.c src/host/headless/host_headless.c)
games_add_test(test_wait superkof_game tests/c/test_wait.c src/host/headless/host_headless.c)

# The loader tests use small asset folders written by a Python script; without Python they are left out.
find_package(Python3 3.11 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME make_fixtures
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/tools/make_fixture.py ${CMAKE_BINARY_DIR}/fixtures)
  set_tests_properties(make_fixtures PROPERTIES FIXTURES_SETUP asset_fixtures)
  games_add_test(test_assets superkof_game tests/c/test_assets.c)
  set_tests_properties(test_assets PROPERTIES FIXTURES_REQUIRED asset_fixtures)
else()
  message(WARNING "Python 3.11 not found: the asset loader tests are left out")
endif()

add_executable(dump_tool tests/c/dump_tool.c)
target_link_libraries(dump_tool PRIVATE superkof_game)
games_set_warnings(dump_tool)

add_executable(sound_tool tests/c/sound_tool.c src/host/speaker.c)
target_link_libraries(sound_tool PRIVATE superkof_game)
games_set_warnings(sound_tool)

add_executable(trace_main tests/c/trace_main.c src/host/headless/host_headless.c)
target_link_libraries(trace_main PRIVATE superkof_game)
games_set_warnings(trace_main)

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

games_add_test(test_scan_codes games_common tests/common/test_scan_codes.c src/host/sdl/scan_codes.c)
target_link_libraries(test_scan_codes PRIVATE SDL3::SDL3)

function(games_add_program name main_file)
  add_executable(${name} ${main_file} src/app/find_assets.c src/host/files.c src/host/sdl/host_sdl.c
    src/host/sdl/sound_sdl.c src/host/sdl/scan_codes.c src/host/speaker.c)
  target_compile_definitions(${name} PRIVATE HOST_USE_SDL_MAIN)
  target_link_libraries(${name} PRIVATE superkof_game SDL3::SDL3)
  games_set_warnings(${name})
endfunction()

games_add_program(superkof src/app/main.c)
games_add_program(superkof_view src/viewer/main.c)
