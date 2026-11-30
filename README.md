# Castle of Demon, SF3500 port (work in progress)

A port of **悪魔の城 (Akuma no Shiro, "Castle of Demon") 1.02** by **nemoj** (2005, freeware) to the
Datafrog SF3500 handheld (MIPS, TreeFrogUI).

The original is a Windows program running on nemoj's ZG-Engine 1.6.3. This repository holds a
rewrite of the parts of that engine the game needs, in C, which runs the game's own data files.
It is not made or endorsed by nemoj. **No game files are in this repository.**

## State

| Works | Not yet confirmed |
|---|---|
| Reading the game straight from its original ZIP archive | A person playing stage 1 through on the handheld |
| Startup logo, title screen, menu, Continue, User Stage, the ending | The latest changes on the handheld |
| Stage maps, the camera, the health display | |
| The knight: walking, jumping, attacking, collision with walls, floors and objects | |
| Signs (Japanese; English if a translation file is present), saving, pause | |
| Enemies, particles, the wave effect, screen fades | |
| Sound: the game's effects and music (handheld build) | |
| An Options entry (language, music volume) on the title and pause menus | |
| Stage 1 Reimagined, an extra level of the port's own (on the PC build) | The extra level played by a person, and on the handheld |

Every script command and variable the game uses is handled, except one that only tells the
Windows engine to skip pictures on a slow PC. Enemies and most particles have had stress tests
and a look at test pictures but have not been compared with the original. Saves use the port's
own format. Sign and Options text is drawn with the port's own font, so its layout is close to,
not identical to, the original's Windows fonts. Settings are kept in `system.ini` beside the
game archive (`language=english` or `japanese`, `music=` 0 to 100); an English translation of
the game's text is not part of this repository.

Compared with the original running under Wine, these are pixel-identical, from scripted key
presses, on the PC build and on the MIPS build under QEMU: the steady logo; stage 1's opening,
walking, attacking and jumping; the start of the Demo Stage; and the ending screen. Waving
lettering was checked on its own: each of three of the original's frames is reproduced exactly
by one setting of the wave. On the title screen the differences are the stars, which fall at
random, the menu cursor (deliberately half transparent, see below) and the added Options line.

The original's readme says Shift jumps and Z attacks; its scripts do the opposite (Z jumps,
Shift attacks and chooses in menus), and the port follows the scripts. On the handheld, A jumps
and B attacks.

Sound is mixed to one channel and sent to both: the handheld's speakers play only the right
one, so anything on the left alone would be lost (headphones also get one channel).

The port draws 30 pictures a second and runs two of the game's 1/60 s steps in each, so the game
keeps its original speed. Things the original shows only on every other frame are drawn half
transparent instead.

## Stage 1 Reimagined

An extra level for after the game: part stage 1 turned round or joined up differently, part new,
using only the game's own tiles and objects. On the title screen, **User Stage** asks which to
play: the **Demo Stage** (the game's own small sample level) or **Stage 1 Reimagined**. It keeps
its own saves (`new-save0.dat`) and, once there is one, the same list offers **Continue
Reimagined**. The title's own Start and Continue are stage 1, as before. (The first sign still
says to load with Continue at the title: it is the game's own text. For this level, use User
Stage.)

The level is a recipe, `levels/reimagined.lvl`: which parts of your own copy of stage 1 go where,
and the new parts as small drawings in the game's tile numbers. It holds none of the game's map.
`src/level.c` builds the level as the stage loads, and refuses a recipe that leaves an opening
the knight could fall out of the world through. The game looks for the file in `levels/` beside
`lang/`; without it, User Stage is the game's own.

The checker below finds routes through it to all 11 signs, all 50 coins and the boss, replays
the sign and boss routes with every object present (knight's damage off), and beats the boss.
That shows it can be got through, not how hard it is to survive.

## Building

    ./build.sh            # PC build with no window, for testing (build-host/)
    ./build.sh sf3500     # handheld build (build-sf3500/*.mipsel)

The handheld build needs a Codescape `mips-mti-linux-gnu` toolchain from Buildroot with a glibc
sysroot; point `SF3500_TC` at its `host` folder. It links only libc, libm, libdl and libpthread.

`tools/reach.c` checks that stage 1 can be finished: it searches for routes with the game's own
engine, replays them with every object present and only the knight's damage switched off, then
fights the boss. As of this writing it reaches all 11 signs and the boss and arrives at the
ending (about 6 minutes of game time). It says nothing about how hard the game is to survive.
Build it like the test runner and run `reach <game.zip> 5 <folder>` (about 18 minutes on 8
cores; add `replay` to replay saved routes). With `COD_LEVEL=<recipe>` it checks a rebuilt
stage instead. For work on a recipe, `reach <game.zip> 5 <folder> areas` walks it one area at a
time and says which join fails, and `REACH_PUT="x y"` tests the way back out of a dead end (see
the comments in the file). Its boss fighter looks only a little way ahead; a lost fight is tried
again, up to five times.

`tools/test.sh` plays scripted key presses and saves pictures; `tools/fuzz.sh` plays every scene
with random keys under AddressSanitizer. Both take the game archive from `COD_ZIP` or `gamedata/`.

Run it with the folder that holds the game's ZIP archive: `castleofdemon <folder>`.

## Layout

| Path | Contents |
|---|---|
| `src/` | engine (`engine.c`, `vm.c`, `collision.c`, `particle.c`, `trig.c`), data loading (`data.c`, `zg.c`), drawing (`gfx.c`), sound (`sound.c`), the port's menu (`menu.c`) |
| `src/PHL.h`, `src/sf3500/`, `src/host/` | platform layer, laid out like the Hydra Castle Labyrinth port |
| `src/speedtest.c`, `src/ratelab.c` | device tests used to choose the picture rate |
| `tools/` | test runners, picture comparison and research scripts |
| `src/level.c`, `levels/` | the extra level: its builder and its recipe |
| `docs/ENGINE-NOTES.md` | the data formats and engine behaviour |

Some research scripts need local reference material that is not distributable and so is not here:
a disassembly of the game's `zg.exe` (`re/zg.asm`, from `objdump -d -M intel --no-show-raw-insn`)
and, for command names, files from nemoj's ZGE (`re/zge-ref/`).

## Licence

The port's own code is under the MIT licence (`LICENSE`). Third-party code keeps its own terms;
see `NOTICE.md`. The licence says nothing about the game, which stays nemoj's.
