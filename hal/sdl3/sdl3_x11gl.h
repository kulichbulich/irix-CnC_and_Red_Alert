/*
** Drawing 8-bit pixels into the window of SDL with OpenGL in colour index mode.
**
** SGI's graphics take the pixels directly from the memory of the program, enlarge
** them by whole factors and look up the colours when they are displayed. X can
** do only the last of these. OpenGL and X11 are loaded at run time; without them,
** or without a visual that fits, the functions fail and the caller uses SDL.
*/
#ifndef SDL3_X11GL_H
#define SDL3_X11GL_H

#include "sdl3_internal.h"

/*
** Before SDL opens the display: if it has a visual with 256 colours that OpenGL
** can draw to, tell SDL to use it for the windows.
*/
void x11gl_choose_visual(void);

/* Returns 0 if the window cannot be drawn to this way. */
int x11gl_open(SDL_Window *window);
void x11gl_close(void);

void x11gl_set_palette(const SDL_Color *colors);

/* Tell the size of the window, before anything is drawn and after each change. */
void x11gl_set_size(int width, int height);

/* Draw pixels to a position in the window, each of them zoom x zoom pixels large. */
void x11gl_draw(const uint8_t *pixels, int pitch, int width, int height, int x, int y, int zoom);
void x11gl_fill(int x, int y, int width, int height, int color);

/* Wait until everything is drawn. */
void x11gl_finish(void);

#endif
