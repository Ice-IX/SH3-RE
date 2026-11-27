// tga.h - TGA file layout for tga.cpp (after M. J. Kilgard's tga.h of his OpenGL texture loader).
#ifndef KERNEL_TGA_H
#define KERNEL_TGA_H

#define RLE_PACKETSIZE 0x80

/* Image types and descriptor bits */
#define TGA_TYPE_MAPPED      1
#define TGA_TYPE_COLOR       2
#define TGA_TYPE_GRAY        3
#define TGA_TYPE_MAPPED_RLE  9
#define TGA_TYPE_COLOR_RLE  10
#define TGA_TYPE_GRAY_RLE   11
#define TGA_DESC_HORIZONTAL 0x10
#define TGA_DESC_VERTICAL   0x20

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#pragma pack(push, 1)
struct TgaHeader
{
    unsigned char idLength;
    unsigned char colorMapType;
    unsigned char imageType;
    unsigned char colorMapIndexLo, colorMapIndexHi;
    unsigned char colorMapLengthLo, colorMapLengthHi;
    unsigned char colorMapSize;
    unsigned char xOriginLo, xOriginHi;
    unsigned char yOriginLo, yOriginHi;
    unsigned char widthLo, widthHi;
    unsigned char heightLo, heightHi;
    unsigned char bpp;
    unsigned char descriptor;
};
#pragma pack(pop)

struct RLEstate
{
    unsigned char *statebuf;
    int statelen;
    int laststate;
};

// Stage-2 fixes (Stability/Stability.h): included only in the fixed build.  Even an empty #include shifts the
// compiler's local label numbers, which the LTCG layout of the byte-level relink is sensitive to
// (test_relink_kernel symdiff); the reference build gets the no-op macros here instead.
#ifdef STAB_ENABLED
#include "../Stability/Stability.h"
#elif !defined(STAB_RET)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#endif // KERNEL_TGA_H
