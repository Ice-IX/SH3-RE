// SoundFile.cpp - the sound file readers of Sound.act (__FILE__ .\SoundFile.cpp; EngAlloc lines
// 56, 263, 277, 313, 447 and 453 must stay: the //@L markers, re/tools/snd3_pad.py): the memory
// file cache (MemoryFileCache, exported through SoundMgr::GetFileCache), the wave reader (the
// DirectX SDK sample's wave functions, linked after the game TUs), the Ogg Vorbis reader
// (vorbisfile, the VC6-built library blob) and the MP3 reader (Mp3Stream.cpp's frame reader +
// mpglib).  Class names other than MemoryFileCache are FITTED (SoundFile.h); re/docs/sound.md.
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#include "SoundMgr.h"
#include "SSource.h"
#include "SoundFile.h"

// ---- the sound system callback (Sound.cpp's SoundMgr messages) ----
struct ISoundCallback { virtual void f0() = 0; virtual void f1() = 0; virtual void f2() = 0; virtual void Notify(unsigned int, unsigned int, int) = 0; };
static ISoundCallback *s_pCallback = 0;     // 0x100325ac
static unsigned int s_nCallbackCtx = 0;     // 0x100325b0
// SoundMgr message 0: installs a callback that is told how many bytes each file read loaded (a loading-progress hook, apparently)
// FUNCTION: SOUND 0x10005720
void SoundSystemMessage(unsigned int p1, unsigned int p2)
{
    s_pCallback = (ISoundCallback *)p1;
    s_nCallbackCtx = p2;
}

// FUNCTION: SOUND 0x10005740
void SoundSystemNotify(unsigned int p)
{
    if (s_pCallback)
        s_pCallback->Notify(s_nCallbackCtx, p, 0);
}
// A PCM WAVEFORMATEX (channels, rate in Hz, bits per sample)
// FUNCTION: SOUND 0x10005760
void InitWaveFormat(WAVEFORMATEX *wf, unsigned short channels, unsigned long rate, unsigned short bits)
{
    memset(wf, 0, sizeof(WAVEFORMATEX));
    wf->cbSize = 0;
    wf->wBitsPerSample = bits;
    wf->nSamplesPerSec = rate;
    wf->wFormatTag = WAVE_FORMAT_PCM;
    wf->nChannels = channels;
    wf->nBlockAlign = (bits >> 3) * channels;
    wf->nAvgBytesPerSec = wf->nBlockAlign * rate;
}

// The vorbisfile callbacks on a memory file (.data 0x10027048)
static size_t OggRead(void *ptr, size_t size, size_t nmemb, void *ds);
static int OggSeek(void *ds, __int64 offset, int whence);
static int OggClose(void *);
static long OggTell(void *ds);
static ov_callbacks s_OggCallbacks = { OggRead, OggSeek, OggClose, OggTell };

MemoryFileCache g_FileCache;        // 0x10027058
// Index of a cached file by name (case-insensitive), -1 if not cached
// FUNCTION: SOUND 0x100057b0
int MemoryFileCache::Find(char *name)
{
    for (int i = 0; i < m_nFiles; i++)
        if (!_strcmpi(name, m_files[i].name))
            return i;
    return -1;
}

// ---- the wave reader ----
// FUNCTION: SOUND 0x10005800
CWaveFile::CWaveFile()
{
    m_pwfx = 0;
}
// Only uncompressed PCM wave files are accepted
// FUNCTION: SOUND 0x10005840
bool CWaveFile::Open(char *file)
{
    m_bOpen = false;
    m_nSize = 0;
    if (WaveOpenFile(file, &m_hmmio, &m_pwfx, &m_ckRiff) == 0) {
        *(WAVEFORMATEX *)&m_wFormatTag = *m_pwfx;
        if (m_wFormatTag == WAVE_FORMAT_PCM && WaveStartDataRead(&m_hmmio, &m_ck, &m_ckRiff) == 0) {
            m_nSize = m_ck.cksize;
            m_bOpen = true;
            return true;
        }
        WaveCloseReadFile(&m_hmmio, &m_pwfx);
    }
    return false;
}

// FUNCTION: SOUND 0x100058d0
void CWaveFile::Close()
{
    if (m_bOpen)
        WaveCloseReadFile(&m_hmmio, &m_pwfx);
    m_bOpen = false;
    m_nSize = 0;
}
// Reads n bytes of PCM; buf 0 rewinds to the start of the data chunk.  Returns the bytes read or -1
// FUNCTION: SOUND 0x10005900
int CWaveFile::Read(void *buf, unsigned int n)
{
    if (!m_bOpen)
        return -1;
    if (!buf) {
        WaveStartDataRead(&m_hmmio, &m_ck, &m_ckRiff);
        return 0;
    }
    UINT got = 0;
    if (WaveReadFile(m_hmmio, n, (BYTE *)buf, &m_ck, &got))
        return -1;
    if (got > 0)
        SoundSystemNotify(got);
    return got;
}

// ---- the Ogg Vorbis reader ----
// FUNCTION: SOUND 0x10005980
static int OggClose(void *)
{
    return 0;
}

// FUNCTION: SOUND 0x10005990
static long OggTell(void *ds)
{
    if (ds)
        return ((MemoryData *)ds)->pos;
    return 0;
}

// FUNCTION: SOUND 0x100059a0
COggFile::COggFile()
{
    m_pBuf = 0;
    m_mem.data = 0;
    m_nBufSize = 0;
    m_mem.size = 0;
    m_nBufUsed = 0;
    m_mem.pos = 0;
    m_bEnd = true;
}
// Decodes up to four 4 KB blocks of 16-bit signed little-endian PCM into the buffer (stops at a stream change)
// FUNCTION: SOUND 0x10005a00
void COggFile::Decode()
{
    int bs;
    for (int i = 0; i < 4; i++) {
        if (m_bEnd || !m_pBuf || m_nBufUsed > m_nBufSize - 0x1000)
            return;
        long n = ov_read(&m_vf, m_pBuf + m_nBufUsed, 0x1000, 0, 2, 1, &bs);
        if (n > 0 && bs == 0)
            m_nBufUsed += n;
        else
            m_bEnd = true;
    }
}
// Copies n bytes of PCM out of the decode buffer, decoding as needed; buf 0: seek to raw position n
// FUNCTION: SOUND 0x10005a80
int COggFile::Read(void *buf, unsigned int n)
{
    if (!m_pBuf)
        SetBuffer(0x2000);
    if (!m_bOpen || !m_pBuf)
        return -1;
    if (!buf) {
        ov_raw_seek(&m_vf, (int)n);
        m_nBufUsed = 0;
        m_bEnd = false;
        return 0;
    }
    int got = 0;
    do {
        Decode();
        int k = 0;
        if (m_bEnd || m_nBufUsed > m_nBufSize - 0x1000)
            k = m_nBufUsed;
        if ((int)n <= m_nBufUsed + got)
            k = n - got;
        if (k > 0) {
            memcpy((char *)buf + got, m_pBuf, k);
            m_nBufUsed -= k;
            got += k;
            if (m_nBufUsed > 0)
                memmove(m_pBuf, m_pBuf + k, m_nBufUsed);
        }
    } while (!m_bEnd && got != (int)n);
    return got;
}

// ---- the MP3 reader ----
// FUNCTION: SOUND 0x10005ba0
void CMp3File::FreeBuffers()
{
    if (m_pPcm) {
        EngFree(m_pPcm);
        m_pPcm = 0;
    }
    for (int i = 0; i < MP3_BUFFERS; i++) {
        if (m_pBufs[i]) {
            EngFree(m_pBufs[i]);
            m_pBufs[i] = 0;
        }
        m_nBufSize[i] = 0;
        m_nFill[i] = 0;
    }
    m_nReadBuf = 0;
    m_nWriteBuf = 0;
}

// FUNCTION: SOUND 0x10005c10
void CMp3File::Close()
{
    m_stream.Close();
    m_bOpen = false;
    FreeBuffers();
    m_bEnd = 0;
    m_nTotal = 0;
}
// Allocates the ring of PCM buffers (each size + one frame of 0xC00 samples) and the float frame buffer
// FUNCTION: SOUND 0x10005c40
void CMp3File::SetBuffer(int size)
{
    FreeBuffers();

































































































































































































































    m_pPcm = (float *)EngAlloc(0xc00 * sizeof(float), __FILE__, __LINE__); //@L447
    m_nDecoded = 0;
    m_nPlayed = 0;
    for (int i = 0; i < m_nBuffers; i++) {
        int n = size + 0xc00;

        m_pBufs[i] = (short *)EngAlloc(n * sizeof(short), __FILE__, __LINE__); //@L453
        m_nBufSize[i] = n;
        m_nFill[i] = 0;
        m_nDecoded += n;
    }
    m_nWriteBuf = 0;
    m_nReadBuf = 0;
}
// Decodes up to 5 frames into the ring (float samples * 32767, saturated to 16 bits); stops when the ring is full
// FUNCTION: SOUND 0x10005d00
void CMp3File::Decode()
{
    unsigned char *frame;
    int samples, size, done;
    if (!m_bOpen || m_bEnd || !m_pBufs[m_nWriteBuf])
        return;
    for (int i = 0; i < 5; i++) {
        if (m_nFill[m_nWriteBuf] + 0xc00 > m_nBufSize[m_nWriteBuf]) {
            int next = (m_nWriteBuf + 1) % m_nBuffers;
            if (next == m_nReadBuf)
                return;
            m_nWriteBuf = (short)next;
        }
        if (m_stream.NextFrame(&frame, &samples, &size, m_hdr, 1)
            || m_mp.DecodeMP3(frame, size, m_pPcm, 0xc00, &done)) {
            m_bEnd = 1;
            return;
        }
        short *out = m_pBufs[m_nWriteBuf] + m_nFill[m_nWriteBuf];
        for (int j = 0; j < done; j++) {
            int v = (int)(m_pPcm[j] * 32767.0f);
            if (v > 0x7fff)
                out[j] = 0x7fff;
            else if (v < -0x8000)
                out[j] = -0x8000;
            else
                out[j] = (short)v;
        }
        m_nFill[m_nWriteBuf] += done;
        m_nPlayed += done;
    }
}
// Reads n bytes from the ring (buf 0: back to the file start).  The total length is unknown until the end: m_nSize stays an estimate of at least 17 seconds, so an MP3 always streams (CSSource holds files up to 16 s whole)
// FUNCTION: SOUND 0x10005e90
int CMp3File::Read(void *buf, unsigned int n)
{
    if (!m_bOpen)
        return 0;
    if (!buf) {
        fseek(m_stream.m_pFile, 0, SEEK_SET);
        m_stream.m_nRead = 0;
        m_stream.m_nPos = 0;
        m_stream.m_nLen = 0;
        m_bEnd = 0;
        m_nPlayed = 0;
        for (int i = 0; i < MP3_BUFFERS; i++)
            m_nFill[i] = 0;
        m_nTotal = 0;
        return 0;
    }
    if (!m_pBufs[m_nReadBuf])
        return 0;
    int got = 0;
    int samples = n >> 1;
    while (samples) {
        int k = m_nFill[m_nReadBuf];
        if (samples < k)
            k = samples;
        got += k * 2;
        memcpy(buf, m_pBufs[m_nReadBuf], k * 2);
        m_stream.m_nRead += k * 2;
        buf = (char *)buf + k * 2;
        memmove(m_pBufs[m_nReadBuf], m_pBufs[m_nReadBuf] + k, (m_nFill[m_nReadBuf] - k) * 2);
        m_nFill[m_nReadBuf] -= k;
        m_nPlayed -= k;
        samples -= k;
        if (!m_nFill[m_nReadBuf] && m_nReadBuf != m_nWriteBuf)
            m_nReadBuf = (short)((m_nReadBuf + 1) % m_nBuffers);
        if (samples && !m_nPlayed)
            Decode();
        if (!m_nFill[m_nReadBuf] && m_bEnd) {
            m_nTotal += got;
            return got;
        }
    }
    m_nTotal += got;
    if (m_bEnd) {
        m_nSize = m_nTotal;
        for (int i = 0; i < m_nBuffers; i++)
            m_nSize += m_nFill[i] * 2;
    } else {
        unsigned int est = m_nAvgBytesPerSec * 17;
        if (m_nTotal + m_nAvgBytesPerSec > est)
            est = m_nTotal + m_nAvgBytesPerSec;
        m_nSize = est;
    }
    return got;
}
// Reads a whole file into the cache (load) or drops it (own: free its data); at most 64 files
// FUNCTION: SOUND 0x100060d0
bool MemoryFileCache::Load(char *file, bool load, bool own)
{
    int i = Find(file);
    if (load) {
        if (i >= 0)
            return true;
        if (m_nFiles >= 64)
            return false;
        MemoryFile *f = &m_files[m_nFiles];
        memset(f, 0, sizeof(MemoryFile));
        FILE *fp = fopen(file, "rb");
        if (fp) {
            fseek(fp, 0, SEEK_END);
            f->size = ftell(fp);
#line 56 // LAYOUT (snd3_pad)
            f->data = (char *)EngAlloc(f->size, __FILE__, __LINE__); //@L56
            if (f->data) {
                fseek(fp, 0, SEEK_SET);
                if (fread(f->data, 1, f->size, fp) != (size_t)f->size) {
                    EngFree(f->data);
                    f->data = 0;
                } else {
                    f->own = own;
                    strncpy(f->name, file, 0xff)[0xff] = 0;
                    m_nFiles++;
                }
            }
            fclose(fp);
        }
        return f->data != 0;
    }
    if (i < 0)
        return false;
    if (own)
        EngFree(m_files[i].data);
    if (i != --m_nFiles)
        m_files[i] = m_files[m_nFiles];
    return true;
}
// Takes over an already loaded memory file (the caller's copy is cleared)
// FUNCTION: SOUND 0x10006240
bool MemoryFileCache::Add(MemoryFile *f)
{
    if (Find(f->name) < 0) {
        if (m_nFiles >= 64)
            return false;
        m_files[m_nFiles++] = *f;
        memset(f, 0, sizeof(MemoryFile));
    }
    return true;
}

// FUNCTION: SOUND 0x10006290
MemoryFile *MemoryFileCache::Get(char *name)
{
    int i = Find(name);
    if (i < 0)
        return 0;
    return &m_files[i];
}

// FUNCTION: SOUND 0x100062c0
MemoryFileCache::~MemoryFileCache()
{
    for (int i = 0; i < m_nFiles; i++)
        EngFree(m_files[i].data);
}
// vorbisfile callbacks: fread/fseek semantics on a MemoryData
// FUNCTION: SOUND 0x10006320
static size_t OggRead(void *ptr, size_t size, size_t nmemb, void *ds)
{
    MemoryData *f = (MemoryData *)ds;
    if (!f || !ptr || !f->data)
        return 0;
    int n = (unsigned int)(f->size - f->pos) / size;
    if (n < 0)
        return 0;
    if (n > (int)nmemb)
        n = nmemb;
    if (n > 0) {
        memcpy(ptr, f->data + f->pos, n * size);
        f->pos += n * size;
    }
    return n;
}

// FUNCTION: SOUND 0x100063a0
static int OggSeek(void *ds, __int64 offset, int whence)
{
    MemoryData *f = (MemoryData *)ds;
    if (!f)
        return 0;
    switch (whence) {
    case SEEK_CUR:
        f->pos += (int)offset;
        break;
    case SEEK_END:
        f->pos = f->size + (int)offset;
        break;
    default:
        f->pos = (int)offset;
        break;
    }
    int pos = f->pos, size = f->size; if (pos < 0)  // (one line: the EngAlloc __LINE__s below stay)
        f->pos = 0;
    else
        f->pos = pos > size ? size : pos;
    return 0;
}
// The compressed file is held in memory: taken from the cache (taken over if the cache owns it, else copied) or read from disk; output is always 16-bit
// FUNCTION: SOUND 0x100063f0
bool COggFile::Open(char *file)
{
    m_bOpen = false;
    m_nSize = 0;
    m_bEnd = true;
    MemoryFile *f = g_FileCache.Get(file);
    if (f) {
        m_mem.size = f->size;
        m_mem.pos = 0;
        if (f->own) {
            m_mem.data = f->data;
            g_FileCache.Load(file, false, false);
        } else {


































































































            m_mem.data = (char *)EngAlloc(m_mem.size, __FILE__, __LINE__); //@L263
            if (!m_mem.data)
                return false;
            memcpy(m_mem.data, f->data, m_mem.size);
        }
        if (ov_open_callbacks(&m_mem, &m_vf, 0, 0, s_OggCallbacks) >= 0)
            m_bOpen = true;
    } else {
        m_mem.data = 0;
        m_mem.size = 0;
        m_mem.pos = 0;
        FILE *fp = fopen(file, "rb");
        if (fp) {
            fseek(fp, 0, SEEK_END);
            m_mem.size = ftell(fp);
#line 277 // LAYOUT (snd3_pad)
            m_mem.data = (char *)EngAlloc(m_mem.size, __FILE__, __LINE__); //@L277
            if (m_mem.data) {
                fseek(fp, 0, SEEK_SET);
                if (fread(m_mem.data, 1, m_mem.size, fp) == (size_t)m_mem.size
                    && ov_open_callbacks(&m_mem, &m_vf, 0, 0, s_OggCallbacks) >= 0)
                    m_bOpen = true;
            }
            fclose(fp);
            if (m_mem.size)
                SoundSystemNotify(m_mem.size);
        }
    }
    if (!m_bOpen) {
        EngFree(m_mem.data);
        m_mem.data = 0;
        return false;
    }
    m_bEnd = false;
    vorbis_info *vi = ov_info(&m_vf, -1);
    InitWaveFormat((WAVEFORMATEX *)&m_wFormatTag, (unsigned short)vi->channels, vi->rate, 16);
    m_nSize = (unsigned int)ov_pcm_total(&m_vf, -1) * m_nBlockAlign;
    return true;
}

// FUNCTION: SOUND 0x100066b0
void COggFile::Close()
{
    if (m_bOpen)
        ov_clear(&m_vf);
    EngFree(m_pBuf);
    m_bOpen = false;
    m_nSize = 0;
    m_bEnd = true;
    EngFree(m_mem.data);
}

// FUNCTION: SOUND 0x10006700
void COggFile::SetBuffer(int size)
{
    EngFree(m_pBuf);
    m_nBufSize = size + 0x1000;
#line 313 // LAYOUT (snd3_pad)
    m_pBuf = (char *)EngAlloc(size + 0x1000, __FILE__, __LINE__); //@L313
    m_nBufUsed = 0;
}

// FUNCTION: SOUND 0x10006750
CMp3File::CMp3File(int buffers)
{
    // m_stream: Mp3Stream's constructor runs first (member initialisation)
    m_mp.InitMP3();
    for (int i = 0; i < MP3_BUFFERS; i++) {
        m_pBufs[i] = 0;
        m_nBufSize[i] = 0;
        m_nFill[i] = 0;
    }
    m_nReadBuf = 0;
    m_nWriteBuf = 0;
    m_bEnd = 0;
    m_pPcm = 0;
    m_nTotal = 0;
    m_nBuffers = buffers;
}

static const int s_mp3Rates[9] = { 44100, 48000, 32000, 22050, 24000, 16000, 11025, 12000, 8000 };  // 0x1001ec84  MPEG sample rates (Hz) by mpglib's sampling_frequency index

// Opens an MP3: the first frame header gives the channel count (hdr[0]) and the rate index (hdr[7]); output is 16-bit PCM
// FUNCTION: SOUND 0x10006810
bool CMp3File::Open(char *file)
{
    unsigned char *frame;
    int samples, size;
    if (m_bOpen)
        Close();
    m_bOpen = m_stream.Open(file) == 0;
    if (!m_bOpen)
        return false;
    m_stream.NextFrame(&frame, &samples, &size, m_hdr, 0);
    InitWaveFormat((WAVEFORMATEX *)&m_wFormatTag, (unsigned short)m_hdr[0], s_mp3Rates[m_hdr[7]], 16);
    m_nSize = m_nAvgBytesPerSec * 17;
    m_nTotal = 0;
    return true;
}

// FUNCTION: SOUND 0x100068e0
// CMp3File::`scalar deleting destructor'
CMp3File::~CMp3File()
{
    FreeBuffers();
    m_mp.ExitMP3();
    m_stream.Close();
}

// Compiler-generated:
// FUNCTION: SOUND 0x10006300
// CSoundFile::`scalar deleting destructor'
// FUNCTION: SOUND 0x1001deb0
//   dynamic initializer ($E6)
// FUNCTION: SOUND 0x1001dfa0
//   atexit thunk ($E7)
