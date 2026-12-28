# Dragon Isles. C files are named from the project's root, except in GLOB.
file(GLOB isle_sources CONFIGURE_DEPENDS render/*.c extract/*.c)
add_library(isle_game STATIC ${isle_sources})
target_link_libraries(isle_game PUBLIC games_common)
games_set_warnings(isle_game)

games_add_test(isle_test_colors isle_game tests/isle/c/test_colors.c)
games_add_test(isle_test_extract isle_game tests/isle/c/test_extract.c src/host/files.c)

# For the Python tests.
games_add_executable(isle_dump_tool isle_game tests/isle/c/dump_tool.c src/host/files.c)
