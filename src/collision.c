/* The commands that test an object against other objects and against maps,
 * following zg.exe 1.6.3. Boxes are the record's hit rectangle added to a
 * position: "next" (cXnpos, being worked out) or "last" (cXpos, as drawn). */
#include "engine.h"

#include <stddef.h>

#define HIT_X1 0x134
#define HIT_Y1 0x138
#define HIT_X2 0x13c
#define HIT_Y2 0x140
#define R_HITDIR 0x028

enum { SIDE_TOP = 1, SIDE_RIGHT = 2, SIDE_BOTTOM = 4, SIDE_LEFT = 8 };

typedef struct { float x1, y1, x2, y2; } Box;

static Box box_at(const ZgGame *g, int obj, int xoff, int yoff)
{
	const float x = zg_getf(g, obj, xoff), y = zg_getf(g, obj, yoff);
	Box b = { (float)zg_geti(g, obj, HIT_X1) + x, (float)zg_geti(g, obj, HIT_Y1) + y,
	          (float)zg_geti(g, obj, HIT_X2) + x, (float)zg_geti(g, obj, HIT_Y2) + y };
	return b;
}
#define NEXT_BOX(o) box_at(g, (o), R_XNPOS, R_YNPOS)
#define LAST_BOX(o) box_at(g, (o), R_XPOS, R_YPOS)

/* an active character overlapping `s`, with the original's 0.99 pixel margin */
static int overlaps(const ZgGame *g, const Box *s, int other)
{
	if (zg_geti(g, other, R_KIND) != ZG_KIND_CHAR || zg_geti(g, other, R_STATE) != ZG_ACTIVE) return 0;
	const Box o = NEXT_BOX(other);
	const float t = 0.99f;
	return !(o.x2 + t < s->x1 || o.y2 + t < s->y1 || o.x1 - t > s->x2 || o.y1 - t > s->y2);
}

/* which sides of `self` met `other`, judged from where both were last */
static int sides_met(const ZgGame *g, int self, int other)
{
	const Box s = LAST_BOX(self), o = LAST_BOX(other);
	int d = 0;
	if (o.y2 < s.y1) d |= SIDE_TOP;
	if (o.x1 > s.x2) d |= SIDE_RIGHT;
	if (o.y1 > s.y2) d |= SIDE_BOTTOM;
	if (o.x2 < s.x1) d |= SIDE_LEFT;
	return d;
}

static void clip_range(const ZgGame *g, int *first, int *last)
{
	if (*first < 0) *first = 0;
	if (*last >= g->scene.total) *last = g->scene.total - 1;
}

/* hit_evt */
void zg_hit_rects(ZgGame *g, int self, int first, int last)
{
	const Box s = NEXT_BOX(self);
	zg_seti(g, self, R_HITEVT, 0);
	zg_seti(g, self, R_RETVAL, 0);
	clip_range(g, &first, &last);
	for (int o = first; o <= last; o++) {
		if (o == self || !overlaps(g, &s, o)) continue;
		zg_seti(g, o, R_HITEVT, self);
		zg_seti(g, o, R_HITDIR, sides_met(g, self, o));
		zg_seti(g, self, R_RETVAL, zg_geti(g, self, R_RETVAL) + 1);
		zg_seti(g, self, R_HITEVT, o);
	}
}

/* Move self out of `o` on one side. With `check`, only if that is a move in the
 * right direction. */
static int push_out(ZgGame *g, int self, int o, int side, int check)
{
	const Box s = NEXT_BOX(self), b = NEXT_BOX(o);
	float delta;
	int vertical = side == SIDE_TOP || side == SIDE_BOTTOM;
	switch (side) {
	case SIDE_TOP:    delta = b.y2 - s.y1 + 1.0f; if (check && !(delta > 0)) return 0; break;
	case SIDE_BOTTOM: delta = b.y1 - s.y2 - 1.0f; if (check && !(delta < 0)) return 0; break;
	case SIDE_LEFT:   delta = b.x2 - s.x1 + 1.0f; if (check && !(delta > 0)) return 0; break;
	default:          delta = b.x1 - s.x2 - 1.0f; if (check && !(delta < 0)) return 0; break;
	}
	int pos = vertical ? R_YNPOS : R_XNPOS;
	zg_setf(g, self, pos, zg_getf(g, self, pos) + delta);
	zg_seti(g, self, vertical ? R_YADD : R_XADD, 0);
	return 1;
}

static void touched(ZgGame *g, int self, int o, int side)
{
	zg_seti(g, self, R_HITEVT, o);
	zg_seti(g, o, R_HITEVT, self);
	zg_seti(g, o, R_HITDIR, side);
}

/* hit_evt_act: returns every side met; only sides in `mask` push. */
int zg_hit_rects_solid(ZgGame *g, int self, int first, int last, int mask)
{
	const Box s = NEXT_BOX(self);
	int head = 0, count = 0, all = 0, applied = 0;
	zg_seti(g, self, R_HITEVT, 0);
	zg_seti(g, self, R_RETVAL, 0);
	clip_range(g, &first, &last);
	/* the objects met are chained through their cHitEvt, newest first */
	for (int o = first; o <= last; o++) {
		if (o == self || !overlaps(g, &s, o)) continue;
		zg_seti(g, o, R_HITEVT, head);
		head = o;
		count++;
	}
	if (count > 1) {
		for (int o = head; o > 0 && o < g->scene.total; ) {
			int met = sides_met(g, self, o), side = met & mask;
			int next = zg_geti(g, o, R_HITEVT);
			all |= met;
			zg_seti(g, o, R_HITEVT, 0);
			/* several at once: only single sides act */
			if ((side == 1 || side == 2 || side == 4 || side == 8) && push_out(g, self, o, side, 1)) {
				touched(g, self, o, side);
				applied++;
			}
			o = next;
		}
	} else if (count == 1) {
		int met = sides_met(g, self, head), side = met & mask, how = 0;
		all = met;
		zg_seti(g, head, R_HITEVT, 0);
		switch (side) {     /* corners favour top, then bottom */
		case 1: case 3: case 9:   how = SIDE_TOP; break;
		case 4: case 6: case 12:  how = SIDE_BOTTOM; break;
		case 2:                   how = SIDE_RIGHT; break;
		case 8:                   how = SIDE_LEFT; break;
		}
		if (how) {
			push_out(g, self, head, how, 0);
			touched(g, self, head, side);
			applied = 1;
		}
	}
	zg_seti(g, self, R_RETVAL, applied);
	return all;
}

/* ------------------------------------------------------------- maps */

TileMap *zg_event_map(ZgGame *g, int mapevent)
{
	if (mapevent < 0 || mapevent >= g->scene.total) return 0;
	int id = zg_geti(g, mapevent, R_B);             /* b0 of the map drawing event */
	return id >= 0 && id < g->scene.nmaps ? g->scene.map[id] : 0;
}

static int chip(const TileMap *m, int tx, int ty)
{
	if (tx < 0 || ty < 0 || tx >= m->w || ty >= m->h) return -1;
	return m->cells[(size_t)ty * m->w + tx];
}

typedef struct { int left, top, right, bottom; } Cells;

static Cells cells_under(const Box *b, int tile)
{
	Cells c = { (int)(b->x1 / tile), (int)(b->y1 / tile), (int)(b->x2 / tile), (int)(b->y2 / tile) };
	return c;
}

/* map_hit_act with a chip range: returns the sides that were pushed back. */
int zg_map_hit(ZgGame *g, int self, int mapevent, int first_chip, int last_chip)
{
	zg_seti(g, self, R_RETVAL, 0);
	const TileMap *m = zg_event_map(g, mapevent);
	if (!m) return 0;
	const int tile = m->tile;
	const Box nb = NEXT_BOX(self), lb = LAST_BOX(self);
	Cells n = cells_under(&nb, tile);
	const Cells was = cells_under(&lb, tile);
	if (n.left < 0) n.left = 0;
	if (n.top < 0) n.top = 0;
	if (n.right >= m->w) n.right = m->w - 1;
	if (n.bottom >= m->h) n.bottom = m->h - 1;
	/* a rebuilt level's shut border squares are ground to whatever feels for
	 * ground (a range with plain stone, 160, in it) */
	const int walls = g->shut_on && first_chip <= 160 && last_chip >= 160 && m == g->scene.map[0]
	                  && m->w == ZG_SHUT_W && m->h == ZG_SHUT_H;
#define SOLID(tx, ty) ((chip(m, (tx), (ty)) >= first_chip && chip(m, (tx), (ty)) <= last_chip) \
                       || (walls && g->shut[(ty) * ZG_SHUT_W + (tx)]))

	/* which sides: a solid tile now covered that was beyond that side before */
	int met = 0;
	for (int ty = n.top; ty <= n.bottom; ty++)
		for (int tx = n.left; tx <= n.right; tx++) {
			if (!SOLID(tx, ty)) continue;
			if (was.top > ty) met |= SIDE_TOP;
			if (was.right < tx) met |= SIDE_RIGHT;
			if (was.bottom < ty) met |= SIDE_BOTTOM;
			if (was.left > tx) met |= SIDE_LEFT;
		}
	if (!met) return 0;
	zg_seti(g, self, R_RETVAL, 1);

	const int vside = (met & SIDE_TOP) ? SIDE_TOP : (met & SIDE_BOTTOM);
	const int hside = (met & SIDE_LEFT) ? SIDE_LEFT : (met & SIDE_RIGHT);
	/* where self goes to be just clear on each side, from where it was */
	const float to_x = hside == SIDE_LEFT ? (float)(was.left * tile) - zg_geti(g, self, HIT_X1)
	                                      : (float)((was.right + 1) * tile - zg_geti(g, self, HIT_X2)) - 0.5f;
	const float to_y = vside == SIDE_TOP ? (float)(was.top * tile) - zg_geti(g, self, HIT_Y1)
	                                     : (float)((was.bottom + 1) * tile - zg_geti(g, self, HIT_Y2)) - 0.5f;
	int done = 0;
#define PUSH_X() (zg_setf(g, self, R_XNPOS, to_x), zg_seti(g, self, R_XADD, 0), done |= hside)
#define PUSH_Y() (zg_setf(g, self, R_YNPOS, to_y), zg_seti(g, self, R_YADD, 0), done |= vside)

	switch (met) {
	case SIDE_TOP: case SIDE_BOTTOM:
		PUSH_Y();
		break;
	case SIDE_LEFT: case SIDE_RIGHT:
		PUSH_X();
		break;
	case SIDE_TOP | SIDE_RIGHT: case SIDE_TOP | SIDE_LEFT:
	case SIDE_BOTTOM | SIDE_RIGHT: case SIDE_BOTTOM | SIDE_LEFT: {
		/* try each edge without the corner they share */
		const int row = vside == SIDE_TOP ? n.top : n.bottom;
		const int col = hside == SIDE_LEFT ? n.left : n.right;
		const int cx0 = hside == SIDE_LEFT ? n.left + 1 : n.left;
		const int cx1 = hside == SIDE_LEFT ? n.right : n.right - 1;
		const int cy0 = vside == SIDE_TOP ? n.top + 1 : n.top;
		const int cy1 = vside == SIDE_TOP ? n.bottom : n.bottom - 1;
		for (int tx = cx0; tx <= cx1; tx++)
			if (SOLID(tx, row)) PUSH_Y();
		for (int ty = cy0; ty <= cy1; ty++)
			if (SOLID(col, ty)) PUSH_X();
		if (!done) {    /* only the corner: give way on the slower axis */
			int ax = (int)(zg_getf(g, self, R_XADD) * 100.0), ay = (int)(zg_getf(g, self, R_YADD) * 100.0);
			if (ax < 0) ax = -ax;
			if (ay < 0) ay = -ay;
			if (ax < ay) PUSH_X();
			else PUSH_Y();
		}
		break;
	}
	default:
		break;          /* opposite sides at once: left alone */
	}
	return done;
#undef SOLID
#undef PUSH_X
#undef PUSH_Y
}

/* map_hit_slp: a slope y = n x + a inside tiles numbered `chipno`, tested under
 * the middle of self; only ever lifts it. */
int zg_map_slope(ZgGame *g, int self, int mapevent, int chipno, float n, int a)
{
	zg_seti(g, self, R_RETVAL, 0);
	const TileMap *m = zg_event_map(g, mapevent);
	if (!m) return 0;
	const int tile = m->tile;
	const float cx = (float)zg_geti(g, self, R_CENTX) + zg_getf(g, self, R_XNPOS);
	const float y2 = (float)zg_geti(g, self, HIT_Y2);
	const int tx = (int)(cx / tile), ty = (int)((y2 + zg_getf(g, self, R_YNPOS)) / tile);
	if (chip(m, tx, ty) != chipno) return 0;
	const float y = (float)(ty * tile) - n * (float)((int)cx % tile) + (float)a - y2 - 0.5f;
	if (!(y < zg_getf(g, self, R_YNPOS))) return 0;
	zg_setf(g, self, R_YNPOS, y);
	zg_seti(g, self, R_RETVAL, 1);
	return 1;
}

/* Which side of the view of a map drawing event, widened by `range`, self lies
 * beyond: 0 when it is inside. */
static int outside_view(ZgGame *g, int self, int mapevent, int range, int *inside)
{
	const TileMap *m = zg_event_map(g, mapevent);
	*inside = 0;
	if (!m) return 0;
	/* the map header also gives the screen size in tiles: 20 x 15 */
	const int vw = 20 * m->tile, vh = 15 * m->tile;
	const float mx = zg_getf(g, mapevent, R_XNPOS), my = zg_getf(g, mapevent, R_YNPOS);
	const float x = zg_getf(g, self, R_XNPOS), y = zg_getf(g, self, R_YNPOS);
	const float left = mx - zg_geti(g, self, R_SXSIZ) - range, right = mx + vw + range;
	const float top = my - zg_geti(g, self, R_SYSIZ) - range, bottom = my + vh + range;
	int d = 0;
	if (top > y) d |= SIDE_TOP;
	if (right < x) d |= SIDE_RIGHT;
	if (bottom < y) d |= SIDE_BOTTOM;
	if (x < left) d |= SIDE_LEFT;
	*inside = x > left && x < right && y > top && y < bottom;
	return d;
}

/* active_map: wake what comes into view; do `outside` to what has left it. */
void zg_wake_by_map(ZgGame *g, int self, int mapevent, int range, int outside, int sides)
{
	int inside;
	const int d = outside_view(g, self, mapevent, range, &inside);
	if (inside) {
		zg_seti(g, self, R_STATE, ZG_ACTIVE);
		zg_seti(g, self, R_RETVAL, 1);
		return;
	}
	if (zg_geti(g, self, R_STATE) == ZG_ACTIVE && outside > 0 && (d & (sides ? sides : 15))) {
		if (outside == 1) zg_seti(g, self, R_STATE, ZG_DEAD);
		else if (outside == 2) zg_seti(g, self, R_STATE, ZG_SLEEP);
		else if (outside == 3) {
			zg_seti(g, self, R_STATE, ZG_SLEEP);
			zg_init_pos(g, self);
		}
	}
	zg_seti(g, self, R_RETVAL, 0);
}

/* sleep_map: put what has left the view to sleep. */
void zg_sleep_by_map(ZgGame *g, int self, int mapevent, int reset, int range, int sides)
{
	int inside;
	zg_seti(g, self, R_RETVAL, 0);
	if (outside_view(g, self, mapevent, range, &inside) & (sides ? sides : 15)) {
		zg_seti(g, self, R_STATE, ZG_SLEEP);
		if (reset) zg_init_pos(g, self);
		zg_seti(g, self, R_RETVAL, 1);
	}
}
