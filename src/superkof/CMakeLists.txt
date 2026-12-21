# Super Kof. C files are named from the project's root, except in GLOB.
file(GLOB superkof_sources CONFIGURE_DEPENDS render/*.c game/*.c extract/*.c)
add_library(superkof_game STATIC ${superkof_sources})
target_link_libraries(superkof_game PUBLIC games_common)
games_set_warnings(superkof_game)

games_add_program(superkof superkof_game src/superkof/app/main.c src/superkof/app/find_assets.c)
games_add_program(superkof_view superkof_game src/superkof/viewer/main.c src/superkof/app/find_assets.c)

games_add_test(superkof_test_tone_player superkof_game tests/superkof/c/test_tone_player.c src/host/dos/tone_player.c)
games_add_test(superkof_test_tunes superkof_game tests/superkof/c/test_tunes.c)
games_add_test(superkof_test_sound superkof_game tests/superkof/c/test_sound.c src/host/headless/host_headless.c)
games_add_test(superkof_test_render superkof_game tests/superkof/c/test_render.c)
games_add_test(superkof_test_scene superkof_game tests/superkof/c/test_scene.c)
games_add_test(superkof_test_game_core superkof_game tests/superkof/c/test_game_core.c)
games_add_test(superkof_test_hud superkof_game tests/superkof/c/test_hud.c)
games_add_test(superkof_test_extract superkof_game tests/superkof/c/test_extract.c src/host/files.c)
games_add_test(superkof_test_scores superkof_game tests/superkof/c/test_scores.c)
games_add_test(superkof_test_ahead superkof_game tests/superkof/c/test_ahead.c src/host/headless/host_headless.c)
games_add_test(superkof_test_pacer superkof_game tests/superkof/c/test_pacer.c)
games_add_test(superkof_test_motion superkof_game tests/superkof/c/test_motion.c src/host/headless/host_headless.c)
games_add_test(superkof_test_notice superkof_game tests/superkof/c/test_notice.c src/host/headless/host_headless.c)
games_add_test(superkof_test_title superkof_game tests/superkof/c/test_title.c src/host/headless/host_headless.c)
games_add_test(superkof_test_quick superkof_game tests/superkof/c/test_quick.c src/host/headless/host_headless.c)
games_add_test(superkof_test_wait superkof_game tests/superkof/c/test_wait.c src/host/headless/host_headless.c)

if(Python3_Interpreter_FOUND)
  add_test(NAME superkof_make_fixtures COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/superkof/tools/make_fixture.py ${CMAKE_CURRENT_BINARY_DIR}/fixtures)
  set_tests_properties(superkof_make_fixtures PROPERTIES FIXTURES_SETUP superkof_asset_fixtures)
  games_add_test(superkof_test_assets superkof_game tests/superkof/c/test_assets.c)
  set_tests_properties(superkof_test_assets PROPERTIES FIXTURES_REQUIRED superkof_asset_fixtures)
else()
  message(WARNING "Python 3.11 not found: the asset loader tests are left out")
endif()

# For the Python tests.
games_add_executable(superkof_dump_tool superkof_game tests/superkof/c/dump_tool.c)
games_add_executable(superkof_sound_tool superkof_game tests/superkof/c/sound_tool.c src/host/speaker.c)
games_add_executable(superkof_trace_main superkof_game tests/superkof/c/trace_main.c
  src/host/headless/host_headless.c)
