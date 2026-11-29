/* Castle of Demon for the SF3500: the original game data run by our rewrite of
 * its engine. 30 pictures a second, two of the game's 1/60 s steps in each.
 * Run from the folder that holds the game archive (as the HCL port does). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "PHL.h"
#include "data.h"
#include "engine.h"
#include "sound.h"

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
 * are written with the defaults (English, music 100%) on the first run. */
typedef struct { int language, music; } Settings;

static Settings read_settings(void)
{
	char line[128];
	Settings set = { ZG_ENGLISH, 100 };
	FILE *f = fopen("system.ini", "r");
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			if (!strncmp(line, "language=", 9))
				set.language = !strncmp(line + 9, "japanese", 8) ? ZG_JAPANESE : ZG_ENGLISH;
			else if (!strncmp(line, "music=", 6))
				set.music = atoi(line + 6);
		}
		fclose(f);
		if (set.music < 0) set.music = 0;
		if (set.music > 100) set.music = 100;
	} else if ((f = fopen("system.ini", "w")) != NULL) {
		fprintf(f, "# language=english or language=japanese\r\nlanguage=english\r\n"
		        "# music volume, 0 to 100\r\nmusic=100\r\n");
		fclose(f);
	}
	return set;
}

/* What the log says every ten seconds, for judging speed on the handheld.
 * Pictures in which a scene was loaded are left out and reported on their own. */
typedef struct {
	int64_t since, cpu_since, mix_since;
	long pictures, late;
	double work_sum, work_max, send_sum;
	int particles_most, particles_at_max;
	unsigned underruns_since, dropped_since;
} Perf;

static void perf_reset(Perf *p, int64_t now)
{
	PhlAudioStats a;
	PHL_AudioStats(&a);
	memset(p, 0, sizeof(*p));
	p->since = now;
	p->cpu_since = PHL_ProcessCpu();
	p->mix_since = a.mix_cpu_ns;
	p->underruns_since = a.underruns;
	p->dropped_since = a.dropped;
}

static void perf_report(Perf *p, int scene, int64_t now)
{
	const double wall = (double)(now - p->since);
	PhlAudioStats a;
	PHL_AudioStats(&a);
	int voices;
	long clipped;
	sound_stats(&voices, &clipped);
	if (p->pictures)
		fprintf(stderr, "perf: scene %d: %.1f pictures/s, %ld late; game+draw ms avg %.1f max %.1f, "
		        "send ms avg %.1f; processor %.0f%%; particles most %d (%d in the slowest); "
		        "sound: mixing %.1f%%, ran dry %u, dropped %u, effects at once %d, clipped %ld\n",
		        scene, p->pictures * 1e9 / wall, p->late, p->work_sum / p->pictures, p->work_max,
		        p->send_sum / p->pictures, (PHL_ProcessCpu() - p->cpu_since) * 100.0 / wall,
		        p->particles_most, p->particles_at_max, (a.mix_cpu_ns - p->mix_since) * 100.0 / wall,
		        a.underruns - p->underruns_since, a.dropped - p->dropped_since, voices, clipped);
	perf_reset(p, now);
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
	const Settings settings = read_settings();
	game.language = settings.language;
	fprintf(stderr, "settings: language %s, music %d%%\n",
	        game.language == ZG_JAPANESE ? "japanese" : "english", settings.music);

	int sound = sound_open() == 0;
	if (sound) {
		sound_set_music_level(settings.music);
		if (PHL_AudioStart(sound_mix) != 0) sound = 0;
	}
	if (!sound) fprintf(stderr, "sound: none\n");

	Surface screen = { SCREEN_W, SCREEN_H, PHL_Framebuffer() };
	const int64_t period = 1000000000 / PICTURE_RATE;
	int64_t next = PHL_Now();
	long total = 0;
	Perf perf;
	perf_reset(&perf, next);
	unsigned blocked = 0;           /* keys held across a scene change */
	int scene = game.scene.id;

	while (PHL_MainLoop() && !game.quit) {
		PHL_SleepUntil(next);
		const int64_t slot_end = next + period;
		const int64_t t0 = PHL_Now();
		PHL_ScanInput();
		int loaded = 0;

		for (int s = 0; s < STEPS_PER_PICTURE && !game.quit; s++) {
			/* a key held while the scene changed counts again only
			 * after it has been let go, so one press never acts twice */
			unsigned k = read_keys(game.scene.id);
			blocked &= k;
			zg_game_step(&game, k & ~blocked, s == STEPS_PER_PICTURE - 1 ? &screen : NULL);
			if (sound)
				for (int i = 0; i < game.naudio; i++) sound_event(&game.audio[i]);
			if (game.scene.id != scene) {
				scene = game.scene.id;
				loaded = 1;
				blocked = read_keys(scene);
			}
		}
		if (game.quit) break;

		const int64_t t1 = PHL_Now();
		PHL_Present();
		const int64_t t2 = PHL_Now();

		const double work = (t1 - t0) / 1e6;
		const int particles = zg_particles_total(&game);
		if (loaded) {
			fprintf(stderr, "perf: the picture that loaded scene %d took %.0f ms\n", scene, work);
		} else {
			perf.work_sum += work;
			perf.send_sum += (t2 - t1) / 1e6;
			if (work > perf.work_max) { perf.work_max = work; perf.particles_at_max = particles; }
			if (particles > perf.particles_most) perf.particles_most = particles;
			if (t2 > slot_end) perf.late++;
			perf.pictures++;
		}
		total++;
		next = slot_end;
		if (PHL_Now() - next > 2 * period) next = PHL_Now();   /* as HCL: drop a large backlog */

		if (t2 - perf.since >= 10000000000LL) perf_report(&perf, scene, t2);
		if (max_pictures && total >= max_pictures) break;
	}

	perf_report(&perf, scene, PHL_Now());  /* the last, shorter stretch */
	fprintf(stderr, "leaving after %ld pictures%s\n", total, game.quit ? " (Quit chosen)" : "");
	PHL_AudioStop();
	sound_close();
	zg_game_stop(&game);
	PHL_Deinit();
	data_close();
	return 0;
}
