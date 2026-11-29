/* Castle of Demon for the SF3500: the original game data run by our rewrite of
 * its engine. 30 pictures a second, two of the game's 1/60 s steps in each.
 * Run from the folder that holds the game archive (as the HCL port does). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PHL.h"
#include "data.h"
#include "engine.h"

#define PICTURE_RATE 30
#define STEPS_PER_PICTURE 2
#define SCENE_TITLE 2

/* Controls follow the HCL port: A jump, B attack, Start/Select menu; in menus
 * B or Start decides. In this game the scripts jump on the original's Z
 * (button 2) and attack on Shift (button 1), which also decides in menus - the
 * reverse of what its readme says. So B is button 1 and A is button 2. */
static unsigned read_keys(int scene)
{
	unsigned k = 0;
	if (btnUp.held) k |= K_UP;
	if (btnDown.held) k |= K_DOWN;
	if (btnLeft.held) k |= K_LEFT;
	if (btnRight.held) k |= K_RIGHT;
	if (btnB.held) k |= K_B1;
	if (btnA.held) k |= K_B2;
	if (scene == SCENE_TITLE) {
		if (btnStart.held) k |= K_B1;
	} else {
		if (btnStart.held || btnSelect.held) k |= K_B3;
	}
	return k;
}

/* Settings live in system.ini beside the game archive, as in the HCL port, and
 * are written with the defaults (English) on the first run. */
static int read_language(void)
{
	char line[128];
	int language = ZG_ENGLISH;
	FILE *f = fopen("system.ini", "r");
	if (f) {
		while (fgets(line, sizeof(line), f))
			if (!strncmp(line, "language=", 9))
				language = !strncmp(line + 9, "japanese", 8) ? ZG_JAPANESE : ZG_ENGLISH;
		fclose(f);
	} else if ((f = fopen("system.ini", "w")) != NULL) {
		fprintf(f, "# language=english or language=japanese\r\nlanguage=english\r\n");
		fclose(f);
	}
	return language;
}

static void log_audio(const ZgGame *g)
{
	for (int i = 0; i < g->naudio; i++)
		if (g->audio[i].kind != AUDIO_SFX)
			fprintf(stderr, "audio (not played yet): %s %d\n",
			        g->audio[i].kind == AUDIO_MUSIC ? "music" : "stop", g->audio[i].id);
}

int main(int argc, char **argv)
{
	static ZgGame game;
	const char *where = argc > 1 ? argv[1] : ".";
	const char *limit = getenv("COD_PICTURES");     /* PC and emulator checks */
	long max_pictures = limit ? atol(limit) : 0;

	setvbuf(stderr, NULL, _IOLBF, 0);
	fprintf(stderr, "Castle of Demon port, work in progress\n");
	if (data_open(where) != 0) {
		fprintf(stderr, "cannot find the game archive in %s\n", where);
		return 2;
	}
	if (PHL_Init() != 0) return 3;
	if (zg_game_start(&game, 1) != 0) return 2;
	/* run from gamedata/: saves stay there, the port's translations are in
	 * ../lang */
	game.save_dir = ".";
	game.lang_dir = getenv("COD_LANG_DIR") ? getenv("COD_LANG_DIR") : "../lang";
	game.language = read_language();
	fprintf(stderr, "settings: language %s\n", game.language == ZG_JAPANESE ? "japanese" : "english");

	Surface screen = { SCREEN_W, SCREEN_H, PHL_Framebuffer() };
	const int64_t period = 1000000000 / PICTURE_RATE;
	int64_t next = PHL_Now(), report = next;
	long pictures = 0, total = 0, late = 0;
	double work_sum = 0, work_max = 0, present_sum = 0;
	unsigned blocked = 0;           /* keys held across a scene change */
	int scene = game.scene.id;

	while (PHL_MainLoop() && !game.quit) {
		PHL_SleepUntil(next);
		const int64_t slot_end = next + period;
		const int64_t t0 = PHL_Now();
		PHL_ScanInput();

		for (int s = 0; s < STEPS_PER_PICTURE && !game.quit; s++) {
			/* a key held while the scene changed counts again only
			 * after it has been let go, so one press never acts twice */
			unsigned k = read_keys(game.scene.id);
			blocked &= k;
			zg_game_step(&game, k & ~blocked, s == STEPS_PER_PICTURE - 1 ? &screen : NULL);
			log_audio(&game);
			if (game.scene.id != scene) {
				scene = game.scene.id;
				blocked = read_keys(scene);
			}
		}
		if (game.quit) break;

		const int64_t t1 = PHL_Now();
		PHL_Present();
		const int64_t t2 = PHL_Now();

		double work = (t1 - t0) / 1e6;
		work_sum += work;
		present_sum += (t2 - t1) / 1e6;
		if (work > work_max) work_max = work;
		if (t2 > slot_end) late++;
		pictures++;
		total++;
		next = slot_end;
		if (PHL_Now() - next > 2 * period) next = PHL_Now();   /* as HCL: drop a large backlog */

		if (t2 - report >= 10000000000LL) {
			fprintf(stderr, "perf: scene %d: %.1f pictures/s, %ld late; game+draw ms avg %.1f max %.1f, "
			        "send ms avg %.1f\n", scene, pictures * 1e9 / (double)(t2 - report), late,
			        work_sum / pictures, work_max, present_sum / pictures);
			report = t2;
			pictures = late = 0;
			work_sum = work_max = present_sum = 0;
		}
		if (max_pictures && total >= max_pictures) break;
	}

	fprintf(stderr, "leaving after %ld pictures%s\n", total, game.quit ? " (Quit chosen)" : "");
	zg_game_stop(&game);
	PHL_Deinit();
	data_close();
	return 0;
}
