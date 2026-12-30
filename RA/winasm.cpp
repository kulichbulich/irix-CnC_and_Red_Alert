#include <stdint.h>
#include "gbuffer.h"

#ifndef LORES

#define SIZE_OF_PALETTE	256
extern "C"{
	extern unsigned char PaletteInterpolationTable[SIZE_OF_PALETTE][SIZE_OF_PALETTE];
}

extern "C" void ModeX_Blit(GraphicBufferClass * source)
{
	printf("%s\n", __func__);
}

extern "C" void Asm_Interpolate(unsigned char* src_ptr, unsigned char* dest_ptr, int lines, int src_width, int dest_width)
{
	// this one line doubles by skipping every other line
	// The pixels are read and written one by one, so that the byte order and
	// the alignment of the buffers do not matter.
	auto old_dest = dest_ptr;

	auto interp_table_flat = (uint8_t *)PaletteInterpolationTable;

	do
	{
		int width_counter = 0;
		int pixel_count = (src_width - 2) / 2; // we copy two at a time, so this isn't actually a pixel count

		auto out_ptr = old_dest;

		// convert 2 pixels of source into 4 pixels of destination
		do
		{
			// three pixels of the source: two to copy and the next one to blend with
			unsigned p0 = src_ptr[0], p1 = src_ptr[1], p2 = src_ptr[2];
			src_ptr += 2;

			out_ptr[0] = p0;
			out_ptr[1] = interp_table_flat[p0 | p1 << 8];
			out_ptr[2] = p1;
			out_ptr[3] = interp_table_flat[p1 | p2 << 8];
			out_ptr += 4;
		}
		while(--pixel_count);

		// do the last three pixels and a blank
		unsigned p0 = src_ptr[0], p1 = src_ptr[1];
		src_ptr += 2;
		*out_ptr++ = p0;
		*out_ptr++ = interp_table_flat[p0 | p1 << 8];
		*out_ptr++ = p1;
		*out_ptr++ = 0;

		old_dest += dest_width; // skip every other line
	}
	while(--lines);
}

extern "C" void Asm_Interpolate_Line_Double(unsigned char* src_ptr, unsigned char* dest_ptr, int lines, int src_width, int dest_width)
{
	auto old_dest = dest_ptr;

	auto interp_table_flat = (uint8_t *)PaletteInterpolationTable;

	do
	{
		int width_counter = 0;
		int pixel_count = (src_width - 2) / 2; // we copy two at a time, so this isn't actually a pixel count

		auto out_ptr = old_dest;
		auto out2_ptr = old_dest + dest_width / 2; // dest width is 2x the actual width...

		// convert 2 pixels of source into 4 pixels of destination
		do
		{
			// three pixels of the source: two to copy and the next one to blend with
			unsigned p0 = src_ptr[0], p1 = src_ptr[1], p2 = src_ptr[2];
			src_ptr += 2;

			out_ptr[0] = out2_ptr[0] = p0;
			out_ptr[1] = out2_ptr[1] = interp_table_flat[p0 | p1 << 8];
			out_ptr[2] = out2_ptr[2] = p1;
			out_ptr[3] = out2_ptr[3] = interp_table_flat[p1 | p2 << 8];
			out_ptr += 4;
			out2_ptr += 4;
		}
		while(--pixel_count);

		// do the last three pixels and a blank
		unsigned p0 = src_ptr[0], p1 = src_ptr[1];
		src_ptr += 2;
		*out_ptr++ = *out2_ptr++ = p0;
		*out_ptr++ = *out2_ptr++ = interp_table_flat[p0 | p1 << 8];
		*out_ptr++ = *out2_ptr++ = p1;
		*out_ptr++ = *out2_ptr++ = 0;

		old_dest += dest_width;
	}
	while(--lines);
}

extern "C" void Asm_Interpolate_Line_Interpolate(unsigned char* src_ptr, unsigned char* dest_ptr, int lines, int src_width, int dest_width)
{
	printf("%s\n", __func__);
}

#endif