// mpglib.h - Sound.act's MPEG audio layer 2 / 3 decoder (the CMp3File reader of SoundFile.cpp): a C++ port of
// Michael Hipp's mpglib (the mpg123 decoder core, layer 2 from mpg123), compiled with the game's compiler
// after Wave.c (0x100091f0-0x1000e804).  Rebuilt for this project from the original's code (decision Q10 b;
// docs/dll-rebuild/P11.md); LAME 3.96.1's mpglib (LGPL) gives the algorithm, and its tables and DCTs are
// included unchanged from the third-party folder, not from this repository (LICENSE-NOTES.md).  Differences from the public mpglib that are the original's: one frame
// per DecodeMP3 call (no input buffer chain), float output scaled to +-1, a 32 KB bit reservoir ring inside
// the decoder object, layer 2 and 3 (no layer 1), bounds checks in the huffman decoder.  Every class, member
// and file name not taken from mpglib is FITTED; the object layout is the original's (offsets below).
#ifndef SOUND_MPGLIB_H
#define SOUND_MPGLIB_H

#define SBLIMIT 32
#define SSLIMIT 18

#define MPG_MD_STEREO       0
#define MPG_MD_JOINT_STEREO 1
#define MPG_MD_DUAL_CHANNEL 2
#define MPG_MD_MONO         3

typedef float real;

struct al_table
{
    short bits;
    short d;
};

struct frame                        // the decoded frame header (decode_header); 0x50 bytes
{
    int stereo;                     // +0x00
    int jsbound;                    // +0x04
    int lsf;                        // +0x08
    int mpeg25;                     // +0x0C
    int lay;                        // +0x10
    int error_protection;           // +0x14
    int bitrate_index;              // +0x18
    int sampling_frequency;         // +0x1C
    int padding;                    // +0x20
    int extension;                  // +0x24
    int mode;                       // +0x28
    int mode_ext;                   // +0x2C
    int copyright;                  // +0x30
    int original;                   // +0x34
    int emphasis;                   // +0x38
    int framesize;                  // +0x3C  computed frame size (without the 4 header bytes)
    int II_sblimit;                 // +0x40
    const struct al_table *alloc;   // +0x44
    int down_sample_sblimit;        // +0x48
    int down_sample;                // +0x4C
};

struct gr_info_s                    // 0x68 bytes (the original's order: the gains are kept as numbers)
{
    int scfsi;                      // +0x00
    unsigned part2_3_length;        // +0x04
    unsigned big_values;            // +0x08
    unsigned scalefac_compress;     // +0x0C
    unsigned unused10;              // +0x10
    unsigned block_type;            // +0x14
    unsigned mixed_block_flag;      // +0x18
    unsigned table_select[3];       // +0x1C
    unsigned maxband[3];            // +0x28
    unsigned maxbandl;              // +0x34
    unsigned maxb;                  // +0x38
    unsigned region1start;          // +0x3C
    unsigned region2start;          // +0x40
    unsigned region0_count;         // +0x44
    unsigned region1_count;         // +0x48
    unsigned preflag;               // +0x4C
    unsigned scalefac_scale;        // +0x50
    unsigned count1table_select;    // +0x54
    unsigned subblock_gain[3];      // +0x58
    int global_gain;                // +0x64
};

struct III_sideinfo                 // 0x1B0 bytes (the original's granule-major order)
{
    unsigned main_data_begin;
    unsigned private_bits;
    struct {
        struct gr_info_s ch[2];
    } gr[2];
    int pad[2];
};

extern "C" int decode_header(struct frame *fr, unsigned long newhead);      // 0x100091f0

struct mpstr                        // 0xB748 bytes
{
    unsigned long bitbuf;           // +0x0000  bit reader: the current word
    unsigned int bitcnt;            // +0x0004  bits left in it
    unsigned char *wordpointer;     // +0x0008  the frame being decoded
    int inpos;                      // +0x000C  bytes of it read
    int insize;                     // +0x0010  its size
    int framesize;                  // +0x0014
    int ssize;                      // +0x0018  side info size
    int dsize;                      // +0x001C  main data size
    struct frame fr;                // +0x0020
    real hybrid_block[2][2][SBLIMIT * SSLIMIT];  // +0x0070
    int hybrid_blc[2];              // +0x2470
    unsigned long header;           // +0x2478
    real synth_buffs[2][2][0x110];  // +0x247C
    int synth_bo;                   // +0x357C
    unsigned char bsbuf[0x8000];    // +0x3580  bit reservoir (ring)
    int bsrem;                      // +0xB580  reservoir bytes the bit reader still takes
    int bspos;                      // +0xB584  ring write position
    unsigned int bsfill;            // +0xB588  bytes in the ring
    int lay;                        // +0xB58C  the stream's layer (the first frame's)
    int unused_b590;                // +0xB590
    int unused_b594;                // +0xB594
    struct III_sideinfo si;         // +0xB598

    void InitMP3();                                                             // 0x1000a0b0
    void ExitMP3();                                                             // 0x1000a140
    int  DecodeMP3(unsigned char *in, int isize, float *out, int osize, int *done); // 0x1000a150

    unsigned int get1bit();                                                     // 0x100093a0
    unsigned int getbits(unsigned int number_of_bits);                          // 0x10009490

    int do_layer2(struct mpstr *mp, real *pcm_sample, int *pcm_point);          // 0x1000ab20
    int II_step_one(unsigned int *bit_alloc, int *scale, struct frame *fr);     // 0x1000a4c0
    int II_step_two(unsigned int *bit_alloc, real fraction[2][4][SBLIMIT], int *scale,
                    struct frame *fr, int x1);                                  // 0x1000a700

    int do_layer3(real *pcm_sample, int *pcm_point);                            // 0x1000e020
    int III_get_side_info(struct frame *fr);                                    // 0x1000dfa0
    void III_get_side_info_1(struct III_sideinfo *si, int stereo, int ms_stereo, long sfreq); // 0x1000b6c0
    void III_get_side_info_2(struct III_sideinfo *si, int stereo, int ms_stereo, long sfreq); // 0x1000b8c0
    int III_get_scale_factors_1(int *scf, struct gr_info_s *gr_info);           // 0x1000ba80
    int III_get_scale_factors_2(int *scf, struct gr_info_s *gr_info, int i_stereo, int ms_stereo); // 0x1000bd40
    int  III_dequantize_sample(real xr[SBLIMIT][SSLIMIT], int *scf, struct gr_info_s *gr_info, int sfreq,
                               int part2bits);                                  // 0x1000bee0
};

// decode.cpp / dct64.cpp / tabinit.cpp / layer2.cpp / layer3.cpp
void dct64(real *a, real *b, real *c);                                          // 0x10009da0
int synth_1to1(struct mpstr *mp, real *bandPtr, int channel, real *out, int *pnt); // 0x10009f80
void synth_1to1_mono(struct mpstr *mp, real *bandPtr, real *samples, int *pnt);   // 0x1000a040
void make_decode_tables(long scaleval);                                         // 0x1000e510
void init_layer2();                                                             // 0x1000a390
void init_layer3();                                                             // 0x1000acd0

extern const long freqs[9];
extern real decwin[512 + 32];
extern real muls[27][64];
extern real *pnts[5];

#endif
