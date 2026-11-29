#!/bin/sh
set -eu

PORT_DIR=/mnt/sdcard/roms/ports/castleofdemon
# As in the Hydra Castle Labyrinth port: the program runs from gamedata/, where
# the game's original archive lives, so saves stay apart from shipped files.
cd "$PORT_DIR/gamedata"
rm -f /mnt/sdcard/cubegm/port_error.txt
[ -f "$PORT_DIR/log.txt" ] && mv -f "$PORT_DIR/log.txt" "$PORT_DIR/log.prev.txt"

# The port's own output goes to log.txt in the port folder, ending with an
# exit code line, so a problem can be diagnosed from the card.
rc=0
"$PORT_DIR/castleofdemon.mipsel" < /dev/null > "$PORT_DIR/log.txt" 2>&1 || rc=$?
echo "EXIT CODE: $rc" >> "$PORT_DIR/log.txt"
exit "$rc"
