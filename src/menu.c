#include "menu.h"

#include <stdio.h>
#include <string.h>

enum { SCENE_TITLE = 2, SCENE_USERSTAGE = 4, SCENE_STAGE1 = 5 };
enum { NONE, ON_TITLE, ON_PAUSE };
enum { ROW_LANGUAGE, ROW_MUSIC, ROW_BACK, ROWS };
enum { PICK_DEMO, PICK_LEVEL, PICK_MIRROR, PICK_CONTINUE, PICK_CONTINUE_MIRROR, PICK_BACK, PICKS };
enum { TITLE_USER_STAGE = 2 };  /* its place in the title's list */

/* the game's own objects */
enum {
	TITLE_CHOICE = 20,      /* its i0 is the title cursor's place, 0..3 */
	TITLE_CURSORS = 30,     /* one picture per place */
	TITLE_COPYRIGHT = 26,
	PAUSE_PICTURE = 122,    /* "Pause Resume Title Quit": awake while paused */
	PAUSE_CURSOR = 121      /* moves itself; its i0 is the place, 0..2 */
};
/* on the title our line goes under the last of the game's */
enum { TITLE_X = 256, TITLE_Y = 424, TITLE_CURSOR_Y = 428, COPYRIGHT_Y = 462 };
/* paused, it goes above Quit: the game's lines are 16 apart from here, and its
 * cursor's places 0, 1 and 2 (Quit) are the screen's lines 0, 1 and 3 */
enum { PAUSE_FIRST_Y = 216, PAUSE_LINE = 16, PAUSE_OUR_LINE = 2 };
#define CONFIRM (K_B1 | K_B3)   /* B, or Start (which is button 3 outside the title) */
#define CANCEL  K_B2            /* A */

void menu_init(PortMenu *m, int music)
{
	memset(m, 0, sizeof(*m));
	m->music = music;
	m->sound = -1;
	m->lettered = -1;
}

static int place(const ZgGame *g)
{
	if (g->scene.id == SCENE_TITLE)
		return g->scene.total > TITLE_CURSORS + 3 ? ON_TITLE : NONE;
	return g->scene.total > PAUSE_PICTURE && zg_geti(g, PAUSE_PICTURE, R_STATE) == ZG_ACTIVE
	       && zg_geti(g, PAUSE_CURSOR, R_KIND) == ZG_KIND_CHAR ? ON_PAUSE : NONE;
}

/* ------------------------------------------ the pause picture's lettering */

/* The pause menu is one picture of words, 64 wide: "Pause", then Resume, Title
 * and Quit, 16 apart. "Options" is added in the same hand: white strokes two
 * wide, 13 high for the capital (two more below the line for the p), in a dark
 * outline one wide. These are its strokes. */
enum { QUIT_TOP = 56, QUIT_ROWS = 17, LINE = 16, LETTER_ROWS = 15, PICTURE_H = 80 };

static const char *const options_letters[][LETTER_ROWS] = {
	{ ".####.", "######", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##",
	  "##..##", "######", ".####.", "......", "......" },
	{ ".....", ".....", ".....", "####.", "#####", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "#####",
	  "####.", "##...", "##..." },
	{ "....", ".##.", ".##.", "####", "####", ".##.", ".##.", ".##.", ".##.", ".##.", ".##.", ".###", "..##",
	  "....", "...." },
	{ "##", "##", "..", "##", "##", "##", "##", "##", "##", "##", "##", "##", "##", "..", ".." },
	{ ".....", ".....", ".....", ".###.", "#####", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "#####",
	  ".###.", ".....", "....." },
	{ ".....", ".....", ".....", "####.", "#####", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##",
	  "##.##", ".....", "....." },
	{ ".....", ".....", ".....", ".###.", "#####", "##.##", "##...", ".###.", "..###", "...##", "##.##", "#####",
	  ".###.", ".....", "....." },
};

static void write_options(Surface *art, int x, int y)
{
	const uint16_t white = gfx_rgb(248, 248, 240), edge = gfx_rgb(8, 24, 32);
	for (unsigned i = 0; i < sizeof(options_letters) / sizeof(options_letters[0]); i++) {
		const int wide = (int)strlen(options_letters[i][0]);
		for (int r = 0; r < LETTER_ROWS; r++)
			for (int c = 0; c < wide; c++) {
				if (options_letters[i][r][c] != '#') continue;
				art->px[(y + r) * art->w + x + c] = white;
				for (int dy = -1; dy <= 1; dy++)
					for (int dx = -1; dx <= 1; dx++) {
						uint16_t *p = &art->px[(y + r + dy) * art->w + x + c + dx];
						if (*p != white) *p = edge;
					}
			}
		x += wide + 1;
	}
}

/* Once for each scene that has the pause picture (its art is loaded afresh each
 * time): Quit moves down a line and Options is written where it was. */
static void letter_pause_picture(PortMenu *m, ZgGame *g)
{
	if (m->lettered == g->loads) return;
	m->lettered = g->loads;
	if (g->scene.id == SCENE_TITLE || g->scene.total <= PAUSE_PICTURE
	    || zg_geti(g, PAUSE_PICTURE, R_KIND) != ZG_KIND_CHAR) return;
	const int sx = zg_geti(g, PAUSE_PICTURE, R_SRCX), sy = zg_geti(g, PAUSE_PICTURE, R_SRCY);
	const int h = zg_geti(g, PAUSE_PICTURE, R_SRCY2) - sy;     /* taller in a save made with ours */
	const int bmp = zg_geti(g, PAUSE_PICTURE, R_BMPID);
	if (zg_geti(g, PAUSE_PICTURE, R_SRCX2) - sx != 64 || (h != PICTURE_H && h != PICTURE_H + LINE)
	    || bmp < 0 || bmp >= g->scene.nimages) return;
	Surface *art = &g->scene.image[bmp];
	if (sx < 0 || sy < 0 || sx + 64 > art->w || sy + PICTURE_H + LINE > art->h) return;
	for (int r = QUIT_ROWS - 1; r >= 0; r--)
		memcpy(&art->px[(sy + QUIT_TOP + LINE + r) * art->w + sx], &art->px[(sy + QUIT_TOP + r) * art->w + sx],
		       64 * sizeof(uint16_t));
	for (int r = 0; r < LINE; r++) memset(&art->px[(sy + QUIT_TOP + r) * art->w + sx], 0, 64 * sizeof(uint16_t));
	write_options(art, sx + 17, sy + QUIT_TOP + 1);
	zg_seti(g, PAUSE_PICTURE, R_SRCY2, sy + PICTURE_H + LINE);
	zg_seti(g, PAUSE_PICTURE, R_DRAWY2, sy + PICTURE_H + LINE);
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

/* the list under User Stage; a Continue only when there is a save to go on from */
static int picks(const PortMenu *m, int *list)
{
	int n = 0;
	list[n++] = PICK_DEMO;
	if (m->level) list[n++] = PICK_LEVEL;
	if (m->mirror) list[n++] = PICK_MIRROR;
	if (m->can_continue) list[n++] = PICK_CONTINUE;
	if (m->can_continue_mirror) list[n++] = PICK_CONTINUE_MIRROR;
	list[n++] = PICK_BACK;
	return n;
}

/* Does what the title's script would (it only changes the scene or loads), the
 * chosen stage being in force from here until the title is back. */
static void pick(PortMenu *m, ZgGame *g, int what)
{
	static const char *const said[PICKS] = { "Demo Stage", "Stage 1 Reimagined", "Stage 1 Mirrored",
	                                         "Continue Reimagined", "Continue Mirrored", "" };
	fprintf(stderr, "chosen: %s\n", said[what]);
	g->level = what == PICK_LEVEL || what == PICK_CONTINUE ? m->level : NULL;
	g->mirror = what == PICK_MIRROR || what == PICK_CONTINUE_MIRROR;
	if (what == PICK_DEMO) g->next_scene = SCENE_USERSTAGE;
	else if (what == PICK_LEVEL || what == PICK_MIRROR) g->next_scene = SCENE_STAGE1;
	else g->load_slot = 0 + 1;      /* the title's Continue is slot 0 too */
}

/* which of the port's stages have a save to go on from */
static void look_for_saves(PortMenu *m, ZgGame *g)
{
	m->can_continue = m->can_continue_mirror = 0;
	if (m->level) {
		g->level = m->level;
		m->can_continue = zg_save_exists(g, 0);
		g->level = NULL;
	}
	if (m->mirror) {
		g->mirror = 1;
		m->can_continue_mirror = zg_save_exists(g, 0);
		g->mirror = 0;
	}
}

int menu_step(PortMenu *m, ZgGame *g, unsigned keys, unsigned *game_keys)
{
	const unsigned pressed = keys & ~m->last;
	const int where = place(g);
	m->last = keys;
	m->sound = -1;
	*game_keys = 0;
	letter_pause_picture(m, g);

	/* on the title, make room: the copyright line moves down a little */
	if (where == ON_TITLE && zg_geti(g, TITLE_COPYRIGHT, R_INITY) < COPYRIGHT_Y) {
		zg_seti(g, TITLE_COPYRIGHT, R_INITY, COPYRIGHT_Y);
		zg_setf(g, TITLE_COPYRIGHT, R_YNPOS, (float)COPYRIGHT_Y);
	}

	if (m->choosing) {
		int list[PICKS];
		const int n = picks(m, list);
		if (pressed & (K_UP | K_DOWN)) {
			m->row = (m->row + ((pressed & K_DOWN) ? 1 : n - 1)) % n;
			m->sound = click(where);
		}
		const int chosen = (pressed & CONFIRM) ? list[m->row] : -1;
		if ((pressed & CANCEL) || chosen >= 0) {
			m->choosing = 0;
			m->have_back = 0;
			m->hold = keys;
			if (chosen >= 0) m->sound = click(where);
			if (chosen >= 0 && chosen != PICK_BACK) {
				pick(m, g, chosen);
				return 0;       /* one step, no keys: it takes effect */
			}
		}
		return 1;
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

	if ((m->level || m->mirror) && where == ON_TITLE) {
		/* the title's own Start and Continue are stage 1 as it was */
		if (!g->next_scene && !g->load_slot) {
			g->level = NULL;
			g->mirror = 0;
		}
		if (!m->on_item && (pressed & K_B1) && zg_geti(g, TITLE_CHOICE, R_I) == TITLE_USER_STAGE) {
			look_for_saves(m, g);
			m->choosing = 1;
			m->row = 0;
			m->sound = click(where);
			return 1;
		}
	}

	if (m->on_item && where != m->on_item) {       /* that menu has gone */
		show_cursor(m, g);
		m->on_item = NONE;
	}
	/* Paused, the cursor is ours to draw all along: the game's own would
	 * stand on our line when it is on Quit. */
	if (where == ON_PAUSE && !m->cursor) hide_cursor(m, g, PAUSE_CURSOR);
	else if (where != ON_PAUSE && !m->on_item) show_cursor(m, g);
	if (where == ON_PAUSE) {
		const int game_at = zg_geti(g, PAUSE_CURSOR, R_I);     /* 0 Resume, 1 Title, 2 Quit */
		if (m->on_item) {
			if (pressed & K_UP) {                   /* to Title, where the game still is */
				m->on_item = NONE;
				m->hold = keys;
				m->sound = click(where);
			} else if (pressed & K_DOWN) {          /* the game takes it on to Quit */
				m->on_item = NONE;
				m->hold = 0;
				*game_keys = keys;
				return 0;
			} else if (pressed & CONFIRM) {
				m->open = 1;
				m->row = ROW_LANGUAGE;
				m->sound = click(where);
				return 1;
			}
			return 0;
		}
		if ((game_at == 1 && (pressed & K_DOWN)) || (game_at == 2 && (pressed & K_UP))) {
			m->on_item = ON_PAUSE;
			m->hold = keys;
			m->sound = click(where);
			if (game_at == 2) *game_keys = keys;    /* the game goes back to Title */
			return 0;
		}
		m->hold &= keys;
		*game_keys = keys & ~m->hold;
		return 0;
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
	if (where == ON_TITLE && (pressed & K_DOWN)) {
		if (zg_geti(g, TITLE_CHOICE, R_I) == 3) {
			m->on_item = where;
			hide_cursor(m, g, TITLE_CURSORS + 3);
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

static void draw_choices(const PortMenu *m, const ZgGame *g, Surface *dst)
{
	const int japanese = g->language == ZG_JAPANESE;
	const char *name[PICKS] = { japanese ? "デモステージ" : "Demo Stage",
	                            japanese ? "ステージ1 再構築版" : "Stage 1 Reimagined",
	                            japanese ? "ステージ1 左右反転版" : "Stage 1 Mirrored",
	                            japanese ? "再構築版のつづきから" : "Continue Reimagined",
	                            japanese ? "反転版のつづきから" : "Continue Mirrored",
	                            japanese ? "戻る" : "Back" };
	const char *title = japanese ? "ユーザーステージ" : "User Stage";
	int list[PICKS];
	const int n = picks(m, list);
	words(dst, (dst->w - zg_text_width(30, title)) / 2, 90, 30, gfx_rgb(255, 255, 255), title);
	for (int row = 0; row < n; row++) {
		const int y = 156 + 46 * row;   /* room for six */
		const uint16_t colour = row == m->row ? gfx_rgb(255, 230, 80) : gfx_rgb(255, 255, 255);
		if (row == m->row) words(dst, 160, y, 30, colour, ">");
		words(dst, 192, y, 30, colour, name[list[row]]);
	}
	const char *help = japanese ? "B 決定   A 戻る" : "B OK    A back";
	words(dst, (dst->w - zg_text_width(16, help)) / 2, 436, 16, gfx_rgb(220, 220, 255), help);
}

void menu_draw(PortMenu *m, ZgGame *g, Surface *dst)
{
	if (m->open || m->choosing) {
		if (!m->have_back) {            /* keep the picture, dimmed */
			/* the list lies over the title's own words: dim those more */
			gfx_fade(dst, m->choosing ? -28 : -20);
			memcpy(m->back, dst->px, sizeof(m->back));
			m->have_back = 1;
		} else {
			memcpy(dst->px, m->back, sizeof(m->back));
		}
		if (m->choosing) draw_choices(m, g, dst);
		else draw_options(m, g, dst);
		return;
	}
	const int where = place(g);
	if (!where) return;
	if (where == ON_TITLE) {
		const char *name = g->language == ZG_JAPANESE ? "オプション" : "Options";
		words(dst, TITLE_X, TITLE_Y, 30, gfx_rgb(255, 255, 255), name);
		if (m->on_item == ON_TITLE) draw_our_cursor(m, g, dst, TITLE_CURSOR_Y);
	} else if (m->cursor == PAUSE_CURSOR) {
		const int game_at = zg_geti(g, PAUSE_CURSOR, R_I);
		const int line = m->on_item ? PAUSE_OUR_LINE : game_at >= PAUSE_OUR_LINE ? game_at + 1 : game_at;
		draw_our_cursor(m, g, dst, PAUSE_FIRST_Y + PAUSE_LINE * line);
	}
}
