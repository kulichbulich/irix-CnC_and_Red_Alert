#include "auddecode.h"

#include "hal/endian.h"

static const int8_t ima_adpcm_index_table[] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const int16_t ima_adpcm_step_table[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static const int8_t ww_2bitdecode[] = {-2, -1, 0, 1};
static const int8_t ww_4bitdecode[] = {-9, -8, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 8};

static inline int Clamp(int v, int min, int max)
{
    return v < min ? min : (v > max ? max : v);
}

size_t Decode_IMA_ADPCM(AdpcmState &state, const uint8_t *in, size_t size, int16_t *out)
{
    int index = state.step_index;
    int predictor = state.predictor;

    for(size_t i = 0; i < size * 2; i++)
    {
        int nibble = i & 1 ? in[i / 2] >> 4 : in[i / 2] & 0xF;
        int step = ima_adpcm_step_table[index];

        // The parts are rounded one by one, as in the encoder. A single multiplication
        // gives another result and the error adds up.
        int diff = step >> 3;
        diff += step & -(nibble >> 2 & 1);
        diff += step >> 1 & -(nibble >> 1 & 1);
        diff += step >> 2 & -(nibble & 1);

        predictor = Clamp(nibble & 8 ? predictor - diff : predictor + diff, -32768, 32767);
        index = Clamp(index + ima_adpcm_index_table[nibble], 0, 88);

        out[i] = (int16_t)predictor;
    }

    state.step_index = index;
    state.predictor = predictor;
    return size * 2;
}

static inline int16_t From_8_Bit(int sample)
{
    return (int16_t)((sample - 0x80) * 256);
}

static inline void Store(int16_t *out, int sample)
{
    *out = From_8_Bit(sample);
}

static inline void Store(uint8_t *out, int sample)
{
    *out = (uint8_t)sample;
}

template <class T> static size_t Decode_Westwood(const uint8_t *in, size_t size, T *out, size_t max_samples)
{
    auto in_end = in + size;
    auto out_start = out;
    auto out_end = out + max_samples;
    int sample = 0x80; // previous sample

    while(in != in_end && out != out_end)
    {
        int code = *in >> 6;
        int data = *in++ & 0x3F;

        if(code == 2 && data & 0x20)
        {
            // the lower 5 bits are a signed delta
            sample = (sample + ((data & 0x1F) ^ 0x10) - 0x10) & 0xFF;

            if(out != out_end)
                Store(out++, sample);
            continue;
        }

        int count = data + 1;

        if(code == 3)
        {
            // repeat the previous sample
            while(count-- && out != out_end)
                Store(out++, sample);
            continue;
        }

        // the others are followed by count bytes
        if(count > in_end - in)
            count = (int)(in_end - in);

        while(count--)
        {
            int byte = *in++;

            if(code == 2)
            {
                // raw sample
                sample = byte;
                if(out != out_end)
                    Store(out++, sample);
            }
            else if(code == 1)
            {
                // two deltas of 4 bits
                for(int i = 0; i < 2; i++, byte >>= 4)
                {
                    sample = Clamp(sample + ww_4bitdecode[byte & 0xF], 0, 0xFF);
                    if(out != out_end)
                        Store(out++, sample);
                }
            }
            else
            {
                // four deltas of 2 bits
                for(int i = 0; i < 4; i++, byte >>= 2)
                {
                    sample = Clamp(sample + ww_2bitdecode[byte & 3], 0, 0xFF);
                    if(out != out_end)
                        Store(out++, sample);
                }
            }
        }
    }

    return out - out_start;
}

size_t Decode_Westwood_ADPCM(const uint8_t *in, size_t size, int16_t *out, size_t max_samples)
{
    return Decode_Westwood(in, size, out, max_samples);
}

size_t Decode_Westwood_ADPCM(const uint8_t *in, size_t size, uint8_t *out, size_t max_samples)
{
    return Decode_Westwood(in, size, out, max_samples);
}

size_t Decode_AUD_Block(int compression, AdpcmState &state, const uint8_t *in, size_t in_size, size_t out_size, int16_t *out, size_t max_samples)
{
    if(compression == AUD_COMP_WESTWOOD)
    {
        if(in_size != out_size)
            return Decode_Westwood_ADPCM(in, in_size, out, max_samples);

        size_t count = in_size < max_samples ? in_size : max_samples;
        for(size_t i = 0; i < count; i++)
            out[i] = From_8_Bit(in[i]);
        return count;
    }

    if(compression == AUD_COMP_SOS)
    {
        if(in_size != out_size)
            return Decode_IMA_ADPCM(state, in, in_size * 2 < max_samples ? in_size : max_samples / 2, out);

        size_t count = in_size / 2 < max_samples ? in_size / 2 : max_samples;
        for(size_t i = 0; i < count; i++)
            out[i] = (int16_t)hal_get_le16(in + i * 2);
        return count;
    }

    return 0;
}
