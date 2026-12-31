# Dragon Isles' part of the Makefile, which includes this. Paths start at the project's root.
#   make isle-assets   extract the game's files into build/assets/isle (assets/ is Super Kof's)
#   make isle-view     look at the islands and pictures
# isle-dos-test plays all scripts with ISLE_ALL_DOS=1, else a few.
ISLE_DECOMP ?= ../dragonisles-decomp
export ISLE_DECOMP
# The folder with IMAGES.RSC, IMAGE2.RSC, EARTH.RSC, TERA.RSC, GSMALL.FNT and MUSIC.MBK.
ISLE_DATA ?= $(ISLE_DECOMP)/orig/released
export ISLE_DATA
GAME_SETTINGS += ISLE_DECOMP ISLE_DATA

ISLE_ASSETS := build/assets/isle
ISLE_DOS_DIR := $(DOS)/isle
ISLE_DOS_GAME := $(call dos_objects,$(wildcard src/isle/render/*.c src/isle/extract/*.c src/isle/game/*.c))
ISLE_DOS_APP := $(call dos_objects,src/isle/app/find_assets.c src/isle/app/extract_command.c)
ISLE_DOS_VIEWER := $(call dos_objects,$(wildcard src/isle/viewer/*.c))
ISLE_DOS_MAIN := $(call dos_objects,src/isle/app/main.c)
ISLE_DOS_TRACE := $(call dos_objects,src/host/headless/host_headless.c tests/isle/c/trace_main.c \
	tests/isle/c/trace_record.c)

.PHONY: isle-test isle-test-asan isle-assets isle-view isle-dos isle-dos-check isle-dos-test isle-dos-dist

isle-test: build
	ctest --test-dir build --output-on-failure -R '^isle_'
	$(PYTEST) tests/isle/tools -q -p no:cacheprovider

isle-test-asan: build-asan
	GAMES_BUILD="$(CURDIR)/build/asan" $(PYTEST) tests/isle/tools -q -p no:cacheprovider

isle-assets: build
	mkdir -p build/assets
	build/isle_view --extract "$(ISLE_DATA)" --assets $(ISLE_ASSETS)

# Extracts first if there is no art yet, and keeps what is there: it may be edited.
isle-view: build
	@[ -f $(ISLE_ASSETS)/manifest.jsn ] || $(MAKE) isle-assets
	build/isle_view --assets $(ISLE_ASSETS)

# The timer interrupt runs it.
$(DOS)/obj/src/isle/game/driver.obj: EXTRA_FLAGS := -s -zu

isle-dos: $(ISLE_DOS_DIR)/isleview.exe $(ISLE_DOS_DIR)/isle.exe

dos-test-programs: $(ISLE_DOS_DIR)/trace.exe

# Links the game too: that finds what the DOS host lacks.
isle-dos-check: $(ISLE_DOS_VIEWER) $(ISLE_DOS_DIR)/isle.exe

isle-dos-test: build $(ISLE_DOS_DIR)/isleview.exe $(ISLE_DOS_DIR)/isle.exe $(ISLE_DOS_DIR)/trace.exe $(DOS_TOOLS)
	ISLE_DOS="$(CURDIR)/$(ISLE_DOS_DIR)" $(PYTEST) tests/isle/tools/test_dos.py -q -s -p no:cacheprovider

isle-dos-dist: $(ISLE_DOS_DIR)/isle.exe
	mkdir -p build/isle-dos
	cp $(ISLE_DOS_DIR)/isle.exe build/isle-dos/

$(ISLE_DOS_DIR)/isleview.exe: $(DOS_COMMON) $(ISLE_DOS_GAME) $(ISLE_DOS_APP) $(ISLE_DOS_VIEWER) $(DOS_FILES) $(DOS_HOST) $(DOS_DRIVER)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)

$(ISLE_DOS_DIR)/isle.exe: $(DOS_COMMON) $(ISLE_DOS_GAME) $(ISLE_DOS_APP) $(ISLE_DOS_MAIN) $(DOS_FILES) $(DOS_HOST) $(DOS_DRIVER)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)

$(ISLE_DOS_DIR)/trace.exe: $(DOS_COMMON) $(ISLE_DOS_GAME) $(ISLE_DOS_TRACE) $(DOS_FILES) $(DOS_ADLIB)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)
