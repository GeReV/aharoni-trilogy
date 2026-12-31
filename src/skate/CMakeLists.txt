# The Skateboard Kid. C files are named from the project's root, except in GLOB.
file(GLOB skate_sources CONFIGURE_DEPENDS render/*.c game/*.c extract/*.c)
add_library(skate_game STATIC ${skate_sources})
target_link_libraries(skate_game PUBLIC games_common)
games_set_warnings(skate_game)

games_add_test(skate_test_colors skate_game tests/skate/c/test_colors.c)
games_add_test(skate_test_extract skate_game tests/skate/c/test_extract.c src/host/files.c)

# For the Python tests.
games_add_executable(skate_dump_tool skate_game tests/skate/c/dump_tool.c src/host/files.c)

games_add_test(skate_test_render skate_game tests/skate/c/test_render.c)
games_add_test(skate_test_picture skate_game tests/skate/c/test_picture.c)
games_add_test(skate_test_sprite_table skate_game tests/skate/c/test_sprite_table.c)

if(Python3_Interpreter_FOUND)
  add_test(NAME skate_make_fixtures COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/skate/tools/make_fixture.py ${CMAKE_CURRENT_BINARY_DIR}/fixtures)
  set_tests_properties(skate_make_fixtures PROPERTIES FIXTURES_SETUP skate_asset_fixtures)
  games_add_test(skate_test_assets skate_game tests/skate/c/test_assets.c)
  set_tests_properties(skate_test_assets PROPERTIES FIXTURES_REQUIRED skate_asset_fixtures)
  games_add_test(skate_test_viewer skate_game tests/skate/c/test_viewer.c src/skate/viewer/viewer.c
    src/host/headless/host_headless.c)
  set_tests_properties(skate_test_viewer PROPERTIES FIXTURES_REQUIRED skate_asset_fixtures)
endif()

games_add_program(skate_view skate_game src/skate/viewer/main.c src/skate/viewer/viewer.c src/skate/app/find_assets.c
  src/skate/app/extract_command.c)
games_add_music_program(skate skate_game src/skate/app/main.c src/skate/app/find_assets.c src/skate/app/extract_command.c)

games_add_test(skate_test_game_core skate_game tests/skate/c/test_game_core.c src/host/headless/host_headless.c)
games_add_test(skate_test_hud skate_game tests/skate/c/test_hud.c src/host/headless/host_headless.c)

games_add_executable(skate_test_sound skate_game tests/skate/c/test_sound.c
  src/host/headless/host_headless.c)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/sound_files)
add_test(NAME skate_test_sound COMMAND skate_test_sound ${CMAKE_CURRENT_BINARY_DIR}/sound_files)

games_add_executable(skate_test_scores skate_game tests/skate/c/test_scores.c)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/score_files)
add_test(NAME skate_test_scores COMMAND skate_test_scores ${CMAKE_CURRENT_BINARY_DIR}/score_files)
games_add_executable(skate_trace_main skate_game tests/skate/c/trace_main.c src/host/headless/host_headless.c)
games_add_executable(skate_reach_tool skate_game tests/skate/c/reach_tool.c src/host/files.c
  src/host/headless/host_headless.c)
games_add_test(skate_test_ahead skate_game tests/skate/c/test_ahead.c src/host/headless/host_headless.c)
games_add_test(skate_test_motion skate_game tests/skate/c/test_motion.c src/host/headless/host_headless.c)
games_add_test(skate_test_quick skate_game tests/skate/c/test_quick.c src/host/headless/host_headless.c)
games_add_test(skate_test_wait skate_game tests/skate/c/test_wait.c src/host/headless/host_headless.c)
games_add_executable(skate_sound_tool skate_game tests/skate/c/sound_tool.c tests/common/recording.c src/host/chips.c
  src/host/headless/host_headless.c)
target_link_libraries(skate_sound_tool PRIVATE games_emu8950)
