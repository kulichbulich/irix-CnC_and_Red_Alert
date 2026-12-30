// The frame buffer of the window and how the pictures of the game get there.
//
// The game draws into a hidden buffer, copies the whole of it to the window with
// one Blit, and Present displays that. Mostly only a few cells of the map have
// changed, so all the functions that draw call Mark, and:
//
// - Copy_To_Window, which does that Blit, looks only at the tiles that something
//   was drawn to, and copies only what is different there.
// - Present tells the HAL which parts of the picture have changed.
//
// With CHECK_DRAWN defined the program stops if something has drawn without a
// call of Mark. Without that, each copy looks at one whole row of tiles, the next
// one each time, so that such a fault does not stay on the display.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gbuffer.h"

#include "hal/time.h"
#include "hal/video.h"

// how long to wait for a Video_End_Frame before displaying a change anyway
static const uint32_t MaxDelay = 33;

// The tiles of the window that have changed since it was displayed.
static uint64_t Undisplayed[32];

// The window has the same content as this buffer, except where one of them was
// drawn to since then.
static GraphicBufferClass *CopyOf;

bool GraphicBufferClass::Lock(void)
{
    if(!IsWindow)
        return true;

    if(!LockCount)
        Offset = hal_video_framebuffer(NULL);

    LockCount++;
    return true;
}

bool GraphicBufferClass::Unlock(void)
{
    if(!IsWindow || !LockCount)
        return true;

    LockCount--;

    if(!LockCount)
    {
        Offset = NULL;
        // it may have been displayed while somebody still wrote to it
        if(IsRaw)
            Mark_All();
        IsRaw = false;
    }

    return true;
}

// Whoever asks for this may write to all of it.
void *GraphicBufferClass::Get_Buffer(void)
{
    Mark_All();
    return BufferClass::Get_Buffer();
}

void GraphicBufferClass::Mark(int x0, int y0, int x1, int y1)
{
    if(Width > TILE_COLUMNS * TILE_SIZE || Height > TILE_ROWS * TILE_SIZE)
        return;

    if(x0 < 0)
        x0 = 0;
    if(y0 < 0)
        y0 = 0;
    if(x1 > Width)
        x1 = Width;
    if(y1 > Height)
        y1 = Height;
    if(x0 >= x1 || y0 >= y1)
        return;

    uint64_t mask = ~(uint64_t)0 << (x0 >> TILE_SHIFT) & ~(uint64_t)0 >> (TILE_COLUMNS - 1 - ((x1 - 1) >> TILE_SHIFT));
    int last = (y1 - 1) >> TILE_SHIFT;

    for(int row = y0 >> TILE_SHIFT; row <= last; row++)
        Drawn[row] |= mask;

    if(IsWindow)
    {
        for(int row = y0 >> TILE_SHIFT; row <= last; row++)
            Undisplayed[row] |= mask;
        Flag_Changed();
    }
}

void GraphicBufferClass::Flag_Changed(void)
{
    if(!IsChanged)
    {
        IsChanged = true;
        ChangeTime = hal_ticks_ms();
    }
}

// Copy the tiles of one row of tiles that are different. Returns their bits.
static uint64_t Copy_Tiles(uint8_t *to, const uint8_t *from, int pitch, int lines, uint64_t tiles)
{
    uint64_t changed = 0;

    while(tiles)
    {
        // the next tiles that are side by side
        int first = 0;
        while(!(tiles >> first & 1))
            first++;
        int end = first;
        while(end < 64 && (tiles >> end & 1))
            end++;
        tiles &= end < 64 ? ~(uint64_t)0 << end : 0;

        for(int y = 0; y < lines; y++)
        {
            auto out = (uint64_t *)(to + y * pitch) + first * 2;
            auto in = (const uint64_t *)(from + y * pitch) + first * 2;
            uint64_t bit = (uint64_t)1 << first;

            for(int x = first; x < end; x++, out += 2, in += 2, bit <<= 1)
            {
                uint64_t left = in[0], right = in[1];

                if((out[0] ^ left) | (out[1] ^ right))
                {
                    out[0] = left;
                    out[1] = right;
                    changed |= bit;
                }
            }
        }
    }
    return changed;
}

bool GraphicBufferClass::Copy_To_Window(GraphicBufferClass &window)
{
    static int check_row;
    auto from = (const uint8_t *)Offset;
    uint8_t *to = window.Offset;
    int pitch = Width + Pitch;

    if(!window.IsWindow || IsWindow || Width != window.Width || Height != window.Height || pitch != window.Width + window.Pitch
        || Width > TILE_COLUMNS * TILE_SIZE || Height > TILE_ROWS * TILE_SIZE
        || Width % TILE_SIZE || (((uintptr_t)from | (uintptr_t)to | (unsigned)pitch) & 7))
        return false;

    bool all = CopyOf != this;
#ifdef CHECK_DRAWN
    check_row = -1;
#else
    if(++check_row * TILE_SIZE >= Height)
        check_row = 0;
#endif
    CopyOf = this;

    for(int row = 0; row * TILE_SIZE < Height; row++)
    {
        int y = row * TILE_SIZE;
        int lines = Height - y < TILE_SIZE ? Height - y : TILE_SIZE;
        uint64_t tiles = all || row == check_row ? ~(uint64_t)0 >> (TILE_COLUMNS - Width / TILE_SIZE) : Drawn[row] | window.Drawn[row];

        Drawn[row] = window.Drawn[row] = 0;
        if(!tiles)
            continue;

        tiles = Copy_Tiles(to + y * pitch, from + y * pitch, pitch, lines, tiles);
        if(tiles)
        {
            Undisplayed[row] |= tiles;
            window.Flag_Changed();
        }
    }

#ifdef CHECK_DRAWN
    for(int y = 0; y < Height; y++)
    {
        if(memcmp(to + y * pitch, from + y * pitch, Width) != 0)
        {
            fprintf(stderr, "CHECK_DRAWN: line %d was changed without a call of Mark\n", y);
            abort();
        }
    }
#endif
    return true;
}

// Convert the tiles that have changed to rectangles.
static int Changed_Rectangles(HalRect *rects, int width, int height)
{
    int count = 0;

    for(int row = 0; row < 32; row++)
    {
        uint64_t tiles = Undisplayed[row];
        int start = count;

        Undisplayed[row] = 0;
        for(int x = 0; tiles >> x; )
        {
            if(!(tiles >> x & 1))
            {
                x++;
                continue;
            }

            HalRect rect;
            rect.x = x * 16;
            while(x < 64 && (tiles >> x & 1))
                x++;
            rect.y = row * 16;
            rect.w = (x * 16 > width ? width : x * 16) - rect.x;
            rect.h = rect.y + 16 > height ? height - rect.y : 16;

            // continue one that ends at the row above
            int i = 0;
            while(i < start && !(rects[i].x == rect.x && rects[i].w == rect.w && rects[i].y + rects[i].h == rect.y))
                i++;
            if(i < start)
                rects[i].h += rect.h;
            else
                rects[count++] = rect;

            if(x == 64)
                break;
        }
    }
    return count;
}

bool GraphicBufferClass::Present(void)
{
    static HalRect rects[32 * 32];

    if(!IsChanged)
        return false;

    IsChanged = false;
    if(Width > TILE_COLUMNS * TILE_SIZE || Height > TILE_ROWS * TILE_SIZE)
        hal_video_present(NULL, 0);
    else
        hal_video_present(rects, Changed_Rectangles(rects, Width, Height));
    return true;
}

void GraphicBufferClass::Present_If_Late(void)
{
    if(IsChanged && !LockCount && hal_ticks_ms() - ChangeTime >= MaxDelay)
        Present();
}
