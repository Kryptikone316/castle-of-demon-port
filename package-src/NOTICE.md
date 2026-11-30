# Notice

This package is an unofficial port of 悪魔の城 (Castle of Demon) 1.02 to the Datafrog SF3500. It is
not made or endorsed by nemoj. It is free and must not be sold.

* **The game** is by **nemoj**, who keeps the copyright. `gamedata/2934-akumanoshiro.zip` is the
  original archive, unchanged (1,848,790 bytes, SHA-256
  `736ed2a8ac3f4ad104c8aa9a72791f6c8c1d8301377ca6dea93d7ac008cc793e`): the game, its readme and
  nemoj's ZG-Engine program (`zg.exe`, which this port does not run). The readme calls the game
  freeware and asks that the readme go with any copy; it is inside the archive, and a byte-for-byte
  copy is beside this file as `readme-akumanoshiro.txt` (Japanese, Shift-JIS). The manual of nemoj's
  ZG-Editor says that passing on games made with ZG-Engine is free. The sound effects are from
  ザ・マッチメイカァズ and are included only as part of the game. Do not take the game's pictures or
  sounds out of it to publish them separately.
* **`castleofdemon.mipsel`** is a new engine written for this port from the behaviour of ZG-Engine
  1.6.3. No code from ZG-Engine or ZG-Editor is in it. MIT licence (`licenses/port-mit.txt`); source:
  https://github.com/Kryptikone316/castle-of-demon-port (in the ports collection, the `source/`
  submodule).
* **Stage 1 Mirrored and Stage 1 Reimagined** are made while the game runs, from the player's copy
  of the game. `levels/reimagined.lvl` is the port's recipe and holds none of the game's map.
* **Translations.** The files in `lang/` are unofficial translations of nemoj's text, to be removed
  if nemoj asks (`lang/README.md`). The port's MIT licence does not cover them.
* **Built in:** stb_image (public domain or MIT), dr_mp3 (public domain or MIT-0), the font8x8 basic
  table (public domain). The letters of the signs and menus are pictures rendered from Noto Sans CJK
  Bold and Noto Sans Bold (SIL Open Font License 1.1) and, for the translated title and pause menus,
  DejaVu Sans and Serif Condensed Bold (the DejaVu fonts licence). Texts are in `licenses/`.
* The display, audio and gamepad glue is derived from TreeFrogUI's pico286 SF3000 patch and
  picoarch's SF3000 code.
* The box art (a floppy-disk illustration with the game's title) was supplied by the port author and
  is used only to identify the game.
* This software is provided as-is, without warranty of any kind. Use at your own risk.
