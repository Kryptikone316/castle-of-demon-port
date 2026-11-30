#include "menu.h"
#include "languages.h"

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
	TITLE_WORDS = 21,       /* "Start", "Continue", "User Stage", "Quit": 21..24 */
	TITLE_SPARE = 25,       /* not used by the game: our word goes here */
	PAUSE_PICTURE = 122,    /* "Pause Resume Title Quit": awake while paused */
	PAUSE_CURSOR = 121      /* moves itself; its i0 is the place, 0..2 */
};
/* On the title our line goes above Quit too: the game's first three lines move
 * up one, so that Quit and what is under it stay put. Its lines are 48 apart,
 * and each line's cursor sits 4 below it. */
enum { TITLE_FIRST_Y = 240, TITLE_LINE = 48, TITLE_CURSOR_DOWN = 4,
       TITLE_OUR_Y = TITLE_FIRST_Y + 2 * TITLE_LINE };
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
static void letter_pause_picture(ZgGame *g)
{
	if (g->scene.total <= PAUSE_PICTURE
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

/* ------------------------------------------- the title's lettering */

/* The title's words are cut from one picture, a row for each, 40 apart. Nothing
 * of it is kept here: "Options" is put together, on loading, from letters of the
 * player's own copy, in the empty rows under the rest. */
enum { ART_START = 88, ART_CONTINUE = 128, ART_USER = 168, ART_QUIT = 208,
       ART_OURS = 272, ART_ROWS = 44, ART_W = 137, ART_SIDE = 320 };

/* rows from..to-1 of the cell with its top at (sx, top), to (*x, same rows) */
static void copy_letter(Surface *art, int x, int sx, int top, int wide, int from, int to)
{
	for (int r = from; r < to; r++)
		memcpy(&art->px[(ART_OURS + r) * art->w + x], &art->px[(top + r) * art->w + sx],
		       (size_t)wide * sizeof(uint16_t));
}

static void join_options(Surface *art)
{
	/* O: the top of Quit's Q, then the bottom of o, a column wider to match,
	 * so there is no tail */
	copy_letter(art, 0, 0, ART_QUIT, 18, 0, 32);
	copy_letter(art, 0, 23, ART_CONTINUE, 9, 32, 38);
	copy_letter(art, 9, 23 + 8, ART_CONTINUE, 9, 32, 38);
	/* p: o's bowl, with n's left stroke carried down as far as g goes */
	const int p = 23;
	copy_letter(art, p + 8, 23 + 8, ART_CONTINUE, 9, 0, ART_ROWS - 1);
	for (int r = 0; r < ART_ROWS - 1; r++) {
		const int of_n = r <= 28 ? r : r <= 34 ? 28 : r - 6;
		memcpy(&art->px[(ART_OURS + r) * art->w + p],
		       &art->px[(ART_CONTINUE + of_n) * art->w + 44], 8 * sizeof(uint16_t));
	}
	copy_letter(art, 45, 66, ART_CONTINUE, 14, 0, 40);     /* t */
	copy_letter(art, 64, 85, ART_CONTINUE, 8, 0, 40);      /* i */
	copy_letter(art, 77, 23, ART_CONTINUE, 17, 0, 40);     /* o */
	copy_letter(art, 98, 44, ART_CONTINUE, 17, 0, 40);     /* n */
	copy_letter(art, 120, 24, ART_USER, 17, 0, 40);        /* s */
}

static void set_height(ZgGame *g, int obj, int y)
{
	zg_seti(g, obj, R_INITY, y);
	zg_setf(g, obj, R_YPOS, (float)y);
	zg_setf(g, obj, R_YNPOS, (float)y);
}

/* the title's pictures are as this was made for */
static int title_as_known(const ZgGame *g)
{
	static const int rows[4] = { ART_START, ART_CONTINUE, ART_USER, ART_QUIT };
	if (g->scene.total <= TITLE_CURSORS + 3 || zg_geti(g, TITLE_SPARE, R_KIND) == ZG_KIND_CHAR) return 0;
	for (int i = 0; i < 4; i++)
		if (zg_geti(g, TITLE_WORDS + i, R_KIND) != ZG_KIND_CHAR
		    || zg_geti(g, TITLE_WORDS + i, R_SRCY) != rows[i]
		    || zg_geti(g, TITLE_WORDS + i, R_INITY) != TITLE_FIRST_Y + TITLE_LINE * i) return 0;
	const int bmp = zg_geti(g, TITLE_WORDS, R_BMPID);
	if (bmp < 0 || bmp >= g->scene.nimages) return 0;
	const Surface *art = &g->scene.image[bmp];
	if (art->w != ART_SIDE || art->h != ART_SIDE) return 0;
	for (int i = ART_OURS * art->w; i < (ART_OURS + ART_ROWS) * art->w; i++)
		if (art->px[i]) return 0;
	return 1;
}

/* Start, Continue and User Stage, with their cursors, move up a line, and an
 * object like Quit's, showing Options, takes the line this leaves. */
static void letter_title(ZgGame *g)
{
	if (!title_as_known(g)) return;
	join_options(&g->scene.image[zg_geti(g, TITLE_WORDS, R_BMPID)]);
	for (int i = 0; i < 3; i++) {
		const int y = TITLE_FIRST_Y + TITLE_LINE * (i - 1);
		set_height(g, TITLE_WORDS + i, y);
		set_height(g, TITLE_CURSORS + i, y + TITLE_CURSOR_DOWN);
	}
	memcpy(g->obj[TITLE_SPARE], g->obj[TITLE_WORDS + 3], sizeof(g->obj[0]));
	set_height(g, TITLE_SPARE, TITLE_OUR_Y);
	static const int box[4] = { 0, ART_OURS, ART_W, ART_OURS + ART_ROWS };
	static const int source[4] = { R_SRCX, R_SRCY, R_SRCX2, R_SRCY2 };
	static const int drawn[4] = { R_DRAWX1, R_DRAWY1, R_DRAWX2, R_DRAWY2 };
	for (int i = 0; i < 4; i++) {
		zg_seti(g, TITLE_SPARE, source[i], box[i]);
		zg_seti(g, TITLE_SPARE, drawn[i], box[i]);
	}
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
		g->language = (g->language + (by < 0 ? ZG_LANGUAGES - 1 : 1)) % ZG_LANGUAGES;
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
	if (m->lettered != g->loads) {  /* a scene's art is loaded afresh each time */
		m->lettered = g->loads;
		if (g->scene.id == SCENE_TITLE) letter_title(g);
		else letter_pause_picture(g);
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
	if (where) {
		/* In both menus our line is between Quit and the one above it. The
		 * game's cursor stays at the one above while ours is on our line. */
		const int above = where == ON_TITLE ? TITLE_USER_STAGE : 1;     /* paused: Title */
		const int game_at = zg_geti(g, where == ON_TITLE ? TITLE_CHOICE : PAUSE_CURSOR, R_I);
		if (m->on_item) {
			if (pressed & K_UP) {                   /* to the one above, where the game is */
				if (where == ON_TITLE) show_cursor(m, g);
				m->on_item = NONE;
				m->hold = keys;
				m->sound = click(where);
			} else if (pressed & K_DOWN) {          /* the game takes it on to Quit */
				m->on_item = NONE;
				m->hold = 0;
				*game_keys = keys;
			} else if (pressed & CONFIRM) {
				m->open = 1;
				m->row = ROW_LANGUAGE;
				m->sound = click(where);
				return 1;
			}
			return 0;
		}
		if ((game_at == above && (pressed & K_DOWN)) || (game_at == above + 1 && (pressed & K_UP))) {
			m->on_item = where;
			if (where == ON_TITLE) hide_cursor(m, g, TITLE_CURSORS + above);
			m->hold = keys;
			m->sound = click(where);
			if (game_at > above) *game_keys = keys; /* the game goes back one */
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

/* Names from x = 192 and, `gap` further on, their values; both move left when a
 * language's words would otherwise run off the picture. */
static int left_edge(const Surface *dst, int widest)
{
	const int x = dst->w - 16 - widest;
	return x < 192 ? x : 192;
}

static void draw_options(PortMenu *m, const ZgGame *g, Surface *dst)
{
	const char *const *said = zg_languages[g->language].words;
	char music[8];
	const int level = m->music;
	int n = 0;
	if (level >= 100) music[n++] = '1';
	if (level >= 10) music[n++] = (char)('0' + level / 10 % 10);
	music[n++] = (char)('0' + level % 10);
	music[n++] = '%';
	music[n] = 0;

	const char *name[ROWS] = { said[W_LANGUAGE], said[W_MUSIC], said[W_BACK] };
	const char *value[ROWS] = { zg_languages[g->language].name, music, "" };
	words(dst, (dst->w - zg_text_width(30, said[W_OPTIONS])) / 2, 130, 30, gfx_rgb(255, 255, 255), said[W_OPTIONS]);
	int gap = 200, widest = 0;
	for (int row = 0; row < ROWS; row++)
		if (value[row][0] && zg_text_width(30, name[row]) + 32 > gap) gap = zg_text_width(30, name[row]) + 32;
	for (int row = 0; row < ROWS; row++)
		if (gap + zg_text_width(30, value[row]) > widest) widest = gap + zg_text_width(30, value[row]);
	const int x = left_edge(dst, widest);
	for (int row = 0; row < ROWS; row++) {
		const int y = 205 + 52 * row;
		const uint16_t colour = row == m->row ? gfx_rgb(255, 230, 80) : gfx_rgb(255, 255, 255);
		if (row == m->row) words(dst, x - 32, y, 30, colour, ">");
		words(dst, x, y, 30, colour, name[row]);
		words(dst, x + gap, y, 30, colour, value[row]);
	}
	const char *help = said[W_HELP_OPTIONS];
	words(dst, (dst->w - zg_text_width(16, help)) / 2, 390, 16, gfx_rgb(220, 220, 255), help);
}

static void draw_choices(const PortMenu *m, const ZgGame *g, Surface *dst)
{
	static const int word[PICKS] = { W_DEMO, W_REIMAGINED, W_MIRRORED, W_CONTINUE_REIMAGINED,
	                                 W_CONTINUE_MIRRORED, W_BACK };
	const char *const *said = zg_languages[g->language].words;
	int list[PICKS];
	const int n = picks(m, list);
	words(dst, (dst->w - zg_text_width(30, said[W_USER_STAGE])) / 2, 90, 30, gfx_rgb(255, 255, 255),
	      said[W_USER_STAGE]);
	int widest = 0;
	for (int i = 0; i < PICKS; i++)
		if (zg_text_width(30, said[word[i]]) > widest) widest = zg_text_width(30, said[word[i]]);
	const int x = left_edge(dst, widest);
	for (int row = 0; row < n; row++) {
		const int y = 156 + 46 * row;   /* room for six */
		const uint16_t colour = row == m->row ? gfx_rgb(255, 230, 80) : gfx_rgb(255, 255, 255);
		if (row == m->row) words(dst, x - 32, y, 30, colour, ">");
		words(dst, x, y, 30, colour, said[word[list[row]]]);
	}
	const char *help = said[W_HELP_CHOOSER];
	words(dst, (dst->w - zg_text_width(16, help)) / 2, 436, 16, gfx_rgb(220, 220, 255), help);
}

void menu_draw(PortMenu *m, ZgGame *g, Surface *dst)
{
	zg_text_language(g->language);
	if (m->open || m->choosing) {
		if (!m->have_back) {            /* keep the picture, dimmed */
			/* over the title's own words, dim those more */
			gfx_fade(dst, m->choosing || g->scene.id == SCENE_TITLE ? -28 : -20);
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
		if (m->on_item == ON_TITLE) draw_our_cursor(m, g, dst, TITLE_OUR_Y + TITLE_CURSOR_DOWN);
	} else if (m->cursor == PAUSE_CURSOR) {
		const int game_at = zg_geti(g, PAUSE_CURSOR, R_I);
		const int line = m->on_item ? PAUSE_OUR_LINE : game_at >= PAUSE_OUR_LINE ? game_at + 1 : game_at;
		draw_our_cursor(m, g, dst, PAUSE_FIRST_Y + PAUSE_LINE * line);
	}
}
