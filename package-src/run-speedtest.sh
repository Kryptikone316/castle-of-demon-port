#!/bin/sh
set -eu

PORT_DIR=/mnt/sdcard/roms/ports/cod-speedtest
cd "$PORT_DIR"
rm -f /mnt/sdcard/cubegm/port_error.txt
# keep the previous run's results when the test is started again
[ -f log.txt ] && mv -f log.txt log.prev.txt

# The test's output goes to log.txt in the port folder, ending with the number
# of "drop frame" messages from the display driver and an exit code line.
rc=0
"$PORT_DIR/speedtest.mipsel" "$PORT_DIR/gamedata" < /dev/null > log.txt 2>&1 || rc=$?
drops=$(grep -c 'drop frame' log.txt || true)
echo "driver 'drop frame' messages: $drops" >> log.txt
echo "EXIT CODE: $rc" >> log.txt
sync
exit "$rc"
