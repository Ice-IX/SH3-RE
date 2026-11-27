// Sound.cpp - the DirectSound layer of Sound.act (__FILE__ .\Sound.cpp; EngAlloc lines 185 and those of CSSource must stay: the //@L markers, re/tools/snd3_pad.py): the device (DirectSound8, primary buffer), the listener (CSListener) and the low-level sound CSSource ("CSSource" in its messages), with the EAX property sets.  The file readers it uses are SoundFile.cpp's. Names other than CSSource are not attested (FITTED).  Many members are STUBs: their bodies follow the original's control flow only roughly (re/docs/sound.md, "Fourth pass").
#ifdef STAB_ENABLED     // (the include only in the fixed build: in the reference build an #include shifts the codegen)
#include "../Stability/Stability.h"
#else
#define STAB_DO(stmt)
#endif
#include <windows.h>
#include <mmsystem.h>
#include <initguid.h>
#include <dsound.h>
#include "SoundList.h"
#include "SSource.h"
#include "../Utils/UtilsMisc.h"
#include "SoundFile.h"

// EAX manager (eax library, never reconstructed): the slots Sound.cpp calls
struct IEaxManager
{
    virtual long __stdcall QueryInterface(const void *iid, void **p) = 0;
    virtual unsigned long __stdcall AddRef() = 0;
    virtual unsigned long __stdcall Release() = 0;
    virtual long __stdcall f3() = 0;
    virtual long __stdcall f4() = 0;
    virtual long __stdcall f5() = 0;
    virtual long __stdcall f6() = 0;
    virtual long __stdcall f7() = 0;
    virtual long __stdcall f8() = 0;
    virtual long __stdcall f9() = 0;
    virtual long __stdcall f10() = 0;
    virtual long __stdcall GetEnvironmentID(const char *name, unsigned long *id) = 0;          // [11]
    virtual long __stdcall GetEnvironmentAttributes(unsigned long id, void *attr) = 0;        // [12]
};

static const GUID DSPROPSETID_EAX_ListenerProperties_ =     // EAX 2.0 listener properties
    { 0x0306a6a8, 0xb224, 0x11d2, { 0x99, 0xe5, 0x00, 0x00, 0xe8, 0xd8, 0xc7, 0x22 } };

// .bss in definition order (explicit zero initialisers; names FITTED)
IDirectSound8 *g_pDS = 0;               // 0x10032538
IDirectSoundBuffer *g_pPrimary = 0;     // 0x1003253c
int g_nDSRef = 0;                       // 0x10032540
bool g_bSoundOK = 0;                    // 0x10032544
HWND g_hWnd = 0;                        // 0x10032548
sHolderList *g_pSourceList = 0;         // 0x1003254c  the loaded (shareable) sources
CSListener *g_pListener = 0;            // 0x10032550
IEaxManager *g_pEaxManager = 0;         // 0x10032554
static HWND s_hFound = 0;               // 0x10032558
SoundList g_SoundList;                  // 0x10032560
static DWORD s_3DModes[2] = { DS3DMODE_DISABLE, DS3DMODE_NORMAL };   // 0x10027040 (.data {2, 0}; P11 fix)
void InitWaveFormat(WAVEFORMATEX *wf, unsigned short channels, unsigned long rate, unsigned short bits);
// EnumThreadWindows callback: takes the first window of the calling thread (the cooperative-level window)
// FUNCTION: SOUND 0x10004340
static BOOL CALLBACK FindWindowProc(HWND hwnd, LPARAM)
{
    s_hFound = hwnd;
    return FALSE;
}

// FUNCTION: SOUND 0x10004350
void InitBufferDesc(DSBUFFERDESC *d, DWORD bytes, DWORD flags, WAVEFORMATEX *fmt, GUID alg)
{
    memset(d, 0, sizeof(DSBUFFERDESC));
    d->dwBufferBytes = bytes;
    d->lpwfxFormat = fmt;
    d->guid3DAlgorithm = alg;
    d->dwSize = sizeof(DSBUFFERDESC);
    d->dwFlags = flags;
}
// The listener setters are DS3D_DEFERRED: nothing changes until Commit()
// FUNCTION: SOUND 0x100043b0
void CSListener::SetDistanceFactor(float f)
{
    if (m_pListener)
        m_pListener->SetRolloffFactor(f, DS3D_DEFERRED);    // (the "distance factor" is DirectSound's rolloff factor)
}

// FUNCTION: SOUND 0x100043d0
void CSListener::SetPosition(float x, float y, float z)
{
    if (m_pListener)
        m_pListener->SetPosition(x, y, z, DS3D_DEFERRED);
}

// FUNCTION: SOUND 0x100043f0
void CSListener::SetOrientation(float fx, float fy, float fz, float tx, float ty, float tz)
{
    if (m_pListener)
        m_pListener->SetOrientation(fx, fy, fz, tx, ty, tz, DS3D_DEFERRED);
}

// FUNCTION: SOUND 0x10004420
void CSListener::Commit()
{
    if (m_pListener)
        m_pListener->CommitDeferredSettings();
}
// Sets all EAX 2.0 listener properties at once (a 0x38-byte EAXLISTENERPROPERTIES block)
// FUNCTION: SOUND 0x10004430
int CSListener::SetEaxProps(void *props)
{
    if (!m_pProps)
        return -1;
    return m_pProps->Set(DSPROPSETID_EAX_ListenerProperties_, 0x80000001, 0, 0, props, 0x38);
}
// Applies a named EAX reverb environment; "name" holds a const char * and is reused for the id
// FUNCTION: SOUND 0x10004460
int CSListener::SetEnvironment(unsigned int name)
{
    char attr[0x38];
    if (!g_pEaxManager || !m_pProps)
        return -1;
    const char *s = (const char *)name;
    if (g_pEaxManager->GetEnvironmentID(s, (unsigned long *)&name)) {
        Trace("EAX: failed to find environment [%s]\n", s);
        return -1;
    }
    if (g_pEaxManager->GetEnvironmentAttributes(name, attr)) {
        Trace("EAX: failed to get attributes [%s]\n", s);
        return -1;
    }
    int r = SetEaxProps(attr);
    if (r < 0) {
        Trace("EAX: failed to apply environment [%s]\n", s);
        return r;
    }
    Trace("EAX: applied environment [%s]\n", s);
    return 0;
}
// Finds a loaded sound of the same file: whole-file sounds are shared (DuplicateSoundBuffer)
// FUNCTION: SOUND 0x10004530
sHolderList *CSSource::FindLoaded()
{
    for (sHolderList *h = g_pSourceList; h; h = (sHolderList *)h->next)
        if (!strcmp(m_szFile, ((CSSource *)h->obj)->m_szFile))
            return h;
    return 0;
}
// Length in seconds (whole-file buffer: its size; streamed: the file's PCM size)
// FUNCTION: SOUND 0x100045a0
float CSSource::GetPlaySize()
{
    if (!m_bValid)
        return 0.0f;
    if (m_bStreamed)
        return (float)(unsigned int)m_nSize / (float)(unsigned int)m_nBytesPerSec;
    return (float)(unsigned int)m_pStream->m_nSize / (float)(unsigned int)m_nBytesPerSec;
}

// STUB: SOUND 0x10004600
bool CSSource::IsPlaying()
{
    DWORD status;
    if (!m_bValid || !m_pBuffer)
        return false;
    m_pBuffer->GetStatus(&status);
    return (status & DSBSTATUS_PLAYING) != 0;
}
// m_nStop 0 = stopped on request (a started sound that stopped by itself has ended: GetPlayPos)
// FUNCTION: SOUND 0x10004630
void CSSource::Stop()
{
    IDirectSoundBuffer *b = m_pBuffer;
    m_nStop = 0;
    if (b)
        b->Stop();
    if (g_SoundList.m_bDisabled)
        g_SoundList.Reset(m_pEntry);    // P11 fix: the original calls 0x10006b70 (Reset: not playing), not Pause
}

// FUNCTION: SOUND 0x10004670
void CSSource::SetPosition(float x, float y, float z)
{
    if (m_p3D)
        m_p3D->SetPosition(x, y, z, DS3D_DEFERRED);
}

// FUNCTION: SOUND 0x100046a0
void CSSource::SetVelocity(float x, float y, float z)
{
    if (m_p3D)
        m_p3D->SetVelocity(x, y, z, DS3D_DEFERRED);
}

// FUNCTION: SOUND 0x100046d0
void CSSource::SetRange(float lo, float hi)
{
    if (lo >= hi || lo < 0 || hi < 0 || !m_p3D)   // the original's compare forms: NaN ranges pass
        return;
    m_p3D->SetMinDistance(lo, DS3D_DEFERRED);
    m_p3D->SetMaxDistance(hi, DS3D_DEFERRED);
}
// Streaming refill: the 2-second buffer is two 1-second halves; when play enters a half, the other is refilled.  all: fill the whole buffer from the start
// FUNCTION: SOUND 0x10004730
void CSSource::Rewind(bool all, int restart)
{
    DWORD play, write;
    m_n178 = 1;
    if (m_bStreamed && !all)
        return;
    if (!m_bValid || m_n2C == 3 || !m_pBuffer)
        return;
    if (!all)
        m_pStream->Decode();
    play = 0;
    write = 0;
    m_pBuffer->GetCurrentPosition(&play, &write);
    DWORD fill = play < m_nHalf ? m_nHalf : 0;
    DWORD cur = play < m_nHalf ? m_nHalf : 0;
    DWORD size = m_nHalf;
    if (cur != m_nCurHalf) {
        if (cur)
            m_nBase += m_nSize;
        m_nCurHalf = cur;
    }
    if (!all && (fill == m_nFill || fill != cur)) {
        m_nPlayPos = m_nBase + play;
        return;
    }
    m_nFill = fill;
    if (all) {
        size = m_nSize;
        fill = 0;
        if (restart)
            m_pStream->Read(0, 0);
        m_b29 = true;
        m_nBase = 0;
    } else {
        m_b29 = false;
        if (m_n2C == 2) {
            Stop();
            m_n2C = 3;
            m_nPlayPos = m_pStream->m_nSize;
            return;
        }
        if (m_n2C == 1)
            m_n2C = 2;
    }
    if (m_n2C != 3)
        m_nPlayPos = m_nBase + play;
    void *p = 0;
    DWORD n = 0;
    HRESULT hr = m_pBuffer->Lock(fill, size, &p, &n, 0, 0, 0);
    if (hr == DSERR_BUFFERLOST) {
        m_pBuffer->Restore();
        hr = m_pBuffer->Lock(fill, size, &p, &n, 0, 0, 0);
    }
    if (hr < 0)
        return;
    DWORD got = m_n2C == 0 ? m_pStream->Read(p, n) : 0;
    if (got < n) {
        if (m_bLoop) {
            m_pStream->Read(0, 0);
            m_pStream->Read((char *)p + got, n - got);
        } else {
            memset((char *)p + got, m_pStream->m_wBitsPerSample == 8 ? 0x80 : 0, n - got);
            if (m_n2C == 0)
                m_n2C = 1;
        }
    }
    m_pBuffer->Unlock(p, n, 0, 0);
}
// Fills the buffer with silence (0x80 for 8-bit samples)
// STUB: SOUND 0x10004970
int CSSource::Clear()
{
    void *p;
    DWORD n;
    HRESULT hr = m_pBuffer->Lock(0, m_nSize, &p, &n, 0, 0, 0);
    if (hr == DSERR_BUFFERLOST) {
        m_pBuffer->Restore();
        hr = m_pBuffer->Lock(0, m_nSize, &p, &n, 0, 0, 0);
    }
    if (hr < 0)
        return hr;
    if (n != (DWORD)m_nSize)
        return -1;
    memset(p, m_pStream->m_wBitsPerSample == 8 ? 0x80 : 0, n);
    m_pBuffer->Unlock(p, n, 0, 0);
    return 0;
}

// FUNCTION: SOUND 0x10004a30
void SafeRelease(IUnknown **p)
{
    if (*p) {
        (*p)->Release();
        *p = 0;
    }
}

// FUNCTION: SOUND 0x10004a50
float Clamp(float lo, float hi, float v)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}
// Reference-counted DirectSound start: device, priority level, primary buffer 44.1 kHz 16-bit stereo
// FUNCTION: SOUND 0x10004a80
void SoundSystemInit()
{
    g_nDSRef++;
    if (g_bSoundOK)
        return;
    CoInitialize(0);
    if (DirectSoundCreate8(0, &g_pDS, 0) < 0)
        return;
    s_hFound = 0;
    EnumThreadWindows(GetCurrentThreadId(), FindWindowProc, 0);
    g_hWnd = s_hFound;
    if (g_pDS->SetCooperativeLevel(g_hWnd, DSSCL_PRIORITY) < 0) {
        SafeRelease((IUnknown **)&g_pDS);
        return;
    }
    DSBUFFERDESC d;
    g_bSoundOK = true;
    InitBufferDesc(&d, 0, DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D, 0, GUID_NULL);
    if (g_pDS->CreateSoundBuffer(&d, &g_pPrimary, 0) >= 0) {
        WAVEFORMATEX wf;
        InitWaveFormat(&wf, 2, 44100, 16);
        g_pPrimary->SetFormat(&wf);
    }
}

// FUNCTION: SOUND 0x10004ba0
void SoundSystemClean()
{
    if (--g_nDSRef)
        return;
    SafeRelease((IUnknown **)&g_pPrimary);
    SafeRelease((IUnknown **)&g_pDS);
    g_bSoundOK = false;
    CoUninitialize();
}
// Creates (desc) or duplicates (src) the DirectSound buffer, plus the 3D interface and EAX support check
// FUNCTION: SOUND 0x10004bf0
bool CSSource::CreateBuffer(_DSBUFFERDESC *desc, IDirectSoundBuffer *src)
{
    bool ok = false;
    IDirectSoundBuffer *b = 0;
    m_pBuffer = 0;
    m_p3D = 0;
    m_pProps = 0;
    HRESULT hr = desc ? g_pDS->CreateSoundBuffer(desc, &b, 0) : g_pDS->DuplicateSoundBuffer(src, &b);
    if (hr < 0 || b->QueryInterface(IID_IDirectSoundBuffer8, (void **)&m_pBuffer) < 0)
        return ok;
    if (m_b3D) {
        if (m_pBuffer->QueryInterface(IID_IDirectSound3DBuffer, (void **)&m_p3D) < 0) {
            if (m_pBuffer) {
                m_pBuffer->Release();
                m_pBuffer = 0;
            }
            if (b)
                b->Release();
            return ok;
        }
        if (!m_pProps && m_p3D->QueryInterface(IID_IKsPropertySet, (void **)&m_pProps) >= 0) {
            ULONG support = 0;
            if (m_pProps->QuerySupport(DSPROPSETID_EAX_ListenerProperties_, 1, &support) < 0
                || (support & 3) != 3)
                SafeRelease((IUnknown **)&m_pProps);
        }
    }
    ok = true;
    if (b)
        b->Release();
    return ok;
}
// Shares the buffer of an already loaded whole-file sound (streamed sounds cannot be shared)
// FUNCTION: SOUND 0x10004d10
bool CSSource::Duplicate(CSSource *src)
{
    if (!src->m_bStreamed)
        return false;
    m_nSize = src->m_nSize;
    memcpy(m_fmt, src->m_fmt, sizeof(m_fmt));
    m_nBytesPerSec = src->m_nBytesPerSec;
    m_bStreamed = src->m_bStreamed;
    if (!CreateBuffer(0, src->m_pBuffer))
        return false;
    m_bValid = true;
    return true;
}

// STUB: SOUND 0x10004d80
CSSource::~CSSource()
{
    g_SoundList.Remove(m_pEntry);
    m_pEntry = 0;
    if (!m_bValid)
        return;
    Stop();
    SafeRelease((IUnknown **)&m_pProps);
    SafeRelease((IUnknown **)&m_p3D);
    SafeRelease((IUnknown **)&m_pBuffer);
    if (m_pStream) {
        m_pStream->Close();
        delete m_pStream;
        m_pStream = 0;
    }
    if (m_pData)
        delete (CSoundFile *)m_pData;
    SoundSystemClean();
}
// Play position in seconds
// FUNCTION: SOUND 0x10004e30
float CSSource::GetPlayPos()
{
    if (!m_bValid || !m_pBuffer)
        return 0.0f;
    if (!m_bStreamed)
        return (float)m_nPlayPos / (float)(unsigned int)m_nBytesPerSec;
    if (m_nStop && !IsPlaying())
        return GetPlaySize();
    DWORD pos = 0;
    if (m_pBuffer->GetCurrentPosition(&pos, 0) < 0) {
        Trace("CSSource: GetPlayPos(): Failed while retrieving the current position.");
        return 0.0f;
    }
    return (float)pos / (float)(unsigned int)m_nBytesPerSec;
}
// Play from the beginning (a streamed sound refills its buffer from the file start first)
// FUNCTION: SOUND 0x10004ed0
void CSSource::Restart(bool loop)
{
    if (!m_bValid || !m_pBuffer)
        return;
    m_bLoop = loop;
    m_n2C = 0;
    m_nStop = 0;
    m_pBuffer->Stop();
    if (g_SoundList.m_bDisabled)
        g_SoundList.Reset(m_pEntry);
    m_nStop = 1;
    m_pBuffer->SetCurrentPosition(0);
    bool looping = true;
    if (!m_bLoop && m_bStreamed)
        looping = false;
    else if (!m_b29)
        Rewind(true, m_n178);
    m_pBuffer->Play(0, 0, looping);
    if (g_SoundList.m_bDisabled)
        g_SoundList.Pause(m_pEntry);
}
// Play from the current position; the DirectSound buffer always loops when streamed (the refill feeds it)
// FUNCTION: SOUND 0x10004fa0
void CSSource::Play(bool loop)
{
    if (!m_bValid || !m_pBuffer)
        return;
    if (!m_n178)
        Rewind(true, 0);
    m_bLoop = loop;
    bool looping = loop || !m_bStreamed;


    m_nStop = 1;
    m_pBuffer->Play(0, 0, looping ? DSBPLAY_LOOPING : 0);
    if (g_SoundList.m_bDisabled)
        g_SoundList.Pause(m_pEntry);
}
// v in percent 0..100 -> DirectSound attenuation, linear in dB: -10000 (-100 dB) .. -600 (-6 dB)
// FUNCTION: SOUND 0x10005020
void CSSource::SetVolume(float v)
{
    if (m_pBuffer)
    {
        float f = (v < 0.0f ? 0.0f : v > 100.0f ? 100.0f : v) * 0.01f;
        m_pBuffer->SetVolume((long)(f * 9400.0f - 10000.0f));
    }
}
// Pitch factor: playback frequency = sample rate * p, clamped to 100..200000 Hz
// FUNCTION: SOUND 0x10005090
void CSSource::SetPitch(float p)
{
    if (m_pBuffer) {
        int f = (int)(m_nRate * p + 0.5f);
        if (f < 100)
            f = 100;
        else if (f > 200000)
            f = 200000;
        m_pBuffer->SetFrequency(f);
    }
}
// 3D mode 0 = normal (world position), 1 = head-relative
// FUNCTION: SOUND 0x100050f0
void CSSource::Set3D(int mode)
{
    if (m_p3D) {
        if (mode < 0)
            mode = 0;
        else if (mode > 1)
            mode = 1;
        m_p3D->SetMode(s_3DModes[mode], 0);
    }
}
// Opens a sound file (reader by extension: .ogg, .mp3, else wave) and creates its DirectSound buffer: a file of up to 16 seconds is held whole (and shared by later sounds of the same file); longer files stream through a 2-second buffer.  Note: m_bStreamed is true for the WHOLE-file case (name kept from the first pass)
// FUNCTION: SOUND 0x10005130
CSSource::CSSource(bool b3D, char *file, bool bList, int fx, int eq, int prefill)
{
    m_pEntry = 0;
    m_nEq = eq;
    m_nFx = fx;
    m_nStop = 0;
    m_n178 = 0;
    SoundSystemInit();
    m_b3D = b3D;
    m_pData = 0;
    m_pBuffer = 0;
    m_p3D = 0;
    m_pProps = 0;
    m_b158 = false;
    m_bValid = false;
    m_bStreamed = false;
    m_bLoop = false;
    m_b29 = true;
    m_n2C = 0;
    m_nBase = 0;
    m_nPlayPos = 0;
    strcpy(m_szFile, file ? file : "");
    memset(&m_nSize, 0, 0x18);
    m_pStream = 0;
    if (!file || !g_bSoundOK) {
        m_n178 = 1;
        return;
    }
    sHolderList *h = FindLoaded();
    if (h && Duplicate((CSSource *)h->obj)) {
        m_n178 = 1;
        m_pEntry = g_SoundList.Add(this, bList);
        return;
    }
    char *ext = strrchr(m_szFile, '.');
    if (ext) {
#line 321 // LAYOUT (snd3_pad)
        if (!_stricmp(ext, ".ogg"))
            m_pStream = new(__FILE__, __LINE__) COggFile; //@L322

        else if (!_stricmp(ext, ".mp3"))
            m_pStream = new(__FILE__, __LINE__) CMp3File(2); //@L325
        else
            m_pStream = new(__FILE__, __LINE__) CWaveFile; //@L327
    } else
        m_pStream = new(__FILE__, __LINE__) CWaveFile; //@L329
    if (!m_pStream || !m_pStream->Open(m_szFile)) {
        Trace("SND: ERROR: Can't open '%s'\n", m_szFile);
        delete m_pStream;
        m_pStream = 0;
        m_n178 = 1;
        return;
    }
    CSoundFile *s = m_pStream;
    m_nRate = s->m_nSamplesPerSec;
    m_nBytesPerSec = s->m_nBlockAlign * m_nRate;
    m_nSize = m_nBytesPerSec << 4;
    if (s->m_nSize <= (unsigned int)m_nSize) {
        m_bStreamed = true;
        m_nSize = s->m_nSize;
        prefill = 1;
        if (eq && (unsigned int)(m_nBytesPerSec * 150) / 1000 > (unsigned int)m_nSize) {
            Trace("'%s' size is %d! TOO SMALL. Cannot use equalizer.", m_szFile, m_nSize);
            m_nEq = 0;
            m_nFx = 0;
            fx = 0;
        }
    } else {
        m_nSize = m_nBytesPerSec * 2;
        m_nHalf = (unsigned int)m_nSize >> 1;
        s->SetBuffer(m_nHalf);
    }
    m_pEntry = g_SoundList.Add(this, bList);
    DWORD flags = fx ? DSBCAPS_CTRLFX | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GETCURRENTPOSITION2 // P11: the original's (0x100A0 / 0x102A0, | 0x60010 or 0x48)
                     : DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY | DSBCAPS_GETCURRENTPOSITION2;
    if (m_b3D)
        flags |= DSBCAPS_CTRL3D | DSBCAPS_MUTE3DATMAXDISTANCE | DSBCAPS_LOCDEFER;
    else
        flags |= DSBCAPS_LOCSOFTWARE | DSBCAPS_CTRLPAN;
    DSBUFFERDESC d;
    InitBufferDesc(&d, m_nSize, flags, (WAVEFORMATEX *)&m_pStream->m_wFormatTag, b3D ? DS3DALG_DEFAULT : GUID_NULL);
    if (!CreateBuffer(&d, 0)) {
        Trace("SND: ERROR: CreateSoundBuffer failed [%s]\n", m_szFile);
        g_SoundList.Remove(m_pEntry); STAB_DO(m_pEntry = 0)     // KRN-40: ~CSSource removed the freed entry again
        m_pStream->Close();
        delete m_pStream;
        m_pStream = 0;
        m_n178 = 1;
        return;
    }























    if (!h)
        m_pData = new(__FILE__, __LINE__) sHolderList((sAutoList **)&g_pSourceList, this); //@L398
    m_bValid = true;
    m_nFill = 0;
    m_nCurHalf = 0;
    if (prefill)
        Rewind(true, 1);
    else {
        m_n178 = 0;
        Clear();
    }
    if (m_bStreamed) {
        m_pStream->Close();
        delete m_pStream;
        m_pStream = 0;
    }
}
// The listener: the primary buffer's 3D listener; the EAX property set comes from a small 3D dummy buffer (22 kHz mono)
// FUNCTION: SOUND 0x10005510
CSListener::CSListener()
{
    SoundSystemInit();
    m_pListener = 0;
    m_pProps = 0;
    g_pPrimary->QueryInterface(IID_IDirectSound3DListener, (void **)&m_pListener);
#line 159 // LAYOUT (snd3_pad)
    m_pSource = new(__FILE__, __LINE__) CSSource(false, 0, true, 0, 0, 1); //@L159
    if (m_pSource) {
        WAVEFORMATEX wf;
        InitWaveFormat(&wf, 1, 22050, 16);
        DSBUFFERDESC d;
        InitBufferDesc(&d, 32000, DSBCAPS_CTRL3D | DSBCAPS_LOCHARDWARE, &wf, GUID_NULL);
        m_pSource->m_b3D = true;
        m_pSource->CreateBuffer(&d, 0);
        m_pSource->m_bValid = true;
        m_pProps = m_pSource->m_pProps;
    }
}

// FUNCTION: SOUND 0x10005630
CSListener::~CSListener()
{
    if (m_pSource) {
        delete m_pSource;
    }
    SafeRelease((IUnknown **)&m_pListener);
    SoundSystemClean();
}

// FUNCTION: SOUND 0x100056b0
CSListener *CreateListener()
{
#line 184 // LAYOUT (snd3_pad)
    if (!g_pListener)
        g_pListener = new(__FILE__, __LINE__) CSListener; //@L185
    return g_pListener;
}

// FUNCTION: SOUND 0x100056f0
void DestroyListener()
{
    if (g_pListener)
        delete g_pListener;
    g_pListener = 0;
}

// (0x10005830 is an empty function ICF-folded with CWaveFile::SetBuffer; not annotated here)
void CSListener::SetVelocity(float *)
{
}
// FUNCTION: SOUND 0x1001df90
//   atexit thunk ($E4)
