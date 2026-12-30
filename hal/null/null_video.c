/* HAL video in memory. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/video.h"
#include "null_internal.h"

static uint8_t *Pixels;
static uint8_t Palette[768];
static int Width, Height;

const char *hal_last_error(void)
{
	return "not available in the null backend";
}

void hal_show_error(const char *title, const char *text)
{
	fprintf(stderr, "%s: %s\n", title, text);
}

int hal_video_open(const char *title, int width, int height, int scale)
{
	(void)title; (void)scale;
	if (!Pixels) {
		Pixels = (uint8_t *)calloc((size_t)width, (size_t)height);
		Width = width;
		Height = height;
	}
	return Pixels != NULL;
}

void hal_video_close(void)
{
	free(Pixels);
	Pixels = NULL;
}

uint8_t *hal_video_framebuffer(int *pitch)
{
	if (pitch) {
		*pitch = Width;
	}
	return Pixels;
}

void hal_video_set_palette(const uint8_t *rgb)
{
	memcpy(Palette, rgb, sizeof(Palette));
}

void hal_video_present(const HalRect *changed, int count)
{
	(void)changed;
	(void)count;
	null_advance_us(1000);
}

int hal_video_set_cursor(const uint8_t *pixels, int width, int height, int hot_x, int hot_y)
{
	(void)pixels; (void)width; (void)height; (void)hot_x; (void)hot_y;
	return 1;
}

void hal_video_show_cursor(int show)
{
	(void)show;
}

void hal_video_grab_mouse(int grab)
{
	(void)grab;
}

void null_video_draw(int on)
{
	(void)on;
}

void null_video_mark(const char *name)
{
	(void)name;
}

void null_video_size(int *width, int *height)
{
	*width = Width;
	*height = Height;
}

int null_video_save(const char *name)
{
	return Pixels && null_write_bmp(name, Pixels, Palette, Width, Height);
}
