#include <stdint.h>

#include <string.h>

#include "vqa32/unvq.h"

// Four pixels at once. The buffers have no guaranteed alignment, so the access
// goes through memcpy, which compilers turn into a plain load or store where
// the CPU allows it. The pixels are only copied, so the byte order does not matter.
static inline uint32_t Load32(const unsigned char *ptr)
{
    uint32_t value;
    memcpy(&value, ptr, sizeof(value));
    return value;
}

static inline void Store32(unsigned char *ptr, uint32_t value)
{
    memcpy(ptr, &value, sizeof(value));
}

void UnVQ_4x2(unsigned char *codebook, unsigned char *pointers,
    unsigned char *buffer, unsigned long blocksperrow,
    unsigned long numrows, unsigned long bufwidth)
{
    // Compute the offset to the next row of blocks
    auto rowoffset = bufwidth * 2; 

    // Compute the end address of the pointer data
    auto entries = numrows * blocksperrow;
    auto data_end = pointers + entries;

    auto src_ptr = pointers;
    auto dst_ptr = buffer;
    auto dst_ptr_start = dst_ptr;

    // Drawing loop
    do
    {
        int count = blocksperrow; // Number of blocks in a line
        do
        {
            int v = *src_ptr;
            int cb = src_ptr[entries]; // Get the codebook pointer value
            src_ptr++;

            if(cb == 0xF) // Is it a one color block?
            {
                // Draw 1-color block
                uint32_t col32 = v | v << 8 | v << 16 | v << 24; // Duplicate colour
                Store32(dst_ptr, col32); // Write 1st row to dest
                Store32(dst_ptr + bufwidth, col32); // Write 2st row to dest
            }
            else
            {
                // Draw multi-color block
                int index = (cb << 8 | v) * 8;
                auto row1 = Load32(codebook + index); // Read 1st row of codeword
                auto row2 = Load32(codebook + index + 4); // Read 2nd row of codeword
                Store32(dst_ptr, row1); // Write 1st row to dest
                Store32(dst_ptr + bufwidth, row2); // Write 2st row to dest
            }

            dst_ptr += 4;
        }
        while(--count);

        dst_ptr = dst_ptr_start + rowoffset;
        dst_ptr_start = dst_ptr;
    }
    while(src_ptr < data_end);
}

void UnVQ_4x4(unsigned char *codebook, unsigned char *pointers,
    unsigned char *buffer, unsigned long blocksperrow,
    unsigned long numrows, unsigned long bufwidth)
{
    // Compute the offset to the next row of blocks
    auto rowoffset = bufwidth * 4;

    // Compute the end address of the pointer data
    auto entries = numrows * blocksperrow;
    auto data_end = pointers + entries;

    auto src_ptr = pointers;
    auto dst_ptr = buffer;
    auto dst_ptr_start = dst_ptr;

    // Drawing loop
    do
    {
        int count = blocksperrow; // Number of blocks in a line
        do
        {
            int v = *src_ptr;
            int cb = src_ptr[entries]; // Get the codebook pointer value
            src_ptr++;

            if(cb == 0xFF) // Is it a one color block?
            {
                // Draw 1-color block
                uint32_t col32 = v | v << 8 | v << 16 | v << 24; // Duplicate colour
                Store32(dst_ptr, col32); // Write 1st row to dest
                Store32(dst_ptr + bufwidth, col32); // Write 2nd row to dest
                Store32(dst_ptr + bufwidth * 2, col32); // Write 3rd row to dest
                Store32(dst_ptr + bufwidth * 3, col32); // Write 4th row to dest
            }
            else
            {
                // Draw multi-color block
                int index = (cb << 8 | v) * 16;
                auto row1 = Load32(codebook + index); // Read 1st row of codeword
                auto row2 = Load32(codebook + index + 4); // Read 2nd row of codeword
                auto row3 = Load32(codebook + index + 8); // Read 3rd row of codeword
                auto row4 = Load32(codebook + index + 12); // Read 4th row of codeword

                Store32(dst_ptr, row1); // Write 1st row to dest
                Store32(dst_ptr + bufwidth, row2); // Write 2nd row to dest
                Store32(dst_ptr + bufwidth * 2, row3); // Write 3rt row to dest
                Store32(dst_ptr + bufwidth * 3, row4); // Write 4th row to dest
            }

            dst_ptr += 4;
        }
        while(--count);

        dst_ptr = dst_ptr_start + rowoffset;
        dst_ptr_start = dst_ptr;
    }
    while(src_ptr < data_end);
}