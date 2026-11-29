/* Reads the game straight from the author's original, unchanged ZIP archive. */
#ifndef DATA_H
#define DATA_H

#include <stdint.h>
#include "gfx.h"

/* Opens the archive. `path` may be a .zip or a folder holding one. 0 on success. */
int data_open(const char *path);
void data_close(void);

/* A file inside the game folder, e.g. "pct/map.png" or ".\\STAGE1\\STAGE1.MAP":
 * case and slash direction do not matter. Returns malloc'd bytes or NULL. */
uint8_t *data_load(const char *name, long *size);

/* A PNG from the archive as RGB565. With `keyed`, near-black becomes GFX_KEY;
 * without it, the colours are kept as they are. 0 on success. */
int data_load_image(const char *name, Surface *out, int keyed);

#endif
