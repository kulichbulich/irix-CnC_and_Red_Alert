/*
** Virtual clock. It advances only when the game waits, so a run without display
** is as fast as the CPU allows and gives the same result every time.
**
** HAL_SPEED=<n> ties the clock to the real one instead, but runs <n> times as fast.
** Processes that play against each other need this.
**
** The environment variable HAL_LOAD names a file that gets one line per LOAD_US of
** virtual time: its beginning in milliseconds and the CPU time in microseconds the
** program needed for it. This shows the peaks, which an average hides.
*/
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifndef _WIN32
#include <sys/time.h>
#include <unistd.h>
#endif

#include "hal/time.h"
#include "null_internal.h"

/* one game frame at 15 frames per second */
#define LOAD_US 66667

static uint64_t Now;
static uint64_t NextLoad;
static FILE *LoadFile;

static void Record_Load(void)
{
	static clock_t last;
	clock_t now = clock();

	if (!NextLoad) {
		const char *name = getenv("HAL_LOAD");

		LoadFile = name ? fopen(name, "w") : NULL;
	} else if (LoadFile) {
		fprintf(LoadFile, "%lu %.0f\n", (unsigned long)((NextLoad - LOAD_US) / 1000),
			(double)(now - last) * 1000000 / CLOCKS_PER_SEC);
	}
	last = now;
	NextLoad = Now - Now % LOAD_US + LOAD_US;
}

/* 0 = virtual clock */
static unsigned Speed(void)
{
#ifndef _WIN32
	static int speed = -1;

	if (speed < 0) {
		const char *text = getenv("HAL_SPEED");

		speed = text ? atoi(text) : 0;
		if (speed < 0) {
			speed = 0;
		}
	}
	return (unsigned)speed;
#else
	return 0;
#endif
}

static uint64_t Advance(uint64_t us)
{
	uint64_t before = Now;

#ifndef _WIN32
	if (Speed()) {
		static uint64_t start;
		struct timeval tv;
		uint64_t real;

		if (us > 1) {
			usleep((useconds_t)(us / Speed()));
		}
		gettimeofday(&tv, NULL);
		real = (uint64_t)tv.tv_sec * 1000000 + (uint64_t)tv.tv_usec;
		if (!start) {
			start = real;
		}
		if ((real - start) * Speed() > Now) {
			Now = (real - start) * Speed();
		}
	} else
#endif
	Now += us;
	if (Now >= NextLoad) {
		Record_Load();
	}
	return before;
}

void null_advance_us(uint64_t us)
{
	Advance(us);
}

uint64_t null_now_us(void)
{
	return Now;
}

uint64_t hal_ticks_us(void)
{
	/* Some loops do nothing but look at the clock. */
	return Advance(1);
}

uint32_t hal_ticks_ms(void)
{
	return (uint32_t)(hal_ticks_us() / 1000);
}

void hal_sleep_ms(uint32_t ms)
{
	Advance((uint64_t)ms * 1000);
}
