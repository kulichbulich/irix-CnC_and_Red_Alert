/* Write a picture of 8-bit pixels as a BMP file. */
#include <stdio.h>

#include "null_internal.h"

static void Put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

int null_write_bmp(const char *name, const uint8_t *pixels, const uint8_t *palette, int width, int height)
{
	uint8_t header[54] = {'B', 'M'};
	uint8_t colors[1024];
	int stride = (width + 3) & ~3;
	int i, ok;
	FILE *file;

	if (!(file = fopen(name, "wb"))) {
		return 0;
	}
	Put32(header + 2, (uint32_t)(54 + 1024 + stride * height));
	Put32(header + 10, 54 + 1024);
	Put32(header + 14, 40);
	Put32(header + 18, (uint32_t)width);
	Put32(header + 22, (uint32_t)height);
	header[26] = 1;
	header[28] = 8;
	for (i = 0; i < 256; i++) {
		colors[i * 4 + 0] = palette[i * 3 + 2];
		colors[i * 4 + 1] = palette[i * 3 + 1];
		colors[i * 4 + 2] = palette[i * 3 + 0];
		colors[i * 4 + 3] = 0;
	}
	fwrite(header, sizeof(header), 1, file);
	fwrite(colors, sizeof(colors), 1, file);
	for (i = height - 1; i >= 0; i--) {
		fwrite(pixels + i * width, 1, (size_t)width, file);
		fwrite("\0\0\0", 1, (size_t)(stride - width), file);
	}
	ok = !ferror(file);
	return fclose(file) == 0 && ok;
}
