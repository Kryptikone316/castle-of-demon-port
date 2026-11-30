/* The port's own menus. Options (as in the HCL port): LANGUAGE, MUSIC, BACK,
 * added under the game's own title menu and pause menu. And, when the port's
 * extra level is there, the title's "User Stage" first asks which: the game's
 * sample stage or the extra level. The game's scripts are not changed: while
 * the cursor is on the added line, or one of these is open, the keys are simply
 * not passed on. */
#ifndef MENU_H
#define MENU_H

#include "engine.h"

typedef struct {
	int music;              /* 0..100; the language is in the game */
	int on_item;            /* where the cursor is on our line: 0 no, else the menu */
	int open, row;
	unsigned last, hold;    /* keys last seen; keys the game must not see yet */
	int cursor, cursor_look;        /* the game's cursor we hid, and its drawing */
	int sound;              /* an effect to play (the scene's list), or -1 */
	int changed;            /* settings to be saved */
	int have_back;
	uint16_t back[640 * 480];       /* the picture behind the open menu */
	const char *level;      /* the extra level's recipe; NULL: none to offer.
	                         * Set after menu_init. */
	int choosing;           /* the list under User Stage is open */
	int can_continue;       /* the extra level has a save */
} PortMenu;

void menu_init(PortMenu *m, int music);

/* Call before each game step with the keys held. Returns 1 when a menu of ours
 * is open and the game must not step; otherwise *game_keys is what it may see. */
int menu_step(PortMenu *m, ZgGame *g, unsigned keys, unsigned *game_keys);

/* Call after the picture's steps: adds our line, or draws the open options. */
void menu_draw(PortMenu *m, ZgGame *g, Surface *dst);

#endif
