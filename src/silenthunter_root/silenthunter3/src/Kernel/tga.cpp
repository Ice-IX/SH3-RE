// tga.cpp - TGA image reader of Kernel.dll (__FILE__ ".\tga.cpp"), LTCG object 0x1001bd60-0x1001c3b3:
// M. J. Kilgard's gliReadTGA (tga.c) reading from memory instead of a FILE.  gliGenericImage::format:
// 0 32-bit BGRA (16-bit 1555 pixels expanded), 1 luminance, 2 24-bit BGR, 3 indexed with a 24-bit
// colour map.  The colour map's EngAlloc (a call, not inlined) is on line 154 (0x9a).
#define KERNEL_NO_INPUT
#define KERNEL_NO_ANSWER
#define KERNEL_NO_LIGHTS
#define KERNEL_GLI_IMAGE
#include <string.h>
#include "Kernel.h"

#include "tga.h"

// FUNCTION: KERNEL 0x1001bd60
void std_read(RLEstate *rleInfo, unsigned char *buf, int datasize, int nelems, unsigned char **src)
{
    int n = datasize * nelems;
    memcpy(buf, *src, n);
    *src += n;
}

// FUNCTION: KERNEL 0x1001bd90
void rle_read(RLEstate *rleInfo, unsigned char *vbuf, int datasize, int nelems, unsigned char **src)
{
    unsigned char *buf = vbuf;
    int j, k;
    int buflen, count, bytes;
    unsigned char *p;

    j = 0;
    /* Scale the buffer length. */
    buflen = nelems * datasize;
    while (j < buflen) {
        if (rleInfo->laststate < rleInfo->statelen) {
            /* Copy bytes from our previously decoded buffer. */
            bytes = MIN(buflen - j, rleInfo->statelen - rleInfo->laststate);
            memcpy(buf + j, rleInfo->statebuf + rleInfo->laststate, bytes);
            j += bytes;
            rleInfo->laststate += bytes;

            /* If we used up all of our state bytes, then reset them. */
            if (rleInfo->laststate >= rleInfo->statelen) {
                rleInfo->statelen = 0;
                rleInfo->laststate = 0;
            }

            /* If we filled the buffer, then exit the loop. */
            if (j >= buflen)
                break;
        }

        /* Decode the next packet. */
        count = *(*src)++;

        bytes = ((count & ~RLE_PACKETSIZE) + 1) * datasize;

        if (j + bytes <= buflen) {
            p = buf + j;
        } else {
            if (!rleInfo->statebuf)
                rleInfo->statebuf = new(__FILE__, __LINE__) unsigned char[RLE_PACKETSIZE * datasize];
            p = rleInfo->statebuf;
        }

        if (count & RLE_PACKETSIZE) {
            memcpy(p, *src, datasize);
            *src += datasize;

            if (datasize == 1)
                memset(p + 1, *p, bytes - 1);
            else
                for (k = datasize; k < bytes; k += datasize)
                    memcpy(p + k, p, datasize);
        } else {
            memcpy(p, *src, bytes);
            *src += bytes;
        }

        if (p == rleInfo->statebuf)
            rleInfo->statelen = bytes;
        else
            j += bytes;
    }
}

// FUNCTION: KERNEL 0x1001bf50
gliGenericImage *gliReadTGA(char *data)
{
    TgaHeader tgaHeader;
    int rle;
    int format;
    int start, end, dir;
    int i, j, k;
    int pelbytes, outbytes;
    RLEstate rleRec;
    RLEstate *rleInfo;
    gliGenericImage *genericImage;
    int width, height;
    int colorMapEntries;
    unsigned char *cmap, *pixels, *pptr;
    unsigned char horzrev;
    void (*myread)(RLEstate *, unsigned char *, int, int, unsigned char **);

    tgaHeader = *(TgaHeader *)data;
    data += sizeof(TgaHeader) + tgaHeader.idLength;
    height = tgaHeader.heightHi << 8 | tgaHeader.heightLo;
    width = tgaHeader.widthHi << 8 | tgaHeader.widthLo;
    rle = 0;

    /* Reject any images that are not of a supported type. */
    switch (tgaHeader.imageType) {
    case TGA_TYPE_MAPPED_RLE:
        rle = 1;
    case TGA_TYPE_MAPPED:
        format = 3;
        break;
    case TGA_TYPE_GRAY_RLE:
        rle = 1;
    case TGA_TYPE_GRAY:
        format = 1;
        break;
    case TGA_TYPE_COLOR_RLE:
        rle = 1;
    case TGA_TYPE_COLOR:
        if (tgaHeader.bpp == 32 || tgaHeader.bpp == 16)
            format = 0;
        else
            format = 2;
        break;
    default:
        return 0;
    }

    if ((format == 0 && tgaHeader.bpp != 32 && tgaHeader.bpp != 16 && tgaHeader.bpp != 15) ||
        (format == 2 && tgaHeader.bpp != 24) ||
        ((format == 1 || format == 3) && tgaHeader.bpp != 8))
        return 0;

    /* Check that we have a color map only when we need it. */
    if (format == 3) {
        if (tgaHeader.colorMapType != 1)
            return 0;
    } else if (tgaHeader.colorMapType != 0)
        return 0;

    if (tgaHeader.colorMapType == 1) {
        /* We need to read in the colormap. */
        int index = tgaHeader.colorMapIndexHi << 8 | tgaHeader.colorMapIndexLo;
        int length = tgaHeader.colorMapLengthHi << 8 | tgaHeader.colorMapLengthLo;
        if (length == 0 || tgaHeader.colorMapSize != 24)
            return 0;
        pelbytes = tgaHeader.colorMapSize / 8;
        colorMapEntries = index + length;
        cmap = new(__FILE__, __LINE__) unsigned char[colorMapEntries * pelbytes];
        /* Zero the entries up to the beginning of the map, then read in the rest. */
        STAB_RETV(!cmap, 0) memset(cmap, 0, index * pelbytes);     // GE-24: the colour map allocation is tested
        memcpy(cmap, data, length * pelbytes);
        data += length * pelbytes;
        /* Rearrange the colors from BGR to RGB. */
        for (j = index; j < length * pelbytes; j += pelbytes) {
            unsigned char *c = cmap + j;
            unsigned char tmp = c[0];
            c[0] = c[2];
            c[2] = tmp;
        }
    } else {
        colorMapEntries = 0;
        cmap = 0;
    }

    /* Allocate the data (16-bit pixels are expanded to 32-bit). */
    pelbytes = tgaHeader.bpp >> 3;
    outbytes = pelbytes;
    if (outbytes == 2)
        outbytes = 4;
    STAB_DO(if ((__int64)outbytes * height * width > 0x40000000) { EngFree(cmap); return 0; }) pixels = new(__FILE__, __LINE__) unsigned char[outbytes * height * width];     // GE-24: no int overflow of the pixel block (1 GB cap)

    STAB_DO(if (!pixels && outbytes * height * width) { EngFree(cmap); return 0; }) if (rle) {     // GE-24: the pixel allocation is tested
        rleRec.statebuf = 0;
        rleRec.statelen = 0;
        rleRec.laststate = 0;
        rleInfo = &rleRec;
        myread = rle_read;
    } else {
        rleInfo = 0;
        myread = std_read;
    }

    if (tgaHeader.descriptor & TGA_DESC_VERTICAL) {
        start = 0;
        end = height;
        dir = 1;
    } else {
        /* We need to reverse loading order of rows. */
        start = height - 1;
        end = -1;
        dir = -1;
    }
    horzrev = tgaHeader.descriptor & TGA_DESC_HORIZONTAL;

    for (i = start; i != end; i += dir) {
        pptr = pixels + i * outbytes * width;

        /* Suck in the data one row at a time. */
        myread(rleInfo, pptr, pelbytes, width, (unsigned char **)&data);

        if (pelbytes == 2) {
            /* Expand the 1555 pixels to 32-bit, back to front. */
            for (k = width - 1; k >= 0; k--) {
                int v = ((unsigned short *)pptr)[k];
                ((unsigned int *)pptr)[k] = 0xff000000 + ((v & 0x1f) << 19) + ((v & 0x3e0) << 6) + ((v >> 7) & 0xf8);
            }
        } else if (pelbytes >= 3) {
            /* Reverse the order of the pixel components (BGR to RGB). */
            for (unsigned char *p = pptr; p < pptr + outbytes * width; p += outbytes) {
                unsigned char tmp = p[0];
                p[0] = p[2];
                p[2] = tmp;
            }
        }

        if (horzrev) {
            /* Mirror the row. */
            for (j = 0; j < width >> 1; j++) {
                unsigned char *l = pptr + j * outbytes, *r = pptr + (width - 1 - j) * outbytes;
                for (k = 0; k < outbytes; k++) {
                    unsigned char tmp = *l;
                    *l++ = *r;
                    *r++ = tmp;
                }
            }
        }
    }

    if (rle)
        EngFree(rleInfo->statebuf);

    genericImage = new(__FILE__, __LINE__) gliGenericImage;
    genericImage->width = width;
    genericImage->height = height;
    genericImage->format = format;
    genericImage->cmapEntries = colorMapEntries;
    genericImage->cmap = cmap;
    genericImage->pixels = pixels;
    return genericImage;
}
