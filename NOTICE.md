# Credits and third-party material

The MIT licence in `LICENSE` covers this port's own code. It does not cover the game, the
translations of its text, or the third-party code listed below, which keep their own terms.

## The game
悪魔の城 and its graphics, scripts, maps and music are by **nemoj**, who keeps the copyright. The
game is freeware; its readme asks that the readme go with any copy. Its sound effects are from
ザ・マッチメイカァズ. None of these files are part of this repository.

## Translations of the signs
The files in `lang/` are unofficial translations of nemoj's text, to be removed if nemoj asks
(`lang/README.md`).

## ZG-Engine
The engine here is a new implementation written from the behaviour of the game's `zg.exe`
(ZG-Engine 1.6.3, by nemoj), worked out by reading its machine code and comparing the two programs'
pictures. Command and variable names follow nemoj's ZGE. No code or files from ZG-Engine or
ZG-Editor are included.

## Third-party code in `src/`
- `third_party/stb_image.h`: stb_image by Sean Barrett and others, public domain or MIT (text at
  the end of the file).
- `third_party/dr_mp3.h`: dr_mp3 by David Reid, based on minimp3; public domain or MIT-0 (text at
  the end of the file).
- `third_party/stb_truetype.h`: stb_truetype by Sean Barrett and others, public domain or MIT;
  used only by `tools/bakefont.c` to make the font below.
- `font_menu.h`: pictures of the letters of the translated title and pause menus, rendered from
  DejaVu Sans and Serif Condensed Bold (`licenses/DejaVu-LICENSE.txt`) and Noto Sans CJK Bold
  (`licenses/OFL-NotoSansCJK.txt`).
- `font_msg.h`: pictures of the characters the signs and the port's menus need, rendered from
  Noto Sans CJK Bold, Japanese and simplified Chinese cuts (c) 2014-2021 Adobe
  (`licenses/OFL-NotoSansCJK.txt`), and, for Polish and Turkish, from Noto Sans Bold,
  copyright 2015 Google LLC (`licenses/OFL-NotoSans.txt`); both SIL Open Font License 1.1.
- `third_party/font8x8_basic.h`: the font8x8 basic table by Daniel Hepper, public domain.
- `sf3500/hwdisp.c`, `hwdisp.h`, `joykey.c`, `joykey.h`, `tfenv.h`: display and gamepad glue,
  derived from TreeFrogUI's pico286 SF3000 patch.
- `sf3500/hwaudio.c`, `hwaudio.h`: sound output glue following picoarch (by way of TreeFrogUI),
  as used by this author's other SF3500 ports.

## Design
The platform layer's layout, the controls and the frame pacing follow the SF3500 port of Hydra
Castle Labyrinth (https://github.com/Kryptikone316/hydracastlelabyrinth, branch `sf3500`).
