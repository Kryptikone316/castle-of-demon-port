/* Sign messages (ZGE's msg_* and show_msg commands).
 *
 * The original draws text with Windows fonts into the picture of the object that
 * runs the script; its hit box is the text area, and with the background flag
 * the next image of the scene is the board behind the text. We draw the same
 * way with our own baked font, wrapping lines that are too long for it.
 * Message files are cp932 text: "%%" ends a message, "%p" waits and starts a
 * new page, "%s" waits, "%fl" "%fm" "%fs" pick large, normal and small text. */
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font_msg.h"
#include "languages.h"

/* the states of the work variable, as ZGE defines them */
enum { MSG_RESET = -1, MSG_TYPING = 0, MSG_PAGE = 1, MSG_PAUSE = 2, MSG_END = 3 };

/* The font is the Japanese cut. Chinese writes some characters differently, and
 * the cut lacks some Polish and Turkish letters (a second font draws all of those
 * two languages' Latin, so that no word mixes the two). */
static const MsgGlyph *forms[MSG_SIZES];
static int forms_count;

void zg_text_language(int language)
{
	const int chinese = language == ZG_CHINESE;
	const int latin = language == ZG_POLISH || language == ZG_TURKISH;
	for (int s = 0; s < MSG_SIZES; s++)
		forms[s] = chinese ? msg_glyphs_zh[s] : latin ? msg_glyphs_latin[s] : NULL;
	forms_count = chinese ? MSG_GLYPHS_ZH : latin ? MSG_GLYPHS_LATIN : 0;
}

static const MsgGlyph *find_glyph(const MsgGlyph *table, int count, int cp)
{
	int lo = 0, hi = count - 1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (table[mid].code == cp) return &table[mid];
		if (table[mid].code < cp) lo = mid + 1;
		else hi = mid - 1;
	}
	return NULL;
}

static const MsgGlyph *glyph(int size, int cp)
{
	if (forms_count) {
		const MsgGlyph *gl = find_glyph(forms[size], forms_count, cp);
		if (gl) return gl;
	}
	return find_glyph(msg_glyphs[size], MSG_GLYPHS, cp);
}

static int from_cp932(int code)
{
	int lo = 0, hi = MSG_CP932 - 1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (msg_cp932[mid][0] == code) return msg_cp932[mid][1];
		if (msg_cp932[mid][0] < code) lo = mid + 1;
		else hi = mid - 1;
	}
	return '?';
}

/* ------------------------------------------------------------- the text */

static int append(uint16_t *out, int n, int max, int cp)
{
	if (n < max) out[n] = (uint16_t)cp;
	return n < max ? n + 1 : n;
}

/* The game's text, decoded to Unicode. Its welcome message names PC keys (and
 * has jump and attack the wrong way round); those three lines are replaced with
 * the handheld's buttons. A fourth names the title's "Continue", which is in
 * Japanese on the port's Japanese title. */
static int decode_cp932(const uint8_t *in, long len, uint16_t *out, int max)
{
	/* cp932 for the replacement lines */
	static const struct { const char *starts, *becomes; } lines[] = {
		{ "Shift", "A\x83\x7b\x83\x5e\x83\x93\x82\xc5\x83\x57\x83\x83\x83\x93\x83\x76" },
		{ "Z\x83\x4c\x81\x5b", "B\x83\x7b\x83\x5e\x83\x93\x82\xc5\x8d\x55\x8c\x82" },
		{ "X\x83\x4c\x81\x5b", "START\x82\xc5\x83\x7c\x81\x5b\x83\x59" },
		{ "\x83\x8d\x81[\x83h", "\x83\x8d\x81[\x83h\x82\xcd\x83^\x83""C\x83g\x83\x8b\x89\xe6\x96\xca\x82\xc5\x81u\x82\xc2\x82\xc3\x82\xab\x82\xa9\x82\xe7\x81v%p" },   /* the page ends here */
	};
	int n = 0, line_start = 1;
	for (long i = 0; i < len; ) {
		if (line_start) {
			for (unsigned k = 0; k < sizeof(lines) / sizeof(lines[0]); k++) {
				size_t m = strlen(lines[k].starts);
				if (i + (long)m <= len && !memcmp(in + i, lines[k].starts, m)) {
					const uint8_t *r = (const uint8_t *)lines[k].becomes;
					while (*r) {
						if (*r >= 0x81) { n = append(out, n, max, from_cp932(r[0] << 8 | r[1])); r += 2; }
						else n = append(out, n, max, *r++);
					}
					while (i < len && in[i] != '\r' && in[i] != '\n') i++;
					break;
				}
			}
			line_start = 0;
			continue;
		}
		int c = in[i];
		if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc)) {
			if (i + 1 >= len) break;
			n = append(out, n, max, from_cp932(c << 8 | in[i + 1]));
			i += 2;
		} else {
			if (c != '\r') n = append(out, n, max, c);
			if (c == '\n') line_start = 1;
			i++;
		}
	}
	return n;
}

static int decode_utf8(const uint8_t *in, long len, uint16_t *out, int max)
{
	int n = 0;
	for (long i = 0; i < len; ) {
		int c = in[i], extra = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
		if (i + extra >= len) break;
		int cp = extra == 2 ? ((c & 15) << 12) : extra == 1 ? ((c & 31) << 6) : c;
		if (extra == 2) cp |= ((in[i + 1] & 63) << 6) | (in[i + 2] & 63);
		if (extra == 1) cp |= in[i + 1] & 63;
		i += extra + 1;
		if (cp != '\r' && cp != 0xfeff) n = append(out, n, max, cp);
	}
	return n;
}

/* <lang_dir>/<scene folder>.<code>.txt, if it is there */
static int load_translation(ZgGame *g, const char *code)
{
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s.%s.txt", g->lang_dir, g->scene.text_name, code);
	FILE *f = fopen(path, "rb");
	if (!f) {
		fprintf(stderr, "text: no %s\n", path);
		return 0;
	}
	static uint8_t buf[ZG_TEXT_MAX * 3];
	long n = (long)fread(buf, 1, sizeof(buf), f);
	fclose(f);
	g->msg.length = decode_utf8(buf, n, g->msg.text, ZG_TEXT_MAX);
	return 1;
}

/* The current scene's messages in the chosen language: the port's translation
 * if there is one, else its English one, else the game's own Japanese. */
static void load_text(ZgGame *g)
{
	ZgMessage *m = &g->msg;
	m->text_scene = g->scene.id;
	m->length = 0;
	const char *code = zg_languages[g->language].file;
	if (code && g->lang_dir && g->scene.text_name[0]) {
		if (load_translation(g, code)) return;
		if (g->language != ZG_ENGLISH && load_translation(g, zg_languages[ZG_ENGLISH].file)) return;
	}
	if (g->scene.text)
		m->length = decode_cp932(g->scene.text, g->scene.text_len, m->text, ZG_TEXT_MAX);
}

static int message_start(const ZgMessage *m, int id)
{
	int at = 0;
	while (id > 0 && at + 1 < m->length) {
		if (m->text[at] == '%' && m->text[at + 1] == '%') { id--; at += 2; }
		else at++;
	}
	return id > 0 ? m->length : at;
}

/* ------------------------------------------------------------- drawing */

static void draw_glyph(Surface *s, int x, int y, const MsgGlyph *gl, uint16_t colour)
{
	const int cr = colour >> 11, cg = (colour >> 5) & 63, cb = colour & 31;
	for (int j = 0; j < gl->h; j++)
		for (int i = 0; i < gl->w; i++) {
			int p = j * gl->w + i;
			int a = (msg_pixels[gl->at + p / 2] >> ((p & 1) * 4)) & 15;
			int px = x + gl->x + i, py = y + gl->y + j;
			if (!a || px < 0 || py < 0 || px >= s->w || py >= s->h) continue;
			uint16_t *d = s->px + (size_t)py * s->w + px;
			int r = *d >> 11, gg = (*d >> 5) & 63, b = *d & 31;
			uint16_t v = (uint16_t)(((r + (cr - r) * a / 15) << 11) | ((gg + (cg - gg) * a / 15) << 5)
			                        | (b + (cb - b) * a / 15));
			*d = v == GFX_KEY ? 1 : v;
		}
}

static Surface *board(ZgGame *g, int obj)
{
	int bmp = zg_geti(g, obj, R_BMPID);
	return bmp >= 0 && bmp < g->scene.nimages ? &g->scene.image[bmp] : NULL;
}

static void new_page(ZgGame *g, int obj)
{
	ZgMessage *m = &g->msg;
	Surface *s = board(g, obj);
	int behind = zg_geti(g, obj, R_BMPID) + 1;
	if (s) {
		if (m->background && behind < g->scene.nimages && g->scene.image[behind].w == s->w
		    && g->scene.image[behind].h == s->h)
			memcpy(s->px, g->scene.image[behind].px, (size_t)s->w * s->h * 2);
		else
			memset(s->px, 0, (size_t)s->w * s->h * 2);
	}
	m->x = 0;
	m->y = 0;
	m->line = 0;
}

static int size_index(const ZgMessage *m, int want)
{
	(void)m;
	return want >= 24 ? 2 : want >= 13 ? 1 : 0;
}

static void end_line(ZgMessage *m)
{
	m->y += (m->line ? m->line : msg_font_px[size_index(m, m->size)]) + m->spacing;
	m->x = 0;
	m->line = 0;
}

/* width of the word starting at `at`, for wrapping Latin text */
static int word_width(const ZgMessage *m, int at, int size)
{
	int w = 0;
	while (at < m->length) {
		int cp = m->text[at];
		if (cp == ' ' || cp == '\n' || cp == '%' || cp >= 0x2000) break;
		const MsgGlyph *gl = glyph(size, cp);
		if (gl) w += gl->advance;
		at++;
	}
	return w;
}

/* Type up to `count` more characters; returns the new state. */
static int type_some(ZgGame *g, int obj, int count)
{
	ZgMessage *m = &g->msg;
	Surface *s = board(g, obj);
	const int left = zg_geti(g, obj, 0x134), top = zg_geti(g, obj, 0x138);
	const int width = zg_geti(g, obj, 0x13c) - left, height = zg_geti(g, obj, 0x140) - top;
	while (count > 0) {
		if (m->pos >= m->length) return MSG_END;
		int cp = m->text[m->pos];
		if (cp == '%' && m->pos + 1 < m->length) {
			int next = m->text[m->pos + 1];
			if (next == '%') return MSG_END;
			if (next == 'p') { m->pos += 2; m->new_page = 1; return MSG_PAGE; }
			if (next == 's') { m->pos += 2; return MSG_PAUSE; }
			if (next == 'f' && m->pos + 2 < m->length) {
				int f = m->text[m->pos + 2];
				if (f == 'l') m->now = m->big;
				else if (f == 's') m->now = m->small;
				else if (f == 'm') m->now = m->size;
				m->pos += 3;
				continue;
			}
			m->pos += 2;
			continue;
		}
		if (cp == '\n') {
			end_line(m);
			m->pos++;
			continue;
		}
		int size = size_index(m, m->now);
		const MsgGlyph *gl = glyph(size, cp);
		if (!gl) { m->pos++; continue; }
		int need = gl->advance;
		if (cp != ' ' && cp < 0x2000 && (m->pos == 0 || m->text[m->pos - 1] == ' '))
			need = word_width(m, m->pos, size);
		if (m->x > 0 && m->x + need > width && cp != ' ') end_line(m);
		const int px = msg_font_px[size];
		if (s && m->y + px <= height + 4) {
			if (m->shadow) draw_glyph(s, left + m->x + 1, top + m->y + 1, gl, m->shade);
			draw_glyph(s, left + m->x, top + m->y, gl, m->colour);
		}
		m->x += gl->advance;
		if (px > m->line) m->line = px;
		m->pos++;
		count--;
	}
	/* if only the end of the message is left, say so now */
	if (m->pos + 1 < m->length && m->text[m->pos] == '%' && m->text[m->pos + 1] == '%') return MSG_END;
	return MSG_TYPING;
}

/* ------------------------------------------- text for the port's menus */

static int next_utf8(const char **s)
{
	const uint8_t *p = (const uint8_t *)*s;
	int c = *p++, extra = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
	if (extra == 2) c &= 15;
	if (extra == 1) c &= 31;
	while (extra-- && *p) c = (c << 6) | (*p++ & 63);
	*s = (const char *)p;
	return c;
}

int zg_text_width(int pixels, const char *text)
{
	ZgMessage none;
	const int size = size_index(&none, pixels);
	int w = 0;
	while (*text) {
		const MsgGlyph *gl = glyph(size, next_utf8(&text));
		if (gl) w += gl->advance;
	}
	return w;
}

void zg_text(Surface *dst, int x, int y, int pixels, uint16_t colour, const char *text)
{
	ZgMessage none;
	const int size = size_index(&none, pixels);
	while (*text) {
		const MsgGlyph *gl = glyph(size, next_utf8(&text));
		if (!gl) continue;
		draw_glyph(dst, x, y, gl, colour);
		x += gl->advance;
	}
}

/* ------------------------------------------------------------ commands */

void zg_msg_setting(ZgGame *g, int op, int a, int b, int c)
{
	ZgMessage *m = &g->msg;
	switch (op) {
	case 131:       /* msg_font: face, size (0 = 24), style */
		m->size = b ? b : 24;
		break;
	case 132:       /* msg_color */
		m->colour = gfx_rgb(a, b, c);
		break;
	case 168:       /* msg_set: characters a frame, extra line spacing, background */
		m->per_frame = a > 0 ? a : 1;
		m->spacing = b;
		m->background = c;
		break;
	case 169:       /* msg_char_set: large size, small size, decoration */
		m->big = a;
		m->small = b;
		m->shadow = c != 0;
		break;
	case 171:       /* msg_shcolor */
		m->shade = gfx_rgb(a, b, c);
		break;
	}
}

/* The msg_* settings are not part of a save, and a script sets them only the
 * first time it ever runs. So after Continue in a fresh run of the program they
 * are missing, which would type nothing and leave the game stopped for good:
 * they are read back from the showing object's own script. */
static void recover_settings(ZgGame *g, int obj)
{
	const int script = zg_geti(g, obj, R_SCRIPTID);
	if (script > 0 && script < g->scene.total) {
		const int32_t *line = g->obj[script] + 1;       /* after the state word */
		for (int k = 0; k < ZG_SCRIPT_LINES; k++, line += 5) {
			const int op = line[0];
			if (op == 131 || op == 132 || op == 168 || op == 169 || op == 171)
				zg_msg_setting(g, op, line[2], line[3], line[4]);
		}
	}
	/* never without these two */
	if (g->msg.per_frame <= 0) g->msg.per_frame = 1;
	if (g->msg.size <= 0) g->msg.size = 24;
}

/* show_msg: message `id`, state kept in the script variable `state_var`. */
void zg_msg_show(ZgGame *g, int obj, int id, int state_var)
{
	ZgMessage *m = &g->msg;
	if (m->per_frame <= 0) recover_settings(g, obj);
	int state = (int)zg_var_get(g, obj, state_var);
	if (state == MSG_RESET || !m->open || m->id != id || m->obj != obj || m->text_scene != g->scene.id) {
		load_text(g);
		if (zg_mirrored(g))     /* "the boss's room is that way" points the other way */
			for (int i = 0; i < m->length; i++) {
				if (m->text[i] == 0x2190) m->text[i] = 0x2192;
				else if (m->text[i] == 0x2192) m->text[i] = 0x2190;
			}
		m->open = 1;
		m->id = id;
		m->obj = obj;
		m->pos = message_start(m, id);
		m->now = m->size;
		m->new_page = 0;
		new_page(g, obj);
		state = MSG_TYPING;
	}
	zg_text_language(g->language);
	if (state == MSG_TYPING) {
		if (m->new_page) {
			m->new_page = 0;
			new_page(g, obj);
		}
		state = type_some(g, obj, m->per_frame);
	}
	zg_var_set(g, obj, state_var, (float)state);
}
