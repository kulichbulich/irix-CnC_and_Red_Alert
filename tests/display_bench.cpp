// How long the video part of the HAL takes for the kinds of pictures the games
// draw, and whether all of it arrives on the display.
//
//   display_bench [<scale> [<picture.ppm> [<command>]]]
//
// Prints the milliseconds for each kind. Then it draws many small changes, writes
// what the window has to show to picture.ppm and runs the command, which can take
// a picture of the window ("HAL test") for a comparison.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/input.h"
#include "hal/time.h"
#include "hal/video.h"

static const int WIDTH = 640, HEIGHT = 400;

static uint8_t *Pixels;
static int Pitch;
static uint8_t Palette[768];
static unsigned Seed = 1;

static int Random(int limit)
{
    Seed = Seed * 1103515245u + 12345u;
    return (int)((Seed >> 16) % (unsigned)limit);
}

static void Set_Palette(int step)
{
    for(int i = 1; i < 256; i++)
    {
        Palette[i * 3] = i;
        Palette[i * 3 + 1] = 255 - i;
        Palette[i * 3 + 2] = i * step;
    }
    hal_video_set_palette(Palette);
}

static void Draw(const HalRect &rect)
{
    int color = Random(256);

    for(int y = rect.y; y < rect.y + rect.h; y++)
        for(int x = rect.x; x < rect.x + rect.w; x++)
            Pixels[y * Pitch + x] = (uint8_t)(color + x * 3 + (y ^ x) / 4);
}

static void Poll()
{
    HalEvent event;

    while(hal_poll_event(&event))
    {
        if(event.type == HAL_EVENT_QUIT)
            exit(0);
    }
}

// The time is only that of hal_video_present.
static void Measure(const char *name, const HalRect *rects, int count)
{
    uint64_t total = 0;
    int pictures = 0;

    while(total < 400000 || pictures < 5)
    {
        for(int i = 0; i < count; i++)
            Draw(rects[i]);

        uint64_t start = hal_ticks_us();
        hal_video_present(rects, count);
        total += hal_ticks_us() - start;
        pictures++;
        Poll();
    }
    printf("%-34s %7.2f ms\n", name, (double)total / 1000 / pictures);
    fflush(stdout);
}

static void Many_Changes()
{
    for(int picture = 0; picture < 300; picture++)
    {
        HalRect rects[40];
        int count = Random(8) ? Random(6) : Random(40);

        for(int i = 0; i < count; i++)
        {
            rects[i].x = Random(40) * 16;
            rects[i].y = Random(25) * 16;
            rects[i].w = (1 + Random(Random(10) ? 3 : 40 - rects[i].x / 16)) * 16;
            rects[i].h = (1 + Random(Random(10) ? 3 : 25 - rects[i].y / 16)) * 16;
            if(rects[i].x + rects[i].w > WIDTH)
                rects[i].w = WIDTH - rects[i].x;
            if(rects[i].y + rects[i].h > HEIGHT)
                rects[i].h = HEIGHT - rects[i].y;
            Draw(rects[i]);
        }
        if(!Random(50))
            Set_Palette(Random(100));
        hal_video_present(rects, count);
        Poll();
    }
}

static bool Write_Picture(const char *name)
{
    FILE *file = fopen(name, "wb");

    if(!file)
        return false;
    fprintf(file, "P6 %d %d 255\n", WIDTH, HEIGHT);
    for(int y = 0; y < HEIGHT; y++)
        for(int x = 0; x < WIDTH; x++)
            fwrite(&Palette[Pixels[y * Pitch + x] * 3], 3, 1, file);
    return fclose(file) == 0;
}

int main(int argc, char **argv)
{
    static const HalRect all = {0, 0, WIDTH, HEIGHT}, map = {0, 16, 480, 384};
    static const HalRect units[] = {{32, 48, 48, 48}, {208, 80, 48, 48}, {400, 176, 48, 48}, {96, 304, 48, 48}, {320, 336, 48, 48}};
    static const HalRect edges[] = {{0, 16, 480, 16}, {464, 16, 16, 384}};

    if(!hal_video_open("HAL test", WIDTH, HEIGHT, argc > 1 ? atoi(argv[1]) : 1))
    {
        fprintf(stderr, "Cannot open the window: %s\n", hal_last_error());
        return 1;
    }
    Pixels = hal_video_framebuffer(&Pitch);
    Set_Palette(3);
    Draw(all);
    hal_video_present(NULL, 0);
    // what the window manager does to a new window takes a while
    for(int i = 0; i < 50; i++)
    {
        Poll();
        hal_sleep_ms(10);
    }

    Measure("whole picture", &all, 1);
    Measure("map, as when it scrolls", &map, 1);
    Measure("5 areas of 48x48", units, 5);
    Measure("1 area of 48x48", units, 1);
    Measure("two edges of the map", edges, 2);
    Many_Changes();

    if(argc > 2 && !Write_Picture(argv[2]))
        return 1;
    if(argc > 3 && system(argv[3]) != 0)
        return 1;
    hal_video_close();
    return 0;
}
