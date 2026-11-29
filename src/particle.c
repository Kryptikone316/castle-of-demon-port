/* Particles, as zg.exe 1.6.3 runs them. A particle drawing event's record holds
 * the settings (below) and the running totals; the particles themselves are kept
 * beside it and are not part of a save. Only what this game uses is written:
 * movement 3, 4, 5, 6 and 10, drawing 4, 9, 10, 14, 15, 16 and 18, no history
 * and no ring-shaped starting area. A scene that asks for more is reported. */
#include "engine.h"
#include "trig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* byte offsets in a particle drawing event's record */
enum {
	P_TOTAL = 0x008, P_HISTORY = 0x00c, P_LIFE = 0x010, P_COUNT = 0x014, P_FRAMESKIP = 0x018,
	P_X = 0x01c, P_Y = 0x020, P_XRANGE = 0x024, P_XBACK = 0x028, P_YRANGE = 0x02c, P_YBACK = 0x030,
	P_DIR = 0x034, P_DIRRANGE = 0x038, P_DIRBACK = 0x03c,
	P_SPEED = 0x040, P_SPEEDRANGE = 0x044, P_SPEEDBACK = 0x048,
	P_COLOUR = 0x054,               /* red, green, blue */
	P_COLOUREND = 0x068,
	P_TURN = 0x074, P_SPEEDUP = 0x078,
	P_WINDX = 0x07c, P_WINDXBACK = 0x080, P_WINDY = 0x084, P_WINDYBACK = 0x088,
	P_DRIFTX = 0x08c, P_DRIFTXBACK = 0x090, P_DRIFTY = 0x094, P_DRIFTYBACK = 0x098,
	P_DELTA = 0x09c,                /* time step, in hundredths */
	P_GRAVITY = 0x0a0, P_GRAVITYX = 0x0a4,
	P_MOVE = 0x0b0, P_DRAW = 0x0b4, P_SYNC = 0x0b8, P_GATHER = 0x0bc,
	P_SKIPCOUNT = 0x0c0, P_ONCE = 0x0c4, P_LIVE = 0x0c8,
	P_SPRITE = 0x0fc, P_RING = 0x100,
	P_DIRSTEP = 0x120, P_DIRSTEPEACH = 0x124, P_SYNCMAP = 0x128,
	P_CHIPFIRST = 0x12c, P_CHIPLAST = 0x130, P_BOUNCE = 0x134, P_DIEONHIT = 0x138,
	P_DRIFTSUMX = 0x0e8, P_DRIFTSUMY = 0x0ec,     /* float */
	P_AIM = 0x16c
};
enum { MOVE_GRAVITY_MAP = 3, MOVE_VECTOR = 4, MOVE_NATURAL = 5, MOVE_NATURAL_MAP = 6, MOVE_GATHER = 10 };
enum { DRAW_PAPER = 4, DRAW_GRAIN = 9, DRAW_DUST = 10, DRAW_LINE = 14, DRAW_SHARD = 15,
       DRAW_SPRITE = 16, DRAW_SPRITE_ONCE = 18 };
#define MAX_PARTICLES 8192

struct ZgParticle {
	int32_t alive;          /* 0 free; else frames lived, below 0 while ending */
	float x, y, px, py;     /* now, and before this step's movement */
	float vx, vy, dir, speed;
};

#define I(off)    zg_geti(g, ev, (off))
#define F(off)    zg_getf(g, ev, (off))

static int is_particles(const ZgGame *g, int ev)
{
	return ev >= 0 && ev < g->scene.total && ev < ZG_MAX_DRAWS
	       && zg_geti(g, ev, R_KIND) == ZG_KIND_PARTICLEDRAW && g->particles[ev];
}

static int total_of(const ZgGame *g, int ev)
{
	int n = zg_geti(g, ev, P_TOTAL);
	return n < 0 ? 0 : n > MAX_PARTICLES ? MAX_PARTICLES : n;
}

void zg_particles_stop(ZgGame *g)
{
	for (int i = 0; i < ZG_MAX_DRAWS; i++) {
		free(g->particles[i]);
		g->particles[i] = NULL;
	}
}

/* empty arrays for the scene as it now stands (also after loading a save) */
void zg_particles_start(ZgGame *g)
{
	zg_particles_stop(g);
	for (int ev = 0; ev < g->scene.ndraw && ev < g->scene.total && ev < ZG_MAX_DRAWS; ev++) {
		if (I(R_KIND) != ZG_KIND_PARTICLEDRAW) continue;
		const int n = total_of(g, ev), move = I(P_MOVE), draw = I(P_DRAW);
		zg_seti(g, ev, P_LIVE, 0);
		g->particles[ev] = calloc(n ? (size_t)n : 1, sizeof(struct ZgParticle));
		const int moves = move == 0 || move == MOVE_GRAVITY_MAP || move == MOVE_VECTOR
		                  || move == MOVE_NATURAL || move == MOVE_NATURAL_MAP || move == MOVE_GATHER;
		const int draws = draw == 0 || draw == DRAW_PAPER || draw == DRAW_GRAIN || draw == DRAW_DUST
		                  || draw == DRAW_LINE || draw == DRAW_SHARD || draw == DRAW_SPRITE
		                  || draw == DRAW_SPRITE_ONCE;
		if (!moves || !draws || I(P_HISTORY) || I(P_RING) || I(P_AIM))
			fprintf(stderr, "particles: event %d of scene %d uses settings not written yet "
			        "(movement %d, drawing %d, history %d, ring %d, aim %d)\n",
			        ev, g->scene.id, move, draw, I(P_HISTORY), I(P_RING), I(P_AIM));
	}
}

/* ------------------------------------------------------------- creation */

/* "a random amount from 0 to range, less back" in whole numbers' scale */
static float spread(ZgGame *g, int range, int back)
{
	return zg_random_between(g, 0.0f, (float)range) - (float)back;
}

static void create(ZgGame *g, int ev, struct ZgParticle *p)
{
	p->x = (float)I(P_X);
	p->y = (float)I(P_Y);
	if (I(P_XRANGE)) p->x += spread(g, I(P_XRANGE), I(P_XBACK));
	if (I(P_YRANGE)) p->y += spread(g, I(P_YRANGE), I(P_YBACK));
	int dir = I(P_DIR) & 255;
	if (I(P_DIRRANGE)) dir = (int)(spread(g, I(P_DIRRANGE), I(P_DIRBACK)) + (float)dir) & 255;
	p->dir = (float)dir;
	float speed = (float)I(P_SPEED);
	if (I(P_SPEEDRANGE)) speed += spread(g, I(P_SPEEDRANGE), I(P_SPEEDBACK));
	p->speed = speed * 0.01f;
	const float dt = (float)I(P_DELTA) * 0.01f;
	p->vx = (float)((double)zg_dir_x(256, dir) * p->speed * dt * 0.0001);
	p->vy = (float)((double)zg_dir_y(256, dir) * p->speed * dt * 0.0001);
	p->px = p->x;
	p->py = p->y;
	p->alive = 1;
}

/* make up to P_COUNT new particles where there is room; how many were made */
int zg_particles_spawn(ZgGame *g, int ev)
{
	if (!is_particles(g, ev)) return 0;
	zg_seti(g, ev, P_DIR, I(P_DIR) & 255);
	const int want = I(P_COUNT), total = total_of(g, ev);
	int made = 0;
	for (int i = 0; i < total && made < want; i++) {
		struct ZgParticle *p = &g->particles[ev][i];
		if (p->alive) continue;
		create(g, ev, p);
		if (I(P_DIRSTEPEACH)) zg_seti(g, ev, P_DIR, I(P_DIR) + I(P_DIRSTEP));
		zg_seti(g, ev, P_LIVE, I(P_LIVE) + 1);
		made++;
	}
	if (!I(P_DIRSTEPEACH)) zg_seti(g, ev, P_DIR, I(P_DIR) + I(P_DIRSTEP));
	if (I(P_ONCE)) zg_seti(g, ev, R_STATE, ZG_SLEEP);
	return made;
}

/* the particle commands: place (and aim) the source, then create there */
void zg_particles_emit(ZgGame *g, int self, int ev, int count, float x, float y, const int *dir)
{
	if (!is_particles(g, ev)) return;
	zg_seti(g, ev, P_X, (int)x);
	zg_seti(g, ev, P_Y, (int)y);
	if (dir) zg_seti(g, ev, P_DIR, *dir);
	zg_seti(g, ev, P_COUNT, count);
	zg_seti(g, self, R_RETVAL, zg_particles_spawn(g, ev));
}

/* ------------------------------------------------------------- movement */

static void velocity_from_angle(struct ZgParticle *p)
{
	const int a = (int)p->dir & 255;
	p->vx = (float)((double)zg_dir_x(256, a) * p->speed * 0.0001);
	p->vy = (float)((double)zg_dir_y(256, a) * p->speed * 0.0001);
}

static void travel(struct ZgParticle *p, float dt)
{
	p->x += p->vx * dt;
	p->y += p->vy * dt;
}

static int solid(const TileMap *m, int tx, int ty, int first, int last)
{
	if (tx < 0 || ty < 0 || tx >= m->w || ty >= m->h) return 0;
	const int c = m->cells[(size_t)ty * m->w + tx];
	return c >= first && c <= last;
}

typedef struct { int l, t, r, b; } Span;

/* the tiles under a 3x3 box about a point */
static Span span_at(const TileMap *m, float x, float y)
{
	const float tile = (float)m->tile;
	Span s = { (int)((x - 1.0f) / tile), (int)((y - 1.0f) / tile),
	           (int)((x + 1.0f) / tile), (int)((y + 1.0f) / tile) };
	return s;
}

/* Bounce off the map. As for characters: a side counts when a solid tile now
 * covered lay beyond that side before. old_vx/vy settle a corner. */
static void hit_map(ZgGame *g, int ev, struct ZgParticle *p, float was_x, float was_y)
{
	const int map_event = I(P_SYNCMAP);
	if (map_event < 0 || map_event >= g->scene.total
	    || zg_geti(g, map_event, R_KIND) != ZG_KIND_MAPDRAW) return;
	const TileMap *m = zg_event_map(g, map_event);
	if (!m) return;
	const int first = I(P_CHIPFIRST), last = I(P_CHIPLAST) > first ? I(P_CHIPLAST) : first;
	const int tile = m->tile;
	const float old_vx = p->vx, old_vy = p->vy;
	Span n = span_at(m, p->x, p->y);
	const Span was = span_at(m, was_x, was_y);
	if (n.l < 0) n.l = 0;
	if (n.t < 0) n.t = 0;
	if (n.r >= m->w) n.r = m->w - 1;
	if (n.b >= m->h) n.b = m->h - 1;

	int sides = 0;          /* 1 top, 2 right, 4 bottom, 8 left */
	for (int ty = n.t; ty <= n.b; ty++)
		for (int tx = n.l; tx <= n.r; tx++) {
			if (!solid(m, tx, ty, first, last)) continue;
			if (was.t > ty) sides |= 1;
			if (was.r < tx) sides |= 2;
			if (was.b < ty) sides |= 4;
			if (was.l > tx) sides |= 8;
		}
	if (!sides) return;
	if (I(P_DIEONHIT) == 1) { p->alive = -1; return; }

	const float bounce = (float)I(P_BOUNCE) * 0.01f;
	const float top_y = (float)(was.t * tile) + 1.0f;
	const float bottom_y = (float)((was.b + 1) * tile - 1) - 0.5f;
	const float right_x = (float)((was.r + 1) * tile - 1) - 0.5f;
	const float left_x = (float)(was.l * tile) + 1.0f;
#define FLIP_X(to) do { p->x = (to); p->vx = -(bounce * p->vx); } while (0)
#define FLIP_Y(to) do { p->y = (to); p->vy = -(bounce * p->vy); } while (0)
	switch (sides) {
	case 1: FLIP_Y(top_y); return;
	case 2: FLIP_X(right_x); return;
	case 4: FLIP_Y(bottom_y); return;
	case 8: FLIP_X(left_x); return;
	case 3: case 6: case 9: case 12: break;
	default: return;
	}
	/* two sides: each edge without the corner they share */
	const int vertical = (sides & 1) ? 1 : 4, horizontal = (sides & 2) ? 2 : 8;
	const int row = vertical == 1 ? n.t : n.b, column = horizontal == 2 ? n.r : n.l;
	int met = 0;
	for (int tx = n.l; tx <= n.r; tx++) {
		if (tx == column || !solid(m, tx, row, first, last)) continue;
		FLIP_Y(vertical == 1 ? top_y : bottom_y);
		met = 1;
	}
	for (int ty = n.t; ty <= n.b; ty++) {
		if (ty == row || !solid(m, column, ty, first, last)) continue;
		FLIP_X(horizontal == 2 ? right_x : left_x);
		met = 1;
	}
	if (met) return;
	/* only the corner: give way on the slower axis */
	const int fast_x = abs((int)(old_vx * 100.0f)), fast_y = abs((int)(old_vy * 100.0f));
	if (fast_x < fast_y) FLIP_X(horizontal == 2 ? right_x : left_x);
	else FLIP_Y(vertical == 1 ? top_y : bottom_y);
#undef FLIP_X
#undef FLIP_Y
}

static void move(ZgGame *g, int ev, struct ZgParticle *p)
{
	const float dt = (float)I(P_DELTA) * 0.01f;
	const float was_x = p->x, was_y = p->y;
	switch (I(P_MOVE)) {
	case MOVE_GRAVITY_MAP:
		p->vx += (float)I(P_GRAVITYX) * 0.01f;
		p->vy += (float)I(P_GRAVITY) * 0.01f;
		travel(p, dt);
		hit_map(g, ev, p, was_x, was_y);
		break;
	case MOVE_NATURAL:
	case MOVE_NATURAL_MAP: {
		/* gravity, and gusts while the speed is still small */
		const float gust_x = (zg_random_between(g, 0.0f, (float)I(P_WINDX)) + F(P_DRIFTSUMX)
		                      - (float)I(P_WINDXBACK)) * 0.0001f;
		const float gust_y = (zg_random_between(g, 0.0f, (float)I(P_WINDY)) + F(P_DRIFTSUMY)
		                      - (float)I(P_WINDYBACK)) * 0.0001f;
		p->vx += (float)I(P_GRAVITYX) * 0.01f;
		p->vy += (float)I(P_GRAVITY) * 0.01f;
		if ((float)I(P_WINDX) * 0.01f > (float)abs((int)p->vx)) p->vx += gust_x;
		if ((float)I(P_WINDY) * 0.01f > (float)abs((int)p->vy)) p->vy += gust_y;
		travel(p, dt);
		if (I(P_MOVE) == MOVE_NATURAL_MAP) hit_map(g, ev, p, was_x, was_y);
		break;
	}
	case MOVE_GATHER: {
		/* turn toward the centre of an event */
		const int to = I(P_GATHER);
		const float turn = (float)I(P_TURN) * 0.01f;
		if (turn != 0.0f && to >= 0 && to < g->scene.total && zg_geti(g, to, R_STATE) == ZG_ACTIVE) {
			const int dx = (int)((float)zg_geti(g, to, R_CENTX) + zg_getf(g, to, R_XNPOS) - p->x);
			const int dy = (int)((float)zg_geti(g, to, R_CENTY) + zg_getf(g, to, R_YNPOS) - p->y);
			const int want = abs(dx) < 640 && abs(dy) < 640 ? zg_direction(dx, dy, 256) : 0;
			p->dir += (((want - (int)p->dir) & 255) > 128) ? -turn : turn;
		}
		p->speed += (float)I(P_SPEEDUP) * 0.01f;
		velocity_from_angle(p);
		travel(p, dt);
		break;
	}
	case MOVE_VECTOR:
		p->dir += (float)I(P_TURN) * 0.01f;
		p->speed += (float)I(P_SPEEDUP) * 0.01f;
		velocity_from_angle(p);
		travel(p, dt);
		break;
	}
}

/* ------------------------------------------------------------- drawing */

static void dot(Surface *dst, int x, int y, uint16_t c)
{
	if (x >= 0 && y >= 0 && x < dst->w && y < dst->h) dst->px[(size_t)y * dst->w + x] = c;
}

static void half_dot(Surface *dst, int x, int y, uint16_t c)
{
	if (x < 0 || y < 0 || x >= dst->w || y >= dst->h) return;
	uint16_t *d = &dst->px[(size_t)y * dst->w + x];
	*d = (uint16_t)(((c & 0xf7de) >> 1) + ((*d & 0xf7de) >> 1));
}

static void line(Surface *dst, int x0, int y0, int x1, int y1, uint16_t c)
{
	const int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
	if (dx > 2048 || -dy > 2048) return;
	for (int err = dx + dy; ; ) {
		dot(dst, x0, y0, c);
		if (x0 == x1 && y0 == y1) break;
		const int e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

/* the colour has moved this far from the first to the last by this age */
static uint16_t faded(const ZgGame *g, int ev, int age)
{
	const int life = I(P_LIFE) > 0 ? I(P_LIFE) : 1;
	int c[3];
	for (int k = 0; k < 3; k++) {
		const float from = (float)I(P_COLOUR + 4 * k);
		const float step = (from - (float)I(P_COLOUREND + 4 * k)) / (float)life;
		c[k] = (int)(from - (float)age * step) & 255;
	}
	return gfx_rgb(c[0], c[1], c[2]);
}

/* a little randomness for looks only, so that showing or skipping a picture
 * never changes what the game does */
static int jitter(ZgGame *g, int n, int back)
{
	g->fx_rng = g->fx_rng * 214013u + 2531011u;
	return (int)(((g->fx_rng >> 16) & 0x7fff) * n / 32767) - back;
}

/* a sprite's own animation: the next frame of the first pattern when due */
static void tick(ZgGame *g, int sprite)
{
	const int data = zg_geti(g, sprite, R_ANIMID);
	if (data <= 0 || data >= g->scene.total) return;
	const int wait = zg_geti(g, sprite, R_ANMCNT);
	if (wait) {
		zg_seti(g, sprite, R_ANMCNT, wait - 1);
		return;
	}
	const int frame = zg_geti(g, sprite, R_NOWFRM);
	zg_show_frame(g, sprite, frame < zg_geti(g, data, 0x014) ? frame + 1 : 0);
}

/* draw a sprite particle through its character event's own drawing method */
static void draw_sprite(ZgGame *g, int ev, const struct ZgParticle *p, int ox, int oy, Surface *dst)
{
	const int sprite = I(P_SPRITE);
	if (sprite < 0 || sprite >= g->scene.total) return;
	if (I(P_DRAW) == DRAW_SPRITE_ONCE) {   /* the animation runs once in a lifetime */
		const int data = zg_geti(g, sprite, R_ANIMID);
		if (data > 0 && data < g->scene.total) {
			const int frames = zg_geti(g, data, 0x014) + 1;
			zg_show_frame(g, sprite, (int)((float)frames / (float)(I(P_LIFE) + 1) * (float)p->alive));
		}
	}
	zg_setf(g, sprite, R_XDWPOS, (float)ox + p->x - (float)zg_geti(g, sprite, R_CENTX));
	zg_setf(g, sprite, R_YDWPOS, (float)oy + p->y - (float)zg_geti(g, sprite, R_CENTY));
	zg_draw_char(g, sprite, dst);
}

static void draw(ZgGame *g, int ev, const struct ZgParticle *p, int ox, int oy, Surface *dst)
{
	if (p->alive <= 0) return;
	const int style = I(P_DRAW);
	if (style == DRAW_SPRITE || style == DRAW_SPRITE_ONCE) {
		draw_sprite(g, ev, p, ox, oy, dst);
		return;
	}
	const uint16_t c = faded(g, ev, p->alive);
	const int x = (int)p->x + ox, y = (int)p->y + oy;
	switch (style) {
	case DRAW_PAPER: {      /* five dots, each a step from the last */
		int at_x = x, at_y = y;
		dot(dst, x, y, c);
		for (int k = 0; k < 4; k++) {
			at_x += jitter(g, 3, 1);
			at_y += jitter(g, 3, 1);
			dot(dst, at_x, at_y, c);
		}
		break;
	}
	case DRAW_GRAIN:        /* the original alternates a + and a dot: arms half */
		half_dot(dst, x - 1, y, c);
		half_dot(dst, x + 1, y, c);
		half_dot(dst, x, y - 1, c);
		half_dot(dst, x, y + 1, c);
		dot(dst, x, y, c);
		break;
	case DRAW_DUST: {       /* three dots scattered about the point */
		static const int reach[3] = { 3, 3, 2 };
		for (int k = 0; k < 3; k++) {
			const int jx = jitter(g, 2 * reach[k], reach[k]);
			const int jy = jitter(g, 2 * reach[k], reach[k]);
			dot(dst, x + jx, y + jy, c);
		}
		break;
	}
	case DRAW_SHARD:
		dot(dst, x, y, c);
		dot(dst, x + 1, y, c);
		dot(dst, x, y + 1, c);
		dot(dst, x + 1, y + 1, c);
		break;
	case DRAW_LINE:         /* from where it was to where it is */
		line(dst, (int)p->px + ox, (int)p->py + oy, x, y, c);
		break;
	}
}

/* ------------------------------------------------------------ the frame */

int zg_particles_live(const ZgGame *g, int ev)
{
	return is_particles(g, ev) && zg_geti(g, ev, P_LIVE) > 0;
}

int zg_particles_total(const ZgGame *g)
{
	int n = 0;
	for (int ev = 0; ev < g->scene.ndraw && ev < ZG_MAX_DRAWS; ev++)
		if (zg_particles_live(g, ev)) n += zg_geti(g, ev, P_LIVE);
	return n;
}

/* A particle drawing event's turn in the frame. dst is NULL when this step's
 * picture is not shown. */
void zg_particles_step(ZgGame *g, int ev, Surface *dst)
{
	if (!is_particles(g, ev)) return;
	if (I(R_STATE) == ZG_ACTIVE) {
		zg_seti(g, ev, P_SKIPCOUNT, I(P_SKIPCOUNT) + 1);
		if (I(P_SKIPCOUNT) > I(P_FRAMESKIP)) {
			zg_seti(g, ev, P_SKIPCOUNT, 0);
			zg_particles_spawn(g, ev);
		}
	}
	if (I(P_LIVE) <= 0) return;

	/* particle positions are measured from the event they keep step with */
	int ox = 0, oy = 0;
	const int sync = I(P_SYNC);
	if (sync > 0 && sync < g->scene.total) {
		if (I(P_SYNCMAP)) {
			ox = -(int)zg_getf(g, sync, R_XNPOS);
			oy = -(int)zg_getf(g, sync, R_YNPOS);
		} else {
			ox = (int)zg_getf(g, sync, R_XDWPOS) + zg_geti(g, sync, R_CENTX);
			oy = (int)zg_getf(g, sync, R_YDWPOS) + zg_geti(g, sync, R_CENTY);
		}
	}
	zg_setf(g, ev, P_DRIFTSUMX, F(P_DRIFTSUMX) + zg_random_between(g, 0.0f, (float)I(P_DRIFTX))
	        - (float)I(P_DRIFTXBACK));
	zg_setf(g, ev, P_DRIFTSUMY, F(P_DRIFTSUMY) + zg_random_between(g, 0.0f, (float)I(P_DRIFTY))
	        - (float)I(P_DRIFTYBACK));

	if (I(P_DRAW) >= DRAW_SPRITE) {         /* the sprite's own animation ticks once */
		const int sprite = I(P_SPRITE);
		if (sprite >= 0 && sprite < g->scene.total) tick(g, sprite);
	}

	const int total = total_of(g, ev), life = I(P_LIFE);
	for (int i = 0; i < total; i++) {
		struct ZgParticle *p = &g->particles[ev][i];
		if (!p->alive) continue;
		p->px = p->x;
		p->py = p->y;
		if (p->alive > 0) move(g, ev, p);
		if (dst) draw(g, ev, p, ox, oy, dst);
		p->alive++;
		if (!p->alive) zg_seti(g, ev, P_LIVE, I(P_LIVE) - 1);
		if (p->alive > life) p->alive = -1;
	}
}

/* ------------------------------------------------------------ collision */

/* hit_particle_ref: particles of `ev` within `reach` of self's box are counted
 * into cRetVal; they are removed, or thrown back at `rate` percent of their speed
 * (below 0: left alone) */
void zg_particles_hit(ZgGame *g, int self, int ev, int reach, int rate, int erase)
{
	zg_seti(g, self, R_RETVAL, 0);
	if (!is_particles(g, ev)) return;
	const float nx = zg_getf(g, self, R_XNPOS), ny = zg_getf(g, self, R_YNPOS);
	const float lx = zg_getf(g, self, R_XPOS), ly = zg_getf(g, self, R_YPOS);
	const int hl = zg_geti(g, self, 0x134), ht = zg_geti(g, self, 0x138);
	const int hr = zg_geti(g, self, 0x13c), hb = zg_geti(g, self, 0x140);
	const float r = (float)reach, back = (float)rate * 0.01f;
	const int total = total_of(g, ev);
	for (int i = 0; i < total; i++) {
		struct ZgParticle *p = &g->particles[ev][i];
		if (!p->alive) continue;
		if (r + p->x < (float)hl + nx || r + p->y < (float)ht + ny
		    || p->x - r > (float)hr + nx || p->y - r > (float)hb + ny) continue;
		zg_seti(g, self, R_RETVAL, zg_geti(g, self, R_RETVAL) + 1);
		if (erase) {
			p->alive = 0;
			zg_seti(g, ev, P_LIVE, I(P_LIVE) - 1);
			continue;
		}
		if (back < 0.0f) continue;
		/* which sides of the box it came from, judged where both last were */
		int sides = 0;
		if (r + p->py < (float)ht + ly) { sides |= 1; p->vy = -(back * p->vy); }
		if (p->px - r > (float)hr + lx) { sides |= 2; p->vx = -(back * p->vx); }
		if (p->py - r > (float)hb + ly) { sides |= 4; p->vy = -(back * p->vy); }
		if (r + p->px < (float)hl + lx) { sides |= 8; p->vx = -(back * p->vx); }
		static const short mirror[13] = { -1, 192, 0, 224, 64, -1, 32, -1, 128, 160, -1, -1, 96 };
		if (sides >= 1 && sides <= 12 && mirror[sides] >= 0)
			p->dir = (float)((int)(2.0f * (float)mirror[sides] - p->dir) & 255);
		p->speed *= back;
	}
}
