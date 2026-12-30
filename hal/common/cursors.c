#include <string.h>

#include "cursors.h"

#define ENTRIES 32

static CursorEntry Entries[ENTRIES];
static unsigned long Clock;

int hal_cursor_image(CursorImage *image, const uint8_t *pixels, int width, int height, int hot_x, int hot_y)
{
	if (width <= 0 || height <= 0 || width > CURSOR_MAX || height > CURSOR_MAX) {
		return 0;
	}
	memcpy(image->pixels, pixels, (size_t)width * (size_t)height);
	image->width = width;
	image->height = height;
	image->hot_x = hot_x < 0 ? 0 : (hot_x >= width ? width - 1 : hot_x);
	image->hot_y = hot_y < 0 ? 0 : (hot_y >= height ? height - 1 : hot_y);
	return 1;
}

static int Same_Image(const CursorImage *a, const CursorImage *b)
{
	return a->width == b->width && a->height == b->height && a->hot_x == b->hot_x && a->hot_y == b->hot_y
		&& memcmp(a->pixels, b->pixels, (size_t)a->width * (size_t)a->height) == 0;
}

/* The water of the maps changes its colours all the time, so compare only those of the image. */
static int Same_Colors(const CursorImage *image, const uint32_t *a, const uint32_t *b)
{
	int i;

	for (i = 0; i < image->width * image->height; i++) {
		int color = image->pixels[i];

		if (color && a[color] != b[color]) {
			return 0;
		}
	}
	return 1;
}

CursorEntry *hal_cursor_find(const CursorImage *image, int scale, const uint32_t *colors, void (*destroy)(void *cursor))
{
	CursorEntry *oldest = &Entries[0];
	int i;

	Clock++;
	for (i = 0; i < ENTRIES; i++) {
		CursorEntry *entry = &Entries[i];

		if (entry->cursor && entry->scale == scale && Same_Image(&entry->image, image) && Same_Colors(image, entry->colors, colors)) {
			entry->used = Clock;
			return entry;
		}
		if (!entry->cursor || (oldest->cursor && entry->used < oldest->used)) {
			oldest = entry;
		}
	}

	if (oldest->cursor) {
		destroy(oldest->cursor);
		oldest->cursor = NULL;
	}
	oldest->scale = scale;
	oldest->used = Clock;
	oldest->image = *image;
	memcpy(oldest->colors, colors, sizeof(oldest->colors));
	return oldest;
}

void hal_cursor_forget(void (*destroy)(void *cursor))
{
	int i;

	for (i = 0; i < ENTRIES; i++) {
		if (Entries[i].cursor) {
			destroy(Entries[i].cursor);
			Entries[i].cursor = NULL;
		}
	}
}
