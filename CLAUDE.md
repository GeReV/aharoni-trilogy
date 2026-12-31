# CLAUDE.md

DOS games by Udi and Yuval Aharoni reimplemented in C, each from a byte-exact reconstruction of the original. Each game
builds for SDL (Linux, Windows, macOS) and for 32-bit DOS with Open Watcom. The source of truth for behaviour is the
game's reconstruction; treat those repositories as **read-only**.

| game | folder | source of truth |
|---|---|---|
| Super Kof (1991) | `superkof` | `../superkof-decomp/src` |
| The Skateboard Kid (1992) | `skate` | `../skate-decomp/src`; the whole game, original and improved, with sound |
| Dragon Isles (1993) | `isle` | `../dragonisles-decomp/src`; the whole game, original and improved, with sound |

- Designs: `docs/superpowers/specs/` (the port: `2026-12-12-superkof-c-port-design.md`; this layout:
  `2026-12-21-multi-game-layout-design.md`). Plans: `docs/superpowers/plans/`. Both are kept out of git.
- `src/host/` and `src/common/` are shared. A game's code is in `src/GAME/` (`game`, `render`, `extract`, `app`,
  `viewer`), and `tests/`, `tools/` and `docs/` are split the same way. `#include` lines start from `src`:
  `"superkof/game/game.h"`, `"host/host.h"`.
- A game with its own sound driver is heard through `src/host/chips.c`, an emulated AdLib and speaker
  (`games_add_music_program` in `CMakeLists.txt`), and under DOS through the real ones (`src/host/dos/driver_dos.c`). The
  timer interrupt then runs the driver on a stack of its own: compile it with `-s -zu`, as `src/skate/game.mk` does.
- `src/common/adlib.c` has the AdLib's voices and instruments, which Skate's and Isle's sound units share.
- Skate and Isle find, read and extract their art with `src/common/art_folder.c`, `known_files.c` and `art_writer.c`; a
  game describes itself in an `art_source_t` (`src/isle/extract/extract.c`). Super Kof is older and has its own.
- Dependencies go one way: `GAME/game -> GAME/render -> common, host/host.h`, and `GAME/game -> host/host.h`. `common`
  may use `host/files.h`. Shared
  code never includes a game's files, and no game includes another's (`tests/common/test_layout.py`). Code moves to
  `common` when a second game really uses it, not before.
- No platform headers and no host `#ifdef`s in a game's `game/` or `render/`, nor in `common/`.
- C99 as accepted by `wcc386 -za99`, gcc, clang and MSVC 2022: no VLAs, no compiler extensions.
- No game file, extracted art, toolchain or build output in git. **Stage files by name, never `git add -A`**: the
  sandbox leaves empty placeholder dotfiles in the project root.
- Asset file names are lower case and fit DOS 8.3.

## Code style

Idiomatic C with C naming conventions. The Pascal decides behaviour, not how the code looks.

- Layout is `.clang-format` and checks are `.clang-tidy` (clang 18): run `make format` and `make lint` before a
  commit. The written C conventions (blank lines, typedefs, enums) are in `~/.claude/conventions/c.md`.
- `snake_case` for functions, variables, types and files; `UPPER_CASE` for macros and enum constants. Module prefixes
  stay: `obj_MoveXCollide` becomes `obj_move_x_collide`, `game_PlayRoom` becomes `game_play_room`.
- Every struct and enum is used through a typedef ending in `_t`, with its tag kept for forward declarations:
  `typedef struct object { ... } object_t;`. Related constants are one `typedef enum`, used as the type of what holds
  them.
- A function that reproduces a Pascal routine names it in a comment: `/* ega_FillRect, EMONKEY 17ca:0628 */`.
- Enums for object kinds, items, sounds and doors; structs passed by pointer; `const` and `static` wherever they apply;
  early returns instead of flags. Pascal's nested procedures become `static` functions with explicit parameters.
- Arrays are 0-based. Where the original's index carries meaning or is compared arithmetically (the player is object
  1, frames count from 1), the numbering may stay, with a comment.
- Long routines, above all `game_PlayRoom`, are split into named `static` functions, one per object kind. The order of
  effects must not change.
- Braces on every `if` and loop body.

## Build and test

**`tools/check` builds and runs the tests side by side**; `tools/check all` adds the sanitizers, DOS and lint: run it
before a merge. `--help` tells the rest, and its logs are in `build/check`.

`make build`, `make test`, `make test-asan`, `make dos`, `make dos-test`, `make dos-check` do all games; `make
superkof-test` and the like do one, and `make superkof-assets` extracts Super Kof's art. In the zsh tool shell use
`command make`. Put `WATCOM` and `SUPERKOF_RSC` in `local.mk` (ignored by git). Tests that need `MONKEY.RSC` skip
without it.

## Releases

Versions are dates: `vYYYY.MM`, the year and month of the release (`v2026.12`), and `vYYYY.MM.N` for a further release
in the same month (`v2026.12.1`). One tag releases all the games. Their behaviour is fixed by the originals, so there is
no major or minor version to count. Pushing such a tag makes GitHub Actions publish a release (see `BUILDING.md`). `tools/package`
makes the downloads and names every file in them: a new program, or a part by others with its license, goes there too.
