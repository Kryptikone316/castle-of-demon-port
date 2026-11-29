/* Datafrog SF3500 sound: a thread asks the mixer for just enough to keep
 * TARGET frames waiting in the output ring. */
#include "../PHL.h"
#include "hwaudio.h"

#include <pthread.h>
#include <stdio.h>
#include <time.h>

/* 60 ms: the delay added to every effect, and how long this thread may be kept
 * waiting before the sound breaks up */
#define TARGET (HWAUDIO_RATE * 6 / 100)
#define BLOCK  HWAUDIO_CHUNK

static void (*mixer)(int16_t *stereo, int frames);
static pthread_t thread;
static volatile int running;
static pthread_mutex_t stat_lock = PTHREAD_MUTEX_INITIALIZER;
static int64_t used_cpu;
static unsigned start_underruns;

static void fill(void)
{
	static int16_t block[BLOCK * 2];
	unsigned waiting = 0;
	hwaudio_get_stats(NULL, NULL, &waiting);
	while (waiting < TARGET) {
		mixer(block, BLOCK);
		const int taken = hwaudio_write(block, BLOCK);
		if (taken <= 0) break;
		waiting += (unsigned)taken;
	}
}

static void *pump(void *unused)
{
	(void)unused;
	struct timespec next;
	clock_gettime(CLOCK_MONOTONIC, &next);
	while (running) {
		next.tv_nsec += 10000000;
		if (next.tv_nsec >= 1000000000) { next.tv_nsec -= 1000000000; next.tv_sec++; }
		clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
		fill();
		const int64_t cpu = PHL_ThreadCpu();
		pthread_mutex_lock(&stat_lock);
		used_cpu = cpu;
		pthread_mutex_unlock(&stat_lock);
	}
	return NULL;
}

int PHL_AudioStart(void (*mix)(int16_t *stereo, int frames))
{
	if (hwaudio_init() != 0) return -1;
	mixer = mix;
	fill();
	/* the output thread may run dry before the first fill: not counted */
	hwaudio_get_stats(&start_underruns, NULL, NULL);
	running = 1;
	if (pthread_create(&thread, NULL, pump, NULL) != 0) {
		running = 0;
		hwaudio_deinit();
		return -1;
	}
	return 0;
}

void PHL_AudioStop(void)
{
	if (!running) return;
	running = 0;
	pthread_join(thread, NULL);
	hwaudio_deinit();
}

void PHL_AudioStats(PhlAudioStats *out)
{
	unsigned underruns = 0, dropped = 0;
	if (running) hwaudio_get_stats(&underruns, &dropped, NULL);
	out->underruns = running ? underruns - start_underruns : 0;
	out->dropped = dropped;
	pthread_mutex_lock(&stat_lock);
	out->mix_cpu_ns = used_cpu;
	pthread_mutex_unlock(&stat_lock);
}
