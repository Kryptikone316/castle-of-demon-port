/* imgcmp <ours.ppm 640x480> <original.png: 800x600 Wine capture> : compare in RGB565. */
#include <stdio.h>
#include <stdlib.h>
#include "gfx.h"
#include "third_party/stb_image.h"
int main(int argc, char **argv)
{
	static uint8_t ours[640 * 480 * 3], file[8 << 20];
	FILE *f = fopen(argv[1], "rb"); char hdr[32];
	if (!f || !fgets(hdr, 32, f) || !fgets(hdr, 32, f) || !fgets(hdr, 32, f) || fread(ours, 1, sizeof(ours), f) != sizeof(ours)) return 2;
	fclose(f);
	f = fopen(argv[2], "rb"); size_t n = fread(file, 1, sizeof(file), f); fclose(f);
	int w, h, c; uint8_t *rgb = stbi_load_from_memory(file, (int)n, &w, &h, &c, 3);
	if (!rgb || w != 800) return 2;
	long lit = 0, litsame = 0, missed = 0, same = 0, extra = 0;
	for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) {
		uint8_t *p = ours + (y * 640 + x) * 3, *q = rgb + ((y + 73) * 800 + x + 80) * 3;
		uint16_t a = gfx_rgb(p[0], p[1], p[2]), b = gfx_rgb(q[0], q[1], q[2]);
		same += a == b;
		if (a) { lit++; litsame += a == b; if (!b) extra++; } else if (b) missed++;
	}
	printf("identical %.3f%% | of %ld pixels we draw %.3f%% match | only in the original: %ld | only ours: %ld\n",
	       100.0 * same / 307200, lit, lit ? 100.0 * litsame / lit : 0, missed, extra);
	return 0;
}
