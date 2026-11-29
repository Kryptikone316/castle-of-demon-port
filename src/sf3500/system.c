/* Datafrog SF3500: start-up and shutdown. */
#include "../PHL.h"
#include "hwdisp.h"
#include "joykey.h"

#include <stdio.h>

static int quit;

int PHL_Init(void)
{
	joykey_init();                  /* same order as the HCL port */
	if (hwdisp_init() != 0) {
		fprintf(stderr, "display driver did not start\n");
		return -1;
	}
	hwdisp_set_target_aspect(4, 3); /* 640x480 is already 4:3 */
	return 0;
}

void PHL_Deinit(void)  { hwdisp_deinit(); }
int  PHL_MainLoop(void) { return !quit; }
void PHL_GameQuit(void) { quit = 1; }
