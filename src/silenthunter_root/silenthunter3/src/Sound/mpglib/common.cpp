// common.cpp - mpglib: the frame header decoder and the bit reader (mpglib.h).
#include "mpglib.h"

const int tabsel_123[2][3][16] = {
    { {0,32,64,96,128,160,192,224,256,288,320,352,384,416,448,},
      {0,32,48,56, 64, 80, 96,112,128,160,192,224,256,320,384,},
      {0,32,40,48, 56, 64, 80, 96,112,128,160,192,224,256,320,} },
    { {0,32,48,56,64,80,96,112,128,144,160,176,192,224,256,},
      {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,},
      {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,} }
};

const long freqs[9] = { 44100, 48000, 32000, 22050, 24000, 16000, 11025, 12000, 8000 };

// Decodes a frame header into fr; false for a bad sync word, layer 1, reserved rates, free format
// FUNCTION: SOUND 0x100091f0
extern "C" int decode_header(struct frame *fr, unsigned long newhead)
{
    if ((newhead & 0xffe00000) != 0xffe00000)
        return 0;
    if (newhead & (1 << 20)) {
        fr->lsf = (newhead & (1 << 19)) ? 0x0 : 0x1;
        fr->mpeg25 = 0;
    } else {
        fr->lsf = 1;
        fr->mpeg25 = 1;
    }
    fr->lay = 4 - ((newhead >> 17) & 3);
    if (((newhead >> 10) & 0x3) == 0x3)
        return 0;
    if (fr->mpeg25)
        fr->sampling_frequency = 6 + ((newhead >> 10) & 0x3);
    else
        fr->sampling_frequency = ((newhead >> 10) & 0x3) + (fr->lsf * 3);
    fr->mode_ext = (newhead >> 4) & 0x3;
    fr->extension = (newhead >> 8) & 0x1;
    fr->copyright = (newhead >> 3) & 0x1;
    fr->error_protection = ((newhead >> 16) & 0x1) ^ 0x1;
    fr->emphasis = newhead & 0x3;
    fr->original = (newhead >> 2) & 0x1;
    fr->bitrate_index = (newhead >> 12) & 0xf;
    fr->padding = (newhead >> 9) & 0x1;
    fr->mode = (newhead >> 6) & 0x3;
    fr->stereo = (fr->mode == MPG_MD_MONO) ? 1 : 2;

    if (!freqs[fr->sampling_frequency] || !tabsel_123[fr->lsf][0][fr->bitrate_index])
        return 0;
    switch (fr->lay) {
    case 2:
        fr->framesize = (long)tabsel_123[fr->lsf][1][fr->bitrate_index] * 144000;
        fr->down_sample = 0;
        fr->down_sample_sblimit = SBLIMIT;
        fr->framesize = fr->framesize / freqs[fr->sampling_frequency] + fr->padding - 4;
        return fr->framesize > 0;
    case 3:
        if (!fr->bitrate_index)
            fr->framesize = 0;
        else {
            fr->framesize = (long)tabsel_123[fr->lsf][2][fr->bitrate_index] * 144000;
            fr->framesize = fr->framesize / (freqs[fr->sampling_frequency] << (fr->lsf)) + fr->padding - 4;
        }
        return fr->framesize > 0;
    }
    return 0;
}

// The next bit: from the current word, else the bit reservoir's pending bytes, else the frame
// FUNCTION: SOUND 0x100093a0
unsigned int mpstr::get1bit()
{
    if (bitcnt) {
        bitcnt--;
        return (bitbuf >> bitcnt) & 1;
    }
    unsigned int rval = 0;
    if (bsrem > 0) {
        int pos = bspos - bsrem;
        bsfill = bsrem;
        unsigned int n = bsrem;
        if (n > 4)
            n = 4;
        bsrem -= n;
        bitcnt = n * 8;
        rval = 0;
        for (; n; n--) {
            rval = (rval << 8) | bsbuf[pos & 0x7fff];
            pos++;
        }
        bitcnt--;
        bitbuf = rval;
        return (rval >> bitcnt) & 1;
    }
    if (inpos < insize) {
        bitcnt = (insize - inpos) * 8;
        if (bitcnt > 32)
            bitcnt = 32;
        unsigned int n = bitcnt >> 3;
        unsigned char *p = wordpointer + inpos;
        rval = 0;
        for (unsigned int i = n; i; i--)
            rval = (rval << 8) | *p++;
        inpos = n + inpos;
        bitcnt--;
        bitbuf = rval;
        rval = (rval >> bitcnt) & 1;
    }
    return rval;
}

// FUNCTION: SOUND 0x10009490
unsigned int mpstr::getbits(unsigned int number_of_bits)
{
    if (bitcnt >= number_of_bits) {
        bitcnt -= number_of_bits;
        return (bitbuf >> bitcnt) & ((1 << number_of_bits) - 1);
    }
    unsigned int rval = 0;
    for (; number_of_bits > 0; number_of_bits--)
        rval = (rval << 1) | get1bit();
    return rval;
}
