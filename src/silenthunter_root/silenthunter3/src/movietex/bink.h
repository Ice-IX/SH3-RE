// bink.h - the part of RAD Game Tools' Bink API that movietex.act uses (binkw32.dll).
//
// Not the RAD header: a minimal reconstruction with the exact import names of
// movietex.act (_BinkOpen@8 ... _BinkClose@4, all __stdcall, called through [__imp_]).
// The BINK structure is only described as far as movietex reads it.
#ifndef MOVIETEX_BINK_H
#define MOVIETEX_BINK_H

#if _MSC_VER > 1000
#pragma once
#endif

typedef unsigned int U32;
typedef int S32;

typedef struct BINK
{
    U32 Width;                  // +0x00
    U32 Height;                 // +0x04
    U32 Frames;                 // +0x08
    U32 FrameNum;               // +0x0C
} BINK, *HBINK;

// BinkOpen flags
#define BINKSNDTRACK        0x00004000L     // use the track selected by BinkSetSoundTrack
#define BINKNOTHREADEDIO    0x08000000L

// BinkCopyToBuffer flags
#define BINKSURFACE32RA     6               // 32-bit with alpha (the value movietex passes)
#define BINKCOPYALL         0x80000000L

#ifdef _M_X64       // X3 (D5): no 64-bit binkw32.dll; bink_ffmpeg.h implements these on FFmpeg 9.x (movietex.cpp)
#define RADEXPFUNC extern "C"
#else
#define RADEXPFUNC extern "C" __declspec(dllimport)
#endif
#define RADEXPLINK __stdcall

RADEXPFUNC HBINK RADEXPLINK BinkOpen(const char *name, U32 flags);
RADEXPFUNC void  RADEXPLINK BinkClose(HBINK bnk);
RADEXPFUNC S32   RADEXPLINK BinkDoFrame(HBINK bnk);
RADEXPFUNC void  RADEXPLINK BinkNextFrame(HBINK bnk);
RADEXPFUNC S32   RADEXPLINK BinkWait(HBINK bnk);
RADEXPFUNC void  RADEXPLINK BinkGoto(HBINK bnk, U32 frame, S32 flags);
RADEXPFUNC S32   RADEXPLINK BinkService(HBINK bnk);
RADEXPFUNC void  RADEXPLINK BinkSetSoundTrack(U32 total_tracks, U32 *tracks);
RADEXPFUNC S32   RADEXPLINK BinkCopyToBuffer(HBINK bnk, void *dest, S32 destpitch, U32 destheight,
                                             U32 destx, U32 desty, U32 flags);

#endif // MOVIETEX_BINK_H
