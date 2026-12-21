# The Skateboard Kid. C files are named from the project's root, except in GLOB.
file(GLOB skate_sources CONFIGURE_DEPENDS render/*.c extract/*.c)
add_library(skate_game STATIC ${skate_sources})
target_link_libraries(skate_game PUBLIC games_common)
games_set_warnings(skate_game)

games_add_test(skate_test_colors skate_game tests/skate/c/test_colors.c)
games_add_test(skate_test_extract skate_game tests/skate/c/test_extract.c src/host/files.c)

# For the Python tests.
games_add_executable(skate_dump_tool skate_game tests/skate/c/dump_tool.c src/host/files.c)
