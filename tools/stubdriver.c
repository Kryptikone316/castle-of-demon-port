/* Stand-in for driver_sf3500.so, for QEMU only: counts frames, can save one (STUB_SAVE=n, STUB_OUT=file),
 * can keep the sound it is given (STUB_PCM=file, raw 48 kHz stereo), and can stall every
 * STUB_SLOW_EVERY-th picture. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static long frames;
int video_drivers_init(void) { return 1; }
void video_driver_deinit(void) { fprintf(stderr, "stub: %ld frames\n", frames); }
int video_driver_disp_frame(void *src, int w, int h, int pitch)
{
	const char *n = getenv("STUB_SAVE"), *out = getenv("STUB_OUT"), *slow = getenv("STUB_SLOW_EVERY");
	++frames;
	if (slow && frames % atol(slow) == 0) usleep(50 * 1000);   /* to try the late-picture log */
	if (frames == 1) fprintf(stderr, "stub: first frame %dx%d pitch %d\n", w, h, pitch);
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
static FILE *pcm;
static long sound_frames;
int sound_driver_init(void *name, int rate, int channels) { (void)name; fprintf(stderr, "stub: sound %d Hz, %d channels\n", rate, channels); return 0; }
int sound_driver_playframe(const void *data, int count)
{
	if (!pcm && getenv("STUB_PCM")) pcm = fopen(getenv("STUB_PCM"), "ab");
	if (pcm) fwrite(data, 4, (size_t)count, pcm);
	sound_frames += count;
	return 0;
}
int sound_driver_deinit(void) { fprintf(stderr, "stub: %ld sound frames\n", sound_frames); if (pcm) { fclose(pcm); pcm = NULL; } return 0; }
