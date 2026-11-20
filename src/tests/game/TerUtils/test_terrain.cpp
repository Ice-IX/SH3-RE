// Unit tests for the self-contained logic of TerUtils.cpp (tile naming, RLE decoding,
// height quantisation) and TerrainMaps.cpp (zoom selection, view size, map defaults).
// Built and run by run_tests.py with the original toolchain against the real TU objects.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "TerUtils.h"
#include "TerrainMaps.h"

static int s_failed, s_run;

#define CHECK(cond)                                                          \
    do {                                                                     \
        s_run++;                                                             \
        if (!(cond)) {                                                       \
            s_failed++;                                                      \
            printf("FAILED line %d: %s\n", __LINE__, #cond);                 \
        }                                                                    \
    } while (0)

static void TestTileName()
{
    CHECK(!strcmp(GetTileName(5, 54), "E005N054"));
    CHECK(!strcmp(GetTileName(-3, -12), "W003S012"));
    CHECK(!strcmp(GetTileName(0, 0), "W000N000"));     // longitude 0 counts as west
    CHECK(!strcmp(GetTileName(179, -89), "E179S089"));
    CHECK(!strcmp(GetTileName(-180, 89), "W180N089"));
}

static void TestRle8()
{
    // run of 3 x 'a', literal "xyz", run of 2 x 'b'
    char src[] = { 3, 'a', -3, 'x', 'y', 'z', 2, 'b' };
    char dst[16];
    memset(dst, 0, sizeof(dst));
    CHECK(RleDecode8(dst, src, sizeof(src)) == 8);
    CHECK(!memcmp(dst, "aaaxyzbb", 8));
    CHECK(RleDecode8(dst, src, 0) == 0);
}

static void TestRle16()
{
    char src[16];
    int n = 0;
    *(short *)(src + n) = 5;  n += 2; src[n++] = 7;           // run of 5 x 7
    *(short *)(src + n) = -2; n += 2; src[n++] = 1; src[n++] = 2;   // literal 1, 2
    char dst[16];
    memset(dst, 0, sizeof(dst));
    CHECK(RleDecode16(dst, src, n) == 7);
    CHECK(dst[0] == 7 && dst[4] == 7 && dst[5] == 1 && dst[6] == 2);
}

static void TestHeights()
{
    unsigned char q[4] = { 0, 47, 48, 255 };
    float *h = DecodeHeights(q, 2);
    CHECK(h != 0);
    CHECK(h[0] == -1500.0f && h[1] == -16.0f && h[2] == 4.0f && h[3] == 8000.0f);
    unsigned char *back = EncodeHeights(h, 2);
    // -16 m (entry 47) is outside both search ranges (47 sea entries 0..46, 207 land
    // entries 48..254): it comes back as 46 (-17 m).  Same in the original (the function
    // matches byte for byte).
    CHECK(back[0] == 0 && back[1] == 46 && back[2] == 48 && back[3] == 255);
    free(h);
    free(back);

    // values between table entries round up to the next entry; out of range clamps
    float v[4] = { -2000.0f, 9000.0f, -15.0f, 3.0f };
    back = EncodeHeights(v, 2);
    CHECK(back[0] == 0 && back[1] == 255);
    CHECK(back[2] == 46);                   // clamps to the last searchable sea entry
    CHECK(back[3] == 48);                   // 3 -> 4 m, first land entry
    free(back);
    CHECK(DecodeHeights(0, 2) == 0 && EncodeHeights(0, 2) == 0);
}

static void TestMask()
{
    float h[4] = { 10.0f, -100.0f, -100.0f, 10.0f };
    char m[4] = { 0, 0, 1, 1 };
    ApplyMask(h, m, 4);
    CHECK(h[0] == -16.0f);      // water above the sea floor gets pushed down
    CHECK(h[1] == -100.0f);     // deep water stays
    CHECK(h[2] == 4.0f);        // land below 4 m gets raised
    CHECK(h[3] == 10.0f);
}

static void TestMaps()
{
    CTerrainMap map;
    CHECK(map.m_format == -1 && map.m_width == 0 && map.m_tilesX == 1 && map.m_scale == 1 && !map.m_fp);
    map.m_file = 0;

    char raw[sizeof(CTerrainMaps)];
    memset(raw, 0, sizeof(raw));
    CTerrainMaps *m = (CTerrainMaps *)raw;
    m->m_zoomsNo = 3;                   // levels sorted descending
    m->m_zooms[0].m_level = 400;
    m->m_zooms[1].m_level = 100;
    m->m_zooms[2].m_level = 25;
    CHECK(m->FindZoom(1000) == 0);
    CHECK(m->FindZoom(400) == 0);
    CHECK(m->FindZoom(399) == 1);
    CHECK(m->FindZoom(100) == 1);
    CHECK(m->FindZoom(50) == 2);
    CHECK(m->FindZoom(1) == 2);         // the last level is never passed
    m->m_zoomsNo = 0;
    CHECK(m->FindZoom(10) == 0);

    m->m_bufW = 640;
    m->m_bufH = 480;
    m->SetViewSize(800, 200);
    CHECK(m->m_viewW == 640 && m->m_viewH == 200);
}

int main()
{
    TestTileName();
    TestRle8();
    TestRle16();
    TestHeights();
    TestMask();
    TestMaps();
    printf("%d/%d checks passed\n", s_run - s_failed, s_run);
    return s_failed ? 1 : 0;
}
