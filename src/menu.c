#include "menu.h"

#include <string.h>

enum { SCENE_TITLE = 2 };
enum { NONE, ON_TITLE, ON_PAUSE };
enum { ROW_LANGUAGE, ROW_MUSIC, ROW_BACK, ROWS };

/* the game's own objects */
enum {
	TITLE_CHOICE = 20,      /* its i0 is the title cursor's place, 0..3 */
	TITLE_CURSORS = 30,     /* one picture per place */
	TITLE_COPYRIGHT = 26,
	PAUSE_PICTURE = 122,    /* "Pause Resume Title Quit": awake while paused */
	PAUSE_CURSOR = 121      /* moves itself; its i0 is the place, 0..2 */
};
/* where our line goes, under the last of the game's */
enum { TITLE_X = 256, TITLE_Y = 424, TITLE_CURSOR_Y = 428, COPYRIGHT_Y = 462 };
enum { PAUSE_Y = 264, PAUSE_CURSOR_Y = 264 };
#define CONFIRM (K_B1 | K_B3)   /* B, or Start (which is button 3 outside the title) */
#define CANCEL  K_B2            /* A */

void menu_init(PortMenu *m, int music)
{
	memset(m, 0, sizeof(*m));
	m->music = music;
	m->sound = -1;
}

static int place(const ZgGame *g)
{
	if (g->scene.id == SCENE_TITLE)
		return g->scene.total > TITLE_CURSORS + 3 ? ON_TITLE : NONE;
	return g->scene.total > PAUSE_PICTURE && zg_geti(g, PAUSE_PICTURE, R_STATE) == ZG_ACTIVE
	       && zg_geti(g, PAUSE_CURSOR, R_KIND) == ZG_KIND_CHAR ? ON_PAUSE : NONE;
}

/* the sound the game's own menu makes when the cursor moves */
static int click(int where) { return where == ON_TITLE ? 0 : 9; }

/* hide the game's cursor while ours is shown, and put it back */
static void hide_cursor(PortMenu *m, ZgGame *g, int cursor)
{
	m->cursor = cursor;
	m->cursor_look = zg_geti(g, cursor, R_DRAWFN);
	zg_seti(g, cursor, R_DRAWFN, ZG_DRAW_NONE);
}

static void show_cursor(PortMenu *m, ZgGame *g)
{
	if (m->cursor && m->cursor < g->scene.total) zg_seti(g, m->cursor, R_DRAWFN, m->cursor_look);
	m->cursor = 0;
}

static void change(PortMenu *m, ZgGame *g, int row, int by)
{
	if (row == ROW_LANGUAGE) {
		g->language = g->language == ZG_ENGLISH ? ZG_JAPANESE : ZG_ENGLISH;
		g->msg.open = 0;        /* a sign's text is read again */
		m->changed = 1;
	} else if (row == ROW_MUSIC) {
		int level = m->music / 25 * 25 + 25 * by;
		if (level < 0) level = 0;
		if (level > 100) level = 100;
		if (level != m->music) m->changed = 1;
		m->music = level;
	}
}

int menu_step(PortMenu *m, ZgGame *g, unsigned keys, unsigned *game_keys)
{
	const unsigned pressed = keys & ~m->last;
	const int where = place(g);
	m->last = keys;
	m->sound = -1;
	*game_keys = 0;

	/* on the title, make room: the copyright line moves down a little */
	if (where == ON_TITLE && zg_geti(g, TITLE_COPYRIGHT, R_INITY) < COPYRIGHT_Y) {
		zg_seti(g, TITLE_COPYRIGHT, R_INITY, COPYRIGHT_Y);
		zg_setf(g, TITLE_COPYRIGHT, R_YNPOS, (float)COPYRIGHT_Y);
	}

	if (m->open) {
		if (pressed & (K_UP | K_DOWN)) {
			m->row = (m->row + ((pressed & K_DOWN) ? 1 : ROWS - 1)) % ROWS;
			m->sound = click(where);
		}
		if (pressed & (K_LEFT | K_RIGHT)) {
			change(m, g, m->row, (pressed & K_RIGHT) ? 1 : -1);
			m->sound = click(where);
		}
		int close = (pressed & CANCEL) != 0;
		if (pressed & CONFIRM) {
			if (m->row == ROW_BACK) close = 1;
			else if (m->row == ROW_MUSIC && m->music >= 100) change(m, g, m->row, -4);
			else change(m, g, m->row, 1);
			m->sound = click(where);
		}
		if (close) {
			m->open = 0;
			m->have_back = 0;
			m->hold = keys;         /* what closed it does nothing more */
		}
		return 1;
	}

	if (m->on_item && where != m->on_item) {       /* that menu has gone */
		show_cursor(m, g);
		m->on_item = NONE;
	}
	if (m->on_item) {
		if (pressed & K_UP) {
			show_cursor(m, g);
			m->on_item = NONE;
			m->hold = keys;
			m->sound = click(where);
		} else if (pressed & CONFIRM) {
			m->open = 1;
			m->row = ROW_LANGUAGE;
			m->sound = click(where);
			return 1;
		}
		return 0;
	}
	if (where && (pressed & K_DOWN)) {
		const int who = where == ON_TITLE ? TITLE_CHOICE : PAUSE_CURSOR;
		const int last = where == ON_TITLE ? 3 : 2;
		if (zg_geti(g, who, R_I) == last) {
			m->on_item = where;
			hide_cursor(m, g, where == ON_TITLE ? TITLE_CURSORS + last : PAUSE_CURSOR);
			m->hold = keys;
			m->sound = click(where);
			return 0;
		}
	}
	m->hold &= keys;
	*game_keys = keys & ~m->hold;
	return 0;
}

/* ------------------------------------------------------------- drawing */

/* white with a blue shadow, after the game's own lettering */
static void words(Surface *dst, int x, int y, int size, uint16_t colour, const char *text)
{
	const int off = size >= 24 ? 2 : 1;
	zg_text(dst, x + off, y + off, size, gfx_rgb(40, 40, 200), text);
	zg_text(dst, x, y, size, colour, text);
}

static void draw_our_cursor(PortMenu *m, ZgGame *g, Surface *dst, int y)
{
	const int c = m->cursor;
	const float was_x = zg_getf(g, c, R_XDWPOS), was_y = zg_getf(g, c, R_YDWPOS);
	if (m->on_item == ON_TITLE) zg_setf(g, c, R_YDWPOS, (float)y);
	else zg_setf(g, c, R_YDWPOS, was_y + (float)(y - (int)zg_getf(g, c, R_YPOS)));
	zg_seti(g, c, R_DRAWFN, m->cursor_look);
	zg_draw_char(g, c, dst);
	zg_seti(g, c, R_DRAWFN, ZG_DRAW_NONE);
	zg_setf(g, c, R_XDWPOS, was_x);
	zg_setf(g, c, R_YDWPOS, was_y);
}

static void draw_options(PortMenu *m, const ZgGame *g, Surface *dst)
{
	const int japanese = g->language == ZG_JAPANESE;
	char music[8];
	const int level = m->music;
	int n = 0;
	if (level >= 100) music[n++] = '1';
	if (level >= 10) music[n++] = (char)('0' + level / 10 % 10);
	music[n++] = (char)('0' + level % 10);
	music[n++] = '%';
	music[n] = 0;

	const char *name[ROWS] = { japanese ? "言語" : "Language", japanese ? "音楽" : "Music",
	                           japanese ? "戻る" : "Back" };
	const char *value[ROWS] = { japanese ? "日本語" : "English", music, "" };
	const char *title = japanese ? "オプション" : "Options";
	words(dst, (dst->w - zg_text_width(30, title)) / 2, 130, 30, gfx_rgb(255, 255, 255), title);
	for (int row = 0; row < ROWS; row++) {
		const int y = 205 + 52 * row;
		const uint16_t colour = row == m->row ? gfx_rgb(255, 230, 80) : gfx_rgb(255, 255, 255);
		if (row == m->row) words(dst, 160, y, 30, colour, ">");
		words(dst, 192, y, 30, colour, name[row]);
		words(dst, 392, y, 30, colour, value[row]);
	}
	const char *help = japanese ? "←→ 変更   B 決定   A 戻る" : "Left/Right change    B OK    A back";
	words(dst, (dst->w - zg_text_width(16, help)) / 2, 390, 16, gfx_rgb(220, 220, 255), help);
}

void menu_draw(PortMenu *m, ZgGame *g, Surface *dst)
{
	if (m->open) {
		if (!m->have_back) {            /* keep the picture, dimmed */
			gfx_fade(dst, -20);
			memcpy(m->back, dst->px, sizeof(m->back));
			m->have_back = 1;
		} else {
			memcpy(dst->px, m->back, sizeof(m->back));
		}
		draw_options(m, g, dst);
		return;
	}
	const int where = place(g);
	if (!where) return;
	const char *name = g->language == ZG_JAPANESE ? "オプション" : "Options";
	if (where == ON_TITLE) {
		words(dst, TITLE_X, TITLE_Y, 30, gfx_rgb(255, 255, 255), name);
		if (m->on_item == ON_TITLE) draw_our_cursor(m, g, dst, TITLE_CURSOR_Y);
	} else {
		/* the picture's own items start 16 pixels in, right of the cursor */
		const int x = (int)zg_getf(g, PAUSE_PICTURE, R_XDWPOS) + 16;
		words(dst, x, PAUSE_Y, 16, gfx_rgb(255, 255, 255), name);
		if (m->on_item == ON_PAUSE) draw_our_cursor(m, g, dst, PAUSE_CURSOR_Y);
	}
}
