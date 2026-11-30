/* A level made from stage 1 by a recipe, built as the stage loads. The recipe
 * says which parts of the player's own copy of stage 1 go where (turned round or
 * in another stone), and gives new parts as small drawings of its own. It holds
 * none of the original map.
 *
 * One command a line; '#' starts a comment; numbers are in tiles.
 *   start X Y                     where the knight begins
 *   area X Y W H                  an area: the camera stays inside it (20x15 at least)
 *   camera SLOT X Y               a scrolling camera for the area at X,Y
 *   take SX SY W H DX DY [mirror] [rock] [bare]
 *                                 stage 1's tiles SX,SY.. to DX,DY, with the
 *                                 objects standing there unless "bare"
 *   fill X Y W H TILE             one tile everywhere in the box
 *   legend C TILE                 what the character C means in drawings
 *   draw X Y                      the lines up to "end" are rows of tiles from
 *                                 X,Y; '.' leaves a tile as it is
 *   move SLOT X Y                 put original object SLOT at X,Y; one a take
 *                                 has placed keeps what the take made of it
 *   give SCRIPT X Y               put the next object not yet used that runs
 *                                 stage 1's script SCRIPT at X,Y
 *                                 (for both, X,Y is the square the object's
 *                                 foot is in: a slime half a square high sits
 *                                 low in it, a thing two high reaches into the
 *                                 square above)
 * Objects not placed are taken out of the stage. Where the borders round the
 * areas are no way through, they are shut; a recipe with an opening in a floor
 * or side, within the knight's reach, with nothing beyond it, is refused. */
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAP_W = 200, MAP_H = 150, BOUNDARY = 239 };
enum { FIRST_PLACED = 150, LAST_PLACED = 709, POOL_FIRST = 550, POOL_LAST = 609,
       CAMERA_FIRST = 150, CAMERA_LAST = 178, KNIGHT = 130, VIEW = 3 };
enum { GAS_RIGHT = 59, GAS_LEFT = 60 };
#define MAX_AREAS 29

typedef struct {
	ZgGame *g;
	uint8_t *cells;                 /* the map being built */
	uint8_t was[MAP_W * MAP_H];     /* stage 1's own */
	int32_t (*orig)[ZG_WORDS];      /* its objects */
	unsigned char used[LAST_PLACED + 1];
	int area[MAX_AREAS][4], nareas;
	int legend[128];
	const char *name;
	int line, bad;
} Build;

static void complain(Build *b, const char *what)
{
	fprintf(stderr, "level %s line %d: %s\n", b->name, b->line, what);
	b->bad++;
}

static int solid(int t) { return t >= 160 && t <= 230; }

static void put(Build *b, int x, int y, int tile)
{
	if (x >= 0 && y >= 0 && x < MAP_W && y < MAP_H) b->cells[y * MAP_W + x] = (uint8_t)tile;
	else complain(b, "outside the map");
}

/* the same tile seen in a mirror: slopes and two-part pictures swap sides */
static int mirrored(int t)
{
	static const unsigned char pair[][2] = {
		{224, 230}, {225, 229}, {226, 228}, {2, 3}, {18, 19}, {6, 7}, {22, 23}, {61, 63},
		{128, 129}, {130, 131}, {144, 145}, {146, 147}, {163, 165}, {173, 174}, {189, 190},
		{197, 198}, {213, 214}, {176, 178}, {192, 194}, {208, 210}, {181, 182}, {217, 218},
		{65, 66}, {81, 82}, {83, 84}, {99, 100}, {97, 98}, {91, 92}, {107, 108}, {9, 11},
		{25, 27}, {43, 44}
	};
	for (unsigned i = 0; i < sizeof(pair) / sizeof(pair[0]); i++) {
		if (t == pair[i][0]) return pair[i][1];
		if (t == pair[i][1]) return pair[i][0];
	}
	return t;
}

/* grey castle stone in cave rock: solid stays solid */
static int rocky(int t)
{
	static const unsigned char rock[] = { 185, 186, 187, 188, 201, 202, 203, 204 };
	return t >= 160 && t <= 218 && !(t >= 168 && t <= 172) && !(t >= 185 && t <= 188)
	       && !(t >= 201 && t <= 204) ? rock[(t * 5) % 8] : t;
}

static float as_float(int v) { return (float)v; }

/* put object `e`, as stage 1 has it, with its top left corner at x,y pixels */
static void stand(ZgGame *g, int e, int x, int y);

static void place(Build *b, int e, int x, int y)
{
	ZgGame *g = b->g;
	if (b->used[e]) { complain(b, "an object is placed twice"); return; }
	b->used[e] = 1;
	memcpy(g->obj[e], b->orig[e], ZG_RECORD);
	stand(g, e, x, y);
}

/* where an object begins and now is, all else about it left as it is */
static void stand(ZgGame *g, int e, int x, int y)
{
	zg_seti(g, e, R_INITX, x);
	zg_seti(g, e, R_INITY, y);
	zg_setf(g, e, R_XPOS, as_float(x));
	zg_setf(g, e, R_YPOS, as_float(y));
	zg_setf(g, e, R_XNPOS, as_float(x));
	zg_setf(g, e, R_YNPOS, as_float(y));
}

static int orig_word(const Build *b, int e, int off) { return b->orig[e][off / 4]; }

static int is_placeable(const Build *b, int e)
{
	if (e < FIRST_PLACED || e > LAST_PLACED || e >= b->g->scene.total) return 0;
	if (e <= CAMERA_LAST || (e >= POOL_FIRST && e <= POOL_LAST)) return 0;
	return orig_word(b, e, R_KIND) == ZG_KIND_CHAR && orig_word(b, e, R_STATE) >= ZG_SLEEP;
}

static void take(Build *b, int sx, int sy, int w, int h, int dx, int dy, int mirror, int rock, int bare)
{
	if (sx < 0 || sy < 0 || w <= 0 || h <= 0 || sx + w > MAP_W || sy + h > MAP_H) {
		complain(b, "no such part of stage 1");
		return;
	}
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++) {
			int t = b->was[(sy + j) * MAP_W + sx + (mirror ? w - 1 - i : i)];
			if (t == BOUNDARY) t = 0;
			if (mirror) t = mirrored(t);
			if (rock) t = rocky(t);
			put(b, dx + i, dy + j, t);
		}
	if (bare) return;
	for (int e = FIRST_PLACED; e <= LAST_PLACED && e < b->g->scene.total; e++) {
		if (!is_placeable(b, e) || b->used[e]) continue;
		const int x = orig_word(b, e, R_INITX), y = orig_word(b, e, R_INITY);
		const int ow = orig_word(b, e, R_WIDTH), oh = orig_word(b, e, R_HEIGHT);
		const int cx = (x + ow / 2) >> 5, cy = (y + oh / 2) >> 5;
		if (cx < sx || cy < sy || cx >= sx + w || cy >= sy + h) continue;
		const int nx = mirror ? dx * 32 + w * 32 - (x - sx * 32) - ow : x + (dx - sx) * 32;
		place(b, e, nx, y + (dy - sy) * 32);
		if (mirror) {           /* gas blown to one side now goes the other */
			const int script = zg_geti(b->g, e, R_SCRIPTID);
			if (script == GAS_RIGHT) zg_seti(b->g, e, R_SCRIPTID, GAS_LEFT);
			else if (script == GAS_LEFT) zg_seti(b->g, e, R_SCRIPTID, GAS_RIGHT);
		}
	}
}

/* Round each area, camera tiles, which stop the camera and not the knight. As
 * stage 1 does, a doorway through them keeps a solid floor and ceiling. */
static void boundaries(Build *b)
{
	static uint8_t inside[MAP_W * MAP_H];
	memcpy(inside, b->cells, sizeof(inside));
	for (int a = 0; a < b->nareas; a++) {
		const int x0 = b->area[a][0] - 1, y0 = b->area[a][1] - 1;
		const int x1 = b->area[a][0] + b->area[a][2], y1 = b->area[a][1] + b->area[a][3];
		for (int y = y0; y <= y1; y++)
			for (int x = x0; x <= x1; x++) {
				if (x != x0 && x != x1 && y != y0 && y != y1) continue;
				if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) continue;
				int t = BOUNDARY;
				const int upright = x == x0 || x == x1;  /* a wall, else a floor */
				const int ax = upright ? 1 : 0, ay = upright ? 0 : 1;
				const int bx = upright ? 0 : 1, by = upright ? 1 : 0;
#define AT(X, Y) ((X) >= 0 && (Y) >= 0 && (X) < MAP_W && (Y) < MAP_H ? inside[(Y) * MAP_W + (X)] : 0)
				const int one = AT(x - ax, y - ay), two = AT(x + ax, y + ay);
				if (solid(one) && solid(two)) {
					/* solid on both sides: is an opening next to it? */
					const int open_before = !solid(AT(x - ax - bx, y - ay - by)) && !solid(AT(x + ax - bx, y + ay - by));
					const int open_after = !solid(AT(x - ax + bx, y - ay + by)) && !solid(AT(x + ax + bx, y + ay + by));
					if (open_before || open_after) t = one;
				}
				b->cells[y * MAP_W + x] = (uint8_t)t;
			}
	}
	for (int x = 0; x < MAP_W; x++) b->cells[x] = b->cells[(MAP_H - 1) * MAP_W + x] = BOUNDARY;
	for (int y = 0; y < MAP_H; y++) b->cells[y * MAP_W] = b->cells[y * MAP_W + MAP_W - 1] = BOUNDARY;
}

static int in_an_area(const Build *b, int x, int y)
{
	for (int a = 0; a < b->nareas; a++)
		if (x >= b->area[a][0] && y >= b->area[a][1] &&
		    x < b->area[a][0] + b->area[a][2] && y < b->area[a][1] + b->area[a][3]) return 1;
	return 0;
}

static int open_at(const Build *b, int x, int y)
{
	return x < 0 || y < 0 || x >= MAP_W || y >= MAP_H || !solid(b->cells[y * MAP_W + x]);
}

/* Marks the open squares that join the one the knight starts on, going through
 * areas and the doorways between them (jumping and falling are not weighed, so
 * this takes in all the knight can get to, and perhaps more). */
static void joined(const Build *b, int x, int y, uint8_t *mark)
{
	static int stack[MAP_W * MAP_H];
	static const int step[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	if (!in_an_area(b, x, y)) return;
	int top = 0;
	mark[y * MAP_W + x] = 1;
	stack[top++] = y * MAP_W + x;
	while (top) {
		const int at = stack[--top];
		for (int w = 0; w < 4; w++) {
			int nx = at % MAP_W + step[w][0], ny = at / MAP_W + step[w][1];
			if (open_at(b, nx, ny) && !in_an_area(b, nx, ny)) {     /* a line: step over it */
				nx += step[w][0];
				ny += step[w][1];
			}
			if (!in_an_area(b, nx, ny) || !open_at(b, nx, ny) || mark[ny * MAP_W + nx]) continue;
			mark[ny * MAP_W + nx] = 1;
			stack[top++] = ny * MAP_W + nx;
		}
	}
}

/* The border squares round the areas can be walked through, and between two
 * walls they run on unseen: stage 1 only lets the knight into one where an area
 * leads into the next. In a rebuilt level every other border square is shut
 * (it counts as ground), so that he can never get inside a border, to fall down
 * the unseen gap there or out of the world. */
static void shut_borders(Build *b)
{
	ZgGame *g = b->g;
	for (int y = 0; y < MAP_H; y++)
		for (int x = 0; x < MAP_W; x++) {
			const int across = x > 0 && x < MAP_W - 1 && in_an_area(b, x - 1, y) && open_at(b, x - 1, y)
			                   && in_an_area(b, x + 1, y) && open_at(b, x + 1, y);
			const int upward = y > 0 && y < MAP_H - 1 && in_an_area(b, x, y - 1) && open_at(b, x, y - 1)
			                   && in_an_area(b, x, y + 1) && open_at(b, x, y + 1);
			g->shut[y * MAP_W + x] = b->cells[y * MAP_W + x] == BOUNDARY && !in_an_area(b, x, y)
			                         && !across && !upward;
		}
	g->shut_on = 1;
}

/* A shut square is no good where it shows: at the side of an area a passage
 * would seem to go on and not let the knight through, and under a floor he would
 * stand on nothing. So an opening he could get to, in a side or a floor, with no
 * open ground of an area beyond it, must be walled in the recipe. (In a roof it
 * does no harm: he bumps his head and comes down.) */
static void blind(Build *b, int start_x, int start_y)
{
	static uint8_t mark[MAP_W * MAP_H];
	memset(mark, 0, sizeof(mark));
	joined(b, start_x, start_y, mark);
	static const struct { int dx, dy; const char *side; } way[] = { { 0, 1, "floor" }, { -1, 0, "left side" },
	                                                                { 1, 0, "right side" } };
	int found = 0;
	for (int a = 0; a < b->nareas; a++) {
		const int x0 = b->area[a][0], y0 = b->area[a][1];
		const int x1 = x0 + b->area[a][2] - 1, y1 = y0 + b->area[a][3] - 1;
		for (int w = 0; w < 3; w++)
			for (int y = y0; y <= y1; y++)
				for (int x = x0; x <= x1; x++) {
					const int dx = way[w].dx, dy = way[w].dy;
					if ((dy && y != y1) || (dx < 0 && x != x0) || (dx > 0 && x != x1)) continue;
					if (!mark[y * MAP_W + x] || !open_at(b, x + dx, y + dy)
					    || (in_an_area(b, x + 2 * dx, y + 2 * dy) && open_at(b, x + 2 * dx, y + 2 * dy)))
						continue;
					if (found++ < 200)
						fprintf(stderr, "level %s: area %d has an opening with nothing beyond in its %s at %d,%d\n",
						        b->name, a + 1, way[w].side, x, y);
				}
	}
	b->bad += found;
}

static void run(Build *b, FILE *f)
{
	char text[512];
	int dx = 0, dy = 0, drawing = 0;
	while (fgets(text, sizeof(text), f)) {
		b->line++;
		text[strcspn(text, "\r\n")] = 0;
		if (drawing) {
			if (!strcmp(text, "end")) { drawing = 0; continue; }
			for (int i = 0; text[i]; i++) {
				const int c = (unsigned char)text[i];
				if (c == '.') continue;
				if (c >= 128 || b->legend[c] < 0) complain(b, "a character the legend does not have");
				else put(b, dx + i, dy, b->legend[c]);
			}
			dy++;
			continue;
		}
		char *hash = strchr(text, '#');
		/* '#' may itself be a legend character */
		if (hash && strncmp(text, "legend", 6)) *hash = 0;
		char word[16] = "", flags[3][8] = { "", "", "" };
		int v[6];
		if (sscanf(text, "%15s", word) != 1) continue;
		const char *rest = text + strspn(text, " \t") + strlen(word);
		if (!strcmp(word, "start") && sscanf(rest, "%d %d", &v[0], &v[1]) == 2) {
			place(b, KNIGHT, v[0] * 32, v[1] * 32);
		} else if (!strcmp(word, "area") && sscanf(rest, "%d %d %d %d", &v[0], &v[1], &v[2], &v[3]) == 4) {
			if (b->nareas >= MAX_AREAS || v[2] < 20 || v[3] < 15) complain(b, "too many areas, or one too small");
			else memcpy(b->area[b->nareas++], v, sizeof(b->area[0]));
		} else if (!strcmp(word, "camera") && sscanf(rest, "%d %d %d", &v[0], &v[1], &v[2]) == 3) {
			if (v[0] < CAMERA_FIRST || v[0] > CAMERA_LAST || v[0] >= b->g->scene.total) {
				complain(b, "not a camera");
				continue;
			}
			/* a copy of stage 1's first camera, in any free slot */
			memcpy(b->orig[v[0]], b->orig[CAMERA_FIRST], ZG_RECORD);
			b->used[v[0]] = 0;
			place(b, v[0], v[1] * 32, v[2] * 32);
		} else if (!strcmp(word, "take")
		           && sscanf(rest, "%d %d %d %d %d %d %7s %7s %7s", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
		                     flags[0], flags[1], flags[2]) >= 6) {
			int mirror = 0, rock = 0, bare = 0;
			for (int i = 0; i < 3; i++) {
				mirror |= !strcmp(flags[i], "mirror");
				rock |= !strcmp(flags[i], "rock");
				bare |= !strcmp(flags[i], "bare");
			}
			take(b, v[0], v[1], v[2], v[3], v[4], v[5], mirror, rock, bare);
		} else if (!strcmp(word, "fill") && sscanf(rest, "%d %d %d %d %d", &v[0], &v[1], &v[2], &v[3], &v[4]) == 5) {
			for (int j = 0; j < v[3]; j++)
				for (int i = 0; i < v[2]; i++) put(b, v[0] + i, v[1] + j, v[4]);
		} else if (!strcmp(word, "legend")) {
			char c;
			if (sscanf(rest, " %c %d", &c, &v[0]) == 2 && (unsigned char)c < 128 && c != '.') b->legend[(int)c] = v[0];
			else complain(b, "legend wants a character and a tile");
		} else if (!strcmp(word, "draw") && sscanf(rest, "%d %d", &dx, &dy) == 2) {
			drawing = 1;
		} else if ((!strcmp(word, "move") || !strcmp(word, "give")) && sscanf(rest, "%d %d %d", &v[0], &v[1], &v[2]) == 3) {
			int e = v[0];
			if (word[0] == 'g') {
				for (e = FIRST_PLACED; e <= LAST_PLACED; e++)
					if (is_placeable(b, e) && !b->used[e] && orig_word(b, e, R_SCRIPTID) == v[0]) break;
			}
			if (e > LAST_PLACED || !is_placeable(b, e)) complain(b, "no such object left");
			else {
				const int high = orig_word(b, e, R_HEIGHT);
				const int py = v[2] * 32 + (high > 0 && high <= 64 ? 32 - high : 0);
				/* (a mirrored take turns a sideways gas round: moving it
				 * must not undo that) */
				if (b->used[e]) stand(b->g, e, v[1] * 32, py);
				else place(b, e, v[1] * 32, py);
			}
		} else {
			complain(b, "not understood");
		}
	}
	if (drawing) complain(b, "a drawing without its end");
}

/* A stage opens with the view at the map's top left corner, for the one frame
 * before it finds the knight, and whatever stands there comes to life. Stage 1
 * has nothing there that matters; a rebuilt level may (the boss, whose waking
 * puts his strength on screen). So the view begins where the knight is. */
static void view_at_start(Build *b, int knight_x, int knight_y)
{
	const int tx = (knight_x + 16) >> 5, ty = (knight_y + 16) >> 5;
	for (int a = 0; a < b->nareas; a++) {
		const int *r = b->area[a];
		if (tx < r[0] || ty < r[1] || tx >= r[0] + r[2] || ty >= r[1] + r[3]) continue;
		int x = knight_x + 16 - 320, y = knight_y + 16 - 240;
		const int x1 = (r[0] + r[2]) * 32 - 640, y1 = (r[1] + r[3]) * 32 - 480;
		x = x < r[0] * 32 ? r[0] * 32 : x > x1 ? x1 : x;
		y = y < r[1] * 32 ? r[1] * 32 : y > y1 ? y1 : y;
		zg_setf(b->g, VIEW, R_XNPOS, (float)x);
		zg_setf(b->g, VIEW, R_YNPOS, (float)y);
		zg_setf(b->g, VIEW, R_XPOS, (float)x);
		zg_setf(b->g, VIEW, R_YPOS, (float)y);
		return;
	}
	complain(b, "the knight does not start in an area");
}

/* Rebuild the loaded stage 1 from the recipe in g->level. 0 on success. */
int zg_level_apply(ZgGame *g)
{
	const TileMap *m = g->scene.nmaps ? g->scene.map[0] : NULL;
	if (!m || m->w != MAP_W || m->h != MAP_H || g->scene.total <= LAST_PLACED) return -1;
	FILE *f = fopen(g->level, "r");
	if (!f) { fprintf(stderr, "level: cannot read %s\n", g->level); return -1; }
	Build *b = calloc(1, sizeof(*b));
	int32_t (*orig)[ZG_WORDS] = b ? malloc((size_t)g->scene.total * ZG_RECORD) : NULL;
	if (!orig) { free(b); fclose(f); return -1; }
	memcpy(orig, g->obj, (size_t)g->scene.total * ZG_RECORD);
	b->g = g;
	b->orig = orig;
	b->cells = (uint8_t *)m->cells;
	b->name = strrchr(g->level, '/') ? strrchr(g->level, '/') + 1 : g->level;
	for (int i = 0; i < 128; i++) b->legend[i] = -1;
	memcpy(b->was, m->cells, sizeof(b->was));
	memset(b->cells, 0, sizeof(b->was));
	/* take everything that stands somewhere out; the recipe puts back */
	for (int e = FIRST_PLACED; e <= LAST_PLACED; e++) {
		const int camera = e <= CAMERA_LAST;
		if (zg_geti(g, e, R_KIND) != ZG_KIND_CHAR || (e >= POOL_FIRST && e <= POOL_LAST)) continue;
		if ((camera || is_placeable(b, e)) && zg_geti(g, e, R_STATE) >= ZG_SLEEP) zg_seti(g, e, R_STATE, ZG_DEAD);
	}
	run(b, f);
	fclose(f);
	boundaries(b);
	shut_borders(b);
	blind(b, (zg_geti(g, KNIGHT, R_INITX) + 16) >> 5, (zg_geti(g, KNIGHT, R_INITY) + 16) >> 5);
	view_at_start(b, zg_geti(g, KNIGHT, R_INITX), zg_geti(g, KNIGHT, R_INITY));
	if (getenv("COD_LEVEL_REPORT")) {       /* for writing recipes */
		int count[256] = { 0 };
		for (int e = FIRST_PLACED; e <= LAST_PLACED; e++)
			if (is_placeable(b, e) && !b->used[e]) count[orig_word(b, e, R_SCRIPTID) & 255]++;
		fprintf(stderr, "level: stage 1's objects not used (script:count):");
		for (int i = 0; i < 256; i++)
			if (count[i]) fprintf(stderr, " %d:%d", i, count[i]);
		fprintf(stderr, "\n");
	}
	const int bad = b->bad;
	free(orig);
	free(b);
	return bad ? -1 : 0;
}
