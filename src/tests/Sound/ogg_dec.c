/* ogg_dec.c: one Ogg Vorbis decoder DLL of run_ogg_compare.py, linked with one libvorbis / libogg build (1.0 as
 * 1.4b, or 1.3.7 / 1.3.6 as ours, VC7.1 or VS2022).  It decodes a file held in memory the way Sound.act's COggFile
 * does (SoundFile.cpp): ov_open_callbacks with the memory callbacks (OggRead / OggSeek / OggClose / OggTell, the same
 * code), ov_info / ov_pcm_total, then ov_read(vf, buf, 0x1000, 0, 2, 1, &bs) until n <= 0 or bs != 0 (COggFile::
 * Decode stops at an error, the end or a change of logical stream).  Then the rewind CSSource does for a looping
 * sound (COggFile::Read(0, 0): ov_raw_seek(vf, 0)) and the first REWIND_BYTES decoded again, compared with the
 * first pass. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

#define REWIND_BYTES (1 << 20)

typedef struct {
    int open_rc;            /* ov_open_callbacks' result */
    int channels;           /* ov_info(-1)->channels */
    long rate;
    double pcm_total;       /* ov_pcm_total(-1) (samples a channel; < 0 an error) */
    long bytes;             /* PCM bytes decoded */
    int stop;               /* why the loop ended: 0 ov_read 0 (end), 1 ov_read < 0, 2 bs != 0 */
    long last;              /* the last ov_read result */
    int rewind;             /* 1: the rewound decode repeats the first pass, 0: it differs, -1: raw_seek failed */
} dec_result;

typedef struct {
    const char *data;
    int size;
    int pos;
} MemoryData;

static size_t OggRead(void *ptr, size_t size, size_t nmemb, void *ds)
{
    MemoryData *f = (MemoryData *)ds;
    int n;
    if (!f || !ptr || !f->data)
        return 0;
    n = (unsigned int)(f->size - f->pos) / size;
    if (n < 0)
        return 0;
    if (n > (int)nmemb)
        n = nmemb;
    if (n > 0) {
        memcpy(ptr, f->data + f->pos, n * size);
        f->pos += n * size;
    }
    return n;
}

static int OggSeek(void *ds, ogg_int64_t offset, int whence)
{
    MemoryData *f = (MemoryData *)ds;
    int pos, size;
    if (!f)
        return 0;
    switch (whence) {
    case SEEK_CUR:
        f->pos += (int)offset;
        break;
    case SEEK_END:
        f->pos = f->size + (int)offset;
        break;
    default:
        f->pos = (int)offset;
        break;
    }
    pos = f->pos;
    size = f->size;
    if (pos < 0)
        f->pos = 0;
    else
        f->pos = pos > size ? size : pos;
    return 0;
}

static int OggClose(void *ds)
{
    (void)ds;
    return 0;
}

static long OggTell(void *ds)
{
    if (ds)
        return ((MemoryData *)ds)->pos;
    return 0;
}

static long decode_all(OggVorbis_File *vf, char **buf, long *cap, long limit, int *stop, long *last)
{
    long used = 0;
    for (;;) {
        int bs = 0;
        long n;
        if (limit >= 0 && used >= limit)
            break;
        if (used + 0x1000 > *cap) {
            long c = *cap ? *cap * 2 : 0x100000;
            char *p = (char *)realloc(*buf, c);
            if (!p) {
                *stop = 3;
                break;
            }
            *buf = p;
            *cap = c;
        }
        n = ov_read(vf, *buf + used, 0x1000, 0, 2, 1, &bs);
        *last = n;
        if (n > 0 && bs == 0) {
            used += n;
            continue;
        }
        *stop = n == 0 ? 0 : n < 0 ? 1 : 2;
        break;
    }
    return used;
}

__declspec(dllexport) char *ogg_decode(const char *data, int size, dec_result *r)
{
    OggVorbis_File vf;
    ov_callbacks cb;
    MemoryData m;
    vorbis_info *vi;
    char *pcm = 0, *again = 0;
    long cap = 0, cap2 = 0, n2;
    int stop2 = 0;
    long last2 = 0;
    memset(r, 0, sizeof(*r));
    cb.read_func = OggRead;
    cb.seek_func = OggSeek;
    cb.close_func = OggClose;
    cb.tell_func = OggTell;
    m.data = data;
    m.size = size;
    m.pos = 0;
    memset(&vf, 0, sizeof(vf));
    r->open_rc = ov_open_callbacks(&m, &vf, 0, 0, cb);
    if (r->open_rc < 0)
        return 0;
    vi = ov_info(&vf, -1);
    if (vi) {
        r->channels = vi->channels;
        r->rate = vi->rate;
    }
    r->pcm_total = (double)ov_pcm_total(&vf, -1);
    r->bytes = decode_all(&vf, &pcm, &cap, -1, &r->stop, &r->last);
    if (ov_raw_seek(&vf, 0) != 0) {
        r->rewind = -1;
    } else {
        long want = r->bytes < REWIND_BYTES ? r->bytes : REWIND_BYTES;
        n2 = decode_all(&vf, &again, &cap2, want, &stop2, &last2);
        r->rewind = n2 >= want && (want == 0 || memcmp(pcm, again, want) == 0);
        free(again);
    }
    ov_clear(&vf);
    return pcm;
}

__declspec(dllexport) void ogg_free(void *p)
{
    free(p);
}
