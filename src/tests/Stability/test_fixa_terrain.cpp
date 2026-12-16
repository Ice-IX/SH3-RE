// test_fixa_terrain.cpp -- round 2 slice fix_a, sh3.exe's terrain sources built with the stability fixes
// (STAB_ENABLED; one translation unit: game/TerUtils.cpp, game/TerrainMaps.cpp, game/Env.cpp and FileManager's
// IniFile.cpp / CfgCrypt.cpp are included below, so the test reaches their switch variables and [Stability]
// Enabled (s_stabEnabled: 0 = the original paths, 1 = the fixes)).  The fixture files are written into the run
// folder (run_fixa_native.py: a fresh folder per run).
//   SIM-204 (RleDecode16, the 601 x 601 mask bound the emulator cannot reach): runs whose total passes 601 * 601
//           give -1 and nothing is written past the mask; a stream that fills it exactly decodes as the spec
//           (count n > 0: the next byte n times, n < 0: -n literal bytes);
//   SIM-224 (the TerrainTypes.raw size test, Env.cpp, and LoadFilePart's fopen test, TerUtils.cpp): a raster
//           smaller than TypeImageDimX * TypeImageDimY is dropped for the default-type fill, a full one is kept
//           (fixes off: the short file is kept, as 1.4b); LoadFilePart of a file GetFileSize reports but fopen
//           cannot open gives 0;
//   SIM-226 (B, FixMapZoomSort): CTerrainMaps::LoadConfig with TerMaps.cfg zoom levels listed smallest first:
//           on = sorted largest first; off = 1.4b's insertion, which never moves the first level;
//   formats game::LoadFilePart: the bytes from an offset, 0 for a missing file or an offset past the end;
//   formats game::CTerrainMap::ReadRle: no format is read: the w x h output is zeroed, the file opened, true.
// Built and run by run_fixa_native.py.
// LINK:
// INCLUDE: ../../lib/include MessageNet Menubase
#define FILEMANAGER_EXPORTS
#define FM_USE_INIFILE
#define FM_USE_TEXTFILE
#define FM_USE_BIGFILEMANAGER
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
// Kernel's imports: plain malloc / free, a WriteMessage that counts its lines
static void *FakeAlloc(unsigned int n, char const *, int) { return malloc(n ? n : 1); }
static void FakeFree(void *p) { free(p); }
static int s_messages;
static void __cdecl FakeWriteMessage(char *) { s_messages++; }
static void (__cdecl *s_writeMessage)(char *) = FakeWriteMessage;
extern "C" void *fx_EngAlloc = (void *)FakeAlloc, *fx_EngFree = (void *)FakeFree, *fx_WriteMessage = &s_writeMessage;
#pragma comment(linker, "/alternatename:__imp_?EngAlloc@@YAPAXIPBDH@Z=_fx_EngAlloc")
#pragma comment(linker, "/alternatename:__imp_?EngFree@@YAXPAX@Z=_fx_EngFree")
#pragma comment(linker, "/alternatename:__imp_?WriteMessage@@3P6AXPAD@ZA=_fx_WriteMessage")
extern "C" long __cdecl StabFileSize(const char *name);     // (sh3.exe's Stability.cpp; defined below)
#include "../../silenthunter_root/silenthunter3/src/FileManager/IniFile.cpp"
#include "../../silenthunter_root/silenthunter3/src/FileManager/CfgCrypt.cpp"
#include "../../silenthunter_root/silenthunter3/src/game/TerUtils.cpp"
#include "../../silenthunter_root/silenthunter3/src/game/TerrainMaps.cpp"
#include "../../silenthunter_root/silenthunter3/src/game/Env.cpp"
#include "test_fixa_terrain_stubs.h"

// FileManager's GetFileSize (FileManager.cpp) and sh3.exe's StabFileSize: the real size, or a size set by the test
static const char *s_fakeName;
static long s_fakeSize;
static long RealSize(const char *name)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    return GetFileAttributesExA(name, GetFileExInfoStandard, &d) ? (long)d.nFileSizeLow : 0;
}
long GetFileSize(char *file) { return s_fakeName && !strcmp(file, s_fakeName) ? s_fakeSize : RealSize(file); }
extern "C" long __cdecl StabFileSize(const char *name) { return RealSize(name); }
void GetFileCallback(sVirtual **cb, unsigned int *param) { *cb = 0; *param = 0; }     // (no load-progress callback)

static int s_failed, s_run;
static void Check(bool ok, const char *what)
{
    s_run++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void WriteFile_(const char *name, const void *data, size_t n)
{
    FILE *f = fopen(name, "wb");
    fwrite(data, 1, n, f);
    fclose(f);
}

// the spec decoder (a stream inside every bound)
static int Spec16(unsigned char *dst, const unsigned char *src, int len)
{
    int out = 0;
    while (len >= 2) {
        short n;
        memcpy(&n, src, 2);
        src += 2, len -= 2;
        if (n > 0) {
            memset(dst + out, *src++, n);
            len--;
        } else {
            memcpy(dst + out, src, -n);
            src += -n, len -= -n;
        }
        out += n > 0 ? n : -n;
    }
    return out;
}

static void TestRle16()
{
    const int kMask = 601 * 601, kGuard = 0x20000;
    unsigned char *dst = (unsigned char *)malloc(kMask + kGuard), *ref = (unsigned char *)malloc(kMask + kGuard);
    unsigned char src[64];
    int len = 0;
    // 11 runs of 32767 (360437) + a copy run of 3 + a run of 761: exactly 601 * 601
    for (int i = 0; i < 11; i++) {
        short n = 32767;
        memcpy(src + len, &n, 2), src[len + 2] = (unsigned char)(0x10 + i), len += 3;
    }
    short c = -3;
    memcpy(src + len, &c, 2), memcpy(src + len + 2, "abc", 3), len += 5;
    short r = 761;
    memcpy(src + len, &r, 2), src[len + 2] = 0x7e, len += 3;
    memset(dst, 0xcc, kMask + kGuard), memset(ref, 0xcc, kMask + kGuard);
    int want = Spec16(ref, src, len);
    Check(want == kMask, "the spec stream fills the mask exactly");
    Check(RleDecode16((char *)dst, (char *)src, len) == kMask && !memcmp(dst, ref, kMask + kGuard),
          "RleDecode16, a stream that fills 601 x 601 exactly: the spec's bytes and size");
    // one more run of 1: past the mask
    short one = 1;
    memcpy(src + len, &one, 2), src[len + 2] = 0x55;
    memset(dst + kMask, 0xcc, kGuard);
    Check(RleDecode16((char *)dst, (char *)src, len + 3) == -1, "RleDecode16, one byte past 601 x 601: -1");
    bool clean = true;
    for (int i = kMask; i < kMask + kGuard; i++)
        clean &= dst[i] == 0xcc;
    Check(clean, "RleDecode16, one byte past 601 x 601: nothing written past the mask");
    // a copy run crossing the bound
    int l2 = 0;
    for (int i = 0; i < 11; i++) {
        short n = 32767;
        memcpy(src + l2, &n, 2), src[l2 + 2] = 1, l2 += 3;
    }
    short big = -(short)(kMask - 11 * 32767 + 1);       // 765 literal bytes, one past the mask
    memcpy(src + l2, &big, 2), l2 += 2;
    unsigned char *s2 = (unsigned char *)malloc(l2 + 800);
    memcpy(s2, src, l2), memset(s2 + l2, 0x33, 800);
    memset(dst + kMask, 0xcc, kGuard);
    Check(RleDecode16((char *)dst, (char *)s2, l2 + 765) == -1, "RleDecode16, a copy run crossing 601 x 601: -1");
    clean = true;
    for (int i = kMask; i < kMask + kGuard; i++)
        clean &= dst[i] == 0xcc;
    Check(clean, "RleDecode16, a copy run crossing 601 x 601: nothing written past the mask");
    free(s2), free(dst), free(ref);
}

static void TestLoadFilePart()
{
    WriteFile_("part.bin", "0123456789", 10);
    char *p = LoadFilePart("part.bin", 4);
    Check(p && !memcmp(p, "456789", 6), "LoadFilePart from offset 4: the last six bytes");
    delete[] p;
    Check(LoadFilePart("part.bin", 11) == 0, "LoadFilePart, an offset past the end: 0");
    Check(LoadFilePart("missing.bin", 0) == 0, "LoadFilePart, a missing file: 0");
    // SIM-224: a size reported for a file fopen cannot open (a folder of that name)
    CreateDirectoryA("folder.bin", 0);
    s_fakeName = "folder.bin", s_fakeSize = 64;
    Check(LoadFilePart((char *)"folder.bin", 0) == 0, "LoadFilePart, GetFileSize 64 but fopen fails (SIM-224): 0, no fread on NULL");
    s_fakeName = 0;
}

static void TestTerrainTypes()
{
    CreateDirectoryA("Data", 0), CreateDirectoryA("Data/Terrain", 0);
    const char *cfg = "[Terrain]\r\nTerrTypesNo=1\r\nTypeImageDimX=4\r\nTypeImageDimY=2\r\nDefaultTerrType=3\r\n";
    WriteFile_("Data/Terrain/Terrain.cfg", cfg, strlen(cfg));
    WriteFile_("Data/Terrain/TerrainTypes.raw", "\x01\x02\x01\x02\x01", 5);         // 5 of 8 bytes
    s_stabEnabled = 1;
    {
        CTerrainTypes t;
        bool fill = t.m_map != 0;
        for (int i = 0; i < 8 && fill; i++)
            fill = t.m_map[i] == 3;
        Check(fill, "SIM-224 on: a 5-byte TerrainTypes.raw for 4 x 2: dropped, the default type fill");
    }
    s_stabEnabled = 0;
    {
        CTerrainTypes t;
        Check(t.m_map && !memcmp(t.m_map, "\x01\x02\x01\x02\x01", 5), "SIM-224 off: the short raster is kept (1.4b)");
    }
    WriteFile_("Data/Terrain/TerrainTypes.raw", "\x01\x02\x01\x02\x01\x02\x01\x02", 8);
    for (int on = 0; on < 2; on++) {
        s_stabEnabled = on;
        CTerrainTypes t;
        Check(t.m_map && !memcmp(t.m_map, "\x01\x02\x01\x02\x01\x02\x01\x02", 8),
              on ? "SIM-224 on: a full raster is kept" : "SIM-224 off: a full raster is kept");
    }
    s_stabEnabled = 1;
}

static void Levels(int fix, const char *list, long *out, int *n)
{
    char cfg[512];
    sprintf(cfg, "[TerrainMaps]\r\nMapsNo=1\r\nInitialZoom=0\r\n[Map1]\r\nFormat=rle\r\nResolution=10,10,1\r\n"
                 "Tiles=1,1\r\nFile=map.rle\r\nZoomLevels=%s\r\n", list);
    WriteFile_("TerMaps.cfg", cfg, strlen(cfg));
    s_stabSw_FixMapZoomSort = fix;
    CTerrainMaps *m = new CTerrainMaps((char *)"TerMaps.cfg", 0, 8, 4);
    *n = m->m_zoomsNo;
    for (int i = 0; i < *n; i++)
        out[i] = m->m_zooms[i].m_level;
    delete m;
}

static void TestZoomSort()
{
    long z[32];
    int n;
    Levels(1, "100,800,200,400", z, &n);
    Check(n == 4 && z[0] == 800 && z[1] == 400 && z[2] == 200 && z[3] == 100,
          "SIM-226 on: levels 100,800,200,400 sorted 800,400,200,100");
    Levels(0, "100,800,200,400", z, &n);
    Check(n == 4 && z[0] == 100 && z[1] == 800 && z[2] == 400 && z[3] == 200,
          "SIM-226 off: 1.4b keeps the first level first (100,800,400,200)");
    Levels(1, "800,400,200,100", z, &n);
    long a[4] = {z[0], z[1], z[2], z[3]};
    Levels(0, "800,400,200,100", z, &n);
    Check(!memcmp(a, z, sizeof a) && a[0] == 800 && a[3] == 100, "SIM-226: a list already largest first: on = off");
}

static void TestReadRle()
{
    WriteFile_("map.rle", "x", 1);
    CTerrainMap m;
    m.m_file = (char *)"map.rle";
    char buf[6 * 3];
    memset(buf, 0x5a, sizeof buf);
    int ox = 7, oy = 7, before = s_messages;
    bool ok = m.ReadRle(buf, 6, 3, 0, 0, 0, 0, 1, &ox, &oy);
    bool zero = true;
    for (int i = 0; i < 18; i++)
        zero &= buf[i] == 0;
    Check(ok && zero && ox == 0 && oy == 0 && m.m_fp && s_messages == before + 1,
          "ReadRle: the not-implemented message, a zeroed 6 x 3 image, the file opened, true");
    fclose(m.m_fp);
    m.m_fp = 0;
    m.m_file = (char *)"no_such.rle";
    Check(!m.ReadRle(buf, 6, 3, 0, 0, 0, 0, 1, &ox, &oy), "ReadRle, a missing file: false");
    m.m_file = 0;
}

int main()
{
    s_stabEnabled = 1;
    printf("TestRle16\n"), fflush(stdout), TestRle16();
    printf("TestLoadFilePart\n"), fflush(stdout), TestLoadFilePart();
    printf("TestTerrainTypes\n"), fflush(stdout), TestTerrainTypes();
    printf("TestZoomSort\n"), fflush(stdout), TestZoomSort();
    printf("TestReadRle\n"), fflush(stdout), TestReadRle();
    printf("test_fixa_terrain: %d checks, %d failed\n", s_run, s_failed);
    return s_failed ? 1 : 0;
}
