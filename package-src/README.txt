Castle of Demon for the Datafrog SF3500
=======================================

An unofficial port of 悪魔の城 (Akuma no Shiro, "Castle of Demon") 1.02, the
freeware platform game by nemoj (2005). The original is a Windows program on
nemoj's ZG-Engine; this port is a new engine that runs the game's own files.
It is not made or endorsed by nemoj.

Ready to play: the original game archive is included, unchanged, in the
"gamedata" folder, with the author's readme inside it (also copied beside this
file as readme-akumanoshiro.txt, in Japanese, Shift-JIS). The game is free.
This package must not be sold.


INSTALL
-------
Unpack the download into the card's roms/ports/ folder. It holds
"Castle of Demon.sh", the "castleofdemon" folder and the box art in .res.
Start Castle of Demon from the Ports list.


CONTROLS
--------
  D-pad left / right   walk
  D-pad up             read a sign (this saves your game)
  A                    jump
  B                    attack; choose in the game's menus
  START                choose on the title screen; in the game: pause
  SELECT               in the game: pause
  SELECT + START       quit to the front-end

  Options and the User Stage list:  B or START choose, A back,
  D-pad left / right changes a setting.


THE TITLE MENU
--------------
  Start         the game's first stage
  Continue      go on from your last save of it
  User Stage    the game's own Demo Stage, and two stages added by this port:
                  Stage 1 Mirrored     stage 1 as its mirror image
                  Stage 1 Reimagined   an extra level, partly stage 1 turned
                                       round or joined up differently, partly
                                       new, made only from the game's own parts
                Each keeps its own save; "Continue ..." appears once there is
                one. (The first sign says to load with Continue on the title
                screen. That is the game's own text: for these two stages, use
                User Stage.)
  Options       language and music volume (also in the pause menu)
  Quit          back to the front-end


LANGUAGES
---------
Options, Language: English, Japanese (the game's own), German, Spanish, French,
Italian, Polish, Portuguese (Brazil), Russian, Turkish and Chinese
(Simplified). The signs, the Options screen and the User Stage list change; the
title and pause menus are the game's pictures and stay in English.

The sign translations in the "lang" folder are unofficial translations of
nemoj's text, to be removed if nemoj asks. They say what the game's signs say;
the welcome sign names the handheld's buttons in place of the PC's keys.
Those other than English have not been reviewed by a native speaker, and the
same goes for the port's own menu words in those languages.


SAVES, SETTINGS AND LOGS
------------------------
  gamedata/save0.dat          your save of the game (made when you read a sign)
  gamedata/new-save0.dat      ... of Stage 1 Reimagined
  gamedata/mirror-save0.dat   ... of Stage 1 Mirrored
  gamedata/system.ini         language and music volume
  log.txt                     what the port printed on its last run, ending
                              with an exit code; the one before is
                              log.prev.txt. Send both if you report a problem.


GOOD TO KNOW
------------
  * The port draws 30 pictures a second and runs the game at its original speed.
    Things the original shows only on every other picture are drawn half
    transparent.
  * Sound is one channel, sent to both sides: the handheld's speakers play only
    the right one.
  * Tested on the SF3500. The port loads the display driver TreeFrogUI names for
    the device, so others that show pictures the same way should work; they have
    not been tried.


CREDITS
-------
悪魔の城: nemoj. Sound effects: ザ・マッチメイカァズ. The readme says nemoj used
Pixel's Piston Collage for the music.
Port: AthruZ (Kryptikone316). Source and licences:
https://github.com/Kryptikone316/castle-of-demon-port
See NOTICE.md and the licenses folder.
