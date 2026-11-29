/* Saving and loading (ZGE's save_data and load_data, done at the end of the
 * frame as the original does). The save holds the scene, the global variables,
 * every running object and the maps' tiles, in the port's own format:
 * "CODSAVE1", scene, object count, music, g0..g99, then zero-run packed blocks. */
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAGIC "CODSAVE1"

static void save_path(const ZgGame *g, int slot, char *out, size_t n, const char *suffix)
{
	snprintf(out, n, "%s/save%d.dat%s", g->save_dir ? g->save_dir : ".", slot, suffix);
}

static int put32(FILE *f, int32_t v) { return fwrite(&v, 4, 1, f) == 1; }
static int get32(FILE *f, int32_t *v) { return fread(v, 4, 1, f) == 1; }

/* "00 n" stands for n zero bytes, as in the game's .evd files */
static int put_packed(FILE *f, const uint8_t *p, long n)
{
	if (!put32(f, (int32_t)n)) return 0;
	for (long i = 0; i < n; ) {
		if (p[i]) {
			if (fputc(p[i++], f) == EOF) return 0;
		} else {
			int run = 0;
			while (i < n && !p[i] && run < 255) i++, run++;
			if (fputc(0, f) == EOF || fputc(run, f) == EOF) return 0;
		}
	}
	return 1;
}

static int get_packed(FILE *f, uint8_t *p, long n)
{
	int32_t want;
	if (!get32(f, &want) || want != n) return 0;
	for (long i = 0; i < n; ) {
		int c = fgetc(f);
		if (c == EOF) return 0;
		if (c) {
			p[i++] = (uint8_t)c;
		} else {
			int run = fgetc(f);
			if (run <= 0 || i + run > n) return 0;
			memset(p + i, 0, (size_t)run);
			i += run;
		}
	}
	return 1;
}

static long map_bytes(const TileMap *m) { return (long)m->w * m->h; }

int zg_save(ZgGame *g, int slot)
{
	char tmp[1024], path[1024];
	save_path(g, slot, tmp, sizeof(tmp), ".new");
	save_path(g, slot, path, sizeof(path), "");
	FILE *f = fopen(tmp, "wb");
	if (!f) { fprintf(stderr, "save: cannot write %s\n", tmp); return -1; }
	int ok = fwrite(MAGIC, 8, 1, f) == 1 && put32(f, g->scene.id) && put32(f, g->scene.total)
	         && put32(f, g->music) && fwrite(g->global, sizeof(g->global), 1, f) == 1
	         && put_packed(f, (const uint8_t *)g->obj, (long)g->scene.total * ZG_RECORD);
	for (int i = 0; ok && i < g->scene.nmaps; i++)
		ok = put_packed(f, g->scene.map[i]->cells, map_bytes(g->scene.map[i]));
	if (ok) ok = fflush(f) == 0 && fsync(fileno(f)) == 0;
	if (fclose(f) != 0) ok = 0;
	/* the old save is only replaced by a complete new one */
	if (!ok || rename(tmp, path) != 0) {
		fprintf(stderr, "save: writing %s failed\n", path);
		remove(tmp);
		return -1;
	}
	fprintf(stderr, "save: scene %d saved to %s\n", g->scene.id, path);
	return 0;
}

/* Returns 0 when the game now stands as saved; otherwise it is unchanged. */
int zg_load(ZgGame *g, int slot)
{
	char path[1024], magic[8];
	save_path(g, slot, path, sizeof(path), "");
	FILE *f = fopen(path, "rb");
	if (!f) { fprintf(stderr, "load: no save yet (%s)\n", path); return -1; }
	int32_t scene, total, music, global[100];
	int ok = fread(magic, 8, 1, f) == 1 && !memcmp(magic, MAGIC, 8) && get32(f, &scene)
	         && get32(f, &total) && get32(f, &music) && fread(global, sizeof(global), 1, f) == 1
	         && total > 0 && total <= 4096;
	uint8_t *obj = ok ? malloc((size_t)total * ZG_RECORD) : NULL;
	ok = ok && obj && get_packed(f, obj, (long)total * ZG_RECORD);
	if (ok && zg_change_scene(g, scene) != 0) ok = 0;
	if (ok && g->scene.total == total) {
		memcpy(g->obj, obj, (size_t)total * ZG_RECORD);
		memcpy(g->global, global, sizeof(global));
		for (int i = 0; ok && i < g->scene.nmaps; i++) {
			/* cells point into this scene's own copy of the map file */
			ok = get_packed(f, (uint8_t *)g->scene.map[i]->cells, map_bytes(g->scene.map[i]));
		}
		zg_particles_start(g);          /* particles are not saved */
		g->msg.open = 0;
		g->music = music;
		if (music >= 0) zg_audio(g, AUDIO_MUSIC, music, 1);
	} else {
		ok = 0;
	}
	free(obj);
	fclose(f);
	if (!ok) fprintf(stderr, "load: %s is not a usable save\n", path);
	return ok ? 0 : -1;
}
