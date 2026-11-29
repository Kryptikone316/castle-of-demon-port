/* scenecheck <game.zip> <scene> <original.png (800x600 Wine capture)> <out.ppm>
 * Draws a scene's objects as loaded and compares with the original, in RGB565. */
#include <stdio.h>
#include <stdlib.h>
#include "data.h"
#include "zg.h"
#include "third_party/stb_image.h"
int main(int argc, char **argv)
{
	static uint16_t got[640 * 480], want[640 * 480], alt[640 * 480];
	ZgScene s;
	if (argc < 5 || data_open(argv[1]) || zg_scene_load(&s, atoi(argv[2]))) return 2;
	printf("scene %d: %d events (%d draw, %d data, %d characters from %d), %d images\n",
	       s.id, s.total, s.ndraw, s.ndata, s.nchar, s.charstart, s.nimages);
	FILE *f = fopen(argv[3], "rb"); if (!f) return 2;
	static uint8_t file[8 << 20]; size_t len = fread(file, 1, sizeof(file), f); fclose(f);
	int w, h, c; uint8_t *rgb = stbi_load_from_memory(file, (int)len, &w, &h, &c, 3);
	if (!rgb || w != 800 || h != 600) return 2;
	for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) {
		uint8_t *p = rgb + ((y + 73) * 800 + x + 80) * 3; want[y * 640 + x] = gfx_rgb(p[0], p[1], p[2]); }
	Surface a = { 640, 480, got }, b = { 640, 480, alt };
	zg_draw_static(&s, &a, 0); zg_draw_static(&s, &b, 1);
	long same[2] = {0, 0}, lit = 0, litsame = 0, missed = 0, extra = 0;
	for (long i = 0; i < 640 * 480; i++) { same[0] += got[i] == want[i]; same[1] += alt[i] == want[i]; }
	uint16_t *best = same[1] > same[0] ? alt : got;
	for (long i = 0; i < 640 * 480; i++) {
		if (best[i]) { lit++; litsame += best[i] == want[i]; if (!want[i]) extra++; }
		else if (want[i]) missed++;
	}
	printf("identical: %.3f%% of all pixels; of the %ld pixels we draw, %.3f%% match\n",
	       100.0 * (same[1] > same[0] ? same[1] : same[0]) / (640 * 480), lit, lit ? 100.0 * litsame / lit : 0);
	printf("lit in the original but not drawn by us: %ld; drawn by us where the original is black: %ld\n", missed, extra);
	FILE *o = fopen(argv[4], "wb"); fprintf(o, "P6\n640 480\n255\n");
	for (long i = 0; i < 640 * 480; i++) { unsigned v = best[i]; fputc((v >> 11) << 3, o); fputc(((v >> 5) & 63) << 2, o); fputc((v & 31) << 3, o); }
	fclose(o);
	return 0;
}
