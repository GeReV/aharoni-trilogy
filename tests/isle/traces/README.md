# Trace scripts

A script is a game of Dragon Isles written down: settings, then keys and mouse at certain steps. `tools/isle/pascal_trace` plays it on
the original Pascal, in DOSBox-X, and `isle_trace_main` on the C game. Both write their whole state at every step, and
`tools/isle/trace_compare` reports the first difference.

    tools/isle/pascal_trace tests/isle/traces/idle1.txt --out /some/folder

A step is a wait: one of the clock, that is a turn of the game or a picture of a scene, or a choice of the player. `#` starts a
comment. Settings come first, one a line:

| setting | meaning (without it) |
|---|---|
| `seed N` | the random seed (1) |
| `card adlib`, `card speaker` | the sound card (adlib) |
| `hebrew` | the language (English) |
| `mouse` | there is a mouse (keys only) |
| `detail N` | 1 to 3 (3) |
| `fast` | fast scrolls |
| `intro` | play the opening first (the main menu at once) |
| `island N` | a new game at once at this island, without its screens; the trace ends when that game does |
| `race N`, `flag N` | the player's, for `island` (1 and 0) |
| `still` | objects and the computer get no turn, and the island is not won |
| `peaceful` | units from Monk to Spy get no turn |

Then lines of `STEP COMMAND NUMBERS`, in the order of the steps:

| command | what happens at that step |
|---|---|
| `D k`, `U k` | a key goes down, up; `k` is its scan code (`KBD.PAS`) |
| `M dx dy` | the mouse moves, in the driver's units: 640 by 200 to a screen, but not to its right and lower edges |
| `B n`, `R n` | a button goes down, up: 0 left, 1 right |
| `W k`, `C x y`, `X` | an answer for the next choice: a key, a click at a place of the picture, the right button |
| `N kind owner x y` | a new unit (18 to 26), or a finished building (27 to 36, 39, 40; fountains, 37 and 38, are never made so) |
| `S money P N`, `S level N`, `S turn N`, `S attack N`, `S years N`, `S score N`, `S fights WON LOST` | sets the player's money, ... |
| `S music N` | switches the music on (1) or off, as only the options menu can: the original's speaker begins without it |
| `S place OBJ X Y`, `S hp OBJ N`, `S strength OBJ N`, `S dragon P X Y` | sets something of an object or a dragon |
| `P` | writes both pages and the palette down |
| `E` | ends the trace; the last line |

Answers wait in a queue, so they can be given long before. A choice without an answer gets Esc; after 60 of those the trace
stops with an error. Both pages are written down at every choice.
A click that hits no button leaves its press waiting, and the window stays open; an answer that no window takes goes to the
next one.

Without `intro` the original has not read its tiles yet, which it needs to load a game from the main menu; so such a script
plays the opening. `load_menu` and `load_play` begin with saved games of the original's players, from
`dragonisles-decomp/orig` (`START_SLOTS` in `tests/isle/tools/test_traces.py`).
