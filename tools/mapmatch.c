/* mapmatch <game.zip> <original.png (800x600 Wine capture)> <out.ppm>
 * Finds the camera position at which our drawing of stage 1 best matches the original, then compares
 * the whole 640x480 picture in RGB565 (what a 16-bit display holds). */
#include <stdio.h>
#include <stdlib.h>
#include "data.h"
#include "gfx.h"
#include "third_party/stb_image.h"

int main(int argc, char **argv)
{
	if (argc < 4 || data_open(argv[1])) return 2;
	long n; uint8_t *mf = data_load("stage1/stage1.map", &n);
	Surface art, back; static TileMap map;
	if (!mf || data_load_image("pct/map.png", &art, 1) || data_load_image("pct/backf2.png", &back, 0)
	    || gfx_map_init(&map, mf, n, &art)) return 2;
	FILE *f = fopen(argv[2], "rb"); if (!f) return 2;
	static uint8_t file[8 << 20]; size_t len = fread(file, 1, sizeof(file), f); fclose(f);
	int w, h, c; uint8_t *rgb = stbi_load_from_memory(file, (int)len, &w, &h, &c, 3);
	if (!rgb || w != 800 || h != 600) return 2;
	static uint16_t want[640 * 480], got[640 * 480];
	for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) {
		uint8_t *p = rgb + ((y + 73) * 800 + x + 80) * 3;
		want[y * 640 + x] = gfx_rgb(p[0], p[1], p[2]);
	}
	/* 600 sample points over the lower 2/3 of the screen */
	int sx[600], sy[600]; unsigned r = 1;
	for (int i = 0; i < 600; i++) { r = r * 1103515245 + 12345; sx[i] = (r >> 8) % 640; r = r * 1103515245 + 12345; sy[i] = 128 + (r >> 8) % 352; }
	int best = 601, bx = 0, by = 0;
	if (argc > 5) { bx = atoi(argv[4]); by = atoi(argv[5]); best = -1; }
	else for (int cy = 0; cy <= map.h * 32 - 480; cy++)
		for (int cx = 0; cx <= map.w * 32 - 640; cx++) {
			int bad = 0;
			for (int i = 0; i < 600 && bad < best; i++) {
				int wx = cx + sx[i], wy = cy + sy[i];
				int t = map.cells[(wy >> 5) * map.w + (wx >> 5)];
				uint16_t v = t ? map.tiles[t].row[wy & 31][wx & 31] : GFX_KEY;
				if (v == GFX_KEY) v = back.px[sy[i] * 640 + sx[i]];
				bad += v != want[sy[i] * 640 + sx[i]];
			}
			if (bad < best) { best = bad; bx = cx; by = cy; }
		}
	Surface s = { 640, 480, got };
	gfx_scene_fast(&s, &back, &map, bx, by);
	static uint16_t plain[640 * 480]; Surface p = { 640, 480, plain };
	gfx_scene_simple(&p, &back, &map, bx, by);
	long same = 0, fs = 0, cells_exact = 0;
	for (long i = 0; i < 640 * 480; i++) { same += got[i] == want[i]; fs += got[i] == plain[i]; }
	printf("best camera %d,%d (%d of 600 samples differ)\n", bx, by, best);
	printf("whole picture identical to the original: %.2f%%; fast vs plain drawing identical: %ld of %d\n",
	       100.0 * same / (640 * 480), fs, 640 * 480);
	/* where do they differ? count per 32x32 screen block */
	printf("blocks (20x15) with any difference, '#' = more than 10%% of the block:\n");
	for (int j = 0; j < 15; j++) { for (int i = 0; i < 20; i++) { int d = 0;
		for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) d += got[(j * 32 + y) * 640 + i * 32 + x] != want[(j * 32 + y) * 640 + i * 32 + x];
		putchar(d == 0 ? '.' : d > 102 ? '#' : '+'); cells_exact += d == 0; } putchar('\n'); }
	printf("%ld of 300 blocks pixel-exact\n", cells_exact);
	FILE *o = fopen(argv[3], "wb"); fprintf(o, "P6\n640 480\n255\n");
	for (long i = 0; i < 640 * 480; i++) { unsigned v = got[i]; fputc((v >> 11) << 3, o); fputc(((v >> 5) & 63) << 2, o); fputc((v & 31) << 3, o); }
	fclose(o);
	return 0;
}
