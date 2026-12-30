#pragma once

// Decoders for the sample formats of the AUD files, which the VQA movies use too.
// They produce signed 16-bit mono samples unless noted and depend on nothing but
// the C library.

#include <stddef.h>
#include <stdint.h>

// state of the IMA ADPCM decoder, continues over all blocks of a file
struct AdpcmState
{
    int step_index = 0;
    int predictor = 0;
};

// Two samples per byte. out must have room for 2 * size samples. Returns the
// number of samples.
size_t Decode_IMA_ADPCM(AdpcmState &state, const uint8_t *in, size_t size, int16_t *out);

// Westwood's delta compression of 8-bit samples. Writes at most max_samples and
// returns the number of samples. The version for 8 bits produces unsigned samples.
size_t Decode_Westwood_ADPCM(const uint8_t *in, size_t size, int16_t *out, size_t max_samples);
size_t Decode_Westwood_ADPCM(const uint8_t *in, size_t size, uint8_t *out, size_t max_samples);

// values of the compression field in the file header
enum AudCompression
{
    AUD_COMP_NONE = 0,      // raw data
    AUD_COMP_WESTWOOD = 1,  // sliding window delta compression, 8 bits
    AUD_COMP_SONARC = 33,   // Sonarc frame compression, never used
    AUD_COMP_SOS = 99       // IMA ADPCM of the HMI SOS library, 16 bits
};

// Every compressed file is a sequence of blocks: compressed size and size
// after decompression, 16 bits each, a magic value of 32 bits and the data.
static const size_t AUD_BLOCK_HEADER_SIZE = 8;

// Decode the data of one block. A block whose two sizes are equal is not
// compressed. Returns the number of samples, at most max_samples.
size_t Decode_AUD_Block(int compression, AdpcmState &state, const uint8_t *in, size_t in_size, size_t out_size, int16_t *out, size_t max_samples);
