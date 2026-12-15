// layer3.cpp - mpglib: the MPEG layer 3 decoder (mpglib.h).  mpglib's layer3.c (Michael Hipp) ported to the
// decoder object, with the original's changes: the side info keeps the global / subblock gains as numbers
// and the dequantizer looks the gains up itself (gainpow2, pow() outside the table); every huffman / scale
// factor read is bounded by part2_3_length and every store by the frame's 576 values (a corrupt frame gives
// an error, not a crash); scale factor selection information (scfsi) keeps the first granule's values;
// MPEG 1 M/S stereo multiplies by 1/sqrt(2) after the dequantization (MPEG 2 / 2.5 also lowers the global
// gain by 2 as mpglib does: those streams get both, an original bug kept); no forced-mono mode; the
// intensity stereo tables have 32 entries.  The algorithm follows LAME 3.96.1's mpglib (LGPL); its huffman
// and band tables and dct36 / dct12 are LAME's unchanged, included from the third-party folder (lame/*.h,
// not in this repository; LICENSE-NOTES.md).
#include <math.h>
#include <string.h>
#include "mpglib.h"

// the huffman tables (LAME's mpglib/huffman.h): the tables const (.rdata), ht[] and its struct not (the
// original keeps ht[] in .data, htc[] in .rdata)
struct newhuff
{
    unsigned int linbits;
    const short *table;
};
#include "lame/huffman_tabs.h"
static struct newhuff ht[] =
#include "lame/huffman_ht.h"
#include "lame/huffman_htc.h"

#define M_PI    3.14159265358979323846
#define M_SQRT2 1.41421356237309504880

struct bandInfoStruct {
    short longIdx[23];
    short longDiff[22];
    short shortIdx[14];
    short shortDiff[13];
};

static                               // the scale factor bands (LAME's mpglib, LGPL; there not static)
#include "lame/bandinfo.h"

// The tables, in the original's .bss order (ascending addresses; mpglib's declaration order reversed) and
// contiguous: the dequantizer reads ispow[x] with a negative x when a huffman walk runs out of bits (an
// original bug kept, III_dequantize_sample), so what lies below ispow must be the original's neighbours.  The
// explicit zero initialisers make cl place them in definition order (re/archive/docs/cl-data-order.md).
static real pow2_2[2][32] = { 0 }, pow1_2[2][32] = { 0 }, pow2_1[2][32] = { 0 }, pow1_1[2][32] = { 0 };
static real tan2_2[32] = { 0 }, tan1_2[32] = { 0 }, tan2_1[32] = { 0 }, tan1_1[32] = { 0 };
static unsigned int i_slen2[256] = { 0 };   // MPEG 2.0 slen for intensity stereo
static unsigned int n_slen2[512] = { 0 };   // MPEG 2.0 slen for 'normal' mode
static int *mapend[9][3] = { 0 };
static int *map[9][3] = { 0 };
static int mapbuf2[9][44] = { 0 };
static int mapbuf1[9][156] = { 0 };
static int mapbuf0[9][152] = { 0 };
int shortLimit[9][14] = { 0 };
int longLimit[9][23] = { 0 };
static real tfcos12[3] = { 0 };
static real tfcos36[9] = { 0 };
static real COS6_2 = 0, COS6_1 = 0;
static real COS9[9] = { 0 };
static real gainpow2[256 + 118 + 4] = { 0 };
static real win1[4][36] = { 0 };
static real win[4][36] = { 0 };
static real COS1[12][6] = { 0 };
static real aa_cs[8] = { 0 }, aa_ca[8] = { 0 };
static real ispow[8207] = { 0 };

// FUNCTION: SOUND 0x1000acd0
void init_layer3()
{
    int i, j, k, l;

    for (i = -256; i < 118 + 4; i++)
        gainpow2[i + 256] = pow((double)2.0, -0.25 * (double)(i + 210));
    for (i = 0; i < 8207; i++)
        ispow[i] = pow((double)i, (double)4.0 / 3.0);
    for (i = 0; i < 8; i++) {
        static double Ci[8] = { -0.6, -0.535, -0.33, -0.185, -0.095, -0.041, -0.0142, -0.0037 };
        double sq = 1.0 / sqrt(1.0 + Ci[i] * Ci[i]);
        aa_cs[i] = sq;
        aa_ca[i] = sq * Ci[i];
    }
    for (i = 0; i < 18; i++) {
        win[0][i] = win[1][i] = 0.5 * sin(M_PI / 72.0 * (double)(2 * (i + 0) + 1)) / cos(M_PI * (double)(2 * (i + 0) + 19) / 72.0);
        win[0][i + 18] = win[3][i + 18] = 0.5 * sin(M_PI / 72.0 * (double)(2 * (i + 18) + 1)) / cos(M_PI * (double)(2 * (i + 18) + 19) / 72.0);
    }
    for (i = 0; i < 6; i++) {
        win[1][i + 18] = 0.5 / cos(M_PI * (double)(2 * (i + 18) + 19) / 72.0);
        win[3][i + 12] = 0.5 / cos(M_PI * (double)(2 * (i + 12) + 19) / 72.0);
        win[1][i + 24] = 0.5 * sin(M_PI / 24.0 * (double)(2 * i + 13)) / cos(M_PI * (double)(2 * (i + 24) + 19) / 72.0);
        win[1][i + 30] = win[3][i] = 0.0;
        win[3][i + 6] = 0.5 * sin(M_PI / 24.0 * (double)(2 * i + 1)) / cos(M_PI * (double)(2 * (i + 6) + 19) / 72.0);
    }
    for (i = 0; i < 9; i++)
        COS9[i] = cos(M_PI / 18.0 * (double)i);
    for (i = 0; i < 9; i++)
        tfcos36[i] = 0.5 / cos(M_PI * (double)(i * 2 + 1) / 36.0);
    for (i = 0; i < 3; i++)
        tfcos12[i] = 0.5 / cos(M_PI * (double)(i * 2 + 1) / 12.0);
    COS6_1 = cos(M_PI / 6.0 * (double)1);
    COS6_2 = cos(M_PI / 6.0 * (double)2);
    for (i = 0; i < 12; i++) {
        win[2][i] = 0.5 * sin(M_PI / 24.0 * (double)(2 * i + 1)) / cos(M_PI * (double)(2 * i + 7) / 24.0);
        for (j = 0; j < 6; j++)
            COS1[i][j] = cos(M_PI / 24.0 * (double)((2 * i + 7) * (2 * j + 1)));
    }
    for (j = 0; j < 4; j++) {
        static int len[4] = { 36, 36, 12, 36 };
        for (i = 0; i < len[j]; i += 2)
            win1[j][i] = +win[j][i];
        for (i = 1; i < len[j]; i += 2)
            win1[j][i] = -win[j][i];
    }
    for (i = 0; i < 32; i++) {
        double t = tan((double)i * M_PI / 12.0);
        tan1_1[i] = t / (1.0 + t);
        tan2_1[i] = 1.0 / (1.0 + t);
        tan1_2[i] = M_SQRT2 * t / (1.0 + t);
        tan2_2[i] = M_SQRT2 / (1.0 + t);
        for (j = 0; j < 2; j++) {
            double base = pow(2.0, -0.25 * (j + 1.0));
            double p1 = 1.0, p2 = 1.0;
            if (i > 0) {
                if (i & 1)
                    p1 = pow(base, (i + 1.0) * 0.5);
                else
                    p2 = pow(base, i * 0.5);
            }
            pow1_1[j][i] = p1;
            pow2_1[j][i] = p2;
            pow1_2[j][i] = M_SQRT2 * p1;
            pow2_2[j][i] = M_SQRT2 * p2;
        }
    }
    for (j = 0; j < 9; j++) {
        const struct bandInfoStruct *bi = &bandInfo[j];
        int *mp;
        int cb, lwin;
        const short *bdf;

        mp = map[j][0] = mapbuf0[j];
        bdf = bi->longDiff;
        for (i = 0, cb = 0; cb < 8; cb++, i += *bdf++) {
            *mp++ = (*bdf) >> 1;
            *mp++ = i;
            *mp++ = 3;
            *mp++ = cb;
        }
        bdf = bi->shortDiff + 3;
        for (cb = 3; cb < 13; cb++) {
            int l = (*bdf++) >> 1;
            for (lwin = 0; lwin < 3; lwin++) {
                *mp++ = l;
                *mp++ = i + lwin;
                *mp++ = lwin;
                *mp++ = cb;
            }
            i += 6 * l;
        }
        mapend[j][0] = mp;

        mp = map[j][1] = mapbuf1[j];
        bdf = bi->shortDiff + 0;
        for (i = 0, cb = 0; cb < 13; cb++) {
            int l = (*bdf++) >> 1;
            for (lwin = 0; lwin < 3; lwin++) {
                *mp++ = l;
                *mp++ = i + lwin;
                *mp++ = lwin;
                *mp++ = cb;
            }
            i += 6 * l;
        }
        mapend[j][1] = mp;

        mp = map[j][2] = mapbuf2[j];
        bdf = bi->longDiff;
        for (cb = 0; cb < 22; cb++) {
            *mp++ = (*bdf++) >> 1;
            *mp++ = cb;
        }
        mapend[j][2] = mp;
    }
    for (j = 0; j < 9; j++) {
        for (i = 0; i < 23; i++) {
            longLimit[j][i] = (bandInfo[j].longIdx[i] - 1 + 8) / 18 + 1;
            if (longLimit[j][i] > SBLIMIT)
                longLimit[j][i] = SBLIMIT;
        }
        for (i = 0; i < 14; i++) {
            shortLimit[j][i] = (bandInfo[j].shortIdx[i] - 1) / 18 + 1;
            if (shortLimit[j][i] > SBLIMIT)
                shortLimit[j][i] = SBLIMIT;
        }
    }
    for (i = 0; i < 5; i++)
        for (j = 0; j < 6; j++)
            for (k = 0; k < 6; k++) {
                int n = k + j * 6 + i * 36;
                i_slen2[n] = i | (j << 3) | (k << 6) | (3 << 12);
            }
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            for (k = 0; k < 4; k++) {
                int n = k + j * 4 + i * 16;
                i_slen2[n + 180] = i | (j << 3) | (k << 6) | (4 << 12);
            }
    for (i = 0; i < 4; i++)
        for (j = 0; j < 3; j++) {
            int n = j + i * 3;
            i_slen2[n + 244] = i | (j << 3) | (5 << 12);
            n_slen2[n + 500] = i | (j << 3) | (2 << 12) | (1 << 15);
        }
    for (i = 0; i < 5; i++)
        for (j = 0; j < 5; j++)
            for (k = 0; k < 4; k++)
                for (l = 0; l < 4; l++) {
                    int n = l + k * 4 + j * 16 + i * 80;
                    n_slen2[n] = i | (j << 3) | (k << 6) | (l << 9) | (0 << 12);
                }
    for (i = 0; i < 5; i++)
        for (j = 0; j < 5; j++)
            for (k = 0; k < 4; k++) {
                int n = k + j * 4 + i * 20;
                n_slen2[n + 400] = i | (j << 3) | (k << 6) | (1 << 12);
            }
}

// MPEG 1 side info (ms_stereo is not used here: M/S is scaled in do_layer3)
// FUNCTION: SOUND 0x1000b6c0
void mpstr::III_get_side_info_1(struct III_sideinfo *si, int stereo, int ms_stereo, long sfreq)
{
    int ch, gr;

    si->main_data_begin = getbits(9);
    if (stereo == 1)
        si->private_bits = getbits(5);
    else
        si->private_bits = getbits(3);
    for (ch = 0; ch < stereo; ch++) {
        si->gr[0].ch[ch].scfsi = -1;
        si->gr[1].ch[ch].scfsi = getbits(4);
    }
    for (gr = 0; gr < 2; gr++) {
        for (ch = 0; ch < stereo; ch++) {
            register struct gr_info_s *gr_info = &(si->gr[gr].ch[ch]);

            gr_info->part2_3_length = getbits(12);
            gr_info->big_values = getbits(9);
            if (gr_info->big_values > 288)
                gr_info->big_values = 288;
            gr_info->global_gain = getbits(8);
            gr_info->scalefac_compress = getbits(4);
            if (get1bit()) {
                int i;
                gr_info->block_type = getbits(2);
                gr_info->mixed_block_flag = get1bit();
                gr_info->table_select[0] = getbits(5);
                gr_info->table_select[1] = getbits(5);
                gr_info->table_select[2] = 0;
                for (i = 0; i < 3; i++)
                    gr_info->subblock_gain[i] = getbits(3);
                gr_info->region1start = 36 >> 1;
                gr_info->region2start = 576 >> 1;
            } else {
                int i, r0c, r1c;
                for (i = 0; i < 3; i++)
                    gr_info->table_select[i] = getbits(5);
                r0c = getbits(4);
                r1c = getbits(3);
                gr_info->region1_count = r1c;
                gr_info->region0_count = r0c;
                gr_info->region1start = bandInfo[sfreq].longIdx[r0c + 1] >> 1;
                gr_info->region2start = bandInfo[sfreq].longIdx[r0c + 1 + r1c + 1] >> 1;
                gr_info->block_type = 0;
                gr_info->mixed_block_flag = 0;
            }
            gr_info->preflag = get1bit();
            gr_info->scalefac_scale = get1bit();
            gr_info->count1table_select = get1bit();
        }
    }
}

// MPEG 2.0 / LSF side info
// FUNCTION: SOUND 0x1000b8c0
void mpstr::III_get_side_info_2(struct III_sideinfo *si, int stereo, int ms_stereo, long sfreq)
{
    int ch;

    si->main_data_begin = getbits(8);
    if (stereo == 1)
        si->private_bits = get1bit();
    else
        si->private_bits = getbits(2);
    for (ch = 0; ch < stereo; ch++) {
        register struct gr_info_s *gr_info = &(si->gr[0].ch[ch]);

        gr_info->part2_3_length = getbits(12);
        gr_info->big_values = getbits(9);
        if (gr_info->big_values > 288)
            gr_info->big_values = 288;
        gr_info->global_gain = getbits(8);
        if (ms_stereo)
            gr_info->global_gain -= 2;
        gr_info->scalefac_compress = getbits(9);
        if (get1bit()) {
            int i;
            gr_info->block_type = getbits(2);
            gr_info->mixed_block_flag = get1bit();
            gr_info->table_select[0] = getbits(5);
            gr_info->table_select[1] = getbits(5);
            gr_info->table_select[2] = 0;
            for (i = 0; i < 3; i++)
                gr_info->subblock_gain[i] = getbits(3);
            if (gr_info->block_type == 2)
                gr_info->region1start = 36 >> 1;
            else if (sfreq == 8)
                gr_info->region1start = 108 >> 1;
            else
                gr_info->region1start = 54 >> 1;
            gr_info->region2start = 576 >> 1;
        } else {
            int i, r0c, r1c;
            for (i = 0; i < 3; i++)
                gr_info->table_select[i] = getbits(5);
            r0c = getbits(4);
            r1c = getbits(3);
            gr_info->region1_count = r1c;
            gr_info->region0_count = r0c;
            gr_info->region1start = bandInfo[sfreq].longIdx[r0c + 1] >> 1;
            gr_info->region2start = bandInfo[sfreq].longIdx[r0c + 1 + r1c + 1] >> 1;
            gr_info->block_type = 0;
            gr_info->mixed_block_flag = 0;
        }
        gr_info->scalefac_scale = get1bit();
        gr_info->count1table_select = get1bit();
    }
}

// MPEG 1 scale factors; -1 when they need more bits than part2_3_length
// FUNCTION: SOUND 0x1000ba80
int mpstr::III_get_scale_factors_1(int *scf, struct gr_info_s *gr_info)
{
    static const unsigned char slen[2][16] = {
        { 0, 0, 0, 0, 3, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4 },
        { 0, 1, 2, 3, 0, 1, 2, 3, 1, 2, 3, 1, 2, 3, 2, 3 }
    };
    int numbits;
    int bits = gr_info->part2_3_length;
    int num0 = slen[0][gr_info->scalefac_compress];
    int num1 = slen[1][gr_info->scalefac_compress];

    if (gr_info->block_type == 2) {
        int i = 18;
        numbits = (num0 + num1) * 18;
        if (gr_info->mixed_block_flag) {
            if (bits < num0 * 8)
                return -1;
            for (i = 8; i; i--)
                *scf++ = getbits(num0);
            numbits -= num0;
            i = 9;
        }
        if (numbits > bits)
            return -1;
        for (; i; i--)
            *scf++ = getbits(num0);
        for (i = 18; i; i--)
            *scf++ = getbits(num1);
        *scf++ = 0;
        *scf++ = 0;
        *scf++ = 0;
    } else {
        int i;
        int scfsi = gr_info->scfsi;

        if (scfsi < 0) {
            numbits = (num0 + num1) * 10 + num0;
            if (numbits > bits)
                return -1;
            for (i = 11; i; i--)
                *scf++ = getbits(num0);
            for (i = 10; i; i--)
                *scf++ = getbits(num1);
            *scf++ = 0;
        } else {
            // a set scfsi bit keeps the first granule's values (scf is per channel)
            numbits = 0;
            if (!(scfsi & 0x8)) {
                numbits += num0 * 6;
                if (numbits > bits)
                    return -1;
                for (i = 6; i; i--)
                    *scf++ = getbits(num0);
            } else
                scf += 6;
            if (!(scfsi & 0x4)) {
                numbits += num0 * 5;
                if (numbits > bits)
                    return -1;
                for (i = 5; i; i--)
                    *scf++ = getbits(num0);
            } else
                scf += 5;
            if (!(scfsi & 0x2)) {
                numbits += num1 * 5;
                if (numbits > bits)
                    return -1;
                for (i = 5; i; i--)
                    *scf++ = getbits(num1);
            } else
                scf += 5;
            if (!(scfsi & 0x1)) {
                numbits += num1 * 5;
                if (numbits > bits)
                    return -1;
                for (i = 5; i; i--)
                    *scf++ = getbits(num1);
            } else
                scf += 5;
            *scf++ = 0;
        }
    }
    return numbits;
}

// MPEG 2.0 / LSF scale factors; -1 when they need more bits than part2_3_length
// FUNCTION: SOUND 0x1000bd40
int mpstr::III_get_scale_factors_2(int *scf, struct gr_info_s *gr_info, int i_stereo, int ms_stereo)
{
    static const unsigned char stab[3][6][4] = {
        { { 6, 5, 5, 5 }, { 6, 5, 7, 3 }, { 11, 10, 0, 0 },
          { 7, 7, 7, 0 }, { 6, 6, 6, 3 }, { 8, 8, 5, 0 } },
        { { 9, 9, 9, 9 }, { 9, 9, 12, 6 }, { 18, 18, 0, 0 },
          { 12, 12, 12, 0 }, { 12, 9, 9, 6 }, { 15, 12, 9, 0 } },
        { { 6, 9, 9, 9 }, { 6, 9, 12, 6 }, { 15, 18, 0, 0 },
          { 6, 15, 12, 0 }, { 6, 12, 9, 6 }, { 6, 18, 9, 0 } } };
    const unsigned char *pnt;
    int i, j, n = 0;
    unsigned int slen;
    int remain;

    if (i_stereo)       // i_stereo AND second channel -> do_layer3() checks this
        slen = i_slen2[gr_info->scalefac_compress >> 1];
    else
        slen = n_slen2[gr_info->scalefac_compress];
    gr_info->preflag = (slen >> 15) & 0x1;
    if (gr_info->block_type == 2) {
        n++;
        if (gr_info->mixed_block_flag)
            n++;
    }
    remain = gr_info->part2_3_length;
    pnt = stab[n][(slen >> 12) & 0x7];
    for (i = 0; i < 4; i++) {
        if (remain <= 0)
            break;
        int num = slen & 0x7;
        slen >>= 3;
        if (num) {
            remain -= pnt[i] * num;
            if (remain < 0)
                return -1;
            for (j = 0; j < (int)(pnt[i]); j++)
                *scf++ = getbits(num);
        } else {
            for (j = 0; j < (int)(pnt[i]); j++)
                *scf++ = 0;
        }
    }
    if (remain < 0)
        return -1;
    n = (n << 1) + 1;
    for (i = 0; i < n; i++)
        *scf++ = 0;
    return gr_info->part2_3_length - remain;
}

static const int pretab1[22] = { 0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,2,2,3,3,3,2,0 };
static const int pretab2[22] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };

// The gain 2^(-(global_gain - 210 - x) / 4) for a scale factor term x: from gainpow2, else computed
// FUNCTION: SOUND 0x1000bea0
static real get_gain(struct gr_info_s *gr_info, int x)
{
    unsigned int idx = x - gr_info->global_gain + 256;
    if ((int)idx >= 0 && idx < 256 + 118 + 4)
        return gainpow2[idx];
    return (real)pow(2.0, (double)(int)(idx - 46) * -0.25);
}

// Huffman decoding and dequantization of one channel's granule into xr.  Returns true on an error (a
// table walk or a store out of bounds, a negative bit count); the stuffing bits left are skipped.
// FUNCTION: SOUND 0x1000bee0
int mpstr::III_dequantize_sample(real xr[SBLIMIT][SSLIMIT], int *scf, struct gr_info_s *gr_info, int sfreq,
                                  int part2bits)
{
    int *scfend = scf + 39;
    real *xrpnt = (real *)xr;
    real *xrend = (real *)xr + SBLIMIT * SSLIMIT;
    int part2remain = gr_info->part2_3_length - part2bits;
    int shift = 1 + gr_info->scalefac_scale;
    int l[3], l3;
    int *me;

    if (part2remain <= 0)
        return part2remain != 0;
    {
        int bv = gr_info->big_values;
        int region1 = gr_info->region1start;
        int region2 = gr_info->region2start;

        l3 = ((576 >> 1) - bv) >> 1;
        if (bv <= region1) {
            l[0] = bv;
            l[1] = 0;
            l[2] = 0;
        } else {
            l[0] = region1;
            if (bv <= region2) {
                l[1] = bv - l[0];
                l[2] = 0;
            } else {
                l[1] = region2 - l[0];
                l[2] = bv - region2;
            }
        }
    }

    if (gr_info->block_type == 2) {
        // decoding with short or mixed mode BandIndex table
        int i, max[4];
        int step = 0, lwin = 0, cb = 0;
        register real v = 0.0;
        register int *m, mc;

        if (gr_info->mixed_block_flag) {
            max[3] = -1;
            max[0] = max[1] = max[2] = 2;
            m = map[sfreq][0];
            me = mapend[sfreq][0];
        } else {
            max[0] = max[1] = max[2] = max[3] = -1;
            m = map[sfreq][1];
            me = mapend[sfreq][1];
        }
        mc = 0;
        for (i = 0; i < 2; i++) {
            int lp = l[i];
            struct newhuff *h = (struct newhuff *)ht + gr_info->table_select[i];
            for (; lp; lp--, mc--) {
                register int x, y;
                if (!mc) {
                    mc = *m++;
                    xrpnt = ((real *)xr) + (*m++);
                    if (xrpnt < (real *)xr || xrpnt >= xrend)
                        return 1;
                    lwin = *m++;
                    cb = *m++;
                    if (lwin == 3) {
                        if (scf >= scfend)
                            return 1;
                        v = get_gain(gr_info, (*scf++) << shift);
                        step = 1;
                    } else {
                        if (scf >= scfend)
                            return 1;
                        v = get_gain(gr_info, ((*scf++) << shift) + (gr_info->subblock_gain[lwin] << 3));
                        step = 3;
                    }
                }
                {
                    register const short *val = h->table;
                    for (;;) {
                        y = *val;
                        if (y >= 0)
                            break;
                        val++;
                        if (part2remain <= 0)
                            break;
                        if (get1bit())
                            val -= y;
                        part2remain--;
                    }
                    x = y >> 4;
                    y &= 0xf;
                }
                if (xrpnt >= xrend)
                    return 1;
                if (x == 15) {
                    max[lwin] = cb;
                    part2remain -= h->linbits + 1;
                    x += getbits(h->linbits);
                    real sign = get1bit() ? -1.0f : 1.0f;
                    *xrpnt = ispow[x] * v * sign;
                } else if (x) {
                    max[lwin] = cb;
                    real sign = get1bit() ? -1.0f : 1.0f;
                    part2remain--;
                    *xrpnt = ispow[x] * v * sign;
                } else
                    *xrpnt = 0.0;
                xrpnt += step;
                if (xrpnt >= xrend)
                    return 1;
                if (y == 15) {
                    max[lwin] = cb;
                    part2remain -= h->linbits + 1;
                    y += getbits(h->linbits);
                    real sign = get1bit() ? -1.0f : 1.0f;
                    *xrpnt = ispow[y] * v * sign;
                } else if (y) {
                    max[lwin] = cb;
                    real sign = get1bit() ? -1.0f : 1.0f;
                    part2remain--;
                    *xrpnt = ispow[y] * v * sign;
                } else
                    *xrpnt = 0.0;
                xrpnt += step;
            }
        }
        for (; l3 && (part2remain > 0); l3--) {
            const struct newhuff *h = htc + gr_info->count1table_select;
            register const short *val = h->table;
            register short a;

            while ((a = *val) < 0) {
                val++;
                if (part2remain - 1 < 0) {
                    a = 0;
                    break;
                }
                if (get1bit())
                    val -= a;
                part2remain--;
            }
            for (i = 0; i < 4; i++) {
                if (!(i & 1)) {
                    if (!mc) {
                        mc = *m++;
                        xrpnt = ((real *)xr) + (*m++);
                        if (xrpnt < (real *)xr || xrpnt >= xrend)
                            return 1;
                        lwin = *m++;
                        cb = *m++;
                        if (lwin == 3) {
                            if (scf >= scfend)
                                return 1;
                            v = get_gain(gr_info, (*scf++) << shift);
                            step = 1;
                        } else {
                            if (scf >= scfend)
                                return 1;
                            v = get_gain(gr_info, ((*scf++) << shift) + (gr_info->subblock_gain[lwin] << 3));
                            step = 3;
                        }
                    }
                    mc--;
                }
                if (xrpnt >= xrend)
                    return 1;
                if ((a & (0x8 >> i))) {
                    max[lwin] = cb;
                    if (part2remain - 1 < 0)
                        break;
                    *xrpnt = get1bit() ? -v : v;
                    part2remain--;
                } else
                    *xrpnt = 0.0;
                xrpnt += step;
            }
        }
        while (m < me) {
            if (!mc) {
                mc = *m++;
                xrpnt = ((real *)xr) + *m++;
                if (xrpnt < (real *)xr || xrpnt >= xrend)
                    return 1;
                if ((*m++) == 3)
                    step = 1;
                else
                    step = 3;
                m++;            // cb
            }
            mc--;
            if (xrpnt >= xrend)
                return 1;
            *xrpnt = 0.0;
            xrpnt += step;
            if (xrpnt >= xrend)
                return 1;
            *xrpnt = 0.0;
            xrpnt += step;
        }
        gr_info->maxband[0] = max[0] + 1;
        gr_info->maxband[1] = max[1] + 1;
        gr_info->maxband[2] = max[2] + 1;
        gr_info->maxbandl = max[3] + 1;
        {
            int rmax = max[0] > max[1] ? max[0] : max[1];
            rmax = (rmax > max[2] ? rmax : max[2]) + 1;
            gr_info->maxb = rmax ? shortLimit[sfreq][rmax] : longLimit[sfreq][max[3] + 1];
        }
    } else {
        // decoding with 'long' BandIndex table (block_type != 2)
        const int *pretab = gr_info->preflag ? pretab1 : pretab2;
        int i, max = -1;
        int cb = 0;
        int pi = 0;
        register int *m = map[sfreq][2];
        register real v = 0.0;
        register int mc = 0;

        for (i = 0; i < 3; i++) {
            int lp = l[i];
            struct newhuff *h = (struct newhuff *)ht + gr_info->table_select[i];

            for (; lp && part2remain > 0; lp--, mc--) {
                int x, y;

                if (!mc) {
                    mc = *m++;
                    if (scf >= scfend)
                        return 1;
                    if (pi > 21)
                        return 1;
                    v = get_gain(gr_info, ((*scf++) + pretab[pi++]) << shift);
                    cb = *m++;
                }
                {
                    register const short *val = h->table;
                    for (;;) {
                        y = *val;
                        if (y >= 0)
                            break;
                        val++;
                        if (part2remain <= 0)
                            break;
                        if (get1bit())
                            val -= y;
                        part2remain--;
                    }
                    x = y >> 4;
                    y &= 0xf;
                }
                if (xrpnt >= xrend)
                    return 1;
                if (x == 15) {
                    max = cb;
                    part2remain -= h->linbits + 1;
                    x += getbits(h->linbits);
                    real sign = get1bit() ? -1.0f : 1.0f;
                    *xrpnt = ispow[x] * v * sign;
                } else if (x) {
                    max = cb;
                    real sign = get1bit() ? -1.0f : 1.0f;
                    part2remain--;
                    *xrpnt = ispow[x] * v * sign;
                } else
                    *xrpnt = 0.0;
                if (xrpnt + 1 >= xrend)
                    return 1;
                if (y == 15) {
                    max = cb;
                    part2remain -= h->linbits + 1;
                    y += getbits(h->linbits);
                    real sign = get1bit() ? -1.0f : 1.0f;
                    xrpnt[1] = ispow[y] * v * sign;
                } else if (y) {
                    max = cb;
                    real sign = get1bit() ? -1.0f : 1.0f;
                    part2remain--;
                    xrpnt[1] = ispow[y] * v * sign;
                } else
                    xrpnt[1] = 0.0;
                xrpnt += 2;
                if (xrpnt > xrend)
                    return 1;
            }
        }
        for (; l3 && (part2remain > 0); l3--) {
            const struct newhuff *h = htc + gr_info->count1table_select;
            register const short *val = h->table;
            register short a;

            while ((a = *val) < 0) {
                val++;
                if (part2remain - 1 < 0) {
                    a = 0;
                    break;
                }
                if (get1bit())
                    val -= a;
                part2remain--;
            }
            for (i = 0; i < 4; i++) {
                if (!(i & 1)) {
                    if (!mc) {
                        mc = *m++;
                        cb = *m++;
                        if (scf >= scfend)
                            return 1;
                        if (pi > 21)
                            return 1;
                        v = get_gain(gr_info, ((*scf++) + pretab[pi++]) << shift);
                    }
                    mc--;
                }
                if (xrpnt >= xrend)
                    return 1;
                if ((a & (0x8 >> i))) {
                    max = cb;
                    if (part2remain - 1 < 0)
                        break;
                    *xrpnt = get1bit() ? -v : v;
                    part2remain--;
                } else
                    *xrpnt = 0.0;
                xrpnt++;
            }
        }
        // zero part
        while (xrpnt < xrend)
            *xrpnt++ = 0.0;
        gr_info->maxbandl = max + 1;
        gr_info->maxb = longLimit[sfreq][gr_info->maxbandl];
    }

    while (part2remain > 16) {
        getbits(16);            // dismiss stuffing bits
        part2remain -= 16;
    }
    if (part2remain > 0)
        getbits(part2remain);
    return 0;
}

// FUNCTION: SOUND 0x1000cbd0
static void III_i_stereo(real xr_buf[2][SBLIMIT][SSLIMIT], int *scalefac, struct gr_info_s *gr_info, int sfreq,
                         int ms_stereo, int lsf)
{
    real (*xr)[SBLIMIT * SSLIMIT] = (real (*)[SBLIMIT * SSLIMIT])xr_buf;
    const struct bandInfoStruct *bi = &bandInfo[sfreq];
    real *tab1, *tab2;

    if (lsf) {
        int p = gr_info->scalefac_compress & 0x1;
        if (ms_stereo) {
            tab1 = pow1_2[p];
            tab2 = pow2_2[p];
        } else {
            tab1 = pow1_1[p];
            tab2 = pow2_1[p];
        }
    } else {
        if (ms_stereo) {
            tab1 = tan1_2;
            tab2 = tan2_2;
        } else {
            tab1 = tan1_1;
            tab2 = tan2_1;
        }
    }

    if (gr_info->block_type == 2) {
        int lwin, do_l = 0;
        if (gr_info->mixed_block_flag)
            do_l = 1;
        for (lwin = 0; lwin < 3; lwin++) {      // process each window
            // get first band with zero values
            int is_p, sb, idx, sfb = gr_info->maxband[lwin];    // sfb is minimal 3 for mixed mode
            if (sfb > 3)
                do_l = 0;
            for (; sfb < 12; sfb++) {
                is_p = scalefac[sfb * 3 + lwin - gr_info->mixed_block_flag];   // scale: 0-15
                if (is_p != 7 && is_p >= 0 && is_p < 32) {
                    real t1, t2;
                    sb = bi->shortDiff[sfb];
                    idx = bi->shortIdx[sfb] + lwin;
                    t1 = tab1[is_p];
                    t2 = tab2[is_p];
                    for (; sb > 0; sb--, idx += 3) {
                        if (idx < 0 || idx >= SBLIMIT * SSLIMIT)
                            return;
                        real v = xr[0][idx];
                        xr[0][idx] = v * t1;
                        xr[1][idx] = v * t2;
                    }
                }
            }
            is_p = scalefac[11 * 3 + lwin - gr_info->mixed_block_flag];      // scale: 0-15
            sb = bi->shortDiff[12];
            idx = bi->shortIdx[12] + lwin;
            if (is_p != 7 && is_p >= 0 && is_p < 32) {
                real t1, t2;
                t1 = tab1[is_p];
                t2 = tab2[is_p];
                for (; sb > 0; sb--, idx += 3) {
                    if (idx < 0 || idx >= SBLIMIT * SSLIMIT)
                        return;
                    real v = xr[0][idx];
                    xr[0][idx] = v * t1;
                    xr[1][idx] = v * t2;
                }
            }
        }
        if (do_l) {
            // also check l-part, if ALL bands in the three windows are 'empty' and mode = mixed_mode
            int sfb = gr_info->maxbandl;
            int idx = bi->longIdx[sfb];

            for (; sfb < 8; sfb++) {
                int sb = bi->longDiff[sfb];
                int is_p = scalefac[sfb];       // scale: 0-15
                if (is_p != 7 && is_p >= 0) {
                    real t1, t2;
                    t1 = tab1[is_p];
                    t2 = tab2[is_p];
                    for (; sb > 0; sb--, idx++) {
                        if (idx < 0 || idx >= SBLIMIT * SSLIMIT)
                            return;
                        real v = xr[0][idx];
                        xr[0][idx] = v * t1;
                        xr[1][idx] = v * t2;
                    }
                } else
                    idx += sb;
            }
        }
    } else {
        int sfb = gr_info->maxbandl;
        int is_p, idx = bi->longIdx[sfb];
        for (; sfb < 21; sfb++) {
            int sb = bi->longDiff[sfb];
            is_p = scalefac[sfb];           // scale: 0-15
            if (is_p != 7 && is_p >= 0 && is_p < 32) {
                real t1, t2;
                t1 = tab1[is_p];
                t2 = tab2[is_p];
                for (; sb > 0; sb--, idx++) {
                    if (idx < 0 || idx >= SBLIMIT * SSLIMIT)
                        return;
                    real v = xr[0][idx];
                    xr[0][idx] = v * t1;
                    xr[1][idx] = v * t2;
                }
            } else
                idx += sb;
        }
        is_p = scalefac[20];                // copy l-band 20 to l-band 21
        if (is_p != 7 && is_p >= 0 && is_p < 32) {
            int sb;
            real t1 = tab1[is_p], t2 = tab2[is_p];

            for (sb = bi->longDiff[21]; sb > 0 && idx >= 0 && idx < SBLIMIT * SSLIMIT; sb--, idx++) {
                real v = xr[0][idx];
                xr[0][idx] = v * t1;
                xr[1][idx] = v * t2;
            }
        }
    }
}

// FUNCTION: SOUND 0x1000d030
static void III_antialias(real xr[SBLIMIT][SSLIMIT], struct gr_info_s *gr_info)
{
    int sblim;

    if (gr_info->block_type == 2) {
        if (!gr_info->mixed_block_flag)
            return;
        sblim = 1;
    } else
        sblim = gr_info->maxb - 1;
    // 31 alias-reduction operations between each pair of sub-bands with 8 butterflies between each pair
    {
        int sb;
        real *xr1 = (real *)xr[1];

        for (sb = sblim; sb > 0; sb--, xr1 += 10) {     // the original's test (mpglib: sb != 0)
            int ss;
            real *cs = aa_cs, *ca = aa_ca;
            real *xr2 = xr1;

            for (ss = 7; ss >= 0; ss--) {       // upper and lower butterfly inputs
                register real bu = *--xr2, bd = *xr1;
                *xr2 = (bu * (*cs)) - (bd * (*ca));
                *xr1++ = (bd * (*cs++)) + (bu * (*ca++));
            }
        }
    }
}

// The two DCTs of the hybrid synthesis are mpglib's, unchanged (lame/dct36_12.h, LAME's mpglib, LGPL):
// FUNCTION: SOUND 0x1000d220
//   dct36
// FUNCTION: SOUND 0x1000d7c0
//   dct12
#include "lame/dct36_12.h"

// FUNCTION: SOUND 0x1000dcc0
static void III_hybrid(int ch, struct mpstr *mp, real fsIn[SBLIMIT][SSLIMIT], real tsOut[SSLIMIT][SBLIMIT],
                       struct gr_info_s *gr_info)
{
    real *tspnt = (real *)tsOut;
    real (*block)[2][SBLIMIT * SSLIMIT] = mp->hybrid_block;
    int *blc = mp->hybrid_blc;
    real *rawout1, *rawout2;
    int bt;
    int sb = 0;

    {
        int b = blc[ch];
        rawout1 = block[b][ch];
        b = -b + 1;
        rawout2 = block[b][ch];
        blc[ch] = b;
    }
    if (gr_info->mixed_block_flag) {
        sb = 2;
        dct36(fsIn[0], rawout1, rawout2, win[0], tspnt);
        dct36(fsIn[1], rawout1 + 18, rawout2 + 18, win1[0], tspnt + 1);
        rawout1 += 36;
        rawout2 += 36;
        tspnt += 2;
    }
    bt = gr_info->block_type;
    if (bt == 2) {
        for (; sb < (int)gr_info->maxb; sb += 2, tspnt += 2, rawout1 += 36, rawout2 += 36) {
            dct12(fsIn[sb], rawout1, rawout2, win[2], tspnt);
            dct12(fsIn[sb + 1], rawout1 + 18, rawout2 + 18, win1[2], tspnt + 1);
        }
    } else {
        for (; sb < (int)gr_info->maxb; sb += 2, tspnt += 2, rawout1 += 36, rawout2 += 36) {
            dct36(fsIn[sb], rawout1, rawout2, win[bt], tspnt);
            dct36(fsIn[sb + 1], rawout1 + 18, rawout2 + 18, win1[bt], tspnt + 1);
        }
    }
    for (; sb < SBLIMIT; sb++, tspnt++) {
        int i;
        for (i = 0; i < SSLIMIT; i++) {
            tspnt[i * SBLIMIT] = *rawout1++;
            *rawout2++ = 0.0;
        }
    }
}

// The bits of the main data (part2_3_length summed) minus the bit reservoir's look-back, after the side info
// FUNCTION: SOUND 0x1000dfa0
int mpstr::III_get_side_info(struct frame *fr)
{
    int stereo = fr->stereo;
    int sfreq = fr->sampling_frequency;
    int ms_stereo = (fr->mode == MPG_MD_JOINT_STEREO) ? (fr->mode_ext & 0x2) : 0;
    int granules = 1;
    int gr, ch, bits;

    if (fr->lsf)
        III_get_side_info_2(&si, stereo, ms_stereo, sfreq);
    else {
        granules = 2;
        III_get_side_info_1(&si, stereo, ms_stereo, sfreq);
    }
    bits = 0;
    for (gr = 0; gr < granules; gr++)
        for (ch = 0; ch < stereo; ch++)
            bits += si.gr[gr].ch[ch].part2_3_length;
    return bits - si.main_data_begin * 8;
}

// FUNCTION: SOUND 0x1000e020
int mpstr::do_layer3(real *pcm_sample, int *pcm_point)
{
    int gr, ch, ss;
    int scalefacs[2][39];       // max 39 for short[13][3] mode, mixed: 38, long: 22
    int stereo = fr.stereo;
    int ms_stereo, i_stereo;
    int sfreq = fr.sampling_frequency;
    int stereo1, granules;

    memset(scalefacs, 0, sizeof(scalefacs));
    if ((int)si.main_data_begin > (int)bsfill)
        return 1;
    // the main data starts main_data_begin bytes back in the reservoir
    inpos -= bitcnt >> 3;
    bsrem = si.main_data_begin;
    bitcnt = 0;
    stereo1 = (stereo != 1) + 1;
    if (fr.mode == MPG_MD_JOINT_STEREO) {
        ms_stereo = fr.mode_ext & 0x2;
        i_stereo = fr.mode_ext & 0x1;
    } else
        ms_stereo = i_stereo = 0;
    granules = fr.lsf ? 1 : 2;

    for (gr = 0; gr < granules; gr++) {
        real hybridIn[2][SBLIMIT][SSLIMIT];
        real hybridOut[2][SSLIMIT][SBLIMIT];

        memset(hybridIn, 0, sizeof(hybridIn));
        memset(hybridOut, 0, sizeof(hybridOut));
        {
            struct gr_info_s *gr_info = &(si.gr[gr].ch[0]);
            int part2bits;
            if (fr.lsf)
                part2bits = III_get_scale_factors_2(scalefacs[0], gr_info, 0, 0);
            else
                part2bits = III_get_scale_factors_1(scalefacs[0], gr_info);
            if (part2bits >= 0 && III_dequantize_sample(hybridIn[0], scalefacs[0], gr_info, sfreq, part2bits))
                return -1;
        }
        if (stereo == 2) {
            struct gr_info_s *gr_info = &(si.gr[gr].ch[1]);
            int part2bits;
            if (fr.lsf)
                part2bits = III_get_scale_factors_2(scalefacs[1], gr_info, i_stereo, ms_stereo);
            else
                part2bits = III_get_scale_factors_1(scalefacs[1], gr_info);
            if (part2bits >= 0 && III_dequantize_sample(hybridIn[1], scalefacs[1], gr_info, sfreq, part2bits))
                return -1;
            if (ms_stereo) {
                static real s_invsqrt2 = (real)(1.0 / sqrt(2.0));
                int i;
                for (i = 0; i < SBLIMIT * SSLIMIT; i++) {
                    // the two products once each (cl would otherwise factor the sum into s * (tmp1 + tmp0),
                    // which rounds differently)
                    real tmp0 = s_invsqrt2 * ((real *)hybridIn[0])[i];
                    real tmp1 = s_invsqrt2 * ((real *)hybridIn[1])[i];
                    ((real *)hybridIn[1])[i] = tmp0 - tmp1;
                    ((real *)hybridIn[0])[i] = tmp1 + tmp0;
                }
            }
            if (i_stereo)
                III_i_stereo(hybridIn, scalefacs[1], gr_info, sfreq, ms_stereo, fr.lsf);
            if (ms_stereo || i_stereo) {
                if (gr_info->maxb > si.gr[gr].ch[0].maxb)
                    si.gr[gr].ch[0].maxb = gr_info->maxb;
                else
                    gr_info->maxb = si.gr[gr].ch[0].maxb;
            }
        }
        for (ch = 0; ch < stereo1; ch++) {
            struct gr_info_s *gr_info = &(si.gr[gr].ch[ch]);
            III_antialias(hybridIn[ch], gr_info);
            III_hybrid(ch, this, hybridIn[ch], hybridOut[ch], gr_info);
        }
        for (ss = 0; ss < SSLIMIT; ss++) {
            if (stereo == 1)
                synth_1to1_mono(this, hybridOut[0][ss], pcm_sample, pcm_point);
            else {
                int p1 = *pcm_point;
                synth_1to1(this, hybridOut[0][ss], 0, pcm_sample, &p1);
                synth_1to1(this, hybridOut[1][ss], 1, pcm_sample, pcm_point);
            }
        }
    }
    return 0;
}
