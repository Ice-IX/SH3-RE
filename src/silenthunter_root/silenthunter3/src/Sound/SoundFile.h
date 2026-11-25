// SoundFile.h - the sound file readers of SoundFile.cpp, used by Sound.cpp's CSSource (FITTED:
// the header name and every class name except MemoryFileCache are not attested; the class layouts
// come from the original's code).  re/docs/sound.md.
#ifndef SOUND_SOUNDFILE_H
#define SOUND_SOUNDFILE_H
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include "SoundCommon.h"

// ---- the third-party code (blobs; declarations only, names FITTED where not attested) ----
struct OggVorbis_File { char opaque[0x2d0]; };
struct vorbis_info { int version, channels; long rate; };
typedef struct
{
    size_t (*read_func)(void *ptr, size_t size, size_t nmemb, void *datasource);
    int (*seek_func)(void *datasource, __int64 offset, int whence);
    int (*close_func)(void *datasource);
    long (*tell_func)(void *datasource);
} ov_callbacks;
extern "C" {
int ov_clear(OggVorbis_File *vf);                                                   // 0x1000e910
int ov_open_callbacks(void *ds, OggVorbis_File *vf, char *initial, long ibytes, ov_callbacks cb); // 0x1000ea10
__int64 ov_pcm_total(OggVorbis_File *vf, int i);                                    // 0x1000f5b0
int ov_raw_seek(OggVorbis_File *vf, __int64 pos);                                   // 0x1000f620
vorbis_info *ov_info(OggVorbis_File *vf, int link);                                 // 0x1000fc40
long ov_read(OggVorbis_File *vf, char *buf, int len, int big, int word, int sgned, int *bitstream); // 0x1000fc80
int WaveOpenFile(char *file, HMMIO *h, WAVEFORMATEX **wf, MMCKINFO *riff);          // 0x10008ef0
int WaveStartDataRead(HMMIO *h, MMCKINFO *data, MMCKINFO *riff);                    // 0x100090a0
int WaveReadFile(HMMIO h, UINT n, BYTE *dst, MMCKINFO *data, UINT *got);            // 0x100090e0
int WaveCloseReadFile(HMMIO *h, WAVEFORMATEX **wf);                                 // 0x100091b0
}

// ---- MemoryFileCache: whole files kept in memory (64 entries) ----
// Other plugins reach it through SoundMgr::GetFileCache to preload sound files; the Ogg reader
// looks there first (see COggFile::Open).
struct MemoryData                   // a file in memory, read through the Ogg callbacks
{
    char *data;                     // +0x000
    int   size;                     // +0x004
    int   pos;                      // +0x008
};
struct MemoryFile : public MemoryData
{
    char  name[0x100];              // +0x00C
    bool  own;                      // +0x10C  the cache owns the data (an Ogg reader takes it over)
};

class MemoryFileCache
{
public:
    virtual bool Add(MemoryFile *f);                        // [0]
    virtual bool Load(char *file, bool load, bool own);     // [1]  load = false: unload
    virtual MemoryFile *Get(char *name);                    // [2]
    ~MemoryFileCache();
    int  Find(char *name);

    int  m_nFiles;                  // +0x004
    MemoryFile m_files[64];         // +0x008
};
extern MemoryFileCache g_FileCache; // 0x10027058

// ---- the wave reader (the DirectX SDK sample's wave functions) ----
struct CWaveFile : public CSoundFile
{
    WAVEFORMATEX *m_pwfx;           // +0x28
    HMMIO  m_hmmio;                 // +0x2C
    MMCKINFO m_ck;                  // +0x30
    MMCKINFO m_ckRiff;              // +0x44

    CWaveFile();
    virtual bool Open(char *file);
    virtual void Close();
    virtual void SetBuffer(int) {}
    virtual void Decode() {}
    virtual int  Read(void *buf, unsigned int n);
};

// ---- the Ogg Vorbis reader (vorbisfile on a memory file) ----
struct COggFile : public CSoundFile
{
    OggVorbis_File m_vf;            // +0x028
    char *m_pBuf;                   // +0x2F8  decoded PCM waiting to be read
    int   m_nBufSize;               // +0x2FC  requested size + 4 KB
    int   m_nBufUsed;               // +0x300  bytes in m_pBuf
    MemoryData m_mem;               // +0x304  the compressed file in memory
    bool  m_bEnd; int m_n314;       // +0x310  decoder reached the end; +0x314 unused (FITTED: the original's object is 0x318 bytes)

    COggFile();
    virtual bool Open(char *file);
    virtual void Close();
    virtual void SetBuffer(int size);
    virtual void Decode();
    virtual int  Read(void *buf, unsigned int n);
};

// ---- the MP3 reader (Mp3Stream.cpp's frame reader + mpglib) ----
struct Mp3Stream
{
    int   m_nRead;                  // +0x0000  bytes taken by the decoder
    FILE *m_pFile;                  // +0x0004
    unsigned char m_buf[0x8000];    // +0x0008
    unsigned int m_nPos;            // +0x8008
    unsigned int m_nLen;            // +0x800C

    Mp3Stream();                                            // 0x10001170 (returns this)
    void Close();                                           // 0x10001190
    int  Open(char *file);                                  // 0x10001000
    int  Fill();                                            // 0x10001060
    int  Sync(unsigned int *head);                          // 0x100010e0
    int  NextFrame(unsigned char **frame, int *samples, int *size, int *hdr, int advance); // 0x100011d0
};
// mpglib's decoder state (a C++ class in the blob: thiscall entry points, FITTED names)
struct mpstr
{
    char opaque[0xb748];
    void InitMP3();                                                             // 0x1000a0b0
    void ExitMP3();                                                             // 0x1000a140
    int  DecodeMP3(unsigned char *in, int isize, float *out, int osize, int *done); // 0x1000a150
};

#define MP3_BUFFERS 4
struct CMp3File : public CSoundFile
{
    Mp3Stream m_stream;             // +0x00028
    mpstr m_mp;                     // +0x08038
    short *m_pBufs[MP3_BUFFERS];    // +0x13780  ring of PCM buffers
    int   m_nBufSize[MP3_BUFFERS];  // +0x13790  in samples
    int   m_nFill[MP3_BUFFERS];     // +0x137A0  in samples
    short m_nReadBuf;               // +0x137B0
    short m_nWriteBuf;              // +0x137B2
    int   m_nBuffers;               // +0x137B4
    int   m_hdr[20];                // +0x137B8  frame header (decode_header)
    unsigned int m_nTotal;          // +0x13808  bytes returned so far
    int   m_bEnd;                   // +0x1380C
    float *m_pPcm;                  // +0x13810  one decoded frame

    CMp3File(int buffers);
    virtual ~CMp3File();
    virtual bool Open(char *file);
    virtual void Close();
    virtual void SetBuffer(int size);
    virtual void Decode();
    virtual int  Read(void *buf, unsigned int n);
    void FreeBuffers();
};

#endif // SOUND_SOUNDFILE_H
