#include "data.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "third_party/stb_image.h"

/* The folder inside caiman.us's archive that holds the game. */
#define ROOT "akumanoshiro/"

static uint8_t *zip;
static long zip_size;
static long cd_offset;
static int cd_count;

/* Read little-endian fields byte by byte: ZIP records are not aligned, and an
 * unaligned load can kill the program on this MIPS CPU (seen on the Nikwi port). */
static uint32_t u16(const uint8_t *p) { return p[0] | (p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return u16(p) | (u16(p + 2) << 16); }

static int ends_with_zip(const char *s)
{
	size_t n = strlen(s);
	return n > 4 && (s[n - 4] == '.') && (s[n - 3] | 32) == 'z' && (s[n - 2] | 32) == 'i' && (s[n - 1] | 32) == 'p';
}

static int load_zip(const char *file)
{
	FILE *f = fopen(file, "rb");
	if (!f) return -1;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n < 22 || n > (64L << 20)) { fclose(f); return -1; }
	uint8_t *buf = malloc((size_t)n);
	if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return -1; }
	fclose(f);
	for (long i = n - 22; i >= 0 && i >= n - 22 - 65535; i--) {
		if (u32(buf + i) != 0x06054b50) continue;
		int count = (int)u16(buf + i + 10);
		long off = (long)u32(buf + i + 16);
		if (off < 0 || off >= n) break;
		zip = buf; zip_size = n; cd_offset = off; cd_count = count;
		/* accept it only if it is this game */
		long size;
		uint8_t *scn = data_load("scene.scn", &size);
		if (scn) {
			free(scn);
			fprintf(stderr, "data: using %s (%d entries)\n", file, count);
			return 0;
		}
		zip = NULL;
		break;
	}
	free(buf);
	return -1;
}

int data_open(const char *path)
{
	if (ends_with_zip(path)) return load_zip(path);
	DIR *d = opendir(path);
	if (!d) return -1;
	struct dirent *e;
	int rc = -1;
	while (rc != 0 && (e = readdir(d)) != NULL) {
		if (!ends_with_zip(e->d_name)) continue;
		char full[1024];
		if (snprintf(full, sizeof(full), "%s/%s", path, e->d_name) < (int)sizeof(full))
			rc = load_zip(full);
	}
	closedir(d);
	return rc;
}

void data_close(void)
{
	free(zip);
	zip = NULL;
}

static int fold(int c)
{
	if (c == '\\') return '/';
	if (c >= 'A' && c <= 'Z') return c + 32;
	return c;
}

uint8_t *data_load(const char *name, long *size)
{
	char want[256];
	size_t k = 0;
	if (!zip) return NULL;
	while (name[0] == '.' && (name[1] == '/' || name[1] == '\\')) name += 2;
	for (const char *s = ROOT; *s && k < sizeof(want) - 1; s++) want[k++] = (char)fold(*s);
	for (; *name && k < sizeof(want) - 1; name++) want[k++] = (char)fold((unsigned char)*name);
	want[k] = 0;

	long p = cd_offset;
	for (int i = 0; i < cd_count; i++) {
		if (p + 46 > zip_size || u32(zip + p) != 0x02014b50) return NULL;
		int method = (int)u16(zip + p + 10);
		long csize = (long)u32(zip + p + 20), usize = (long)u32(zip + p + 24);
		size_t nlen = u16(zip + p + 28);
		long next = p + 46 + (long)nlen + (long)u16(zip + p + 30) + (long)u16(zip + p + 32);
		long local = (long)u32(zip + p + 42);
		if (p + 46 + (long)nlen > zip_size) return NULL;
		if (nlen == k) {
			size_t j = 0;
			while (j < k && fold(zip[p + 46 + j]) == (unsigned char)want[j]) j++;
			if (j == k) {
				if (local < 0 || local + 30 > zip_size || u32(zip + local) != 0x04034b50) return NULL;
				long at = local + 30 + (long)u16(zip + local + 26) + (long)u16(zip + local + 28);
				if (csize < 0 || usize < 0 || usize > (32L << 20) || at + csize > zip_size) return NULL;
				uint8_t *out = malloc((size_t)usize + 1);
				if (!out) return NULL;
				if (method == 0 && csize == usize) {
					memcpy(out, zip + at, (size_t)usize);
				} else if (method != 8 || stbi_zlib_decode_noheader_buffer((char *)out, (int)usize,
				           (const char *)zip + at, (int)csize) != (int)usize) {
					free(out);
					return NULL;
				}
				out[usize] = 0;
				if (size) *size = usize;
				return out;
			}
		}
		p = next;
	}
	return NULL;
}

int data_load_image(const char *name, Surface *out, int keyed)
{
	long n;
	uint8_t *file = data_load(name, &n);
	if (!file) { fprintf(stderr, "data: %s not found\n", name); return -1; }
	int w, h, comp;
	uint8_t *rgb = stbi_load_from_memory(file, (int)n, &w, &h, &comp, 3);
	free(file);
	if (!rgb) { fprintf(stderr, "data: %s: %s\n", name, stbi_failure_reason()); return -1; }
	out->w = w;
	out->h = h;
	out->px = malloc((size_t)w * h * 2);
	if (!out->px) { stbi_image_free(rgb); return -1; }
	for (long i = 0; i < (long)w * h; i++) {
		int r = rgb[i * 3], g = rgb[i * 3 + 1], b = rgb[i * 3 + 2];
		out->px[i] = (keyed && r < 16 && g < 16 && b < 16) ? GFX_KEY : gfx_rgb(r, g, b);
	}
	stbi_image_free(rgb);
	return 0;
}
