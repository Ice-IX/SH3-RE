// interface.cpp - mpglib: the decoder object's entry points (mpglib.h).
#include <stddef.h>
#include <string.h>
#include "mpglib.h"

static int s_init = 0;              // 0x10033018: the shared tables are made once

// FUNCTION: SOUND 0x1000a0b0
void mpstr::InitMP3()
{
    memset(this, 0, offsetof(mpstr, unused_b590));
    framesize = 0;
    ssize = 0;
    dsize = 0;
    synth_bo = 1;
    bsrem = 0;
    bspos = 0;
    bsfill = 0;
    unused_b590 = 0;
    unused_b594 = 0;
    bitcnt = 0;
    bitbuf = 0;
    memset(&si, 0, sizeof(si));
    if (!s_init) {
        s_init = 1;
        make_decode_tables(32767);
        init_layer3();
        init_layer2();
    }
    lay = 0;
}

// FUNCTION: SOUND 0x1000a140
void mpstr::ExitMP3()
{
}

// Decodes one frame (in, isize: the whole frame with its header) into out (floats, interleaved);
// *done = the floats written.  Returns 0 when samples were made, 1 when the frame gave none (not
// enough data, the bit reservoir still filling), -1 on an error.  The frame's main data is kept in
// the bit reservoir for the next frames.
// FUNCTION: SOUND 0x1000a150
int mpstr::DecodeMP3(unsigned char *in, int isize, float *out, int osize, int *done)
{
    wordpointer = in;
    insize = isize;
    bitcnt = 0;
    inpos = 0;
    bsrem = 0;
    if (isize > 0x700)
        isize = 0x700;
    if (osize < 0x480)
        return -1;
    header = getbits(32);
    if (!decode_header(&fr, header))
        return -1;
    framesize = fr.framesize;
    if (fr.lsf)
        ssize = (fr.stereo == 1) ? 9 : 17;
    else
        ssize = (fr.stereo == 1) ? 17 : 32;
    if (fr.error_protection)
        ssize += 2;
    if (fr.lay == 3) {
        if ((int)((bitcnt >> 3) - inpos + insize) < ssize)
            return 1;
        if (fr.error_protection)
            getbits(16);
        int bits = III_get_side_info(&fr);
        if (bits < 0)
            bits = 0;
        dsize = (bits + 7) / 8;
    } else {
        if (framesize > (int)((bitcnt >> 3) - inpos + insize))
            return 1;
        dsize = framesize;
        ssize = 0;
    }
    if (dsize > (int)((bitcnt >> 3) - inpos + insize))
        return 1;
    *done = 0;
    if (!lay)
        lay = fr.lay;
    else if (lay != fr.lay)
        return -1;
    switch (fr.lay) {
    case 2:
        if (fr.error_protection)
            getbits(16);
        do_layer2(this, out, done);
        break;
    case 3:
        if (do_layer3(out, done) == -1)
            return -1;
        break;
    default:
        return -1;
    }
    int ret = *done <= 0;
    // keep the frame's main data (its last bytes) in the reservoir ring
    int n = framesize - ssize - dsize;
    unsigned char *p = in - n + isize;
    bsfill += n;
    if (bsfill > 0x8000)
        bsfill = 0x8000;
    while (n > 0) {
        int c = 0x8000 - bspos;
        if (c > n)
            c = n;
        memcpy(bsbuf + bspos, p, c);
        p += c;
        n -= c;
        bspos = (bspos + c) & 0x7fff;
    }
    framesize = 0;
    return ret;
}
