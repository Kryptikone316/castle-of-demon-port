/* Datafrog SF3500: the driver copies the finished frame into its own queue and
 * its threads put it on screen, so our one buffer can be reused at once. */
#include "../PHL.h"
#include "hwdisp.h"

static uint16_t frame[SCREEN_W * SCREEN_H] __attribute__((aligned(32)));

uint16_t *PHL_Framebuffer(void) { return frame; }

void PHL_Present(void)
{
	hwdisp_present(frame, SCREEN_W, SCREEN_H, SCREEN_W * 2);
}
