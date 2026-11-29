/* Clocks, shared by the platforms (all Linux). */
#define _GNU_SOURCE
#include "PHL.h"
#include <errno.h>
#include <time.h>

static int64_t clock_ns(clockid_t c)
{
	struct timespec t;
	clock_gettime(c, &t);
	return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

int64_t PHL_Now(void)        { return clock_ns(CLOCK_MONOTONIC); }
int64_t PHL_ThreadCpu(void)  { return clock_ns(CLOCK_THREAD_CPUTIME_ID); }
int64_t PHL_ProcessCpu(void) { return clock_ns(CLOCK_PROCESS_CPUTIME_ID); }

void PHL_SleepUntil(int64_t ns)
{
	struct timespec t = { (time_t)(ns / 1000000000), (long)(ns % 1000000000) };
	while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, 0) == EINTR) { }
}
