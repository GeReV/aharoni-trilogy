# The Skateboard Kid's part of the Makefile, which includes this. Paths start at the project's root.
SKATE_DECOMP ?= ../skate-decomp
export SKATE_DECOMP
# The folder with DATA1.RSC to DATA3.RSC, SONG.MBK and SPEAKER.MUS.
SKATE_DATA ?= $(SKATE_DECOMP)/orig
export SKATE_DATA

SKATE_DOS_OBJECTS := $(call dos_objects,$(wildcard src/skate/render/*.c src/skate/extract/*.c))

.PHONY: skate-test skate-test-asan skate-dos skate-dos-check skate-dos-test skate-dos-dist

skate-test: build
	ctest --test-dir build --output-on-failure -R '^skate_'

# build-asan runs the C tests.
skate-test-asan: build-asan

skate-dos: skate-dos-check

skate-dos-check: $(SKATE_DOS_OBJECTS)

# Nothing to run or to pass on until the DOS host shows 320x240.
skate-dos-test skate-dos-dist:
	@:
