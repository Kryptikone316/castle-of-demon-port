/* The game's sound: the effects (WAV) and music (MP3) from its own archive,
 * mixed to 48 kHz. Portable; the platform only has to ask for samples. */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>
#include "engine.h"

#define SOUND_RATE 48000

/* After data_open: lists every scene's sounds and decodes the effects. */
int  sound_open(void);
void sound_close(void);

/* What a script asked for (from the thread that runs the game). */
void sound_event(const AudioEvent *e);
void sound_set_music_level(int percent);        /* the player's setting */

/* The next `frames` of stereo sound (from the audio thread). Both channels get
 * the same signal: the handheld's speakers play only the right one. */
void sound_mix(int16_t *stereo, int frames);

/* since the last call: most effects at once, and samples that hit the limit */
void sound_stats(int *voices_max, long *clipped);

#endif
