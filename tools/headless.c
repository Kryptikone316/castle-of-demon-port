/* headless <game.zip> <steps> <keys> <shots> <outdir> [watch]
 * keys:  "from-to:name+name,..."  names up right down left b1 (Shift: attack, decide) b2 (Z: jump) b3 (X: pause)
 * shots: "step,step,..."          pictures saved as outdir/stepNNNNN.ppm
 * Prints scene changes, sound requests and, with watch="id:var,...", values. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "engine.h"

static const struct { const char *name; unsigned bit; } names[] = {
	{"up", K_UP}, {"right", K_RIGHT}, {"down", K_DOWN}, {"left", K_LEFT},
	{"b1", K_B1}, {"b2", K_B2}, {"b3", K_B3}, {"b4", K_B4} };

static unsigned keys_at(const char *spec, long step)
{
	unsigned k = 0;
	char copy[4096];
	snprintf(copy, sizeof(copy), "%s", spec);
	for (char *part = strtok(copy, ","); part; part = strtok(NULL, ",")) {
		long a, b; char list[128];
		if (sscanf(part, "%ld-%ld:%127s", &a, &b, list) != 3 || step < a || step > b) continue;
		for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
			if (strstr(list, names[i].name)) k |= names[i].bit;
	}
	return k;
}

static int listed(const char *spec, long v)
{
	for (const char *p = spec; *p; ) {
		if (atol(p) == v) return 1;
		p = strchr(p, ','); if (!p) break; p++;
	}
	return 0;
}

int main(int argc, char **argv)
{
	static ZgGame g;
	static uint16_t px[640 * 480];
	Surface screen = { 640, 480, px };
	if (argc < 6 || data_open(argv[1]) || zg_game_start(&g, 1)) return 2;
	g.language = getenv("COD_LANG") && !strcmp(getenv("COD_LANG"), "jp") ? ZG_JAPANESE : ZG_ENGLISH;
	g.lang_dir = getenv("COD_LANG_DIR") ? getenv("COD_LANG_DIR") : "lang";
	g.save_dir = getenv("COD_SAVE_DIR") ? getenv("COD_SAVE_DIR") : argv[5];
	long steps = atol(argv[2]);
	int last_scene = 1;
	for (long s = 1; s <= steps && !g.quit; s++) {
		int want = listed(argv[4], s);
		zg_game_step(&g, keys_at(argv[3], s), want ? &screen : NULL);
		for (int i = 0; i < g.naudio; i++)
			printf("step %ld: %s %d loop %d\n", s, g.audio[i].kind == AUDIO_SFX ? "sound" :
			       g.audio[i].kind == AUDIO_MUSIC ? "music" : "stop music", g.audio[i].id, g.audio[i].loop);
		if (g.scene.id != last_scene) { printf("step %ld: now in scene %d\n", s, g.scene.id); last_scene = g.scene.id; }
		if (argc > 6 && want) {
			char copy[512]; snprintf(copy, sizeof(copy), "%s", argv[6]);
			printf("step %ld:", s);
			for (char *p = strtok(copy, ","); p; p = strtok(NULL, ",")) {
				int obj, var; if (sscanf(p, "%d:%d", &obj, &var) == 2 && obj < g.scene.total)
					printf("  [%d].%d=%g", obj, var, zg_var_get(&g, obj, var));
			}
			printf("\n");
		}
		if (want) {
			char path[512]; snprintf(path, sizeof(path), "%s/step%05ld.ppm", argv[5], s);
			FILE *f = fopen(path, "wb");
			if (!f) continue;
			fprintf(f, "P6\n640 480\n255\n");
			for (long i = 0; i < 640 * 480; i++) { unsigned v = px[i]; fputc((v >> 11) << 3, f); fputc(((v >> 5) & 63) << 2, f); fputc((v & 31) << 3, f); }
			fclose(f);
		}
	}
	printf("ended after %ld steps in scene %d%s\n", g.steps, g.scene.id, g.quit ? " (game asked to quit)" : "");
	return 0;
}
