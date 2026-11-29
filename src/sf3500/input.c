/* Datafrog SF3500: pad state from the shared joy_key word. */
#include "../PHL.h"
#include "joykey.h"

#include <stdio.h>
#include <stdlib.h>

Button btnUp, btnDown, btnLeft, btnRight;
Button btnA, btnB, btnX, btnY, btnL, btnR;
Button btnStart, btnSelect;

static void update(Button *b, int down)
{
	b->pressed = down && !b->held;
	b->released = !down && b->held;
	b->held = down;
}

void PHL_ScanInput(void)
{
	unsigned int k = joykey_read();
	if ((k & (1u << JK_SELECT)) && (k & (1u << JK_START))) {
		/* leave by the normal way, so the sound is shut down and the log
		 * gets its last figures */
		fprintf(stderr, "quit: SELECT+START\n");
		PHL_GameQuit();
		return;
	}
	update(&btnUp, (k >> JK_UP) & 1);       update(&btnDown, (k >> JK_DOWN) & 1);
	update(&btnLeft, (k >> JK_LEFT) & 1);   update(&btnRight, (k >> JK_RIGHT) & 1);
	update(&btnA, (k >> JK_A) & 1);         update(&btnB, (k >> JK_B) & 1);
	update(&btnX, (k >> JK_X) & 1);         update(&btnY, (k >> JK_Y) & 1);
	update(&btnL, (k >> JK_L1) & 1);        update(&btnR, (k >> JK_R1) & 1);
	update(&btnStart, (k >> JK_START) & 1); update(&btnSelect, (k >> JK_SELECT) & 1);
}
