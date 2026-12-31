# Building

Everything here builds all the games at once. `make` targets that start with a game's name, such as `superkof-test`,
do it for that game alone.

## Linux, Windows, macOS

You need CMake 3.16 or later and a C compiler. An installed SDL3 is used if there is one; otherwise CMake downloads
and builds it, which also needs git.

```sh
cmake -S . -B build
cmake --build build --config Release
```

The programs are then in `build/`, with Visual Studio in `build\Release\`.

| system | state |
|---|---|
| Linux, including WSL | built and tested |
| Windows | Visual Studio 2022 and its CMake; run the commands in a Developer PowerShell |
| macOS | should work, but nobody has tested it |

Use a separate build folder for each system: a `build/` made under WSL does not work for Windows.

## DOS

With [Open Watcom 2](https://github.com/open-watcom/open-watcom-v2) on Linux and GNU make:

```sh
make dos-dist WATCOM=/path/to/open-watcom     # each game alone: build/superkof-dos, skate-dos, isle-dos
```

## The art

Super Kof extracts its art from `MONKEY.RSC` by itself (see [its page](docs/superkof/README.md)). For the tests, and to
extract it into the project's `assets/` on purpose, put `MONKEY.RSC` into `orig/` and run `make superkof-assets`, which
runs `build/superkof --extract orig/MONKEY.RSC --assets assets`.

The Skateboard Kid can be played ([its page](docs/skate/README.md)). `make skate-assets` extracts its
art from the folder `SKATE_DATA`; then `build/skate --assets build/assets/skate` plays it, and `make skate-view` shows its
levels and sprites, extracting first if need be. In this project its art is in `build/assets/skate`, because
`assets/` is Super Kof's: `make clean` deletes it, edits and all. [Its art](docs/skate/ART.md) describes the files.
`build/skate_sound_tool build/assets/skate DIR` writes its songs and effects as WAV files into `DIR`. They are the
original's music, so they stay out of git too.

Dragon Isles can be played too ([its page](docs/isle/README.md)). `make isle-assets` extracts its art from the
folder `ISLE_DATA` into `build/assets/isle`; then `build/isle --assets build/assets/isle` plays it. `make isle-view`
shows its islands and pictures, extracting first if need be. [Its art](docs/isle/ART.md) describes the files.
`build/isle_sound_tool build/assets/isle DIR` writes its music and effects as WAV files, which stay out of git too.

## Tests

The tests need [uv](https://docs.astral.sh/uv/), or Python 3.11 or later with pytest.

```sh
tools/check       # build and test side by side, the fastest way; "tools/check all" adds the three below and make lint
make test         # everything; tests that need a game's files skip without them
make test-asan    # the C tests and the key scripts under sanitizers
make dos-check    # compile everything for DOS with Open Watcom
make dos-test     # run the DOS programs in DOSBox-X; all key scripts with SUPERKOF_ALL_DOS=1,
                  # SKATE_ALL_DOS=1 and ISLE_ALL_DOS=1
```

`local.mk`, which git ignores, can set `SUPERKOF_RSC` (the path of `MONKEY.RSC`), `WATCOM` (the Open Watcom folder)
and `SUPERKOF_DECOMP` (a checkout of [superkof-decomp](https://github.com/GeReV/superkof-decomp), by default
`superkof-decomp` beside this one). For The Skateboard Kid, `SKATE_DECOMP` is a checkout of its reconstruction, by default
`skate-decomp` beside this one, and `SKATE_DATA` the folder with the game's own files, by default `orig` in that checkout.
For Dragon Isles, `ISLE_DECOMP` is a checkout of its reconstruction, by default `dragonisles-decomp` beside this one, and
`ISLE_DATA` the folder with the game's own files, by default `orig/released` in that checkout. The tests of both compare
the C game's pictures with what the reconstruction's `scripts/rsc-dump` decodes.

Super Kof's trace tests compare the C game with the original, update by update. `tools/superkof/pascal_trace` plays a
key script from `tests/superkof/traces/` on a copy of the Pascal game in DOSBox-X, and `tools/superkof/trace_compare`
reports the first difference. They skip without `superkof-decomp` and its toolchain.

The Skateboard Kid's are the same: `tools/skate/pascal_trace` plays a script from `tests/skate/traces/` on an
instrumented copy of the reconstruction, compiled with the Turbo Pascal 6 and run in the DOSBox-X of `SKATE_DECOMP`'s
`toolchain/` (its `scripts/pasbuild` does the compiling), and `tools/skate/trace_compare` names the first variable,
pixel or sound-chip write that differs. The original's results are kept in `build/traces/skate/ref/`, by the script's
content, so only a new or changed script runs DOSBox-X. `tests/skate/traces/README.md` describes the scripts, and
`tests/skate/tools/test_trace_coverage.py` checks that together they reach every level, kind, weapon, item, hint and
sound. They skip without `skate-decomp`, its toolchain or the game's files.

Dragon Isles' work in the same way: `tools/isle/pascal_trace` and `tools/isle/trace_compare`, scripts in `tests/isle/traces/` with
a README, the original's results in `build/traces/isle/ref/`, and `tests/isle/tools/test_trace_coverage.py`.
`tools/isle/make_trace_script` writes long scripts of a made-up player; a good way to look for mistakes is to play some with
new seeds on both games. Both the calls of the sound unit and the writes to the sound chips are compared.

## Layout, and adding a game

| path | what |
|---|---|
| `src/host/`, `src/common/` | shared: the window, keys, sound, time and folders of each system; PNG, palette, SHA-256 |
| `src/GAME/` | one game's code, with its `CMakeLists.txt` and `game.mk` |
| `tests/common/`, `tests/GAME/`, `tools/GAME/`, `docs/GAME/` | the same split for the rest |

Shared code never includes a game's files, and no game includes another's; `tests/common/test_layout.py` checks both.

A new game needs its folders, `add_subdirectory(src/GAME)` in `CMakeLists.txt`, its name in `GAMES` in the `Makefile`,
its programs in `tools/package`, 4 more downloads in the check before a release (`.github/workflows/build.yml`) and an
entry in the README. `src/superkof/game.mk` shows the `make`
targets a game provides. Each program defines `host_program`, its name for messages.

`src/common/` has what an extractor needs: `known_files` reads the game's own files and knows them by their SHA-256,
`art_writer` writes pictures, maps and the manifest, and `art_folder` finds the art, or extracts it safely into place.

Every game calls its art folder `assets/`, and tells its own by `"game"` in the manifest: a game passes over another's
folder and never writes into it. Super Kof is older than this rule: its manifest has no `"game"`, so it takes one
without a name for its own. In this project `assets/` is Super Kof's, and other games' art goes into
`build/assets/GAME`. A game leaves another's score file alone: Dragon Isles and Super Kof
both call theirs `score.dat`. Score files belong in `.gitignore`: neither scores nor extracted art go into git.

## Style

`.clang-format` sets the layout and `.clang-tidy` the checks. Both need clang 18 or later: other versions lay out a
few lines differently.

```sh
make format         # lay out every C file under src, tests and tools
make format-check   # fail if any file is not laid out
make lint           # clang-tidy over what the native build compiles; reports only
```

Hand-laid tables keep their layout between `/* clang-format off */` and `/* clang-format on */`. A warning that is wrong for
one line gets `/* NOLINT(check-name): reason */` on that line.

## Releases

GitHub Actions (`.github/workflows/build.yml`) builds and tests all four systems on every push to `main` and every
pull request, except when only the documentation changes. A pushed tag that starts with `v` also publishes the
programs as a GitHub Release, once every build has passed: one download for each game and system, made by
`tools/package`, which `tests/common/test_package.py` tests. Versions are the year and month, with `.1`, `.2` for
another release in the same month:

```sh
git tag v2026.12
git push origin v2026.12
```
