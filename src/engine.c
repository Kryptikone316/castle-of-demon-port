/* The frame loop, event actions, animation and character drawing, in the order
 * zg.exe 1.6.3 does them. */
#include "engine.h"
#include "trig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SCENE_STAGE1 = 5 };
/* in stage 1: the layer drawn last, with all that is written over the view; and
 * its one thing that follows the knight about, the numbers over its head */
enum { LAYER_WORDS = 5, HEAD_NUMBERS_SCRIPT = 24 };
enum { ACT_INIT = 0, ACT_SCRIPT = 1, ACT_SCRIPT_NOMOVE = 3, ACT_ANIM_SLEEP = 6, ACT_ANIM_LOOP = 8 };

/* ------------------------------------------------------------- the mirror */

/* Stage 1 Mirrored is stage 1 itself, run as it is: the picture of the world is
 * turned left for right before the words are drawn over it, and the left and
 * right keys change places. So it is the same game to the last step. */
int zg_mirrored(const ZgGame *g) { return g->mirror && g->scene.id == SCENE_STAGE1; }

static unsigned mirrored_keys(unsigned keys)
{
	return (keys & ~(unsigned)(K_LEFT | K_RIGHT)) | (keys & K_LEFT ? K_RIGHT : 0) | (keys & K_RIGHT ? K_LEFT : 0);
}

void zg_mirror_lettering(ZgGame *g)
{
	/* cells of 32x32 in the sprites' image, 8 to a row: the spinning coin's
	 * seven faces, the block lettered PSX (four) and the wooden sign */
	static const struct { int first, count; } lettered[] = { { 16, 7 }, { 48, 4 }, { 55, 1 } };
	if (!g->scene.nimages) return;
	Surface *art = &g->scene.image[0];
	for (unsigned i = 0; i < sizeof(lettered) / sizeof(lettered[0]); i++)
		for (int c = lettered[i].first; c < lettered[i].first + lettered[i].count; c++) {
			const int x = c % 8 * 32, y = c / 8 * 32;
			if (x + 32 <= art->w && y + 32 <= art->h) gfx_mirror(art, x, y, 32, 32);
		}
}

/* Where to draw a number (its last digit goes at x, the rest leftward) so that
 * it stands in the mirror's place and still reads from left to right. */
static float mirrored_number_x(const ZgGame *g, int obj, float x, int screen_w)
{
	const int cw = zg_geti(g, obj, R_WIDTH), v = zg_geti(g, obj, R_L);
	int more = v < 0;               /* digits (and a minus) before the last */
	for (unsigned rest = v < 0 ? 0u - (unsigned)v : (unsigned)v; rest >= 10; rest /= 10) more++;
	return (float)(screen_w - ((int)x + cw) + more * cw);
}

/* ------------------------------------------------------------- scenes */

static int load_scene(ZgGame *g, int id)
{
	ZgScene next;
	if (zg_scene_load(&next, id) != 0) {
		fprintf(stderr, "engine: cannot load scene %d\n", id);
		return -1;
	}
	int32_t (*obj)[ZG_WORDS] = malloc((size_t)next.total * ZG_RECORD);
	if (!obj) { zg_scene_free(&next); return -1; }
	memcpy(obj, next.rec, (size_t)next.total * ZG_RECORD);

	/* characters flagged cDataCp keep their variables into the next scene
	 * (same event id): b, i, l and f */
	if (g->obj) {
		for (int e = next.charstart; e < next.total && e < g->scene.total; e++) {
			if (!g->obj[e][R_DATACP / 4]) continue;
			memcpy(&obj[e][R_B / 4], &g->obj[e][R_B / 4], (64 + 64 + 32) * 4);
			memcpy(&obj[e][R_F / 4], &g->obj[e][R_F / 4], 12 * 4);
		}
		free(g->obj);
		zg_scene_free(&g->scene);
	}
	g->scene = next;
	g->obj = obj;
	g->loads++;
	g->shut_on = 0;
	if (g->level && id == SCENE_STAGE1 && zg_level_apply(g)) {
		fprintf(stderr, "engine: the level in %s could not be built\n", g->level);
		return -1;
	}
	if (zg_mirrored(g)) zg_mirror_lettering(g);
	zg_particles_start(g);
	zg_audio(g, AUDIO_STOP_MUSIC, 0, 0);    /* as the original does */
	fprintf(stderr, "engine: scene %d (%d events) at step %ld\n", id, next.total, g->steps);
	return 0;
}

int zg_game_start(ZgGame *g, int scene_id)
{
	memset(g, 0, sizeof(*g));
	g->rng = 12345;
	g->music = -1;
	return load_scene(g, scene_id);
}

int zg_change_scene(ZgGame *g, int scene_id) { return load_scene(g, scene_id); }

void zg_game_stop(ZgGame *g)
{
	zg_save_wait();
	zg_particles_stop(g);
	free(g->obj);
	zg_scene_free(&g->scene);
	memset(g, 0, sizeof(*g));
}

float zg_random_between(ZgGame *g, float lo, float hi)
{
	/* Microsoft's rand, 0..32767, as the original uses it */
	g->rng = g->rng * 214013u + 2531011u;
	const int r = (int)((g->rng >> 16) & 0x7fff);
	return lo + (float)r * (1.0f / 32767.0f) * (hi - lo);
}

/* ------------------------------------------------------------- objects */

void zg_init_pos(ZgGame *g, int obj)
{
	const float x = (float)zg_geti(g, obj, R_INITX), y = (float)zg_geti(g, obj, R_INITY);
	zg_setf(g, obj, R_XNPOS, x);
	zg_setf(g, obj, R_YNPOS, y);
	zg_setf(g, obj, R_XPOS, x);
	zg_setf(g, obj, R_YPOS, y);
	zg_setf(g, obj, R_ZPOS, y);      /* the original copies Y into Z */
	zg_setf(g, obj, R_ZNPOS, y);
	zg_seti(g, obj, R_ANMCNT, zg_geti(g, obj, R_ANIMSP));
	zg_seti(g, obj, R_XADD, 0);
	zg_seti(g, obj, R_YADD, 0);
	zg_seti(g, obj, R_ZADD, 0);
	zg_seti(g, obj, R_DRAWX1, zg_geti(g, obj, R_SRCX));
	zg_seti(g, obj, R_DRAWY1, zg_geti(g, obj, R_SRCY));
	zg_seti(g, obj, R_DRAWX2, zg_geti(g, obj, R_SRCX2));
	zg_seti(g, obj, R_DRAWY2, zg_geti(g, obj, R_SRCY2));
	zg_seti(g, obj, 0x030, 1);
	zg_seti(g, obj, 0x034, 0);
	zg_seti(g, obj, 0x038, 0);
	zg_seti(g, obj, 0x03c, 0);
	zg_seti(g, obj, R_NOWANM, 0);
	zg_seti(g, obj, R_NOWFRM, 0);
	zg_seti(g, obj, R_LASTANM, 0);
	zg_seti(g, obj, R_NOWFLG, 0);
	zg_seti(g, obj, R_SCRCNT, 1);
}

/* One animation tick. The animation data event holds, from byte 0x14, the last
 * frame number of each pattern in turn; the frames are laid out R_PERROW to a
 * row in the image. cRetVal becomes 0 when the pattern starts over. */
int zg_animate(ZgGame *g, int obj)
{
	zg_seti(g, obj, R_RETVAL, 1);
	int count = zg_geti(g, obj, R_ANMCNT), anm = zg_geti(g, obj, R_NOWANM);
	if (count != 0 && zg_geti(g, obj, R_LASTANM) == anm) {
		zg_seti(g, obj, R_ANMCNT, count - 1);
		return 1;
	}
	int data = zg_geti(g, obj, R_ANIMID);
	if (data < 0 || data >= g->scene.total || anm < 0 || anm > 249) return 1;
	int frame = zg_geti(g, obj, R_NOWFRM);
	if (anm != 0) {
		int before = zg_geti(g, data, 0x010 + anm * 4), last = zg_geti(g, data, 0x014 + anm * 4);
		frame = frame <= before ? before + 1 : frame + 1;
		if (frame > last) {
			frame = before + 1;
			zg_seti(g, obj, R_RETVAL, 0);
		}
	} else {
		frame = frame > -1 ? frame + 1 : 0;
		if (frame > zg_geti(g, data, 0x014)) {
			frame = 0;
			zg_seti(g, obj, R_RETVAL, 0);
		}
	}
	zg_show_frame(g, obj, frame);
	return zg_geti(g, obj, R_RETVAL);
}

void zg_show_frame(ZgGame *g, int obj, int frame)
{
	int anm = zg_geti(g, obj, R_NOWANM);
	zg_seti(g, obj, R_NOWFRM, frame);
	int per_row = zg_geti(g, obj, R_PERROW);
	if (per_row <= 0) per_row = 1;
	int w = zg_geti(g, obj, R_WIDTH), h = zg_geti(g, obj, R_HEIGHT);
	int x = w * (frame % per_row), y = zg_geti(g, obj, R_SRCY) + h * (frame / per_row);
	zg_seti(g, obj, R_LASTANM, anm);
	zg_seti(g, obj, R_DRAWX1, x);
	zg_seti(g, obj, R_DRAWX2, x + w);
	zg_seti(g, obj, R_DRAWY1, y);
	zg_seti(g, obj, R_DRAWY2, y + h);
	zg_seti(g, obj, R_ANMCNT, zg_geti(g, obj, R_ANIMSP));
}

void zg_move_by_add(ZgGame *g, int obj)
{
	zg_setf(g, obj, R_XNPOS, zg_getf(g, obj, R_XNPOS) + zg_getf(g, obj, R_XADD));
	zg_seti(g, obj, R_XADDCP, zg_geti(g, obj, R_XADD));
	zg_seti(g, obj, R_YADDCP, zg_geti(g, obj, R_YADD));
	zg_setf(g, obj, R_YNPOS, zg_getf(g, obj, R_YNPOS) + zg_getf(g, obj, R_YADD));
	zg_setf(g, obj, R_ZNPOS, zg_getf(g, obj, R_ZNPOS) + zg_getf(g, obj, R_ZADD));
}

/* What an event does each frame. */
static void act(ZgGame *g, int obj)
{
	const int action = zg_geti(g, obj, R_ACTION);
	switch (action) {
	case ACT_INIT:
		if (zg_geti(g, obj, R_SCRCNT) == 0) zg_init_pos(g, obj);
		break;
	case ACT_SCRIPT:
	case ACT_SCRIPT_NOMOVE:
		if (zg_geti(g, obj, R_SCRCNT) == 0) zg_init_pos(g, obj);
		/* the movement is applied before the script runs */
		if (action == ACT_SCRIPT && zg_geti(g, obj, R_STATE) == ZG_ACTIVE) zg_move_by_add(g, obj);
		zg_run_script(g, obj, zg_geti(g, obj, R_SCRIPTID));
		if (zg_geti(g, obj, R_STATE) == ZG_ACTIVE)
			zg_seti(g, obj, R_SCRCNT, zg_geti(g, obj, R_SCRCNT) + 1);
		break;
	case ACT_ANIM_SLEEP:
	case ACT_ANIM_LOOP:
		if (!zg_geti(g, obj, R_ANIMID)) break;
		if (zg_geti(g, obj, R_SCRCNT) == 0) {
			zg_init_pos(g, obj);
			zg_seti(g, obj, R_ANMCNT, zg_geti(g, obj, R_ANIMSP));
		}
		if (zg_geti(g, obj, R_STATE) != ZG_SLEEP) {
			zg_move_by_add(g, obj);
			if (zg_animate(g, obj) == 0 && action == ACT_ANIM_SLEEP)
				zg_seti(g, obj, R_STATE, ZG_SLEEP);
		}
		break;
	}
}

/* ------------------------------------------------------------- drawing */

static int rnd(ZgGame *g, int n)
{
	g->fx_rng = g->fx_rng * 1103515245u + 12345u;
	return (int)((g->fx_rng >> 8) % (uint32_t)n);
}

/* Half-transparent copy. The original draws such pictures on every other frame
 * of its 60 a second; at our 30 pictures a second that would stand still or
 * flicker, so they are mixed half and half instead. */
static void blit_half(Surface *dst, int dx, int dy, const Surface *src, int sx, int sy, int w, int h)
{
	if (dx < 0) { w += dx; sx -= dx; dx = 0; }
	if (dy < 0) { h += dy; sy -= dy; dy = 0; }
	if (dx + w > dst->w) w = dst->w - dx;
	if (dy + h > dst->h) h = dst->h - dy;
	if (sx < 0 || sy < 0 || sx + w > src->w || sy + h > src->h) return;
	for (int j = 0; j < h; j++) {
		const uint16_t *s = src->px + (size_t)(sy + j) * src->w + sx;
		uint16_t *d = dst->px + (size_t)(dy + j) * dst->w + dx;
		for (int i = 0; i < w; i++)
			if (s[i] != GFX_KEY) d[i] = (uint16_t)(((s[i] & 0xf7de) >> 1) + ((d[i] & 0xf7de) >> 1));
	}
}

/* Wave drawing (zg.exe 0x42dea0): each line of the picture is shifted sideways
 * by dWaveWt x cos(phase + line / dWaveSz degrees); with dWaveMd, every other
 * line goes the other way. */
enum { R_WAVESIGN = 0x030, R_WAVEPHASE = 0x034 };       /* int, float */

static void draw_wave(ZgGame *g, int obj, Surface *dst, int x, int y, const Surface *img,
                      int sx, int sy, int w, int h)
{
	const int size = zg_geti(g, obj, 0x098), mode = zg_geti(g, obj, 0x0a0);
	const double width = (double)zg_geti(g, obj, 0x094);
	const int phase = (int)zg_getf(g, obj, R_WAVEPHASE);
	int sign = zg_geti(g, obj, R_WAVESIGN);
	for (int row = 0; row < h; row++) {
		const int line = sy + row;
		int degrees = phase + (size ? line / size : line);
		if (degrees < 0) degrees = -degrees;   /* cos is even */
		int shift = (int)(zg_cos_degrees(degrees) * width) * sign;
		if (mode) sign = -sign;
		gfx_blit(dst, x + shift, y + row, img, sx, line, w, 1, 1);
	}
}

/* what drawing does to a wave's state, every step whether seen or not */
static void wave_advance(ZgGame *g, int obj)
{
	const int lines = zg_geti(g, obj, R_DRAWY2) - zg_geti(g, obj, R_DRAWY1);
	if (zg_geti(g, obj, 0x0a0) && (lines & 1)) zg_seti(g, obj, R_WAVESIGN, -zg_geti(g, obj, R_WAVESIGN));
	float phase = zg_getf(g, obj, R_WAVEPHASE) + (float)zg_geti(g, obj, 0x09c) * (1.0f / 60.0f);
	if (!(phase < 360.0f)) phase -= 360.0f;
	zg_setf(g, obj, R_WAVEPHASE, phase);
}

void zg_draw_char(ZgGame *g, int obj, Surface *dst)
{
	int fn = zg_geti(g, obj, R_DRAWFN), bmp = zg_geti(g, obj, R_BMPID);
	if (fn == ZG_DRAW_NONE || bmp < 0 || bmp >= g->scene.nimages) return;
	const Surface *img = &g->scene.image[bmp];
	int x = (int)zg_getf(g, obj, R_XDWPOS), y = (int)zg_getf(g, obj, R_YDWPOS);
	int sx = zg_geti(g, obj, R_DRAWX1), sy = zg_geti(g, obj, R_DRAWY1);
	int w = zg_geti(g, obj, R_DRAWX2) - sx, h = zg_geti(g, obj, R_DRAWY2) - sy;
	if (w <= 0 || h <= 0) return;
	switch (fn) {
	case ZG_DRAW_HALF_A:
		blit_half(dst, x, y, img, sx, sy, w, h);
		break;
	case ZG_DRAW_RANDOM: {      /* each line shifted sideways by up to dGapSz */
		int gap = zg_geti(g, obj, R_GAPSZ);
		for (int r = 0; r < h; r++) {
			int shift = gap > 0 ? rnd(g, 2 * gap + 1) - gap : 0;
			gfx_blit(dst, x + shift, y + r, img, sx, sy + r, w, 1, 1);
		}
		break;
	}
	case ZG_DRAW_NUMBER: {
		/* variable l0, its last digit at the object, the rest to the left;
		 * the digit pictures run 0123456789- along the image */
		int cw = zg_geti(g, obj, R_WIDTH), ch = zg_geti(g, obj, R_HEIGHT);
		int per_row = zg_geti(g, obj, R_PERROW), top = zg_geti(g, obj, R_SRCY);
		int v = zg_geti(g, obj, R_L);
		unsigned rest = v < 0 ? 0u - (unsigned)v : (unsigned)v;
		if (per_row <= 0) per_row = 1;
		int at = 0;
		do {
			int digit = (int)(rest % 10);
			gfx_blit(dst, x - at * cw, y, img, (digit % per_row) * cw, top + (digit / per_row) * ch, cw, ch, 1);
			rest /= 10;
			at++;
		} while (rest);
		if (v < 0)
			gfx_blit(dst, x - at * cw, y, img, (10 % per_row) * cw, top + (10 / per_row) * ch, cw, ch, 1);
		break;
	}
	case ZG_DRAW_WAVE:
		draw_wave(g, obj, dst, x, y, img, sx, sy, w, h);
		break;
	default:        /* normal */
		gfx_blit(dst, x, y, img, sx, sy, w, h, 1);
		break;
	}
}

/* floor() for screen positions the way the original works it out */
static float near_floor(float v)
{
	if (v < 0) v -= 0.99f;
	return (float)(int)v;
}

/* A character drawing event, after its own action: every active character of its
 * layer takes up its new position and is drawn, in id order. */
typedef struct {
	Surface *dst;           /* NULL: this step's picture is not shown */
	int cleared;
	/* a full-screen backdrop waiting to be drawn together with the map above
	 * it, so no pixel is written twice (measured faster on the device) */
	Surface backdrop;
	int has_backdrop;
} Picture;

static void settle(Picture *p)
{
	if (!p->dst) return;
	if (p->has_backdrop) {
		gfx_blit(p->dst, 0, 0, &p->backdrop, 0, 0, p->backdrop.w, p->backdrop.h, 0);
		p->has_backdrop = 0;
		p->cleared = 1;
	} else if (!p->cleared) {
		gfx_fill(p->dst, 0, 0, p->dst->w, p->dst->h, 0);
		p->cleared = 1;
	}
}

/* is this the first thing drawn, a plain 640x480 picture covering the screen? */
static int as_backdrop(ZgGame *g, int c, Picture *p)
{
	int bmp = zg_geti(g, c, R_BMPID);
	if (p->cleared || p->has_backdrop || zg_geti(g, c, R_DRAWFN) != ZG_DRAW_LAYER
	    || bmp < 0 || bmp >= g->scene.nimages) return 0;
	const Surface *img = &g->scene.image[bmp];
	if ((int)zg_getf(g, c, R_XDWPOS) || (int)zg_getf(g, c, R_YDWPOS) || zg_geti(g, c, R_DRAWX1)
	    || zg_geti(g, c, R_DRAWY1) || zg_geti(g, c, R_DRAWX2) != p->dst->w
	    || zg_geti(g, c, R_DRAWY2) != p->dst->h || img->w != p->dst->w || img->h < p->dst->h) return 0;
	p->backdrop = *img;
	p->backdrop.h = p->dst->h;
	p->has_backdrop = 1;
	return 1;
}

static void draw_layer(ZgGame *g, int ev, Picture *p)
{
	const int layer = zg_geti(g, ev, R_LAYER);
	const float ox = near_floor(zg_getf(g, ev, R_XNPOS)), oy = near_floor(zg_getf(g, ev, R_YNPOS));
	for (int c = g->scene.charstart; c < g->scene.total; c++) {
		if (zg_geti(g, c, R_KIND) != ZG_KIND_CHAR || zg_geti(g, c, R_STATE) != ZG_ACTIVE
		    || zg_geti(g, c, R_LAYER) != layer) continue;
		zg_seti(g, c, R_XPOS, zg_geti(g, c, R_XNPOS));
		zg_seti(g, c, R_YPOS, zg_geti(g, c, R_YNPOS));
		zg_seti(g, c, R_ZPOS, zg_geti(g, c, R_ZNPOS));
		float x = zg_getf(g, c, R_XPOS) - ox, y = zg_getf(g, c, R_YPOS) - oy;
		if (x < 0) x -= 0.99f;
		if (y < 0) y -= 0.99f;
		zg_setf(g, c, R_XDWPOS, x);
		zg_setf(g, c, R_YDWPOS, y);
		if (p->dst && zg_geti(g, c, R_DRAWFN) != ZG_DRAW_NONE && !(g->hide_text && layer == LAYER_WORDS)
		    && !as_backdrop(g, c, p)) {
			settle(p);
			const int moved = layer == LAYER_WORDS && zg_mirrored(g)
			                  && zg_geti(g, c, R_SCRIPTID) == HEAD_NUMBERS_SCRIPT
			                  && zg_geti(g, c, R_DRAWFN) == ZG_DRAW_NUMBER;
			if (moved) zg_setf(g, c, R_XDWPOS, mirrored_number_x(g, c, x, p->dst->w));
			zg_draw_char(g, c, p->dst);
			if (moved) zg_setf(g, c, R_XDWPOS, x);
		}
		if (zg_geti(g, c, R_DRAWFN) == ZG_DRAW_WAVE) wave_advance(g, c);
	}
}

/* A map drawing event: its position is the part of the map on screen. */
static void draw_map(ZgGame *g, int ev, Picture *p)
{
	const TileMap *m = zg_event_map(g, ev);
	const int camx = (int)near_floor(zg_getf(g, ev, R_XNPOS));
	const int camy = (int)near_floor(zg_getf(g, ev, R_YNPOS));
	zg_seti(g, ev, R_XPOS, zg_geti(g, ev, R_XNPOS));
	zg_seti(g, ev, R_YPOS, zg_geti(g, ev, R_YNPOS));
	if (!p->dst || !m) return;
	if (p->has_backdrop) {
		gfx_scene_fast(p->dst, &p->backdrop, m, camx, camy);
		p->has_backdrop = 0;
		p->cleared = 1;
	} else {
		settle(p);
		gfx_map_draw(p->dst, m, camx, camy);
	}
}

/* ---------------------------------------------------------- the frame */

void zg_game_step(ZgGame *g, unsigned keys, Surface *dst)
{
	g->keys = zg_mirrored(g) ? mirrored_keys(keys) : keys;
	g->naudio = 0;
	/* 1. the characters act, asleep ones too */
	for (int e = g->scene.charstart; e < g->scene.total; e++) {
		if (zg_geti(g, e, R_STATE) < ZG_SLEEP) continue;
		g->current = e;
		if (zg_geti(g, e, R_KIND) == ZG_KIND_CHAR) act(g, e);
	}
	/* 2. the drawing events, in id order. Positions are taken up every step,
	 * whether or not this step's picture is shown. */
	Picture picture = { dst, 0, { 0, 0, 0 }, 0 };
	int to_turn = dst && zg_mirrored(g);    /* the world, not yet turned round */
	for (int e = 0; e < g->scene.ndraw && e < g->scene.total; e++) {
		if (zg_geti(g, e, R_STATE) < ZG_SLEEP) continue;
		g->current = e;
		const int kind = zg_geti(g, e, R_KIND);
		if (kind == ZG_KIND_PARTICLEDRAW) {
			/* handled by its kind alone (asleep ones too): running an
			 * action would overwrite its settings */
			if (picture.dst && (zg_geti(g, e, R_STATE) == ZG_ACTIVE || zg_particles_live(g, e)))
				settle(&picture);
			zg_particles_step(g, e, picture.dst);
			continue;
		}
		if (kind != ZG_KIND_CHARDRAW && kind != ZG_KIND_MAPDRAW) continue;
		if (to_turn && kind == ZG_KIND_CHARDRAW && zg_geti(g, e, R_LAYER) == LAYER_WORDS) {
			settle(&picture);
			gfx_mirror(dst, 0, 0, dst->w, dst->h);
			to_turn = 0;
		}
		act(g, e);
		if (zg_geti(g, e, R_STATE) != ZG_ACTIVE) continue;
		if (kind == ZG_KIND_CHARDRAW) draw_layer(g, e, &picture);
		else draw_map(g, e, &picture);
	}
	settle(&picture);
	if (to_turn) gfx_mirror(dst, 0, 0, dst->w, dst->h);
	if (dst && g->fade) gfx_fade(dst, g->fade);
	g->steps++;
	/* 3. saving, loading and scene changes take effect once the frame is finished */
	if (g->save_slot) {
		zg_save(g, g->save_slot - 1);
		g->save_slot = 0;
	}
	if (g->load_slot) {
		int slot = g->load_slot - 1;
		g->load_slot = 0;
		if (zg_load(g, slot) == 0) {
			g->next_scene = 0;
			return;
		}
	}
	if (g->next_scene) {
		int next = g->next_scene;
		g->next_scene = 0;
		if (load_scene(g, next) != 0) g->quit = 1;
	}
}
