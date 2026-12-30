// The only parts of VQM32 that are needed; the originals are in assembly.
#include <stdio.h>
#include <stdint.h>

#include "vqm32/compress.h"
#include "vqm32/soscomp.h"

// not on the include path, as both libraries have headers of the same names
#include "../../SDLLIB/include/auddecode.h"

long AudioUnzap(void *source, long source_size, void *dest, long size)
{
    return (long)Decode_Westwood_ADPCM((const uint8_t *)source, source_size, (uint8_t *)dest, size);
}

void VQA_sosCODECInitStream(_SOS_COMPRESS_INFO *info)
{
    info->dwPredicted = info->dwPredicted2 = 0;
    info->wStep = info->wStep2 = 0;
}

unsigned long VQA_sosCODECDecompressData(_SOS_COMPRESS_INFO *info, unsigned long uncomp_size)
{
    if(info->wChannels != 1 || info->wBitSize != 16)
    {
        printf("%s: unsupported format (%i channels, %i bits)\n", __func__, info->wChannels, info->wBitSize);
        return 0;
    }

    // wStep holds the index here
    AdpcmState state;
    state.step_index = info->wStep;
    state.predictor = (int)info->dwPredicted;

    // 4 bits become 16
    size_t samples = Decode_IMA_ADPCM(state, (const uint8_t *)info->lpSource, uncomp_size / 4, (int16_t *)info->lpDest);

    info->wStep = (short)state.step_index;
    info->dwPredicted = state.predictor;
    return samples * 2;
}
