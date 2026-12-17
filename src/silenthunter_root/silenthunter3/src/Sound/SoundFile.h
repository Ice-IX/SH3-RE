// SoundFile.h - the sound file readers of SoundFile.cpp, used by Sound.cpp's CSSource (the header
// name and every class name except MemoryFileCache are not attested).  re/archive/docs/sound.md.
// The Ogg Vorbis and MP3 readers, which need the third-party headers, are in SoundReaders.h (2026-12-17), so
// that other modules can include this one for MemoryFileCache / MemoryFile (SH3Sound's SdMusic.cpp).
#ifndef SOUND_SOUNDFILE_H
#define SOUND_SOUNDFILE_H
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include "SoundCommon.h"

// ---- the wave reader's functions (Wave.c; names are ours where not attested) ----
extern "C" {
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

#endif // SOUND_SOUNDFILE_H
