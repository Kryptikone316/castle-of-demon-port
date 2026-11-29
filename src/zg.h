/* ZG-Engine data: scene list, event records and images.
 *
 * A scene's events are fixed records of 1032 bytes. The original engine uses
 * the record itself as the running object, so the offsets below are both the
 * file layout and the object layout. They come from zg.exe's functions for the
 * script variables (names as in nemoj's ZGE). Notes/FINDINGS.md has more. */
#ifndef ZG_H
#define ZG_H

#include <stdint.h>
#include "gfx.h"

#define ZG_RECORD 1032
#define ZG_MAX_IMAGES 32
#define ZG_MAX_MAPS 4
#define ZG_MAX_DRAWS 256        /* drawing events a scene may have */

/* byte offsets in a record (all 32-bit little-endian) */
enum {
	R_STATE = 0x000,        /* cNowSt: see ZG_ACTIVE ... */
	R_INITX = 0x004, R_INITY = 0x008, R_INITZ = 0x00c,
	R_MANGLE = 0x018, R_MSPEED = 0x01c,   /* cMAngle, cMSpeed (float) */
	R_LAYER = 0x024,        /* dLayer */
	R_XPOS = 0x048, R_YPOS = 0x04c,         /* cXpos/cYpos, float */
	R_XNPOS = 0x054, R_YNPOS = 0x058,       /* cXnpos/cYnpos, float */
	R_SXSIZ = 0x060, R_SYSIZ = 0x064,       /* dSXsiz/dSYsiz */
	R_SRCX = 0x068, R_SRCY = 0x06c, R_SRCX2 = 0x070, R_SRCY2 = 0x074,  /* picture in its image */
	R_NOWANM = 0x07c, R_ANIMSP = 0x084,
	R_BLEND = 0x0b8, R_ZOOM = 0x0bc,
	R_DRAWFN = 0x0c0,       /* dDrawFn: see ZG_DRAW_... */
	R_BMPID = 0x0c4,        /* dBMPID: n-th image of the scene, from 0 */
	R_WIDTH = 0x0cc, R_HEIGHT = 0x0d0,
	R_ACTION = 0x0d4,       /* what the event does each frame */
	R_XADD = 0x0d8, R_YADD = 0x0dc,         /* float */
	R_CENTX = 0x3dc, R_CENTY = 0x3e0,
	R_KIND = 0x404,         /* see ZG_KIND_... */
	R_PARENT = 0x014, R_ACTEVT = 0x02c, R_DATACP = 0x040,
	R_LASTANM = 0x044,      /* the pattern the animation last stepped */
	R_ZPOS = 0x050, R_ZNPOS = 0x05c,
	R_ANIMID = 0x078,       /* the animation data event */
	R_NOWFRM = 0x080,
	R_GAPSZ = 0x0b4,
	R_PERROW = 0x0c8,       /* animation frames per row of the image */
	R_ZADD = 0x0e0, R_F = 0x0ec,
	R_SCRIPTID = 0x11c, R_PC = 0x120, R_RETVAL = 0x124, R_ANMCNT = 0x12c,
	R_HITEVT = 0x130, R_SCRCNT = 0x144, R_NOWFLG = 0x148,
	R_B = 0x14c, R_I = 0x24c, R_L = 0x34c,
	R_PARTICLE_RESET = 0x154,       /* particle events only */
	R_DRAWX1 = 0x3e4, R_DRAWY1 = 0x3e8, R_DRAWX2 = 0x3ec, R_DRAWY2 = 0x3f0,
	R_XADDCP = 0x3f4, R_YADDCP = 0x3f8, R_XDWPOS = 0x3fc, R_YDWPOS = 0x400
};

enum { ZG_DEAD = 100, ZG_DATA = 200, ZG_SLEEP = 300, ZG_ACTIVE = 400 };
enum { ZG_KIND_CHAR = 1, ZG_KIND_IMPORT = 5, ZG_KIND_CHARDRAW = 11, ZG_KIND_MAPDRAW = 12, ZG_KIND_PARTICLEDRAW = 15 };
/* the drawing methods the characters of this game use */
enum { ZG_DRAW_LAYER = 0, ZG_DRAW_WAVE = 8, ZG_DRAW_RANDOM = 12, ZG_DRAW_HALF_A = 14,
       ZG_DRAW_NUMBER = 22, ZG_DRAW_NONE = 40 };

typedef struct {
	int id;
	int total, ndraw, ndata, nchar, charstart;   /* from the file header */
	uint8_t *file;                               /* decoded .evd */
	uint8_t *rec;                                /* first record */
	int nimages;
	Surface image[ZG_MAX_IMAGES];
	int nmaps;
	uint8_t *mapfile[ZG_MAX_MAPS];  /* tiles can be changed while playing */
	TileMap *map[ZG_MAX_MAPS];
	uint8_t *text;                  /* the scene's message file (cp932) */
	long text_len;
	char text_name[32];             /* its folder, lower case: "stage1" */
} ZgScene;

static inline int32_t zg_int(const uint8_t *r, int off)
{
	const uint8_t *p = r + off;
	return (int32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24));
}
static inline float zg_float(const uint8_t *r, int off)
{
	union { uint32_t u; float f; } v;
	v.u = (uint32_t)zg_int(r, off);
	return v.f;
}
static inline uint8_t *zg_record(const ZgScene *s, int id) { return s->rec + (long)id * ZG_RECORD; }

/* .evd: 32-bit size + 1, then bytes where "00 n" stands for n zero bytes. */
uint8_t *zg_evd_decode(const uint8_t *in, long len, long *outlen);

int  zg_scene_load(ZgScene *s, int scene_id);
void zg_scene_free(ZgScene *s);

/* Draw the scene's drawing events as the records stand now. `frame` selects the
 * frames on which "every other frame" characters show. So far: character
 * drawing events, normal and every-other-frame pictures only. */
void zg_draw_static(const ZgScene *s, Surface *dst, long frame);

#endif
