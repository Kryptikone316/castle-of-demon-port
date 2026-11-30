#!/bin/bash
# tools/fuzz.sh [steps] [seeds] : play every stage with random keys under AddressSanitizer and UBSan.
cd "$(dirname "$0")/.."
ZIP=${COD_ZIP:-$(ls gamedata/*.zip 2>/dev/null | head -1)}
mkdir -p build-host
cat > build-host/fuzz.c <<'C'
#include <stdio.h>
#include <stdlib.h>
#include "data.h"
#include "engine.h"
#include "sound.h"
#include "menu.h"
int main(int argc, char **argv)
{
	static ZgGame g; static uint16_t px[640 * 480]; Surface s = { 640, 480, px };
	const char *level = getenv("COD_LEVEL");        /* a rebuilt stage 1, if given */
	if (data_open(argv[1]) || zg_game_start(&g, level || getenv("COD_MIRROR") ? 1 : atoi(argv[2]))) return 2;
	const int mirror = getenv("COD_MIRROR") != NULL;
	if (level || mirror) {
		g.level = level;
		g.mirror = mirror;
		if (zg_change_scene(&g, atoi(argv[2]))) return 2;
	}
	g.save_dir = argv[5];
	static int16_t mixed[800 * 2];
	if (sound_open()) return 3;
	srand((unsigned)atoi(argv[3])); long steps = atol(argv[4]); unsigned keys = 0;
	for (long i = 0; i < steps && !g.quit; i++) {
		if (rand() % 12 == 0) keys = (unsigned)rand() & (K_UP | K_RIGHT | K_DOWN | K_LEFT | K_B1 | K_B2 | (rand() % 20 ? 0 : K_B3));
		static PortMenu menu; unsigned for_game;
		if (!i) {
			menu_init(&menu, 100);
			menu.level = "levels/reimagined.lvl";   /* offered under User Stage */
			menu.mirror = 1;
		}
		if (!menu_step(&menu, &g, keys, &for_game)) zg_game_step(&g, for_game, (i & 1) ? &s : NULL);
		else g.naudio = 0;
		if (i & 1) menu_draw(&menu, &g, &s);
		for (int k = 0; k < g.naudio; k++) sound_event(&g.audio[k]);
		sound_mix(mixed, 800);
	}
	sound_close(); zg_game_stop(&g); data_close(); return 0;
}
C
gcc -O1 -g -std=gnu99 -fsanitize=address,undefined -fno-sanitize-recover=undefined -Isrc -o build-host/fuzz build-host/fuzz.c src/engine.c src/vm.c src/collision.c src/message.c src/save.c src/level.c src/sound.c src/menu.c src/particle.c src/trig.c src/zg.c src/gfx.c src/data.c -lm -lpthread || exit 1
SAVES=$(mktemp -d "$PWD/build-host/fuzz-saves.XXXXXX")
# with COD_LEVEL or COD_MIRROR set, only stage 1
SCENES="5 6 4 2 3 1"; [ -z "${COD_LEVEL:-}${COD_MIRROR:-}" ] || SCENES=5
for scene in $SCENES; do for seed in $(seq 1 ${2:-3}); do
  if build-host/fuzz "$ZIP" $scene $seed ${1:-6000} "$SAVES" > build-host/fuzz-$scene-$seed.log 2>&1; then echo "scene $scene seed $seed ok"
  else echo "scene $scene seed $seed FAILED:"; grep -m8 -E "ERROR|runtime error|#[0-9]" build-host/fuzz-$scene-$seed.log; fi
done; done
cat build-host/fuzz-*.log | grep -o "command [0-9]* not implemented" | sort -u -k2 -n | awk '{print $2}' | tr '\n' ' ' | sed 's/^/commands met but not written yet: /'; echo
