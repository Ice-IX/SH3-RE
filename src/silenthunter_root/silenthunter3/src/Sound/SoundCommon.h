// SoundCommon.h - declarations shared by the Sound.act translation units (name not attested: no
// __FILE__, no EngAlloc).  re/archive/docs/sound.md.
// Sound.act is the engine's low-level sound plugin: DirectSound 8 output with EAX 2.0 reverb,
// wave/Ogg Vorbis/MP3 readers, the sound library and the "SoundSource" controller that game
// objects carry.  The game-specific sounds are SH3Sound.act's (src/SH3Sound).
#ifndef SOUND_SOUNDCOMMON_H
#define SOUND_SOUNDCOMMON_H
#include <string.h>
#include <stdio.h>

// sRuntimeClass slot 5 is called "New" in Kernel (attested by ?New@SoundMgr@@UAE...); Kernel.h
// names it CreateInstance (chosen).  Renamed for this plugin only, without touching Kernel.h.
// (A workaround, not original source.)
#define CreateInstance New
#include "../Kernel/Kernel.h"
#undef CreateInstance

#ifdef SOUND_EXPORTS
#define SOUND_API __declspec(dllexport)
#else
#define SOUND_API __declspec(dllimport)
#endif

// The low-level sound of Sound.cpp, a DirectSound buffer ("CSSource" in its messages; only the
// members used so far)
// DirectSound buffer (dsound.h is not on the include path; the slots used here).
#ifndef __DSOUND_INCLUDED__
struct IDirectSoundBuffer
{
    virtual long __stdcall QueryInterface(const void *iid, void **p) = 0;
    virtual unsigned long __stdcall AddRef() = 0;
    virtual unsigned long __stdcall Release() = 0;
    virtual long __stdcall GetCaps(void *caps) = 0;
    virtual long __stdcall GetCurrentPosition(unsigned long *play, unsigned long *write) = 0;
    virtual long __stdcall GetFormat(void *fmt, unsigned long size, unsigned long *written) = 0;
    virtual long __stdcall GetVolume(long *vol) = 0;
    virtual long __stdcall GetPan(long *pan) = 0;
    virtual long __stdcall GetFrequency(unsigned long *freq) = 0;
    virtual long __stdcall GetStatus(unsigned long *status) = 0;
    virtual long __stdcall Initialize(void *ds, const void *desc) = 0;
    virtual long __stdcall Lock(unsigned long ofs, unsigned long n, void **p1, unsigned long *n1, void **p2, unsigned long *n2, unsigned long flags) = 0;
    virtual long __stdcall Play(unsigned long r1, unsigned long prio, unsigned long flags) = 0;
    virtual long __stdcall SetCurrentPosition(unsigned long pos) = 0;
    virtual long __stdcall SetFormat(const void *fmt) = 0;
    virtual long __stdcall SetVolume(long vol) = 0;
    virtual long __stdcall SetPan(long pan) = 0;
    virtual long __stdcall SetFrequency(unsigned long freq) = 0;
    virtual long __stdcall Stop() = 0;
};
#endif

// A sound file reader (SoundFile.cpp: wave, Ogg Vorbis, MP3; our name).  +0x04 is a
// WAVEFORMATEX (dsound.h is only included by Sound.cpp and SoundFile.cpp).
struct CSoundFile
{
    CSoundFile()
    {
        m_bOpen = false;
        m_nSize = 0;
        memset(&m_wFormatTag, 0, 0x12);     // the WAVEFORMATEX
        m_nDecoded = 0;
        m_nPlayed = 0;
    }
    virtual ~CSoundFile() {}
    virtual bool Open(char *file) = 0;                          // [1]
    virtual void Close() = 0;                                   // [2]
    virtual void SetBuffer(int size) = 0;                       // [3]
    virtual void Decode() = 0;                                  // [4]
    virtual int  Read(void *buf, unsigned int n) = 0;           // [5] buf 0: rewind
    unsigned short m_wFormatTag;    // +0x04
    unsigned short m_nChannels;     // +0x06
    unsigned int m_nSamplesPerSec;  // +0x08
    unsigned int m_nAvgBytesPerSec; // +0x0C
    unsigned short m_nBlockAlign;   // +0x10
    unsigned short m_wBitsPerSample; // +0x12
    unsigned short m_cbSize;        // +0x14
    unsigned int m_nSize;           // +0x18  PCM bytes
    bool  m_bOpen;                  // +0x1C
    unsigned int m_nDecoded;        // +0x20  progress counters of the reader (see GetDecoded/GetPlayed in Mp3Stream.cpp)
    unsigned int m_nPlayed;         // +0x24

    float GetDecoded();             // 0x100015f0
    float GetPlayed();              // 0x10001630
};

struct SoundListEntry;
struct IDirectSound3DBuffer;
struct IKsPropertySet;
struct _DSBUFFERDESC;
// One playable sound: a DirectSound buffer filled from a CSoundFile.  A file of up to 16 seconds
// is decoded whole into the buffer (m_bStreamed true: the name is misleading) and can be shared by
// later sounds of the same file; a longer one streams through a 2-second buffer whose 1-second
// halves are refilled by Rewind as playback crosses them.
struct CSSource
{
    bool  m_bValid;                 // +0x000  buffer created
    bool  m_b3D;                    // +0x001  positioned (DSBCAPS_CTRL3D) sound
    char  _pad02[2];
    IDirectSound3DBuffer *m_p3D;    // +0x004
    IDirectSoundBuffer *m_pBuffer;  // +0x008
    IKsPropertySet *m_pProps;       // +0x00C  EAX buffer properties
    int   m_nSize;                  // +0x010  buffer bytes (the whole file, or two halves when streamed)
    union {
        int m_fmt[4];               // +0x014  (copied as a block by Duplicate)
        struct {
            unsigned int m_nHalf;   // +0x014  half of a streaming buffer
            unsigned int m_nFill;   // +0x018  the half filled last
            unsigned int m_nCurHalf; // +0x01C the half being played
            unsigned int m_nRate;   // +0x020  samples per second
        };
    };
    int   m_nBytesPerSec;           // +0x024  block align * sample rate
    bool  m_bLoop;                  // +0x028
    bool  m_bAtStart;               // +0x029  the buffer holds the file start
    char  _pad2A[2];
    int   m_nEndState;              // +0x02C  end state: 0 reading, 1 data ended, 2 last half queued, 3 stopped
    int   m_nBase;                  // +0x030  stream position of the buffer start
    int   m_nPlayPos;               // +0x034  stream position played
    int   m_nEq;                    // +0x038  equalizer requested (cleared for sounds under 150 ms)
    int   m_nFx;                    // +0x03C  DirectSound effects (DSBCAPS_CTRLFX) requested
    SoundListEntry *m_pEntry;       // +0x040  entry in g_SoundList (global pause)
    CSoundFile *m_pStream;          // +0x044  the reader (closed and freed once a whole file is loaded)
    void *m_pData;                  // +0x048  the sHolderList link of a sound that owns its buffer (shareable)
    char  m_szFile[0x104];          // +0x04C
    bool  m_bStreamed;              // +0x150  true: the WHOLE file is in the buffer (not streamed)
    int   m_nStop;                  // +0x154  1 started, 0 stopped on request
    bool  m_unused_158;             // +0x158 set false by the ctor; nothing reads it (all modules checked)
    char  _pad159[0x178 - 0x159];
    int   m_nFilled;                // +0x178  the buffer has been filled (else Play fills it first)

    CSSource(bool b3D, char *file, bool bList, int fx, int eq, int prefill);   // 0x10005130
    ~CSSource();                                // 0x10004d80
    struct sHolderList *FindLoaded();           // 0x10004530
    bool IsPlaying();                           // 0x10004600
    float GetPlaySize();                        // 0x100045a0
    void Stop();                                // 0x10004630
    void SetPosition(float x, float y, float z);    // 0x10004670
    void SetVelocity(float x, float y, float z);    // 0x100046a0
    void SetRange(float lo, float hi);          // 0x100046d0
    void Rewind(bool all, int restart);         // 0x10004730
    int  Clear();                               // 0x10004970
    bool CreateBuffer(_DSBUFFERDESC *desc, IDirectSoundBuffer *src);   // 0x10004bf0
    bool Duplicate(CSSource *src);              // 0x10004d10
    float GetPlayPos();                         // 0x10004e30
    void Restart(bool loop);                    // 0x10004ed0
    void Play(bool loop);                       // 0x10004fa0
    void SetVolume(float v);                    // 0x10005020
    void SetPitch(float p);                     // 0x10005090
    void Set3D(int off);                        // 0x100050f0
};

// The DirectSound listener (Sound.cpp; our name), owned by the first SMicrophone: the ear of
// the scene; its position/orientation follow the primary microphone, EAX sets the reverb
struct CSListener
{
    struct IDirectSound3DListener *m_pListener; // +0x0
    struct IKsPropertySet *m_pProps;            // +0x4  EAX listener properties
    CSSource *m_pSource;                        // +0x8  the source the listener was queried from

    CSListener();                                               // 0x10005510
    ~CSListener();                                              // 0x10005630
    void SetDistanceFactor(float f);                            // 0x100043b0
    void SetPosition(float x, float y, float z);                // 0x100043d0
    void SetOrientation(float fx, float fy, float fz, float tx, float ty, float tz); // 0x100043f0
    void Commit();                                              // 0x10004420
    int  SetEnvironment(uintptr_t name);                        // 0x10004460  (name: a const char *)
    int  SetEaxProps(void *props);                              // 0x10004430
    void SetVelocity(float *v);                                 // 0x10005830
};
CSListener *CreateListener();                                   // 0x100056b0
void DestroyListener();                                         // 0x100056f0


// Utils.dll (called through its import thunk)
#include "../Utils/UtilsDefs.h"
float GetTimeCompr(E_TimeCompr which);

#endif // SOUND_SOUNDCOMMON_H
