// Mp3Stream.cpp - the MP3 frame reader of Sound.act (0x10001000-0x10001670, the first game TU in link order).  The TU has no __FILE__ (no EngAlloc), so its name is not attested.  It reads an MP3 file through a 32 KB buffer; 1.4b found the frames here (Sync 0x100010e0, NextFrame 0x100011d0, with its mpglib port's decode_header) for that decoder, which the user replaced by dr_mp3 on 2026-12-17: Probe / DecodeFrame / Rewind below (ours) give the buffer to dr_mp3's frame decoder (DrMp3.cpp).  The exported implicit members of SSource.h's classes (operator=, copy constructors, ...) are first emitted here, as are CSoundFile::GetDecoded/GetPlayed.  re/archive/docs/sound.md.
#include "../Stability/Stability.h"
#include <stdio.h>
#include <string.h>

#include "Mp3Stream.h"   // Mp3Stream

// FUNCTION: SOUND 0x10001000
int Mp3Stream::Open(char *file)
{
    if (m_pFile) {
        fclose(m_pFile);
        m_pFile = 0;
        m_nPos = 0;
        m_nLen = 0;
        m_nRead = 0;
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

// FUNCTION: SOUND 0x10001170
Mp3Stream::Mp3Stream()
{
    m_pFile = 0;
    m_nPos = 0;
    m_nLen = 0;
    m_nRead = 0;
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
    m_nRead = 0;
}

// ---- ours (2026-12-17): dr_mp3's frame decoder on the buffer ----
// dr_mp3 syncs on a frame only when the next ones follow it (drmp3d_match_frame: up to 10 frames), so the buffer is
// refilled while less than this is left, until the file ends
#define MP3_LOOKAHEAD 0x4000

int Mp3Stream::Probe(int *channels, int *rate)
{
    drmp3dec_frame_info info;
    m_bEof = 0;
    drmp3dec_init(&m_dec);
    for (;;) {
        if (!m_bEof && m_nLen - m_nPos < MP3_LOOKAHEAD && Fill())
            m_bEof = 1;
        if (m_nPos >= m_nLen)
            return 1;
        info.frame_bytes = 0;
        drmp3dec_decode_frame(&m_dec, m_buf + m_nPos, (int)(m_nLen - m_nPos), 0, &info);
        if (info.frame_bytes && info.layer) {       // a frame (its header read only): nothing consumed
            *channels = info.channels;
            *rate = info.sample_rate;
            drmp3dec_init(&m_dec);                  // (a layer 3 header pass fills the bit reservoir)
            return 0;
        }
        if (m_bEof)
            return 1;
        m_nPos += info.frame_bytes ? info.frame_bytes : m_nLen - m_nPos;     // no frame in what is buffered
    }
}

int Mp3Stream::DecodeFrame(short *pcm, int *samples)
{
    drmp3dec_frame_info info;
    for (;;) {
        if (!m_bEof && m_nLen - m_nPos < MP3_LOOKAHEAD && Fill())
            m_bEof = 1;
        if (m_nPos >= m_nLen)
            return 1;
        info.frame_bytes = 0;
        info.channels = 0;
        int n = drmp3dec_decode_frame(&m_dec, m_buf + m_nPos, (int)(m_nLen - m_nPos), pcm, &info);
        if (!info.frame_bytes) {                    // no frame in what is buffered
            if (m_bEof)
                return 1;
            m_nPos = m_nLen;
            continue;
        }
        m_nPos += info.frame_bytes;
        if (n > 0) {
            *samples = n * info.channels;
            return 0;
        }
        // skipped: data that is no frame, or a frame without output (its bit reservoir is not there)
    }
}

void Mp3Stream::Rewind()
{
    fseek(m_pFile, 0, SEEK_SET);
    m_nRead = 0;
    m_nPos = 0;
    m_nLen = 0;
    m_bEof = 0;
    drmp3dec_init(&m_dec);
}

// SSource.h (its exported implicit members are listed below)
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
