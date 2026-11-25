// decode.cpp - mpglib: the polyphase synthesis (mpglib.h).  mpglib's decode_i386.c with float output
// (each sum times 1/32768, no clipping) and the windowing loops in a helper of their own.
#include "mpglib.h"

#define WRITE_SAMPLE(samples, sum) *(samples) = (sum) * (1.0f / 32768.0f)

// FUNCTION: SOUND 0x10009de0
static void synth_window(real *b0, real *window, real *samples, int bo1)
{
    static const int step = 2;
    register int j;

    for (j = 16; j; j--, b0 += 0x10, window += 0x20, samples += step) {
        real sum;
        sum  = window[0x0] * b0[0x0];
        sum -= window[0x1] * b0[0x1];
        sum += window[0x2] * b0[0x2];
        sum -= window[0x3] * b0[0x3];
        sum += window[0x4] * b0[0x4];
        sum -= window[0x5] * b0[0x5];
        sum += window[0x6] * b0[0x6];
        sum -= window[0x7] * b0[0x7];
        sum += window[0x8] * b0[0x8];
        sum -= window[0x9] * b0[0x9];
        sum += window[0xA] * b0[0xA];
        sum -= window[0xB] * b0[0xB];
        sum += window[0xC] * b0[0xC];
        sum -= window[0xD] * b0[0xD];
        sum += window[0xE] * b0[0xE];
        sum -= window[0xF] * b0[0xF];
        WRITE_SAMPLE(samples, sum);
    }
    {
        real sum;
        sum  = window[0x0] * b0[0x0];
        sum += window[0x2] * b0[0x2];
        sum += window[0x4] * b0[0x4];
        sum += window[0x6] * b0[0x6];
        sum += window[0x8] * b0[0x8];
        sum += window[0xA] * b0[0xA];
        sum += window[0xC] * b0[0xC];
        sum += window[0xE] * b0[0xE];
        WRITE_SAMPLE(samples, sum);
        b0 -= 0x10, window -= 0x20, samples += step;
    }
    window += bo1 << 1;
    for (j = 15; j; j--, b0 -= 0x10, window -= 0x20, samples += step) {
        real sum;
        sum = -window[-0x1] * b0[0x0];
        sum -= window[-0x2] * b0[0x1];
        sum -= window[-0x3] * b0[0x2];
        sum -= window[-0x4] * b0[0x3];
        sum -= window[-0x5] * b0[0x4];
        sum -= window[-0x6] * b0[0x5];
        sum -= window[-0x7] * b0[0x6];
        sum -= window[-0x8] * b0[0x7];
        sum -= window[-0x9] * b0[0x8];
        sum -= window[-0xA] * b0[0x9];
        sum -= window[-0xB] * b0[0xA];
        sum -= window[-0xC] * b0[0xB];
        sum -= window[-0xD] * b0[0xC];
        sum -= window[-0xE] * b0[0xD];
        sum -= window[-0xF] * b0[0xE];
        sum -= window[-0x0] * b0[0xF];
        WRITE_SAMPLE(samples, sum);
    }
}

// 32 samples of one channel into out + *pnt (interleaved, step 2: channel 1 at the odd places)
// FUNCTION: SOUND 0x10009f80
int synth_1to1(struct mpstr *mp, real *bandPtr, int channel, real *out, int *pnt)
{
    int bo;
    real *samples = out + *pnt;
    real *b0, (*buf)[0x110];
    int bo1;

    bo = mp->synth_bo;
    if (!channel) {
        bo--;
        bo &= 0xf;
        buf = mp->synth_buffs[0];
    } else {
        samples++;
        buf = mp->synth_buffs[1];
    }
    if (bo & 0x1) {
        b0 = buf[0];
        bo1 = bo;
        dct64(buf[1] + ((bo + 1) & 0xf), buf[0] + bo, bandPtr);
    } else {
        b0 = buf[1];
        bo1 = bo + 1;
        dct64(buf[0] + bo, buf[1] + bo + 1, bandPtr);
    }
    mp->synth_bo = bo;
    synth_window(b0, decwin + 16 - bo1, samples, bo1);
    *pnt += 64;
    return 0;
}

// FUNCTION: SOUND 0x1000a040
void synth_1to1_mono(struct mpstr *mp, real *bandPtr, real *samples, int *pnt)
{
    real samples_tmp[64];
    real *tmp1 = samples_tmp;
    int i;
    int pnt1 = 0;

    synth_1to1(mp, bandPtr, 0, samples_tmp, &pnt1);
    samples += *pnt;
    for (i = 0; i < 32; i++) {
        *samples = *tmp1;
        samples++;
        tmp1 += 2;
    }
    *pnt += 32;
}
