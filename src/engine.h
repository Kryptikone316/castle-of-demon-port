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

typedef struct { int kind, id, loop; } AudioEvent;
enum { AUDIO_MUSIC, AUDIO_SFX, AUDIO_STOP_MUSIC };

typedef struct {
	ZgScene scene;
	int32_t (*obj)[ZG_WORDS];       /* the records: the running objects */
	int32_t global[100];            /* g0..g99, kept across scenes */
	unsigned keys;                  /* held now (K_...) */
	unsigned key_mask_seen;         /* what key_input_chk last saw */
	int current;                    /* event being processed (cEvtID) */
	int next_scene;                 /* 0: none pending */
	int quit;
	long steps;                     /* 1/60 s since start */
	uint32_t rng;
	/* sounds the scripts asked for since the platform last looked */
	AudioEvent audio[32];
	int naudio;
	uint8_t seen_unknown[256];      /* opcodes already reported as missing */
} ZgGame;

int  zg_game_start(ZgGame *g, int scene_id);
void zg_game_stop(ZgGame *g);

/* One 1/60 s step, as one frame of the original: characters act, then the
 * drawing events act, commit positions and (if dst is not NULL) draw. */
void zg_game_step(ZgGame *g, unsigned keys, Surface *dst);

/* engine internals shared with vm.c */
float zg_var_get(ZgGame *g, int obj, int var);
void  zg_var_set(ZgGame *g, int obj, int var, float v);
void  zg_run_script(ZgGame *g, int obj, int script);
void  zg_init_pos(ZgGame *g, int obj);
int   zg_animate(ZgGame *g, int obj);
void  zg_move_by_add(ZgGame *g, int obj);
/* frame number, then source rectangle, of animation frame `frame` */
void  zg_show_frame(ZgGame *g, int obj, int frame);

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
