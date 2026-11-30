#include "gfx.h"

#include <string.h>

#include "third_party/font8x8_basic.h"

void gfx_fill(Surface *dst, int x, int y, int w, int h, uint16_t colour)
{
	if (x < 0) { w += x; x = 0; }
	if (y < 0) { h += y; y = 0; }
	if (x + w > dst->w) w = dst->w - x;
	if (y + h > dst->h) h = dst->h - y;
	for (int j = 0; j < h; j++) {
		uint16_t *d = dst->px + (size_t)(y + j) * dst->w + x;
		for (int i = 0; i < w; i++) d[i] = colour;
	}
}

void gfx_blit(Surface *dst, int dx, int dy, const Surface *src, int sx, int sy, int w, int h, int keyed)
{
	if (sx < 0) { w += sx; dx -= sx; sx = 0; }
	if (sy < 0) { h += sy; dy -= sy; sy = 0; }
	if (sx + w > src->w) w = src->w - sx;
	if (sy + h > src->h) h = src->h - sy;
	if (dx < 0) { w += dx; sx -= dx; dx = 0; }
	if (dy < 0) { h += dy; sy -= dy; dy = 0; }
	if (dx + w > dst->w) w = dst->w - dx;
	if (dy + h > dst->h) h = dst->h - dy;
	if (w <= 0 || h <= 0) return;
	for (int j = 0; j < h; j++) {
		const uint16_t *s = src->px + (size_t)(sy + j) * src->w + sx;
		uint16_t *d = dst->px + (size_t)(dy + j) * dst->w + dx;
		if (!keyed) {
			memcpy(d, s, (size_t)w * 2);
		} else {
			for (int i = 0; i < w; i++)
				if (s[i] != GFX_KEY) d[i] = s[i];
		}
	}
}

void gfx_text(Surface *dst, int x, int y, int scale, uint16_t colour, const char *text)
{
	for (; *text; text++, x += 8 * scale) {
		const unsigned char *g = font8x8_basic[(unsigned char)*text & 127];
		for (int r = 0; r < 8; r++)
			for (int c = 0; c < 8; c++)
				if (g[r] & (1 << c))
					gfx_fill(dst, x + c * scale, y + r * scale, scale, scale, colour);
	}
}

static uint32_t le32(const uint8_t *p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* As zg.exe does it (0x42ebd0): in five bits a colour, the level is added and
 * stops at 31, or taken away and stops at 0; 31 is plain white or black. */
/* two 16-bit pixels at a time, which swapped as one word also change places */
typedef uint32_t __attribute__((may_alias)) pair_t;

void gfx_mirror(Surface *s, int x, int y, int w, int h)
{
	for (int j = 0; j < h; j++) {
		uint16_t *l = s->px + (size_t)(y + j) * s->w + x, *r = l + w;
		if (!(((uintptr_t)l | (uintptr_t)r) & 3)) {
			for (; r - l >= 4; l += 2) {
				r -= 2;
				const uint32_t a = *(pair_t *)l, b = *(pair_t *)r;
				*(pair_t *)l = (b >> 16) | (b << 16);
				*(pair_t *)r = (a >> 16) | (a << 16);
			}
		}
		while (r - l >= 2) {
			const uint16_t a = *l;
			*l++ = *--r;
			*r = a;
		}
	}
}

void gfx_fade(Surface *dst, int level)
{
	if (level > 31) level = 31;
	if (level < -31) level = -31;
	if (!level) return;
	uint16_t red[32], green[64], blue[32];
	for (int c = 0; c < 32; c++) {
		int v = c + level;
		v = v < 0 ? 0 : v > 31 ? 31 : v;
		red[c] = (uint16_t)(v << 11);
		green[2 * c] = green[2 * c + 1] = (uint16_t)(v << 6);
		blue[c] = (uint16_t)v;
	}
	const size_t n = (size_t)dst->w * dst->h;
	for (size_t i = 0; i < n; i++) {
		const uint16_t p = dst->px[i];
		dst->px[i] = red[p >> 11] | green[(p >> 5) & 63] | blue[p & 31];
	}
}

int gfx_map_init(TileMap *m, const uint8_t *file, long size, const Surface *art)
{
	if (size < 32) return -1;
	m->w = (int)le32(file);
	m->h = (int)le32(file + 4);
	m->tile = (int)le32(file + 8);
	if (m->tile != 32 || m->w <= 0 || m->h <= 0 || 32 + (long)m->w * m->h > size) return -1;
	if (art->w < 512 || art->h < 512) return -1;
	m->cells = file + 32;
	for (int n = 0; n < 256; n++) {
		Tile *t = &m->tiles[n];
		int solid = 0;
		for (int r = 0; r < 32; r++) {
			const uint16_t *s = art->px + (size_t)((n / 16) * 32 + r) * art->w + (n % 16) * 32;
			int runs = 0;
			t->row[r] = s;
			for (int c = 0; c < 32; ) {
				if (s[c] == GFX_KEY) { c++; continue; }
				int start = c;
				while (c < 32 && s[c] != GFX_KEY) c++;
				t->run[r][runs][0] = (uint8_t)start;
				t->run[r][runs][1] = (uint8_t)(c - start);
				runs++;
				solid += c - start;
			}
			t->nruns[r] = (uint8_t)runs;
		}
		t->kind = solid == 0 ? TILE_EMPTY : solid == 32 * 32 ? TILE_OPAQUE : TILE_MIXED;
	}
	/* Tile 0 is the transparent chip by definition (ZGE manual, chapter 6). */
	m->tiles[0].kind = TILE_EMPTY;
	return 0;
}

static inline int cell(const TileMap *m, int tx, int ty)
{
	if (tx < 0 || ty < 0 || tx >= m->w || ty >= m->h) return 0;
	return m->cells[(size_t)ty * m->w + tx];
}

void gfx_scene_simple(Surface *dst, const Surface *back, const TileMap *m, int camx, int camy)
{
	gfx_blit(dst, 0, 0, back, 0, 0, back->w, back->h, 0);
	for (int ty = camy >> 5; ty * 32 < camy + dst->h; ty++)
		for (int tx = camx >> 5; tx * 32 < camx + dst->w; tx++) {
			int n = cell(m, tx, ty);
			if (m->tiles[n].kind == TILE_EMPTY) continue;
			Surface tile = { 32, 32, (uint16_t *)0 };
			int dx = tx * 32 - camx, dy = ty * 32 - camy;
			for (int r = 0; r < 32; r++) {
				if (dy + r < 0 || dy + r >= dst->h) continue;
				tile.h = 1;
				tile.px = (uint16_t *)m->tiles[n].row[r];
				gfx_blit(dst, dx, dy + r, &tile, 0, 0, 32, 1, 1);
			}
		}
}

void gfx_map_draw(Surface *dst, const TileMap *m, int camx, int camy)
{
	for (int ty = camy >> 5; ty * 32 < camy + dst->h; ty++) {
		const int top = ty * 32 - camy;
		const int r0 = top < 0 ? -top : 0, r1 = top + 32 > dst->h ? dst->h - top : 32;
		for (int tx = camx >> 5; tx * 32 < camx + dst->w; tx++) {
			const Tile *t = &m->tiles[cell(m, tx, ty)];
			if (t->kind == TILE_EMPTY) continue;
			const int left = tx * 32 - camx;
			const int c0 = left < 0 ? -left : 0, c1 = left + 32 > dst->w ? dst->w - left : 32;
			for (int r = r0; r < r1; r++) {
				uint16_t *d = dst->px + (size_t)(top + r) * dst->w + left;
				if (t->kind == TILE_OPAQUE) {
					memcpy(d + c0, t->row[r] + c0, (size_t)(c1 - c0) * 2);
					continue;
				}
				for (int k = 0; k < t->nruns[r]; k++) {
					int s = t->run[r][k][0], e = s + t->run[r][k][1];
					if (s < c0) s = c0;
					if (e > c1) e = c1;
					if (e > s) memcpy(d + s, t->row[r] + s, (size_t)(e - s) * 2);
				}
			}
		}
	}
}

/* Copy n pixels. Both pointers are only 2-byte aligned. */
static inline void copy16(uint16_t *d, const uint16_t *s, int n)
{
	memcpy(d, s, (size_t)n * 2);
}

void gfx_scene_fast(Surface *dst, const Surface *back, const TileMap *m, int camx, int camy)
{
	const int first = camx >> 5, shift = camx & 31;
	const int cols = (dst->w + shift + 31) >> 5;
	for (int y = 0; y < dst->h; y++) {
		uint16_t *d = dst->px + (size_t)y * dst->w;
		const uint16_t *b = back->px + (size_t)y * back->w;
		const int wy = camy + y, ty = wy >> 5, row = wy & 31;
		int pending = -1;       /* start of a stretch of plain background */
		for (int i = 0; i < cols; i++) {
			int left = i * 32 - shift;              /* screen x of the tile */
			int c0 = left < 0 ? -left : 0;          /* visible part of it */
			int c1 = left + 32 > dst->w ? dst->w - left : 32;
			int x0 = left + c0;
			const Tile *t = &m->tiles[cell(m, first + i, ty)];
			if (t->kind == TILE_EMPTY || (t->kind == TILE_MIXED && t->nruns[row] == 0)) {
				if (pending < 0) pending = x0;
				continue;
			}
			if (pending >= 0) { copy16(d + pending, b + pending, x0 - pending); pending = -1; }
			if (t->kind == TILE_OPAQUE) {
				copy16(d + x0, t->row[row] + c0, c1 - c0);
				continue;
			}
			/* mixed: background in the gaps, tile pixels in the runs */
			int at = c0;
			for (int k = 0; k < t->nruns[row]; k++) {
				int s = t->run[row][k][0], e = s + t->run[row][k][1];
				if (s < c0) s = c0;
				if (e > c1) e = c1;
				if (e <= s) continue;
				if (s > at) copy16(d + left + at, b + left + at, s - at);
				copy16(d + left + s, t->row[row] + s, e - s);
				at = e;
			}
			if (c1 > at) copy16(d + left + at, b + left + at, c1 - at);
		}
		if (pending >= 0) copy16(d + pending, b + pending, dst->w - pending);
	}
}
