/* headless <game.zip> <steps> <keys> <shots> <outdir> [watch]
 * keys:  "from-to:name+name,..."  names up right down left b1 (Shift: attack, decide) b2 (Z: jump) b3 (X: pause)
 * shots: "step,step,..."          pictures saved as outdir/stepNNNNN.ppm
 * Prints scene changes, sound requests and, with watch="id:var,...", values.
 * COD_WAV=file writes the sound the game would make.
 * COD_MENU=1 adds the port's menus (off, so pictures can be compared with the
 * original's); with it, COD_LEVEL_FILE=recipe offers that level under User
 * Stage. COD_LEVEL=recipe rebuilds stage 1 from the start, and COD_MIRROR=1
 * plays it mirrored (with COD_MENU, only until the title is reached). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "engine.h"
#include "languages.h"
#include "menu.h"
#include "sound.h"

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
	g.language = ZG_ENGLISH;       /* COD_LANG: jp, or a code of languages.h */
	if (getenv("COD_LANG")) {
		for (int i = 0; i < ZG_LANGUAGES; i++)
			if (!strcmp(getenv("COD_LANG"), zg_languages[i].code)) g.language = i;
		if (!strcmp(getenv("COD_LANG"), "jp")) g.language = ZG_JAPANESE;
	}
	g.lang_dir = getenv("COD_LANG_DIR") ? getenv("COD_LANG_DIR") : "lang";
	g.save_dir = getenv("COD_SAVE_DIR") ? getenv("COD_SAVE_DIR") : argv[5];
	g.level = getenv("COD_LEVEL");
	g.mirror = getenv("COD_MIRROR") != NULL;
	long steps = atol(argv[2]);
	FILE *wav = NULL;
	if (getenv("COD_WAV") && !sound_open() && (wav = fopen(getenv("COD_WAV"), "wb")) != NULL) {
		static const unsigned char head[44] = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ',
			16,0,0,0, 1,0, 2,0, 0x80,0xbb,0,0, 0,0xee,2,0, 4,0, 16,0, 'd','a','t','a', 0,0,0,0 };
		fwrite(head, 1, sizeof(head), wav);
	}
	int last_scene = 1;
	for (long s = 1; s <= steps && !g.quit; s++) {
		int want = listed(argv[4], s);
		static PortMenu menu;
		unsigned held = keys_at(argv[3], s), for_game = held;
		int frozen = 0;
		if (getenv("COD_MENU")) {
			if (s == 1) {
				menu_init(&menu, 100);
				menu.level = getenv("COD_LEVEL_FILE");
				menu.mirror = 1;
			}
			frozen = menu_step(&menu, &g, held, &for_game);
			if (menu.open != 0 && menu.changed) {
				printf("step %ld: options: language %d music %d\n", s, g.language, menu.music);
				menu.changed = 0;
			}
		}
		if (!frozen) zg_game_step(&g, for_game, want ? &screen : NULL);
		else g.naudio = 0;
		if (getenv("COD_MENU") && want) menu_draw(&menu, &g, &screen);
		if (wav) {              /* one step is 800 samples at 48000 a second */
			int16_t block[800 * 2];
			for (int i = 0; i < g.naudio; i++) sound_event(&g.audio[i]);
			sound_mix(block, 800);
			fwrite(block, 4, 800, wav);
		}
		static const char *const kinds[] = { "music", "sound", "stop music", "music volume" };
		for (int i = 0; i < g.naudio; i++)
			printf("step %ld: %s %d %d (scene %d)\n", s, kinds[g.audio[i].kind], g.audio[i].id,
			       g.audio[i].loop, g.audio[i].scene);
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
	if (wav) {
		const long bytes = ftell(wav) - 44;
		const unsigned sizes[2] = { (unsigned)bytes + 36, (unsigned)bytes };
		fseek(wav, 4, SEEK_SET); fwrite(&sizes[0], 4, 1, wav);
		fseek(wav, 40, SEEK_SET); fwrite(&sizes[1], 4, 1, wav);
		fclose(wav);
	}
	zg_save_wait();
	printf("ended after %ld steps in scene %d%s\n", g.steps, g.scene.id, g.quit ? " (game asked to quit)" : "");
	return 0;
}
