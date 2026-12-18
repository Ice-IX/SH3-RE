// bink_ffmpeg.h - x64 only (stage 3c X3, D5-D7): the Bink calls of movietex.cpp (bink.h) on FFmpeg 9.x, loaded at
// run time.  There is no 64-bit binkw32.dll; x86 keeps RAD's (this file is empty there).  movietex.cpp includes it
// once, at its end; src/tests/movietex/test_ffmpeg.cpp includes it on its own (with BINKFF_LOG).
//
// FFmpeg is not linked and none of its headers or code is here: the four DLLs of a "shared" FFmpeg 9.x build are
// loaded from the game folder (the folder of the running exe) with LoadLibraryEx / GetProcAddress, by name:
//   avformat-63.dll, avcodec-63.dll, avutil-61.dll, swscale-10.dll   (and what they import, e.g. swresample-7.dll)
// Only long-stable entry points are used: avformat_open_input, avformat_find_stream_info, av_find_best_stream,
// av_read_frame, av_seek_frame, avformat_close_input; avcodec_alloc_context3, avcodec_parameters_to_context,
// avcodec_open2, avcodec_send_packet, avcodec_receive_frame, avcodec_flush_buffers, avcodec_free_context,
// av_packet_alloc / _unref / _free; av_frame_alloc / _free, av_log_set_level; sws_getContext, sws_scale,
// sws_freeContext; and the four *_version functions (the majors must be 63 / 63 / 61 / 10).
//
// What movietex gets is what RAD's binkw32 gives it (docs/modernization/BINK_DECODER.md, measured with
// src/tests/movietex/bink_ref.py): the frame as bytes R, G, B, A with A = 0, rows bottom-up for movietex's negative
// pitch (the video's top row in the buffer's last row), Width / Height / Frames from the Bink header, FrameNum
// 1-based, BinkGoto(n) + BinkDoFrame giving frame n (back to 1 rewinds: NO_PRELOAD_LOOP's wrap), BinkWait at the
// file's frame rate.  The colour conversion is FFmpeg's default (swscale, SWS_BICUBIC: what `ffmpeg -pix_fmt rgba`
// gives; src/tests/movietex/run_ffmpeg.py compares the two).
//
// D6: without the DLLs (or with other versions, or when FFmpeg cannot open the movie) BinkOpen still succeeds for a
// readable Bink file and every frame is black (all bytes 0), and the log gets one line saying why; a file that is
// missing or not Bink 1 gives NULL, as with RAD (movietex logs its name).
#ifndef MOVIETEX_BINK_FFMPEG_H
#define MOVIETEX_BINK_FFMPEG_H
#ifdef _M_X64

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "bink.h"

#ifndef BINKFF_LOG
#define BINKFF_LOG(text) WriteMessage(text)
#endif

namespace binkff {

// ---- FFmpeg 9.x ABI (x64): our own minimal declarations, from the public API documentation; the few struct members
// read here have these offsets in libavformat 63 / libavcodec 63 / libavutil 61 and were checked against the 9.1
// DLLs (run_ffmpeg.py: the test program reads them from a real file and checks what it finds).
struct AVFormatContext;     // +44 unsigned nb_streams, +48 AVStream **streams
struct AVStream;            // +8 int index, +16 AVCodecParameters *codecpar
struct AVCodec;
struct AVCodecContext;
struct AVCodecParameters;
struct AVPacket;            // +36 int stream_index
struct AVFrame;             // +0 uint8_t *data[8], +64 int linesize[8], +104 int width, +108 int height, +116 int format
struct SwsContext;

enum {
    AVMEDIA_TYPE_VIDEO = 0,
    AV_PIX_FMT_RGBA = 26,
    SWS_BICUBIC = 4,
    AVSEEK_FLAG_BACKWARD = 1,
    AV_LOG_QUIET = -8,
    AVERROR_EAGAIN = -11,                   // AVERROR(EAGAIN) on Windows
};

inline unsigned       FmtStreams(AVFormatContext *f)  { return *(unsigned *)((char *)f + 44); }
inline AVStream     **FmtStreamList(AVFormatContext *f) { return *(AVStream ***)((char *)f + 48); }
inline int            StreamIndex(AVStream *s)        { return *(int *)((char *)s + 8); }
inline AVCodecParameters *StreamPar(AVStream *s)      { return *(AVCodecParameters **)((char *)s + 16); }
inline int            PacketStream(AVPacket *p)       { return *(int *)((char *)p + 36); }
inline unsigned char **FrameData(AVFrame *f)          { return (unsigned char **)f; }
inline int           *FrameLinesize(AVFrame *f)       { return (int *)((char *)f + 64); }
inline int            FrameWidth(AVFrame *f)          { return *(int *)((char *)f + 104); }
inline int            FrameHeight(AVFrame *f)         { return *(int *)((char *)f + 108); }
inline int            FrameFormat(AVFrame *f)         { return *(int *)((char *)f + 116); }

struct Api
{
    unsigned (*avformat_version)();
    int  (*avformat_open_input)(AVFormatContext **ps, const char *url, const void *fmt, void **options);
    int  (*avformat_find_stream_info)(AVFormatContext *ic, void **options);
    int  (*av_find_best_stream)(AVFormatContext *ic, int type, int wanted, int related, const AVCodec **dec, int flags);
    int  (*av_read_frame)(AVFormatContext *s, AVPacket *pkt);
    int  (*av_seek_frame)(AVFormatContext *s, int stream, __int64 ts, int flags);
    void (*avformat_close_input)(AVFormatContext **s);
    unsigned (*avcodec_version)();
    AVCodecContext *(*avcodec_alloc_context3)(const AVCodec *codec);
    int  (*avcodec_parameters_to_context)(AVCodecContext *ctx, const AVCodecParameters *par);
    int  (*avcodec_open2)(AVCodecContext *ctx, const AVCodec *codec, void **options);
    int  (*avcodec_send_packet)(AVCodecContext *ctx, const AVPacket *pkt);
    int  (*avcodec_receive_frame)(AVCodecContext *ctx, AVFrame *frame);
    void (*avcodec_flush_buffers)(AVCodecContext *ctx);
    void (*avcodec_free_context)(AVCodecContext **ctx);
    AVPacket *(*av_packet_alloc)();
    void (*av_packet_unref)(AVPacket *pkt);
    void (*av_packet_free)(AVPacket **pkt);
    unsigned (*avutil_version)();
    AVFrame *(*av_frame_alloc)();
    void (*av_frame_free)(AVFrame **frame);
    void (*av_log_set_level)(int level);
    unsigned (*swscale_version)();
    SwsContext *(*sws_getContext)(int sw, int sh, int sfmt, int dw, int dh, int dfmt, int flags, void *sf, void *df,
                                  const double *param);
    int  (*sws_scale)(SwsContext *c, const unsigned char *const src[], const int srcStride[], int y, int h,
                      unsigned char *const dst[], const int dstStride[]);
    void (*sws_freeContext)(SwsContext *c);
};

static Api  s_api;
static int  s_state;                // 0 not tried, 1 loaded, -1 unavailable
static char s_dir[MAX_PATH];        // the DLLs' folder (empty: the exe's)
static bool s_logged;

static void LogOnce(const char *text)
{
    if (s_logged)
        return;
    s_logged = true;
    char line[MAX_PATH + 400];
    _snprintf(line, sizeof(line) - 1, "movietex: %s", text);
    line[sizeof(line) - 1] = 0;
    BINKFF_LOG(line);
}

// The folder the DLLs are loaded from (tests); default the running exe's.
inline void SetDllDir(const char *dir)
{
    strncpy(s_dir, dir ? dir : "", sizeof(s_dir) - 1);
    s_dir[sizeof(s_dir) - 1] = 0;
    s_state = 0;
    s_logged = false;
}

static bool Load()
{
    if (s_state)
        return s_state > 0;
    s_state = -1;
    char dir[MAX_PATH];
    if (s_dir[0])
        _snprintf(dir, sizeof(dir) - 1, "%s\\", s_dir);
    else {
        DWORD n = GetModuleFileNameA(NULL, dir, sizeof(dir) - 1);
        dir[n < sizeof(dir) ? n : sizeof(dir) - 1] = 0;
        char *slash = strrchr(dir, '\\');
        if (slash)
            slash[1] = 0;
        else
            dir[0] = 0;
    }
    dir[sizeof(dir) - 1] = 0;
    static const char *const names[4] = { "avutil-61.dll", "swscale-10.dll", "avcodec-63.dll", "avformat-63.dll" };
    HMODULE mod[4];
    char path[MAX_PATH + 32], why[MAX_PATH + 300];
    for (int i = 0; i < 4; i++) {
        _snprintf(path, sizeof(path) - 1, "%s%s", dir, names[i]);
        path[sizeof(path) - 1] = 0;
        // the full path and LOAD_WITH_ALTERED_SEARCH_PATH: the DLL's own imports come from its folder too
        mod[i] = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!mod[i]) {
            _snprintf(why, sizeof(why) - 1, "%s not loaded (error %lu): Bink movies stay black on x64 without FFmpeg 9.x "
                      "(avformat-63, avcodec-63, avutil-61, swscale-10 and their swresample-7.dll in the game folder)",
                      path, GetLastError());
            why[sizeof(why) - 1] = 0;
            LogOnce(why);
            return false;
        }
    }
    struct { int mod; const char *name; void **slot; } const fns[] = {
#define BINKFF_FN(m, f) { m, #f, (void **)&s_api.f }
        BINKFF_FN(3, avformat_version), BINKFF_FN(3, avformat_open_input), BINKFF_FN(3, avformat_find_stream_info),
        BINKFF_FN(3, av_find_best_stream), BINKFF_FN(3, av_read_frame), BINKFF_FN(3, av_seek_frame),
        BINKFF_FN(3, avformat_close_input),
        BINKFF_FN(2, avcodec_version), BINKFF_FN(2, avcodec_alloc_context3), BINKFF_FN(2, avcodec_parameters_to_context),
        BINKFF_FN(2, avcodec_open2), BINKFF_FN(2, avcodec_send_packet), BINKFF_FN(2, avcodec_receive_frame),
        BINKFF_FN(2, avcodec_flush_buffers), BINKFF_FN(2, avcodec_free_context), BINKFF_FN(2, av_packet_alloc),
        BINKFF_FN(2, av_packet_unref), BINKFF_FN(2, av_packet_free),
        BINKFF_FN(0, avutil_version), BINKFF_FN(0, av_frame_alloc), BINKFF_FN(0, av_frame_free),
        BINKFF_FN(0, av_log_set_level),
        BINKFF_FN(1, swscale_version), BINKFF_FN(1, sws_getContext), BINKFF_FN(1, sws_scale),
        BINKFF_FN(1, sws_freeContext),
#undef BINKFF_FN
    };
    for (size_t i = 0; i < sizeof(fns) / sizeof(fns[0]); i++) {
        *fns[i].slot = (void *)GetProcAddress(mod[fns[i].mod], fns[i].name);
        if (!*fns[i].slot) {
            _snprintf(why, sizeof(why) - 1, "%s has no %s: Bink movies stay black (x64 needs FFmpeg 9.x)",
                      names[fns[i].mod], fns[i].name);
            why[sizeof(why) - 1] = 0;
            LogOnce(why);
            return false;
        }
    }
    unsigned v[4] = { s_api.avutil_version() >> 16, s_api.swscale_version() >> 16, s_api.avcodec_version() >> 16,
                      s_api.avformat_version() >> 16 };
    static const unsigned want[4] = { 61, 10, 63, 63 };
    for (int i = 0; i < 4; i++)
        if (v[i] != want[i]) {
            _snprintf(why, sizeof(why) - 1, "%s reports major version %u, not %u: Bink movies stay black (x64 needs "
                      "FFmpeg 9.x)", names[i], v[i], want[i]);
            why[sizeof(why) - 1] = 0;
            LogOnce(why);
            return false;
        }
    s_api.av_log_set_level(AV_LOG_QUIET);
    s_state = 1;
    return true;
}

// The HBINK movietex sees (bink.h's BINK first) and our decoder state.
struct Movie
{
    BINK              pub;          // Width, Height, Frames, FrameNum (the next BinkDoFrame's frame, 1-based)
    unsigned          fpsNum, fpsDen;
    char             *url;          // UTF-8 for FFmpeg
    AVFormatContext  *fmt;
    AVCodecContext   *dec;
    AVPacket         *pkt;
    AVFrame          *frame;
    SwsContext       *sws;
    int               swsW, swsH, swsFmt;
    unsigned char    *rgba;         // the converted frame, top-down, swsW * swsH * 4
    int               stream;
    unsigned          decoded;      // the frame in `frame` (1-based), 0 none
    bool              eof;          // the demuxer is at its end (the decoder is draining)
    bool              have;         // rgba holds `decoded`
    DWORD             lastTick;     // BinkWait: the last BinkDoFrame
};

static void CloseStreams(Movie *m)
{
    if (m->dec)
        s_api.avcodec_free_context(&m->dec);
    if (m->fmt)
        s_api.avformat_close_input(&m->fmt);
    m->dec = 0;
    m->fmt = 0;
}

// Opens the file and its video decoder; false (all freed) when FFmpeg cannot.
static bool OpenStreams(Movie *m, const char **step)
{
    const AVCodec *codec = 0;
    *step = "avformat_open_input";
    if (s_api.avformat_open_input(&m->fmt, m->url, 0, 0) < 0) {
        m->fmt = 0;
        return false;
    }
    *step = "avformat_find_stream_info";
    if (s_api.avformat_find_stream_info(m->fmt, 0) < 0)
        goto fail;
    *step = "av_find_best_stream";
    m->stream = s_api.av_find_best_stream(m->fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (m->stream < 0 || !codec)
        goto fail;
    *step = "the stream list (FFmpeg ABI)";
    if ((unsigned)m->stream >= FmtStreams(m->fmt) || StreamIndex(FmtStreamList(m->fmt)[m->stream]) != m->stream)
        goto fail;
    *step = "avcodec_open2";
    m->dec = s_api.avcodec_alloc_context3(codec);
    if (!m->dec || s_api.avcodec_parameters_to_context(m->dec, StreamPar(FmtStreamList(m->fmt)[m->stream])) < 0
        || s_api.avcodec_open2(m->dec, codec, 0) < 0)
        goto fail;
    m->decoded = 0;
    m->eof = false;
    return true;
fail:
    CloseStreams(m);
    return false;
}

// Back to the first frame: a seek to 0, else the file opened again.
static bool Rewind(Movie *m)
{
    m->decoded = 0;
    m->eof = false;
    if (s_api.av_seek_frame(m->fmt, m->stream, 0, AVSEEK_FLAG_BACKWARD) >= 0) {
        s_api.avcodec_flush_buffers(m->dec);
        return true;
    }
    CloseStreams(m);
    const char *step;
    return OpenStreams(m, &step);
}

// The next frame of the stream into m->frame.
static bool DecodeNext(Movie *m)
{
    for (;;) {
        int r = s_api.avcodec_receive_frame(m->dec, m->frame);
        if (r == 0)
            return true;
        if (r != AVERROR_EAGAIN || m->eof)
            return false;
        if (s_api.av_read_frame(m->fmt, m->pkt) < 0) {
            m->eof = true;
            s_api.avcodec_send_packet(m->dec, 0);   // drain
            continue;
        }
        if (PacketStream(m->pkt) == m->stream)
            s_api.avcodec_send_packet(m->dec, m->pkt);
        s_api.av_packet_unref(m->pkt);
    }
}

// m->frame converted to RGBA (FFmpeg's default conversion), top-down, into m->rgba.
static bool Convert(Movie *m)
{
    int w = FrameWidth(m->frame), h = FrameHeight(m->frame), f = FrameFormat(m->frame);
    if (w <= 0 || h <= 0)
        return false;
    if (!m->sws || w != m->swsW || h != m->swsH || f != m->swsFmt) {
        if (m->sws)
            s_api.sws_freeContext(m->sws);
        free(m->rgba);
        m->rgba = (unsigned char *)malloc((size_t)w * h * 4);
        m->sws = s_api.sws_getContext(w, h, f, w, h, AV_PIX_FMT_RGBA, SWS_BICUBIC, 0, 0, 0);
        m->swsW = w;
        m->swsH = h;
        m->swsFmt = f;
        if (!m->sws || !m->rgba)
            return false;
    }
    unsigned char *dst[4] = { m->rgba, 0, 0, 0 };
    int stride[4] = { w * 4, 0, 0, 0 };
    return s_api.sws_scale(m->sws, FrameData(m->frame), FrameLinesize(m->frame), 0, h, dst, stride) == h;
}

static bool ReadHeader(const char *name, Movie *m)
{
    FILE *f = fopen(name, "rb");
    if (!f)
        return false;
    unsigned char h[36];
    size_t n = fread(h, 1, sizeof(h), f);
    fclose(f);
    if (n != sizeof(h) || h[0] != 'B' || h[1] != 'I' || h[2] != 'K' || h[3] < 'c' || h[3] > 'k')   // Bink 1 (RAD refuses revision b)
        return false;
#define BINKFF_U32(o) ((unsigned)h[o] | (unsigned)h[(o) + 1] << 8 | (unsigned)h[(o) + 2] << 16 | (unsigned)h[(o) + 3] << 24)
    m->pub.Frames = BINKFF_U32(8);
    m->pub.Width = BINKFF_U32(20);
    m->pub.Height = BINKFF_U32(24);
    m->fpsNum = BINKFF_U32(28);
    m->fpsDen = BINKFF_U32(32);
#undef BINKFF_U32
    return m->pub.Frames && m->pub.Width && m->pub.Height && m->pub.Width <= 4096 && m->pub.Height <= 4096;
}

static char *ToUtf8(const char *ansi)
{
    int n = MultiByteToWideChar(CP_ACP, 0, ansi, -1, 0, 0);
    wchar_t *w = n > 0 ? (wchar_t *)malloc(n * sizeof(wchar_t)) : 0;
    if (!w)
        return _strdup(ansi);
    MultiByteToWideChar(CP_ACP, 0, ansi, -1, w, n);
    int u = WideCharToMultiByte(CP_UTF8, 0, w, -1, 0, 0, 0, 0);
    char *s = u > 0 ? (char *)malloc(u) : 0;
    if (s)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, s, u, 0, 0);
    free(w);
    return s ? s : _strdup(ansi);
}

} // namespace binkff

RADEXPFUNC HBINK RADEXPLINK BinkOpen(const char *name, U32 flags)
{
    using namespace binkff;
    Movie *m = (Movie *)calloc(1, sizeof(Movie));
    if (!m)
        return 0;
    if (!name || !ReadHeader(name, m)) {
        free(m);
        return 0;
    }
    m->pub.FrameNum = 1;
    if (Load()) {
        const char *step = "";
        m->url = ToUtf8(name);
        m->pkt = s_api.av_packet_alloc();
        m->frame = s_api.av_frame_alloc();
        if (!m->url || !m->pkt || !m->frame || !OpenStreams(m, &step)) {
            char why[MAX_PATH + 200];
            _snprintf(why, sizeof(why) - 1, "FFmpeg cannot play %s (%s failed): the movie stays black", name, step);
            why[sizeof(why) - 1] = 0;
            LogOnce(why);
        }
    }
    return &m->pub;
}

RADEXPFUNC void RADEXPLINK BinkClose(HBINK bnk)
{
    using namespace binkff;
    Movie *m = (Movie *)bnk;
    if (!m)
        return;
    CloseStreams(m);
    if (m->pkt)
        s_api.av_packet_free(&m->pkt);
    if (m->frame)
        s_api.av_frame_free(&m->frame);
    if (m->sws)
        s_api.sws_freeContext(m->sws);
    free(m->rgba);
    free(m->url);
    free(m);
}

// Decodes frame FrameNum (rewinding when it lies behind the decoder).
RADEXPFUNC S32 RADEXPLINK BinkDoFrame(HBINK bnk)
{
    using namespace binkff;
    Movie *m = (Movie *)bnk;
    if (!m)
        return 0;
    m->lastTick = GetTickCount();
    if (!m->dec)
        return 0;
    U32 want = m->pub.FrameNum ? m->pub.FrameNum : 1;
    if (want == m->decoded && m->have)
        return 0;
    if (want <= m->decoded && !Rewind(m)) {
        m->have = false;
        return 0;
    }
    bool ok = true;
    while (ok && m->decoded < want)
        if ((ok = DecodeNext(m)) != false)
            m->decoded++;
    m->have = Convert(m) && m->decoded > 0;
    m->pub.FrameNum = want;
    return 0;
}

RADEXPFUNC void RADEXPLINK BinkNextFrame(HBINK bnk)
{
    if (bnk)
        bnk->FrameNum = bnk->FrameNum >= bnk->Frames ? 1 : bnk->FrameNum + 1;
}

// Nonzero while the current frame's time (1 / the file's frame rate) has not passed since the last BinkDoFrame.
RADEXPFUNC S32 RADEXPLINK BinkWait(HBINK bnk)
{
    using namespace binkff;
    Movie *m = (Movie *)bnk;
    if (!m || !m->lastTick || !m->fpsNum || !m->fpsDen)
        return 0;
    unsigned __int64 elapsed = (DWORD)(GetTickCount() - m->lastTick);
    return elapsed * m->fpsNum < 1000ull * m->fpsDen ? 1 : 0;
}

RADEXPFUNC void RADEXPLINK BinkGoto(HBINK bnk, U32 frame, S32 flags)
{
    if (bnk)
        bnk->FrameNum = frame < 1 ? 1 : frame > bnk->Frames ? bnk->Frames : frame;
}

RADEXPFUNC S32 RADEXPLINK BinkService(HBINK bnk)
{
    return 0;
}

RADEXPFUNC void RADEXPLINK BinkSetSoundTrack(U32 total_tracks, U32 *tracks)
{
}

// The current frame as bytes R, G, B, 0 (BINKSURFACE32RA without an alpha plane); a negative pitch makes the rows
// bottom-up from dest (dest is the buffer's start: the video's top row goes to its last row).  Black without a frame.
RADEXPFUNC S32 RADEXPLINK BinkCopyToBuffer(HBINK bnk, void *dest, S32 destpitch, U32 destheight, U32 destx, U32 desty,
                                           U32 flags)
{
    using namespace binkff;
    Movie *m = (Movie *)bnk;
    if (!m || !dest || !destpitch)
        return 0;
    size_t pitch = destpitch < 0 ? (size_t)-(__int64)destpitch : (size_t)destpitch;
    U32 rows = destheight < m->pub.Height ? destheight : m->pub.Height;
    size_t rowBytes = (size_t)m->pub.Width * 4 < pitch ? (size_t)m->pub.Width * 4 : pitch;
    for (U32 y = 0; y < rows; y++) {
        unsigned char *d = (unsigned char *)dest + (destpitch < 0 ? (size_t)(destheight - 1 - y) : (size_t)y) * pitch;
        if (!m->have || (int)y >= m->swsH) {
            memset(d, 0, rowBytes);
            continue;
        }
        const unsigned char *s = m->rgba + (size_t)y * m->swsW * 4;
        size_t n = (size_t)m->swsW * 4 < rowBytes ? (size_t)m->swsW * 4 : rowBytes;
        for (size_t i = 0; i < n; i += 4) {
            d[i] = s[i];
            d[i + 1] = s[i + 1];
            d[i + 2] = s[i + 2];
            d[i + 3] = 0;
        }
        if (n < rowBytes)
            memset(d + n, 0, rowBytes - n);
    }
    return 0;
}

#endif // _M_X64
#endif // MOVIETEX_BINK_FFMPEG_H
