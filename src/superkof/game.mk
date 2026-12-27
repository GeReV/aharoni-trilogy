# Super Kof's part of the Makefile, which includes this. Paths start at the project's root.
#   make superkof-assets   extract MONKEY.RSC into assets/ (the game also does it by itself)
# superkof-dos-test plays all key scripts with SUPERKOF_ALL_DOS=1, else a few.
SUPERKOF_RSC ?= orig/MONKEY.RSC
export SUPERKOF_RSC
SUPERKOF_DECOMP ?= ../superkof-decomp
export SUPERKOF_DECOMP
GAME_SETTINGS += SUPERKOF_RSC SUPERKOF_DECOMP

SUPERKOF_DOS_DIR := $(DOS)/superkof
SUPERKOF_DOS_GAME := $(call dos_objects,$(wildcard src/superkof/render/*.c src/superkof/game/*.c))
SUPERKOF_DOS_APP := $(call dos_objects,$(wildcard src/superkof/app/*.c src/superkof/extract/*.c))
SUPERKOF_DOS_TRACE := $(call dos_objects,src/host/headless/host_headless.c tests/superkof/c/trace_main.c)

.PHONY: superkof-test superkof-test-asan superkof-assets superkof-dos superkof-dos-check superkof-dos-test
.PHONY: superkof-dos-dist

superkof-test: build
	ctest --test-dir build --output-on-failure -R '^superkof_'
	$(PYTEST) tests/superkof/tools -q -p no:cacheprovider

superkof-test-asan: build-asan
	GAMES_BUILD="$(CURDIR)/build/asan" $(PYTEST) tests/superkof/tools/test_traces.py -q \
		-p no:cacheprovider

superkof-assets: build
	build/superkof --extract "$(SUPERKOF_RSC)" --assets assets

superkof-dos: $(SUPERKOF_DOS_DIR)/superkof.exe

dos-test-programs: $(SUPERKOF_DOS_DIR)/trace.exe

superkof-dos-check: $(SUPERKOF_DOS_GAME) $(SUPERKOF_DOS_APP)

superkof-dos-test: build $(SUPERKOF_DOS_DIR)/superkof.exe $(SUPERKOF_DOS_DIR)/trace.exe $(DOS_TOOLS)
	SUPERKOF_DOS="$(CURDIR)/$(SUPERKOF_DOS_DIR)" $(PYTEST) tests/superkof/tools/test_dos.py -q \
		-p no:cacheprovider

# A folder to copy to a DOS PC or to play from DOSBox. make puts only the program there; the game extracts its art
# there from the MONKEY.RSC a player puts beside it. That art, and the high scores, stay: pass on superkof.exe alone.
superkof-dos-dist: $(SUPERKOF_DOS_DIR)/superkof.exe
	mkdir -p build/superkof-dos
	cp $(SUPERKOF_DOS_DIR)/superkof.exe build/superkof-dos/

$(SUPERKOF_DOS_DIR)/superkof.exe: $(DOS_COMMON) $(SUPERKOF_DOS_GAME) $(SUPERKOF_DOS_APP) $(DOS_FILES) $(DOS_HOST)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)

$(SUPERKOF_DOS_DIR)/trace.exe: $(DOS_COMMON) $(SUPERKOF_DOS_GAME) $(SUPERKOF_DOS_TRACE) $(DOS_FILES)
	@mkdir -p $(@D)
	@echo "wlink $@"
	@$(DOS_LINK)
