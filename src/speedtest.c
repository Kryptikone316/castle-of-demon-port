/* Castle of Demon drawing speed test for the SF3500.
 *
 * Scrolls through the busiest part of the real stage 1 map with the real art,
 * moving sprites and small particles on top, and measures what a 640x480
 * picture costs. It plays no sound; modes 3 and 4 decode the stage music at
 * playing speed so its processor cost is included.
 *
 * It does NOT include the game's scripts or collisions, which do not exist
 * yet, so the real game will cost somewhat more than this. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PHL.h"
#include "data.h"
#include "gfx.h"

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "third_party/dr_mp3.h"

#define MS(ns) ((double)(ns) / 1e6)
#define SPRITES 40
#define BITS 120

static Surface back, mapart, plart;
static TileMap map;
static uint8_t *mapfile, *mp3file;
static long mp3size;
static Surface screen = { SCREEN_W, SCREEN_H, 0 };

/* ------------------------------------------------------------ the scene */

static int home_x, home_y;

#define SWEEP_X 160
#define SWEEP_Y 32
#define CAMERA_MARK 239   /* the map's camera marker chip: never in view in play */

/* Of the areas the test camera can sweep without bringing a camera marker into
 * view, take the one whose screen holds the most tiles with see-through parts:
 * the most work for either way of drawing. */
static int find_busy_spot(void)
{
	long best = -1;
	for (int ty = 1; ty + 17 < map.h; ty++)
		for (int tx = 5; tx + 26 < map.w; tx++) {
			int marked = 0;
			for (int j = -1; j < 17 && !marked; j++)
				for (int i = -5; i < 26 && !marked; i++)
					marked = map.cells[(ty + j) * map.w + tx + i] == CAMERA_MARK;
			if (marked) continue;
			long score = 0;
			for (int j = 0; j < 15; j++)
				for (int i = 0; i < 20; i++) {
					int kind = map.tiles[map.cells[(ty + j) * map.w + tx + i]].kind;
					score += kind == TILE_MIXED ? 3 : kind == TILE_OPAQUE ? 1 : 0;
				}
			if (score > best) { best = score; home_x = tx * 32; home_y = ty * 32; }
		}
	return best >= 0 ? 0 : -1;
}

/* 0, 1, 2 ... span, ... 2, 1, 0, ... */
static int swing(long t, int span)
{
	long v = t % (2L * span);
	return (int)(v < span ? v : 2L * span - v);
}

/* `step` counts 1/60 s of game time, so movement has the same speed at any
 * picture rate. */
static void camera(long step, int *x, int *y)
{
	*x = home_x - SWEEP_X + swing(step * 3 + SWEEP_X, 2 * SWEEP_X);
	*y = home_y - SWEEP_Y + swing(step + SWEEP_Y, 2 * SWEEP_Y);
}

static void draw_scene(long step, int fast)
{
	int cx, cy;
	camera(step, &cx, &cy);
	if (fast) gfx_scene_fast(&screen, &back, &map, cx, cy);
	else gfx_scene_simple(&screen, &back, &map, cx, cy);

	for (int i = 0; i < SPRITES; i++) {
		int x = swing(step * (1 + i % 4) + i * 97, SCREEN_W - 8) - 12;
		int y = swing(step * (1 + i % 3) + i * 61, SCREEN_H - 40);
		int frame = (int)(step / 8 + i) & 3;
		gfx_blit(&screen, x, y, &plart, frame * 32, 96 + 32 * (i % 4), 32, 32, 1);
	}
	for (int i = 0; i < BITS; i++) {
		int x = swing(step * (1 + i % 5) + i * 53, SCREEN_W - 8);
		int y = swing(step * (1 + i % 2) + i * 29, SCREEN_H - 8);
		gfx_blit(&screen, x, y, &plart, (i % 8) * 16 + 4, 228, 8, 8, 1);
	}
}

static void label(int y, uint16_t colour, const char *s)
{
	gfx_fill(&screen, 8, y - 4, (int)strlen(s) * 16 + 8, 24, gfx_rgb(0, 0, 0));
	gfx_text(&screen, 12, y, 2, colour, s);
}

/* ------------------------------------------------------------ music cost */

static volatile int music_run;
static int64_t music_cpu_ns;
static double music_seconds;

static void *music_thread(void *arg)
{
	(void)arg;
	drmp3 mp3;
	static drmp3_int16 pcm[4096 * 2];
	if (!drmp3_init_memory(&mp3, mp3file, (size_t)mp3size, NULL)) return NULL;
	int chunk = (int)mp3.sampleRate / 50;           /* 20 ms */
	if (chunk > 4096) chunk = 4096;
	int64_t next = PHL_Now(), cpu0 = PHL_ThreadCpu();
	long long done = 0;
	while (music_run) {
		drmp3_uint64 got = drmp3_read_pcm_frames_s16(&mp3, (drmp3_uint64)chunk, pcm);
		if (got == 0) drmp3_seek_to_pcm_frame(&mp3, 0);
		done += (long long)got;
		next += 20000000;
		PHL_SleepUntil(next);
	}
	music_cpu_ns = PHL_ThreadCpu() - cpu0;
	music_seconds = (double)done / mp3.sampleRate;
	drmp3_uninit(&mp3);
	return NULL;
}

/* ------------------------------------------------------------ measuring */

typedef struct {
	const char *name, *shortname;
	int fast, rate, steps, seconds, music;
} Mode;

static const Mode modes[] = {
	{ "1 PLAIN DRAW, NO LIMIT",     "1 plain, no limit", 0, 0, 1, 10, 0 },
	{ "2 FAST DRAW, NO LIMIT",      "2 fast, no limit ", 1, 0, 1, 10, 0 },
	{ "3 FAST DRAW, 60 PER SECOND", "3 fast, 60/s     ", 1, 60, 1, 20, 1 },
	{ "4 FAST DRAW, 30 PER SECOND", "4 fast, 30/s     ", 1, 30, 2, 20, 1 },
};
#define MODES ((int)(sizeof(modes) / sizeof(modes[0])))

typedef struct {
	long pictures, late;
	double rate, draw, draw95, drawmax, give, givecpu, givemax, proc, system;
} Result;

static int cmp_float(const void *a, const void *b)
{
	float d = *(const float *)a - *(const float *)b;
	return d < 0 ? -1 : d > 0;
}

/* Time the whole machine (all programs and the kernel) was not idle. */
static int cpu_times(unsigned long long *busy, unsigned long long *total)
{
	FILE *f = fopen("/proc/stat", "r");
	if (!f) return -1;
	unsigned long long v[8] = { 0 };
	int n = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
	               &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
	fclose(f);
	if (n < 4) return -1;
	*total = 0;
	for (int i = 0; i < 8; i++) *total += v[i];
	*busy = *total - v[3] - v[4];
	return 0;
}

static void pause_screen(const char *line, int64_t ns)
{
	int64_t end = PHL_Now() + ns;
	while (PHL_MainLoop() && PHL_Now() < end) {
		PHL_ScanInput();
		gfx_fill(&screen, 0, 0, SCREEN_W, SCREEN_H, 0);
		gfx_text(&screen, 40, 200, 2, gfx_rgb(255, 255, 255), "CASTLE OF DEMON SPEED TEST");
		gfx_text(&screen, 40, 240, 2, gfx_rgb(255, 255, 0), line);
		gfx_text(&screen, 40, 300, 2, gfx_rgb(160, 160, 160), "NO SOUND. SELECT+START QUITS");
		PHL_Present();
		PHL_SleepUntil(PHL_Now() + 33000000);
	}
}

static void run_mode(const Mode *m, Result *res, int shorten)
{
	static float draws[20000];
	const int64_t warm = 1000000000;
	const int64_t length = (int64_t)(shorten ? shorten : m->seconds) * 1000000000 + warm;
	const int64_t period = m->rate ? 1000000000 / m->rate : 0;
	pthread_t th;
	int music = 0;
	if (m->music && mp3file) {
		music_run = 1;
		music = pthread_create(&th, NULL, music_thread, NULL) == 0;
	}

	long step = 0, n = 0, late = 0, kept = 0;
	double sumdraw = 0, sumgive = 0, sumgivecpu = 0, drawmax = 0, givemax = 0;
	int64_t start = PHL_Now(), next = start, last = 0, wall0 = 0, proc0 = 0;
	unsigned long long busy0 = 0, total0 = 0, busy1 = 0, total1 = 0;
	int counting = 0;
	char fps[64] = "";
	int64_t fps_at = start;
	long fps_n = 0;

	while (PHL_MainLoop() && PHL_Now() - start < length) {
		PHL_ScanInput();
		if (period) {
			PHL_SleepUntil(next);
			next += period;
			/* never chase more than two missed pictures */
			if (PHL_Now() - next > 2 * period) next = PHL_Now();
		}
		int64_t t0 = PHL_Now();
		if (!counting && t0 - start >= warm) {
			counting = 1;
			wall0 = t0;
			proc0 = PHL_ProcessCpu();
			cpu_times(&busy0, &total0);
			last = 0;
		}
		draw_scene(step, m->fast);
		label(16, gfx_rgb(255, 255, 255), m->name);
		if (fps[0]) label(44, gfx_rgb(255, 255, 0), fps);
		int64_t t1 = PHL_Now(), c1 = PHL_ThreadCpu();
		PHL_Present();
		int64_t t2 = PHL_Now(), c2 = PHL_ThreadCpu();
		step += m->steps;

		fps_n++;
		if (t2 - fps_at >= 1000000000) {
			snprintf(fps, sizeof(fps), "%.1f PICTURES PER SECOND", fps_n * 1e9 / (double)(t2 - fps_at));
			fps_at = t2;
			fps_n = 0;
		}
		if (!counting) continue;
		double d = MS(t1 - t0), g = MS(t2 - t1);
		sumdraw += d;
		sumgive += g;
		sumgivecpu += MS(c2 - c1);
		if (d > drawmax) drawmax = d;
		if (g > givemax) givemax = g;
		if (kept < (long)(sizeof(draws) / sizeof(draws[0]))) draws[kept++] = (float)d;
		if (period && last && t2 - last > period + period / 4) late++;
		last = t2;
		n++;
	}

	int64_t wall = PHL_Now() - wall0, proc = PHL_ProcessCpu() - proc0;
	int havestat = cpu_times(&busy1, &total1) == 0 && total1 > total0;
	if (music) {
		music_run = 0;
		pthread_join(th, NULL);
	}
	memset(res, 0, sizeof(*res));
	if (!counting || n == 0) return;
	qsort(draws, (size_t)kept, sizeof(float), cmp_float);
	res->pictures = n;
	res->late = late;
	res->rate = n * 1e9 / (double)wall;
	res->draw = sumdraw / n;
	res->draw95 = draws[kept * 95 / 100];
	res->drawmax = drawmax;
	res->give = sumgive / n;
	res->givecpu = sumgivecpu / n;
	res->givemax = givemax;
	res->proc = 100.0 * (double)proc / (double)wall;
	res->system = havestat ? 100.0 * (double)(busy1 - busy0) / (double)(total1 - total0) : -1;

	fprintf(stderr,
	        "result: mode '%s': %ld pictures, %.1f/s | draw ms avg %.2f p95 %.2f max %.2f | "
	        "handover ms avg %.2f (cpu %.2f) max %.2f | late %ld | this program %.0f%% cpu, machine %.0f%% busy\n",
	        m->name, n, res->rate, res->draw, res->draw95, res->drawmax,
	        res->give, res->givecpu, res->givemax, late, res->proc, res->system);
	if (music && music_seconds > 0)
		fprintf(stderr, "result:   music decoding in that mode: %.1f%% of one processor\n",
		        100.0 * music_cpu_ns / 1e9 / music_seconds);
	fflush(stderr);
}

static void log_cpu(void)
{
	FILE *f = fopen("/proc/cpuinfo", "r");
	char line[256];
	if (!f) return;
	while (fgets(line, sizeof(line), f))
		if (!strncmp(line, "cpu model", 9) || !strncmp(line, "BogoMIPS", 8) || !strncmp(line, "system type", 11))
			fprintf(stderr, "cpu: %s", line);
	fclose(f);
}

int main(int argc, char **argv)
{
	const char *where = argc > 1 ? argv[1] : "gamedata";
	const char *s = getenv("COD_SECONDS");          /* shorter runs on the PC */
	int shorten = s ? atoi(s) : 0;

	setvbuf(stderr, NULL, _IOLBF, 0);
	fprintf(stderr, "Castle of Demon speed test 1\n");
	log_cpu();

	int64_t t0 = PHL_Now();
	if (data_open(where) != 0) {
		fprintf(stderr, "cannot read the game archive in %s\n", where);
		return 2;
	}
	long mapsize;
	mapfile = data_load("stage1/stage1.map", &mapsize);
	mp3file = data_load("snd/stage_a.mp3", &mp3size);
	if (!mapfile || data_load_image("pct/backf2.png", &back, 0) || data_load_image("pct/map.png", &mapart, 1)
	    || data_load_image("pct/pl.png", &plart, 1) || back.w != SCREEN_W || back.h != SCREEN_H
	    || gfx_map_init(&map, mapfile, mapsize, &mapart)) {
		fprintf(stderr, "game files are missing or not as expected\n");
		return 2;
	}
	fprintf(stderr, "data: loaded from the archive in %.0f ms\n", MS(PHL_Now() - t0));

	if (find_busy_spot() != 0) {
		fprintf(stderr, "no suitable area found in the map\n");
		return 2;
	}
	int kinds[3] = { 0, 0, 0 };
	for (int j = 0; j < 15; j++)
		for (int i = 0; i < 20; i++)
			kinds[map.tiles[map.cells[(home_y / 32 + j) * map.w + home_x / 32 + i]].kind]++;
	fprintf(stderr, "scene: camera around %d,%d; tiles on that screen: %d empty, %d solid, %d see-through; "
	        "%d sprites 32x32, %d bits 8x8\n", home_x, home_y, kinds[0], kinds[1], kinds[2], SPRITES, BITS);

	if (PHL_Init() != 0) return 3;
	screen.px = PHL_Framebuffer();

	Result res[MODES];
	memset(res, 0, sizeof(res));
	for (int i = 0; i < MODES && PHL_MainLoop(); i++) {
		pause_screen(modes[i].name, shorten ? 100000000 : 2000000000);
		run_mode(&modes[i], &res[i], shorten);
	}

	/* results on screen until a button is pressed (or after 90 s) */
	int64_t end = PHL_Now() + (shorten ? 200000000LL : 90000000000LL);
	int64_t arm = PHL_Now() + (shorten ? 0 : 2000000000LL);
	while (PHL_MainLoop() && PHL_Now() < end) {
		PHL_ScanInput();
		if (PHL_Now() > arm && (btnA.pressed || btnB.pressed || btnStart.pressed)) break;
		gfx_fill(&screen, 0, 0, SCREEN_W, SCREEN_H, 0);
		gfx_text(&screen, 24, 20, 2, gfx_rgb(255, 255, 255), "SPEED TEST RESULTS");
		for (int i = 0; i < MODES; i++) {
			char line[80];
			int y = 70 + i * 80;
			gfx_text(&screen, 24, y, 2, gfx_rgb(255, 255, 0), modes[i].name);
			snprintf(line, sizeof(line), "%.1f/S  DRAW %.1f MS  SEND %.1f MS", res[i].rate, res[i].draw, res[i].give);
			gfx_text(&screen, 24, y + 22, 2, gfx_rgb(255, 255, 255), line);
			snprintf(line, sizeof(line), "LATE %ld OF %ld   BUSY %.0f%%", res[i].late, res[i].pictures, res[i].system);
			gfx_text(&screen, 24, y + 44, 2, gfx_rgb(160, 160, 160), line);
		}
		gfx_text(&screen, 24, 420, 2, gfx_rgb(255, 255, 255), "ALSO SAVED IN LOG.TXT");
		gfx_text(&screen, 24, 446, 2, gfx_rgb(160, 160, 160), "PRESS A, B OR START TO LEAVE");
		PHL_Present();
		PHL_SleepUntil(PHL_Now() + 33000000);
	}

	PHL_Deinit();
	data_close();
	return 0;
}
