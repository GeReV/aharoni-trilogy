# Dragon Isles in C

A reimplementation in C of **Dragon Isles**, a 1993 MS-DOS game by Udi and Yuval Aharoni. You fly a dragon over ten
islands, settle them with your people, and drive out those who took them.

![The title from the intro](https://github.com/GeReV/aharoni-trilogy/raw/main/docs/isle/screenshot.png)

[Dragon Isles on MobyGames](https://www.mobygames.com/game/64454/dragon-isles/)

It can be played from the intro to the ending, in English and Hebrew, on Linux, Windows, macOS and 32-bit
[DOS](#play-on-dos).

It starts in an **improved** mode: everything moves smoothly, the pointer goes with the hand, a click hits what was seen
under it, and [fifteen mistakes in the rules](#fixed-in-the-improved-game) are repaired. F9 switches to the
**original**, which has the same rules, random numbers, pictures and pace as the game of 1993, and back at any time.

It follows the byte-exact Pascal reconstruction of the game,
[dragonisles-decomp](https://github.com/GeReV/dragonisles-decomp). No game files are included: the art comes from your
own copy of the game. [BUILDING.md](https://github.com/GeReV/aharoni-trilogy/blob/main/BUILDING.md) says how to build
and test, [ART.md](https://github.com/GeReV/aharoni-trilogy/blob/main/docs/isle/ART.md) how to edit the art.

## Sound

The original wrote to the AdLib card's chip or to the PC speaker. Here the same writes go to an emulated chip or
speaker, except under DOS, where they go to the real ones. F7 switches between the two at any time, in both modes: the
AdLib's song goes on where it was. The speaker has effects, and three wavering tunes of its own in some scenes, and no
music on the islands. Without a sound device the game says so once and goes on in silence.

## Play

Download it for your system from the [releases page](https://github.com/GeReV/aharoni-trilogy/releases) and unpack it,
or build it. The programs are not signed: if Windows warns, choose "More info" and "Run anyway"; on macOS, try to open
the program once, then allow it in System Settings under Privacy & Security.

Put `IMAGES.RSC`, `IMAGE2.RSC`, `EARTH.RSC`, `TERA.RSC`, `GSMALL.FNT` and `MUSIC.MBK` beside the program, or in an
`orig/` folder there. They come from your own copy of the game. The first time the game starts it extracts the art into
`assets/` beside them. Only the original files are accepted. Give each game a folder of its own: all call their art
`assets/`. In a terminal the program is `./isle` on Linux and macOS and `isle.exe` on Windows; it takes these options:

```sh
isle --original             # start without improvements
isle --no-fixes             # improved, but with the original's rules
isle --fps 60               # pictures a second of smooth motion, 10 to 500; 30 unless given
isle --hebrew               # start in Hebrew
isle --speaker              # start with the PC speaker instead of the AdLib card
isle --keyboard             # fly with the arrows, even if there is a mouse
isle --scale 2              # a window 2 times the game's size, 1 to 20; not under DOS
isle --fullscreen           # start on the full screen; not under DOS
isle --assets DIR           # by default assets/ here, beside the program, or up to two folders above it
isle --extract [DATA]       # extract the art from the folder DATA again, then end; --force replaces an
                            # assets folder, edits and all
```

`isle_view` shows the islands and pictures; `isle_view --help` tells its keys.

The dragon flies towards the mouse, wherever that is in the window, and rests when the mouse is on it. In the original
game the pointer is a place on the map near the dragon, and the window holds the mouse while you fly. Without a mouse,
or with `--keyboard`, the arrows or the number pad fly it, and what is below it counts as pointed at.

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
| F9 | the original or the improved game |
| F8 | smooth motion on and off |
| F7 | switch between the AdLib card and the PC speaker |
| F6 | 30 or 60 pictures a second |
| F5 | the repairs of the rules on and off |
| F11, or Alt+Enter | full screen on and off (not under DOS) |
| F12 | the next size of the window (not under DOS) |

F5, F6 and F8 are for the improved game. A sign says for a moment what is on now.

In windows and menus click a button; with the keyboard, the arrows move, Enter or Space chooses and Esc closes. With the
mouse in use, Esc closes and Space goes on to the next object.

A few cheat keys were left open in the original, and are here too: W, P, 1, 7, 8 and the grey plus.

A saved game is a file `slot1.sav` to `slot5.sav`, and the best scores are in `score.dat`, both in the folder you start
the game from. They are the original's: a game saved in one can be loaded in the other. On Linux, give the original's
files names in lower case.

## Play on DOS

It needs a 386, VGA and 5 MB of memory. The original mode is meant for a 386, the improved one for a 486; on slower PCs
press F9 or start with `--original`. It has been tried only in DOSBox-X, not on a real PC.

Copy the program to a folder such as `C:\isle-dos`, put the game's six files into it, and type in DOSBox or DOSBox-X:

```
mount c C:\isle-dos
c:
isle
```

- The first start extracts the art: about 25 seconds on a 386. Later starts take about 8 seconds there, 3 on a 486.
- The mouse needs a driver, which DOSBox has built in. In the original mode the pointer is as fast as the driver is set
  to; the improved one sets that itself. In DOSBox `sensitivity` changes it in both. Click into the window for DOSBox to
  take the mouse. Without a mouse the arrows fly the dragon. The line "DOS/32A warning (9004): mouse initialization
  failed" then only says that there is none.
- To leave, press O and choose "Quit", then "The end" in the main menu.
- The sound comes from the AdLib card, or one like it, such as a Sound Blaster. Without a card the game starts with the
  PC speaker, which `--speaker` and F7 also choose.
- If it plays slowly or the sound stutters, raise the speed first: `cycles 60000` in DOSBox, `config -set cycles=60000`
  in DOSBox-X. The original mode wants 8000 to 10000, the improved one 20000.
- DOS/32A error 0001 or 0007 means DOSBox-X is set up as an 8086 or 286. Set `cputype = auto` in `dosbox-x.conf` (also
  the one beside `dosbox-x.exe`) and restart DOSBox-X.

## Fixed in the improved game

These are mistakes of the original's program. Each number is the one in the reconstruction's [list of
defects](https://github.com/GeReV/dragonisles-decomp/blob/main/docs/PROGRAM.md#14-defects-and-oddities). **F5, or
`--no-fixes` at the start, switches all of them off**, and the improved game then has exactly the original's rules. In
the original game they are always off. What was decided before a switch stays: a unit keeps its strength, and a game its
difficulty.

| no. | in the original | in the improved game |
|---|---|---|
| 1 | The difficulty that you choose does not matter. | A harder game gives the computer $20 or $40 more a year, and you a larger bonus for each island. |
| 3 | A score better than all ten is lost: the first line has no name and no points. | It becomes the first line. |
| 4 | With 14 fights won on an island or more, the bonus for swordplay is too small, or even below 0. | It is right for any number. |
| 5 | The first race can build nothing on island 9. | It has the whole menu there. |
| 6 | The third race, which one missile in three should miss, protects only the computer, and from its own missiles too. | It protects whoever is of that race. |
| 7 | The report shows $4 too little for each oil fountain, in crops, total income and profits. | The oil is counted. |
| 8 | A Long Bow costs $120, but for the second race, and for the computer on islands 7 to 9, he shoots like an ordinary archer. | He keeps his strength. |
| 9 | A ram in a tower that is ruined or falls is never seen again, but still counts as one of your 25 units. | It comes out of a ruined tower, and is lost with one that falls, like other units. |
| 11 | With the PC speaker there are no tunes until you choose "Music On/Off". | They play from the start. |
| 13 | After 512 years on one island the count of turns overflows, and the rules break. | An island can last for ever. |
| 14 | After 400 years the computer builds no more, but in a loaded game it does again. | It builds no more there either. |
| 15 | After loading a game, the land around your fountains stays closed to buildings, even when the fountain is gone. | Fountains close no land. |
| 16 | A game loaded from the options has the skin colours of the game before. | It has its own. |
| 18 | "Money is running out" is also said when it is the computer's. | Only when it is yours. |
| 24 | With the keyboard, Space in a window without buttons does not go on to the next object. | It does. |

**Islands 7 to 9 get harder by this.** The computer's Long Bows are really strong there, and its missiles no longer miss
your units one time in three, unless you are of the third race. Yours still miss the computer's, which is of that race
there.

Some oddities are left as they are in both: the cheat keys, the map that shows fountains nobody has found yet, a
computer that does not make the best of its units, a bonus for humanity that is always 0, one picture of the dragon in
its old colours, and the misprints.

## License

The code is under the MIT license, in [LICENSE](https://github.com/GeReV/aharoni-trilogy/blob/main/LICENSE). It does not
cover the original game, its art or its music.

The game contains [emu8950](https://github.com/digital-sound-antiques/emu8950), the emulated AdLib chip (MIT, Copyright
(c) 2014 Mitsutaka Okazaki), `third_party/stb` (stb_image, public domain or MIT), `third_party/cjson` (cJSON, MIT) and
[SDL](https://www.libsdl.org) (zlib license). The DOS program contains the extender DOS/32A, Copyright (C) 1996-2006 by
Narech K., instead of SDL and emu8950. A download has the licenses of these parts in `LICENSES.txt`.
