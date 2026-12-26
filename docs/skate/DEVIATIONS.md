# Where this game differs from the original on purpose

Everything else is meant to be the same, the defects a player can meet included (numbers 4, 6 to 12, 14 and 15 of
section 10 of the reconstruction's `docs/PROGRAM.md`). `tests/skate/traces` compares both games update by update:
every variable, every picture shown and every write to the sound chips. If a new trace differs, the cause is either
in this list or a mistake in the C.

| original | here | where |
|---|---|---|
| Asks for the sound card in text mode at every start. | AdLib, or the speaker with `--speaker`, or under DOS when there is no such card. F7 switches at any time, in either mode. The music of the card that is not heard waits meanwhile; the song's clock, which the intro's credits follow, runs on. On the AdLib one effect takes a random number, as in the original, so a switch can change what comes by chance. | `src/skate/app/main.c`, `sound_switch_card`, `switch_card` in `src/skate/game/wait.c` |
| The fireworks behind "The End" and the name entry run as fast as the PC can. | One picture every `PASS_MS` (55 ms), 18 a second. | `wait_show_pass`, `src/skate/game/wait.h` |
| Scan code 0 and codes over 100 write outside the key table, and code 0 answers the sound question with nothing (defects 1 and 2). | They are ignored, and there is no such question. | `keys_press`, `keys_release` |
| Looking up the ground outside the map reads other memory (defect 3). | Inside the map's 10,000 bytes it reads what is there, the cells an earlier map left included, as the original does. Past them the ground is empty, and `outside_lookups` counts the lookup. No trace has needed one yet. | `terrain_surface_at` |
| A missing file or a read error stops the program with its interrupts still hooked (defects 5 and 13). A missing `hiscores` stops it with "Missing file:hiscores". | A message, and a clean exit. A missing, short or unreadable `hiscores` counts as an empty table, and a failed save is ignored. | `assets_load`, `songs_load`, `scores_load`, `scores_save` |
| Variables start with whatever was in memory. | They start at zero. | `game_run` |
| With slots 31 to 150 all taken, a new actor is given slot -1, and three places then write before the actor array: the count of level 1's door timer, level 2's key swap, and the flyer that picks the player up on level 4. | Nothing is written then; the flyer does not come. Play never gets near 150 actors: the traces reach 77. | `open_door_l1`, `key_l2` in `src/skate/game/items.c`, `flight_pick_up` |
| A song event that never waits hangs the sound driver. | It stops after `MAX_CALLS_PER_TICK` (1,000) calls in one tick. The real songs always wait. | `sound_tick`, `src/skate/game/sound.c` |
| The driver writes to the AdLib card's chip or the PC speaker, in the timer interrupt. | Under DOS so does this one. Elsewhere it writes to an emulated chip (emu8950) or a modelled speaker, on the system's sound thread. The chip takes one write per sample, about 20 microseconds. The writes and their order are the original's. | `src/host/chips.c`, `src/host/sdl/driver_sdl.c`, `src/host/dos/driver_dos.c` |
| Without a sound card the driver still runs. | Without a sound device it runs on a silent one, because the intro's credits follow the song. | `host_start_sound_driver` |
| Only Ins jumps and number-pad 5 grabs. | In a level Z also jumps and X also grabs, in both modes: many keyboards have neither. Everywhere else they are letters, for the name entry. | `jump_held`, `grab_held` in `src/skate/game/player.c` |
| `SONG.MBK` is read from the disk at each bank's offset when a bank is loaded, and `SPEAKER.MUS` at whatever size it has. | Both are read whole at the start and must have the original's sizes (172,102 and 376 bytes): the offsets are the original's. Any other size stops the program, naming the file. | `songs_load` |
| The maps' sizes and tiles come from the resource file. | A map must have the original's size and at least its number of tiles, or the game does not start: the rules put things at fixed places. | `game_check_assets` |
| F6, F7, F8 and F9 are keys like any other, so they end the intro or a pause. | They switch the modes and the sound card, and never reach the game, in either mode. A sign says so for a moment. | `take_mode_key`, `src/skate/game/wait.c` |

## Only in the improved game

`--original` and F9 bring the original back. F8 switches smooth motion alone. Everything but the skater keeps the
original's rules and pace. The skater moves on a clock of their own, so a close call can end differently than in the
original, but the ways through the levels are the same: `skate_reach_tool` tries to ride, jump and grab from everywhere
in the levels in both modes, and compares where that ends.

| original | improved | where |
|---|---|---|
| Everything moves about 9 times a second, in steps. | Smooth motion: between two updates everything slides towards where the next one will put it. That is worked out on a copy of the game, with the keys as they are, and again when a key changes. This is only the picture. The scenes no key can change (the intro, the hints, the flights and the fireworks) slide too, one step behind. | `src/skate/game/motion.c`, `src/skate/game/ahead.c`, `src/skate/render/picture.c` |
| The skater rides, jumps and falls at the updates, 8 pixels at a time. A key waits for the next one, up to 110 ms. | They move in steps of 2 pixels, 36 a second. From a rest the first step comes with the key; a jump comes with the next step, and a riding board that is just setting off rolls for one step first, so that it lands where the original's does. Each column, and each update's fall, is still worked out whole by the original's rules, and the board then takes four steps for it. So enemies, items and ledges see the skater at the place they are on their way to, 8 pixels ahead of the picture, and up to 14 in a jump. | `src/skate/game/quick.c` |
| In the air the skater goes to the side at the updates. | A riding key that goes down in the air counts at once. | `column_is_due`, `src/skate/game/quick.c` |
| The view follows by 8 pixels to the side and 2 up or down an update. | It follows by 2 and a half a step while the skater rides or flies. | `follow`, `src/skate/game/quick.c` |
| A key pressed and released between two updates is not held when the update looks. | The update still sees it once, because its effect was already on the screen. | `keys_release_after_update`, `src/skate/game/keys.c` |
| A sprite that faces left is drawn 4 pixels further right when it is whole than when the playfield's edge cuts it. | The pictures between two updates always draw it 4 pixels further right, or it would hop at the edge. | `render_sprite_mirrored`, `src/skate/render/render.c` |

Not differences, though they look like it: the free-move state (0Bh), in which the number pad moves the player 16
pixels a step, is dead code in the original, since nothing sets it; it is kept, and here too nothing sets it.
