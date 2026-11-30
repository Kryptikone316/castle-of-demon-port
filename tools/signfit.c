/* signfit <game.zip> <translations folder> [pictures folder] : types out every sign
 * message of stage 1 in every language, as the game does, and reports what does not
 * fit: lines that would fall off the board, and lines that begin with a closing mark
 * (these two fail), and lines the board's width wrapped (to be looked at: a break set
 * in the translation often reads better). With a folder, each page is also saved there as <code>-<message>-<page>.ppm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "engine.h"
#include "languages.h"

enum { MESSAGES = 11, STATE = 331 };   /* STATE: a variable of the object's own for show_msg */

static ZgGame g;
static uint16_t px[640 * 480];
static Surface screen = { 640, 480, px };

static int closing(int c)
{
	static const int marks[] = { 0x3002, 0x3001, 0xff0c, 0xff01, 0xff1f, 0xff1a, 0xff1b, 0xff09,
	                             0x300d, '!', '?', ':', ';', ',', '.', ')' };
	for (unsigned i = 0; i < sizeof(marks) / sizeof(marks[0]); i++)
		if (marks[i] == c) return 1;
	return 0;
}

static void put_utf8(int u)
{
	if (u < 0x80) putchar(u);
	else if (u < 0x800) { putchar(0xc0 | (u >> 6)); putchar(0x80 | (u & 63)); }
	else { putchar(0xe0 | (u >> 12)); putchar(0x80 | ((u >> 6) & 63)); putchar(0x80 | (u & 63)); }
}

static void save(const char *dir, const char *code, int id, int page, const Surface *s)
{
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s-%02d-%d.ppm", dir, code, id, page);
	FILE *f = fopen(path, "wb");
	if (!f) return;
	fprintf(f, "P6\n%d %d\n255\n", s->w, s->h);
	for (int i = 0; i < s->w * s->h; i++) {
		const unsigned v = s->px[i];
		fputc((v >> 11) << 3, f); fputc(((v >> 5) & 63) << 2, f); fputc((v & 31) << 3, f);
	}
	fclose(f);
}

int main(int argc, char **argv)
{
	if (argc < 3 || data_open(argv[1]) || zg_game_start(&g, 1)) return 2;
	g.save_dir = "/nonexistent";
	g.lang_dir = argv[2];
	if (zg_change_scene(&g, 5)) return 2;
	for (int i = 0; i < 100; i++) zg_game_step(&g, 0, &screen);
	/* stand the knight at a sign and press up, to find the object that shows it */
	int sign = -1;
	for (int e = 150; e < g.scene.total && sign < 0; e++)
		if (zg_geti(&g, e, R_KIND) == ZG_KIND_CHAR && zg_geti(&g, e, R_SCRIPTID) == 63) sign = e;
	for (int t = 0; t < 400 && !g.msg.open; t++) {
		zg_setf(&g, 130, R_XNPOS, (float)zg_geti(&g, sign, R_INITX));
		zg_setf(&g, 130, R_YNPOS, (float)zg_geti(&g, sign, R_INITY));
		zg_game_step(&g, t % 20 < 5 ? K_UP : 0, &screen);
	}
	if (!g.msg.open) { fprintf(stderr, "no sign opened\n"); return 2; }
	const int obj = g.msg.obj;
	const int left = zg_geti(&g, obj, 0x134), top = zg_geti(&g, obj, 0x138);
	const int width = zg_geti(&g, obj, 0x13c) - left, height = zg_geti(&g, obj, 0x140) - top;
	const int bmp = zg_geti(&g, obj, R_BMPID);
	int all_wrong = 0;
	for (int lang = 0; lang < ZG_LANGUAGES; lang++) {
		int wrong = 0, wraps = 0, tallest = 0, widest = 0, pages = 0;
		for (int id = 0; id < MESSAGES; id++) {
			g.language = lang;
			g.msg.open = 0;
			g.msg.per_frame = 1;
			zg_var_set(&g, obj, STATE, -1.0f);
			int page = 0, state = 0, last_y = -1, message_at = 0;
			for (int k = 0; k < 3000; k++) {
				const int before = g.msg.open ? g.msg.pos : -1;
				zg_msg_show(&g, obj, id, STATE);
				g.msg.per_frame = 1;
				state = (int)zg_var_get(&g, obj, STATE);
				if (k == 0) message_at = 0;
				const ZgMessage *m = &g.msg;
				/* the letter this step typed, if it typed one */
				const int at = m->pos - 1;
				if (m->pos > (before < 0 ? message_at : before) && at >= 0 && m->text[at] != '\n'
				    && m->text[at] != '%' && !(at >= 1 && m->text[at - 1] == '%')
				    && !(at >= 2 && m->text[at - 2] == '%' && m->text[at - 1] == 'f') && state == 0) {
					const int cp = m->text[at];
					if (m->y + m->line > tallest) tallest = m->y + m->line;
					if (cp != ' ' && m->x > widest) widest = m->x;
					if (m->y + m->line > height + 4 && !wrong++)
						printf("  %s message %d: falls off the board\n", zg_languages[lang].code, id);
					if (last_y >= 0 && m->y > last_y) {     /* a new line: did the text ask for it? */
						int p = at - 1;
						while (p >= 2 && m->text[p - 2] == '%' && m->text[p - 1] == 'f') p -= 3;
						if (!(p < 0 || m->text[p] == '\n' || (p >= 1 && m->text[p - 1] == '%'))) {
							printf("  %s message %d: the width broke a line%s before \"", zg_languages[lang].code, id,
							       closing(cp) ? " AT A CLOSING MARK" : "");
							for (int c = at; c < m->length && c < at + 20 && m->text[c] != '\n' && m->text[c] != '%'; c++)
								put_utf8(m->text[c]);
							printf("\"\n");
							if (closing(cp)) wrong++;
							else wraps++;
						}
					}
					last_y = m->y;
				}
				if (state != 0) {
					if (state == 1 || state == 3) {
						if (argc > 3) save(argv[3], zg_languages[lang].code, id, page, &g.scene.image[bmp]);
						pages++;
						page++;
					}
					if (state == 3) break;
					zg_var_set(&g, obj, STATE, 0.0f);
				}
			}
			if (state != 3) { printf("  %s message %d never ended\n", zg_languages[lang].code, id); wrong++; }
		}
		printf("%-6s %d pages; lowest line ends at %d of %d, widest %d of %d; %d lines wrapped: %s\n",
		       zg_languages[lang].code, pages, tallest, height, widest, width, wraps, wrong ? "SEE ABOVE" : "fits");
		all_wrong += wrong;
	}
	return all_wrong != 0;
}
