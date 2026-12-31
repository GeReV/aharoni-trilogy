# DOS games by Udi and Yuval Aharoni, in C. See README.md and BUILDING.md.
#   make build       native build of every game into build/
#   make test        all tests (those that need a game's own files skip without them)
#   make test-asan   the C tests and the key scripts under the address and undefined-behaviour sanitizers
#   make dos         the games for 32-bit DOS, in build/dos (needs Open Watcom)
#   make dos-dist    the same in build/GAME-dos, ready to copy; players add their game files
#   make dos-check   compile the shared code and the games with Open Watcom for 32-bit DOS
#   make dos-test    build for DOS and test that in DOSBox-X
#   make format      lay out our C files with clang-format (.clang-format)
#   make format-check  list the C files clang-format would change, and fail if there are any
#   make lint        check our C files with clang-tidy (.clang-tidy); reports only
# Each game has the targets GAME-test, GAME-test-asan, GAME-dos, GAME-dos-check, GAME-dos-test and GAME-dos-dist, in
# src/GAME/game.mk with its own settings. Settings can go into local.mk, which git ignores.
-include local.mk

GAMES := superkof skate isle

# One set of flags for checking and for the programs: -ox optimizes, -3r is for a 386.
WCC_FLAGS := -zq -bt=dos -za99 -ox -3r -i=src -i=.
DOS := build/dos
# $(call dos_objects,C FILES): their object files.
dos_objects = $(patsubst %.c,$(DOS)/obj/%.obj,$(1))
# What every game's DOS program is linked with.
DOS_COMMON := $(call dos_objects,$(filter-out src/common/adlib%.c,$(wildcard src/common/*.c third_party/cjson/*.c \
	third_party/stb/*.c)))
DOS_HOST := $(call dos_objects,$(filter-out src/host/dos/driver_dos.c,$(wildcard src/host/dos/*.c)))
# Only for games with their own sound driver.
DOS_ADLIB := $(call dos_objects,$(wildcard src/common/adlib*.c))
DOS_DRIVER := $(call dos_objects,src/host/dos/driver_dos.c) $(DOS_ADLIB)
DOS_FILES := $(call dos_objects,src/host/files.c)
DOS_TOOLS := $(DOS)/testhost.exe $(DOS)/testdrv.exe $(DOS)/typer.exe
DOS_HEADERS := $(wildcard src/*/*.h src/*/*/*.h third_party/*/*.h tests/common/dos/*.h)
WATCOM_ENV = WATCOM="$(WATCOM)" INCLUDE="$(WATCOM)/h" PATH="$$PATH:$(WATCOM)/binl64:$(WATCOM)/binw"
# The extender, DOS/32A, becomes part of the program.
DOS_LINK = $(WATCOM_ENV) wlink option quiet system dos32a option stack=64k name $@ file { $(filter %.obj,$^) }
# Our own C: everything under src, tests and tools. third_party is left as its authors wrote it.
C_SOURCES := $(shell find src tests tools -name '*.[ch]' | sort)
CLANG_FORMAT ?= clang-format
RUN_CLANG_TIDY ?= run-clang-tidy
# Faster, in 6 processes: make test PYTEST="uv run --with pytest --with pytest-xdist pytest -n 6"
PYTEST ?= uv run --with pytest pytest
empty :=
space := $(empty) $(empty)

.PHONY: build shared-test build-asan test test-asan dos dos-check dos-test dos-dist dos-watcom
.PHONY: format format-check lint clean settings dos-test-programs

build:
	cmake -S . -B build
	cmake --build build -j

# All but the games' tests, whose names start with the game's.
shared-test: build
	ctest --test-dir build --output-on-failure -E '^($(subst $(space),|,$(strip $(GAMES))))_'
	$(PYTEST) tests/common -q -p no:cacheprovider

build-asan:
	cmake -S . -B build/asan -DGAMES_SANITIZE=ON
	cmake --build build/asan -j
	ctest --test-dir build/asan --output-on-failure

test: shared-test $(GAMES:%=%-test)

test-asan: $(GAMES:%=%-test-asan)

dos: $(GAMES:%=%-dos)

dos-check: $(DOS_COMMON) $(DOS_HOST) $(DOS_DRIVER) $(DOS_FILES) $(GAMES:%=%-dos-check)

dos-test: $(GAMES:%=%-dos-test)

# What the DOS tests need beside the games.
dos-test-programs: $(DOS_TOOLS)

dos-dist: $(GAMES:%=%-dos-dist)

include $(GAMES:%=src/%/game.mk)

# For tools/check, which runs everything side by side.
settings:
	@echo "WATCOM=$(WATCOM)"
	@$(foreach name,$(GAME_SETTINGS),echo "$(name)=$($(name))";)

format:
	$(CLANG_FORMAT) -i $(C_SOURCES)

format-check:
	$(CLANG_FORMAT) --dry-run -Werror $(C_SOURCES)

# What the native build compiles: the DOS host and its tests are checked by make dos-check (Open Watcom) only.
lint: build
	$(RUN_CLANG_TIDY) -p build -quiet '^$(CURDIR)/(src|tests|tools)/'

dos-watcom:
	@if [ -z "$(WATCOM)" ]; then echo "set WATCOM to the Open Watcom directory (environment or local.mk)" >&2; exit 1; fi

# Warnings are errors, except in third_party.
$(DOS)/obj/third_party/%.obj: third_party/%.c $(DOS_HEADERS) Makefile | dos-watcom
	@mkdir -p $(@D)
	@echo "wcc386 $<"
	@$(WATCOM_ENV) wcc386 $(WCC_FLAGS) -fo=$@ $<

$(DOS)/obj/%.obj: %.c $(DOS_HEADERS) Makefile | dos-watcom
	@mkdir -p $(@D)
	@echo "wcc386 $<"
	@$(WATCOM_ENV) wcc386 $(WCC_FLAGS) $(EXTRA_FLAGS) -wx -we -fo=$@ $<

# The host may use what Open Watcom has for DOS. What runs in an interrupt finds some other stack: -s -zu.
$(DOS)/obj/src/host/dos/%.obj: EXTRA_FLAGS := -ze -s -zu
$(DOS_ADLIB): EXTRA_FLAGS := -s -zu
$(call dos_objects,$(addprefix src/host/dos/,host_dos.c mode_x.c mouse_dos.c mouse_events.c)): EXTRA_FLAGS := -ze
$(DOS)/obj/tests/common/dos/test_host.obj: EXTRA_FLAGS := -ze

$(DOS)/testhost.exe: $(DOS)/obj/tests/common/dos/test_host.obj $(DOS_HOST)
	@echo "wlink $@"
	@$(DOS_LINK)

$(DOS)/obj/tests/common/dos/test_driver.obj: EXTRA_FLAGS := -ze -s
$(DOS)/testdrv.exe: $(DOS)/obj/tests/common/dos/test_driver.obj $(DOS_HOST) $(DOS_DRIVER)
	@echo "wlink $@"
	@$(DOS_LINK)

$(DOS)/typer.exe: tests/common/dos/typer.c Makefile | dos-watcom
	@echo "wcc $<"
	@mkdir -p $(DOS)/obj/tests/common/dos
	@$(WATCOM_ENV) wcc -zq -bt=dos -ms -s -ox -wx -we -fo=$(DOS)/obj/tests/common/dos/typer.obj $<
	@$(WATCOM_ENV) wlink option quiet system dos name $@ file $(DOS)/obj/tests/common/dos/typer.obj

clean:
	rm -rf build
