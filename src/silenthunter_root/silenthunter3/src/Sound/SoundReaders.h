// SoundReaders.h - the Ogg Vorbis and MP3 readers of SoundFile.cpp (COggFile, CMp3File; the class names are ours),
// created by Sound.cpp's CSSource by the file's extension.  Split from SoundFile.h on 2026-12-17: they now use the
// third-party headers themselves (libvorbis 1.3.7's vorbisfile.h, dr_mp3.h; ../THIRD_PARTY.md), which only Sound.act's
// build has on its include path.  Nothing outside Sound.act sees these classes (CSSource holds a CSoundFile *), so
// their layout is free; 1.4b's offsets are listed where a member kept its place.
#ifndef SOUND_SOUNDREADERS_H
#define SOUND_SOUNDREADERS_H
#include "SoundFile.h"

#define OV_EXCLUDE_STATIC_CALLBACKS     // vorbisfile.h's OV_CALLBACKS_* stdio callbacks: not used
#include <vorbis/vorbisfile.h>          // build.json: tp:libvorbis-1.3.7/..., tp:libogg-1.3.6/...

// ---- the Ogg Vorbis reader (vorbisfile on a memory file) ----
struct COggFile : public CSoundFile
{
    OggVorbis_File m_vf;            // +0x028 (1.4b: libvorbis 1.0's 0x2d0 bytes; 1.3.7's is larger)
    char *m_pBuf;                   // decoded PCM waiting to be read (1.4b +0x2F8)
    int   m_nBufSize;               // requested size + 4 KB
    int   m_nBufUsed;               // bytes in m_pBuf
    MemoryData m_mem;               // the compressed file in memory
    bool  m_bEnd;                   // decoder reached the end

    COggFile();
    virtual bool Open(char *file);
    virtual void Close();
    virtual void SetBuffer(int size);
    virtual void Decode();
    virtual int  Read(void *buf, unsigned int n);
};

// ---- the MP3 reader (Mp3Stream: the file buffer and dr_mp3's frame decoder) ----
#include "Mp3Stream.h"         // Mp3Stream

#define MP3_BUFFERS 4
struct CMp3File : public CSoundFile
{
    Mp3Stream m_stream;             // +0x00028
    short *m_pBufs[MP3_BUFFERS];    // ring of PCM buffers
    int   m_nBufSize[MP3_BUFFERS];  // in samples
    int   m_nFill[MP3_BUFFERS];     // in samples
    short m_nReadBuf;
    short m_nWriteBuf;
    int   m_nBuffers;
    unsigned int m_nTotal;          // bytes returned so far
    int   m_bEnd;

    CMp3File(int buffers);
    virtual ~CMp3File();
    virtual bool Open(char *file);
    virtual void Close();
    virtual void SetBuffer(int size);
    virtual void Decode();
    virtual int  Read(void *buf, unsigned int n);
    void FreeBuffers();
};

#endif // SOUND_SOUNDREADERS_H
