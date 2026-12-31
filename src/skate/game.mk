# The Skateboard Kid's part of the Makefile, which includes this. Paths start at the project's root.
#   make skate-assets   extract the game's files into build/assets/skate (assets/ is Super Kof's)
#   make skate-view     look at the levels and sprites
SKATE_DECOMP ?= ../skate-decomp
export SKATE_DECOMP
# The folder with DATA1.RSC to DATA3.RSC, SONG.MBK and SPEAKER.MUS.
SKATE_DATA ?= $(SKATE_DECOMP)/orig
export SKATE_DATA
GAME_SETTINGS += SKATE_DECOMP SKATE_DATA

SKATE_ASSETS := build/assets/skate
SKATE_DOS_DIR := $(DOS)/skate
SKATE_DOS_GAME := $(call dos_objects,$(wildcard src/skate/render/*.c src/skate/game/*.c src/skate/extract/*.c))
SKATE_DOS_APP := $(call dos_objects,src/skate/app/find_assets.c src/skate/app/extract_command.c)
SKATE_DOS_VIEWER := $(call dos_objects,$(wildcard src/skate/viewer/*.c))
SKATE_DOS_MAIN := $(call dos_objects,src/skate/app/main.c)
SKATE_DOS_TRACE := $(call dos_objects,src/host/headless/host_headless.c tests/skate/c/trace_main.c)

# The timer interrupt runs these: see the host's flags in the Makefile.
$(DOS)/obj/src/skate/game/sound.obj $(DOS)/obj/src/skate/game/driver.obj: EXTRA_FLAGS := -s -zu

.PHONY: skate-test skate-test-asan skate-assets skate-view skate-dos skate-dos-check skate-dos-test skate-dos-dist

skate-test: build
	ctest --test-dir build --output-on-failure -R '^skate_'
	$(PYTEST) tests/skate/tools -q -p no:cacheprovider

skate-test-asan: build-asan
	GAMES_BUILD="$(CURDIR)/build/asan" $(PYTEST) tests/skate/tools -q -p no:cacheprovider

skate-assets: build
	mkdir -p build/assets
	build/skate_view --extract "$(SKATE_DATA)" --assets $(SKATE_ASSETS)

# Extracts first if there is no art yet, and keeps what is there: it may be edited.
skate-view: build
	@[ -f $(SKATE_ASSETS)/manifest.jsn ] || $(MAKE) skate-assets
	build/skate_view --assets $(SKATE_ASSETS)

skate-dos: $(SKATE_DOS_DIR)/skview.exe $(SKATE_DOS_DIR)/skate.exe

dos-test-programs: $(SKATE_DOS_DIR)/trace.exe

skate-dos-check: $(SKATE_DOS_GAME) $(SKATE_DOS_APP) $(SKATE_DOS_VIEWER) $(SKATE_DOS_MAIN)

skate-dos-test: build $(SKATE_DOS_DIR)/skview.exe $(SKATE_DOS_DIR)/skate.exe $(SKATE_DOS_DIR)/trace.exe $(DOS_TOOLS)
	SKATE_DOS="$(CURDIR)/$(SKATE_DOS_DIR)" $(PYTEST) tests/skate/tools/test_dos.py -q -s \
		-p no:cacheprovider

# A folder for the program, to copy to a DOS PC or to play from DOSBox. The game extracts its art there from the files a
# player puts beside it. That art, and the high scores, stay: pass on skate.exe alone.
skate-dos-dist: $(SKATE_DOS_DIR)/skate.exe
	mkdir -p build/skate-dos
	cp $(SKATE_DOS_DIR)/skate.exe build/skate-dos/

$(SKATE_DOS_DIR)/skview.exe: $(DOS_COMMON) $(SKATE_DOS_GAME) $(SKATE_DOS_APP) $(SKATE_DOS_VIEWER) $(DOS_FILES) $(DOS_HOST) $(DOS_DRIVER)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)

$(SKATE_DOS_DIR)/skate.exe: $(DOS_COMMON) $(SKATE_DOS_GAME) $(SKATE_DOS_APP) $(SKATE_DOS_MAIN) $(DOS_FILES) $(DOS_HOST) $(DOS_DRIVER)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)

$(SKATE_DOS_DIR)/trace.exe: $(DOS_COMMON) $(SKATE_DOS_GAME) $(SKATE_DOS_TRACE) $(DOS_FILES) $(DOS_ADLIB)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)
