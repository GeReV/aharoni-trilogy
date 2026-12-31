# Dragon Isles. C files are named from the project's root, except in GLOB.
file(GLOB isle_sources CONFIGURE_DEPENDS render/*.c extract/*.c game/*.c)
add_library(isle_game STATIC ${isle_sources})
target_link_libraries(isle_game PUBLIC games_common)
games_set_warnings(isle_game)

games_add_test(isle_test_colors isle_game tests/isle/c/test_colors.c)
games_add_test(isle_test_songs isle_game tests/isle/c/test_songs.c)
games_add_test(isle_test_extract isle_game tests/isle/c/test_extract.c src/host/files.c)

# For the Python tests.
games_add_executable(isle_dump_tool isle_game tests/isle/c/dump_tool.c src/host/files.c)
games_add_executable(isle_dump_tables isle_game tests/isle/c/dump_tables.c)

# Plays a trace script, for the Python tests.
games_add_executable(isle_trace_main isle_game tests/isle/c/trace_main.c tests/isle/c/trace_record.c src/host/files.c
  src/host/headless/host_headless.c)

# With a host for each, as the game quits and waits through it.
foreach(name keys mouse land object_table references sound wait choice window input view ahead pointer motion pick scenes
    repairs driver)
  games_add_test(isle_test_${name} isle_game tests/isle/c/test_${name}.c src/host/headless/host_headless.c)
endforeach()

games_add_executable(isle_test_scores isle_game tests/isle/c/test_scores.c src/host/headless/host_headless.c)
add_test(NAME isle_test_scores COMMAND isle_test_scores ${CMAKE_CURRENT_BINARY_DIR})

games_add_executable(isle_test_saves isle_game tests/isle/c/test_saves.c src/host/files.c
  src/host/headless/host_headless.c)
add_test(NAME isle_test_saves COMMAND isle_test_saves ${CMAKE_CURRENT_BINARY_DIR}/isle_test_saves.dir)

games_add_executable(isle_test_results isle_game tests/isle/c/test_results.c src/host/files.c
  src/host/headless/host_headless.c)
add_test(NAME isle_test_results COMMAND isle_test_results ${CMAKE_CURRENT_BINARY_DIR}/isle_test_results.dir)

games_add_executable(isle_sound_tool isle_game tests/isle/c/sound_tool.c tests/common/recording.c src/host/chips.c
  src/host/headless/host_headless.c)
target_link_libraries(isle_sound_tool PRIVATE games_emu8950)

games_add_test(isle_test_render isle_game tests/isle/c/test_render.c)
games_add_test(isle_test_objects isle_game tests/isle/c/test_objects.c)

if(Python3_Interpreter_FOUND)
  add_test(NAME isle_make_fixtures COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_SOURCE_DIR}/tests/isle/tools/make_fixture.py ${CMAKE_CURRENT_BINARY_DIR}/fixtures)
  set_tests_properties(isle_make_fixtures PROPERTIES FIXTURES_SETUP isle_asset_fixtures)
  games_add_test(isle_test_assets isle_game tests/isle/c/test_assets.c)
  set_tests_properties(isle_test_assets PROPERTIES FIXTURES_REQUIRED isle_asset_fixtures)
  games_add_test(isle_test_images isle_game tests/isle/c/test_images.c)
  set_tests_properties(isle_test_images PROPERTIES FIXTURES_REQUIRED isle_asset_fixtures)
  games_add_executable(isle_test_new_game isle_game tests/isle/c/test_new_game.c src/host/files.c
    src/host/headless/host_headless.c)
  add_test(NAME isle_test_new_game COMMAND isle_test_new_game ${CMAKE_CURRENT_BINARY_DIR}/isle_test_new_game.dir)
  set_tests_properties(isle_test_new_game PROPERTIES FIXTURES_REQUIRED isle_asset_fixtures)
  games_add_test(isle_test_viewer isle_game tests/isle/c/test_viewer.c src/isle/viewer/viewer.c
    src/host/headless/host_headless.c)
  set_tests_properties(isle_test_viewer PROPERTIES FIXTURES_REQUIRED isle_asset_fixtures)
endif()

games_add_program(isle_view isle_game src/isle/viewer/main.c src/isle/viewer/viewer.c src/isle/app/find_assets.c
  src/isle/app/extract_command.c)

games_add_music_program(isle isle_game src/isle/app/main.c src/isle/app/find_assets.c src/isle/app/extract_command.c)
