# The Skateboard Kid in C

A reimplementation in C of **The Skateboard Kid**, a 1992 MS-DOS game by Udi and Yuval Aharoni.

![Intro screen](https://github.com/GeReV/aharoni-trilogy/raw/main/docs/skate/screenshot.png)

[The Skateboard Kid on MobyGames](https://www.mobygames.com/game/116475/the-skateboard-kid/)

It follows the byte-exact Pascal reconstruction of the game,
[skate-decomp](https://github.com/GeReV/skate-decomp), and runs on Linux, Windows, macOS and 32-bit DOS. It plays as the
original does, from the intro to the high scores: the same rules, the same random numbers, the same pace. An improved
mode, which the game starts in, moves everything smoothly and the skater without delay; F9 switches it off.

The original wrote to the AdLib card's chip or to the PC speaker. Here the same writes go to an emulated chip or
speaker, except under DOS, where they go to the real ones. F7 switches between the two: the music goes on where it
was. The speaker has music in the intro only, and a tune of its own. Without a sound device the game says so once and
plays on in silence.

No game files are included: the art comes from your own copy of the game.
[BUILDING.md](https://github.com/GeReV/aharoni-trilogy/blob/main/BUILDING.md) says how to build and test.

## Play

Download it for your system from the [releases page](https://github.com/GeReV/aharoni-trilogy/releases) and unpack it, or
build it. The programs are not signed: if Windows warns, choose "More info" and "Run anyway"; on macOS, try to open the
program once, then allow it in System Settings under Privacy & Security.

Put `DATA1.RSC`, `DATA2.RSC`, `DATA3.RSC`, `SONG.MBK` and `SPEAKER.MUS` from your copy of the game beside the program,
or in an `orig/` folder there. The first time the game starts it extracts the art into `assets/` beside them, where you
can edit it ([the art](https://github.com/GeReV/aharoni-trilogy/blob/main/docs/skate/ART.md) says how). Only the original files are accepted.

Give each game a folder of its own: both call their art `assets/`. In a terminal the program is `./skate` on Linux and
macOS and `skate.exe` on Windows; it takes these options:

```sh
skate --original             # start without improvements
skate --fps 144              # pictures a second of smooth motion, 10 to 500; 30 unless given
skate --speaker              # start with the PC speaker instead of the AdLib card
skate --scale 2              # a window 2 times the game's size, 1 to 20; not under DOS
skate --fullscreen           # start on the full screen; not under DOS
skate --assets DIR           # by default assets/ here, beside the program, or up to two folders above it
skate --extract [DATA]       # extract the art from the folder DATA again, then end; --force replaces an
                             # assets folder, edits and all
```

`skate_view` shows the levels and sprites; `skate_view --help` tells its keys.

| key | effect |
|---|---|
| Right, Left | ride that way; the other way turns the board; in the air, steer |
| PgUp, PgDn / Home, End | on the ground, also turn to face right / left |
| Ins, or Z | jump |
| 5 on the number pad, or X | grab a hang surface above and ahead; hold it to hang, let go to drop |
| Up / Down | climb out of a hang / let yourself down into one |
| Space | fire ahead; with Up upwards, with PgUp, PgDn, Home or End aslant |
| comma / full stop | choose the previous / next item in the panel |
| Enter | use the item chosen; with no item, search the place you are at |
| F1 | pause until the next key |
| F2 | change the detail: how much the levels show beside what matters |
| Ctrl+S | sound on and off |
| Ctrl+Esc | give up a life; in training, start again |
| Esc | end the game; in training, back to the menu |
| F7 | switch between the AdLib card and the PC speaker |
| F9 | switch between the original and the improved game |
| F6 | improved game: 30 or 60 pictures a second |
| F8 | improved game: smooth motion on and off |
| F11, or Alt+Enter | full screen on and off (not under DOS) |
| F12 | the next size of the window: 2x, 3x, up to the largest that fits (not under DOS) |

The picture is always shown at a whole multiple of its size, with black around it, in a window and on the full screen.

The arrows are those of the number pad or the others, as you like. Z and X were not in the original: many keyboards
have no Ins and no number pad. They do this only in a level; in the name entry they are letters.

The original moves everything about 9 times a second, in steps of up to 29 pixels. The improved mode keeps that pace, and
draws the pictures in between: everything slides towards where the next step will put it. The skater rides in steps of 2
pixels instead of 8, just as fast as before, and starts with the key: a jump takes off up to a tenth of a second sooner,
and goes just as high and as far. How the two modes differ is listed in [DEVIATIONS.md](https://github.com/GeReV/aharoni-trilogy/blob/main/docs/skate/DEVIATIONS.md).

In the menu, Up or Left and Down or Right move, Enter or Space chooses and Esc goes to "end". Any key ends the intro
and the end. After a high score the letter keys type your name in Hebrew, as on an Israeli keyboard; Backspace,
Left and Right correct it, Enter or Esc keeps it.

The high scores are kept in `hiscores` in the folder you start the game from, in the original's format: the same file
works in both. A missing or damaged file counts as an empty table.

## Play on DOS

It needs a 386, VGA and 5 MB of memory. The original mode runs at full speed on a 33 MHz 386, the improved one on a
66 MHz 486; on slower PCs press F9 or start with `--original`. It has been tried only in DOSBox-X, not on a real PC.

Copy the program to a folder such as `C:\skate-dos`, put the game's five files into it,
and type in DOSBox or DOSBox-X:

```
mount c C:\skate-dos
c:
skate
```

- The first start extracts the art: about 40 seconds on a 386. Later starts take 8 seconds there, 3 on a 486.
- The sound comes from the AdLib card, or one like it, such as a Sound Blaster. Without a card the game starts with the
  PC speaker, which `--speaker` and F7 also choose.
- If it plays slowly or the sound stutters, raise the speed first: `cycles 60000` in DOSBox,
  `config -set cycles=60000` in DOSBox-X.
- DOS/32A error 0001 or 0007 means DOSBox-X is set up as an 8086 or 286. Set `cputype = auto` in `dosbox-x.conf` (also
  the one beside `dosbox-x.exe`) and restart DOSBox-X.

## License

The code is under the MIT license, in [LICENSE](https://github.com/GeReV/aharoni-trilogy/blob/main/LICENSE). It does not cover the original game, its art or its
music.

The game contains [emu8950](https://github.com/digital-sound-antiques/emu8950), the emulated AdLib chip (MIT, Copyright (c) 2014
Mitsutaka Okazaki), `third_party/stb` (stb_image, public domain or MIT) and
`third_party/cjson` (cJSON, MIT). The DOS program contains the extender DOS/32A, Copyright (C) 1996-2006 by Narech K.,
which comes with Open Watcom, and not emu8950. The other programs contain
[SDL](https://www.libsdl.org) (zlib license). A download has the licenses of these parts in `LICENSES.txt`.
