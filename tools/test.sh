#!/bin/bash
# tools/test.sh steps "keys" "shots" [watch] : build the headless runner and run it.
# The game archive is taken from COD_ZIP or gamedata/. Pictures go to wine/compare/engine/.
cd "$(dirname "$0")/.."
ZIP=${COD_ZIP:-$(ls gamedata/*.zip 2>/dev/null | head -1)}
mkdir -p build-host wine/compare/engine
gcc -O2 -std=gnu99 -Wall -Wno-unused-function -Isrc -o build-host/headless tools/headless.c src/engine.c src/vm.c src/collision.c src/message.c src/save.c src/level.c src/sound.c src/menu.c src/particle.c src/trig.c src/zg.c src/gfx.c src/data.c -lm -lpthread \
  2> build-host/headless.log || { grep -m5 error build-host/headless.log; exit 1; }
rm -f wine/compare/engine/*.ppm
build-host/headless "$ZIP" "$1" "$2" "$3" wine/compare/engine $4 2>&1 | grep -v "^data:"
