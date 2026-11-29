/* Castle of Demon "Rate Lab": which picture rates look good on the SF3500?
 *
 * The game moves in 60 steps a second whatever the picture rate. At rates other
 * than 30 and 60 a picture does not cover a whole number of steps:
 *   PLAIN     draws the latest step (movement per picture is uneven)
 *   SMOOTHED  draws things part of the way between the last two steps
 *             (even movement, one step later on screen)
 * Pretend game work (processor time per step) shows how much room a rate leaves.
 *
 * LEFT/RIGHT rate, A plain/smoothed, UP/DOWN pretend work, B restart the
 * current setting, START leave. Timings for every second go to log.txt when
 * the program ends (nothing is written to the card while it runs). */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/fb.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "PHL.h"
#include "data.h"
#include "gfx.h"

#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "third_party/dr_mp3.h"

#define SPRITES 40
#define BITS 120
#define SWEEP_X 160
#define SWEEP_Y 32
#define CAMERA_MARK 239

static Surface back, mapart, plart, screen = { SCREEN_W, SCREEN_H, 0 };
static TileMap map;
static uint8_t *mapfile, *mp3file;
static long mp3size;
static int home_x, home_y;

static const int rates[] = { 30, 35, 40, 45, 50, 60 };
#define NRATES ((int)(sizeof(rates) / sizeof(rates[0])))

/* ---------------------------------------------------- the scene, per step */

typedef struct {
	int camx, camy;
	short sx[SPRITES], sy[SPRITES], bx[BITS], by[BITS];
} World;

static int swing(long t, int span)
{
	long v = t % (2L * span);
	if (v < 0) v += 2L * span;
	return (int)(v < span ? v : 2L * span - v);
}

/* Everything that moves, at game step `step` (1/60 s each). */
static void world_at(long step, World *w)
{
	w->camx = home_x - SWEEP_X + swing(step * 3 + SWEEP_X, 2 * SWEEP_X);
	w->camy = home_y - SWEEP_Y + swing(step + SWEEP_Y, 2 * SWEEP_Y);
	for (int i = 0; i < SPRITES; i++) {
		w->sx[i] = (short)(swing(step * (1 + i % 4) + i * 97, SCREEN_W - 8) - 12);
		w->sy[i] = (short)swing(step * (1 + i % 3) + i * 61, SCREEN_H - 40);
	}
	for (int i = 0; i < BITS; i++) {
		w->bx[i] = (short)swing(step * (1 + i % 5) + i * 53, SCREEN_W - 8);
		w->by[i] = (short)swing(step * (1 + i % 2) + i * 29, SCREEN_H - 8);
	}
}

/* a + (b - a) * num / den, to the nearest pixel */
static int between(int a, int b, int num, int den)
{
	int v = (b - a) * num;
	return a + (v >= 0 ? v + den / 2 : v - den / 2) / den;
}

static void draw_world(const World *a, const World *b, int num, int den, long step)
{
	gfx_scene_fast(&screen, &back, &map, between(a->camx, b->camx, num, den), between(a->camy, b->camy, num, den));
	for (int i = 0; i < SPRITES; i++)
		gfx_blit(&screen, between(a->sx[i], b->sx[i], num, den), between(a->sy[i], b->sy[i], num, den),
		         &plart, ((int)(step / 8 + i) & 3) * 32, 96 + 32 * (i % 4), 32, 32, 1);
	for (int i = 0; i < BITS; i++)
		gfx_blit(&screen, between(a->bx[i], b->bx[i], num, den), between(a->by[i], b->by[i], num, den),
		         &plart, (i % 8) * 16 + 4, 228, 8, 8, 1);
}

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

/* Use `ms` of this thread's own processor time, standing in for game logic. */
static volatile unsigned sink;
static void pretend_work(int ms)
{
	if (ms <= 0) return;
	int64_t end = PHL_ThreadCpu() + (int64_t)ms * 1000000;
	unsigned x = sink;
	do {
		for (int i = 0; i < 2000; i++) x = x * 1103515245u + 12345u;
	} while (PHL_ThreadCpu() < end);
	sink = x;
}

/* ------------------------------------------------------------ music cost */

static volatile int music_run = 1;

static void *music_thread(void *arg)
{
	(void)arg;
	drmp3 mp3;
	static drmp3_int16 pcm[4096 * 2];
	if (!drmp3_init_memory(&mp3, mp3file, (size_t)mp3size, NULL)) return NULL;
	int chunk = (int)mp3.sampleRate / 50;
	if (chunk > 4096) chunk = 4096;
	int64_t next = PHL_Now();
	while (music_run) {
		if (drmp3_read_pcm_frames_s16(&mp3, (drmp3_uint64)chunk, pcm) == 0)
			drmp3_seek_to_pcm_frame(&mp3, 0);
		next += 20000000;
		PHL_SleepUntil(next);
	}
	drmp3_uninit(&mp3);
	return NULL;
}

/* ------------------------------------------------- one record per second */

typedef struct {
	short setting;          /* which stretch with unchanged settings */
	short rate, smooth, work, second;
	short pictures, missed, dropped_steps;
	float work_max, gap_max, gap_min, busy;
} Second;

#define MAX_SECONDS 1800
static Second seconds_log[MAX_SECONDS];
static int nseconds;

static void write_log(void)
{
	static int done;
	if (done) return;
	done = 1;
	fprintf(stderr, "columns: setting second rate method work_ms | pictures missed | longest draw+send ms | "
	        "gap between pictures ms min max | machine busy %%\n");
	for (int i = 0; i < nseconds; i++) {
		const Second *s = &seconds_log[i];
		fprintf(stderr, "sec: %3d %3d  %2d %-8s %2d | %2d %2d | %5.1f | %5.1f %5.1f | %3.0f%s\n",
		        s->setting, s->second, s->rate, s->smooth ? "smoothed" : "plain", s->work,
		        s->pictures, s->missed, s->work_max, s->gap_min, s->gap_max, s->busy,
		        s->dropped_steps ? " (fell behind)" : "");
	}
	fprintf(stderr, "end of rate lab log (%d seconds)\n", nseconds);
	fflush(stderr);
}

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

/* The screen's refresh rate, if the frame buffer reports usable timings. */
static void log_screen(void)
{
	struct fb_var_screeninfo v;
	int fd = open("/dev/fb0", O_RDONLY);
	if (fd < 0) { fprintf(stderr, "screen: /dev/fb0 not readable\n"); return; }
	if (ioctl(fd, FBIOGET_VSCREENINFO, &v) == 0) {
		double htotal = v.xres + v.left_margin + v.right_margin + v.hsync_len;
		double vtotal = v.yres + v.upper_margin + v.lower_margin + v.vsync_len;
		fprintf(stderr, "screen: %ux%u pixclock %u margins %u %u %u %u sync %u %u -> %.2f Hz (0 = not reported)\n",
		        v.xres, v.yres, v.pixclock, v.left_margin, v.right_margin, v.upper_margin, v.lower_margin,
		        v.hsync_len, v.vsync_len,
		        v.pixclock && htotal > 0 && vtotal > 0 ? 1e12 / (v.pixclock * htotal * vtotal) : 0.0);
	}
	close(fd);
}

static void text_line(int x, int y, uint16_t colour, const char *s)
{
	gfx_fill(&screen, x - 4, y - 4, (int)strlen(s) * 16 + 8, 24, 0);
	gfx_text(&screen, x, y, 2, colour, s);
}

int main(int argc, char **argv)
{
	const char *where = argc > 1 ? argv[1] : "gamedata";
	const char *autoplay = getenv("LAB_AUTO");     /* PC check: seconds per setting */

	fprintf(stderr, "Castle of Demon rate lab 1\n");
	if (data_open(where) != 0) {
		fprintf(stderr, "cannot read the game archive in %s\n", where);
		return 2;
	}
	long mapsize;
	mapfile = data_load("stage1/stage1.map", &mapsize);
	mp3file = data_load("snd/stage_a.mp3", &mp3size);
	if (!mapfile || !mp3file || data_load_image("pct/backf2.png", &back, 0)
	    || data_load_image("pct/map.png", &mapart, 1) || data_load_image("pct/pl.png", &plart, 1)
	    || back.w != SCREEN_W || back.h != SCREEN_H || gfx_map_init(&map, mapfile, mapsize, &mapart)
	    || find_busy_spot()) {
		fprintf(stderr, "game files are missing or not as expected\n");
		return 2;
	}
	if (PHL_Init() != 0) return 3;
	log_screen();
	screen.px = PHL_Framebuffer();
	atexit(write_log);              /* also runs on SELECT+START */

	pthread_t th;
	int music = pthread_create(&th, NULL, music_thread, NULL) == 0;

	int ri = 0, smooth = 0, work = 0;
	int setting = 0, restart = 1;
	long picture = 0, done_steps = 0, step_base = 0;
	int64_t period = 0, next = 0, second_at = 0, last_shown = 0, started = PHL_Now(), changed = 0;
	Second cur;
	int second_no = 0;
	unsigned long long busy0 = 0, total0 = 0;
	char status[64] = "";
	World a, b;
	memset(&cur, 0, sizeof(cur));

	while (PHL_MainLoop()) {
		PHL_ScanInput();
		if (btnRight.pressed) { ri = (ri + 1) % NRATES; restart = 1; }
		if (btnLeft.pressed) { ri = (ri + NRATES - 1) % NRATES; restart = 1; }
		if (btnA.pressed) { smooth = !smooth; restart = 1; }
		if (btnUp.pressed && work < 12) { work++; restart = 1; }
		if (btnDown.pressed && work > 0) { work--; restart = 1; }
		if (btnB.pressed) restart = 1;
		if (btnStart.pressed) break;
		if (autoplay) {
			int each = atoi(autoplay) > 0 ? atoi(autoplay) : 2;
			int k = (int)((PHL_Now() - started) / (each * 1000000000LL));
			if (k >= NRATES * 2) break;
			if (k / 2 != ri || (k & 1) != smooth) { ri = k / 2; smooth = k & 1; restart = 1; }
		}
		if (PHL_Now() - started > 600LL * 1000000000) break;

		const int rate = rates[ri];
		if (restart) {
			restart = 0;
			setting++;
			second_no = 0;
			period = 1000000000 / rate;
			step_base += done_steps;        /* the scene carries on */
			done_steps = 0;
			picture = 0;
			next = second_at = changed = PHL_Now();
			last_shown = 0;
			status[0] = 0;
			memset(&cur, 0, sizeof(cur));
			cur.gap_min = 1e9f;
			cpu_times(&busy0, &total0);
		}

		PHL_SleepUntil(next);
		const int64_t slot_end = next + period;
		int64_t t0 = PHL_Now();

		/* game time of this picture, in 60ths: picture * 60 / rate */
		long target = picture * 60 / rate;
		int frac = (int)(picture * 60 % rate);
		while (done_steps < target) {           /* run the due game steps */
			pretend_work(work);
			done_steps++;
		}
		long s = step_base + done_steps;
		if (smooth) {
			world_at(s - 1, &a);
			world_at(s, &b);
			draw_world(&a, &b, frac, rate, s);
		} else {
			world_at(s, &a);
			draw_world(&a, &a, 0, 1, s);
		}

		char line[80];
		snprintf(line, sizeof(line), "%d PICTURES/S  %s", rate, smooth ? "SMOOTHED" : "PLAIN");
		text_line(12, 14, gfx_rgb(255, 255, 255), line);
		snprintf(line, sizeof(line), "PRETEND GAME WORK %d MS/STEP", work);
		text_line(12, 42, work ? gfx_rgb(255, 160, 0) : gfx_rgb(160, 160, 160), line);
		if (status[0]) text_line(12, 70, gfx_rgb(255, 255, 0), status);
		if (PHL_Now() - changed < 6000000000LL || !status[0]) {
			text_line(12, 424, gfx_rgb(255, 255, 255), "LEFT/RIGHT RATE  A SMOOTHING");
			text_line(12, 452, gfx_rgb(255, 255, 255), "UP/DOWN WORK B RESTART START END");
		}
		PHL_Present();
		int64_t t1 = PHL_Now();
		picture++;

		float spent = (float)((t1 - t0) / 1e6);
		if (spent > cur.work_max) cur.work_max = spent;
		if (last_shown) {
			float gap = (float)((t1 - last_shown) / 1e6);
			if (gap > cur.gap_max) cur.gap_max = gap;
			if (gap < cur.gap_min) cur.gap_min = gap;
		}
		last_shown = t1;
		cur.pictures++;
		if (t1 > slot_end) cur.missed++;        /* not handed over in its own slot */

		next = slot_end;
		if (PHL_Now() - next > 2 * period) {    /* far behind: let go, as HCL does */
			next = PHL_Now();
			cur.dropped_steps = 1;
		}

		if (t1 - second_at >= 1000000000) {
			unsigned long long busy1 = 0, total1 = 0;
			cur.busy = -1;
			if (cpu_times(&busy1, &total1) == 0 && total1 > total0)
				cur.busy = 100.0f * (float)(busy1 - busy0) / (float)(total1 - total0);
			busy0 = busy1;
			total0 = total1;
			cur.setting = (short)setting;
			cur.second = (short)++second_no;
			cur.rate = (short)rate;
			cur.smooth = (short)smooth;
			cur.work = (short)work;
			if (cur.gap_min > 1e8f) cur.gap_min = 0;
			if (nseconds < MAX_SECONDS) seconds_log[nseconds++] = cur;
			snprintf(status, sizeof(status), "LAST SECOND %d SHOWN %d LATE", cur.pictures, cur.missed);
			memset(&cur, 0, sizeof(cur));
			cur.gap_min = 1e9f;
			second_at = t1;
		}
	}

	music_run = 0;
	if (music) pthread_join(th, NULL);
	write_log();
	PHL_Deinit();
	data_close();
	return 0;
}
