// Mp3Stream.h - the MP3 frame reader (Mp3Stream.cpp, 0x10001000-0x10001670; CMp3File::m_stream, SoundFile.h): it
// reads an MP3 file through a 32 KB buffer and finds the frames for mpglib.  Ours (cleanup C5).
// Return codes: 0 ok, 1 end of file / not enough data, 0xF1 the file cannot be opened.
#ifndef SOUND_MP3STREAM_H
#define SOUND_MP3STREAM_H

#include <stdio.h>

struct Mp3Stream
{
    int   m_nRead;                  // +0x0000  bytes taken by the decoder
    FILE *m_pFile;                  // +0x0004
    unsigned char m_buf[0x8000];    // +0x0008  read buffer (32 KB)
    unsigned int m_nPos;            // +0x8008  read position in m_buf
    unsigned int m_nLen;            // +0x800C  bytes valid in m_buf

    Mp3Stream();                                            // 0x10001170 (returns this)
    void Close();                                           // 0x10001190
    int  Open(char *file);                                  // 0x10001000
    int  Fill();                                            // 0x10001060: keeps the unread rest, appends from the file
    int  Sync(unsigned int *head);                          // 0x100010e0: skips to the next 11-bit frame sync (0xFFE)
    // The next frame with a valid header (decode_header): its bytes, its sample count (0xC00 for the layer-3 case
    // hdr[4] == 3, else 0x480; interpretation of hdr[] follows mpglib's frame struct, not verified here) and size;
    // advance: consume it
    int  NextFrame(unsigned char **frame, int *samples, int *size, int *hdr, int advance); // 0x100011d0
};

#endif
