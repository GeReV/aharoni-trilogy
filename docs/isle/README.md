# Dragon Isles in C

A reimplementation in C of **Dragon Isles**, a 1993 MS-DOS game by Udi and Yuval Aharoni. You fly a dragon over ten
islands, settle them with your people, and drive out those who took them.

**In work, and not released yet.** It can be played from the first island to the ending, but without sound, and only as
the original was: no smooth motion and no repairs. Under DOS only `isle --extract` and the viewer work.

It follows the byte-exact Pascal reconstruction of the game,
[dragonisles-decomp](https://github.com/GeReV/dragonisles-decomp). No game files are included: the art comes from your
own copy of the game. [BUILDING.md](https://github.com/GeReV/aharoni-trilogy/blob/main/BUILDING.md) says how to build and
test, [ART.md](https://github.com/GeReV/aharoni-trilogy/blob/main/docs/isle/ART.md) how to edit the art.

## Play

Put `IMAGES.RSC`, `IMAGE2.RSC`, `EARTH.RSC`, `TERA.RSC`, `GSMALL.FNT` and `MUSIC.MBK` beside the program, or in an
`orig/` folder there. The first time the game starts it extracts the art into `assets/` beside them. Only the original
files are accepted. Give each game a folder of its own: all call their art `assets/`.

```sh
isle --hebrew               # start in Hebrew
isle --speaker              # as with the PC speaker instead of the AdLib card
isle --keyboard             # fly with the arrows, even if there is a mouse
isle --scale 2              # a window 2 times the game's size, 1 to 20
isle --fullscreen           # start on the full screen
isle --assets DIR           # by default assets/ here, beside the program, or up to two folders above it
isle --extract [DATA]       # extract the art from the folder DATA again, then end; --force replaces an
                            # assets folder, edits and all
```

`isle_view` shows the islands and pictures; `isle_view --help` tells its keys.

The dragon follows the pointer. Without a mouse, or with `--keyboard`, the arrows or the number pad fly it, and what is
below it counts as pointed at.

| mouse or key | effect |
|---|---|
| left button, or Space | open what is under the pointer: a peasant builds, a building trains; in a fight, hit |
| right button, or Enter | the report on your people and money; in a fight, parry |
| G | mark the unit under the pointer; the next left click says where it goes. Esc takes that back |
| F, D, A, S | to the units on command: follow the dragon, defend this place, attack, go free |
| B | spit fire, for $320 |
| M | the island, its homes and its fountains |
| L | where homes and other buildings may stand |
| O | the options: load, save, sounds, music, fast scrolls, turbo time, quit |
| Ctrl+T, Ctrl+Y | turbo time; fast scrolls |
| Ctrl+D | change the detail |
| Ctrl+K | fly with the keyboard or with the mouse |
| Tab | English or Hebrew |
| F11, or Alt+Enter | full screen on and off |
| F12 | the next size of the window |

In windows and menus click a button; with the keyboard, the arrows move, Enter or Space chooses and Esc closes. With the
mouse in use, Esc closes and Space goes on to the next object.

A few cheat keys were left open in the original, and are here too: W, P, 1, 7, 8 and the grey plus.

A saved game is a file `slot1.sav` to `slot5.sav`, and the best scores are in `score.dat`, both in the folder you start
the game from. They are the original's: a game saved in one can be loaded in the other. On Linux, give the original's files
names in lower case.

## License

The code is under the MIT license, in [LICENSE](https://github.com/GeReV/aharoni-trilogy/blob/main/LICENSE). It does not cover
the original game, its art or its music.
