#include <stdint.h>
#include <string.h>

#include "gbuffer.h"

#include "hal/video.h"

// takes 6 bits per colour, like the VGA hardware
void Do_Set_Palette(void *palette)
{
    static uint8_t current[256 * 3];
    static bool valid = false;

    uint8_t colors[256 * 3];
    auto in = (const uint8_t *)palette;

    for(int i = 0; i < 256 * 3; i++)
        colors[i] = (in[i] & 0x3F) << 2 | (in[i] & 0x3F) >> 4;

    if(valid && memcmp(colors, current, sizeof(colors)) == 0)
        return;

    memcpy(current, colors, sizeof(colors));
    valid = true;

    hal_video_set_palette(colors);

    if(WindowBuffer)
        WindowBuffer->Flag_Changed();
}
