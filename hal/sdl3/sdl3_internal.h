/* Shared by the files of the SDL3 backend. */
#ifndef SDL3_INTERNAL_H
#define SDL3_INTERNAL_H

#include <SDL3/SDL.h>

#include <stdint.h>

#include "hal/video.h"

/* The backend "bench" puts its own functions around these. */
#ifdef HAL_BENCH
#define hal_video_open sdl3_video_open
#define hal_video_framebuffer sdl3_video_framebuffer
#define hal_video_set_palette sdl3_video_set_palette
#define hal_video_present sdl3_video_present
#endif
int sdl3_video_open(const char *title, int width, int height, int scale);
uint8_t *sdl3_video_framebuffer(int *pitch);
void sdl3_video_set_palette(const uint8_t *rgb);
void sdl3_video_present(const HalRect *changed, int count);

/* Display the last frame again, e.g. after the window was uncovered. */
void sdl3_video_refresh(void);

/*
** Convert a position in the window, as events have it, to pixels of the frame
** buffer, limited to the frame buffer.
*/
void sdl3_video_map_mouse(float window_x, float window_y, int *x, int *y);

/*
** For the pointer that the backend draws itself: where the mouse is, in pixels
** of the frame buffer, and whether it is over the window.
*/
void sdl3_video_pointer_moved(int x, int y);
void sdl3_video_pointer_inside(int inside);

/* Draw that pointer at its new place, if it has moved since it was drawn. */
void sdl3_video_pointer_update(void);

#endif
