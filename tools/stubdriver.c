/* Stand-in for driver_sf3500.so, for QEMU only: counts frames, can save one (STUB_SAVE=n, STUB_OUT=file). */
#include <stdio.h>
#include <stdlib.h>
static long frames;
int video_drivers_init(void) { return 1; }
void video_driver_deinit(void) { fprintf(stderr, "stub: %ld frames\n", frames); }
int video_driver_disp_frame(void *src, int w, int h, int pitch)
{
	const char *n = getenv("STUB_SAVE"), *out = getenv("STUB_OUT");
	if (++frames == 1) fprintf(stderr, "stub: first frame %dx%d pitch %d\n", w, h, pitch);
	if (n && out && frames == atol(n)) {
		FILE *f = fopen(out, "wb");
		fprintf(f, "P6\n%d %d\n255\n", w, h);
		for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
			unsigned v = ((unsigned short *)((char *)src + y * pitch))[x];
			fputc((v >> 11) << 3, f); fputc(((v >> 5) & 63) << 2, f); fputc((v & 31) << 3, f);
		}
		fclose(f);
	}
	return 0;
}
