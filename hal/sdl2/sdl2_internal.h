/* Shared by the files of the SDL2 backend. */
#ifndef SDL2_INTERNAL_H
#define SDL2_INTERNAL_H

#include <SDL.h>

/* Display the last frame again, e.g. after the window was uncovered. */
void sdl2_video_refresh(void);

/* Give the mouse pointer to the window system, if the game has changed it. */
void sdl2_video_update_cursor(void);

/* Limit a position to the frame buffer. */
void sdl2_video_clamp(int *x, int *y);

#endif
