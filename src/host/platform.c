/* PC build with no window: for checking pictures and for comparing with the
 * original under Wine. COD_DUMP=<folder> saves every COD_DUMP_EVERY'th frame. */
#include "../PHL.h"
#include <stdio.h>
#include <stdlib.h>

Button btnUp, btnDown, btnLeft, btnRight;
Button btnA, btnB, btnX, btnY, btnL, btnR;
Button btnStart, btnSelect;

static uint16_t frame[SCREEN_W * SCREEN_H];
static long presented;
static int quit;

int  PHL_Init(void)     { return 0; }
void PHL_Deinit(void)   { fprintf(stderr, "host: %ld frames presented\n", presented); }
int  PHL_MainLoop(void) { return !quit; }
void PHL_GameQuit(void) { quit = 1; }
void PHL_ScanInput(void) { }
uint16_t *PHL_Framebuffer(void) { return frame; }
/* no sound here: tools/headless.c writes the mixer's output to a file instead */
int  PHL_AudioStart(void (*mix)(int16_t *stereo, int frames)) { (void)mix; return -1; }
void PHL_AudioStop(void) { }
void PHL_AudioStats(PhlAudioStats *out) { out->underruns = out->dropped = 0; out->mix_cpu_ns = 0; }

void PHL_Present(void)
{
	const char *dir = getenv("COD_DUMP"), *every = getenv("COD_DUMP_EVERY");
	long n = every ? atol(every) : 600;
	presented++;
	if (!dir || n <= 0 || presented % n) return;
	char path[512];
	snprintf(path, sizeof(path), "%s/frame%06ld.ppm", dir, presented);
	FILE *f = fopen(path, "wb");
	if (!f) return;
	fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
	for (long i = 0; i < SCREEN_W * SCREEN_H; i++) {
		unsigned v = frame[i], r = v >> 11, g = (v >> 5) & 63, b = v & 31;
		fputc((r << 3) | (r >> 2), f);
		fputc((g << 2) | (g >> 4), f);
		fputc((b << 3) | (b >> 2), f);
	}
	fclose(f);
}
