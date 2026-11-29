/* The frame loop, event actions, animation and character drawing, in the order
 * zg.exe 1.6.3 does them. */
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ACT_INIT = 0, ACT_SCRIPT = 1, ACT_SCRIPT_NOMOVE = 3, ACT_ANIM_SLEEP = 6, ACT_ANIM_LOOP = 8 };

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
	fprintf(stderr, "engine: scene %d (%d events) at step %ld\n", id, next.total, g->steps);
	return 0;
}

int zg_game_start(ZgGame *g, int scene_id)
{
	memset(g, 0, sizeof(*g));
	g->rng = 12345;
	return load_scene(g, scene_id);
}

void zg_game_stop(ZgGame *g)
{
	free(g->obj);
	zg_scene_free(&g->scene);
	memset(g, 0, sizeof(*g));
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
	return zg_geti(g, obj, R_RETVAL);
}

static void move_by_add(ZgGame *g, int obj)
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
		if (action == ACT_SCRIPT && zg_geti(g, obj, R_STATE) == ZG_ACTIVE) move_by_add(g, obj);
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
			move_by_add(g, obj);
			if (zg_animate(g, obj) == 0 && action == ACT_ANIM_SLEEP)
				zg_seti(g, obj, R_STATE, ZG_SLEEP);
		}
		break;
	}
}

/* ------------------------------------------------------------- drawing */

static int rnd(ZgGame *g, int n)
{
	g->rng = g->rng * 1103515245u + 12345u;
	return (int)((g->rng >> 8) % (uint32_t)n);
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

static void draw_char(ZgGame *g, int obj, Surface *dst)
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
	default:        /* normal; wave and number are not written yet */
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
static void draw_layer(ZgGame *g, int ev, Surface *dst)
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
		if (dst) draw_char(g, c, dst);
	}
}

/* ---------------------------------------------------------- the frame */

void zg_game_step(ZgGame *g, unsigned keys, Surface *dst)
{
	g->keys = keys;
	g->naudio = 0;
	/* 1. the characters act, asleep ones too */
	for (int e = g->scene.charstart; e < g->scene.total; e++) {
		if (zg_geti(g, e, R_STATE) < ZG_SLEEP) continue;
		g->current = e;
		if (zg_geti(g, e, R_KIND) == ZG_KIND_CHAR) act(g, e);
	}
	/* 2. the drawing events, in id order. Positions are taken up every step,
	 * whether or not this step's picture is shown. */
	if (dst) gfx_fill(dst, 0, 0, dst->w, dst->h, 0);
	for (int e = 0; e < g->scene.ndraw && e < g->scene.total; e++) {
		if (zg_geti(g, e, R_STATE) < ZG_SLEEP) continue;
		g->current = e;
		if (zg_geti(g, e, R_KIND) != ZG_KIND_CHARDRAW) continue;    /* map, particles: next */
		act(g, e);
		if (zg_geti(g, e, R_STATE) == ZG_ACTIVE) draw_layer(g, e, dst);
	}
	g->steps++;
	/* 3. a scene change takes effect once the frame is finished */
	if (g->next_scene) {
		int next = g->next_scene;
		g->next_scene = 0;
		if (load_scene(g, next) != 0) g->quit = 1;
	}
}
