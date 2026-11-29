/* Sound output on the SF3500: see hwaudio.c. */
#ifndef SF3500_HWAUDIO_H
#define SF3500_HWAUDIO_H

#define HWAUDIO_RATE  48000
#define HWAUDIO_CHUNK 480       /* frames the driver takes at a time (10 ms) */
#define HWAUDIO_RING_FRAMES    65536            /* a power of two */
#define HWAUDIO_RING_SOFT_CAP  (HWAUDIO_RING_FRAMES * 3 / 4)

int  hwaudio_init(void);
int  hwaudio_active(void);
/* copies interleaved stereo into the ring without waiting; the frames taken */
int  hwaudio_write(const short *buf, int frames);
/* totals since the start, and the frames now waiting */
void hwaudio_get_stats(unsigned *underruns, unsigned *dropped, unsigned *fill);
void hwaudio_deinit(void);

#endif
