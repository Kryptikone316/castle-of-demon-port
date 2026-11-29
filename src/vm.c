/* Script variables and commands. Numbers and names are ZGE's: a command's
 * number is its line in ZGE's command list; behaviour is as read from zg.exe
 * 1.6.3. A script is up to 50 lines of (command, a, b, c, d). */
#include "engine.h"
#include "trig.h"

#include <math.h>
#include <stdio.h>

/* ------------------------------------------------------------ variables */

typedef struct { uint16_t off; uint8_t flt; } Field;

/* built-in per-object variables 1..68: record offset, and float or integer */
static const Field fields[69] = {
	[1] = {R_RETVAL, 0}, [2] = {R_ANMCNT, 0}, [3] = {0x128, 0}, [4] = {R_NOWFLG, 0},
	[5] = {R_HITEVT, 0}, [6] = {R_SCRCNT, 0},
	[10] = {R_XPOS, 1}, [11] = {R_YPOS, 1}, [12] = {R_ZPOS, 1},
	[13] = {R_XNPOS, 1}, [14] = {R_YNPOS, 1}, [15] = {R_ZNPOS, 1},
	[16] = {R_SXSIZ, 0}, [17] = {R_SYSIZ, 0},
	[18] = {R_XADD, 1}, [19] = {R_YADD, 1}, [20] = {R_ZADD, 1},
	[21] = {R_NOWANM, 0}, [22] = {R_NOWFRM, 0}, [23] = {R_ANIMSP, 0}, [24] = {0x088, 0},
	[25] = {0x08c, 0}, [26] = {0x090, 0}, [27] = {0x094, 0}, [28] = {0x098, 0},
	[29] = {0x09c, 0}, [30] = {0x0a0, 0}, [31] = {0x0a4, 0}, [32] = {0x0a8, 0},
	[33] = {0x0ac, 0}, [34] = {0x0b0, 0}, [35] = {R_GAPSZ, 0}, [36] = {R_BLEND, 0},
	[37] = {R_ZOOM, 1}, [38] = {R_XADDCP, 1}, [39] = {R_YADDCP, 1},
	[40] = {R_XDWPOS, 1}, [41] = {R_YDWPOS, 1}, [42] = {R_DRAWFN, 0},
	[43] = {0x134, 0}, [44] = {0x138, 0}, [45] = {0x13c, 0}, [46] = {0x140, 0},
	[53] = {0x018, 0}, [54] = {0x01c, 1}, [56] = {R_LAYER, 0}, [57] = {R_BMPID, 0},
	[58] = {0x028, 0}, [59] = {R_PARENT, 0}, [60] = {0x010, 0},
	[61] = {R_DRAWX1, 0}, [62] = {R_DRAWY1, 0}, [63] = {R_DRAWX2, 0}, [64] = {R_DRAWY2, 0},
	[65] = {0x040, 0}, [66] = {R_INITX, 0}, [67] = {R_INITY, 0}, [68] = {R_ACTEVT, 0},
};

static unsigned key_bit(int var)
{
	/* 80..83 arrows (keyboard or pad), 85..88 buttons; 600.. keyboard only,
	 * which on the handheld is the same thing */
	switch (var >= 600 ? var - 520 : var) {
	case 80: return K_UP;
	case 81: return K_RIGHT;
	case 82: return K_DOWN;
	case 83: return K_LEFT;
	case 84: return K_B1;           /* Space (not on the handheld) */
	case 85: return K_B1;
	case 86: return K_B2;
	case 87: return K_B3;
	case 88: return K_B4;
	default: return 0;
	}
}

float zg_var_get(ZgGame *g, int obj, int var)
{
	if (var >= 100 && var < 164) return (float)zg_geti(g, obj, R_B + (var - 100) * 4);
	if (var >= 200 && var < 264) return (float)zg_geti(g, obj, R_I + (var - 200) * 4);
	if (var >= 300 && var < 332) return (float)zg_geti(g, obj, R_L + (var - 300) * 4);
	if (var >= 400 && var < 412) return zg_getf(g, obj, R_F + (var - 400) * 4);
	if (var >= 500 && var < 600) return (float)g->global[var - 500];
	if (var >= 1 && var <= 68 && fields[var].off)
		return fields[var].flt ? zg_getf(g, obj, fields[var].off) : (float)zg_geti(g, obj, fields[var].off);
	switch (var) {
	case 7:  return (float)(g->steps & 1);                          /* dHalfAB */
	case 8:  return (float)zg_geti(g, g->current, R_STATE);         /* cNowSt */
	case 9:  return (float)g->current;                              /* cEvtID */
	case 47: return (float)zg_geti(g, obj, R_CENTX) + zg_getf(g, obj, R_XPOS);
	case 48: return (float)zg_geti(g, obj, R_CENTY) + zg_getf(g, obj, R_YPOS);
	case 49: return (float)zg_geti(g, obj, R_CENTX) + zg_getf(g, obj, R_XNPOS);
	case 50: return (float)zg_geti(g, obj, R_CENTY) + zg_getf(g, obj, R_YNPOS);
	case 51: return (float)zg_geti(g, obj, R_CENTX) + zg_getf(g, obj, R_XDWPOS);
	case 52: return (float)zg_geti(g, obj, R_CENTY) + zg_getf(g, obj, R_YDWPOS);
	case 55: return (float)(zg_geti(g, obj, R_PARENT) + g->current); /* cParID */
	case 94: return (float)g->scene.id;                             /* sScene */
	}
	unsigned bit = key_bit(var);
	if (bit) return (g->keys & bit) ? 1.0f : 0.0f;
	return 0.0f;        /* mouse, frame-skip and load flags: not used here */
}

void zg_var_set(ZgGame *g, int obj, int var, float v)
{
	/* integer variables truncate toward zero, as in the original */
	int32_t n = (int32_t)v;
	if (var >= 100 && var < 164) { zg_seti(g, obj, R_B + (var - 100) * 4, n); return; }
	if (var >= 200 && var < 264) { zg_seti(g, obj, R_I + (var - 200) * 4, n); return; }
	if (var >= 300 && var < 332) { zg_seti(g, obj, R_L + (var - 300) * 4, n); return; }
	if (var >= 400 && var < 412) { zg_setf(g, obj, R_F + (var - 400) * 4, v); return; }
	if (var >= 500 && var < 600) { g->global[var - 500] = n; return; }
	if (var >= 47 && var <= 50) { zg_seti(g, obj, (var & 1) ? R_CENTX : R_CENTY, n); return; }
	if (var >= 1 && var <= 68 && fields[var].off) {
		if (fields[var].flt) zg_setf(g, obj, fields[var].off, v);
		else zg_seti(g, obj, fields[var].off, n);
	}
}

/* ------------------------------------------------------------- commands */

static int event_ok(const ZgGame *g, int id) { return id >= 0 && id < g->scene.total; }

/* the original's random numbers (Microsoft's rand), spread over lo..hi */
static float random_between(ZgGame *g, float lo, float hi)
{
	g->rng = g->rng * 214013u + 2531011u;
	int r = (int)((g->rng >> 16) & 0x7fff);
	return lo + (float)r * (1.0f / 32767.0f) * (hi - lo);
}

/* centre of an event, from where it will be */
static float centre_x(const ZgGame *g, int e) { return (float)zg_geti(g, e, R_CENTX) + zg_getf(g, e, R_XNPOS); }
static float centre_y(const ZgGame *g, int e) { return (float)zg_geti(g, e, R_CENTY) + zg_getf(g, e, R_YNPOS); }

/* which of `dirs` directions (0 up, clockwise) the way dx,dy points: the same
 * answer as the original's atan2, found by comparing with the dividing lines */
static int direction(int dx, int dy, int dirs)
{
	if (!dx && !dy) return 0;
	const float (*edge)[2] = dirs == 64 ? zg_edge64 : zg_edge16;
	const float right = (float)dx, up = (float)-dy;
	for (int k = 0; k < dirs; k++) {
		const float *from = edge[(k + dirs - 1) % dirs], *to = edge[k];
		if (right * from[1] - up * from[0] > 0.0f && right * to[1] - up * to[0] < 0.0f) return k;
	}
	return 0;
}

/* act_sleep: wake up to `most` (0: all) sleeping characters of first..last,
 * placed by `how` at or around this one, as when something is thrown */
static void wake_sleepers(ZgGame *g, int self, int first, int last, int most, int how)
{
	int woken = 0;
	for (int e = first; e <= last; e++) {
		if (!event_ok(g, e) || zg_geti(g, e, R_STATE) != ZG_SLEEP || zg_geti(g, e, R_KIND) != ZG_KIND_CHAR)
			continue;
		if (how >= 1 && how <= 4) {
			int x = (int)zg_getf(g, self, R_XNPOS), y = (int)zg_getf(g, self, R_YNPOS);
			if (how >= 3) {         /* centre on centre */
				x += zg_geti(g, self, R_CENTX) - zg_geti(g, e, R_CENTX);
				y += zg_geti(g, self, R_CENTY) - zg_geti(g, e, R_CENTY);
			}
			zg_seti(g, e, R_INITX, x);
			zg_seti(g, e, R_INITY, y);
			zg_seti(g, e, R_INITZ, (int)zg_getf(g, self, R_ZNPOS));
			zg_init_pos(g, e);
			if (how == 2 || how == 4) {
				zg_seti(g, e, R_XADD, zg_geti(g, self, R_XADD));
				zg_seti(g, e, R_YADD, zg_geti(g, self, R_YADD));
				zg_seti(g, e, R_ZADD, zg_geti(g, self, R_ZADD));
			}
			zg_seti(g, e, R_XPOS, zg_geti(g, self, R_XPOS));
			zg_seti(g, e, R_YPOS, zg_geti(g, self, R_YPOS));
			zg_seti(g, e, R_ZPOS, zg_geti(g, self, R_ZPOS));
		}
		zg_seti(g, e, R_STATE, ZG_ACTIVE);
		zg_seti(g, e, R_ACTEVT, self);
		if (++woken == most) break;
	}
}

/* sleep_screen: gone further than `range` past the sides of the view of drawing
 * event `view`? sides: 1 top, 2 right, 4 bottom, 8 left (0: all) */
static void sleep_off_screen(ZgGame *g, int self, int view, int reset, int range, int sides)
{
	if (!event_ok(g, view)) return;
	int left = 0, top = 0, right = 640, bottom = 480;
	if (zg_geti(g, view, 0x08c)) {
		left = zg_geti(g, view, R_DRAWX1);
		top = zg_geti(g, view, R_DRAWY1);
		right = zg_geti(g, view, R_DRAWX2);
		bottom = zg_geti(g, view, R_DRAWY2);
	}
	const float x = zg_getf(g, self, R_XNPOS), y = zg_getf(g, self, R_YNPOS);
	const float vx = zg_getf(g, view, R_XNPOS), vy = zg_getf(g, view, R_YNPOS);
	int out = 0;
	if ((float)(top - zg_geti(g, self, R_SYSIZ) - range) + vy > y) out |= 1;
	if ((float)(right + range) + vx < x) out |= 2;
	if ((float)(bottom + range) + vy < y) out |= 4;
	if (x < (float)(left - zg_geti(g, self, R_SXSIZ) - range) + vx) out |= 8;
	zg_seti(g, self, R_RETVAL, 0);
	if (out & (sides ? sides : 15)) {
		zg_seti(g, self, R_STATE, ZG_SLEEP);
		if (reset) zg_init_pos(g, self);
		zg_seti(g, self, R_RETVAL, 1);
	}
}

/* anim: step towards the last frame of the pattern and stay there; var `report`
 * gets 0 waiting, 1 stepped, 2 began, 3 at the end */
static void animate_once(ZgGame *g, int self, int report)
{
	zg_var_set(g, self, report, 0);
	const int data = zg_geti(g, self, R_ANIMID);
	if (!data || !event_ok(g, data) || zg_geti(g, self, R_STATE) == ZG_SLEEP) return;
	const int count = zg_geti(g, self, R_ANMCNT);
	if (count != 0 && zg_geti(g, self, R_LASTANM) == zg_geti(g, self, R_NOWANM)) {
		zg_seti(g, self, R_ANMCNT, count - 1);
		return;
	}
	zg_var_set(g, self, report, 1);
	const int n = zg_geti(g, self, R_NOWANM);
	if (n < 0 || n > 249) return;
	int frame = zg_geti(g, self, R_NOWFRM);
	const int first = n > 0 ? zg_geti(g, data, 0x010 + n * 4) + 1 : 0;
	const int last = zg_geti(g, data, 0x014 + n * 4);
	if (frame <= first) {
		frame = first;
		zg_var_set(g, self, report, 2);
	}
	if (frame >= last) {
		zg_var_set(g, self, report, 3);
		frame = last;
	}
	zg_show_frame(g, self, frame);
}

void zg_audio(ZgGame *g, int kind, int id, int loop)
{
	if (kind == AUDIO_MUSIC) g->music = loop ? id : -1;
	if (kind == AUDIO_STOP_MUSIC) g->music = -1;
	if (g->naudio < 32) {
		g->audio[g->naudio].kind = kind;
		g->audio[g->naudio].id = id;
		g->audio[g->naudio].loop = loop;
		g->naudio++;
	}
}

/* all_stop / all_run work by swapping an object's action for an empty one and
 * back: 1<->4, 3<->5, 6<->7, 8<->9. Characters and drawing events only. */
static void stop_or_run(ZgGame *g, int e, int stop)
{
	static const struct { int run, stopped; } pair[] = { {1, 4}, {3, 5}, {6, 7}, {8, 9} };
	if (!event_ok(g, e) || zg_geti(g, e, R_STATE) < ZG_SLEEP) return;
	int kind = zg_geti(g, e, R_KIND), action = zg_geti(g, e, R_ACTION);
	if (kind != ZG_KIND_CHAR && (kind < 11 || kind > 14)) return;
	for (unsigned i = 0; i < sizeof(pair) / sizeof(pair[0]); i++)
		if (action == (stop ? pair[i].run : pair[i].stopped)) {
			zg_seti(g, e, R_ACTION, stop ? pair[i].stopped : pair[i].run);
			return;
		}
}

/* kill / sleep / active share their shape */
static void set_state(ZgGame *g, int self, int target, int state, int reset)
{
	if (!event_ok(g, target) || zg_geti(g, target, R_STATE) == state) return;
	zg_seti(g, target, R_STATE, state);
	int kind = zg_geti(g, target, R_KIND);
	if (kind == ZG_KIND_PARTICLEDRAW) {
		if (reset) zg_seti(g, target, R_PARTICLE_RESET, 0);
		return;
	}
	if (kind != ZG_KIND_CHAR && kind != ZG_KIND_CHARDRAW && kind != ZG_KIND_MAPDRAW) return;
	if (state == ZG_ACTIVE) {
		if (target != self) zg_seti(g, target, R_ACTEVT, self);
		if (reset) zg_init_pos(g, target);
	} else {
		if (state == ZG_DEAD) zg_seti(g, target, R_NOWFLG, 2);
		if (reset) zg_seti(g, target, R_SCRCNT, 0);
	}
}

static void execute(ZgGame *g, int self, int op, const int32_t *arg)
{
	const int a = arg[0], b = arg[1], c = arg[2], d = arg[3];
#define GET(v)       zg_var_get(g, self, (v))
#define SET(v, x)    zg_var_set(g, self, (v), (x))
/* "a variable, or else this number" operands; numbers are stored x100 */
#define NUMBER(n)    ((float)((n) * 0.01))
#define VALUE(v, n)  ((v) ? GET(v) : NUMBER(n))
#define INDEX(v, n)  ((v) ? (int)GET(v) : (n))
#define JUMP(line)   zg_seti(g, self, R_PC, (line) - 1)   /* the loop adds 1 */

	switch (op) {
	case 1:         /* skip_slp: asleep -> stop; first run -> line a, later -> line b */
		if (zg_geti(g, self, R_STATE) == ZG_SLEEP) {
			zg_seti(g, self, R_PC, ZG_SCRIPT_LINES);
		} else if (zg_geti(g, self, R_NOWFLG) == 0) {
			if (a) JUMP(a);
			zg_seti(g, self, R_NOWFLG, 1);
		} else if (b) {
			JUMP(b);
		}
		break;
	case 2:         /* play_audio a (or var b), looping if c */
		zg_audio(g, AUDIO_MUSIC, INDEX(b, a), c);
		break;
	case 3:         /* stop_audio */
		zg_audio(g, AUDIO_STOP_MUSIC, INDEX(b, a), 0);
		break;
	case 4:         /* then: var a non-zero -> line b, else line c (0: next) */
		if (GET(a) != 0.0f) JUMP(b);
		else if (c) JUMP(c);
		break;
	case 5:         /* goto */
		JUMP(INDEX(b, a));
		break;
	case 6: {       /* let a = var b or c, in event d (0: this one) */
		float v = VALUE(b, c);
		if (!d) SET(a, v);
		else if (event_ok(g, d)) zg_var_set(g, d, a, v);
		break;
	}
	case 7: {       /* get: a = variable c of event b (0: the next one, below 0:
	                 * the one before), or of the event in variable d */
		int from = b < 0 ? self - 1 : b == 0 ? self + 1 : b;
		if (d) from = (int)GET(d);
		if (event_ok(g, from)) SET(a, zg_var_get(g, from, c));
		break;
	}
	case 8:         /* break */
		zg_seti(g, self, R_PC, ZG_SCRIPT_LINES);
		break;
	case 9: case 10: case 11: {     /* kill, sleep, active: event a or var c; b resets */
		int target = INDEX(c, a);
		if (!target) target = self;
		set_state(g, self, target, op == 9 ? ZG_DEAD : op == 10 ? ZG_SLEEP : ZG_ACTIVE, b);
		break;
	}
	case 13:        /* play_sound */
		zg_audio(g, AUDIO_SFX, INDEX(b, a), c);
		break;
	case 14:        /* add: a += var b or c */
		SET(a, GET(a) + VALUE(b, c));
		break;
	case 15:        /* mul: a *= var b or c */
		SET(a, GET(a) * VALUE(b, c));
		break;
	case 98: {      /* div: a /= var b or c */
		const float by = VALUE(b, c);
		if (by != 0.0f) SET(a, GET(a) / by);    /* (the original does not check) */
		break;
	}
	case 18:        /* let_rand: a = something from b to c */
		SET(a, random_between(g, NUMBER(b), NUMBER(c)));
		break;
	case 47:        /* add_rand */
		SET(a, GET(a) + random_between(g, NUMBER(b), NUMBER(c)));
		break;
	case 193: {     /* mod: a = b % (var c or d), in whole numbers */
		const int value = (int)GET(b), by = (int)VALUE(c, d);
		if (by != 0 && by != -1) SET(a, (float)(value % by));
		else if (by == -1) SET(a, 0);
		break;
	}
	case 17:        /* init_pos */
		zg_init_pos(g, self);
		break;
	case 12:        /* cls: the screen is redrawn every picture anyway */
		break;
	case 19:        /* hit_evt against events a..b (or variables c, d) */
		zg_hit_rects(g, self, INDEX(c, a), INDEX(d, b));
		break;
	case 22: case 73: {     /* get_and / get_or: a = b op (var d, or number c) */
		int x = (int)GET(b), y = d ? (int)GET(d) : c;
		SET(a, (float)(op == 22 ? (x & y) : (x | y)));
		break;
	}
	case 28:        /* char_move */
		zg_move_by_add(g, self);
		break;
	case 30:        /* active_map */
		zg_wake_by_map(g, self, a, b, c, d);
		break;
	case 31:        /* sleep_map */
		zg_sleep_by_map(g, self, a, b, c, d);
		break;
	case 54: {      /* anim_reset to pattern a (or var b) */
		int data = zg_geti(g, self, R_ANIMID);
		if (!data || !event_ok(g, data)) break;
		int n = INDEX(b, a);
		if (n < 0 || n > 249) break;
		zg_seti(g, self, R_NOWANM, n);
		zg_show_frame(g, self, n ? zg_geti(g, data, 0x010 + n * 4) + 1 : 0);
		break;
	}
	case 72: {      /* is_active: event c (or var d; 0: this one) ? line a : line b */
		int e = INDEX(d, c);
		if (!e) e = self;
		JUMP(event_ok(g, e) && zg_geti(g, e, R_STATE) == ZG_ACTIVE ? a : b);
		break;
	}
	case 76:        /* map_hit_act; the sides pushed back go to variable b */
		SET(b, (float)zg_map_hit(g, self, a, c, d));
		break;
	case 83: {      /* yoko_move: left/right with inertia: top speed a (or var b),
		         * gain c, loss in variable d (else half the gain) */
		float top = VALUE(b, a), gain = NUMBER(c), loss = d ? GET(d) : gain * 0.5f;
		float v = zg_getf(g, self, R_XADD);
		int l = g->keys & K_LEFT, r = g->keys & K_RIGHT;
		if (l && !r) {
			v -= gain;
			if (v < -top) v = -top;
		} else if (r && !l) {
			v += gain;
			if (v > top) v = top;
		} else {
			/* as in the original: the speed may cross zero and be
			 * taken back again before it settles */
			if (v < 0) v += loss;
			if (v > 0) v -= loss;
			if (-loss < v && v < loss) v = 0;
		}
		zg_setf(g, self, R_XADD, v);
		break;
	}
	case 91:        /* hit_evt_act: events a..b, sides met to variable c, mask d */
		SET(c, (float)zg_hit_rects_solid(g, self, a, b, d));
		break;
	case 92:        /* map_hit_slp: map event a, chip b, slope c, offset d */
		zg_map_slope(g, self, a, b, NUMBER(c), d);
		break;
	case 109: {     /* limit a to within +-(var b or number c) */
		float lim = VALUE(b, c), v = GET(a);
		if (v < 0) {
			if (v < -lim) v = -lim;
		} else if (v > lim) {
			v = lim;
		}
		SET(a, v);
		break;
	}
	case 120: {     /* sync_move with the parent, offset by cInitX/Y and variables a, b */
		int p = self + zg_geti(g, self, R_PARENT);
		if (!event_ok(g, p)) break;
		float ix = (float)zg_geti(g, self, R_INITX), iy = (float)zg_geti(g, self, R_INITY);
		float ox = a ? GET(a) : 0, oy = b ? GET(b) : 0;
		zg_setf(g, self, R_XNPOS, ox + zg_getf(g, p, R_XNPOS) + ix);
		zg_setf(g, self, R_YNPOS, oy + zg_getf(g, p, R_YNPOS) + iy);
		zg_setf(g, self, R_XPOS, ox + zg_getf(g, p, R_XPOS) + ix);
		zg_setf(g, self, R_YPOS, oy + zg_getf(g, p, R_YPOS) + iy);
		zg_seti(g, self, R_RETVAL, zg_geti(g, p, R_STATE) == ZG_ACTIVE);
		break;
	}
	case 188:       /* hit_particle_ref: there are no particles yet */
		zg_seti(g, self, R_RETVAL, 0);
		break;
	case 20: {      /* call_script a (or var b), then carry on here */
		int pc = zg_geti(g, self, R_PC);
		zg_run_script(g, self, INDEX(b, a));
		zg_seti(g, self, R_PC, pc);
		break;
	}
	case 26: case 33: {     /* add_lim / dec_lim: limit d below zero changes its side */
		float amount = VALUE(b, c), limit = NUMBER(d);
		float v = GET(a) + (op == 26 ? amount : -amount);
		int upper = op == 26 ? !(limit < 0) : limit < 0;
		if (upper ? v > limit : v < limit) v = limit;
		SET(a, v);
		break;
	}
	case 32:        /* dec */
		SET(a, GET(a) - VALUE(b, c));
		break;
	case 34:        /* act_sleep: events a..b, at most c, placed by d */
		wake_sleepers(g, self, a, b, c, d);
		break;
	case 59: case 65: {     /* 64way / 16way: move in direction a (or var b) at speed var d or c */
		const int dirs = op == 59 ? 64 : 16;
		const int dir = INDEX(b, a) & (dirs - 1);
		const float speed = VALUE(d, c);
		const int x = op == 59 ? zg_move64_x[dir] : zg_move16_x[dir];
		const int y = op == 59 ? zg_move64_y[dir] : zg_move16_y[dir];
		zg_setf(g, self, R_XADD, (float)((double)x * speed * 0.0001));
		zg_setf(g, self, R_YADD, (float)((double)y * speed * 0.0001));
		zg_seti(g, self, R_MANGLE, dir * (op == 59 ? 4 : 16));   /* of 256 */
		zg_setf(g, self, R_MSPEED, speed);
		break;
	}
	case 61: case 67: {     /* 64angle / 16angle: var c = the way to event a (or var b) */
		const int target = INDEX(b, a);
		if (!event_ok(g, target)) break;
		float dx, dy;
		if (target == self) {   /* itself: from where it will be back to where it is */
			dx = zg_getf(g, self, R_XPOS) - zg_getf(g, self, R_XNPOS);
			dy = zg_getf(g, self, R_YPOS) - zg_getf(g, self, R_YNPOS);
		} else {
			dx = centre_x(g, target) - centre_x(g, self);
			dy = centre_y(g, target) - centre_y(g, self);
		}
		SET(c, (float)direction((int)dx, (int)dy, op == 61 ? 64 : 16));
		break;
	}
	case 71: {      /* distance: a = between the centres of this and event b (or var c) */
		const int target = INDEX(c, b);
		if (!event_ok(g, target)) break;
		const double dx = centre_x(g, target) - centre_x(g, self);
		const double dy = centre_y(g, target) - centre_y(g, self);
		SET(a, (float)sqrt(dx * dx + dy * dy));
		break;
	}
	case 126: {     /* scope_goto: b <= var a < c -> line d */
		const int x = (int)GET(a);
		if (x >= b && x < c) JUMP(d);
		break;
	}
	case 128: case 129: {   /* get_mapcid / let_mapcid: the tile of map event b at vars c, d */
		TileMap *m = zg_event_map(g, b);
		if (!m) break;
		const int x = (int)GET(c), y = (int)GET(d);
		const int tx = x / m->tile, ty = y / m->tile;
		if (tx < 0 || ty < 0 || tx >= m->w || ty >= m->h) break;
		const int at = m->w * ty + tx;
		if (op == 128) {
			SET(a, (float)at);
			zg_seti(g, self, R_RETVAL, m->cells[at]);
		} else {
			((uint8_t *)m->cells)[at] = (uint8_t)(int)GET(a);
		}
		break;
	}
	case 145:       /* flash: fills the screen while events act, and the original's
	                 * drawing pass then paints over it, so nothing to see */
		break;
	case 178:       /* sleep_screen: view a, reset b, range c, sides d */
		sleep_off_screen(g, self, a, b, c, d);
		break;
	case 179:       /* anim */
		animate_once(g, self, a);
		break;
	case 36: {      /* scene: change after this frame */
		int s = INDEX(b, a);
		if (s > 0) g->next_scene = s;
		break;
	}
	case 37:        /* game_end */
		g->quit = 1;
		break;
	case 39: case 40: case 41: case 42: case 43: case 44: {
		/* if: a ? (var b or c) -> line d; without d the answer is cRetVal */
		float x = GET(a);
		int yes;
		if (op != 41 && op != 42 && x > -4096.0f && x < 4096.0f) {
			/* != == >= <= compare in hundredths, within +-4096 */
			int l = (int)(x * 100.0), r = b ? (int)(GET(b) * 100.0) : c;
			yes = op == 39 ? l != r : op == 40 ? l == r : op == 43 ? l >= r : l <= r;
		} else {
			float y = VALUE(b, c);
			yes = op == 39 ? x != y : op == 40 ? x == y : op == 41 ? x > y :
			      op == 42 ? x < y : op == 43 ? x >= y : x <= y;
		}
		if (yes) {
			if (d) JUMP(d);
			else zg_seti(g, self, R_RETVAL, 1);
		} else if (!d) {
			zg_seti(g, self, R_RETVAL, 0);
		}
		break;
	}
	case 78: case 79: {     /* all_stop / all_run: event a (or var b), 0: all but this one */
		int only = INDEX(b, a);
		if (only) {
			stop_or_run(g, only, op == 78);
			break;
		}
		for (int e = 0; e < g->scene.total; e++)
			if (e != self) stop_or_run(g, e, op == 78);
		break;
	}
	case 131: case 132: case 168: case 169: case 171:      /* msg settings */
		zg_msg_setting(g, op, b, c, d);
		break;
	case 170:       /* msg_scroll: this game turns scrolling off */
		break;
	case 167:       /* show_msg: message a (or var b), work variables from c */
		zg_msg_show(g, self, INDEX(b, a), c);
		break;
	case 137: case 138: {   /* save_data / load_data, slot a (or var b) */
		int slot = INDEX(b, a);
		if (slot >= 0 && slot < 10) {
			if (op == 137) g->save_slot = slot + 1;
			else g->load_slot = slot + 1;
		}
		break;
	}
	case 155:       /* set_aud_vol: with the sound output */
		break;
	case 80:        /* anim_loop */
		zg_seti(g, self, R_RETVAL, 0);
		if (zg_geti(g, self, R_ANIMID) && zg_geti(g, self, R_STATE) != ZG_SLEEP)
			zg_animate(g, self);
		break;
	case 107:       /* key_input_chk: did the set of held keys change? */
		zg_seti(g, self, R_RETVAL, 0);
		if (g->keys != g->key_mask_seen) {
			zg_seti(g, self, R_RETVAL, 1);
			g->key_mask_seen = g->keys;
		}
		break;
	case 108:       /* any_key_input */
		zg_seti(g, self, R_RETVAL, 0);
		if (g->keys) {
			zg_seti(g, self, R_RETVAL, 1);
			g->key_mask_seen = g->keys;
		}
		break;
	default:        /* not written yet: say so once, carry on */
		if (op > 0 && op < 256 && !g->seen_unknown[op]) {
			g->seen_unknown[op] = 1;
			fprintf(stderr, "script: command %d not implemented yet (scene %d, object %d: %d %d %d %d)\n",
			        op, g->scene.id, self, a, b, c, d);
		}
		break;
	}
#undef GET
#undef SET
#undef NUMBER
#undef VALUE
#undef INDEX
#undef JUMP
}

void zg_run_script(ZgGame *g, int obj, int script)
{
	static int depth;
	if (!event_ok(g, script) || depth >= 8) return;
	const int32_t *line = g->obj[script] + 1;       /* after the state word */
	depth++;
	long guard = 0;
	zg_seti(g, obj, R_PC, 0);
	for (;;) {
		int pc = zg_geti(g, obj, R_PC);
		if (pc < 0 || pc >= ZG_SCRIPT_LINES) break;
		const int32_t *ins = line + pc * 5;
		if (ins[0]) execute(g, obj, ins[0], ins + 1);
		pc = zg_geti(g, obj, R_PC) + 1;
		zg_seti(g, obj, R_PC, pc);
		if (pc >= ZG_SCRIPT_LINES) break;
		if (++guard > 10000) {
			fprintf(stderr, "script: %d seems to loop for ever (object %d)\n", script, obj);
			break;
		}
	}
	depth--;
}
