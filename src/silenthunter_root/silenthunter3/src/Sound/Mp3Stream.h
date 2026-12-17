// Mp3Stream.h - the MP3 reader of CMp3File (SoundReaders.h): the file through a 32 KB buffer (Mp3Stream.cpp,
// 0x10001000-0x10001670 in 1.4b) and, since 2026-12-17 (the user's decision), dr_mp3's frame decoder on that buffer
// (dr_mp3 v0.7.4, MIT-0, from the third-party folder: ../THIRD_PARTY.md; DrMp3.cpp holds its implementation).  1.4b
// found the frames itself (Sync, NextFrame) and decoded them with its port of mpglib; both are gone.  Ours (cleanup C5).
// Return codes: 0 ok, 1 end of file / not enough data, 0xF1 the file cannot be opened.
#ifndef SOUND_MP3STREAM_H
#define SOUND_MP3STREAM_H

#include <stdio.h>
#ifndef DR_MP3_NO_STDIO
#define DR_MP3_NO_STDIO             // the file is read here, not by dr_mp3
#endif
#include "dr_mp3.h"                 // drmp3dec (build.json: tp:dr_mp3-0.7.4/dr_mp3)

struct Mp3Stream
{
    int   m_nRead;                  // +0x0000  bytes taken by the decoder
    FILE *m_pFile;                  // +0x0004
    unsigned char m_buf[0x8000];    // +0x0008  read buffer (32 KB)
    unsigned int m_nPos;            // +0x8008  read position in m_buf
    unsigned int m_nLen;            // +0x800C  bytes valid in m_buf
    // ours (2026-12-17; the members above keep 1.4b's offsets)
    int   m_bEof;                   // the file is read to its end (Fill found nothing more)
    drmp3dec m_dec;                 // dr_mp3's decoder state: the bit reservoir, the synthesis history

    Mp3Stream();                                            // 0x10001170 (returns this)
    void Close();                                           // 0x10001190
    int  Open(char *file);                                  // 0x10001000
    int  Fill();                                            // 0x10001060: keeps the unread rest, appends from the file

    // ours (2026-12-17): the first frame's channel count and rate, nothing consumed (after Open; resets the decoder)
    int  Probe(int *channels, int *rate);
    // the next frame decoded into pcm (16-bit, channels interleaved, at most DRMP3_MAX_SAMPLES_PER_FRAME values):
    // *samples = the values written (frame samples * channels); data that is no frame (tags, junk) is skipped
    int  DecodeFrame(short *pcm, int *samples);
    // back to the start of the file, the decoder reset (CMp3File::Read(0, ...))
    void Rewind();
};

#endif
