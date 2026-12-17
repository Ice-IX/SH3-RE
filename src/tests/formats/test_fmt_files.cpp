// test_fmt_files.cpp -- T3 list 3 (file formats): the raw files.
//   * FileManager.dll's WriteBinaryFile / ReadBinaryFile (FILEMANAGER 0x10002d20 / 0x100032d0; ReadBinaryFile reads
//     through FileRead and the local protocol when no folder manager is set): bytes written (fresh, appended) read back
//     equal, size included; empty file; a missing file gives NULL;
//   * sh3.exe's save date record SSaveDate (<save>.dte, Menu/MapTools.cpp 0x4aa220-0x4aa3d0: five raw ints, year,
//     month, day, hour, minute): Save -> Load equal, the file is exactly 20 bytes in that order.
// Teeth: a changed byte is seen by both comparisons; a .dte cut to 19 bytes is refused (Load false).
// A .dte out of range (TEST_DECISIONS item 12, [Stability] CheckBrokenFiles): 1.4b (the plain build; the stab build
// with the switch or Enabled off) takes any five ints (month 13, hour 25 load); with the fix (fmt_files_stab) Load
// refuses a value that is not a date and time (false, the missing-file result the Replays page handles) and
// SH3Stability.log names the file; every valid date (29 February in leap years included) loads without a line.
// Built by run_tests.py with the real FileManager.cpp / LocalProto.cpp and Menu/MapTools.cpp.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FM_USE_LOCALPROTO
#include "../FileManager/FileManager.h"
#include "SaveDate.h"
#include "IMessageNet.h"
#include "fmt_stab.h"

static int g_fail, g_findings;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static unsigned g_seed = 5;
static unsigned Rand() { g_seed = g_seed * 1103515245 + 12345; return g_seed >> 8; }

static void Binary()
{
    static char data[70000], more[3000];
    for (unsigned i = 0; i < sizeof data; i++)
        data[i] = (char)Rand();
    for (unsigned i = 0; i < sizeof more; i++)
        more[i] = (char)Rand();
    DeleteFileA("bin.dat");
    CHECK(WriteBinaryFile((char *)"bin.dat", data, sizeof data, false));
    int n = -1;
    char *r = ReadBinaryFile((char *)"bin.dat", &n);
    CHECK(r && n == (int)sizeof data && memcmp(r, data, n) == 0);
    // append
    CHECK(WriteBinaryFile((char *)"bin.dat", more, sizeof more, true));
    char *r2 = ReadBinaryFile((char *)"bin.dat", &n);
    CHECK(r2 && n == (int)(sizeof data + sizeof more) && memcmp(r2, data, sizeof data) == 0 &&
          memcmp(r2 + sizeof data, more, sizeof more) == 0);
    // overwrite (not append) truncates
    CHECK(WriteBinaryFile((char *)"bin.dat", more, sizeof more, false));
    char *r3 = ReadBinaryFile((char *)"bin.dat", &n);
    CHECK(r3 && n == (int)sizeof more && memcmp(r3, more, n) == 0);
    // teeth: one byte changed on disk
    FILE *f = fopen("bin.dat", "r+b");
    fseek(f, 1234, SEEK_SET);
    fputc(more[1234] ^ 0x40, f);
    fclose(f);
    char *r4 = ReadBinaryFile((char *)"bin.dat", &n);
    CHECK(r4 && n == (int)sizeof more && memcmp(r4, more, n) != 0);
    // empty and missing
    CHECK(WriteBinaryFile((char *)"empty.dat", data, 0, false));
    char *r5 = ReadBinaryFile((char *)"empty.dat", &n);
    CHECK(n == 0);
    n = 7;
    CHECK(ReadBinaryFile((char *)"no_such_file.dat", &n) == 0 && n == 0);
    // a write into a missing folder fails
    CHECK(!WriteBinaryFile((char *)"no_such_dir\\x.dat", data, 10, false));
    (void)r5;
    printf("binary files: write / append / overwrite / read round trips checked\n");
}

static bool WriteDate(const char *name, int y, int mo, int d, int h, int mi)
{
    SSaveDate a;
    a.m_year = y, a.m_month = mo, a.m_day = d, a.m_hour = h, a.m_minute = mi;
    return a.Save(name);
}

static void SaveDate()
{
    bool fixed = FmtFixed();
    static const int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    FmtLogClear();
    for (int pass = 0; pass < 50; pass++) {
        SSaveDate a, b;
        a.m_year = 1939 + (int)(Rand() % 7);
        a.m_month = 1 + (int)(Rand() % 12);
        a.m_day = 1 + (int)(Rand() % kDays[a.m_month - 1]);
        a.m_hour = (int)(Rand() % 24);
        a.m_minute = (int)(Rand() % 60);
        bool valid = true;
        if (pass == 1)
            a.m_year = -1, a.m_minute = 0x7fffffff, valid = false;     // any int survives (1.4b)
        CHECK(a.Save("s.dte"));
        CHECK(b.Load("s.dte") == (valid || !fixed));
        if (valid || !fixed)
            CHECK(a.m_year == b.m_year && a.m_month == b.m_month && a.m_day == b.m_day && a.m_hour == b.m_hour &&
                  a.m_minute == b.m_minute);
        int raw[6] = { 0 };
        FILE *f = fopen("s.dte", "rb");
        size_t n = fread(raw, 1, sizeof raw, f);
        fclose(f);
        CHECK(n == 20 && raw[0] == a.m_year && raw[1] == a.m_month && raw[2] == a.m_day && raw[3] == a.m_hour &&
              raw[4] == a.m_minute);
        if (pass == 0) {
            // teeth: a changed byte; a cut record
            raw[2] = a.m_day == 1 ? 2 : 1;
            f = fopen("t.dte", "wb");
            fwrite(raw, 1, 20, f);
            fclose(f);
            SSaveDate c;
            CHECK(c.Load("t.dte") && c.m_day != a.m_day);
            f = fopen("t.dte", "wb");
            fwrite(raw, 1, 19, f);
            fclose(f);
            CHECK(!c.Load("t.dte"));
            CHECK(!c.Load("no_such_file.dte"));
            // longer than 20 bytes: the rest is ignored
            f = fopen("t.dte", "wb");
            fwrite(raw, 1, 24, f);
            fclose(f);
            CHECK(c.Load("t.dte"));
            CHECK(FmtLogLines(0) == 0);                     // (a cut or missing file: no range check, no line)
            FmtLogClear();
            // out of range: 1.4b takes the values as they are, the fix refuses each with a log line
            static const int bad[][5] = {
                { 1938, 13, 1, 12, 0 }, { 1938, 0, 1, 12, 0 }, { 1938, 6, 0, 12, 0 }, { 1938, 6, 31, 12, 0 },
                { 1941, 2, 29, 12, 0 }, { 1938, 6, 1, 25, 0 }, { 1938, 6, 1, 24, 0 }, { 1938, 6, 1, -1, 0 },
                { 1938, 6, 1, 12, 60 }, { 1938, 6, 1, 12, -1 }, { 999, 6, 1, 12, 0 }, { 10000, 6, 1, 12, 0 },
                { 1938, 13, 0, 25, 61 },
            };
            for (int k = 0; k < (int)(sizeof bad / sizeof bad[0]); k++) {
                const int *v = bad[k];
                CHECK(WriteDate("t.dte", v[0], v[1], v[2], v[3], v[4]));
                SSaveDate d;
                bool ok = d.Load("t.dte");
                CHECK(ok == !fixed);
                if (!fixed)
                    CHECK(d.m_year == v[0] && d.m_month == v[1] && d.m_day == v[2] && d.m_hour == v[3] &&
                          d.m_minute == v[4]);
                CHECK(FmtLogLines("t.dte") == (fixed ? k + 1 : 0));
            }
            if (fixed)
                FmtLogPrint();
            else
                printf("1.4b (%s): a .dte with month 13, day 0, hour 25, minute 61 (and 12 more out-of-range dates) "
                       "loads without an error\n", FmtMode());
            FmtLogClear();
            // valid edges: no line
            static const int good[][5] = {
                { 1940, 2, 29, 0, 0 }, { 2000, 2, 29, 23, 59 }, { 1939, 12, 31, 23, 59 }, { 1000, 1, 1, 0, 0 },
                { 9999, 12, 31, 0, 0 }, { 1945, 4, 30, 12, 30 },
            };
            for (int k = 0; k < (int)(sizeof good / sizeof good[0]); k++) {
                const int *v = good[k];
                CHECK(WriteDate("t.dte", v[0], v[1], v[2], v[3], v[4]));
                SSaveDate d;
                CHECK(d.Load("t.dte"));
            }
            CHECK(FmtLogLines(0) == 0);
        }
    }
    printf("save date (.dte): 50 round trips (%s)\n", FmtMode());
}

// CMapTools::Serialize (Menu/MapTools.cpp, sh3.exe 0x4ac7c0): the map tools' instant-save / network form is only the
// string "MapTool" (length byte + 7 characters); reading takes the string into an 8-byte stack buffer and ignores it.
// Driven through the real function on zeroed storage (qualified call; it touches no field).
class CMapTools { public: virtual void Serialize(MsgNet::CMsgStream *); };
static void MapToolsForm()
{
    static unsigned char mem[0x400];
    CMapTools *m = (CMapTools *)mem;
    unsigned char buf[64];
    MsgNet::CMsgStream s;
    memset(&s, 0, sizeof s);
    s.buffer = buf; s.size = sizeof buf; s.writing = true;
    m->CMapTools::Serialize(&s);
    CHECK(!s.error && s.pos == 8 && buf[0] == 7 && memcmp(buf + 1, "MapTool", 7) == 0);
    // its own form reads back without an error and consumes the same 8 bytes
    memset(&s, 0, sizeof s);
    s.buffer = buf; s.size = 8; s.writing = false;
    m->CMapTools::Serialize(&s);
    CHECK(!s.error && s.pos == 8);
    // teeth: one byte short sets the error
    memset(&s, 0, sizeof s);
    s.buffer = buf; s.size = 7; s.writing = false;
    m->CMapTools::Serialize(&s);
    CHECK(s.error);
    // (a string longer than 7 characters is not read here: in 1.4b's code, which this build runs, it would overrun the
    // 8-byte stack buffer; TD-09 / [Stability] FixMapToolsNameRead skips and refuses it: Stability/t7cases_fixa_dec.py)
    printf("CMapTools: the 8-byte form round trips\n");
}

int main()
{
    int parent = FmtStabMain();
    if (parent >= 0)
        return parent;
    Binary();
    SaveDate();
    MapToolsForm();
    printf("fmt_files: %d failure(s), %d finding(s)\n", g_fail, g_findings);
    return g_fail ? 1 : 0;
}
