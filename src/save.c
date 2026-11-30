/* Saving and loading (ZGE's save_data and load_data, done at the end of the
 * frame as the original does). The save holds the scene, the global variables,
 * every running object and the maps' tiles, in the port's own format:
 * "CODSAVE1", scene, object count, music, g0..g99, then zero-run packed blocks. */
#include "engine.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAGIC "CODSAVE1"
enum { SCENE_STAGE1 = 5 };

static void save_path(const ZgGame *g, int slot, char *out, size_t n, const char *suffix)
{
	/* each of the port's stages has its own saves: a save holds the map and
	 * where everything stands, so a rebuilt stage's only fits that level, and
	 * the mirrored stage's would take the place of stage 1's */
	const char *which = g->level ? "new-" : g->mirror ? "mirror-" : "";
	snprintf(out, n, "%s/%ssave%d.dat%s", g->save_dir ? g->save_dir : ".", which, slot, suffix);
}

static int put32(FILE *f, int32_t v) { return fwrite(&v, 4, 1, f) == 1; }
static int get32(FILE *f, int32_t *v) { return fread(v, 4, 1, f) == 1; }

/* "00 n" stands for n zero bytes, as in the game's .evd files */
static int put_packed(FILE *f, const uint8_t *p, long n)
{
	if (!put32(f, (int32_t)n)) return 0;
	for (long i = 0; i < n; ) {
		if (p[i]) {
			if (putc_unlocked(p[i++], f) == EOF) return 0;
		} else {
			int run = 0;
			while (i < n && !p[i] && run < 255) i++, run++;
			if (putc_unlocked(0, f) == EOF || putc_unlocked(run, f) == EOF) return 0;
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

/* Writing to the card takes long enough to be seen (about a tenth of a second on
 * the handheld), so the game only packs the save in memory and a thread writes
 * it. Only one write runs at a time. */
typedef struct {
	char *data;
	size_t len;
	int scene;
	char tmp[1024], path[1024];
} Job;

static pthread_t writer;
static int writing;     /* a writer thread is waiting to be joined */

static void *write_job(void *arg)
{
	Job *j = arg;
	FILE *f = fopen(j->tmp, "wb");
	int ok = f && fwrite(j->data, 1, j->len, f) == j->len && fflush(f) == 0 && fsync(fileno(f)) == 0;
	if (f && fclose(f) != 0) ok = 0;
	/* the old save is only replaced by a complete new one */
	if (ok && rename(j->tmp, j->path) == 0) {
		fprintf(stderr, "save: scene %d saved to %s\n", j->scene, j->path);
	} else {
		fprintf(stderr, "save: writing %s failed\n", j->path);
		remove(j->tmp);
	}
	free(j->data);
	free(j);
	return NULL;
}

void zg_save_wait(void)
{
	if (!writing) return;
	pthread_join(writer, NULL);
	writing = 0;
}

int zg_save_exists(const ZgGame *g, int slot)
{
	char path[1024];
	zg_save_wait();
	save_path(g, slot, path, sizeof(path), "");
	return access(path, R_OK) == 0;
}

int zg_save(ZgGame *g, int slot)
{
	zg_save_wait();
	Job *j = calloc(1, sizeof(*j));
	if (!j) return -1;
	j->scene = g->scene.id;
	save_path(g, slot, j->tmp, sizeof(j->tmp), ".new");
	save_path(g, slot, j->path, sizeof(j->path), "");
	FILE *f = open_memstream(&j->data, &j->len);
	if (!f) { free(j); return -1; }
	int ok = fwrite(MAGIC, 8, 1, f) == 1 && put32(f, g->scene.id) && put32(f, g->scene.total)
	         && put32(f, g->music) && fwrite(g->global, sizeof(g->global), 1, f) == 1
	         && put_packed(f, (const uint8_t *)g->obj, (long)g->scene.total * ZG_RECORD);
	for (int i = 0; ok && i < g->scene.nmaps; i++)
		ok = put_packed(f, g->scene.map[i]->cells, map_bytes(g->scene.map[i]));
	if (fclose(f) != 0) ok = 0;
	if (!ok) {
		fprintf(stderr, "save: could not pack the game for %s\n", j->path);
		free(j->data);
		free(j);
		return -1;
	}
	if (pthread_create(&writer, NULL, write_job, j) == 0) writing = 1;
	else write_job(j);
	return 0;
}

/* A save from an earlier recipe: what the recipe has since put elsewhere goes
 * to its new place (keeping its state: a coin once taken stays taken). */
static void keep_places(const ZgGame *g, int32_t (*saved)[ZG_WORDS])
{
	for (int e = g->scene.charstart; e < g->scene.total; e++) {
		if (zg_geti(g, e, R_KIND) != ZG_KIND_CHAR || saved[e][R_KIND / 4] != ZG_KIND_CHAR
		    || zg_geti(g, e, R_STATE) < ZG_SLEEP) continue;
		if (saved[e][R_INITX / 4] == g->obj[e][R_INITX / 4] && saved[e][R_INITY / 4] == g->obj[e][R_INITY / 4])
			continue;
		static const int place[] = { R_INITX, R_INITY, R_XPOS, R_YPOS, R_XNPOS, R_YNPOS };
		for (unsigned i = 0; i < sizeof(place) / sizeof(place[0]); i++)
			saved[e][place[i] / 4] = g->obj[e][place[i] / 4];
	}
}

/* Returns 0 when the game now stands as saved; otherwise it is unchanged. */
int zg_load(ZgGame *g, int slot)
{
	char path[1024], magic[8];
	zg_save_wait();         /* a save still being written is the one wanted */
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
		if (g->level && scene == SCENE_STAGE1) keep_places(g, (int32_t (*)[ZG_WORDS])obj);
		memcpy(g->obj, obj, (size_t)total * ZG_RECORD);
		memcpy(g->global, global, sizeof(global));
		for (int i = 0; ok && i < g->scene.nmaps; i++) {
			/* cells point into this scene's own copy of the map file.
			 * A rebuilt stage keeps the map just built from its recipe,
			 * so that a save made with an earlier recipe does not bring
			 * the old walls back. (In play stage 1 changes only the
			 * pictured chains over its falling blades.) */
			const long bytes = map_bytes(g->scene.map[i]);
			if (g->level && scene == SCENE_STAGE1) {
				uint8_t *past = malloc((size_t)bytes);
				ok = past && get_packed(f, past, bytes);
				free(past);
			} else {
				ok = get_packed(f, (uint8_t *)g->scene.map[i]->cells, bytes);
			}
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
