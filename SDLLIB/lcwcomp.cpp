// Compression of LCW data ("format 80"), replaces LCWCOMP.ASM.
//
// n = byte code, w = 16 bits, little-endian
//   0xxxyyyy,yyyyyyyy    short run     back y bytes and copy x+3
//   10xxxxxx,n1,...,nx   literals      copy the next x bytes
//   11xxxxxx,w1          medium run    copy x+3 bytes from offset w1
//   11111110,w1,n        fill          w1 times n
//   11111111,w1,w2       long run      copy w1 bytes from offset w2
//   10000000             end of data
#include <stddef.h>
#include <stdint.h>

static inline uint8_t *Put_Word(uint8_t *out, size_t value)
{
    *out++ = (uint8_t)value;
    *out++ = (uint8_t)(value >> 8);
    return out;
}

// Returns the size of the compressed data, at most length + length / 63 + 2.
extern "C" int LCW_Comp(void const *source, void *dest, int length)
{
    const uint8_t *const start = (const uint8_t *)source;
    const uint8_t *const end = start + length;
    const uint8_t *in = start;
    uint8_t *out = (uint8_t *)dest;
    uint8_t *literals = NULL; // code byte of the open sequence of literals

    while(in < end)
    {
        // the counts have 16 bits
        const size_t limit = end - in < 0xFFFF ? end - in : 0xFFFF;

        // a long row of the same byte
        size_t row = 1;
        while(row < limit && in[row] == *in)
            row++;

        if(row > 64)
        {
            *out++ = 0xFE;
            out = Put_Word(out, row);
            *out++ = *in;
            in += row;
            literals = NULL;
            continue;
        }

        // The longest match, the last one of the same length. It may overlap the
        // current position, and offsets above 16 bits can not be stored.
        size_t best = 2;
        const uint8_t *match = NULL;
        const uint8_t *search_end = in - start <= 0xFFFF ? in : start + 0x10000;

        for(const uint8_t *at = start; at < search_end; at++)
        {
            if(best <= limit && (at[0] != in[0] || at[best - 1] != in[best - 1]))
                continue;

            size_t count = 0;
            while(count < limit && at[count] == in[count])
                count++;

            if(count > 2 && count >= best)
            {
                best = count;
                match = at;
            }
        }

        // three bytes from far away take three bytes
        if(!match || (best == 3 && in - match > 0xFFF))
        {
            if(!literals || *literals == 0xBF)
            {
                literals = out;
                *out++ = 0x80;
            }
            ++*literals;
            *out++ = *in++;
            continue;
        }

        size_t back = in - match;

        if(best <= 10 && back <= 0xFFF)
        {
            *out++ = (uint8_t)((best - 3) << 4 | back >> 8);
            *out++ = (uint8_t)back;
        }
        else
        {
            if(best <= 64)
                *out++ = (uint8_t)(0xC0 | (best - 3));
            else
            {
                *out++ = 0xFF;
                out = Put_Word(out, best);
            }
            out = Put_Word(out, match - start);
        }
        in += best;
        literals = NULL;
    }

    *out++ = 0x80;
    return (int)(out - (uint8_t *)dest);
}
