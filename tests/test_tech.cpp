// Compression, checksums and arithmetic of Red Alert's "tech" library.
#include <stdlib.h>
#include <string.h>

#include "check.h"

#include "wwstd.h"
#include "../RA/base64.h"
#include "../RA/crc.h"
#include "../RA/fixed.h"
#include "../RA/lcw.h"
#include "../RA/lcwpipe.h"
#include "../RA/lcwstraw.h"
#include "../RA/lzopipe.h"
#include "../RA/lzostraw.h"
#include "../RA/sha.h"
#include "../RA/xpipe.h"
#include "../RA/xstraw.h"

extern "C" unsigned long LCW_Uncompress(void *source, void *dest, unsigned long length); // lcwuncmp.cpp

static void Test_LCW()
{
    // literal, run, copy from the start, copy relative to the output, end
    static uint8_t packed[] = {0x83, 'a', 'b', 'c', 0xFE, 4, 0, 'x', 0xC0, 1, 0, 0x00, 2, 0x80};
    uint8_t out[32];

    memset(out, 0, sizeof(out));
    CHECK_EQUAL(LCW_Uncomp(packed, out, sizeof(out)), 13);
    CHECK(memcmp(out, "abcxxxxbcxcxc", 13) == 0);
    memset(out, 0, sizeof(out));
    CHECK_EQUAL(LCW_Uncompress(packed, out, sizeof(out)), 13);
    CHECK(memcmp(out, "abcxxxxbcxcxc", 13) == 0);

    static uint8_t data[20000], small[40000], back[20000];
    srand(1);
    for(int round = 0; round < 50; round++)
    {
        int length = 1 + rand() % (int)sizeof(data);
        for(int i = 0; i < length; i++)
            data[i] = rand() % 8 == 0 ? rand() : i ? data[i - 1] : 0;

        int packed_length = LCW_Comp(data, small, length);
        CHECK(packed_length > 0 && packed_length <= length + length / 63 + 2);
        memset(back, 0, sizeof(back));
        CHECK_EQUAL(LCW_Uncomp(small, back, length), length);
        CHECK(memcmp(data, back, length) == 0);
        memset(back, 0, sizeof(back));
        CHECK_EQUAL(LCW_Uncompress(small, back, length), length);
        CHECK(memcmp(data, back, length) == 0);
    }
}

// Saved games use the LZO pipes, maps the LCW ones. Noise does not compress and
// shows whether the buffers have room for data that grows.
template <class PIPE, class STRAW> static void Test_Pipes(int block_size)
{
    static uint8_t data[50000], packed[120000], back[sizeof(data) + 1];

    srand(block_size);
    for(int noise = 0; noise < 2; noise++)
    {
        for(size_t i = 0; i < sizeof(data); i++)
            data[i] = noise ? rand() >> 4 : i / 100 + (rand() % 20 == 0);

        BufferPipe target(packed, sizeof(packed));
        PIPE pipe(PIPE::COMPRESS, block_size);
        pipe.Put_To(&target);

        int size = 0;
        for(int done = 0; done < (int)sizeof(data);)
        {
            int part = 1 + rand() % 9000;
            if(part > (int)sizeof(data) - done)
                part = sizeof(data) - done;
            size += pipe.Put(data + done, part);
            done += part;
        }
        size += pipe.Flush();
        CHECK(size > 0 && size <= (int)sizeof(packed));
        CHECK(noise || size < (int)sizeof(data) / 2);

        BufferStraw source(packed, size);
        STRAW straw(STRAW::DECOMPRESS, block_size);
        straw.Get_From(&source);

        int got = 0;
        while(got < (int)sizeof(back))
        {
            int want = 1 + rand() % 9000;
            if(want > (int)sizeof(back) - got)
                want = sizeof(back) - got;
            int part = straw.Get(back + got, want);
            got += part;
            if(part < want)
                break;
        }
        CHECK_EQUAL(got, sizeof(data));
        CHECK(memcmp(data, back, sizeof(data)) == 0);
    }
}

static void Test_SHA()
{
    uint8_t digest[20];

    SHAEngine sha;
    sha.Hash("abc", 3);
    sha.Result(digest);
    CHECK(memcmp(digest, SHA_DIGEST1a, 20) == 0);

    // in two pieces from an odd address
    char text[64] = " " SHA_SOURCE2;
    SHAEngine sha2;
    sha2.Hash(text + 1, 5);
    sha2.Hash(text + 6, 51);
    sha2.Result(digest);
    CHECK(memcmp(digest, SHA_DIGEST2a, 20) == 0);

    // whole blocks from an odd address
    static char many[1 + 1000];
    memset(many, 'a', sizeof(many));
    SHAEngine sha3, sha4;
    uint8_t digest2[20];
    sha3.Hash(many + 1, 1000);
    for(int i = 0; i < 1000; i++)
        sha4.Hash("a", 1);
    sha3.Result(digest);
    sha4.Result(digest2);
    CHECK(memcmp(digest, digest2, 20) == 0);
}

static void Test_CRC()
{
    // names of files in MIX archives are stored as this number
    CRCEngine crc;
    CHECK_EQUAL((uint32_t)crc("RULES.INI", 9), 0xB1C3B238);

    CRCEngine bytes;
    for(const char *p = "RULES.INI"; *p; p++)
        bytes(*p);
    CHECK_EQUAL((uint32_t)bytes(), 0xB1C3B238);
}

static void Test_Base64()
{
    char text[64];
    int length = Base64_Encode("Red Alert", 9, text, sizeof(text));
    CHECK_EQUAL(length, 12);
    CHECK(memcmp(text, "UmVkIEFsZXJ0", 12) == 0);
    length = Base64_Decode("UmVkIEFsZXJ0", 12, text, sizeof(text));
    CHECK_EQUAL(length, 9);
    CHECK(memcmp(text, "Red Alert", 9) == 0);
}

static void Test_Fixed()
{
    CHECK_EQUAL((unsigned)(fixed(1, 2) * 100), 50);
    CHECK_EQUAL((unsigned)(fixed("2.5") * 10), 25);
    CHECK_EQUAL((unsigned)(fixed("150%") * 10), 15);
    CHECK(fixed(1, 2) == fixed(".5"));
    CHECK(fixed(1, 4) < fixed(1, 2));
    CHECK_EQUAL((unsigned)fixed(3), 3);
}

int main()
{
    Test_LCW();
    Test_Pipes<LCWPipe, LCWStraw>(8192);
    Test_Pipes<LCWPipe, LCWStraw>(512);
    Test_Pipes<LZOPipe, LZOStraw>(4096);
    Test_Pipes<LZOPipe, LZOStraw>(8192);
    Test_SHA();
    Test_CRC();
    Test_Base64();
    Test_Fixed();
    return Test_Result();
}
