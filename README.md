# Castle of Demon, SF3500 port (work in progress)

A port of **悪魔の城 (Akuma no Shiro, "Castle of Demon") 1.02** by **nemoj** (2005, freeware) to the
Datafrog SF3500 handheld (MIPS, TreeFrogUI).

The original is a Windows program running on nemoj's ZG-Engine 1.6.3. This repository holds a
rewrite of the parts of that engine the game needs, in C, which runs the game's own data files.
It is not made or endorsed by nemoj. **No game files are in this repository.**

## State

| Works | Not yet |
|---|---|
| Reading the game straight from its original ZIP archive | |
| Startup logo, title screen, menu, Continue | |
| Stage maps, the camera, the health display | Wave drawing; options menu |
| The knight: walking, jumping, attacking, collision with walls, floors and objects | |
| Signs (Japanese; English if a translation file is present), saving, pause | |
| Enemies' script commands: moving, aiming, waking, going back to sleep | |
| Particles: title stars, sword sparks, bursts, gas jets and the damage they do | |
| Sound: the game's effects and music (on the handheld build; not yet heard on the device) | |

Every script command the game uses is written. Enemies and particles have had stress tests
and a look at test pictures; apart from the title stars (same look and density) they have not
been compared with the original. It is not ready to play through. Saves use the port's own format. Sign text is drawn with the
port's own font, so its layout is close to, not identical to, the original's Windows fonts. The
language is set in `system.ini` beside the game archive (`language=english` or `japanese`, and
`music=` 0 to 100 for the music volume); an
English translation is not part of this repository.

Compared with the original running under Wine, pictures of the
steady logo, the opening of stage 1, walking, attacking and jumping are pixel-identical (all
reproduced from scripted key presses, on the PC build and on the MIPS build under QEMU). On the
title screen the differences are the stars, which fall at random, and the menu cursor, which
is deliberately drawn half transparent (see below).

The original's readme says Shift jumps and Z attacks; its scripts do the opposite (Z jumps,
Shift attacks and chooses in menus), and the port follows the scripts. On the handheld, A jumps
and B attacks.

Sound is mixed to one channel and sent to both: the handheld's speakers play only the right
one, so anything on the left alone would be lost (headphones also get one channel).

The port draws 30 pictures a second and runs two of the game's 1/60 s steps in each, so the game
keeps its original speed. Things the original shows only on every other frame are drawn half
transparent instead.

## Building

    ./build.sh            # PC build with no window, for testing (build-host/)
    ./build.sh sf3500     # handheld build (build-sf3500/*.mipsel)

The handheld build needs a Codescape `mips-mti-linux-gnu` toolchain from Buildroot with a glibc
sysroot; point `SF3500_TC` at its `host` folder. It links only libc, libm, libdl and libpthread.

`tools/test.sh` plays scripted key presses and saves pictures; `tools/fuzz.sh` plays every scene
with random keys under AddressSanitizer. Both take the game archive from `COD_ZIP` or `gamedata/`.

Run it with the folder that holds the game's ZIP archive: `castleofdemon <folder>`.

## Layout

| Path | Contents |
|---|---|
| `src/` | engine (`engine.c`, `vm.c`, `collision.c`, `particle.c`, `trig.c`), data loading (`data.c`, `zg.c`), drawing (`gfx.c`), sound (`sound.c`) |
| `src/PHL.h`, `src/sf3500/`, `src/host/` | platform layer, laid out like the Hydra Castle Labyrinth port |
| `src/speedtest.c`, `src/ratelab.c` | device tests used to choose the picture rate |
| `tools/` | test runners, picture comparison and research scripts |
| `docs/ENGINE-NOTES.md` | the data formats and engine behaviour |

Some research scripts need local reference material that is not distributable and so is not here:
a disassembly of the game's `zg.exe` (`re/zg.asm`, from `objdump -d -M intel --no-show-raw-insn`)
and, for command names, files from nemoj's ZGE (`re/zge-ref/`).

## Licence

The port's own code is under the MIT licence (`LICENSE`). Third-party code keeps its own terms;
see `NOTICE.md`. The licence says nothing about the game, which stays nemoj's.
