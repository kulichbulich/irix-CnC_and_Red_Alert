/* Shared by the files of the null backend. */
#ifndef NULL_INTERNAL_H
#define NULL_INTERNAL_H

#include <stdint.h>

/* Let the virtual clock run. */
void null_advance_us(uint64_t us);
uint64_t null_now_us(void);		/* without advancing the clock */

/* Write the present frame as a BMP file. Returns 0 on failure. */
int null_video_save(const char *name);
void null_video_size(int *width, int *height);
int null_write_bmp(const char *name, const uint8_t *pixels, const uint8_t *palette, int width, int height);

/* The commands "draw" and "mark" of a script. */
void null_video_draw(int on);
void null_video_mark(const char *name);

#endif
