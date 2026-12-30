/*
** The mouse pointers that the game has used lately. It switches between a few of
** them, even more than once in a frame, and making one is slow.
*/
#ifndef HAL_CURSORS_H
#define HAL_CURSORS_H

#include <stdint.h>

#define CURSOR_MAX 64

typedef struct CursorImage {
	uint8_t pixels[CURSOR_MAX * CURSOR_MAX];	/* without gaps between the lines */
	int width, height, hot_x, hot_y;
} CursorImage;

typedef struct CursorEntry {
	void *cursor;			/* what the backend has made of the image, or NULL */
	int scale;
	unsigned long used;		/* when, to find the oldest one */
	CursorImage image;
	uint32_t colors[256];	/* the palette */
} CursorEntry;

/* Returns 0 if the image is too large. */
int hal_cursor_image(CursorImage *image, const uint8_t *pixels, int width, int height, int hot_x, int hot_y);

/*
** Find the entry with this image, in this scale and with these colours. If its
** cursor is NULL, the caller has to make one. To make room, destroy() is called
** for the cursor that was not used for the longest time.
*/
CursorEntry *hal_cursor_find(const CursorImage *image, int scale, const uint32_t *colors, void (*destroy)(void *cursor));
void hal_cursor_forget(void (*destroy)(void *cursor));

#endif
