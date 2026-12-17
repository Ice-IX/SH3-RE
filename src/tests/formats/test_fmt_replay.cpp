// test_fmt_replay.cpp -- T5 (docs/modernization/TEST_PLAN.md): the round trip of the replay file, the container of an
// in-mission save (.sav = save.tmp, .rsf = replay.tmp, .isf: docs/stability/GROUNDWORK.md 2.1-2.3), through the real
// Multiplayer.act code (Multiplayer/Replay.cpp: CReplayWriter 0x1000bb20.., CReplayReader 0x1000b620..; the stream
// helpers of FileTransfer.cpp, Client.cpp, NetworkTester.cpp, LobbyRemote.cpp), built by run_tests.py.
//
// Invariant: what the writer was given (the seed; per chunk the two time stamps, the machine and the bytes) is what
// the reader hands out, in order, for a fresh file, an appended one (a load continues the log) and the copy the save
// makes (SaveAs: save.tmp -> <name>.sav while recording).  The file format is fixed by the original (header
// "SH3/REP/FLE", version 1; big-endian chunk heads): a header written here is also checked byte for byte.
// Teeth: a wrong tag, a wrong version and a short header must be refused by Open.
// A cut last chunk (TEST_DECISIONS item 12, [Stability] CheckBrokenFiles): 1.4b (the plain build; the stab build with
// the switch or Enabled off) reads the whole chunks and drops the cut one without a word; with the fix
// (fmt_replay_stab) Open refuses the file (the load error a missing .sav gives) and SH3Stability.log names it.  Cut
// inside the last chunk's head and inside its data, and after a whole chunk (no error: a file may end there).  Every
// intact file the round trips wrote opens with the fix and writes no line.
// A flipped byte is not seen (the format has no checksum): a FINDING line, original behaviour (the checksum needs a
// user decision: a file-format change).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Replay.h"
#include "fmt_stab.h"

static int g_fail, g_findings;
#define CHECK(c) do { if (!(c)) { g_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static void Finding(const char *s) { g_findings++; printf("  FINDING: %s\n", s); }

struct SChunkRef
{
    float time, offset;
    unsigned char machine;
    unsigned int size;
    unsigned char data[0x7000];
};
static SChunkRef g_ref[40];
static int g_nRef;
static int g_mismatch;      // chunks that differ from g_ref (ReadAll without check: the comparison's teeth)

static unsigned g_seed = 1;
static unsigned Rand() { g_seed = g_seed * 1103515245 + 12345; return g_seed >> 8; }

// Chunks with sizes from 1 byte to 0x7000 (the read-ahead buffer is 0x8000), random bytes, machines 0..7, times as
// the game's writer stamps them (Advance between chunks; an offset set apart as when a recording is continued).
static void MakeChunks(int n)
{
    g_nRef = n;
    for (int i = 0; i < n; i++) {
        SChunkRef &c = g_ref[i];
        c.size = i == 3 ? 0x7000 : i == 4 ? 1 : 1 + Rand() % 600;
        c.machine = (unsigned char)(Rand() % 8);
        for (unsigned k = 0; k < c.size; k++)
            c.data[k] = (unsigned char)Rand();
    }
}

static void WriteChunks(CReplayWriter &w, int from, int to)
{
    for (int i = from; i < to; i++) {
        w.Advance(0.0333f * (1 + i % 3));
        if (i == 7)
            w.SetOffset(12345.5f);
        g_ref[i].time = w.m_Timer.m_fTime;
        g_ref[i].offset = w.m_Timer.m_fOffset;
        CHECK(w.SendNetChunk(g_ref[i].data, g_ref[i].size, (i & 1) != 0, g_ref[i].machine) == 1);
    }
}

// Reads the whole file; returns the chunk count, -1 when Open refuses it.  Checks every chunk against g_ref.
static int ReadAll(const char *path, int seed, int expect, bool check = true)
{
    CReplayReader *r = new CReplayReader;
    if (!r->Open((char *)path)) {
        delete r;
        return -1;
    }
    if (check)
        CHECK(r->GetSeed() == seed);
    r->SetOffset(1e30f);        // every chunk is due
    int n = 0;
    for (;;) {
        float a = 0, b = 0;
        bool more = r->GetChunkTime(&a, &b);
        void *data = 0;
        unsigned int size = 0;
        unsigned char machine = 0;
        r->GetChunk(&data, &size, &machine);
        if (!data) {
            CHECK(!more || !check);
            break;
        }
        if (!check && n < g_nRef && (size != g_ref[n].size || memcmp(data, g_ref[n].data, size)))
            g_mismatch++;
        if (check && n < expect) {
            const SChunkRef &c = g_ref[n];
            CHECK(size == c.size);
            CHECK(machine == c.machine);
            CHECK(memcmp(&a, &c.offset, 4) == 0);     // GetChunkTime hands out the offset stamp (m_fStart) twice
            CHECK(size == c.size && memcmp(data, c.data, size) == 0);
        }
        n++;
    }
    // (IsEof stays false at the end of a file: Fill sets m_bEof only when NextFile has not set m_bDone, 0x1000b160;
    //  the format test does not depend on it)
    delete r;
    return n;
}

static long FileSize(const char *p)
{
    FILE *f = fopen(p, "rb");
    if (!f)
        return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}

static void CopyPart(const char *src, const char *dst, long n, long flipAt = -1)
{
    FILE *f = fopen(src, "rb");
    char *b = (char *)malloc(n > 0 ? n : 1);
    long got = (long)fread(b, 1, n, f);
    fclose(f);
    if (flipAt >= 0 && flipAt < got)
        b[flipAt] ^= 0x40;
    f = fopen(dst, "wb");
    fwrite(b, 1, got, f);
    fclose(f);
    free(b);
}

static void TestRoundTrip()
{
    MakeChunks(20);
    CReplayWriter *w = new CReplayWriter;
    CHECK(w->Open((char *)"rt.tmp", 0x1234567, false));
    WriteChunks(*w, 0, 12);
    // the save: a copy of the running log while it keeps recording (CPageModeC::Load: save.tmp -> <name>.sav)
    CHECK(w->SaveAs((char *)"rt_copy.sav"));
    CHECK(!w->IsClosed());
    WriteChunks(*w, 12, 16);
    CHECK(w->Close());
    delete w;
    // the header as the original writes it (SReplayFileHead::Serialize 0x1000b540 through CMPStream::WriteString
    // 0x100036c0 and WriteInt 0x1000a3f0): length byte 11, "SH3/REP/FLE", version 1 and the seed big-endian
    {
        static const unsigned char want[20] = { 11, 'S', 'H', '3', '/', 'R', 'E', 'P', '/', 'F', 'L', 'E',
                                                0, 0, 0, 1, 0x01, 0x23, 0x45, 0x67 };
        FILE *f = fopen("rt.tmp", "rb");
        unsigned char h[20];
        size_t n = fread(h, 1, sizeof h, f);
        fclose(f);
        CHECK(n == sizeof h && memcmp(h, want, sizeof h) == 0);
    }
    CHECK(ReadAll("rt.tmp", 0x1234567, 16) == 16);
    CHECK(ReadAll("rt_copy.sav", 0x1234567, 12) == 12);
    // a load continues the log in append mode (CPageModeB::Run): the old chunks, then the new ones
    w = new CReplayWriter;
    CHECK(w->Open((char *)"rt.tmp", 0, true));
    WriteChunks(*w, 16, 20);
    CHECK(w->Close());
    delete w;
    CHECK(ReadAll("rt.tmp", 0x1234567, 20) == 20);
    // the converter (the file copy of the save/load files, .psc etc.)
    CHECK(g_ReplayConverter.ConvertFile((char *)"rt.tmp", (char *)"rt_conv.tmp") == 0);
    CHECK(FileSize("rt_conv.tmp") == FileSize("rt.tmp"));
    CHECK(ReadAll("rt_conv.tmp", 0x1234567, 20) == 20);
    remove("rt_copy.sav");
    remove("rt_conv.tmp");
}

static void TestCorrupted()
{
    long size = FileSize("rt.tmp");
    // header: a wrong tag, a wrong version, a cut header: refused
    {
        FILE *f = fopen("rt.tmp", "rb");
        unsigned char *b = (unsigned char *)malloc(size);
        fread(b, 1, size, f);
        fclose(f);
        unsigned char *tag = 0;
        for (long i = 0; i + 11 < size && !tag; i++)
            if (!memcmp(b + i, "SH3/REP/FLE", 11))
                tag = b + i;
        CHECK(tag != 0);
        if (tag) {
            long t = (long)(tag - b);
            CopyPart("rt.tmp", "bad.tmp", size, t + 4);             // "SH3/" -> "SH3o"
            CHECK(ReadAll("bad.tmp", 0, 0, false) == -1);
            long v = t + 11;
            while (b[v] == 0 && v < t + 16) v++;                    // the version's low byte (1)
            CopyPart("rt.tmp", "bad.tmp", size, v);                 // 1 -> 0x41
            CHECK(ReadAll("bad.tmp", 0, 0, false) == -1);
            CopyPart("rt.tmp", "bad.tmp", t + 8);                   // the file ends inside the header
            CHECK(ReadAll("bad.tmp", 0, 0, false) == -1);
        }
        free(b);
    }
    // the last chunk cut short (a crash or a full disk while the log was written: GROUNDWORK 2.4 item 1): inside its
    // data, inside its 11-byte head; and the file cut after the 19th whole chunk (a valid shorter log)
    {
        bool fixed = FmtFixed();
        long last = size - 11 - (long)g_ref[19].size;       // where the 20th chunk begins
        long cuts[3] = { size - 3, last + 5, last };
        for (int k = 0; k < 3; k++) {
            FmtLogClear();
            CopyPart("rt.tmp", "bad.tmp", cuts[k]);
            int n = ReadAll("bad.tmp", 0x1234567, 19, true);
            bool cut = k < 2;
            if (fixed && cut) {
                CHECK(n == -1);                             // refused
                CHECK(FmtLogLines("bad.tmp") == 1);
                FmtLogPrint();
            } else {
                CHECK(n == 19);                             // the whole chunks are read, the cut one dropped
                CHECK(FmtLogLines(0) == 0);
            }
        }
        if (!fixed)
            printf("1.4b (%s): a log whose last chunk is cut short (in its data or its head) is read without a report "
                   "(the chunk is dropped silently; a load replays one message less)\n", FmtMode());
        FmtLogClear();
    }
    // one byte of a chunk's data flipped: no checksum
    {
        CopyPart("rt.tmp", "bad.tmp", size, size / 2);
        g_mismatch = 0;
        int n = ReadAll("bad.tmp", 0, 0, false);
        CHECK(g_mismatch == 1);     // teeth: the round-trip comparison sees the changed chunk
        if (n == 20)
            Finding("CReplayReader: a flipped byte inside a chunk is read without a report (the format has no "
                    "checksum; the message is replayed with the changed byte)");
    }
    remove("bad.tmp");
}

int main()
{
    int parent = FmtStabMain();
    if (parent >= 0)
        return parent;
    printf("fmt_replay: %s\n", FmtMode());
    FmtLogClear();
    TestRoundTrip();
    CHECK(FmtLogLines(0) == 0);         // no false alarm on the intact files of the round trips
    TestCorrupted();
    remove("rt.tmp");
    printf("fmt_replay: %d failure(s), %d finding(s)\n", g_fail, g_findings);
    return g_fail ? 1 : 0;
}
