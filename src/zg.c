#include "zg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data.h"

uint8_t *zg_evd_decode(const uint8_t *in, long len, long *outlen)
{
	if (len < 4) return NULL;
	long want = (long)(uint32_t)zg_int(in, 0) - 1;
	if (want <= 0 || want > (16L << 20)) return NULL;
	uint8_t *out = calloc((size_t)want, 1);
	if (!out) return NULL;
	long at = 0;
	for (long i = 4; i < len && at < want; i++) {
		if (in[i] == 0 && i + 1 < len) at += in[++i];       /* already zero */
		else out[at++] = in[i];
	}
	if (at < want) { free(out); return NULL; }
	*outlen = want;
	return out;
}

/* scene.scn: 32-bit count, then entries of 136 bytes: scene, kind, path[128]. */
enum { IMPORT_PATH = 0x384 };  /* in a kind 5 record: the other file */
enum { RES_IMAGE = 100, RES_MAP = 500, RES_EVENTS = 600, RES_TEXT = 700 };

/* An event of kind 5 stands for events kept in another scene's file: from event
 * id `first` there, `count` records replace this one and those after it (zg.exe
 * 0x40bfc0, whatever the event's state). Stage 2 and the user stage take their
 * drawing events, scripts and animations from stage 1 this way: without it they
 * show nothing. 0 on success. */
static int import_events(ZgScene *s)
{
	uint8_t *src = NULL;
	long src_len = 0;
	char loaded[129] = "";
	int ok = 1;
	for (int i = 0; ok && i < s->total; i++) {
		uint8_t *r = zg_record(s, i);
		if (zg_int(r, R_KIND) != ZG_KIND_IMPORT) continue;
		const int first = zg_int(r, 4), count = zg_int(r, 8);
		char path[129];
		memcpy(path, r + IMPORT_PATH, R_KIND - IMPORT_PATH);   /* 128 bytes */
		path[R_KIND - IMPORT_PATH] = 0;
		for (size_t n = strlen(path); n && path[n - 1] == ' '; n--) path[n - 1] = 0;
		if (strcmp(path, loaded)) {
			long len;
			uint8_t *packed = data_load(path, &len);
			free(src);
			src = packed ? zg_evd_decode(packed, len, &src_len) : NULL;
			free(packed);
			snprintf(loaded, sizeof(loaded), "%s", src ? path : "");
		}
		if (!src || first < 0 || count <= 0 || count > s->total - i
		    || 24 + ((long)first + count) * ZG_RECORD > src_len) {
			fprintf(stderr, "scene %d: event %d cannot take events %d+%d from %s\n",
			        s->id, i, first, count, path);
			ok = 0;
		} else {
			memcpy(r, src + 24 + (long)first * ZG_RECORD, (size_t)count * ZG_RECORD);
		}
	}
	free(src);
	return ok ? 0 : -1;
}

int zg_scene_load(ZgScene *s, int scene_id)
{
	long n;
	uint8_t *scn = data_load("scene.scn", &n);
	memset(s, 0, sizeof(*s));
	s->id = scene_id;
	if (!scn) return -1;
	for (long p = 4; p + 136 <= n; p += 136) {
		if (zg_int(scn + p, 0) != scene_id) continue;
		int kind = zg_int(scn + p, 4);
		char path[129];
		memcpy(path, scn + p + 8, 128);
		path[128] = 0;
		if (kind == RES_IMAGE) {
			if (s->nimages >= ZG_MAX_IMAGES || data_load_image(path, &s->image[s->nimages], 1))
				goto fail;
			s->nimages++;
		} else if (kind == RES_TEXT && !s->text) {
			s->text = data_load(path, &s->text_len);
			/* ".\\STAGE1\\MSG.TXT" -> "stage1" */
			const char *p0 = path[0] == '.' && path[1] == '\\' ? path + 2 : path;
			size_t k = 0;
			while (p0[k] && p0[k] != '\\' && p0[k] != '/' && k < sizeof(s->text_name) - 1) {
				s->text_name[k] = (char)(p0[k] >= 'A' && p0[k] <= 'Z' ? p0[k] + 32 : p0[k]);
				k++;
			}
			s->text_name[k] = 0;
		} else if (kind == RES_MAP) {
			long len;
			uint8_t *file = data_load(path, &len);
			if (!file) goto fail;
			/* the fourth header word is the image (in scene order) with the tiles */
			int art = len >= 32 ? zg_int(file, 12) : -1;
			TileMap *m = malloc(sizeof(*m));
			if (s->nmaps >= ZG_MAX_MAPS || !m || art < 0 || art >= s->nimages
			    || gfx_map_init(m, file, len, &s->image[art])) {
				free(m);
				free(file);
				goto fail;
			}
			s->mapfile[s->nmaps] = file;
			s->map[s->nmaps++] = m;
		} else if (kind == RES_EVENTS && !s->file) {
			long len, outlen;
			uint8_t *evd = data_load(path, &len);
			if (!evd) goto fail;
			s->file = zg_evd_decode(evd, len, &outlen);
			free(evd);
			if (!s->file || outlen < 44) goto fail;
			s->total = zg_int(s->file, 0);
			s->ndraw = zg_int(s->file, 4);
			s->ndata = zg_int(s->file, 8);
			s->nchar = zg_int(s->file, 12);
			s->charstart = zg_int(s->file, 16);
			s->rec = s->file + 24;
			if (s->total <= 0 || 24 + (long)s->total * ZG_RECORD > outlen) goto fail;
			if (import_events(s)) goto fail;
		}
	}
	free(scn);
	return s->file ? 0 : -1;
fail:
	free(scn);
	zg_scene_free(s);
	return -1;
}

void zg_scene_free(ZgScene *s)
{
	for (int i = 0; i < s->nimages; i++) free(s->image[i].px);
	for (int i = 0; i < s->nmaps; i++) {
		free(s->map[i]);
		free(s->mapfile[i]);
	}
	free(s->text);
	free(s->file);
	memset(s, 0, sizeof(*s));
}

void zg_draw_static(const ZgScene *s, Surface *dst, long frame)
{
	gfx_fill(dst, 0, 0, dst->w, dst->h, 0);
	/* drawing events come first and draw in id order, each one layer */
	for (int d = 0; d < s->ndraw && d < s->total; d++) {
		const uint8_t *ev = zg_record(s, d);
		if (zg_int(ev, R_STATE) != ZG_ACTIVE || zg_int(ev, R_KIND) != ZG_KIND_CHARDRAW) continue;
		int layer = zg_int(ev, R_LAYER);
		int ox = (int)zg_float(ev, R_XNPOS), oy = (int)zg_float(ev, R_YNPOS);
		/* within a layer: id order, the highest id in front */
		for (int c = s->charstart; c < s->total; c++) {
			const uint8_t *r = zg_record(s, c);
			if (zg_int(r, R_STATE) != ZG_ACTIVE || zg_int(r, R_KIND) != ZG_KIND_CHAR
			    || zg_int(r, R_LAYER) != layer) continue;
			int fn = zg_int(r, R_DRAWFN), bmp = zg_int(r, R_BMPID);
			if (fn == ZG_DRAW_HALF_A && (frame & 1)) continue;
			if ((fn != ZG_DRAW_LAYER && fn != ZG_DRAW_HALF_A) || bmp < 0 || bmp >= s->nimages) continue;
			gfx_blit(dst, (int)zg_float(r, R_XNPOS) - ox, (int)zg_float(r, R_YNPOS) - oy, &s->image[bmp],
			         zg_int(r, R_SRCX), zg_int(r, R_SRCY), zg_int(r, R_WIDTH), zg_int(r, R_HEIGHT), 1);
		}
	}
}
