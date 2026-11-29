# ZG-Engine 1.6.3 as used by Castle of Demon

Worked out from `zg.exe` and the game's files; behaviour marked "checked" was compared with the
original. Addresses are virtual addresses in that `zg.exe`.

## Files
- `scene.scn`: 32-bit count, then entries of 136 bytes: scene number, kind, path[128] (cp932,
  backslashes, upper case; look up ignoring case). Kinds: 100 PNG, 200 WAV, 300 MP3, 500 map,
  600 events, 700 text; scene 0 holds settings. Scenes: 1 logo, 2 title, 3 ending,
  4 user stage, 5 stage 1, 6 stage 2. Images are numbered from 0 in list order within a scene.
- `.evd`: 32-bit (size of the .evt + 1), then bytes where `00 n` means n zero bytes (checked:
  identical to the shipped `.evt` copies).
- `.evt`: 24-byte header (total events, drawing events, data events, character events, first
  character id, character count), records of 1032 bytes (the file may hold more than `total`),
  20 bytes (screen rectangle and a last word). Ids: drawing events, then data, then characters.
- `.map`: 32-byte header (width, height, tile size, ...), then one byte per tile, row by row.
  Tile n is at (n%16*32, n/16*32) of the tile image; 0 is empty; colours with R, G and B all
  below 16 are transparent (checked: stage 1's opening matches the original apart from sprites).

## Records
The engine's running object is the record itself. First word: state (400 active, 300 asleep,
100 dead, 200 data event). Field offsets are listed in `src/zg.h`; the event kind is at 0x404
(1 character, 11 character drawing, 12 map drawing, 15 particle drawing).
A data event holding a script has, from byte 4, up to 50 lines of five 32-bit words: command,
a, b, c, d. Line numbers in jumps count from 0. A command's number is its line in ZGE's command
list. Variable numbers: 1-99 built in, 100- b, 200- i, 300- l, 400- f, 500- g (global).
Integer variables truncate toward zero. Constants in scripts are stored times 100.
`!=`, `==`, `>=`, `<=` compare in hundredths; `>` and `<` compare the values.

## A frame (loop at 0x40b780)
1. Characters with state >= asleep act, in id order (table by kind at 0x8bc970).
2. Frame-skip check, else the every-other-frame flag flips.
3. Drawing events with state >= asleep, in id order: each runs its own action; if active, every
   active character of its layer takes its new position (cXpos = cXnpos), gets a screen position
   (position minus the floored position of the drawing event) and is drawn, in id order.
A scene change takes effect after the frame. Characters flagged cDataCp keep their b, i, l and f
variables into the next scene.

## Actions (table at 0x8655dc)
0 initialise once; 1 run script, applying cXadd/cYadd/cZadd *before* the script; 3 run script
without that; 6 animate then sleep; 8 animate in a loop. Initialising (init_pos, 0x41ca00) sets
cScrCnt to 1 and cNowFlg to 0, restores the initial position and source rectangle, and clears
movement and animation. cScrCnt counts script runs while active.

## Animation (0x40c2f0)
The animation data event holds, from byte 0x14, the last frame number of each pattern in turn.
Frames sit `perrow` (record 0xc8) to a row of the image. cRetVal becomes 0 when a pattern starts
over.

## Collision and movement commands (see `src/collision.c`, `src/vm.c`)
- Boxes are the hit rectangle at the next position (cXnpos) or the last drawn one (cXpos).
  Which side was met is always judged from the last positions.
- `hit_evt`: rectangle test with a 0.99 pixel margin.
- `hit_evt_act`: pushes self out with a 1 pixel gap. With several contacts only single sides
  act, and only if the push goes the right way; with one contact, corners favour top, then bottom.
- `map_hit_act`: a side counts when a solid tile now covered lay beyond that side before. Self is
  put back against the tile it was in (0.5 pixel short on the right and bottom). For two sides
  each edge is tried without the shared corner; a corner alone gives way on the slower axis.
- `map_hit_slp`: slope y = a - n x inside one tile number, tested at the bottom centre; it only
  lifts.
- `yoko_move`: when slowing down, the speed may cross zero and be taken back again before it
  settles. The knight's slide during an attack depends on it.
- `get`: event 0 means the next event, below 0 the previous one.
- The map header: width, height, tile size, tile image number, ... and the screen size in tiles.
- Number drawing shows variable l0 right aligned at the object.

## Stopping, signs and saving
- `all_stop` / `all_run` swap an object's action for an empty one and back: 1<->4, 3<->5,
  6<->7, 8<->9 (characters and drawing events; with target 0, every event but the caller).
- `show_msg` draws into the picture of the object running it, inside its hit box; with the
  background flag the next image of the scene is behind the text. State variable: -1 reset,
  0 typing, 1 page wait, 2 pause, 3 end. Message codes used by this game: `%%` `%p` `%fl`
  `%fm` `%fs`.
- `save_data` and `load_data` act after the frame.

## Drawing methods used by the characters
0 normal, 8 wave, 12 random line offset, 14 every other frame, 22 number, 40 none.

## A trap when reading zg.exe
The command table (0x4662e8) is filled at start-up. `play_sound`'s slot is stored and then
replaced by an empty handler on a branch; the real handler is 0x432970.
