// Mp3Stream.cpp - the MP3 frame reader of Sound.act (0x10001000-0x10001670, the first game TU in link order).  FITTED: the TU has no __FILE__ (no EngAlloc), so its name is not attested; it only has to sort before Playlist.cpp.  It reads an MP3 file through a 32 KB buffer and finds the frames for mpglib (decode_header, the C library linked after the game TUs).  The exported implicit members of SSource.h's classes (operator=, copy constructors, ...) are first emitted here, as are CSoundFile::GetDecoded/GetPlayed.  re/docs/sound.md.
#ifdef STAB_ENABLED     // (the include only in the fixed build: in the reference build an #include shifts the codegen)
#include "../Stability/Stability.h"
#else
#define STAB_DO(stmt)
#endif
#include <stdio.h>
#include <string.h>

struct frame;
extern "C" int decode_header(int *fr, unsigned long head);     // mpglib, 0x100091f0

// The frame reader (CMp3File::m_stream, SoundFile.cpp).  SoundFile.h declares the same layout
// again for its TU (this TU does not include it).
// Return codes: 0 ok, 1 end of file / not enough data, 0xF1 the file cannot be opened.
struct Mp3Stream
{
    int   m_nState;                 // SoundFile.h's copy of this struct calls it m_nRead (bytes taken by the decoder)
    FILE *m_pFile;
    unsigned char m_buf[0x8000];    // read buffer (32 KB)
    unsigned int m_nPos;            // read position in m_buf
    unsigned int m_nLen;            // bytes valid in m_buf

    Mp3Stream();
    void Close();
    int  Open(char *file);
    int  Fill();                    // keeps the unread rest, appends from the file
    int  Sync(unsigned int *head);  // skips to the next 11-bit frame sync (0xFFE), returns the 32-bit header
    // The next frame with a valid header (decode_header): its bytes, its sample count (0xC00 for
    // the layer-3 case hdr[4] == 3, else 0x480; interpretation of hdr[] follows mpglib's frame
    // struct, not verified here) and size; advance: consume it
    int  NextFrame(unsigned char **frame, int *samples, int *size, int *hdr, int advance);
};

// FUNCTION: SOUND 0x10001000
int Mp3Stream::Open(char *file)
{
    if (m_pFile) {
        fclose(m_pFile);
        m_pFile = 0;
        m_nPos = 0;
        m_nLen = 0;
        m_nState = 0;
    }
    m_pFile = fopen(file, "rb");
    return m_pFile ? 0 : 0xF1;
}

// FUNCTION: SOUND 0x10001060
int Mp3Stream::Fill()
{
    STAB_DO(if (m_nPos > m_nLen) m_nPos = m_nLen) memmove(m_buf, m_buf + m_nPos, m_nLen - m_nPos);     // GE-15: no unsigned underflow when the position ran past the data
    m_nLen -= m_nPos;
    m_nPos = 0;
    size_t n = fread(m_buf + m_nLen, 1, 0x8000 - m_nLen, m_pFile);
    if (!n)
        return 1;
    m_nLen += n;
    return 0;
}

// FUNCTION: SOUND 0x100010e0
int Mp3Stream::Sync(unsigned int *head)
{   STAB_DO(if (m_nPos + 4 > m_nLen) { if (Fill()) return 1; if (m_nPos + 4 > m_nLen) return 1; })     // GE-15: the first read was not bounded by the valid data
    unsigned int h = (m_buf[m_nPos] << 24) | (m_buf[m_nPos + 1] << 16) | (m_buf[m_nPos + 2] << 8) | m_buf[m_nPos + 3];
    while ((h & 0xFFE00000) != 0xFFE00000) {
        m_nPos++;
        if (m_nLen < m_nPos + 4) {
            int r = Fill();
            if (r)
                return r;
        }
        h = (h << 8) | m_buf[m_nPos + 3];
    }
    *head = h;
    return 0;
}

// FUNCTION: SOUND 0x10001170
Mp3Stream::Mp3Stream()
{
    m_pFile = 0;
    m_nPos = 0;
    m_nLen = 0;
    m_nState = 0;
}

// FUNCTION: SOUND 0x10001190
void Mp3Stream::Close()
{
    if (m_pFile) {
        fclose(m_pFile);
        m_pFile = 0;
    }
    m_nPos = 0;
    m_nLen = 0;
    m_nState = 0;
}

// FUNCTION: SOUND 0x100011d0
int Mp3Stream::NextFrame(unsigned char **frame, int *samples, int *size, int *hdr, int advance)
{
    int r;
    if (m_nPos + 4 > m_nLen) {
        r = Fill();
        if (r)
            return r;
        if (m_nPos + 4 > m_nLen)
            return 1;
    }
    unsigned int head;
next:
    for (;;) {
        r = Sync(&head);
        if (r)
            return r;
        if (decode_header(hdr, head))
            break;
        m_nPos++;
        goto next;
    }
    int n = hdr[15] + 4;
    if (m_nPos + n > m_nLen) {
        r = Fill();
        if (r)
            return r;
        if (m_nPos + n > m_nLen)
            return 1;
    }
    *frame = m_buf + m_nPos;
    *samples = hdr[4] == 3 ? 0xC00 : 0x480;
    *size = n;
    if (advance)
        m_nPos += n;
    return 0;
}

// SSource.h after the frame reader: its exported implicit members (below) follow the reader's code
#include "SSource.h"

// Decoded / played amount of a reader in seconds (byte counters / average bytes per second)
// FUNCTION: SOUND 0x100015f0
float CSoundFile::GetDecoded()
{
    if (!m_nAvgBytesPerSec)
        return 0.0f;
    return (float)m_nDecoded / (float)m_nAvgBytesPerSec;
}

// FUNCTION: SOUND 0x10001630
float CSoundFile::GetPlayed()
{
    if (!m_nAvgBytesPerSec)
        return 0.0f;
    return (float)m_nPlayed / (float)m_nAvgBytesPerSec;
}

// Implicit exported members of SSource.h's classes (first emitted by this TU):
// FUNCTION: SOUND 0x100012d0
// SoundInfo::operator=
// FUNCTION: SOUND 0x100012f0
// SoundSourceCtl::Clone
// FUNCTION: SOUND 0x10001320
// SoundSourceCtl::GetClassID
// FUNCTION: SOUND 0x10001330
// SoundSourceCtl::IsKindOf
// FUNCTION: SOUND 0x10001360
// SoundSourceCtl::operator=
// FUNCTION: SOUND 0x10001510
// SoundInfoProp::SoundInfoProp(const SoundInfoProp &)
// FUNCTION: SOUND 0x10001530
// SoundInfoProp::operator=
// FUNCTION: SOUND 0x10001540
// SSourceData::SSourceData(sAutoList **)
// FUNCTION: SOUND 0x10001570
// SSourceData::~SSourceData
// FUNCTION: SOUND 0x10001580
// SSourceData::SSourceData(const SSourceData &)
// FUNCTION: SOUND 0x100015b0
// SSourceData::operator=
// FUNCTION: SOUND 0x100015e0
// SoundDataLib::operator=
