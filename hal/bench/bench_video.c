/*
** The backend "bench": the picture goes to the display through SDL3, but the
** clock, the input and the sound are those of the null backend. The game
** displays exactly the same frames on every machine and with every way of
** drawing, as fast as the machine can, so the real time of a script (see
** null_input.c) is what these frames cost.
**
** The command "mark <name>" of the script prints one line about the time since
** the last mark. All times are in milliseconds:
**
**   battle: 1200 pictures in 34000 ms, cpu 32000, display 9000 (7.50 each)
**
** "display" is the time spent in hal_video_present(). The CPU time does not
** include that of the X server.
*/
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifndef _WIN32
#include <sys/time.h>
#endif

#include "hal/input.h"
#include "hal/video.h"
#include "../null/null_internal.h"
#include "../sdl3/sdl3_internal.h"

static uint8_t *Pixels;
static uint8_t Palette[768];
static int Width, Height;
static int Hidden;

static int Pictures;
static double DisplayTime, MarkTime, MarkCpu;

static double Real_Time(void)
{
#ifdef _WIN32
	return (double)clock() * 1000 / CLOCKS_PER_SEC;
#else
	struct timeval now;

	gettimeofday(&now, NULL);
	return (double)now.tv_sec * 1000 + (double)now.tv_usec / 1000;
#endif
}

int hal_video_open(const char *title, int width, int height, int scale)
{
	if (!sdl3_video_open(title, width, height, scale)) {
		return 0;
	}
	Pixels = sdl3_video_framebuffer(NULL);
	Width = width;
	Height = height;
	MarkTime = Real_Time();
	return 1;
}

uint8_t *hal_video_framebuffer(int *pitch)
{
	return sdl3_video_framebuffer(pitch);
}

void hal_video_set_palette(const uint8_t *rgb)
{
	memcpy(Palette, rgb, sizeof(Palette));
	sdl3_video_set_palette(rgb);
}

void hal_video_present(const HalRect *changed, int count)
{
	if (!Hidden) {
		SDL_Event event;
		double start = Real_Time();

		sdl3_video_present(changed, count);
		DisplayTime += Real_Time() - start;
		Pictures++;

		/* The window system wants an answer now and then. */
		while (SDL_PollEvent(&event)) {
			if (event.type == SDL_EVENT_WINDOW_EXPOSED || event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
				sdl3_video_refresh();
			}
		}
	}
	null_advance_us(1000);
}

void null_video_draw(int on)
{
	Hidden = !on;
	if (on) {
		sdl3_video_present(NULL, 0);
	}
}

void null_video_mark(const char *name)
{
	double now = Real_Time();
	double cpu = (double)clock() * 1000 / CLOCKS_PER_SEC;

	fprintf(stderr, "%s: %d pictures in %.0f ms, cpu %.0f, display %.0f (%.2f each)\n", name, Pictures,
		now - MarkTime, cpu - MarkCpu, DisplayTime, Pictures ? DisplayTime / Pictures : 0.0);
	Pictures = 0;
	DisplayTime = 0;
	MarkTime = now;
	MarkCpu = cpu;
}

int null_video_save(const char *name)
{
	return Pixels && null_write_bmp(name, Pixels, Palette, Width, Height);
}
