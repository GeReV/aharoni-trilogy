# The Skateboard Kid's art

The game's pictures, maps and music come from your own copy of the game: `DATA1.RSC`, `DATA2.RSC`, `DATA3.RSC`, `SONG.MBK` and
`SPEAKER.MUS`. `skate_view --extract FOLDER` turns them into an `assets/` folder of ordinary files, which the programs load
and you can edit. Only the original files are accepted. `skate_view --help` lists the rest; `BUILDING.md` says how to build it.

| file | what |
|---|---|
| `manifest.jsn` | JSON: where each sprite is in its image, the tiles' behaviour, the maps' sizes |
| `sprites/common.png` | the player, and all that is in every level |
| `sprites/level0.png` to `level7.png`, `intro.png`, `menu.png` | the sprites of one scene. Levels 0 and 6 and the menu also use other levels' |
| `tiles/level0.png` to `level7.png`, `intro.png` | tiles of 16x16 pixels, 16 in a row |
| `levels/level0.txt` to `level7.txt`, `intro.txt` | the maps: a line for each row, a tile number of two hexadecimal digits for each cell |
| `fonts/font0.png`, `font1.png` | 123 characters, 16 in a row: from the space to code 7Fh, then the Hebrew letters |
| `panel.png` | the panel below the playfield, 320x48 |
| `song.mbk`, `speaker.mus` | the music, as it was |

## Editing pictures

The game works with colour *numbers*, so a picture must keep them:

- Save an **indexed** PNG, without interlacing. RGB is refused.
- Keep the **palette** as it is: do not sort it, and do not change a colour. A program may leave out unused colours at its end.
- Number 0 is transparent in sprites and fonts, and black in tiles and the panel.
- Number 1 is the level's background. Clouds and other distant things are drawn only where the picture has a 1. The files show
  it as light blue; each level has its own colour for it.
- Colours F2h to F5h are the intro's greys in the files. In the levels the game sets them otherwise.
- Sprites 9 to 12 of `intro.png`, the explosion, use only colours 92h to BCh. At the explosion the game sets those to a
  ramp of its own, so in the intro they look other than in the file.

The second font is used in two colours: for the other one the game adds 4 to every number but 0.

## The manifest

A sprite's entry says where its picture is, and what the game takes it for:

| field | meaning |
|---|---|
| `x`, `y`, `w`, `h` | the picture's rectangle in the image. `w` is up to 320, `h` up to 149 |
| `dx`, `dy` | added to the place where the sprite is drawn, -128 to 127 |
| `box_w`, `box_h` | the original's size, which collisions use. A larger picture with the same box changes no rule |

A picture can become larger: put it anywhere in the image, make the image larger if needed, and change `x` to `h`, and `dx` and
`dy` so that it stands where the old one did. The number and order of the sprites stay.

A map's `attributes` has four numbers for each tile: what its left and right halves are to the player, then the first tile
and the number of tiles of its animation (0: none).

A map keeps its `width` and `height`, and at least the number of tiles it has: the game puts things at fixed places in it. An
icon or a letter too large for the panel is cut at the edge of the screen.

If something is wrong the program stops, and names the file and the field.

## Two games in one folder

Each of these games calls its folder `assets/`. The manifest's `"game": "skate"` tells whose it is. The folder of another game is
passed over and never replaced, not even with `--force`; to have both in one place, give one of them another folder with
`--assets DIR`.
