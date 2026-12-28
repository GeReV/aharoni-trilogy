# Dragon Isles' part of the Makefile, which includes this. Paths start at the project's root.
#   make isle-assets   extract the game's files into build/assets/isle (assets/ is Super Kof's)
#   make isle-view     look at the islands and pictures
ISLE_DECOMP ?= ../dragonisles-decomp
export ISLE_DECOMP
# The folder with IMAGES.RSC, IMAGE2.RSC, EARTH.RSC, TERA.RSC, GSMALL.FNT and MUSIC.MBK.
ISLE_DATA ?= $(ISLE_DECOMP)/orig/released
export ISLE_DATA
GAME_SETTINGS += ISLE_DECOMP ISLE_DATA

ISLE_ASSETS := build/assets/isle
ISLE_DOS_GAME := $(call dos_objects,$(wildcard src/isle/render/*.c src/isle/extract/*.c))

.PHONY: isle-test isle-test-asan isle-assets isle-view isle-dos isle-dos-check isle-dos-test isle-dos-dist

isle-test: build
	ctest --test-dir build --output-on-failure -R '^isle_'
	$(PYTEST) tests/isle/tools -q -p no:cacheprovider

isle-test-asan: build-asan
	GAMES_BUILD="$(CURDIR)/build/asan" $(PYTEST) tests/isle/tools -q -p no:cacheprovider

isle-assets: build
	mkdir -p build/assets
	build/isle_dump_tool extract "$(ISLE_DATA)" $(ISLE_ASSETS) --force

isle-dos:

isle-dos-check: $(ISLE_DOS_GAME)

# Nothing to run or to pass on yet: there is no game.
isle-dos-test:

isle-dos-dist:
