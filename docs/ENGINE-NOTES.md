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

## Events taken from another file (zg.exe 0x40bfc0)
An event of kind 5 holds a first event id (at byte 4), a count (byte 8) and a path to another
scene's `.evd` (bytes 0x384-0x403, space padded). When the scene loads, `count` records from
`first` in that file are copied over this event and those following it, whatever its state.
The user stage and stage 2 take their drawing events, scripts and animations from stage 1;
without this they draw nothing. (Stage 1 ends at the ending scene; nothing placed in these
stages leads to stage 2.)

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
- Scripts set the `msg_*` settings only on their first run, and the port keeps them outside its
  save. When they are missing (Continue in a fresh run of the program) they are read back from
  the showing object's script; without this the message never types and the game stays stopped.

## Commands the enemies use
- `add`, `mul`, `div`, `dec` store into their first operand (a fourth operand, set on one `dec`
  line in this game, is ignored by 1.6.3; later ZGE versions give it a meaning).
- Random numbers are Microsoft's `rand` (0..32767) spread over the given range.
- Directions count clockwise from up, 16 or 64 to the circle. `16way`/`64way` take movement from
  integer tables (x10000) and store the angle in 256ths. `16angle`/`64angle` give the direction
  from this object's centre to the target's (next positions); aimed at itself, an object gets the
  direction from its next position back to its current one. A zero distance is direction 0.
  `tools/maketrig.py` generates `src/trig_tables.h`; given a `zg.exe`, it first checks the movement
  tables against the engine's. The port calls no `atan2` while playing.
- `act_sleep` wakes sleeping characters of an id range; modes 1-4 place each at this object
  (top left or centre, with or without its movement). A count of 0 means no limit.
- `sleep_screen` puts an object to sleep once it is further than a margin outside a drawing
  event's view.
- `anim` steps toward a pattern's last frame and stays there; its variable gets 0 waiting,
  1 stepped, 2 began, 3 at the end.
- `get_mapcid` / `let_mapcid` read and change the map's tiles while playing.
- `flash` fills the screen during the update pass, which the drawing pass then covers.
- `div` by zero is skipped in the port (the original does not check).

## Sound (see `src/sound.c`)
- `scene.scn` kind 200 (WAV: PCM, 8 or 16 bit, mono, 11-44 kHz) and kind 300 (MP3). A command
  names a sound by its place among the current scene's own entries of that kind.
- `play_sound` (13): sound a (or var b), looping if c. Each effect has a set of copies used in
  turn; the number appears to be 1 here (read from part of the calling code), so playing one
  again restarts it. The port gives each effect one voice.
- `play_audio` (2) / `stop_audio` (3): the one piece of music. A scene change stops it.
- `set_aud_vol` (155): volume 0..10000 (var d, or c); for MP3 it sets the music playing now,
  whichever a names. The pause menu uses 7000 and 10000. The port starts new music at full.
- The port checks its mixer against ffmpeg: music matches at 0.98 or better.

## Screen fade and wave
- Variable 92, `sScrOut`: after the frame is drawn, -31..31 fades the whole screen (0x42ebd0):
  per colour, in five bits, the level is added and stops at 31 (white) or taken away and stops
  at 0 (black). It carries over a scene change: the ending fades in from the level the "Clear!!"
  script left. Variable 95, `sFrmSkp`, allows skipping pictures and is ignored by the port.
- Draw method 8 (0x42dea0): each source line is shifted sideways by
  trunc(cos(phase + line / dWaveSz degrees) x dWaveWt); with dWaveMd non-zero every other line
  is mirrored (this version has no vertical wave). phase (float, record 0x34) grows by
  dWaveSp x seconds per frame and wraps at 360; the sign is kept at record 0x30.

## Particles (see `src/particle.c`)
A particle drawing event (kind 15, handled at 0x415800 by its kind alone, never by an action)
keeps its settings in its record; offsets are listed at the top of `particle.c`.
- While ACTIVE it makes new particles every (frame skip + 1) frames; `particle`/`particlev`
  set position, count (and direction) and make them at once. "Once" events go to sleep after
  making them. Sleeping events keep moving and drawing what is alive.
- A particle's counter starts at 1 and counts frames; past the lifetime it becomes
  -1 - history and counts back up to 0, when the slot is free. Colour fades linearly with it.
- Positions are relative to the sync event: with the map flag, minus its position (scrolling),
  otherwise the sync character's centre.
- Movement used: 3 gravity with map collision, 4 vector (turn and speed change), 5 natural
  (gravity plus random gusts while slow), 6 natural with map collision, 10 gather.
  Map collision judges sides like `map_hit_act`, with a point 2 pixels wide.
- Drawing used: 4 paper (five dots in a short random walk), 9 grain (alternates + and dot;
  the port draws the arms half transparent), 10 dust (three scattered dots), 14 line from the
  last position, 15 2x2 shard, 16 character, 18 character animated once over the lifetime.
- `hit_particle_ref`: counts particles within reach of the caller's box; removes them or
  reflects them with a speed factor.
- Not written, because this game does not use them: other movement and drawing styles,
  history, ring-shaped starting areas, aiming at creation.

## Drawing methods used by the characters
0 normal, 8 wave, 12 random line offset, 14 every other frame, 22 number, 40 none.

## A trap when reading zg.exe
The command table (0x4662e8) is filled at start-up. `play_sound`'s slot is stored and then
replaced by an empty handler on a branch; the real handler is 0x432970.
