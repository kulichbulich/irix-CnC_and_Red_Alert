/*
** Video: one window with an 8-bit palettised frame buffer.
**
** The frame buffer belongs to the backend, so that a backend for an 8-bit
** display can let the game draw directly into the memory that is displayed.
*/
#ifndef HAL_VIDEO_H
#define HAL_VIDEO_H

#include "platform.h"

HAL_BEGIN_C

/*
** width and height are the size of the frame buffer. The window is scale times
** larger, or as large as fits on the display; a backend may ignore the scale.
** Mouse positions are always in pixels of the frame buffer.
** Returns 0 on failure; hal_last_error() has the reason.
*/
int hal_video_open(const char *title, int width, int height, int scale);
void hal_video_close(void);

/*
** The pixels of the window. The address is constant from hal_video_open() to
** hal_video_close(). *pitch is the distance between two lines in bytes.
*/
uint8_t *hal_video_framebuffer(int *pitch);

/* 256 colours, 3 bytes each (red, green, blue), 0 to 255. */
void hal_video_set_palette(const uint8_t *rgb);

typedef struct HalRect {
	int x, y, w, h;
} HalRect;

/*
** Display the frame. The rectangles are the parts of the frame buffer that have
** changed since the last time; there may be none, after a change of the palette.
** They do not overlap. If changed is NULL, everything may have changed. May wait
** for the display.
*/
void hal_video_present(const HalRect *changed, int count);

/*
** Mouse pointer. Pixels are palette indices and index 0 is transparent. The
** backend follows palette changes on its own. Returns 0 if not supported.
*/
int hal_video_set_cursor(const uint8_t *pixels, int width, int height, int hot_x, int hot_y);
void hal_video_show_cursor(int show);

/* Keep the pointer inside the window. */
void hal_video_grab_mouse(int grab);

/* Tell the user about an error that ends the program. Works without a window. */
void hal_show_error(const char *title, const char *text);

/* Text for the last error of any HAL function, never NULL. */
const char *hal_last_error(void);

HAL_END_C

#endif
