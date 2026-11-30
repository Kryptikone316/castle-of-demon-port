/* Castle of Demon for the SF3500: the original game data run by our rewrite of
 * its engine. 30 pictures a second, two of the game's 1/60 s steps in each.
 * Run from the folder that holds the game archive (as the HCL port does). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "PHL.h"
#include "data.h"
#include "engine.h"
#include "menu.h"
#include "languages.h"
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

/* English and Japanese keep their first names in the file; the others go by
 * their codes (languages.h) */
static const char *language_word(int language)
{
	return language == ZG_ENGLISH ? "english" : language == ZG_JAPANESE ? "japanese"
	       : zg_languages[language].code;
}

/* `line` is what follows "language="; anything unknown is English */
static int language_named(const char *line)
{
	const size_t n = strcspn(line, "\r\n \t");
	for (int i = 0; i < ZG_LANGUAGES; i++) {
		const char *name = language_word(i), *code = zg_languages[i].code;
		if ((n == strlen(name) && !memcmp(line, name, n)) || (n == strlen(code) && !memcmp(line, code, n)))
			return i;
	}
	return ZG_ENGLISH;
}

/* replaced whole, so it is never left half written */
static void write_settings(Settings set)
{
	FILE *f = fopen("system.ini.new", "w");
	if (!f) return;
	fputs("# language=english, japanese", f);
	for (int i = ZG_JAPANESE + 1; i < ZG_LANGUAGES; i++) fprintf(f, ", %s", zg_languages[i].code);
	fprintf(f, "\r\nlanguage=%s\r\n# music volume, 0 to 100\r\nmusic=%d\r\n",
	        language_word(set.language), set.music);
	if (fclose(f) != 0 || rename("system.ini.new", "system.ini") != 0)
		fprintf(stderr, "settings: could not write system.ini\n");
}

static Settings read_settings(void)
{
	char line[128];
	Settings set = { ZG_ENGLISH, 100 };
	FILE *f = fopen("system.ini", "r");
	if (f) {
		while (fgets(line, sizeof(line), f)) {
			if (!strncmp(line, "language=", 9))
				set.language = language_named(line + 9);
			else if (!strncmp(line, "music=", 6))
				set.music = atoi(line + 6);
		}
		fclose(f);
		if (set.music < 0) set.music = 0;
		if (set.music > 100) set.music = 100;
	} else {
		write_settings(set);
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
	/* [0] pictures on time, [1] late ones: milliseconds added up */
	struct { long n; double first, second, send, waiting; } part[2];
	long late_start;        /* late ones that already started late */
} Perf;

/* one picture's times, in nanoseconds */
typedef struct { int64_t start_delay, first, second, send, waiting; } Times;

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
	/* how late pictures differ from the others: which part took longer, and
	 * how long the game's thread stood waiting while it had work to do */
	if (p->part[1].n && p->part[0].n) {
		const double a = (double)p->part[1].n, b = (double)p->part[0].n;
		fprintf(stderr, "late: %ld, %ld of them already started over 3 ms late; ms late/on time: "
		        "first step %.1f/%.1f, second step with drawing %.1f/%.1f, send %.1f/%.1f, "
		        "kept waiting during the steps %.1f/%.1f\n",
		        p->part[1].n, p->late_start,
		        p->part[1].first / a, p->part[0].first / b, p->part[1].second / a, p->part[0].second / b,
		        p->part[1].send / a, p->part[0].send / b, p->part[1].waiting / a, p->part[0].waiting / b);
	}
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
	        language_word(game.language), settings.music);

	int sound = sound_open() == 0;
	if (sound) {
		sound_set_music_level(settings.music);
		if (PHL_AudioStart(sound_mix) != 0) sound = 0;
	}
	if (!sound) fprintf(stderr, "sound: none\n");
	static PortMenu menu;
	menu_init(&menu, settings.music);
	/* the port's own stages, offered under User Stage: stage 1 mirrored, and
	 * the extra level when its recipe is there (beside the translations) */
	menu.mirror = 1;
	const char *recipe = getenv("COD_LEVEL_FILE") ? getenv("COD_LEVEL_FILE") : "../levels/reimagined.lvl";
	if (access(recipe, R_OK) == 0) menu.level = recipe;
	else fprintf(stderr, "no extra level at %s: not offered\n", recipe);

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
		const int64_t t0 = PHL_Now(), cpu0 = PHL_ThreadCpu();
		Times times = { t0 - next, 0, 0, 0, 0 };
		int64_t half = t0;
		PHL_ScanInput();
		if (!PHL_MainLoop()) break;
		int loaded = 0;

		for (int s = 0; s < STEPS_PER_PICTURE && !game.quit; s++) {
			/* a key held while the scene changed counts again only
			 * after it has been let go, so one press never acts twice */
			unsigned k = read_keys(game.scene.id);
			blocked &= k;
			unsigned for_game;
			const int was_open = menu.open;
			const int frozen = menu_step(&menu, &game, k & ~blocked, &for_game);
			if (sound && menu.sound >= 0) {
				const AudioEvent click = { AUDIO_SFX, menu.sound, 0, game.scene.id };
				sound_event(&click);
			}
			if (menu.changed && sound) sound_set_music_level(menu.music);
			if (menu.changed && was_open && !menu.open) {   /* saved on leaving */
				const Settings now = { game.language, menu.music };
				write_settings(now);
				fprintf(stderr, "settings: language %s, music %d%%\n",
				        language_word(now.language), now.music);
				menu.changed = 0;
			}
			if (frozen) continue;
			const long loads = game.loads;
			zg_game_step(&game, for_game, s == STEPS_PER_PICTURE - 1 ? &screen : NULL);
			if (game.loads != loads) loaded = 1;    /* the same scene again, too */
			if (sound)
				for (int i = 0; i < game.naudio; i++) sound_event(&game.audio[i]);
			if (game.scene.id != scene) {
				scene = game.scene.id;
				blocked = read_keys(scene);
			}
			if (s == 0) half = PHL_Now();
		}
		if (game.quit) break;
		menu_draw(&menu, &game, &screen);

		const int64_t t1 = PHL_Now(), cpu1 = PHL_ThreadCpu();
		PHL_Present();
		const int64_t t2 = PHL_Now();
		times.first = half - t0;
		times.second = t1 - half;
		times.send = t2 - t1;
		times.waiting = (t1 - t0) - (cpu1 - cpu0);

		const double work = (t1 - t0) / 1e6;
		const int particles = zg_particles_total(&game);
		if (loaded) {
			fprintf(stderr, "perf: the picture that loaded scene %d took %.0f ms\n", scene, work);
		} else {
			perf.work_sum += work;
			perf.send_sum += (t2 - t1) / 1e6;
			if (work > perf.work_max) { perf.work_max = work; perf.particles_at_max = particles; }
			if (particles > perf.particles_most) perf.particles_most = particles;
			const int is_late = t2 > slot_end;
			if (is_late) {
				perf.late++;
				if (times.start_delay > 3000000) perf.late_start++;
			}
			perf.part[is_late].n++;
			perf.part[is_late].first += times.first / 1e6;
			perf.part[is_late].second += times.second / 1e6;
			perf.part[is_late].send += times.send / 1e6;
			perf.part[is_late].waiting += times.waiting / 1e6;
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
	/* said step by step, so a hang on the way out shows where it was */
	fprintf(stderr, "leaving: stopping the sound\n");
	PHL_AudioStop();
	sound_close();
	fprintf(stderr, "leaving: finishing saves, freeing the game\n");
	zg_game_stop(&game);
	fprintf(stderr, "leaving: closing the display\n");
	PHL_Deinit();
	data_close();
	fprintf(stderr, "leaving: done\n");
	return 0;
}
