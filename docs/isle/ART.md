# Dragon Isles' art

The game's pictures, islands and music come from your own copy of the game: `IMAGES.RSC`, `IMAGE2.RSC`, `EARTH.RSC`, `TERA.RSC`,
`GSMALL.FNT` and `MUSIC.MBK`. `isle_view --extract FOLDER` turns them into an `assets/` folder of ordinary files, which the
programs load and you can edit. Only the original files are accepted. `isle_view --help` lists the rest; `BUILDING.md` says how to
build it.

| file | what |
|---|---|
| `manifest.jsn` | JSON: where each picture is in its image, the tiles' ground and animation, the islands' sizes |
| `sprites/map.png` | pictures 0 to 117: buildings, sites, cracks, missiles, and all that is the same for both sides |
| `sprites/units.png` | pictures 118 to 295: one side's units, fountains and flags |
| `sprites/dragon.png` | a dragon's shadow, then the parts of a dragon with its rider |
| `sprites/window.png` | two corners of a window |
| `sprites/scenes.png` | the ship, clouds, dragons' heads and the sun of the story screens |
| `sprites/newgame.png`, `title.png` | what those two screens need |
| `sprites/bar.png` | a purse, a coin, and the bar below the map, 320x48 |
| `tiles.png` | 219 tiles of 16x16 pixels, 16 in a row |
| `font.png` | 128 characters of 8x8, 16 in a row: from the space to code 7Fh, then code page 862 to 9Fh, with the Hebrew letters |
| `islands/island1.txt` to `island10.txt` | the maps: a line for each row, a tile number of two hexadecimal digits for each cell |
| `islands/island1.jsn` to `island10.jsn` | what stands on an island at its start |
| `music.mbk` | the music, as it was |

`make isle-view` shows it all.

## Editing pictures

The game works with colour *numbers*, so a picture must keep them:

- Save an **indexed** PNG, without interlacing. RGB is refused.
- Keep the **palette** as it is: do not sort it, and do not change a colour. A program may leave out unused colours at its end.
- Number 0 is transparent in pictures and the font, and black in tiles.
- There are two palettes. `scenes.png` and `title.png` have the one of the story screens, all other files the game's. A number is
  not the same colour in both, so do not copy pixels from one kind of file to the other.

The game paints some numbers over. Use them where a side's own colour belongs, and nowhere else:

| file | numbers | become |
|---|---|---|
| `units.png` | 4Dh, 22h, 1Ch | the light, middle and dark shade of the side's flag |
| `units.png`, the fountains | 8Eh, B8h, E2h | the fountain's shades: the player's as they are, the computer's others |
| `units.png` | E9h to ECh | the skin of the side's people, light to dark |
| `dragon.png` | 4Bh, 20h, 19h | the dragon's skin, light to dark: red for the player's, blue for the computer's |
| `dragon.png` | B1h, 86h | the dragon's belly. Both sides have them as they are |
| `dragon.png` | 4Dh, 22h, 1Ch | the clothes of the rider, in the flag's shades |

The text's four shades are 12, 2, 4 and 3 in `font.png`, light to dark. The game changes these colours while it runs, to fade and
to highlight text, so a picture with them changes too.

## The manifest

A picture's entry says where it is, and what the game takes it for:

| field | meaning |
|---|---|
| `x`, `y`, `w`, `h` | the picture's rectangle in the image. `w` is up to 320, `h` up to 240 |
| `dx`, `dy` | added to the place where it is drawn on the map, -128 to 127 |
| `box_dx`, `box_dy`, `box_w`, `box_h` | the original's offsets and size, which the rules and the mouse use. Leave them: then a larger picture changes no rule, and is clicked where the old one was |

A picture can become larger: put it anywhere in the image, make the image larger if needed, and change `x` to `h`, and `dx` and
`dy` so that it stands where the old one did. The number and order of the pictures stay.

A tile's entry in `table` has three numbers: its ground (0 water, 1 rock and trees, 3 sand, 4 grass), then the first tile and the
number of tiles of its animation (0: none). An island keeps its `width` and `height`.

## An island's start

`objects` lists what stands on the island, up to 500. The original has them as they were in memory, so a field that a kind does
not use holds leftovers, and kind 4 is a free place.

| field | meaning |
|---|---|
| `x`, `y` | its place in pixels of the map; `y` is the foot |
| `owner` | 0 the player, 1 the computer, 5 nobody. A unit, building, site or ship needs one of the first two |
| `kind`, `order`, `mode` | what it is, what it was told to do, and what it is doing: see below |
| `step`, `dest` | its step or speed, and where it goes |
| `image`, `frame` | the first of its pictures, and the one on display, counted from there. The computer's units are 178 further on than `units.png` has them. Together they are at most 829, for a unit 473: it also has a highlighted twin, 356 further on |
| `building` | 1 for buildings, sites and fountains |
| `facing` | -1 looks to the left, and is drawn mirrored; else 0 |
| `full_hp`, `hp` | its strength when unhurt, and what is left of it |
| `extra` | 16 bytes in hexadecimal: see below |
| `strength` | how hard it strikes |

`sides` has the player, then the computer: `grow_limit`, the turns between two peasants of one home; `home`, where the dragon
starts; and `count`, how many objects of each kind from 18 to 36 the side has. The counts must agree with `objects`.

### Kinds

| kind | what | kind | what | kind | what |
|---|---|---|---|---|---|
| 0, 5, 6 | what fades away: a site, a building, a unit | 20 | swordsmen | 30 | archers' barracks |
| 2 | the rear half of a ship at the shore | 21 | cavalry | 31 | secret service |
| 3 | an unclaimed fountain | 22 | archer | 32 | stables |
| 4 | a free place | 23 | ninja | 33 | tower |
| 7 to 9, 11 | effects: what moves, a flying piece, a missile, what lasts for a time | 24 | elephant | 34 | statue |
| 10, 13 | a fire ball, an explosion | 25 | battering ram | 35 | temple |
| 14 | half of a ship | 26 | spy | 36 | wind mill |
| 17 | a building site | 27 | a peasant's home | 37 | oil fountain |
| 18 | peasant | 28 | monastery | 38 | healing fountain |
| 19 | monk | 29 | knights' barracks | | |

### Orders

0 none, 1 build, 2 work, 3 attack, 4 defend, 5 follow, 6 go, 7 go to an object, 8 train (inside a building, and not drawn), 9 pray,
10 go and settle, 11 wait to attack.

### Modes

0 none, as buildings have it, 2 the rear of a ship, 3 sailing in, 4 landing, 5 sailing out, 6 done with its order, 7 ready, 8 a puff, 9 inside a building,
11 building, 12 fighting, 13 striking, 14 shooting, 15 harvesting, 16 *duch*, the original's own word, 17 on its way round an
obstacle.

### Extra

Places are counted from 0. A word is two bytes, the low one first, and can be negative.

| kinds | place | size | what |
|---|---|---|---|
| units (18 to 26) | 0 | word | the building it is in, by its place in `objects`, counted from 1. -1: it follows the group |
| | 2 | word | the object it follows |
| | 4 | word | the work or training that is left |
| | 8 | word | its opponent |
| | 10, 12 | words | its post, x and y |
| | 14 | word | which way it goes round an obstacle |
| peasants (18) | 0 | word | the distance of the nearest enemy |
| | 2 | word | its crop |
| | 4 | word | the turns of work left, from 640 |
| | 6 | word | its building site |
| buildings and sites | 0 | byte | the kind it is when finished |
| | 1 | word | turns to the next peasant or the next stage |
| | 3 | word | the work done on a site |
| | 5 | word | the units inside; where units are trained, a byte: the kind in training |
| | 7 | word | the room for units |
| | 9 | word | how far it shoots |
| fountains (3, 37, 38) | 0 | byte | the kind it is when claimed |
| | 10 | word | which copy of the picture it has |
| in the air (8, 10) | 2 | word | its height |

If something is wrong the program stops, and names the file and the field. What `extra` names is not checked, because the
original's leftovers are legal: a number outside the 500 objects counts as an empty object, and a number of the wrong kind, such as
a unit's building that is a ship, does something odd but no harm.

An island needs some grass: a fountain comes up there. Once more than 500 objects are in use the game stops, as the original does,
so leave room: units, shots and puffs of smoke take places too.

## Two games in one folder

Each of these games calls its folder `assets/`. The manifest's `"game": "isle"` tells whose it is. The folder of another game is
passed over and never replaced, not even with `--force`; to have both in one place, give one of them another folder with
`--assets DIR`.
