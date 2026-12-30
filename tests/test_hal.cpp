// Byte order, file names, files and the helpers of the backends. Works with every backend.
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "hal/endian.h"
#include "hal/file.h"
#include "hal/net.h"
extern "C" {
#include "../hal/common/cursors.h"
#include "../hal/common/rects.h"
#include "../hal/common/wildcard.h"
}

static void Test_Endian()
{
    // one byte off, so that the values are not aligned
    static const uint8_t bytes[] = {0, 0x12, 0x34, 0x56, 0x78};
    uint8_t out[5] = {0};

    CHECK_EQUAL(hal_get_le16(bytes + 1), 0x3412);
    CHECK_EQUAL(hal_get_be16(bytes + 1), 0x1234);
    CHECK_EQUAL(hal_get_le32(bytes + 1), 0x78563412);
    CHECK_EQUAL(hal_get_be32(bytes + 1), 0x12345678);

    hal_put_be32(out + 1, 0x12345678);
    CHECK(memcmp(out, bytes, 5) == 0);
    hal_put_le32(out + 1, 0x78563412);
    CHECK(memcmp(out, bytes, 5) == 0);

    uint32_t value = hal_be32(0x12345678);
    CHECK(memcmp(&value, bytes + 1, 4) == 0);
    uint16_t small = hal_be16(0x1234);
    CHECK(memcmp(&small, bytes + 1, 2) == 0);
}

static void Test_Wildcard()
{
    CHECK(hal_wildcard_match("*.MIX", "redalert.mix"));
    CHECK(hal_wildcard_match("SC*.MIX", "SC-000.MIX"));
    CHECK(!hal_wildcard_match("SC*.MIX", "SS-000.MIX"));
    CHECK(hal_wildcard_match("SAVEGAME.*", "savegame.001"));
    CHECK(hal_wildcard_match("SAVEGAME.00?", "savegame.001"));
    CHECK(!hal_wildcard_match("SAVEGAME.00?", "savegame.00"));
    CHECK(hal_wildcard_match("*.*", "readme"));
    CHECK(hal_wildcard_match("*a*b", "xxaxxbxb"));
    CHECK(!hal_wildcard_match("", "a"));
    CHECK(hal_same_name("Main.Mix", "MAIN.MIX"));
    CHECK(!hal_same_name("MAIN.MIX", "MAIN1.MIX"));
}

static void Test_Files()
{
    // the game asks for names in upper case, they exist in any case
    FILE *f = fopen("HalTest.Tmp", "wb");
    CHECK(f != NULL);
    if(!f)
        return;
    fputs("12345", f);
    fclose(f);

    char name[1024];
    CHECK(hal_file_resolve("HALTEST.TMP", name, sizeof(name)));
    CHECK(!hal_file_resolve("HALTEST2.TMP", name, sizeof(name)));

    HalFileInfo info;
    HalFind *find = hal_find_first("HALTEST.*", &info);
    CHECK(find != NULL);
    if(find)
    {
        CHECK(hal_same_name(info.name, "HALTEST.TMP"));
        CHECK(!hal_find_next(find, &info));
        hal_find_close(find);
    }

    // deletes exactly the given name, so it has to be resolved first
    CHECK(hal_file_resolve("HALTEST.TMP", name, sizeof(name)) && hal_file_delete(name));
    CHECK(!hal_file_resolve("HALTEST.TMP", name, sizeof(name)));
}

static void Test_Addresses()
{
    uint8_t host[4];

    CHECK(hal_net_parse_address("192.168.1.20", host));
    CHECK(host[0] == 192 && host[1] == 168 && host[2] == 1 && host[3] == 20);
    CHECK(!hal_net_parse_address("192.168.1", host));
    CHECK(!hal_net_parse_address("192.168.1.256", host));
    CHECK(!hal_net_parse_address("example.com", host));
}

// The result must cover the input, stay inside of what surrounds it, and not be
// more expensive.
static void Test_Merge_Rects()
{
    HalRect rects[200];

    // side by side, and one far away
    rects[0] = {0, 0, 16, 16};
    rects[1] = {600, 380, 16, 16};
    rects[2] = {16, 0, 16, 16};
    CHECK_EQUAL(hal_merge_rects(rects, 3, 100), 2);
    CHECK_EQUAL(rects[0].w * rects[0].h + rects[1].w * rects[1].h, 3 * 256);
    CHECK_EQUAL(hal_merge_rects(rects, 0, 100), 0);

    srand(1);
    for(int round = 0; round < 500 && Failures < 20; round++)
    {
        static uint8_t wanted[64][64];
        int count = 1 + rand() % 200, overhead = rand() % 100;
        int cost = 0, x1 = 0, y1 = 0;

        memset(wanted, 0, sizeof(wanted));
        for(int i = 0; i < count; i++)
        {
            HalRect &r = rects[i];
            r.x = rand() % 60, r.y = rand() % 60;
            r.w = 1 + rand() % 4, r.h = 1 + rand() % 4;
            cost += r.w * r.h + overhead;
            for(int y = r.y; y < r.y + r.h; y++)
                memset(&wanted[y][r.x], 1, r.w);
            if(r.x + r.w > x1)
                x1 = r.x + r.w;
            if(r.y + r.h > y1)
                y1 = r.y + r.h;
        }

        int merged = hal_merge_rects(rects, count, overhead);
        int new_cost = 0;
        CHECK(merged >= 1 && merged <= count);
        for(int i = 0; i < merged; i++)
        {
            const HalRect &r = rects[i];
            CHECK(r.x >= 0 && r.y >= 0 && r.w > 0 && r.h > 0 && r.x + r.w <= x1 && r.y + r.h <= y1);
            new_cost += r.w * r.h + overhead;
            for(int y = r.y; y < r.y + r.h; y++)
                memset(&wanted[y][r.x], 0, r.w);
        }
        for(size_t i = 0; i < sizeof(wanted); i++)
            CHECK(!wanted[i / 64][i % 64]);
        // one rectangle is also the result of giving up
        CHECK(merged == 1 || new_cost <= cost);
    }
}

static int Destroyed;

static void Destroy(void *)
{
    Destroyed++;
}

static void Test_Cursors()
{
    static const uint8_t pixels[4] = {0, 1, 2, 2};
    static uint32_t colors[256];
    static CursorImage image;
    int dummy;

    CHECK(!hal_cursor_image(&image, pixels, CURSOR_MAX + 1, 1, 0, 0));
    CHECK(hal_cursor_image(&image, pixels, 2, 2, 5, -1));
    CHECK(image.hot_x == 1 && image.hot_y == 0);

    CursorEntry *entry = hal_cursor_find(&image, 2, colors, Destroy);
    CHECK(entry->cursor == NULL);
    entry->cursor = &dummy;
    CHECK(hal_cursor_find(&image, 2, colors, Destroy) == entry);

    // a colour that it does not have, and one that it has
    colors[7] = 1;
    CHECK(hal_cursor_find(&image, 2, colors, Destroy) == entry);
    colors[2] = 1;
    CHECK(hal_cursor_find(&image, 2, colors, Destroy)->cursor == NULL);
    colors[2] = 0;
    CHECK(hal_cursor_find(&image, 3, colors, Destroy)->cursor == NULL);
    CHECK_EQUAL(Destroyed, 0);

    // the first one stays as long as it is used, the others make room
    for(int scale = 10; scale < 110; scale++)
    {
        CursorEntry *other = hal_cursor_find(&image, scale, colors, Destroy);
        CHECK(other != entry && !other->cursor);
        other->cursor = &dummy;
        CHECK(hal_cursor_find(&image, 2, colors, Destroy) == entry);
    }
    CHECK(Destroyed > 50 && Destroyed < 100);
    hal_cursor_forget(Destroy);
    CHECK_EQUAL(Destroyed, 101);
    CHECK(hal_cursor_find(&image, 2, colors, Destroy)->cursor == NULL);
}

int main()
{
    Test_Endian();
    Test_Wildcard();
    Test_Files();
    Test_Addresses();
    Test_Merge_Rects();
    Test_Cursors();
    return Test_Result();
}
