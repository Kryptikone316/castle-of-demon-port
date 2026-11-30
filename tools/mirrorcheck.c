/* mirrorcheck <game.zip> [steps] [seed]
 *
 * Plays stage 1 and stage 1 mirrored side by side, the second with the left and
 * right keys changed over, and after every step checks that
 *   - the two games are the same to the last byte (the objects, the globals,
 *     the random numbers): the mirror changes nothing in how the game goes;
 *   - the mirrored picture, turned back, is stage 1's picture pixel for pixel
 *     (the layer of words and numbers left out of both, as it is not turned).
 * Random keys alone do not get far, so every few seconds the knight is set down
 * by another sign, coin or the boss, in both games alike.
 * COD_NO_LETTERING=1 leaves the plain game's lettered pictures as they are,
 * which must make the check fail: it shows the comparison can. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "engine.h"

enum { STAGE1 = 5, KNIGHT = 130, SIGN_SCRIPT = 63, COIN_SCRIPT = 52, BOSS_SCRIPT = 66, MOVE_EVERY = 240 };

static ZgGame plain, mirror;
static uint16_t pa[640 * 480], pb[640 * 480];

static unsigned swapped(unsigned k)
{
	return (k & ~(unsigned)(K_LEFT | K_RIGHT)) | (k & K_LEFT ? K_RIGHT : 0) | (k & K_RIGHT ? K_LEFT : 0);
}

static void dress(ZgGame *g)
{
	g->hide_text = 1;
	if (g == &plain && g->scene.id == STAGE1 && !getenv("COD_NO_LETTERING")) zg_mirror_lettering(g);
}

static int to_stage1(ZgGame *g)
{
	if (zg_change_scene(g, STAGE1)) return -1;
	dress(g);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc < 2 || data_open(argv[1])) return 2;
	const long steps = argc > 2 ? atol(argv[2]) : 60000;
	srand(argc > 3 ? (unsigned)atoi(argv[3]) : 1);
	const char *dir = getenv("COD_SAVE_DIR") ? getenv("COD_SAVE_DIR") : "/nonexistent";
	ZgGame *both[2] = { &plain, &mirror };
	for (int i = 0; i < 2; i++) {
		if (zg_game_start(both[i], 1)) return 2;
		both[i]->save_dir = dir;
		both[i]->mirror = i;
		if (to_stage1(both[i])) return 2;
	}

	/* where to set the knight down: stage 1's signs, coins and boss */
	static int place[128][2];
	int places = 0;
	for (int e = plain.scene.charstart; e < plain.scene.total && places < 128; e++) {
		const int sc = zg_geti(&plain, e, R_SCRIPTID);
		if (zg_geti(&plain, e, R_KIND) != ZG_KIND_CHAR || zg_geti(&plain, e, R_STATE) < ZG_SLEEP) continue;
		if (sc != SIGN_SCRIPT && sc != COIN_SCRIPT && sc != BOSS_SCRIPT) continue;
		place[places][0] = zg_geti(&plain, e, R_INITX);
		place[places][1] = zg_geti(&plain, e, R_INITY) - (sc == BOSS_SCRIPT ? 0 : 8);
		places++;
	}

	static unsigned char seen[200 * 150];
	long state_bad = 0, picture_bad = 0, restarts = 0, moved = 0;
	long loads[2] = { plain.loads, mirror.loads };
	unsigned keys = 0;
	for (long s = 0; s < steps; s++) {
		if (s % MOVE_EVERY == 0 && plain.scene.id == STAGE1) {
			const int at = (int)(moved++ % places);
			for (int i = 0; i < 2; i++) {
				zg_setf(both[i], KNIGHT, R_XNPOS, (float)place[at][0]);
				zg_setf(both[i], KNIGHT, R_YNPOS, (float)place[at][1]);
			}
		}
		if (rand() % 12 == 0)
			keys = (unsigned)rand() & (K_UP | K_RIGHT | K_DOWN | K_LEFT | K_B1 | K_B2 | (rand() % 60 ? 0 : K_B3));
		zg_game_step(&plain, keys, &(Surface){ 640, 480, pa });
		zg_game_step(&mirror, swapped(keys), &(Surface){ 640, 480, pb });

		for (int i = 0; i < 2; i++)
			if (both[i]->loads != loads[i]) {       /* a scene or a save came in */
				dress(both[i]);
				loads[i] = both[i]->loads;
			}
		if (plain.scene.id != mirror.scene.id || plain.scene.total != mirror.scene.total
		    || memcmp(plain.obj, mirror.obj, (size_t)plain.scene.total * ZG_RECORD)
		    || memcmp(plain.global, mirror.global, sizeof(plain.global)) || plain.rng != mirror.rng) {
			if (!state_bad++) printf("the games first differ at step %ld\n", s);
			break;
		}
		if (plain.scene.id == STAGE1) {
			const int tx = (int)zg_getf(&plain, KNIGHT, R_XNPOS) >> 5, ty = (int)zg_getf(&plain, KNIGHT, R_YNPOS) >> 5;
			if (tx >= 0 && ty >= 0 && tx < 200 && ty < 150) seen[ty * 200 + tx] = 1;
			long bad = 0;
			for (int y = 0; y < 480; y++)
				for (int x = 0; x < 640; x++) bad += pa[y * 640 + x] != pb[y * 640 + 639 - x];
			if (bad && !picture_bad++) printf("the pictures first differ at step %ld (%ld pixels)\n", s, bad);
		} else {
			/* game over or the ending: start the stage again */
			restarts++;
			for (int i = 0; i < 2; i++) {
				if (to_stage1(both[i])) return 2;
				loads[i] = both[i]->loads;
			}
		}
	}
	long tiles = 0;
	for (int i = 0; i < 200 * 150; i++) tiles += seen[i];
	printf("%ld steps, knight set down %ld times, %ld squares stood in, %ld restarts: games %s, %ld pictures differ\n",
	       steps, moved, tiles, restarts, state_bad ? "DIFFER" : "identical", picture_bad);
	zg_game_stop(&plain);
	zg_game_stop(&mirror);
	data_close();
	return state_bad || picture_bad ? 1 : 0;
}
