/* The running game: ZG-Engine's frame loop and script commands, rewritten from
 * the behaviour of zg.exe 1.6.3. Platform independent. */
#ifndef ENGINE_H
#define ENGINE_H

#include <stdint.h>
#include "gfx.h"
#include "zg.h"

#define ZG_WORDS (ZG_RECORD / 4)
#define ZG_SCRIPT_LINES 50

/* The keys the scripts can ask about (also the bits of key_input_chk). */
enum {
	K_UP = 1, K_RIGHT = 2, K_DOWN = 4, K_LEFT = 8,
	K_B1 = 16,      /* Shift / button 1: attack, and "decide" in menus */
	K_B2 = 32,      /* Z / button 2: jump */
	K_B3 = 64,      /* X / button 3: pause */
	K_B4 = 128      /* C / button 4 */
};

/* a sound request: id is the place in that scene's list of effects or music;
 * for AUDIO_VOLUME, loop holds the new music volume (0..10000) */
typedef struct { int kind, id, loop, scene; } AudioEvent;
/* what the signs and the port's menus can be read in; see languages.h */
enum {
	ZG_ENGLISH, ZG_JAPANESE, ZG_GERMAN, ZG_SPANISH, ZG_FRENCH, ZG_ITALIAN, ZG_POLISH,
	ZG_PORTUGUESE, ZG_RUSSIAN, ZG_TURKISH, ZG_CHINESE, ZG_LANGUAGES
};
#define ZG_TEXT_MAX 4096

/* the sign message being shown, and the msg_* settings */
typedef struct {
	int open, id, obj, text_scene, pos, length, new_page;
	int x, y, line;                 /* pen, and tallest character on the line */
	int size, big, small, now;      /* pixel sizes; now: the one in use */
	int per_frame, spacing, background, shadow;
	uint16_t colour, shade;
	uint16_t text[ZG_TEXT_MAX];     /* the scene's messages, as Unicode */
} ZgMessage;
enum { AUDIO_MUSIC, AUDIO_SFX, AUDIO_STOP_MUSIC, AUDIO_VOLUME };

#define ZG_SHUT_W 200
#define ZG_SHUT_H 150

typedef struct {
	ZgScene scene;
	int32_t (*obj)[ZG_WORDS];       /* the records: the running objects */
	int32_t global[100];            /* g0..g99, kept across scenes */
	unsigned keys;                  /* held now (K_...) */
	unsigned key_mask_seen;         /* what key_input_chk last saw */
	int current;                    /* event being processed (cEvtID) */
	int next_scene;                 /* 0: none pending */
	int save_slot, load_slot;       /* slot + 1, done after the frame; 0: none */
	int music;                      /* music playing, -1: none (kept in saves) */
	int fade;                       /* sScrOut: -31 black .. 31 white over the
	                                 * finished picture; carries across scenes */
	int language;                   /* ZG_ENGLISH, ZG_JAPANESE... */
	const char *lang_dir;           /* where the port's translations are */
	const char *save_dir;           /* NULL: the current folder */
	const char *level;              /* a recipe (level.c) that rebuilds stage 1,
	                                 * or NULL; set again after zg_game_start */
	int mirror;                     /* stage 1 seen in a mirror, left for right;
	                                 * set like level */
	int hide_text;                  /* for tools: do not draw stage 1's layer of
	                                 * words and numbers (it still runs) */
	/* A rebuilt level's border squares that are no way into another area: set
	 * by level.c. Anything that feels for solid ground feels it there; the
	 * camera, which feels for the border tile itself, goes on as before. */
	int shut_on;
	unsigned char shut[ZG_SHUT_W * ZG_SHUT_H];
	ZgMessage msg;
	int quit;
	long loads;                     /* scenes loaded, saves included */
	long steps;                     /* 1/60 s since start */
	uint32_t rng;
	uint32_t fx_rng;                /* for looks only: may differ with frame skipping */
	struct ZgParticle *particles[ZG_MAX_DRAWS];     /* by drawing event */
	/* sounds the scripts asked for since the platform last looked */
	AudioEvent audio[64];
	int naudio;
	uint8_t seen_unknown[256];      /* opcodes already reported as missing */
} ZgGame;

int  zg_game_start(ZgGame *g, int scene_id);
void zg_game_stop(ZgGame *g);

/* One 1/60 s step, as one frame of the original: characters act, then the
 * drawing events act, commit positions and (if dst is not NULL) draw. */
void zg_game_step(ZgGame *g, unsigned keys, Surface *dst);

/* save.c */
int  zg_save(ZgGame *g, int slot);
int  zg_load(ZgGame *g, int slot);
void zg_save_wait(void);                /* until a save is on the card */
int  zg_save_exists(const ZgGame *g, int slot);
int  zg_change_scene(ZgGame *g, int scene_id);
/* Stage 1 is being played as its mirror image. */
int  zg_mirrored(const ZgGame *g);
/* Turns round the few pictures with lettering on them, in the loaded stage, so
 * that they read rightly once the whole view is turned (done on loading). */
void zg_mirror_lettering(ZgGame *g);
void zg_audio(ZgGame *g, int kind, int id, int loop);

/* message.c */
/* UTF-8 in the baked font (sizes 10, 16 and 30), for the port's own menus */
int  zg_text_width(int pixels, const char *text);
/* which language's shapes to draw characters in (they differ for Chinese) */
void zg_text_language(int language);
void zg_text(Surface *dst, int x, int y, int pixels, uint16_t colour, const char *text);
void zg_msg_setting(ZgGame *g, int op, int a, int b, int c);
void zg_msg_show(ZgGame *g, int obj, int id, int state_var);

/* engine internals shared with vm.c */
float zg_var_get(ZgGame *g, int obj, int var);
void  zg_var_set(ZgGame *g, int obj, int var, float v);
void  zg_run_script(ZgGame *g, int obj, int script);
void  zg_init_pos(ZgGame *g, int obj);
int   zg_animate(ZgGame *g, int obj);
void  zg_move_by_add(ZgGame *g, int obj);
/* frame number, then source rectangle, of animation frame `frame` */
void  zg_show_frame(ZgGame *g, int obj, int frame);

/* a number from lo to hi, from the original's random numbers */
float zg_random_between(ZgGame *g, float lo, float hi);
void  zg_draw_char(ZgGame *g, int obj, Surface *dst);

/* level.c */
int zg_level_apply(ZgGame *g);

/* particle.c */
int  zg_particles_total(const ZgGame *g);       /* alive now, in all events */
void zg_particles_start(ZgGame *g);
void zg_particles_stop(ZgGame *g);
int  zg_particles_spawn(ZgGame *g, int ev);
void zg_particles_emit(ZgGame *g, int self, int ev, int count, float x, float y, const int *dir);
int  zg_particles_live(const ZgGame *g, int ev);
void zg_particles_step(ZgGame *g, int ev, Surface *dst);
void zg_particles_hit(ZgGame *g, int self, int ev, int reach, int rate, int erase);

/* collision.c: the commands that test against objects and maps */
void  zg_hit_rects(ZgGame *g, int self, int first, int last);
int   zg_hit_rects_solid(ZgGame *g, int self, int first, int last, int mask);
int   zg_map_hit(ZgGame *g, int self, int mapevent, int first_chip, int last_chip);
int   zg_map_slope(ZgGame *g, int self, int mapevent, int chip, float n, int a);
void  zg_wake_by_map(ZgGame *g, int self, int mapevent, int range, int outside, int sides);
void  zg_sleep_by_map(ZgGame *g, int self, int mapevent, int reset, int range, int sides);
TileMap *zg_event_map(ZgGame *g, int mapevent);

static inline int32_t zg_geti(const ZgGame *g, int obj, int off) { return g->obj[obj][off / 4]; }
static inline void zg_seti(ZgGame *g, int obj, int off, int32_t v) { g->obj[obj][off / 4] = v; }
static inline float zg_getf(const ZgGame *g, int obj, int off)
{
	union { int32_t i; float f; } u;
	u.i = g->obj[obj][off / 4];
	return u.f;
}
static inline void zg_setf(ZgGame *g, int obj, int off, float f)
{
	union { int32_t i; float f; } u;
	u.f = f;
	g->obj[obj][off / 4] = u.i;
}

#endif
