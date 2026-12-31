// Code of SDLLIB that replaces assembly. The expected values are the same on every
// machine; that is the point, as players on different ones must stay in sync.
#include <stdlib.h>
#include <string.h>

#include "check.h"

#include "wwstd.h"
#include "dipthong.h"
#include "gbuffer.h"
#include "misc.h"
#include "shape.h"
#include "timer.h"
#include "ww_win.h"
#include "keyboard.h"
#include "auddecode.h"
#include "hal/video.h"

// what the library expects from the game
WinTimerClass *WindowsTimer = NULL;
void App_Event_Handler(const HalEvent &) {}

// 2keyfbuf.cpp, which draws the sprites, and what it expects from 2keyfram.cpp
extern "C" long Buffer_Frame_To_Page(int x, int y, int w, int h, void *src, GraphicViewPortClass &dest, int flags, ...);
extern "C" char *BigShapeBufferStart = NULL;
extern "C" char *TheaterShapeBufferStart = NULL;
extern "C" bool UseBigShapeBuffer = false;
extern "C" bool UseOldShapeDraw = false;

#include "../RA/dtable.cpp"
#include "../RA/itable.cpp"

extern uint32_t RandNumb;
uint8_t Random(); // misc.h declares it only for TD

static void Test_Random()
{
    // calculated by following the original assembly step by step
    static const uint8_t expected[] = {139, 61, 111, 84, 109, 56, 128, 249, 143, 160, 31, 145};

    RandNumb = 0x12349876;
    for(size_t i = 0; i < sizeof(expected); i++)
        CHECK_EQUAL(Random(), expected[i]);
}

static void Test_Fading_Table()
{
    // grey ramp
    uint8_t palette[768], table[256];
    for(int i = 0; i < 256; i++)
        palette[i * 3] = palette[i * 3 + 1] = palette[i * 3 + 2] = i / 4;

    // nothing changes without fading; color 0 stays transparent
    Build_Fading_Table(palette, table, 0, 0);
    CHECK_EQUAL(table[0], 0);
    for(int i = 1; i < 256; i++)
        CHECK_EQUAL(palette[table[i] * 3], palette[i * 3]);

    // half way to black
    Build_Fading_Table(palette, table, 0, 128);
    for(int i = 8; i < 256; i++)
        CHECK(abs(palette[table[i] * 3] - palette[i * 3] / 2) <= 1);
}

static void Test_Texts()
{
    // the table of offsets (little-endian), then the texts
    static unsigned char const data[] = {4, 0, 7, 0, 'a', 'b', 0, 'c', 0};

    CHECK(strcmp(Extract_String(data, 0), "ab") == 0);
    CHECK(strcmp(Extract_String(data, 1), "c") == 0);
    // a text of an expansion that is not there
    CHECK(strcmp(Extract_String(data, 2), "") == 0);
}

static void Test_Keys()
{
    CHECK_EQUAL(Key_From_Windows(27), KN_ESC);
    CHECK_EQUAL(Key_From_Windows('A'), KN_A);
    CHECK_EQUAL(Key_From_Windows('0'), KN_0);
    CHECK_EQUAL(Key_From_Windows(0x7B), KN_F12);
    CHECK_EQUAL(Key_From_Windows(16), KN_LSHIFT);
    CHECK_EQUAL(Key_From_Windows('A' | WWKEY_CTRL_BIT), KN_A | WWKEY_CTRL_BIT);
    CHECK_EQUAL(Key_From_Windows(0xFF), 0);
    for(int key = 1; key < 256; key++)
    {
        int code = Key_To_Windows(key);
        if(code)
            CHECK_EQUAL(Key_From_Windows(code), key);
    }
}

static void Test_Audio()
{
    // a step up and back down, computed by hand from the IMA tables
    static const uint8_t ima[] = {0x07, 0x8F};
    AdpcmState state;
    int16_t out[8];

    CHECK_EQUAL(Decode_IMA_ADPCM(state, ima, sizeof(ima), out), 4);
    CHECK_EQUAL(out[0], 11);
    CHECK_EQUAL(out[1], 13);

    // the same as the original decoder (RA/adpcm.cpp), which used these tables
    static uint8_t noise[50000];
    static int16_t samples[2 * sizeof(noise)];
    int differences = 0;
    long sample = 0;
    unsigned index = 0;

    srand(2);
    for(size_t i = 0; i < sizeof(noise); i++)
        noise[i] = rand() >> 4;
    state = AdpcmState();
    Decode_IMA_ADPCM(state, noise, sizeof(noise), samples);
    for(size_t i = 0; i < 2 * sizeof(noise); i++)
    {
        index += i & 1 ? noise[i / 2] >> 4 : noise[i / 2] & 15;
        sample += DiffTable[index];
        index = IndexTable[index];
        sample = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
        differences += sample != samples[i];
    }
    CHECK_EQUAL(differences, 0);

    // two raw samples, a run of three, two 4-bit deltas
    static const uint8_t ws[] = {0x81, 0x90, 0x70, 0xC2, 0x40, 0x98};
    CHECK_EQUAL(Decode_Westwood_ADPCM(ws, sizeof(ws), out, 8), 7);
    CHECK_EQUAL(out[0], 0x1000);
    CHECK_EQUAL(out[1], -0x1000);
    CHECK_EQUAL(out[4], -0x1000);
    CHECK_EQUAL(out[5], -0x1000);
    CHECK_EQUAL(out[6], -0x0F00);

    // the same for the movies, which have unsigned 8-bit samples
    uint8_t out8[8];
    CHECK_EQUAL(Decode_Westwood_ADPCM(ws, sizeof(ws), out8, 8), 7);
    for(int i = 0; i < 7; i++)
        CHECK_EQUAL(out8[i], out[i] / 256 + 0x80);

    // never more than there is room for
    CHECK_EQUAL(Decode_Westwood_ADPCM(ws, sizeof(ws), out, 3), 3);
}

// Compare the drawing functions, all clipped, with the obvious implementation.
static const int WIDTH = 61, HEIGHT = 37;

struct Picture
{
    uint8_t pixels[HEIGHT][WIDTH];
};

static Picture Screen, Expected, Source;

static int Pick(int from, int to)
{
    return from + rand() % (to - from + 1);
}

static void Fill_Random(Picture &picture)
{
    for(int y = 0; y < HEIGHT; y++)
        for(int x = 0; x < WIDTH; x++)
            picture.pixels[y][x] = rand() % 4; // many transparent pixels
}

static void Compare(const char *what)
{
    if(memcmp(&Screen, &Expected, sizeof(Screen)) != 0)
    {
        printf("%s differs\n", what);
        Failures++;
        Expected = Screen;
    }
}

static void Test_Drawing()
{
    GraphicBufferClass screen(WIDTH, HEIGHT, &Screen, sizeof(Screen));
    GraphicBufferClass source(WIDTH, HEIGHT, &Source, sizeof(Source));

    srand(1);
    Fill_Random(Screen);
    Expected = Screen;

    for(int round = 0; round < 20000 && Failures < 20; round++)
    {
        // a window inside of the screen; nothing may be drawn outside
        int left = Pick(0, WIDTH - 2), top = Pick(0, HEIGHT - 2);
        int width = Pick(1, WIDTH - left), height = Pick(1, HEIGHT - top);
        GraphicViewPortClass view(&screen, left, top, width, height);

        int x = Pick(-20, WIDTH + 5), y = Pick(-20, HEIGHT + 5);
        int w = Pick(1, 40), h = Pick(1, 30);
        uint8_t color = rand();

        Fill_Random(Source);

        switch(round % 5)
        {
            case 0:
            {
                view.Fill_Rect(x, y, x + w - 1, y + h - 1, color);
                for(int i = y; i < y + h; i++)
                    for(int j = x; j < x + w; j++)
                        if(i >= 0 && i < height && j >= 0 && j < width)
                            Expected.pixels[top + i][left + j] = color;
                Compare("Fill_Rect");
                break;
            }
            case 1:
            case 2:
            {
                bool trans = round % 5 == 2;
                w = Pick(1, WIDTH);
                h = Pick(1, HEIGHT);
                int sx = Pick(0, WIDTH - w), sy = Pick(0, HEIGHT - h);
                source.Blit(view, sx, sy, x, y, w, h, trans);
                for(int i = 0; i < h; i++)
                {
                    for(int j = 0; j < w; j++)
                    {
                        uint8_t pixel = Source.pixels[sy + i][sx + j];
                        if(y + i >= 0 && y + i < height && x + j >= 0 && x + j < width && (pixel || !trans))
                            Expected.pixels[top + y + i][left + x + j] = pixel;
                    }
                }
                Compare(trans ? "Blit with transparency" : "Blit");
                break;
            }
            case 3:
            {
                Buffer_To_Page(x, y, w, h, &Source, view);
                for(int i = 0; i < h; i++)
                    for(int j = 0; j < w; j++)
                        if(y + i >= 0 && y + i < height && x + j >= 0 && x + j < width)
                            Expected.pixels[top + y + i][left + x + j] = ((uint8_t *)&Source)[i * w + j];
                Compare("Buffer_To_Page");
                break;
            }
            case 4:
            {
                // straight lines have only one solution
                bool vertical = rand() & 1;
                int x1 = vertical ? x : x + w, y1 = vertical ? y + h : y;
                view.Draw_Line(x, y, x1, y1, color);
                for(int i = y; i <= y1; i++)
                    for(int j = x; j <= x1; j++)
                        if(i >= 0 && i < height && j >= 0 && j < width)
                            Expected.pixels[top + i][left + j] = color;
                Compare("Draw_Line");

                // the others must stay inside of the window
                view.Draw_Line(x, y, Pick(-200, 200), Pick(-200, 200), color);
                for(int i = 0; i < HEIGHT; i++)
                    for(int j = 0; j < WIDTH; j++)
                        if(i >= top && i < top + height && j >= left && j < left + width && Screen.pixels[i][j] == color)
                            Expected.pixels[i][j] = color;
                Compare("Draw_Line at an angle");
                break;
            }
        }
    }
}

static void Test_Window_Scale()
{
    static const char *const good[] = {"1", "2", "4", "8", "16"};
    static const char *const bad[] = {"", "0", "3", "-2", "2x", "32", " 4", "=4"};

    for(size_t i = 0; i < sizeof(good) / sizeof(good[0]); i++)
        CHECK(Set_Window_Scale(good[i]));
    for(size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        CHECK(!Set_Window_Scale(bad[i]));
}

// The effect of cloaked units takes its colors from pixels near by.
static void Test_Predator()
{
    // BFPredTable of 2keyfbuf.asm, and BFPredNegTable, which counts from the next line
    static const int right[] = {1, 3, 2, 5, 2, 3, 4, 1};
    static const int left[] = {-1, -3, -2, -5, -2, -4, -3, -1};
    const int width = 16, height = 6, w = 8, x = 4, y = 2;

    for(int offset = -9; offset <= 9; offset++)
    {
        uint8_t pixels[height * width], shape[w];
        for(int i = 0; i < width * height; i++)
            pixels[i] = i;
        memset(shape, 200, sizeof(shape));

        GraphicBufferClass screen(width, height, pixels, sizeof(pixels));
        Buffer_Frame_To_Page(x, y, w, 1, shape, screen, SHAPE_PREDATOR | SHAPE_TRANS, offset);

        for(int i = 0; i < width * height; i++)
        {
            int expected = i, column = i - (y * width + x);
            if(column >= 0 && column < w)
                expected += offset < 0 ? width + left[(column - offset) % 8] : right[(column + offset) % 8];
            CHECK_EQUAL(pixels[i], expected);
        }

        // nothing is read behind the last line
        for(int i = 0; i < width * height; i++)
            pixels[i] = i;
        Buffer_Frame_To_Page(width - w, height - 1, w, 1, shape, screen, SHAPE_PREDATOR | SHAPE_TRANS, offset);
        CHECK_EQUAL(pixels[height * width - 1], width * height - 1);
    }
}

// A Blit of the whole hidden buffer copies only what was drawn to since the last one.
static void Test_Copy_To_Window()
{
    const int width = 640, height = 400;

    if(!hal_video_open("test", width, height, 1))
    {
        printf("no display, Test_Copy_To_Window was skipped\n");
        return;
    }

    {
        GraphicBufferClass window, hidden(width, height), other(width, height);
        window.Init(width, height, NULL, 0, GBC_VISIBLE);
        other.Clear(7);

        srand(1);
        for(int round = 0; round < 3000 && Failures < 20; round++)
        {
            for(int i = rand() % 4; i; i--)
            {
                int x = Pick(-20, width), y = Pick(-20, height), w = Pick(1, 60), h = Pick(1, 60);
                uint8_t color = rand();
                GraphicViewPortClass view(&hidden, 100, 50, 300, 200);

                switch(rand() % 9)
                {
                    case 0: hidden.Fill_Rect(x, y, x + w, y + h, color); break;
                    case 1: view.Fill_Rect(x, y, x + w, y + h, color); break;
                    case 2: other.Blit(hidden, Pick(0, 99), Pick(0, 99), x, y, w, h); break;
                    case 3: hidden.Blit(hidden, 100, 50, 100 + rand() % 9, 50 + rand() % 9, 300, 200); break;
                    case 4: view.Draw_Line(x, y, x + w, y + h, color); break;
                    case 5: hidden.Put_Pixel(Pick(0, width - 1), Pick(0, height - 1), color); break;
                    case 6: Buffer_To_Page(x, y, 30, 20, &Source, hidden); break;
                    case 7: view.Get_Offset()[rand() % 300] = color; break;
                    // drawn over, so the next copy has to restore it
                    case 8: if(window.Lock()) { window.Fill_Rect(x, y, x + w, y + h, color); window.Unlock(); } break;
                }
            }

            // sometimes from another buffer, which has not changed
            GraphicBufferClass &from = rand() % 50 ? hidden : other;
            if(window.Lock())
            {
                from.Blit(window);
                window.Unlock();
            }
            // not always, some backends wait for the display
            if(round % 64 == 0)
                Video_End_Frame();

            int pitch;
            const uint8_t *shown = hal_video_framebuffer(&pitch);
            for(int y = 0; y < height; y++)
            {
                if(memcmp(shown + y * pitch, (uint8_t *)from.Get_Pixels() + y * width, width) != 0)
                {
                    printf("round %d: line %d of the window differs\n", round, y);
                    Failures++;
                    break;
                }
            }
        }
        window.Un_Init();
    }
}

int main()
{
    Test_Random();
    Test_Fading_Table();
    Test_Texts();
    Test_Keys();
    Test_Audio();
    Test_Drawing();
    Test_Predator();
    Test_Window_Scale();
    Test_Copy_To_Window();
    return Test_Result();
}
