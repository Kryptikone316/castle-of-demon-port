#include "menu.h"
#include "languages.h"
#include "font_menu.h"

#include <stdio.h>
#include <stdlib.h>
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
       TITLE_X = 256, TITLE_CURSOR_LEFT = 48, TITLE_USER_WIDE = 216,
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
	m->pause_painted = -1;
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
enum { QUIT_TOP = 56, QUIT_ROWS = 17, LINE = 16, LETTER_ROWS = 15, PICTURE_H = 80, PAUSE_W = ZG_PAUSE_W };
typedef char pause_art_fits[ZG_PAUSE_H == PICTURE_H + LINE ? 1 : -1];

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
 * time): the picture is made a line taller, and what the game drew is kept. */
static void prepare_pause(PortMenu *m, ZgGame *g)
{
	if (g->scene.total <= PAUSE_PICTURE || zg_geti(g, PAUSE_PICTURE, R_KIND) != ZG_KIND_CHAR) return;
	const int sx = zg_geti(g, PAUSE_PICTURE, R_SRCX), sy = zg_geti(g, PAUSE_PICTURE, R_SRCY);
	const int h = zg_geti(g, PAUSE_PICTURE, R_SRCY2) - sy;     /* taller in a save made with ours */
	const int bmp = zg_geti(g, PAUSE_PICTURE, R_BMPID);
	if (zg_geti(g, PAUSE_PICTURE, R_SRCX2) - sx != PAUSE_W || (h != PICTURE_H && h != PICTURE_H + LINE)
	    || bmp < 0 || bmp >= g->scene.nimages) return;
	const Surface *art = &g->scene.image[bmp];
	if (sx < 0 || sy < 0 || sx + PAUSE_W > art->w || sy + PICTURE_H + LINE > art->h) return;
	for (int r = 0; r < PICTURE_H + LINE; r++)
		memcpy(&m->pause_art[r * PAUSE_W], &art->px[(sy + r) * art->w + sx], PAUSE_W * sizeof(uint16_t));
	zg_seti(g, PAUSE_PICTURE, R_SRCY2, sy + PICTURE_H + LINE);
	zg_seti(g, PAUSE_PICTURE, R_DRAWY2, sy + PICTURE_H + LINE);
	m->pause_ready = 1;
}

/* In English the game's picture, Quit moved down a line and Options written
 * where it was. Otherwise the picture is left empty: its words are drawn over
 * the finished picture (draw_pause_words), being wider than it. */
static void show_pause(PortMenu *m, ZgGame *g)
{
	const int sx = zg_geti(g, PAUSE_PICTURE, R_SRCX), sy = zg_geti(g, PAUSE_PICTURE, R_SRCY);
	Surface *art = &g->scene.image[zg_geti(g, PAUSE_PICTURE, R_BMPID)];
	const int english = g->language == ZG_ENGLISH;
	for (int r = 0; r < PICTURE_H + LINE; r++) {
		uint16_t *row = &art->px[(sy + r) * art->w + sx];
		if (english) memcpy(row, &m->pause_art[r * PAUSE_W], PAUSE_W * sizeof(uint16_t));
		else memset(row, 0, PAUSE_W * sizeof(uint16_t));
	}
	if (!english) return;
	for (int r = QUIT_ROWS - 1; r >= 0; r--)
		memcpy(&art->px[(sy + QUIT_TOP + LINE + r) * art->w + sx], &m->pause_art[(QUIT_TOP + r) * PAUSE_W],
		       PAUSE_W * sizeof(uint16_t));
	for (int r = 0; r < LINE; r++) memset(&art->px[(sy + QUIT_TOP + r) * art->w + sx], 0, PAUSE_W * sizeof(uint16_t));
	write_options(art, sx + 17, sy + QUIT_TOP + 1);
}

/* ------------------------------- words drawn for the other languages */

enum { FACE_TITLE = 0, FACE_ITEM = 3, FACE_HEADING = 6 };       /* font_menu.h's threes */
enum { WORD_W = 600, WORD_H = 60, WORD_LEFT = 2 };
static uint8_t word[WORD_W * WORD_H];  /* one word's coverage, 0..15 */

static int next_char(const char **s)
{
	const uint8_t *p = (const uint8_t *)*s;
	int c = *p++, extra = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
	if (extra == 2) c &= 15;
	if (extra == 1) c &= 31;
	while (extra-- && *p) c = (c << 6) | (*p++ & 63);
	*s = (const char *)p;
	return c;
}

/* Sets `text` into `word`, its baseline on row `base`; returns its width. */
static int set_word(int face, int language, const char *text, int base)
{
	memset(word, 0, sizeof(word));
	int pen = WORD_LEFT, right = WORD_LEFT;
	while (*text) {
		const int cp = next_char(&text);
		const int set = face + (cp < 0x2e80 ? 0 : language == ZG_CHINESE ? 2 : 1);
		const MenuGlyph *table = menu_faces[set];
		int i = 0;
		while (i < menu_face_count[set] && table[i].code != cp) i++;
		if (i == menu_face_count[set]) continue;
		const MenuGlyph *gl = &table[i];
		for (int r = 0; r < gl->h; r++)
			for (int c = 0; c < gl->w; c++) {
				const int p = r * gl->w + c;
				const int a = (menu_pixels[gl->at + p / 2] >> ((p & 1) * 4)) & 15;
				const int x = pen + gl->x + c, y = base + gl->y + r;
				if (a > 0 && x >= 0 && y >= 0 && x < WORD_W && y < WORD_H && a > word[y * WORD_W + x])
					word[y * WORD_W + x] = (uint8_t)a;
				if (a >= 4 && x + 1 > right) right = x + 1;
			}
		pen += gl->advance;
	}
	return right + 2 < WORD_W ? right + 2 : WORD_W;
}

/* the title's letters are heavier than the fonts': a pixel more across, and
 * for Japanese and Chinese, whose level strokes are thin, one more down */
static int thicken(int wide, int down_too)
{
	if (wide + 1 < WORD_W) wide++;
	for (int y = WORD_H - 1; y >= 0; y--)
		for (int x = wide - 1; x >= 0; x--) {
			uint8_t *p = &word[y * WORD_W + x];
			if (x > 0 && p[-1] > *p) *p = p[-1];
			if (down_too && y > 0 && p[-WORD_W] > *p) *p = p[-WORD_W];
		}
	return wide;
}

static int title_word(int language, const char *text, int base)
{
	return thicken(set_word(FACE_TITLE, language, text, base),
	               language == ZG_JAPANESE || language == ZG_CHINESE);
}

static int inked(int x, int y)
{
	return x >= 0 && y >= 0 && x < WORD_W && y < WORD_H && word[y * WORD_W + x] >= 8;
}

/* how many inked pixels, this one included, lie from x,y towards dx,dy */
static int reach_to(int x, int y, int dx, int dy)
{
	int n = 0;
	while (n < 24 && inked(x + n * dx, y + n * dy)) n++;
	return n;
}

/* The title's hand: pale blue letters lit from above and the left, a strong blue
 * edge below and to the right, and a dark rim. */
static void paint_title_word(Surface *art, int ox, int oy, int wide)
{
	const uint16_t blue = gfx_rgb(56, 56, 248), blue2 = gfx_rgb(80, 80, 248), mid = gfx_rgb(128, 132, 248),
	               lit = gfx_rgb(144, 148, 248), soft = gfx_rgb(168, 168, 248), pale = gfx_rgb(192, 196, 248),
	               high = gfx_rgb(208, 212, 248), rim_lit = gfx_rgb(40, 40, 64), rim_dark = gfx_rgb(16, 16, 64);
	for (int y = 0; y < WORD_H; y++)
		for (int x = 0; x < wide; x++) {
			uint16_t v = 0;
			if (inked(x, y)) {
				const int l = reach_to(x, y, -1, 0), r = reach_to(x, y, 1, 0);
				const int u = reach_to(x, y, 0, -1), d = reach_to(x, y, 0, 1);
				const int across = l + r - 1, tall = u + d - 1;
				if (d <= (tall >= 6 ? 2 : 1)) v = blue;
				else if (r == 1) v = blue;
				else if (r == 2 && across >= 5) v = blue2;
				else if (r == 3 && across >= 7) v = mid;
				else if (l == 1 && across >= 3) v = lit;
				else if (l == 2 && across >= 6) v = soft;
				else if (u == 1) v = pale;
				else if (u == 2 && across > 8) v = soft;
				else if (u == 3 && across > 8) v = mid;
				else v = 2 * l > across ? high : pale;
			} else if (inked(x + 1, y) || inked(x, y + 1) || inked(x + 1, y + 1)) {
				v = rim_lit;
			} else if (inked(x - 1, y) || inked(x, y - 1) || inked(x - 1, y - 1)) {
				v = rim_dark;
			}
			art->px[(oy + y) * art->w + ox + x] = v;
		}
}

/* `much` fifteenths of the way from colour a to colour b */
static uint16_t between(uint16_t a, uint16_t b, int much)
{
	const int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31;
	return (uint16_t)(((ar + ((b >> 11) - ar) * much / 15) << 11)
	                  | ((ag + (((b >> 5) & 63) - ag) * much / 15) << 5) | (ab + ((b & 31) - ab) * much / 15));
}

/* The pause menu's hands: flat letters in a dark outline (its lines), or in
 * yellow bands with a dark shadow (its heading). `top` is the capitals' row.
 * `smooth`: shade the edges, for the many small strokes of Japanese and Chinese. */
static void paint_pause_word(Surface *dst, int x0, int y0, int wide, uint16_t colour, int heading, int top,
                             int smooth)
{
	const uint16_t edge = gfx_rgb(8, 24, 32);
	const uint16_t white = gfx_rgb(248, 248, 240), y1 = gfx_rgb(248, 252, 32),
	               y2 = gfx_rgb(216, 216, 24), y3 = gfx_rgb(176, 180, 16);
	const uint16_t bands[14] = { white, y1, y2, y3, y3, y1, white, white, y1, y2, y3, y3, y3, white };
	for (int y = -1; y <= WORD_H; y++)
		for (int x = -1; x <= wide; x++) {
			const int px = x0 + x, py = y0 + y;
			if (px < 0 || py < 0 || px >= dst->w || py >= dst->h) continue;
			const int cover = x >= 0 && y >= 0 && x < WORD_W && y < WORD_H ? word[y * WORD_W + x] : 0;
			if (smooth ? cover >= 3 : cover >= 8) {
				const int band = y - top < 0 ? 0 : y - top > 13 ? 13 : y - top;
				const uint16_t fill = heading ? bands[band] : colour;
				dst->px[py * dst->w + px] = smooth ? between(edge, fill, cover > 12 ? 15 : cover + 2) : fill;
				continue;
			}
			int near = 0;
			if (heading) {          /* a shadow down and to the right */
				near = inked(x - 1, y - 1) || inked(x - 1, y) || inked(x - 2, y - 1);
			} else {
				for (int dy = -1; dy <= 1 && !near; dy++)
					for (int dx = -1; dx <= 1 && !near; dx++) near = inked(x + dx, y + dy);
			}
			if (near) dst->px[py * dst->w + px] = edge;
		}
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

static void set_across(ZgGame *g, int obj, int x)
{
	zg_seti(g, obj, R_INITX, x);
	zg_setf(g, obj, R_XPOS, (float)x);
	zg_setf(g, obj, R_XNPOS, (float)x);
}

static void set_box(ZgGame *g, int obj, int x0, int y0, int x1, int y1)
{
	const int box[4] = { x0, y0, x1, y1 };
	static const int source[4] = { R_SRCX, R_SRCY, R_SRCX2, R_SRCY2 };
	static const int drawn[4] = { R_DRAWX1, R_DRAWY1, R_DRAWX2, R_DRAWY2 };
	for (int i = 0; i < 4; i++) {
		zg_seti(g, obj, source[i], box[i]);
		zg_seti(g, obj, drawn[i], box[i]);
	}
}

/* the title's lines, from the top, and the object that shows each */
enum { LINES = 5 };
static const int line_object[LINES] = { TITLE_WORDS, TITLE_WORDS + 1, TITLE_WORDS + 2, TITLE_SPARE,
                                        TITLE_WORDS + 3 };
/* room made under the title's picture for the words of the other languages: a
 * box a line, the capitals' feet on its row WORD_BASE, which is the row the
 * game's letters stand on moved down by WORD_ABOVE */
enum { EXTRA_W = WORD_W, WORD_ABOVE = 10, WORD_BASE = WORD_ABOVE + 38 };

/* Once for each load of the title: the picture is made bigger, "Options" is put
 * together in it, and an object like Quit's is made to show our line. */
static void prepare_title(PortMenu *m, ZgGame *g)
{
	if (!title_as_known(g)) return;
	Surface *art = &g->scene.image[zg_geti(g, TITLE_WORDS, R_BMPID)];
	uint16_t *bigger = calloc((size_t)EXTRA_W * (ART_SIDE + LINES * WORD_H), sizeof(uint16_t));
	if (!bigger) return;
	for (int y = 0; y < art->h; y++)
		memcpy(bigger + (size_t)y * EXTRA_W, art->px + (size_t)y * art->w, (size_t)art->w * sizeof(uint16_t));
	free(art->px);
	art->px = bigger;
	art->w = EXTRA_W;
	art->h = ART_SIDE + LINES * WORD_H;
	join_options(art);
	for (int i = 0; i < 4; i++) {           /* the game's own pictures of its words */
		const int obj = TITLE_WORDS + i, line = i < 3 ? i : 4;
		m->title_box[line][0] = zg_geti(g, obj, R_SRCX);
		m->title_box[line][1] = zg_geti(g, obj, R_SRCY);
		m->title_box[line][2] = zg_geti(g, obj, R_SRCX2);
		m->title_box[line][3] = zg_geti(g, obj, R_SRCY2);
	}
	m->title_box[3][0] = 0;
	m->title_box[3][1] = ART_OURS;
	m->title_box[3][2] = ART_W;
	m->title_box[3][3] = ART_OURS + ART_ROWS;
	memcpy(g->obj[TITLE_SPARE], g->obj[TITLE_WORDS + 3], sizeof(g->obj[0]));
	m->title_ready = 1;
}

/* Five lines, Quit and what is under it where the game has them. In English they
 * are the game's pictures; otherwise words of the language, moved left when they
 * are too wide for the game's place. */
static void show_title(PortMenu *m, ZgGame *g)
{
	static const int said[LINES] = { W_START, W_CONTINUE, W_USER_STAGE, W_OPTIONS, W_QUIT };
	Surface *art = &g->scene.image[zg_geti(g, TITLE_WORDS, R_BMPID)];
	const int english = g->language == ZG_ENGLISH;
	int wide[LINES], widest = 0;
	for (int i = 0; i < LINES && !english; i++) {
		wide[i] = title_word(g->language, zg_languages[g->language].words[said[i]], WORD_BASE);
		paint_title_word(art, 0, ART_SIDE + i * WORD_H, wide[i]);
		if (wide[i] > widest) widest = wide[i];
	}
	int x = TITLE_X;
	if (widest > TITLE_USER_WIDE && (640 - widest) / 2 + 16 < x) x = (640 - widest) / 2 + 16;
	if (x < TITLE_CURSOR_LEFT + 4) x = TITLE_CURSOR_LEFT + 4;
	m->title_cursor_x = x - TITLE_CURSOR_LEFT;
	for (int i = 0; i < LINES; i++) {
		const int obj = line_object[i], y = TITLE_FIRST_Y + TITLE_LINE * (i - 1);
		set_across(g, obj, x);
		set_height(g, obj, english ? y : y - WORD_ABOVE);
		if (english)
			set_box(g, obj, m->title_box[i][0], m->title_box[i][1], m->title_box[i][2], m->title_box[i][3]);
		else
			set_box(g, obj, 0, ART_SIDE + i * WORD_H, wide[i], ART_SIDE + (i + 1) * WORD_H);
	}
	/* the game's four cursors: beside its lines, which are our 0, 1, 2 and 4 */
	for (int i = 0; i < 4; i++) {
		const int line = i < 3 ? i : 4;
		set_across(g, TITLE_CURSORS + i, m->title_cursor_x);
		set_height(g, TITLE_CURSORS + i, TITLE_FIRST_Y + TITLE_LINE * (line - 1) + TITLE_CURSOR_DOWN);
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

/* the menus' words, again whenever the language is another */
static void show_language(PortMenu *m, ZgGame *g)
{
	if (m->shown_language == g->language) return;
	m->shown_language = g->language;
	if (m->title_ready) show_title(m, g);
	if (m->pause_ready) show_pause(m, g);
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
		m->title_ready = m->pause_ready = 0;
		m->shown_language = -1;
		if (g->scene.id == SCENE_TITLE) prepare_title(m, g);
		else prepare_pause(m, g);
	}
	show_language(m, g);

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

/* x < 0: where the game has it */
static void draw_our_cursor(PortMenu *m, ZgGame *g, Surface *dst, int x, int y)
{
	const int c = m->cursor;
	const float was_x = zg_getf(g, c, R_XDWPOS), was_y = zg_getf(g, c, R_YDWPOS);
	if (x >= 0) zg_setf(g, c, R_XDWPOS, (float)x);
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

/* the picture's corner is at WORDS_X, WORDS_Y of m->pause_words: longer
 * words than the game's reach out to the left, and the heading above */
enum { WORDS_X = 80, WORDS_Y = 16 };

/* The pause menu in the other languages, laid out as the game's picture has it:
 * the heading, then Resume, Title, Options and Quit, Quit in red. Painted once
 * for each language into m->pause_words. */
static void paint_pause_words(PortMenu *m, const ZgGame *g)
{
	static const int said[4] = { W_RESUME, W_TITLE, W_OPTIONS, W_QUIT };
	/* in the picture: the lines' left edge and the first one's feet, 16 apart;
	 * the heading's middle and feet */
	enum { ITEMS_X = 17, ITEMS_FEET = 38, ITEMS_MIDDLE = 37, HEAD_MIDDLE = 30, HEAD_FEET = 15, FEET = 24 };
	Surface sheet = { ZG_WORDS_W, ZG_WORDS_H, m->pause_words };
	Surface *dst = &sheet;
	const int px = WORDS_X, py = WORDS_Y;
	memset(m->pause_words, 0, sizeof(m->pause_words));
	const char *const *words = zg_languages[g->language].words;
	int widest = 0;
	for (int i = 0; i < 4; i++) {
		const int w = set_word(FACE_ITEM, g->language, words[said[i]], FEET);
		if (w > widest) widest = w;
	}
	const int smooth = g->language == ZG_JAPANESE || g->language == ZG_CHINESE;
	int left = px + ITEMS_MIDDLE - widest / 2;
	if (left > px + ITEMS_X) left = px + ITEMS_X;
	for (int i = 0; i < 4; i++) {
		const int w = set_word(FACE_ITEM, g->language, words[said[i]], FEET);
		paint_pause_word(dst, left - WORD_LEFT, py + ITEMS_FEET + LINE * i - FEET, w,
		                 i == 3 ? gfx_rgb(208, 0, 0) : gfx_rgb(248, 248, 240), 0, 0, smooth);
	}
	const int w = set_word(FACE_HEADING, g->language, words[W_PAUSE], FEET);
	paint_pause_word(dst, px + HEAD_MIDDLE - w / 2, py + HEAD_FEET - FEET, w, 0, 1, FEET - 14, smooth);
	m->pause_shift = left - ITEMS_X - px;
	m->pause_painted = g->language;
}

/* Lays them over the finished picture; returns where the cursor goes. */
static int draw_pause_words(PortMenu *m, const ZgGame *g, Surface *dst)
{
	if (m->pause_painted != g->language) paint_pause_words(m, g);
	const int px = (int)zg_getf(g, PAUSE_PICTURE, R_XDWPOS), py = (int)zg_getf(g, PAUSE_PICTURE, R_YDWPOS);
	const Surface sheet = { ZG_WORDS_W, ZG_WORDS_H, m->pause_words };
	gfx_blit(dst, px - WORDS_X, py - WORDS_Y, &sheet, 0, 0, ZG_WORDS_W, ZG_WORDS_H, 1);
	return px + m->pause_shift;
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
		if (m->on_item == ON_TITLE)
			draw_our_cursor(m, g, dst, m->title_ready ? m->title_cursor_x : -1, TITLE_OUR_Y + TITLE_CURSOR_DOWN);
	} else {
		const int x = m->pause_ready && g->language != ZG_ENGLISH ? draw_pause_words(m, g, dst) : -1;
		if (m->cursor == PAUSE_CURSOR) {
			const int game_at = zg_geti(g, PAUSE_CURSOR, R_I);
			const int line = m->on_item ? PAUSE_OUR_LINE : game_at >= PAUSE_OUR_LINE ? game_at + 1 : game_at;
			draw_our_cursor(m, g, dst, x, PAUSE_FIRST_Y + PAUSE_LINE * line);
		}
	}
}
