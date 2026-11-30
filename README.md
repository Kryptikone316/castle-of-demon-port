# Castle of Demon for the Datafrog SF3500

A port of **悪魔の城 (Akuma no Shiro, "Castle of Demon") 1.02** by **nemoj** (2005, freeware) to the
Datafrog SF3500 handheld (MIPS, TreeFrogUI).

The original is a Windows program running on nemoj's ZG-Engine 1.6.3. This repository holds a
rewrite of the parts of that engine the game needs, in C, which runs the game's own data files.
It is not made or endorsed by nemoj. **No game files are in this repository.**

## Playing it

The download on the [releases page](https://github.com/Kryptikone316/castle-of-demon-port/releases/latest)
is ready to play: it includes the game's original archive, unchanged, with the author's readme.
Unpack it into the card's `roms/ports/` folder and start **Castle of Demon** from the Ports list.
`package-src/README.txt` (in the download as `README.txt`) has the controls, the extra stages, the
languages and the files the port writes. The game is free; the package must not be sold.

## State

The port's author has played it on the SF3500 and reports it working. The longest logged session,
on the build before the title and pause menus were translated, was about 27 minutes of Stage 1
Reimagined at 28.6 to 30.1 pictures a second, 1.4% of them late, with the sound never running
dry and a clean exit. On the current build the author has checked the translated menus: they fit,
the pause menu changes with the language while paused, the welcome sign's word follows the title
menu's, and English looks as before.

In it: the startup logo, title screen and menus, Continue, User Stage and the ending; stage 1's
maps, camera and health display; the knight's movement, attacks and collisions; signs, saving and
pause; enemies, particles, the wave effect and fades; sound and music; an Options entry above Quit
in the title and pause menus, in each menu's lettering; eleven languages for the signs and the
menus; Stage 1 Mirrored and Stage 1 Reimagined.

Not confirmed: devices other than the SF3500, and the translations other than English by native
speakers.

Every script command and variable the game uses is handled, except one that only tells the
Windows engine to skip pictures on a slow PC. Enemies and most particles have had stress tests
and a look at test pictures but have not been compared with the original. Saves use the port's
own format. Sign and Options text is drawn with the port's own font, so its layout is close to,
not identical to, the original's Windows fonts. Settings are kept in `system.ini` beside the
game archive (`language=english`, `japanese` or one of the codes below, `music=` 0 to 100).

The sign translations in `lang/` are **unofficial translations of nemoj's text, to be removed
if nemoj asks**; see `lang/README.md`.

The languages are those TreeFrogUI offers, less Arabic (the text here is drawn left to right,
one character at a time): English, Japanese, German (`de_DE`), Spanish (`es_ES`), French
(`fr_FR`), Italian (`it_IT`), Polish (`pl_PL`), Brazilian Portuguese (`pt_BR`), Russian
(`ru_RU`), Turkish (`tr_TR`) and simplified Chinese (`zh_CN`). All but English and Japanese
are drafts that no native speaker has looked over. The port's own menu words are in
`src/languages.h`. A translation of the signs is a file `<lang_dir>/stage1.<code>.txt`
(`de`, `es`, `fr`, `it`, `pl`, `pt_BR`, `ru`, `tr`, `zh_CN`), UTF-8, with the marks of the
game's own message files; without it the English one is shown, and without that the
Japanese. The title and pause menus change with the language too: in English they are the game's
own pictures; in the others the port draws the words in the same styles, and each sign that names
the title's "Continue" uses that language's word (in Japanese this changes one line of the game's
own text).

Compared with the original running under Wine, these are pixel-identical, from scripted key
presses, on the PC build and on the MIPS build under QEMU: the steady logo; stage 1's opening,
walking, attacking and jumping; the start of the Demo Stage; and the ending screen. Waving
lettering was checked on its own: each of three of the original's frames is reproduced exactly
by one setting of the wave. On the title screen the differences are the stars, which fall at
random, the menu cursor (deliberately half transparent, see below) and the added Options line
(with it, Start, Continue and User Stage sit one line higher; the word is put together, as the
game loads, from letters in the player's own copy of the title art).

The original's readme says Shift jumps and Z attacks; its scripts do the opposite (Z jumps,
Shift attacks and chooses in menus), and the port follows the scripts. On the handheld, A jumps
and B attacks.

Sound is mixed to one channel and sent to both: the handheld's speakers play only the right
one, so anything on the left alone would be lost (headphones also get one channel).

The port draws 30 pictures a second and runs two of the game's 1/60 s steps in each, so the game
keeps its original speed. Things the original shows only on every other frame are drawn half
transparent instead.

## Stage 1 Mirrored

Also under **User Stage**: stage 1 as its own mirror image, east for west. It is stage 1 itself,
run unchanged: the picture of the world is turned left for right before the words and numbers are
drawn over it, and the left and right keys change places. So the map, the enemies, the jumps and
the boss are exactly stage 1's. Writing stays readable: the on-screen text is not turned (the
numbers over the knight's head move to the mirror's place), the few pictures with lettering are
turned round beforehand, and the one sign that points to the boss has its arrow turned. It keeps
its own saves (`mirror-save0.dat`) and offers **Continue Mirrored**.

`tools/mirrorcheck.c` plays stage 1 and the mirrored stage side by side with the same presses
(left and right changed over), moving the knight round the whole stage. In 180,000 steps the two
games stayed the same to the byte, and the mirrored picture turned back matched stage 1's pixel
for pixel (words left out of both).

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
`src/level.c` builds the level as the stage loads. Stage 1's areas are bordered by squares the
camera stops at and the knight walks through; in a rebuilt level every such square that is not
a way into another area counts as solid, so he cannot get inside a border. (An early version let
him, and one could fall down inside a border to a passage with no way back.) The builder refuses
a recipe with an opening in a floor or side that has nothing beyond it. The game looks for the
recipe in `levels/` beside `lang/`; without it, User Stage does not offer this level.

The level can be walked both ways: from everywhere the knight can get to, he can go on to the
boss and back to where he began, so any screen can be reached from any other. (Single drops
inside the Maze are still one way; the Maze has a way back round.) The checker below finds this,
and also routes to all the signs, coins and the boss, which it replays (signs and boss) with
every object present and the knight's damage off. That shows it can be got through, not how hard
it is to survive. (Standing right in a doorway between two screens, the knight is just off the view, as in stage 1;
a step either way shows him.) Stage 1 itself, and so Stage 1 Mirrored, are left as the game made
them: the same check finds one drop there with no way back, in the western caves.

## Building

    ./build.sh            # PC build with no window, for testing (build-host/)
    ./build.sh sf3500     # handheld build (build-sf3500/*.mipsel)

The handheld build needs a Codescape `mips-mti-linux-gnu` toolchain from Buildroot with a glibc
sysroot; point `SF3500_TC` at its `host` folder. It links only libc, libm, libdl and libpthread.
After it, `./package.sh <2934-akumanoshiro.zip> [boxart.png]` assembles the ready-to-play download.

`tools/reach.c` checks that stage 1 can be finished: it searches for routes with the game's own
engine, replays them with every object present and only the knight's damage switched off, then
fights the boss. As of this writing it reaches all 11 signs and the boss and arrives at the
ending (about 6 minutes of game time). It says nothing about how hard the game is to survive.
It also lists any place from which the knight cannot get on to the boss or back to the start
(a trap, or a drop with no way back), and keeps the network of places it searched.
`python3 tools/ways.py <folder> [recipe]` reads that and lists every part of the stage that can
only be left one way.
Build it like the test runner and run `reach <game.zip> 5 <folder>` (about 18 minutes on 8
cores; add `replay` to replay saved routes). With `COD_LEVEL=<recipe>` it checks a rebuilt
stage instead. For work on a recipe, `reach <game.zip> 5 <folder> region "x y" <area>...`
explores a few areas from a square in about a minute (then `tools/ways.py`),
`reach <game.zip> 5 <folder> areas` walks it area by area, asking of each pair the way back and
on, and `REACH_PUT="x y"` tests the way out of a dead end (see the comments in the file). Its boss fighter looks only a little way ahead; a lost fight is tried
again, up to five times.

`tools/signfit.c` types out every sign in every language with the game's own engine and
reports text that would fall off the board, or lines the board's width wraps; build it like the
test runner and run `signfit <game.zip> <translations folder> [pictures folder]`.

The letters of the translated title and pause menus, `src/font_menu.h`, are made by
`python3 tools/bakemenu.py` from the words in `src/languages.h`, with DejaVu Condensed Bold and
Noto Sans CJK Bold (it names the variables for their files). Run it again after changing those
words.

The font in `src/font_msg.h` is made by `python3 tools/bakefont.py <unpacked game> <translation
files>`, from Noto Sans CJK Bold and, for Polish and Turkish, Noto Sans Bold (`COD_FONT` and
`COD_FONT_LATIN` name the files). Latin letters to U+017F and Russian ones are always
included; for new Japanese or Chinese characters it has to be run again.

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
| `lang/` | translations of the signs (unofficial: see `lang/README.md`) |
| `docs/ENGINE-NOTES.md` | the data formats and engine behaviour |
| `package-src/`, `package.sh` | the player's readme, notices, licences and launch scripts; assembles the download |

Some research scripts need local reference material that is not distributable and so is not here:
a disassembly of the game's `zg.exe` (`re/zg.asm`, from `objdump -d -M intel --no-show-raw-insn`)
and, for command names, files from nemoj's ZGE (`re/zge-ref/`).

## Licence

The port's own code is under the MIT licence (`LICENSE`). Third-party code keeps its own terms;
see `NOTICE.md`. The licence says nothing about the game, which stays nemoj's, nor about the
translations of its signs in `lang/`.
