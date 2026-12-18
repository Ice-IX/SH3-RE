// test_ffmpeg.cpp (stage 3c X3, x64 only): movietex's x64 Bink calls (movietex/bink_ffmpeg.h, FFmpeg 9.x loaded at
// run time) driven as movietex.cpp drives them.  run_ffmpeg.py builds and runs it and checks what it writes.
//
//   test_ffmpeg frames DLLDIR BIK OUT N   FFmpeg from DLLDIR: the header values, the FFmpeg ABI reads (stream,
//                                         codec parameters, frame size), N frames in NO_PRELOAD_LOOP order
//                                         (BinkGoto(n), BinkDoFrame, BinkCopyToBuffer(buf, -W*4, H, 0, 0, ...)) into
//                                         OUT (raw, W*H*4 a frame), the same frames in NO_PRELOAD_SEQUENTIAL order
//                                         (BinkDoFrame, BinkNextFrame), guard bytes, and the loop: every frame to the
//                                         last, then BinkGoto(1) / (2) give frames 1 and 2 again
//   test_ffmpeg missing EMPTYDIR BIK      no DLLs in EMPTYDIR: BinkOpen still opens the movie, every frame is black,
//                                         exactly one log line; a missing file gives NULL
// Prints "key value" lines and "FAIL ..." lines; exit status 0 = no FAIL.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <vector>

static int g_logLines;
static void TestLog(const char *text)
{
    g_logLines++;
    printf("log %s\n", text);
}
#define BINKFF_LOG(text) TestLog(text)
#include "bink_ffmpeg.h"

static int g_fails;
#define CHECK(c, ...) do { if (!(c)) { g_fails++; printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const int GUARD = 4096;

struct Buffer
{
    std::vector<unsigned char> mem;
    size_t size;
    Buffer(size_t n) : mem(n + 2 * GUARD, 0xA5), size(n) {}
    unsigned char *data() { return &mem[GUARD]; }
    bool guards() const
    {
        for (int i = 0; i < GUARD; i++)
            if (mem[i] != 0xA5 || mem[GUARD + size + i] != 0xA5)
                return false;
        return true;
    }
};

static void Copy(HBINK b, Buffer &buf)
{
    BinkCopyToBuffer(b, buf.data(), -(S32)b->Width * 4, b->Height, 0, 0, BINKSURFACE32RA | BINKCOPYALL);
    CHECK(buf.guards(), "BinkCopyToBuffer wrote outside the W*H*4 buffer");
}

static int Frames(const char *dir, const char *bik, const char *out, int n)
{
    binkff::SetDllDir(dir);
    BinkSetSoundTrack(0, 0);
    HBINK b = BinkOpen(bik, BINKSNDTRACK | BINKNOTHREADEDIO);
    CHECK(b != 0, "BinkOpen(%s) failed", bik);
    if (!b)
        return 1;
    binkff::Movie *m = (binkff::Movie *)b;
    printf("width %u\nheight %u\nframes %u\nfps %u/%u\nloaded %d\n", b->Width, b->Height, b->Frames, m->fpsNum,
           m->fpsDen, binkff::s_state);
    CHECK(binkff::s_state == 1 && m->dec, "FFmpeg not loaded / the movie not opened (log lines: %d)", g_logLines);
    if (!m->dec)
        return 1;
    // the ABI reads: the chosen stream's codec parameters (codec_type +0, codec_id +4 of AVCodecParameters)
    binkff::AVCodecParameters *par = binkff::StreamPar(binkff::FmtStreamList(m->fmt)[m->stream]);
    printf("streams %u\nstream %d\ncodec_type %d\ncodec_id %d\n", binkff::FmtStreams(m->fmt), m->stream,
           *(int *)par, *((int *)par + 1));
    CHECK(*(int *)par == 0 && *((int *)par + 1) == 135, "stream %d: codec_type %d, codec_id %d (want 0, 135 binkvideo)",
          m->stream, *(int *)par, *((int *)par + 1));
    size_t size = (size_t)b->Width * b->Height * 4;
    Buffer buf(size);
    std::vector<unsigned char> first, second;
    FILE *f = fopen(out, "wb");
    CHECK(f != 0, "cannot write %s", out);
    if (!f)
        return 1;
    // NO_PRELOAD_LOOP order (movietex's m_nFrame 0, 1, ...: BinkGoto(m_nFrame + 1) before each BinkDoFrame)
    std::vector<std::vector<unsigned char> > loop;
    for (int i = 0; i < n && (U32)i < b->Frames; i++) {
        BinkGoto(b, i + 1, 0);
        BinkDoFrame(b);
        CHECK(b->FrameNum == (U32)i + 1, "FrameNum %u after BinkGoto(%d) + BinkDoFrame", b->FrameNum, i + 1);
        Copy(b, buf);
        if (i == 0)
            printf("frame_format %d\nframe_size %dx%d\n", binkff::FrameFormat(m->frame), binkff::FrameWidth(m->frame),
                   binkff::FrameHeight(m->frame));
        CHECK((U32)binkff::FrameWidth(m->frame) == b->Width && (U32)binkff::FrameHeight(m->frame) == b->Height,
              "decoded frame %dx%d, header %ux%u", binkff::FrameWidth(m->frame), binkff::FrameHeight(m->frame),
              b->Width, b->Height);
        fwrite(buf.data(), 1, size, f);
        loop.push_back(std::vector<unsigned char>(buf.data(), buf.data() + size));
    }
    fclose(f);
    // the loop: on to the last frame, then frames 1 and 2 again (NO_PRELOAD_LOOP's wrap)
    for (U32 i = (U32)loop.size() + 1; i <= b->Frames; i++) {
        BinkGoto(b, i, 0);
        BinkDoFrame(b);
    }
    printf("decoded_to %u\n", m->decoded);
    CHECK(m->decoded == b->Frames, "the decoder stopped at frame %u of %u", m->decoded, b->Frames);
    for (U32 i = 1; i <= 2 && i <= loop.size(); i++) {
        BinkGoto(b, i, 0);
        BinkDoFrame(b);
        Copy(b, buf);
        CHECK(memcmp(buf.data(), &loop[i - 1][0], size) == 0, "after the last frame, frame %u differs from the first pass", i);
    }
    BinkClose(b);
    // NO_PRELOAD_SEQUENTIAL order on a new handle: BinkGoto(1), then BinkDoFrame / BinkNextFrame
    b = BinkOpen(bik, BINKSNDTRACK | BINKNOTHREADEDIO);
    CHECK(b != 0, "second BinkOpen failed");
    if (!b)
        return 1;
    BinkGoto(b, 1, 0);
    for (size_t i = 0; i < loop.size(); i++) {
        BinkDoFrame(b);
        Copy(b, buf);
        CHECK(memcmp(buf.data(), &loop[i][0], size) == 0, "sequential frame %u differs from BinkGoto's", (unsigned)i + 1);
        BinkNextFrame(b);
    }
    BinkClose(b);
    printf("log_lines %d\n", g_logLines);
    CHECK(g_logLines == 0, "%d log lines with FFmpeg present", g_logLines);
    return 0;
}

static int Missing(const char *dir, const char *bik)
{
    binkff::SetDllDir(dir);
    CHECK(BinkOpen("no such movie.bik", 0) == 0, "BinkOpen of a missing file is not NULL");
    BinkSetSoundTrack(0, 0);
    HBINK b = BinkOpen(bik, BINKSNDTRACK | BINKNOTHREADEDIO);
    CHECK(b != 0, "BinkOpen(%s) failed without the DLLs (D6: it opens, black)", bik);
    if (!b)
        return 1;
    printf("width %u\nheight %u\nframes %u\nloaded %d\n", b->Width, b->Height, b->Frames, binkff::s_state);
    size_t size = (size_t)b->Width * b->Height * 4;
    Buffer buf(size);
    for (U32 i = 1; i <= 3; i++) {     // NO_PRELOAD_LOOP's calls; the buffer starts non-zero
        memset(buf.data(), 0x5A, size);
        BinkGoto(b, i, 0);
        BinkDoFrame(b);
        BinkService(b);
        Copy(b, buf);
        BinkWait(b);
        size_t nz = 0;
        for (size_t k = 0; k < size; k++)
            nz += buf.data()[k] != 0;
        CHECK(nz == 0, "frame %u: %u non-zero bytes without FFmpeg (want black)", i, (unsigned)nz);
    }
    BinkClose(b);
    b = BinkOpen(bik, BINKSNDTRACK | BINKNOTHREADEDIO);     // a second movie: no second log line
    CHECK(b != 0, "second BinkOpen failed");
    BinkClose(b);
    printf("log_lines %d\n", g_logLines);
    CHECK(g_logLines == 1, "%d log lines without the DLLs (want exactly 1)", g_logLines);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 6 && !strcmp(argv[1], "frames"))
        Frames(argv[2], argv[3], argv[4], atoi(argv[5]));
    else if (argc == 4 && !strcmp(argv[1], "missing"))
        Missing(argv[2], argv[3]);
    else {
        printf("usage: test_ffmpeg frames DLLDIR BIK OUT N | missing EMPTYDIR BIK\n");
        return 2;
    }
    printf("%s\n", g_fails ? "FAILED" : "ok");
    return g_fails ? 1 : 0;
}
