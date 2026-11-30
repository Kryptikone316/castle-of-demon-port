/* reach <game.zip> <scene> <outdir> [replay] : can the knight get there?
 * With "replay", only plays the routes saved in <outdir>/routes.txt.
 *
 * Search: from every new place the knight can stand, try walks, jumps of
 * several heights (some turning in the air) and attacks on breakable walls,
 * running the real engine, with everything that only does harm taken out.
 * Targets are the sign posts, the boss, keys and breakable walls' far sides
 * (coins are counted).
 *
 * Replay: each route found is then played from the start of the stage with
 * every object present, only the knight's damage switched off, and after the
 * route to the boss the boss is fought, to see the stage through to its end.
 *
 * The search goes in rounds, each shared out among several processes.
 *
 * This shows what movement allows. It says nothing about how hard the fights
 * are, and a place not reached may only mean the search lacks the right move. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>
#include "data.h"
#include "engine.h"

enum { KNIGHT = 130, HURT_SCRIPT = 36, BOSS_SCRIPT = 66, SIGN_SCRIPT = 63, COIN_SCRIPT = 52,
       KEY_SCRIPT = 72, WALL_FIRST = 621, WALL_LAST = 698 };
#define SETTLE_STEPS 90
#define MAX_NODES 100000
#define AIR_LIMIT 300

typedef struct { short walk, d1, hold, turn, d2, attack; } Action;
static Action actions[80];
static int nactions;

static void add(int walk, int d1, int hold, int turn, int d2, int attack)
{
	actions[nactions++] = (Action){ (short)walk, (short)d1, (short)hold, (short)turn, (short)d2, (short)attack };
}

static void make_actions(void)
{
	static const int walks[] = { 2, 6, 14, 30 }, holds[] = { 1, 3, 5, 7, 9, 12, 15, 19 };
	for (int d = -1; d <= 1; d += 2)
		for (unsigned i = 0; i < 4; i++) add(walks[i], d, 0, 0, 0, 0);
	for (int d = -1; d <= 1; d++)
		for (unsigned i = 0; i < 8; i++) add(0, d, holds[i], 999, 0, 0);
	/* straight up, then over: onto ledges just above */
	for (int turn = 4; turn <= 28; turn += 6)
		for (int d = -1; d <= 1; d += 2) {
			add(0, 0, 19, turn, d, 0);
			add(0, 0, 9, turn, d, 0);
		}
	/* out and back again: round the end of a ledge above */
	for (int d = -1; d <= 1; d += 2)
		for (int turn = 10; turn <= 22; turn += 6) add(0, d, 19, turn, -d, 0);
	for (int d = -1; d <= 1; d += 2) add(0, d, 0, 0, 0, 1);
}

typedef struct { int obj, found, node; float x1, y1, x2, y2; char name[24]; } Target;
static Target targets[128];
static int ntargets;

static ZgGame g;
static long watch_hits;

static unsigned dir_key(int d) { return d < 0 ? K_LEFT : d > 0 ? K_RIGHT : 0; }
static int grounded(void) { return (zg_geti(&g, KNIGHT, R_B) & 4) != 0; }

static void knight_box(float *x1, float *y1, float *x2, float *y2)
{
	const float x = zg_getf(&g, KNIGHT, R_XNPOS), y = zg_getf(&g, KNIGHT, R_YNPOS);
	*x1 = x + zg_geti(&g, KNIGHT, 0x134);
	*y1 = y + zg_geti(&g, KNIGHT, 0x138);
	*x2 = x + zg_geti(&g, KNIGHT, 0x13c);
	*y2 = y + zg_geti(&g, KNIGHT, 0x140);
}

/* what the knight touches now; `node` is the search node being left */
static void touch(int node, unsigned char *seen)
{
	float x1, y1, x2, y2;
	knight_box(&x1, &y1, &x2, &y2);
	for (int t = 0; t < ntargets; t++) {
		Target *a = &targets[t];
		if (x2 < a->x1 || x1 > a->x2 || y2 < a->y1 || y1 > a->y2) continue;
		if (seen) seen[t] = 1;
		if (!a->found) { a->found = 1; a->node = node; watch_hits++; }
	}
}

static unsigned char coin_touched[4096];
static unsigned char visited_tile[200 * 200];

static void note_place(void)
{
	float x1, y1, x2, y2;
	knight_box(&x1, &y1, &x2, &y2);
	const int tx = (int)((x1 + x2) / 2) / 32, ty = (int)((y1 + y2) / 2) / 32;
	if (tx >= 0 && ty >= 0 && tx < 200 && ty < 200) visited_tile[ty * 200 + tx] = 1;
	for (int e = 200; e < 300 && e < g.scene.total; e++) {
		const float cx = (float)zg_geti(&g, e, R_INITX), cy = (float)zg_geti(&g, e, R_INITY);
		if (x2 >= cx + 4 && x1 <= cx + 28 && y2 >= cy + 4 && y1 <= cy + 28) coin_touched[e] = 1;
	}
}

/* run one action; 1 if it ends with the knight standing */
static int run_action(const Action *a, int node, unsigned char *seen)
{
#define STEP(k) do { zg_game_step(&g, (k), NULL); touch(node, seen); note_place(); \
		const float px = zg_getf(&g, KNIGHT, R_XNPOS), py = zg_getf(&g, KNIGHT, R_YNPOS); \
		if (px < -32 || py < -64 || px > g.scene.map[0]->w * 32 || py > g.scene.map[0]->h * 32) return 0; } while (0)
	if (a->attack) {
		STEP(dir_key(a->d1));
		for (int k = 0; k < 200; k++) STEP((k % 12 < 3) ? K_B1 : 0);
	} else if (a->walk) {
		for (int k = 0; k < a->walk; k++) STEP(dir_key(a->d1));
		STEP(0);
	} else {
		int left_ground = 0;
		STEP(dir_key(a->d1));           /* jump key up first, so it counts */
		for (int k = 0; k < AIR_LIMIT; k++) {
			const int d = k < a->turn ? a->d1 : a->d2;
			STEP(dir_key(d) | (k < a->hold ? K_B2 : 0));
			if (!grounded()) left_ground = 1;
			if (k > 3 && grounded() && (left_ground || k >= a->hold + 3)) break;
		}
	}
	for (int k = 0; k < AIR_LIMIT && !grounded(); k++) STEP(0);
#undef STEP
	return grounded();
}

/* ------------------------------------------------------------ snapshots */

static const int kept[] = { 3, 4, 5, 120, 130, 131, 132, 135, 136,
	150, 151, 152, 153, 154, 155, 156, 157, 158, 159, 160, 161, 162, 163, 164 };
#define NKEPT ((int)(sizeof(kept) / sizeof(kept[0])))
#define NWALLS (WALL_LAST - WALL_FIRST + 1)

typedef struct { int32_t state, hp, frame, count, flag, action; } Wall;
typedef struct {
	int32_t rec[NKEPT][ZG_WORDS];
	Wall wall[NWALLS];
	int32_t global[100];
	long steps;
	unsigned seen_keys;
	uint32_t rng;
	int parent, action;
} Node;

static int32_t (*base)[ZG_WORDS];

static void snapshot(Node *n, int parent, int action)
{
	for (int i = 0; i < NKEPT; i++) memcpy(n->rec[i], g.obj[kept[i]], ZG_RECORD);
	for (int i = 0; i < NWALLS; i++) {
		const int e = WALL_FIRST + i;
		n->wall[i] = (Wall){ zg_geti(&g, e, R_STATE), zg_geti(&g, e, R_I + 40), zg_geti(&g, e, R_NOWFRM),
		                     zg_geti(&g, e, R_SCRCNT), zg_geti(&g, e, R_NOWFLG), zg_geti(&g, e, R_ACTION) };
	}
	memcpy(n->global, g.global, sizeof(g.global));
	n->steps = g.steps;
	n->seen_keys = g.key_mask_seen;
	n->rng = g.rng;
	n->parent = parent;
	n->action = action;
}

static void restore(const Node *n)
{
	memcpy(g.obj, base, (size_t)g.scene.total * ZG_RECORD);
	for (int i = 0; i < NKEPT; i++) memcpy(g.obj[kept[i]], n->rec[i], ZG_RECORD);
	for (int i = 0; i < NWALLS; i++) {
		const int e = WALL_FIRST + i;
		zg_seti(&g, e, R_STATE, n->wall[i].state);
		zg_seti(&g, e, R_I + 40, n->wall[i].hp);
		zg_seti(&g, e, R_NOWFRM, n->wall[i].frame);
		zg_seti(&g, e, R_SCRCNT, n->wall[i].count);
		zg_seti(&g, e, R_NOWFLG, n->wall[i].flag);
		zg_seti(&g, e, R_ACTION, n->wall[i].action);
	}
	memcpy(g.global, n->global, sizeof(g.global));
	g.steps = n->steps;
	g.key_mask_seen = n->seen_keys;
	g.rng = n->rng;
	g.next_scene = g.save_slot = g.load_slot = 0;
	g.msg.open = 0;
}

/* one number for "the same place, moving the same way, same walls gone" */
static uint64_t key_of(void)
{
	const int x = (int)zg_getf(&g, KNIGHT, R_XNPOS) >> 3, y = (int)zg_getf(&g, KNIGHT, R_YNPOS) >> 3;
	const float speed = zg_getf(&g, KNIGHT, R_XADD);
	const int vx = speed > 0.5f ? 1 : speed < -0.5f ? -1 : 0;
	/* only what is broken close by: anything breakable can be broken again on
	 * coming to it, and counting it all would make every mix of broken pots a
	 * new world */
	uint64_t walls = 1469598103934665603ULL;
	const float kx = zg_getf(&g, KNIGHT, R_XNPOS), ky = zg_getf(&g, KNIGHT, R_YNPOS);
	for (int e = WALL_FIRST; e <= WALL_LAST; e++)
		if (zg_geti(&g, e, R_STATE) == ZG_DEAD && fabsf(zg_geti(&g, e, R_INITX) - kx) < 96
		    && fabsf(zg_geti(&g, e, R_INITY) - ky) < 96)
			walls = (walls ^ (uint64_t)e) * 1099511628211ULL;
	return (walls << 28) ^ ((uint64_t)(x & 0x3ff) << 16) ^ ((uint64_t)(y & 0xfff) << 4) ^ (uint64_t)((vx + 8) & 15);
}

#define HSIZE (1u << 19)
static uint64_t hkey[HSIZE];
static int insert(uint64_t k)
{
	if (!k) k = 1;
	for (unsigned i = (unsigned)((k * 11400714819323198485ULL) >> 45); ; i = (i + 1) & (HSIZE - 1)) {
		if (hkey[i] == k) return 0;
		if (!hkey[i]) { hkey[i] = k; return 1; }
	}
}

static Node *nodes[MAX_NODES];
static int count;
static int found_action[128];

/* a place one process came upon, and a target one first touched */
typedef struct { uint64_t key; Node node; } Found;
typedef struct { int target, node, action; } Reached;
/* every move that ended standing, to a place new or not: for finding traps */
typedef struct { int from; uint64_t to; } __attribute__((packed)) Move;
static Move *moves;
static size_t nmoves, moves_room;
static uint64_t node_key[MAX_NODES];
static int keep_moves;

/* try every action from places first, first+every, ... below `end` */
static void expand(int first, int end, int every, FILE *places, FILE *reached, FILE *landed)
{
	static Found f;
	for (int at = first; at < end; at += every) {
		for (int a = 0; a < nactions; a++) {
			restore(nodes[at]);
			if (actions[a].attack) {        /* only beside a wall still standing */
				const float x = zg_getf(&g, KNIGHT, R_XNPOS), y = zg_getf(&g, KNIGHT, R_YNPOS);
				int near = 0;
				for (int e = WALL_FIRST; e <= WALL_LAST && !near; e++)
					near = zg_geti(&g, e, R_STATE) != ZG_DEAD && fabsf(zg_geti(&g, e, R_INITX) - x) < 72
					       && fabsf(zg_geti(&g, e, R_INITY) - y) < 64;
				if (!near) continue;
			}
			unsigned char had[128];
			for (int t = 0; t < ntargets; t++) had[t] = (unsigned char)targets[t].found;
			const long before = watch_hits;
			const int stands = run_action(&actions[a], at, NULL);
			if (watch_hits != before)
				for (int t = 0; t < ntargets; t++)
					if (targets[t].found && !had[t]) {
						const Reached r = { t, at, a };
						fwrite(&r, sizeof(r), 1, reached);
					}
			if (!stands) continue;
			f.key = key_of();
			if (landed) {
				const Move m = { at, f.key };
				fwrite(&m, sizeof(m), 1, landed);
			}
			if (!insert(f.key)) continue;
			snapshot(&f.node, at, a);
			fwrite(&f, sizeof(f), 1, places);
		}
	}
}

/* one round: the places [from, to) shared among `jobs` processes */
static int round_of_search(int from, int to, int jobs, const char *dir)
{
	if (jobs > to - from) jobs = to - from;
	static Found f;
	char path[1100];
	for (int j = 0; j < jobs; j++) {
		const pid_t pid = fork();
		if (pid < 0) return -1;
		if (pid) continue;
		snprintf(path, sizeof(path), "%s/places%d", dir, j);
		FILE *places = fopen(path, "wb");
		snprintf(path, sizeof(path), "%s/reached%d", dir, j);
		FILE *reached = fopen(path, "wb");
		snprintf(path, sizeof(path), "%s/seen%d", dir, j);
		FILE *seen = fopen(path, "wb");
		snprintf(path, sizeof(path), "%s/landed%d", dir, j);
		FILE *landed = keep_moves ? fopen(path, "wb") : NULL;
		if (!places || !reached || !seen || (keep_moves && !landed)) _exit(1);
		expand(from + j, to, jobs, places, reached, landed);
		if (landed && fclose(landed)) _exit(1);
		fwrite(visited_tile, 1, sizeof(visited_tile), seen);
		fwrite(coin_touched, 1, sizeof(coin_touched), seen);
		_exit(fclose(places) || fclose(reached) || fclose(seen));
	}
	int bad = 0;
	for (int j = 0; j < jobs; j++) {
		int status = 0;
		if (wait(&status) < 0 || !WIFEXITED(status) || WEXITSTATUS(status)) bad = 1;
	}
	if (bad) return -1;
	for (int j = 0; j < jobs; j++) {
		snprintf(path, sizeof(path), "%s/reached%d", dir, j);
		FILE *r = fopen(path, "rb");
		Reached hit;
		while (r && fread(&hit, sizeof(hit), 1, r) == 1)
			if (!targets[hit.target].found) {
				targets[hit.target].found = 1;
				targets[hit.target].node = hit.node;
				found_action[hit.target] = hit.action;
			}
		if (r) fclose(r);
		remove(path);
		if (keep_moves) {
			snprintf(path, sizeof(path), "%s/landed%d", dir, j);
			FILE *l = fopen(path, "rb");
			Move m;
			while (l && fread(&m, sizeof(m), 1, l) == 1) {
				if (nmoves == moves_room) {
					moves_room = moves_room ? moves_room * 2 : 1 << 20;
					moves = realloc(moves, moves_room * sizeof(Move));
					if (!moves) return -1;
				}
				moves[nmoves++] = m;
			}
			if (l) fclose(l);
			remove(path);
		}
		snprintf(path, sizeof(path), "%s/places%d", dir, j);
		FILE *p = fopen(path, "rb");
		while (p && fread(&f, sizeof(f), 1, p) == 1) {
			if (count >= MAX_NODES || !insert(f.key)) continue;
			nodes[count] = malloc(sizeof(Node));
			if (!nodes[count]) return -1;
			node_key[count] = f.key;
			*nodes[count++] = f.node;
		}
		if (p) fclose(p);
		remove(path);
		snprintf(path, sizeof(path), "%s/seen%d", dir, j);
		FILE *v = fopen(path, "rb");
		static unsigned char tiles[sizeof(visited_tile)], coins[sizeof(coin_touched)];
		if (v && fread(tiles, 1, sizeof(tiles), v) == sizeof(tiles) && fread(coins, 1, sizeof(coins), v) == sizeof(coins)) {
			for (size_t i = 0; i < sizeof(tiles); i++) visited_tile[i] |= tiles[i];
			for (size_t i = 0; i < sizeof(coins); i++) coin_touched[i] |= coins[i];
		}
		if (v) fclose(v);
		remove(path);
	}
	return 0;
}

/* ------------------------------------------------------------- traps */

static int by_key(const void *a, const void *b)
{
	const uint64_t x = node_key[*(const int *)a], y = node_key[*(const int *)b];
	return x < y ? -1 : x > y;
}

static int knight_tile(const Node *n, int *ty)
{
	int slot = 0;
	for (int i = 0; i < NKEPT; i++)
		if (kept[i] == KNIGHT) slot = i;
	union { int32_t i; float f; } x = { n->rec[slot][R_XNPOS / 4] }, y = { n->rec[slot][R_YNPOS / 4] };
	*ty = ((int)y.f + 16) >> 5;
	return ((int)x.f + 16) >> 5;
}

/* The areas of the stage being searched, for saying where things are: a
 * recipe's own, in its order, or stage 1's by their letters in route order. */
typedef struct { int x, y, w, h; char name[20]; } Place;
static Place places_of[32];
static int nplaces;

static void name_areas(const char *level)
{
	static const int stage1[][4] = { {1,78,42,15}, {44,54,30,39}, {75,44,32,49}, {108,44,20,49}, {48,94,87,23},
		{1,94,46,55}, {48,118,68,31}, {117,118,39,31}, {157,118,42,31}, {136,44,20,73}, {157,78,42,39},
		{157,1,42,76}, {136,1,20,42}, {75,1,60,28}, {44,1,30,52} };
	nplaces = 0;
	FILE *f = level ? fopen(level, "r") : NULL;
	char text[256];
	while (f && nplaces < 32 && fgets(text, sizeof(text), f)) {
		Place *p = &places_of[nplaces];
		if (sscanf(text, "area %d %d %d %d", &p->x, &p->y, &p->w, &p->h) != 4) continue;
		snprintf(p->name, sizeof(p->name), "area %d", ++nplaces);
	}
	if (f) fclose(f);
	if (level) return;
	for (int i = 0; i < 15; i++) {
		Place *p = &places_of[nplaces++];
		p->x = stage1[i][0]; p->y = stage1[i][1]; p->w = stage1[i][2]; p->h = stage1[i][3];
		snprintf(p->name, sizeof(p->name), "area %c", "ABCEFDGHIJKLMNO"[i]);
	}
}

static const char *area_at(int x, int y)
{
	for (int i = 0; i < nplaces; i++)
		if (x >= places_of[i].x && y >= places_of[i].y && x < places_of[i].x + places_of[i].w
		    && y < places_of[i].y + places_of[i].h) return places_of[i].name;
	return "a border";
}

/* The moves the search made, turned round: head[to] chains the places moved
 * from. */
static int *chain, *came_from, head[MAX_NODES];
static int *move_to;            /* the place each kept move ends at */
static size_t kept_count_of_moves;

static int turn_moves_round(void)
{
	static int order[MAX_NODES];
	for (int i = 0; i < count; i++) { order[i] = i; head[i] = -1; }
	qsort(order, (size_t)count, sizeof(int), by_key);
	chain = malloc(nmoves * sizeof(int));
	came_from = malloc(nmoves * sizeof(int));
	move_to = malloc(nmoves * sizeof(int));
	if (!chain || !came_from || !move_to) return -1;
	size_t used = 0;
	for (size_t m = 0; m < nmoves; m++) {
		int lo = 0, hi = count - 1, to = -1;
		while (lo <= hi) {
			const int mid = (lo + hi) / 2;
			const uint64_t k = node_key[order[mid]];
			if (k == moves[m].to) { to = order[mid]; break; }
			if (k < moves[m].to) lo = mid + 1;
			else hi = mid - 1;
		}
		if (to < 0 || to == moves[m].from) continue;
		came_from[used] = moves[m].from;
		move_to[used] = to;
		chain[used] = head[to];
		head[to] = (int)used++;
	}
	kept_count_of_moves = used;
	return 0;
}

static char is_goal[MAX_NODES];

/* the places within rx,ry squares of gx,gy are goals too */
static void goals_by(int gx, int gy, int rx, int ry)
{
	for (int i = 0; i < count; i++) {
		int ty;
		const int tx = knight_tile(nodes[i], &ty);
		if (abs(tx - gx) <= rx && abs(ty - gy) <= ry) is_goal[i] = 1;
	}
}

/* From which places can the knight get, by some chain of moves, to a goal?
 * Says which cannot, and where he steps from a place that can into one that
 * cannot (a way with no way back). */
static int which_can_reach(const char *goal, const char *dir, const char *file)
{
	static int stack[MAX_NODES];
	static char can[MAX_NODES];
	int top = 0, goals = 0;
	memset(can, 0, sizeof(can));
	for (int i = 0; i < count; i++)
		if (is_goal[i]) { can[i] = 1; stack[top++] = i; goals++; }
	memset(is_goal, 0, sizeof(is_goal));
	while (top) {
		const int at = stack[--top];
		for (int e = head[at]; e >= 0; e = chain[e])
			if (!can[came_from[e]]) { can[came_from[e]] = 1; stack[top++] = came_from[e]; }
	}
	static unsigned char stuck[200 * 200];
	memset(stuck, 0, sizeof(stuck));
	int cannot = 0, per[33] = { 0 };
	for (int i = 0; i < count; i++) {
		if (can[i]) continue;
		int ty;
		const int tx = knight_tile(nodes[i], &ty);
		if (tx >= 0 && ty >= 0 && tx < 200 && ty < 200) stuck[ty * 200 + tx] = 1;
		cannot++;
		const char *name = area_at(tx, ty);
		int a = 32;
		for (int k = 0; k < nplaces; k++)
			if (name == places_of[k].name) a = k;
		per[a]++;
	}
	printf("can every place get %s? %d places are there; %d of %d places CANNOT\n", goal, goals, cannot, count);
	for (int a = 0; a <= 32; a++)
		if (per[a]) printf("    %s: %d places\n", a < nplaces ? places_of[a].name : "a border", per[a]);
	/* the steps with no way back, one line for each pair of spots */
	static struct { int fx, fy, tx, ty, n; } step[400];
	int nsteps = 0;
	for (size_t e = 0; e < kept_count_of_moves; e++) {
		if (!can[came_from[e]] || can[move_to[e]]) continue;
		int fy, ty;
		const int fx = knight_tile(nodes[came_from[e]], &fy), tx = knight_tile(nodes[move_to[e]], &ty);
		int k = 0;
		while (k < nsteps && !(abs(step[k].fx - fx) <= 4 && abs(step[k].fy - fy) <= 4 && abs(step[k].tx - tx) <= 6
		                       && abs(step[k].ty - ty) <= 6)) k++;
		if (k == nsteps) {
			if (nsteps == 400) continue;
			step[k].fx = fx; step[k].fy = fy; step[k].tx = tx; step[k].ty = ty; step[k].n = 0;
			nsteps++;
		}
		step[k].n++;
	}
	for (int k = 0; k < nsteps && k < 80; k++)
		printf("    one way: from %d,%d (%s) to %d,%d (%s), %d moves\n", step[k].fx, step[k].fy,
		       area_at(step[k].fx, step[k].fy), step[k].tx, step[k].ty, area_at(step[k].tx, step[k].ty), step[k].n);
	if (nsteps > 80) printf("    ... and %d more such steps\n", nsteps - 80);
	if (!file) return cannot;
	char path[1100];
	snprintf(path, sizeof(path), "%s/%s", dir, file);
	FILE *f = fopen(path, "wb");
	if (f) { fwrite(stuck, 1, sizeof(stuck), f); fclose(f); }
	return cannot;
}

/* The network itself, for tools/ways.py: where each place is (the knight's
 * square), then every move from a place to a place. */
static void keep_graph(const char *path)
{
	FILE *out = fopen(path, "wb");
	if (!out) return;
	const int32_t n = count, e = (int32_t)kept_count_of_moves;
	fwrite(&n, 4, 1, out);
	for (int i = 0; i < count; i++) {
		int ty;
		const int16_t at[2] = { (int16_t)knight_tile(nodes[i], &ty), (int16_t)ty };
		fwrite(at, 2, 2, out);
	}
	fwrite(&e, 4, 1, out);
	for (int32_t k = 0; k < e; k++) {
		const int32_t m[2] = { came_from[k], move_to[k] };
		fwrite(m, 4, 2, out);
	}
	fclose(out);
}

/* From every place, with the view given a moment to come to him: is the knight
 * on the screen?  (One who stands in a border row is not.) */
static void check_in_sight(void)
{
	enum { VIEW = 3, MOMENT = 120 };
	int unseen = 0, said = 0;
	static unsigned char at[200 * 200];
	memset(at, 0, sizeof(at));
	for (int i = 0; i < count; i++) {
		restore(nodes[i]);
		for (int k = 0; k < MOMENT; k++) zg_game_step(&g, 0, NULL);
		const float kx = zg_getf(&g, KNIGHT, R_XNPOS) + 16, ky = zg_getf(&g, KNIGHT, R_YNPOS) + 16;
		const float vx = zg_getf(&g, VIEW, R_XNPOS), vy = zg_getf(&g, VIEW, R_YNPOS);
		if (kx >= vx && kx < vx + 640 && ky >= vy && ky < vy + 480) continue;
		unseen++;
		const int tx = (int)kx >> 5, ty = (int)ky >> 5;
		if (tx >= 0 && ty >= 0 && tx < 200 && ty < 200 && !at[ty * 200 + tx] && said < 40) {
			at[ty * 200 + tx] = 1;
			said++;
			printf("    out of sight at %d,%d (%s), view at %.1f,%.1f\n", tx, ty, area_at(tx, ty), vx / 32, vy / 32);
		}
	}
	printf("can the knight be seen where he stands? from %d of %d places he is NOT on the screen\n", unseen, count);
}

/* Two questions of every place the search came to. On: can he still get to the
 * boss? Back: can he still get to where the stage began? With both, he can get
 * from anywhere to anywhere. (Places that look alike are taken as one, so a
 * way that depends on fine detail can be misjudged; the search is the guide.)
 * The places are also kept, so the questions can be asked again. */
static void find_traps(int boss_x, int boss_y, const char *dir)
{
	if (turn_moves_round()) return;
	int start_y;
	const int start_x = knight_tile(nodes[0], &start_y);
	char graph[1100];
	snprintf(graph, sizeof(graph), "%s/graph.bin", dir);
	keep_graph(graph);
	check_in_sight();
	goals_by(boss_x, boss_y, 8, 8);
	which_can_reach("on to the boss", dir, "no-way-on.bin");
	goals_by(start_x, start_y, 8, 4);
	which_can_reach("back to the start", dir, "no-way-back.bin");
}

/* ------------------------------------------------------------- the game */

static void no_damage(void)
{
	/* the knight's "touched an enemy" script: skip from before the tests to
	 * its end, so neither bodies nor particles can hurt */
	int32_t *line = g.obj[HURT_SCRIPT] + 1 + 4 * 5;
	line[0] = 5; line[1] = 22; line[2] = line[3] = line[4] = 0;     /* goto 22 */
}

static int start(int scene)
{
	if (zg_game_start(&g, 1)) return -1;
	g.lang_dir = NULL;
	g.save_dir = "/nonexistent";
	g.level = getenv("COD_LEVEL");          /* a rebuilt stage, if given */
	if (zg_change_scene(&g, scene)) return -1;
	no_damage();
	return 0;
}

static void find_targets(void)
{
	for (int e = g.scene.charstart; e < g.scene.total; e++) {
		if (zg_geti(&g, e, R_STATE) < ZG_SLEEP || zg_geti(&g, e, R_KIND) != ZG_KIND_CHAR) continue;
		const int sc = zg_geti(&g, e, R_SCRIPTID);
		const float x = (float)zg_geti(&g, e, R_INITX), y = (float)zg_geti(&g, e, R_INITY);
		Target *t = &targets[ntargets];
		if (sc == SIGN_SCRIPT) snprintf(t->name, sizeof(t->name), "sign %d", e - 179);
		else if (sc == BOSS_SCRIPT) snprintf(t->name, sizeof(t->name), "BOSS");
		else if (sc == KEY_SCRIPT) snprintf(t->name, sizeof(t->name), "key %d", e);
		else continue;
		const float grow = sc == BOSS_SCRIPT ? 96.0f : 0.0f;
		t->obj = e;
		t->x1 = x + zg_geti(&g, e, 0x134) - grow;
		t->y1 = y + zg_geti(&g, e, 0x138) - grow;
		t->x2 = x + zg_geti(&g, e, 0x13c) + grow;
		t->y2 = y + zg_geti(&g, e, 0x140) + grow;
		ntargets++;
		if (ntargets >= 128) break;
	}
}

/* ------------------------------------------------------------- the fight */

/* everything a fight can change (particles aside, which cannot hurt here) */
typedef struct {
	int32_t *obj;
	uint8_t *cells;
	int32_t global[100];
	long steps;
	unsigned seen_keys;
	uint32_t rng;
} Whole;

static void keep(Whole *w)
{
	const size_t bytes = (size_t)g.scene.total * ZG_RECORD;
	const TileMap *m = g.scene.map[0];
	if (!w->obj) { w->obj = malloc(bytes); w->cells = malloc((size_t)m->w * m->h); }
	memcpy(w->obj, g.obj, bytes);
	memcpy(w->cells, m->cells, (size_t)m->w * m->h);
	memcpy(w->global, g.global, sizeof(g.global));
	w->steps = g.steps;
	w->seen_keys = g.key_mask_seen;
	w->rng = g.rng;
}

static void put_back(const Whole *w)
{
	const TileMap *m = g.scene.map[0];
	memcpy(g.obj, w->obj, (size_t)g.scene.total * ZG_RECORD);
	memcpy((uint8_t *)m->cells, w->cells, (size_t)m->w * m->h);
	memcpy(g.global, w->global, sizeof(g.global));
	g.steps = w->steps;
	g.key_mask_seen = w->seen_keys;
	g.rng = w->rng;
	g.next_scene = g.save_slot = g.load_slot = 0;
}

typedef struct { int d1, hold, turn, d2, swing, steps; } Try;
#define BOSS_HP(b) zg_geti(&g, (b), R_I + 40)

static void play(const Try *t)
{
	for (int k = 0; k < t->steps && g.scene.id != 3; k++) {
		unsigned keys = dir_key(k < t->turn ? t->d1 : t->d2) | (k >= 1 && k <= t->hold ? K_B2 : 0);
		if (t->swing && (k + t->swing) % 12 < 3) keys |= K_B1;
		zg_game_step(&g, keys, NULL);
	}
}

/* Plays the fight by trying many short moves ahead with the game itself and
 * keeping the best: one that lands a hit, else one that gets nearer. */
static int fight_once(int boss)
{
	static Try tries[64];
	int ntries = 0;
	for (int d = -1; d <= 1; d++) {
		tries[ntries++] = (Try){ d, 0, 999, 0, 0, 12 };
		tries[ntries++] = (Try){ d, 0, 999, 0, 1, 24 };
		tries[ntries++] = (Try){ d, 0, 999, 0, 7, 24 };
		for (int hold = 5; hold <= 19; hold += 7) {
			tries[ntries++] = (Try){ d, hold, 999, 0, 0, 40 };
			tries[ntries++] = (Try){ d, hold, 999, 0, 7, 40 };
		}
		if (d) {
			tries[ntries++] = (Try){ 0, 19, 14, d, 0, 40 };
			tries[ntries++] = (Try){ d, 19, 16, -d, 0, 40 };
		}
	}
	static Whole now, best;
	static unsigned short often[512][512];
	memset(often, 0, sizeof(often));
	const long from = g.steps;
	const int start_hp = BOSS_HP(boss);
	int lowest = start_hp, since_hit = 0, decisions = 0;
	while (g.scene.id != 3 && decisions < 6000) {
		keep(&now);
		const int hp = BOSS_HP(boss);
		double top = -1e30;
		for (int i = 0; i < ntries; i++) {
			put_back(&now);
			play(&tries[i]);
			double score = 0;
			if (g.scene.id == 3 || zg_geti(&g, boss, R_STATE) == ZG_DEAD) score = 1e9;
			else {
				const float kx = zg_getf(&g, KNIGHT, R_XNPOS) + 16, ky = zg_getf(&g, KNIGHT, R_YNPOS) + 16;
				const float bx = zg_getf(&g, boss, R_XNPOS) + 32, by = zg_getf(&g, boss, R_YNPOS) + 32;
				score = (hp - BOSS_HP(boss)) * 10000.0 - fabsf(bx - kx) - 1.5f * fabsf(by - ky)
				        - 30.0 * often[((int)ky >> 5) & 511][((int)kx >> 5) & 511]
				        - (zg_geti(&g, boss, R_STATE) == ZG_ACTIVE ? 0 : 300);
			}
			if (score > top) { top = score; keep(&best); }
		}
		put_back(&best);
		decisions++;
		const int left = BOSS_HP(boss);
		if (left < lowest) { lowest = left; since_hit = 0; }
		else since_hit++;
		unsigned short *o = &often[((int)(zg_getf(&g, KNIGHT, R_YNPOS) + 16) >> 5) & 511]
		                          [((int)(zg_getf(&g, KNIGHT, R_XNPOS) + 16) >> 5) & 511];
		if (*o < 1000) (*o)++;
		if (left < hp) memset(often, 0, sizeof(often));
		if (getenv("REACH_FIGHT_LOG") && (decisions % 40 == 0 || left < hp))
			printf("  fight %5.0f s: knight %d,%d  boss %d,%d state %d action %d strength %d\n",
			       (g.steps - from) / 60.0, (int)zg_getf(&g, KNIGHT, R_XNPOS) >> 5, (int)zg_getf(&g, KNIGHT, R_YNPOS) >> 5,
			       (int)zg_getf(&g, boss, R_XNPOS) >> 5, (int)zg_getf(&g, boss, R_YNPOS) >> 5,
			       (int)zg_geti(&g, boss, R_STATE), (int)zg_geti(&g, boss, R_ACTION), left);
		if (zg_geti(&g, boss, R_STATE) == ZG_DEAD) break;
		if (since_hit > 400) break;
	}
	const int dead = zg_geti(&g, boss, R_STATE) == ZG_DEAD && g.scene.id != 3;
	const long died_at = g.steps;
	if (g.scene.id != 3) printf("boss fight: strength %d of %d left after %.0f s of game time (%s)\n",
	                            BOSS_HP(boss), start_hp, (g.steps - from) / 60.0, dead ? "beaten" : "not beaten");
	else printf("boss fight: beaten after %.0f s of game time\n", (g.steps - from) / 60.0);
	/* let the game finish by itself: "Clear!!", the fade, the ending */
	for (int k = 0; k < 60 * 60 && g.scene.id != 3; k++) zg_game_step(&g, 0, NULL);
	if (dead || g.scene.id == 3)
		printf("after the fight: %s (%.0f s after the boss fell)\n",
		       g.scene.id == 3 ? "THE ENDING is on screen" : "the ending did NOT come", (g.steps - died_at) / 60.0);
	return dead || g.scene.id == 3;
}

/* The fighter sees only a little ahead, and after a long fall may not find its
 * way back; how it fares turns on small things. So a lost fight is tried again
 * from the same start after a short wait, a few times at most. */
static void fight(int boss)
{
	enum { ATTEMPTS = 5 };
	static Whole begin;
	keep(&begin);
	for (int attempt = 0; attempt < ATTEMPTS; attempt++) {
		put_back(&begin);
		for (int k = 0; k < attempt * 23; k++) zg_game_step(&g, 0, NULL);
		printf("boss fight, attempt %d of %d at most:\n", attempt + 1, ATTEMPTS);
		if (fight_once(boss)) return;
	}
}

/* a route: the actions from the start of the stage that touch one target */
#define MAX_MOVES 4000
typedef struct { int target, moves; short action[MAX_MOVES]; } Route;
static Route routes[128];
static int nroutes;

static void route_to(int t)
{
	Route *r = &routes[nroutes++];
	r->target = t;
	int back[MAX_MOVES], n = 0;
	back[n++] = found_action[t];
	for (int at = targets[t].node; at >= 0 && nodes[at]->parent >= 0 && n < MAX_MOVES; at = nodes[at]->parent)
		back[n++] = nodes[at]->action;
	r->moves = n;
	for (int i = 0; i < n; i++) r->action[i] = (short)back[n - 1 - i];
}

/* the route replayed in the whole game; 1 if the target is touched */
static int replay(int scene, const Route *r, double *seconds)
{
	if (start(scene)) return 0;
	for (int k = 0; k < SETTLE_STEPS; k++) zg_game_step(&g, 0, NULL);
	unsigned char seen[128] = { 0 };
	for (int i = 0; i < r->moves; i++) run_action(&actions[r->action[i]], -1, seen);
	*seconds = g.steps / 60.0;
	return seen[r->target];
}

static void report(int scene)
{
	printf("--- routes found, replayed with every object present (damage off):\n");
	const Route *to_boss = NULL;
	for (int t = 0; t < ntargets; t++) {
		const Route *r = NULL;
		for (int i = 0; i < nroutes; i++)
			if (routes[i].target == t) r = &routes[i];
		if (!r) { printf("  %-8s NOT reached by the search\n", targets[t].name); continue; }
		double seconds = 0;
		const int ok = replay(scene, r, &seconds);
		printf("  %-8s reached: %4d moves, %5.0f s  replay %s\n", targets[t].name, r->moves, seconds,
		       ok ? "OK" : "FAILED");
		if (ok && !strcmp(targets[t].name, "BOSS")) to_boss = r;
	}
	if (to_boss) {
		double seconds;
		replay(scene, to_boss, &seconds);
		fight(targets[to_boss->target].obj);
	}
}

/* routes.txt: the number of moves it knows, then per route its target's object,
 * the count and the moves, so they can be replayed without searching again */
static int save_routes(const char *dir)
{
	char path[1100];
	snprintf(path, sizeof(path), "%s/routes.txt", dir);
	FILE *f = fopen(path, "w");
	if (!f) return -1;
	fprintf(f, "%d\n", nactions);
	for (int i = 0; i < nroutes; i++) {
		fprintf(f, "%d %d", targets[routes[i].target].obj, routes[i].moves);
		for (int k = 0; k < routes[i].moves; k++) fprintf(f, " %d", routes[i].action[k]);
		fprintf(f, "\n");
	}
	return fclose(f);
}

static int load_routes(const char *dir)
{
	char path[1100];
	snprintf(path, sizeof(path), "%s/routes.txt", dir);
	FILE *f = fopen(path, "r");
	int known, obj, moves;
	if (!f || fscanf(f, "%d", &known) != 1 || known != nactions) { if (f) fclose(f); return -1; }
	while (nroutes < 128 && fscanf(f, "%d %d", &obj, &moves) == 2 && moves > 0 && moves <= MAX_MOVES) {
		Route *r = &routes[nroutes];
		r->target = -1;
		r->moves = moves;
		for (int k = 0; k < moves; k++) {
			int a;
			if (fscanf(f, "%d", &a) != 1 || a < 0 || a >= nactions) { fclose(f); return -1; }
			r->action[k] = (short)a;
		}
		for (int t = 0; t < ntargets; t++)
			if (targets[t].obj == obj) r->target = t;
		if (r->target >= 0) nroutes++;
	}
	fclose(f);
	return 0;
}

/* ------------------------------------------------- area by area (a recipe) */

typedef struct { int x, y, w, h; } Rect;

/* The ways into an area, kept on disk, so that after a change further on the
 * walk can be taken up there. Only good while the areas before it are as
 * they were. */
static int keep_ways(const char *dir, const char *name, int area, const Node *set, int n)
{
	char path[1100];
	snprintf(path, sizeof(path), "%s/%s-%d.bin", dir, name, area);
	FILE *f = fopen(path, "wb");
	if (!f) return 0;
	const int ok = fwrite(&n, sizeof(n), 1, f) == 1 && fwrite(set, sizeof(Node), (size_t)n, f) == (size_t)n;
	return fclose(f) == 0 && ok;
}

static int load_ways(const char *dir, const char *name, int area, Node *set, int most)
{
	char path[1100];
	snprintf(path, sizeof(path), "%s/%s-%d.bin", dir, name, area);
	FILE *f = fopen(path, "rb");
	if (!f) return 0;
	int n = 0;
	if (fread(&n, sizeof(n), 1, f) != 1 || n < 1 || n > most || fread(set, sizeof(Node), (size_t)n, f) != (size_t)n)
		n = 0;
	fclose(f);
	return n;
}

static int knight_in(const int32_t *knight, const Rect *r)
{
	union { int32_t i; float f; } x = { knight[R_XNPOS / 4] }, y = { knight[R_YNPOS / 4] };
	const int tx = ((int)x.f + 16) >> 5, ty = ((int)y.f + 16) >> 5;
	return tx >= r->x && ty >= r->y && tx < r->x + r->w && ty < r->y + r->h;
}

static int knight_slot(void)
{
	for (int i = 0; i < NKEPT; i++)
		if (kept[i] == KNIGHT) return i;
	return 0;
}

/* With a recipe, walk its areas in the order listed (the first `links`+1 of
 * them), each time searching only this area and the next for a way across;
 * quick, and it says which join fails. With a side area given as "A-B", also
 * look for the way from area A to B.
 *   reach <zip> 5 <dir> areas [links [sidefrom sideto [resume]]]
 * and see REACH_PUT below. */
static int by_areas(const char *dir, const char *level, int links, int side_from, int side_to, int resume)
{
	static Rect rect[32];
	int n = 0;
	char text[256];
	FILE *f = level ? fopen(level, "r") : NULL;
	if (!f) { fprintf(stderr, "give the recipe in COD_LEVEL\n"); return 2; }
	while (n < 32 && fgets(text, sizeof(text), f))
		if (sscanf(text, "area %d %d %d %d", &rect[n].x, &rect[n].y, &rect[n].w, &rect[n].h) == 4) n++;
	fclose(f);
	if (links >= n) links = n - 1;
	const long cores = sysconf(_SC_NPROCESSORS_ONLN);
	const int jobs = cores > 1 ? (int)cores : 1;
	const int ks = knight_slot();
	name_areas(level);
	/* every place the next area was entered at is carried on, so a first way
	 * in that leads nowhere does not decide the matter */
	enum { MOST_STARTS = 120, MOST_PLACES = 40000 };
	static Node starts[MOST_STARTS], from_side[MOST_STARTS];
	static int spot[MOST_STARTS];
	int nstarts = 1, nside = 0, failed = 0;
	starts[0] = *nodes[0];
	if (resume > 1) {
		nstarts = load_ways(dir, "ways", resume, starts, MOST_STARTS);
		if (!nstarts) { fprintf(stderr, "no kept ways into area %d in %s\n", resume, dir); return 2; }
		if (side_from < resume) nside = load_ways(dir, "ways", side_from, from_side, MOST_STARTS);
		else if (side_from == resume) { memcpy(from_side, starts, (size_t)nstarts * sizeof(Node)); nside = nstarts; }
	}
	/* REACH_PUT="x y": set the knight down on that tile and try only the side
	 * walk from there (can one get back out of a dead end?) */
	const char *put = getenv("REACH_PUT");
	int tile_x, tile_y;
	if (put && sscanf(put, "%d %d", &tile_x, &tile_y) == 2) {
		union { int32_t i; float f; } x, y;
		x.f = (float)(tile_x * 32);
		y.f = (float)(tile_y * 32);
		from_side[0] = starts[0];
		from_side[0].rec[ks][R_XNPOS / 4] = x.i;
		from_side[0].rec[ks][R_YNPOS / 4] = y.i;
		nside = 1;
		links = 0;
	}
	for (int step = resume > 1 ? resume - 1 : 0; step <= links && !failed; step++) {
		const int side = step == links;         /* the side path comes last */
		if (side && (!nside || side_to < 1 || side_to > n)) break;
		const int a = side ? side_from - 1 : step, b = side ? side_to - 1 : step + 1;
		const Rect near_a = { rect[a].x - 1, rect[a].y - 1, rect[a].w + 2, rect[a].h + 2 };
		const Rect near_b = { rect[b].x - 1, rect[b].y - 1, rect[b].w + 2, rect[b].h + 2 };
		const Node *from_set = side ? from_side : starts;
		const int nfrom = side ? nside : nstarts;
		memset(hkey, 0, sizeof(hkey));
		nmoves = 0;
		keep_moves = 1;
		for (int i = 1; i < count; i++) free(nodes[i]);
		count = 0;
		for (int i = 0; i < nfrom; i++) {
			if (i) nodes[i] = malloc(sizeof(Node));
			*nodes[i] = from_set[i];
			nodes[i]->parent = -1;
			restore(nodes[i]);
			node_key[i] = key_of();
			insert(node_key[i]);
			count = i + 1;
		}
		memset(visited_tile, 0, sizeof(visited_tile));
		static Node arrived[MOST_STARTS];
		int narrived = 0, searched = 0;
		const time_t began = time(NULL);
		for (int from = 0; from < count && from < MOST_PLACES; ) {
			int to = count;
			if (to - from > jobs * 40) to = from + jobs * 40;
			const int before = count;
			if (round_of_search(from, to, jobs, dir)) return 3;
			from = searched = to;
				/* keep to this area and the next, and the boundary lines round
			 * them: a ledge there can put the knight's middle on the line */
	int kept_count = before;
			for (int i = before; i < count; i++) {
				const int in_b = knight_in(nodes[i]->rec[ks], &rect[b]);
				if (!knight_in(nodes[i]->rec[ks], &near_a) &&
				    !knight_in(nodes[i]->rec[ks], &near_b)) { free(nodes[i]); continue; }
				/* a doorway: now in the next area, having not been */
				const int p = nodes[i]->parent;
				if (in_b && p >= 0 && !knight_in(nodes[p]->rec[ks], &rect[b])) {
					union { int32_t i; float f; } x = { nodes[i]->rec[ks][R_XNPOS / 4] },
					                              y = { nodes[i]->rec[ks][R_YNPOS / 4] };
					const int at = ((((int)y.f + 16) >> 5) / 3) * 1000 + (((int)x.f + 16) >> 5) / 4;
					int seen_it = 0;
					for (int k = 0; k < narrived; k++) seen_it |= spot[k] == at;
					if (!seen_it && narrived < MOST_STARTS) {
						spot[narrived] = at;
						arrived[narrived++] = *nodes[i];
					}
				}
				node_key[kept_count] = node_key[i];
				nodes[kept_count++] = nodes[i];
			}
			count = kept_count;
		}
		char path[1100];
		snprintf(path, sizeof(path), "%s/visited-%d-%d.bin", dir, a + 1, b + 1);
		FILE *v = fopen(path, "wb");
		if (v) { fwrite(visited_tile, 1, sizeof(visited_tile), v); fclose(v); }
		if (!narrived) {
			printf("area %2d -> %2d: NO WAY FOUND (%d places tried, %lds)\n", a + 1, b + 1, searched,
			       (long)(time(NULL) - began));
			failed = 1;
			break;
		}
		union { int32_t i; float f; } x = { arrived[0].rec[ks][R_XNPOS / 4] }, y = { arrived[0].rec[ks][R_YNPOS / 4] };
		/* of all that was explored from the ways into a: can he get back
		 * to one of them, and on into b? */
		if (!turn_moves_round()) {
			char what[80];
			for (int i = 0; i < nfrom; i++) {
				int ty;
				const int tx = knight_tile(nodes[i], &ty);
				goals_by(tx, ty, 3, 2);
			}
			char graph[1100];
			snprintf(graph, sizeof(graph), "%s/graph-%d-%d.bin", dir, a + 1, b + 1);
			keep_graph(graph);
			snprintf(what, sizeof(what), "back to the way into area %d", a + 1);
			which_can_reach(what, dir, NULL);
			for (int i = 0; i < count; i++) {
				int ty;
				const int tx = knight_tile(nodes[i], &ty);
				if (tx >= rect[b].x && ty >= rect[b].y && tx < rect[b].x + rect[b].w && ty < rect[b].y + rect[b].h)
					is_goal[i] = 1;
			}
			snprintf(what, sizeof(what), "on into area %d", b + 1);
			which_can_reach(what, dir, NULL);
			free(chain);
			free(came_from);
			free(move_to);
		}
		printf("area %2d -> %2d: across (first at tile %d,%d; %d ways in; %d places, %lds)\n", a + 1,
		       b + 1, ((int)x.f + 16) >> 5, ((int)y.f + 16) >> 5, narrived, searched, (long)(time(NULL) - began));
		if (side) break;
		if (!keep_ways(dir, "ways", b + 1, arrived, narrived)) fprintf(stderr, "could not keep the ways into area %d\n", b + 1);
		memcpy(starts, arrived, (size_t)narrived * sizeof(Node));
		nstarts = narrived;
		if (b + 1 == side_from) { memcpy(from_side, arrived, (size_t)narrived * sizeof(Node)); nside = narrived; }
	}
	return failed;
}

/* reach <zip> 5 <dir> region "x y" area [area ...]
 * The knight set down on square x,y, everywhere he can go without leaving the
 * listed areas of the recipe (and the borders round them), in a minute or two;
 * the network goes to <dir>/graph.bin for tools/ways.py. For work on a recipe. */
static int by_region(const char *dir, const char *level, const char *from_tile, int nwanted, char **wanted)
{
	int tile_x, tile_y;
	if (!level || sscanf(from_tile, "%d %d", &tile_x, &tile_y) != 2) { fprintf(stderr, "region: COD_LEVEL and \"x y\"\n"); return 2; }
	name_areas(level);
	Place near[32];
	int nnear = 0;
	for (int i = 0; i < nwanted && nnear < 32; i++) {
		const int a = atoi(wanted[i]) - 1;
		if (a < 0 || a >= nplaces) return 2;
		near[nnear] = places_of[a];
		near[nnear].x--; near[nnear].y--; near[nnear].w += 2; near[nnear].h += 2;
		nnear++;
	}
	int ks = 0;
	for (int i = 0; i < NKEPT; i++)
		if (kept[i] == KNIGHT) ks = i;
	union { int32_t i; float f; } x, y;
	x.f = (float)(tile_x * 32);
	y.f = (float)(tile_y * 32);
	nodes[0]->rec[ks][R_XNPOS / 4] = x.i;
	nodes[0]->rec[ks][R_YNPOS / 4] = y.i;
	restore(nodes[0]);
	node_key[0] = key_of();
	insert(node_key[0]);
	count = 1;
	keep_moves = 1;
	const long cores = sysconf(_SC_NPROCESSORS_ONLN);
	const int jobs = cores > 1 ? (int)cores : 1;
	for (int from = 0; from < count; ) {
		int to = count;
		if (to - from > jobs * 40) to = from + jobs * 40;
		const int before = count;
		if (round_of_search(from, to, jobs, dir)) return 3;
		from = to;
		int held = before;
		for (int i = before; i < count; i++) {
			int ty;
			const int tx = knight_tile(nodes[i], &ty);
			int in = 0;
			for (int k = 0; k < nnear; k++)
				in |= tx >= near[k].x && ty >= near[k].y && tx < near[k].x + near[k].w && ty < near[k].y + near[k].h;
			if (!in) { free(nodes[i]); continue; }
			node_key[held] = node_key[i];
			nodes[held++] = nodes[i];
		}
		count = held;
	}
	if (turn_moves_round()) return 3;
	char path[1100];
	snprintf(path, sizeof(path), "%s/graph.bin", dir);
	keep_graph(path);
	printf("region: %d places\n", count);
	snprintf(path, sizeof(path), "%s/visited.bin", dir);
	FILE *f = fopen(path, "wb");
	if (f) { fwrite(visited_tile, 1, sizeof(visited_tile), f); fclose(f); }
	return 0;
}

int main(int argc, char **argv)
{
	if (argc < 4 || data_open(argv[1])) return 2;
	const int scene = atoi(argv[2]);
	setvbuf(stdout, NULL, _IOLBF, 0);
	make_actions();
	if (start(scene)) return 2;
	for (int k = 0; k < SETTLE_STEPS; k++) zg_game_step(&g, 0, NULL);
	find_targets();
	if (argc > 4 && !strcmp(argv[4], "fight")) {
		/* only the fight, from the tile in REACH_PUT="x y": for comparing
		 * one layout of the boss's room with another */
		int x, y;
		const char *put = getenv("REACH_PUT");
		if (!put || sscanf(put, "%d %d", &x, &y) != 2) { fprintf(stderr, "give the knight's tile in REACH_PUT\n"); return 2; }
		int boss = -1;
		for (int t = 0; t < ntargets; t++)
			if (!strcmp(targets[t].name, "BOSS")) boss = targets[t].obj;
		if (boss < 0) return 2;
		zg_setf(&g, KNIGHT, R_XNPOS, (float)(x * 32));
		zg_setf(&g, KNIGHT, R_YNPOS, (float)(y * 32));
		for (int k = 0; k < 30; k++) zg_game_step(&g, 0, NULL);
		fight(boss);
		return 0;
	}
	if (argc > 4 && !strcmp(argv[4], "coins")) {
		/* where the coins are that a finished search never came by */
		char path[1100];
		snprintf(path, sizeof(path), "%s/visited.bin", argv[3]);
		FILE *f = fopen(path, "rb");
		if (!f || fread(visited_tile, 1, sizeof(visited_tile), f) != sizeof(visited_tile)) return 2;
		fclose(f);
		for (int e = 200; e < 300 && e < g.scene.total; e++) {
			if (zg_geti(&g, e, R_SCRIPTID) != COIN_SCRIPT || zg_geti(&g, e, R_STATE) < ZG_SLEEP) continue;
			const int cx = zg_geti(&g, e, R_INITX) >> 5, cy = zg_geti(&g, e, R_INITY) >> 5;
			if (cx > 0 && cy > 0 && cx < 199 && cy < 199 && !visited_tile[cy * 200 + cx])
				printf("coin %d at tile %d,%d: not passed through\n", e, cx, cy);
		}
		return 0;
	}
	if (argc > 4 && !strcmp(argv[4], "replay")) {
		if (load_routes(argv[3])) { fprintf(stderr, "no usable routes.txt in %s\n", argv[3]); return 2; }
		report(scene);
		return 0;
	}

	/* take out all that only does harm or talks: keep the knight, weapon,
	 * cameras, the game's control and the walls that can be broken */
	for (int e = g.scene.charstart; e < g.scene.total; e++) {
		int keep = e >= WALL_FIRST && e <= WALL_LAST;
		for (int i = 0; i < NKEPT; i++) keep |= kept[i] == e;
		if (!keep && zg_geti(&g, e, R_KIND) == ZG_KIND_CHAR) zg_seti(&g, e, R_STATE, ZG_DEAD);
	}
	base = malloc((size_t)g.scene.total * ZG_RECORD);
	memcpy(base, g.obj, (size_t)g.scene.total * ZG_RECORD);

	nodes[0] = malloc(sizeof(Node));
	snapshot(nodes[0], -1, -1);
	if (argc > 6 && !strcmp(argv[4], "region"))
		return by_region(argv[3], getenv("COD_LEVEL"), argv[5], argc - 6, argv + 6);
	if (argc > 4 && !strcmp(argv[4], "areas")) {
		count = 1;
		return by_areas(argv[3], getenv("COD_LEVEL"), argc > 5 ? atoi(argv[5]) : 13,
		                argc > 7 ? atoi(argv[6]) : 11, argc > 7 ? atoi(argv[7]) : 15,
		                argc > 8 ? atoi(argv[8]) : 1);
	}
	node_key[0] = key_of();
	insert(node_key[0]);
	count = 1;
	keep_moves = 1;
	const long cores = sysconf(_SC_NPROCESSORS_ONLN);
	const int jobs = cores > 1 ? (int)cores : 1;
	const time_t began = time(NULL);
	time_t said = began;
	for (int from = 0; from < count; ) {
		int to = count;
		if (to - from > jobs * 100) to = from + jobs * 100;
		if (round_of_search(from, to, jobs, argv[3])) { fprintf(stderr, "a search process failed\n"); return 3; }
		from = to;
		if (time(NULL) - said >= 30 || from >= count) {
			said = time(NULL);
			int found = 0;
			for (int t = 0; t < ntargets; t++) found += targets[t].found;
			printf("  %4ld s: searched %d places of %d found so far; targets %d/%d\n",
			       (long)(said - began), from, count, found, ntargets);
		}
	}

	int coins = 0, ncoins = 0, tiles = 0;
	for (int e = 200; e < 300; e++) {
		if (zg_geti(&g, e, R_SCRIPTID) == COIN_SCRIPT) { ncoins++; coins += coin_touched[e]; }
	}
	for (int i = 0; i < 200 * 200; i++) tiles += visited_tile[i];
	printf("search done: %d places, %d map squares passed through%s\n", count, tiles,
	       count >= MAX_NODES ? " (stopped at the limit)" : "");
	printf("coins touched: %d of %d\n", coins, ncoins);
	if (coins < ncoins) {
		printf("coins not touched, at tiles:");
		for (int e = 200; e < 300; e++)
			if (zg_geti(&g, e, R_SCRIPTID) == COIN_SCRIPT && !coin_touched[e])
				printf(" %d,%d", (int)zg_geti(&g, e, R_INITX) >> 5, (int)zg_geti(&g, e, R_INITY) >> 5);
		printf("\n");
	}

	char path[1024];
	snprintf(path, sizeof(path), "%s/visited.bin", argv[3]);
	FILE *f = fopen(path, "wb");
	if (f) { fwrite(visited_tile, 1, sizeof(visited_tile), f); fclose(f); }

	for (int t = 0; t < ntargets; t++)
		if (!strcmp(targets[t].name, "BOSS")) {
			name_areas(getenv("COD_LEVEL"));
			find_traps((int)(targets[t].x1 + targets[t].x2) >> 6, (int)(targets[t].y1 + targets[t].y2) >> 6, argv[3]);
			break;
		}
	for (int t = 0; t < ntargets; t++)
		if (targets[t].found) route_to(t);
	if (save_routes(argv[3])) fprintf(stderr, "could not save the routes\n");
	report(scene);
	return 0;
}
