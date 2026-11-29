# Castle of Demon, SF3500 port (work in progress)

A port of **悪魔の城 (Akuma no Shiro, "Castle of Demon") 1.02** by **nemoj** (2005, freeware) to the
Datafrog SF3500 handheld (MIPS, TreeFrogUI).

The original is a Windows program running on nemoj's ZG-Engine 1.6.3. This repository holds a
rewrite of the parts of that engine the game needs, in C, which runs the game's own data files.
It is not made or endorsed by nemoj. **No game files are in this repository.**

## State

| Works | Not yet |
|---|---|
| Reading the game straight from its original ZIP archive | Sound output |
| Startup logo, title screen, menu | Particles (the title's stars) |
| The script commands those use | Stage maps in the engine, and the commands stages need |
| | Saving and loading, options menu, languages |

The stages load but cannot be played yet. Compared with the original running under Wine, the
steady startup logo is pixel-identical, and on the title screen the differences are the missing
stars and the menu cursor, which is deliberately drawn half transparent (see below).

The port draws 30 pictures a second and runs two of the game's 1/60 s steps in each, so the game
keeps its original speed. Things the original shows only on every other frame are drawn half
transparent instead.

## Building

    ./build.sh            # PC build with no window, for testing (build-host/)
    ./build.sh sf3500     # handheld build (build-sf3500/*.mipsel)

The handheld build needs a Codescape `mips-mti-linux-gnu` toolchain from Buildroot with a glibc
sysroot; point `SF3500_TC` at its `host` folder. It links only libc, libm, libdl and libpthread.

Run it with the folder that holds the game's ZIP archive: `castleofdemon <folder>`.

## Layout

| Path | Contents |
|---|---|
| `src/` | engine (`engine.c`, `vm.c`), data loading (`data.c`, `zg.c`), drawing (`gfx.c`) |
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
