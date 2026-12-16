// test_fixb_termaps.cpp -- FixMapZoomSort (SIM-226): CTerrainMaps::LoadConfig (sh3.exe 0x5068c0, game\TerrainMaps.cpp)
// on a made-up TerMaps.cfg whose ZoomLevels are not listed largest first.
//
// 1.4b (Enabled=0, and the switch off): each level is inserted by moving the entries j = n-1 .. 1 that are not larger
// (0x506ae2 cmp / 0x506af9 test edx,edx; jg: the loop stops at j = 1), so the first level read stays in m_zooms[0]
// whatever its size.  The switch on: the loop also compares with entry 0, so m_zooms is sorted largest first
// (docs/stability/GAMEPLAY_FIXES.md FixMapZoomSort).  The expected 1.4b order is computed below with that loop.
#include "fixb_native.h"
#include "TerrainMaps.h"

struct sVirtual;
void GetFileCallback(sVirtual **cb, unsigned int *param)     // FileManager.cpp's progress callback (none)
{
    if (cb) *cb = 0;
    if (param) *param = 0;
}

static const long kLevels[] = {50, 200, 400, 100, 25, 800};     // Map1: 50,200,400   Map2: 100,25,800

// the insertion of 1.4b's loop (lo = 1) or the fixed one (lo = 0) over kLevels
static int Expected(long *out, int lo)
{
    int n = 0;
    for (int k = 0; k < 6; k++) {
        int j;
        for (j = n - 1; j >= lo; j--) {
            if (kLevels[k] < out[j])
                break;
            out[j + 1] = out[j];
        }
        out[j + 1] = kLevels[k];
        n++;
    }
    return n;
}

static void Child(int enabled, int sw)
{
    WriteText("TerMaps.cfg",
              "[TerrainMaps]\r\nMapsNo=2\r\nInitialZoom=100\r\n"
              "[Map1]\r\nFormat=raw\r\nResolution=64,32,10\r\nTiles=1,1\r\nFile=map1.raw\r\nZoomLevels=50,200,400\r\n"
              "[Map2]\r\nFormat=rle\r\nResolution=32,16,20\r\nTiles=2,1\r\nFile=map2.rle\r\nZoomLevels=100,25,800\r\n");
    CTerrainMaps *t = (CTerrainMaps *)calloc(1, sizeof(CTerrainMaps));
    bool ok = t->LoadConfig((char *)"TerMaps.cfg");
    CHECK(ok && t->m_mapsNo == 2 && t->m_zoomsNo == 6, "two maps, six zoom levels read");
    long want[8] = {0};
    Expected(want, enabled && sw ? 0 : 1);
    bool same = true;
    char got[128] = "", buf[16];
    for (int i = 0; i < t->m_zoomsNo && i < 6; i++) {
        same = same && t->m_zooms[i].m_level == want[i];
        sprintf(buf, "%ld ", t->m_zooms[i].m_level);
        strcat(got, buf);
    }
    printf("       m_zooms: %s\n", got);
    CHECK(same, enabled && sw ? "the switch on: the levels sorted largest first (800 400 200 100 50 25)"
                              : "1.4b: the first level read (50) stays first, the rest sorted below it");
    // each level keeps its own map: 800 and 25 from Map2, 400 from Map1
    bool maps = true;
    for (int i = 0; i < t->m_zoomsNo && i < 6; i++) {
        long l = t->m_zooms[i].m_level;
        maps = maps && t->m_zooms[i].m_map == &t->m_maps[(l == 100 || l == 25 || l == 800) ? 1 : 0];
    }
    CHECK(maps, "every level points at the map that lists it");
}
