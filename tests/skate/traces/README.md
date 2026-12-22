# Skate's key scripts

Each script is played on the original game (`tools/skate/pascal_trace`) and on the C game (`skate_trace_main`), and
`tools/skate/trace_compare` reports the first difference. `tools/skate/trace_format.py` compiles a script into the
lines of numbers both games read.

Settings come first, one a line; then commands, one a line, `UPDATE COMMAND ARGUMENTS`, in order of update. `#` starts
a comment. A script ends with `E`.

| setting | meaning (default) |
|---|---|
| `seed N` | the random seed (1) |
| `sound adlib`, `sound speaker` | the sound card (adlib) |
| `mute` | sound off, as the menu turns it off |
| `detail N` | 0 to 2, as the menu sets it (2) |
| `intro` | play the intro (it is left out) |
| `level N` | the level a full game starts with (1) |
| `flag N` | object N of the game is taken already; may be repeated |
| `quiet` | no random enemies, and no random number drawn for them |

| command | effect after that update's record |
|---|---|
| `D k`, `U k` | key down (and into the queue), key up, by scan code |
| `W k` | the next answer to a wait for a key; when there is none, the answer is Enter (28) |
| `G x y` | the player is put there, in the air, facing right |
| `S energy N`, `S lives N`, `S score N`, `S weapon N` | sets it, and draws it where the game would |
| `S hp SLOT N`, `S flag N 0/1`, `S item SPRITE FRAMES` | an actor's hit points; an object flag; an item into the panel |
| `P` | dumps both pages and the palette |
| `E` | the end |

Update 0 is before the first update: only `D`, `U` and `W` can go there. Both pages are also dumped wherever the
game waits for a key. An update starts wherever the original waits for its clock, and at each picture of the two
scenes that have no pace (the fireworks of "The End" and the name entry). Every update runs 10 ticks of the sound
driver, and every step of a fade 2.

`levelN_random.txt` and `levelN_random_speaker.txt` are made by `tools/skate/make_trace_script` (its first line says how): a made-up player riding a
level for 3,000 updates with random enemies on. Make another the same way rather than editing one by hand.

`levelN_speaker.txt` and `level1_minimal.txt` are `levelN.txt` with another first line or two (the PC speaker; detail
0): change them with the script they copy. `tests/skate/tools/test_trace_coverage.py` reads the original's records
of all scripts and lists what none of them reaches (a level, a kind, a death, a weapon, an item used where it works
and where it does not, a hint, an effect in either sound mode, a song that ends by fading...); a new script, or a
change to one, must keep it passing.
