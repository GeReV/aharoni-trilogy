# Where this game differs from the original on purpose

Everything else is meant to be the same, the defects a player can meet included (section 10 of the reconstruction's
`docs/PROGRAM.md` numbers them), and so are the cheat keys that were left open. `tests/isle/traces` compares both games
step by step: every variable, both pages of the screen, every call of the sound unit, and the files of scores and saved
games. If a new trace differs, the cause is either in this list or a mistake in the C.

There is no sound yet: the rules ask for it as the original's do, and nothing is heard.

## What the player can see

| original | here | where |
|---|---|---|
| `SETUP.EXE` asks for the sound card and the language, and keeps them in `SETUP.DAT`. | `--speaker` and `--hebrew`; Tab changes the language, as in the original. | `src/isle/app/main.c` |
| Windows unroll, and pages run in, as fast as the PC can draw. | A window unrolls 6 pixels every 30 ms, and a page runs in within about a second. "Fast scrolls" shortens a window as in the original. | `UNROLL_STEP_MS`, `REVEAL_STEP_MS` in `src/isle/game/wait.h` |
| The mouse driver's interrupt looks for a mouse, and an unrelated byte decides (defect 22). Without one it is centred all the same (23). | The system says whether there is a mouse. | `mouse_init` |
| A missing or short file stops the program with a run-time error, and so does a full disk (27). | A message and a clean exit. When scores or a game cannot be saved, the game goes on; it says so, for the scores with the sign SCORES NOT SAVED. | `assets_load`, `results_enter_score`, `slots_save` |
| A `score.dat` of another program is read as it is. | It is left alone: the table is empty, nothing is saved, and signs say so. Super Kof's has the same name. | `scores_load`, `results_load_scores` |
| A damaged saved game is loaded, and what follows is chance. | It is refused; from the main menu a sign says GAME NOT LOADED. A slot whose title cannot be read shows as empty. | `game_is_good` in `src/isle/game/saves.c`, `slots_load` |
| A game is saved over the old file. | It is written to `slotN.tmp` first, so the old one stays if that fails. | `saves_write` |
| The island's map divides by zero when no home is left (10). | Both shares are 0%. | `report_island` |
| After island 10, which only the cheat keys reach, it looks for an island 11 (30). | The game ends as after quitting. | `play_islands`, `src/isle/game/play.c` |
| F5 to F9, F11 and F12 are keys like any other. | They never reach the game. F11 and F12 change the window. | `is_for_the_game` in `src/isle/game/wait.c` |
| Near the bottom of a page the pointer's picture goes on into the other page, and at the right edge into the next row. | It is cut. | `render_put`, `render_copy_rect` |
| A name longer than 12 characters in the table of scores is drawn with what lies behind it. | It is drawn as 12. | `draw_score_name` in `src/isle/game/scenes.c` |
| After its fall a dragon may look up a direction beyond the table, until the player steers. | The direction of the fall counts. | `direction_of` in `src/isle/game/dragons.c` |

## What only damaged or edited files can bring about, or many centuries

| original | here | where |
|---|---|---|
| Scan code 0 and codes over 100 write outside the key table (26). | They are ignored. | `keys_press`, `keys_release` |
| What keeps homes and buildings off the land is counted outside the map's arrays too, at its edges (28). | Inside the arrays it counts as the original does, outside nothing is written. | `count_cells` in `src/isle/game/land.c` |
| An object, a cell or a side that does not exist is looked up in other memory. | An object counts as empty, a cell as water, and `outside_lookups` counts the lookup. | `object_at`, `src/isle/game/land.c` |
| A picture number without a picture ends the program with "Error #4". | Nothing is drawn, on the island or in a window. | `src/isle/render/objects.c`, `window_picture` |
| When the count of turns falls below 0, after 512 years on one island (13), a tile number comes up that has no picture. | It is drawn black, always. In the trace `late` the original does so too. | `draw_tile` in `src/isle/render/render.c` |
| A window with more than 20 buttons writes past their table. | Those after the 20th do nothing. | `choice_add` |
| After a result better than all ten (3), island 10 has a people of a number that does not exist. | They go by the player's name, under the first flag. | `island_enemy_people` |
| A unit's strength from a damaged file draws marks beyond the screen. | They end at its edge. | `draw_strength_marks` in `src/isle/game/object_window.c` |
| A window without buttons returns what the stack held (12, 24), as does the right button. | They return 0, which closes the window. The traced copy of the original is made to do the same. | `src/isle/game/choice.c` |
| The place for a new fountain is looked for until one is found. | It gives up after 100,000 tries. | `src/isle/game/buildings.c` |
| A word longer than a line of the message field is written on behind it. | It is cut. The game has no such word. | `src/isle/game/bar.c` |
| Variables start with whatever was in memory. | They start at zero. For the speaker this means that tunes are silent until "Music On" (11). | `game_run` |

An island with more than 500 objects still ends the program with "Error #3", as in the original. A computer with far more
money than it ever earns can bring that about.

The window for its makers (W, then P) shows "Memory:0", and 0 where the original read the word beside a table. Ctrl+F2, which
wrote the island into a file for them, does nothing.
