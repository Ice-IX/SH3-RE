// Replay.cpp - the replay objects of the multiplayer controllers (Multiplayer.act,
// 0x1000abf0-0x1000c070; no __FILE__ string: the file name and all names but CReplayReader are
// reconstructions; "CReplayReader: SendNetChunk: ..." is attested by its Trace text).  The master
// owns four of them (docs/multiplayer.md, Master.cpp): a recorder that multiplexes up to three
// sources (CReplayMux), a reader and a writer of replay files, and a file converter (the global of
// .CRT$XCU slot 13).  No /GS, no /EHsc (docs/multiplayer.md).
//
// Data flow: the recorder is the messenger's network callback (the pages install it).  An
// outgoing MessageNet packet (Post) is split by message destination and copied to up to three
// sources: A (the real network: the client's callback, or a replay reader when playing back),
// B (the replay writer, replay.tmp / .rsf / .rep) and C (the save writer, save.tmp / .sav).
// Incoming packets are taken from source A (Read) and also logged to B and C, so the files hold
// every message the game exchanged.  Replay file format (all integers and floats big-endian):
//   header: length-prefixed string "SH3/REP/FLE", int version (1), int value (the random seed)
//   chunks: float time, float offset (seconds), byte machine, ushort size, size bytes of packet
// The reader buffers up to 32 KB of chunks ahead and hands a chunk out once the play offset has
// reached its time stamp.  The "converter" is a plain file copy used for the save/load files.
#include <stdio.h>
#include <stdlib.h>         // realloc / free (A2-MP-04)
#include <string.h>
#include "../Kernel/Kernel.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include "Pages.h"
#include "../Stability/Stability.h"
#include "../Stability/StabLog.h"   // BROKEN-FILES
STAB_SWITCH(CheckBrokenFiles, 1)     // BROKEN-FILES: a replay file whose last chunk is cut is refused (Open)
// --- views (our names) ---

#include "Replay.h"            // SReplayStream, CReplayMux, STimer, the reader, the writer, the converter

// --- the recorder: up to three sources, one active (CReplayMux, Replay.h) ---

// FUNCTION: MULTIPLAYER 0x1000abf0
void CReplayMux::SetSourceA(MsgNet::INetTransport *s)
{
    m_pSourceA = s;
}

// FUNCTION: MULTIPLAYER 0x1000ac00
void CReplayMux::SetSourceB(MsgNet::INetTransport *s)
{
    m_pSourceB = s;
}

// FUNCTION: MULTIPLAYER 0x1000ac10
void CReplayMux::SetSourceC(MsgNet::INetTransport *s)
{
    m_pSourceC = s;
}

// FUNCTION: MULTIPLAYER 0x1000ac20
float CReplayMux::GetTime()
{
    if (m_pSourceA)
        return m_pSourceA->GetTime();
    if (m_pSourceB)
        return m_pSourceB->GetTime();
    if (m_pSourceC)
        return m_pSourceC->GetTime();
    return 0.0f;
}

// Outgoing packet from the messenger: to every enabled source.
// FUNCTION: MULTIPLAYER 0x1000ac60
int CReplayMux::SendNetChunk(void *data, unsigned int size, bool reliable, unsigned char machine)
{
    return Write((intptr_t)data, size, reliable, machine, 1, 1, 1);
}

// Incoming packet for the messenger: from source A, logged to B and C.
// FUNCTION: MULTIPLAYER 0x1000ac90
void CReplayMux::GetChunk(void **data, unsigned int *size, unsigned char *machine)
{
    *data = 0;
    *size = 0;
    *machine = 0xff;
    if (m_pSourceA)
        m_pSourceA->GetChunk(data, size, machine);
    if (*data)
        Write((intptr_t)*data, *size, 0, *machine, 0, 1, 1);
}

// FUNCTION: MULTIPLAYER 0x1000acf0
CReplayMux::CReplayMux()
{
    m_pSourceA = 0;
    m_pSourceB = 0;
    m_pSourceC = 0;
}

// FUNCTION: MULTIPLAYER 0x1000ad40
void CReplayMux::ClearSourceA()
{
    SetSourceA(0);
}

// FUNCTION: MULTIPLAYER 0x1000ad50
void CReplayMux::ClearSourceB()
{
    SetSourceB(0);
}

// FUNCTION: MULTIPLAYER 0x1000ad60
void CReplayMux::ClearSourceC()
{
    SetSourceC(0);
}

// FUNCTION: MULTIPLAYER 0x1000ad70
void CReplayMux::SetMachine(unsigned char machine)
{
    m_nMachine = machine;
}

// FUNCTION: MULTIPLAYER 0x1000ad80
unsigned char CReplayMux::GetMachine()
{
    return m_nMachine;
}

// FUNCTION: MULTIPLAYER 0x1000ad90
// ??_GCReplayMux

#include "MPSerialize.h"   // SerializeBytes

// The chunk is a header byte and messages (a big-endian word: the length in the low 10 bits, the
// type for GetMessageDest); each message goes to the streams of the destinations it is sent to.
// FUNCTION: MULTIPLAYER 0x1000adb0
int CReplayMux::Write(intptr_t data, int size, bool a, unsigned char machine, bool b, bool c, bool d)
{
    unsigned short w;
    m_StreamA.Init(m_Buffer, 0x1000, true);
    m_StreamB.Init(m_Buffer + 0x1000, 0x1000, true);
    char *cbuf = m_Buffer + 0x2000;
    m_StreamC.Init(cbuf, 0x1000, true);
    m_StreamD.Init((void *)data, size, false);
    {
        unsigned char head;
        ((CMPStream *)&m_StreamD)->SerializeByte(&head);
        ((CMPStream *)&m_StreamA)->SerializeByte(&head);
        ((CMPStream *)&m_StreamB)->SerializeByte(&head);
        ((CMPStream *)&m_StreamC)->SerializeByte(&head);
    }
    SReplayStream *sd = &m_StreamD;
    for (unsigned int i = 1; i < (unsigned int)size; ) {
        m_StreamD.pos = i;
        if (sd->writing) {
            if (!sd->error) {
                if (sd->pos + 2 > sd->size)
                    sd->error = true;
                else {
                    unsigned char *p = sd->buffer + sd->pos;
                    p[0] = (unsigned char)(w >> 8);
                    p[1] = (unsigned char)w;
                    sd->pos += 2;
                }
            }
        } else if (!sd->error) {
            if (sd->pos + 2 > sd->size)
                sd->error = true;
            else {
                unsigned short v = *(unsigned short *)(sd->buffer + sd->pos);
                ((unsigned char *)&w)[0] = (unsigned char)(v >> 8);
                ((unsigned char *)&w)[1] = (unsigned char)v;
                sd->pos += 2;
            }
        }
        unsigned short len = w & 0x3ff;
        if (len == 0x3ff && StabOn()) { // MP-20: MessageNet's extended length (FixLargeMessages): the next big-endian word
            len = i + 4 <= (unsigned int)size ? (unsigned short)((((unsigned char *)data)[i + 2] << 8) | ((unsigned char *)data)[i + 3]) : 0;
            if (len < 4)                // A2-MP-14: as MessageNet's Update, an escape shorter than its two words ends the walk
                len = 0;
        }
        STAB_DO(if (sd->error || len < 2 || len > (unsigned int)size - i) break)    // MP-09: a failed read, a zero length or a message past the chunk ends the walk
        unsigned short dest = MsgNet::GetMessageDest(w);
        bool toB = (dest & 4) == 4;
        bool toC = (dest & 2) == 2;
        if ((dest & 1) && b)
            SerializeBytes((CMPStream *)&m_StreamA, (char *)data + i, len);
        if (toB && c)
            SerializeBytes((CMPStream *)&m_StreamB, (char *)data + i, len);
        if (toC && d)
            SerializeBytes((CMPStream *)&m_StreamC, (char *)data + i, len);
        if (len)
            i += len;
    }
    int r = -1;
    MsgNet::INetTransport **ps = &m_pSourceA;
    int k = 0;
    if (ps[k] && m_StreamA.pos > 2)
        r = ps[k]->SendNetChunk(m_Buffer, m_StreamA.pos, a, machine);
    if (ps[k + 1] && m_StreamB.pos > 2)
        ps[k + 1]->SendNetChunk(m_Buffer + 0x1000, m_StreamB.pos, a, machine);
    if (ps[k + 2] && m_StreamC.pos > 2)
        ps[k + 2]->SendNetChunk(cbuf, m_StreamC.pos, a, machine);
    return r;
}

// --- the reader ---

// A chunk of a replay file: its header (two times, the machine, the size) and the data.  The
// header is serialised with the stream's int/byte/short helpers (our names).
struct SChunkData
{
    float          m_fEnd;              // +0x0
    float          m_fStart;            // +0x4
    unsigned char  m_nMachine;          // +0x8
    unsigned short m_nSize;             // +0xA
    char          *m_pData;             // +0xC

    SChunkData() { m_fStart = 0; m_fEnd = 0; m_nMachine = 0xff; m_nSize = 0xffff; m_pData = 0; }
    void SerializeHead(CMPStream *s);   // 0x1000b4b0
    void Serialize(CMPStream *s);       // 0x1000b5a0
};

// The reader's chunk list (0x14 bytes).
struct SReplayChunk
{
    SReplayChunk *m_pNext;              // +0x0
    SChunkData    m_Data;               // +0x4

    SReplayChunk() { m_pNext = 0; }
    ~SReplayChunk();                    // 0x1000b3a0
};

// The replay file's header (our names): "SH3/REP/FLE", version 1 and a value.
struct SReplayFileHead
{
    char m_szTag[0x20];
    int  m_nVersion;
    int  m_nValue;

    SReplayFileHead() { strcpy(m_szTag, "SH3/REP/FLE"); m_nVersion = 1; m_nValue = 0; }
    void Serialize(CMPStream *s);       // 0x1000b540
};


// FUNCTION: MULTIPLAYER 0x1000b210
// ??_GSReplayChunk

// (CReplayReader: Replay.h)

// FUNCTION: MULTIPLAYER 0x1000b0b0
void CReplayReader::Advance(float dt)
{
    m_Timer.m_fOffset += dt;
    m_Timer.m_fTime += dt;
}

// FUNCTION: MULTIPLAYER 0x1000b0d0
void CReplayReader::SetTime(float t)
{
    m_Timer.m_fTime = t;
}

// FUNCTION: MULTIPLAYER 0x1000b0e0
void CReplayReader::SetOffset(float t)
{
    m_Timer.m_fOffset = t;
}

// FUNCTION: MULTIPLAYER 0x1000b0f0
bool CReplayReader::GetChunkTime(float *a, float *b)
{
    Fill();
    if (!m_pChunk)
        return false;
    if (a)
        *a = m_pChunk->m_Data.m_fStart;
    if (b)
        *b = m_pChunk->m_Data.m_fStart;
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000b130
bool CReplayReader::IsEof()
{
    return m_bEof;
}

// FUNCTION: MULTIPLAYER 0x1000b140
float CReplayReader::GetTime()
{
    if (m_pChunk)
        return (float)(m_pChunk->m_Data.m_fEnd - ((x87float)m_pChunk->m_Data.m_fStart - m_Timer.m_fOffset));
    return m_Timer.m_fTime;
}

// Read-ahead: parses chunks until 32 KB are queued (refilling the file buffer as needed); refills
// only when less than 16 KB are left.
// FUNCTION: MULTIPLAYER 0x1000b160
void CReplayReader::Fill()
{
    if (m_bEof || m_nFill >= 0x4000)
        return;
    while (m_nFill < 0x8000) {
        if (ReadChunk())
            continue;
        NextFile();
        if (ReadChunk())
            continue;
        if (!m_bDone) {
            m_bEof = true;
            m_bDone = true;
        }
        return;
    }
}

// FUNCTION: MULTIPLAYER 0x1000b1d0
int CReplayReader::SendNetChunk(void *data, unsigned int size, bool reliable, unsigned char machine)
{
    Trace("CReplayReader: SendNetChunk: Active controllers found. This function should not be called.");
    Trace("_size=%u _bReliable=%d _MachineID=%d", size, reliable, machine);
    return 1;
}

// FUNCTION: MULTIPLAYER 0x1000b200
int CReplayReader::GetSeed()
{
    return m_nSeed;
}

// FUNCTION: MULTIPLAYER 0x1000b740
bool CReplayReader::ReadChunk()
{
    if (m_bEof)
        return false;
    m_Stream.Begin();
    SReplayChunk *c = new SReplayChunk;
    c->m_Data.Serialize((CMPStream *)&m_Stream);
    bool err = m_Stream.error;
    m_Stream.End();
    if (err) {
        delete c;
        return false;
    }
    if (!m_pTail)
        m_pChunk = c;
    else
        m_pTail->m_pNext = c;
    m_pTail = c;
    m_nFill += c->m_Data.m_nSize + 12;
    return true;
}


// FUNCTION: MULTIPLAYER 0x1000b230
bool CReplayReader::Close()
{
    m_Stream.Reset();
    m_Timer.Reset();
    if (m_pChunk)
        delete m_pChunk;
    m_pTail = 0;
    m_pChunk = 0;
    m_nLen = 0;
    m_bDone = true;
    m_bEof = true;
    m_nFill = 0;
    if (m_pBuf) {
        delete m_pBuf;
        m_pBuf = 0;
    }
    if (!m_pFile)
        return false;
    fclose(m_pFile);
    m_pFile = 0;
    return true;
}

// Returns the next chunk once its time stamp is due (offset reached), else nothing; the chunk's
// data stays valid until the next call.
// FUNCTION: MULTIPLAYER 0x1000b2d0
void CReplayReader::GetChunk(void **data, unsigned int *size, unsigned char *machine)
{
    Fill();
    if (m_pBuf) {
        delete m_pBuf;
        m_pBuf = 0;
    }
    if (m_pChunk && m_pChunk->m_Data.m_fStart <= m_Timer.m_fOffset) {
        m_pBuf = m_pChunk->m_Data.m_pData;
        *data = m_pBuf;
        *size = m_pChunk->m_Data.m_nSize;
        *machine = m_pChunk->m_Data.m_nMachine;
        m_nFill -= m_pChunk->m_Data.m_nSize + 12;
        SReplayChunk *c = m_pChunk;
        m_pChunk = c->m_pNext;
        if (!m_pChunk)
            m_pTail = 0;
        c->m_pNext = 0;
        c->m_Data.m_pData = 0;
        delete c;
        return;
    }
    *data = 0;
    *size = 0;
    *machine = 0xff;
}

// (inline: ReadChunk inlines it; ??_G, Close and GetChunk call it)
// FUNCTION: MULTIPLAYER 0x1000b3a0
inline SReplayChunk::~SReplayChunk()
{
    if (m_pNext)
        delete m_pNext;
    SChunkData *d = &m_Data;
    if (d->m_pData)
        delete d->m_pData;
}

// FUNCTION: MULTIPLAYER 0x1000b3d0
CReplayReader::CReplayReader()
{
    m_pTail = 0;
    m_pChunk = 0;
    m_pFile = 0;
    m_bEof = true;
    m_bDone = true;
    m_nLen = 0;
    m_nFill = 0;
    m_pBuf = 0;
    m_nSeed = 0;
}

// FUNCTION: MULTIPLAYER 0x1000b420
void CReplayReader::NextFile()
{
    if (m_bDone)
        return;
    unsigned int pos = m_Stream.pos;
    unsigned int rem = m_nLen - pos;
    memmove(m_Buf, m_Buf + pos, rem);
    unsigned int n = fread(m_Buf + rem, 1, 0x8000 - rem, m_pFile);
    m_nLen = n + rem;
    m_Stream.Init(m_Buf, m_nLen, false);
    if (!n)
        m_bDone = true;
}

// FUNCTION: MULTIPLAYER 0x1000b4b0
void SChunkData::SerializeHead(CMPStream *s)
{
    s->SerializeInt((int *)&m_fEnd);
    s->SerializeInt((int *)&m_fStart);
    s->SerializeByte(&m_nMachine);
    s->SerializeShort((short *)&m_nSize);
}

// FUNCTION: MULTIPLAYER 0x1000b510
// ??_GCReplayReader

// FUNCTION: MULTIPLAYER 0x1000b540
void SReplayFileHead::Serialize(CMPStream *s)
{
    STAB_DO(if (!s->writing && s->Check(1) && s->buffer[s->pos] >= sizeof m_szTag) s->error = true) s->SerializeString(m_szTag);    // MP-103: a tag longer than m_szTag fails the header
    s->SerializeInt(&m_nVersion);
    s->SerializeInt(&m_nValue);
}

// FUNCTION: MULTIPLAYER 0x1000b5a0
void SChunkData::Serialize(CMPStream *s)
{
    SerializeHead(s);
    if (!s->writing) {
        if (m_pData)
            delete m_pData;
        if (m_nSize)
            m_pData = new char[m_nSize];
        else
            m_pData = 0;
    }
    if (m_nSize)
        SerializeBytes(s, m_pData, m_nSize);
}

// BROKEN-FILES ([Stability] CheckBrokenFiles, docs/stability/GAMEPLAY_FIXES.md): the chunks of a replay file (.sav,
// .isf, save.tmp, replay.tmp) from the end of its header () to the end of the file must be whole: a chunk is
// an 11-byte head (two floats, the machine byte, the big-endian data size: SChunkData::SerializeHead) and its data.
// The writer writes each chunk with one fwrite and the save copies only a closed file (CReplayWriter::Save), so a
// file that ends inside a chunk was cut (a crash or a full disk while it was written): 1.4b's reader drops that last
// chunk without a word and a load replays one message less.  Walks the heads with fseek (no data is read).
static bool StabReplayChunksOk(const char *name, unsigned int start)
{
    FILE *f = fopen(name, "rb");
    if (!f)
        return true;        // (Open has just read it)
    long len = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    long off = (long)start;
    int chunks = 0;
    const char *problem = 0;
    if (len < off)
        problem = "the file could not be measured";
    while (!problem && off < len) {
        unsigned char size[2];
        if (len - off < 11)
            problem = "the file ends inside the head of its last chunk";
        else if (fseek(f, off + 9, SEEK_SET) != 0 || fread(size, 1, 2, f) != 2)
            problem = "a chunk head could not be read";
        else if (len - off - 11 < (long)(size[0] << 8 | size[1]))
            problem = "the file ends inside the data of its last chunk";
        else {
            off += 11 + (size[0] << 8 | size[1]);
            chunks++;
        }
    }
    fclose(f);
    if (problem)
        StabBrokenFileLog(name, "%s (after %d whole chunks, %ld of %ld bytes): the file is cut short; not loaded "
                          "(the game's load error, as for a missing file)", problem, chunks, off, len);
    return problem == 0;
}

// FUNCTION: MULTIPLAYER 0x1000b620
bool CReplayReader::Open(char *name)
{
    Close();
    m_bEof = false;
    m_bDone = false;
    m_Stream.Init(m_Buf, 0x8000, false);
    SReplayFileHead head;
    SReplayFileHead ref;
    m_pFile = fopen(name, "rb");
    bool ok = false;
    if (m_pFile) {
        NextFile();
        head.Serialize((CMPStream *)&m_Stream);
        ok = !m_Stream.error && strcmp(head.m_szTag, ref.m_szTag) == 0 && head.m_nVersion == 1;
    }
    if (ok && STAB_FIX(CheckBrokenFiles) && !StabReplayChunksOk(name, m_Stream.pos))   // BROKEN-FILES: a cut last chunk
        ok = false;
    if (!ok) {
        Close();
        return false;
    }
    m_nSeed = head.m_nValue;
    return true;
}

// --- the writer ---

// (CReplayWriter: Replay.h)
typedef char StabReplayWriterFits[sizeof(void *) != 4 || sizeof(CReplayWriter) <= 0x8138 ? 1 : -1];   // the original's size (x86; in memory only: D10)

// A2-MP-02: the state of the file written so far: 0 = open and complete (every chunk written, the buffer flushed
// without error), 1 = no file and nothing lost, 2 = data lost (a dropped chunk, a write, flush or close error).
// A failed flush marks the writer as lost until its next Open.
int CReplayWriter::StabState()
{
    if (m_bStabLost)
        return 2;
    if (!m_pFile)
        return 1;
    if (ferror(m_pFile) || fflush(m_pFile) != 0) {
        m_bStabLost = true;
        return 2;
    }
    return 0;
}

// A2-MP-04: a copy of the chunks one writer writes while capturing (CPageModeC::Load: the MP-13 held messages,
// sent into the .isf, are written to save.tmp too).  One save at a time, on the game thread: file statics, so the
// writer's size stays the original's.  Records: machine byte, 16-bit size, the data.
static CReplayWriter *s_stabCapWriter;     // the writer that copies (0: none)
static char *s_stabCap;
static unsigned int s_stabCapLen, s_stabCapMax;
static bool s_stabCapFailed;               // the copy is incomplete (no memory): nothing is written from it
static void StabCapAdd(const void *data, unsigned int size, unsigned char machine)
{
    if (s_stabCapFailed || size > 0xFFFF)
        return;
    if (s_stabCapLen + 3 + size > s_stabCapMax) {
        unsigned int n = (s_stabCapLen + 3 + size) * 2 + 0x1000;
        char *b = (char *)realloc(s_stabCap, n);
        if (!b) {
            s_stabCapFailed = true;
            return;
        }
        s_stabCap = b;
        s_stabCapMax = n;
    }
    char *q = s_stabCap + s_stabCapLen;
    q[0] = (char)machine;
    q[1] = (char)(size & 0xFF);
    q[2] = (char)(size >> 8);
    memmove(q + 3, data, size);     // (memmove: imported already)
    s_stabCapLen += 3 + size;
}

// op 1: start copying this writer's chunks; 3: stop (keep the copy); 2: write the copy to the current file (each
// chunk stamped with the current time, as SendNetChunk stamps any) and drop it; 0: drop it.
void CReplayWriter::StabCapture(int op)
{
    if (op == 1) {
        s_stabCapWriter = this;
        s_stabCapLen = 0;
        s_stabCapFailed = false;
        return;
    }
    if (s_stabCapWriter == this)
        s_stabCapWriter = 0;
    if (op == 3)
        return;
    if (op == 2) {
        if (s_stabCapFailed)
            m_bStabLost = true;     // a held message is missing from the running log
        for (unsigned int i = 0; !s_stabCapFailed && i + 3 <= s_stabCapLen; ) {
            unsigned int size = (unsigned char)s_stabCap[i + 1] | ((unsigned char)s_stabCap[i + 2] << 8);
            SendNetChunk(s_stabCap + i + 3, size, 0, (unsigned char)s_stabCap[i]);
            i += 3 + size;
        }
    }
    free(s_stabCap);
    s_stabCap = 0;
    s_stabCapLen = s_stabCapMax = 0;
    s_stabCapFailed = false;
}

// FUNCTION: MULTIPLAYER 0x1000b840
void CReplayWriter::Advance(float dt)
{
    m_Timer.m_fOffset += dt;
    m_Timer.m_fTime += dt;
}

// FUNCTION: MULTIPLAYER 0x1000b860
void CReplayWriter::SetTime(float t)
{
    m_Timer.m_fTime = t;
}

// FUNCTION: MULTIPLAYER 0x1000b870
bool CReplayWriter::IsClosed()
{
    return m_bClosed;
}

// FUNCTION: MULTIPLAYER 0x1000b880
bool CReplayWriter::SaveAs(char *name)
{
    if (!name)
        return false;
    FILE *f = fopen(name, "wb");
    if (!f)
        return false;
    bool ok = Save(f);
    STAB_SEL(ok = fclose(f) == 0 && ok, fclose(f));    // MP-04: fclose writes the buffered tail
    return ok;
}

// FUNCTION: MULTIPLAYER 0x1000b8d0
FILE *CReplayWriter::SetFile(FILE *f)
{
    FILE *old = m_pFile;
    m_pFile = f;
    return old;
}

// FUNCTION: MULTIPLAYER 0x1000b8e0
char *CReplayWriter::GetName()
{
    return m_Name;
}

// FUNCTION: MULTIPLAYER 0x1000b8f0
float CReplayWriter::GetTime()
{
    return m_Timer.m_fTime;
}

// FUNCTION: MULTIPLAYER 0x1000b900
void CReplayWriter::GetChunk(void **data, unsigned int *size, unsigned char *machine)
{
    *data = 0;
    *size = 0;
    *machine = 0;
}

// FUNCTION: MULTIPLAYER 0x1000b920
bool CReplayWriter::Close()
{
    m_Stream.Reset();
    m_Timer.Reset();
    m_bClosed = true;
    m_Name[0] = 0;
    if (!m_pFile)
        return false;
    fflush(m_pFile);
    fclose(m_pFile);
    m_pFile = 0;
    return true;
}

// Copies the file written so far to f (closing and reopening the own file in append mode around
// the copy), so a running recording can be saved without stopping it.
// FUNCTION: MULTIPLAYER 0x1000b980
bool CReplayWriter::Save(FILE *f)
{
    bool ok = false;
    if (!f)
        return false;
    if (!m_pFile)
        return STAB_SEL(false, true);       // MP-03: nothing to copy is a failure (SaveAs has truncated the target)
    if (StabOn()) {                         // A2-MP-02: a tail that did not reach the file is a hole in the log
        bool bad = ferror(m_pFile) != 0;
        if (fclose(m_pFile) != 0 || bad)
            m_bStabLost = true;
    } else
        fclose(m_pFile);
    m_pFile = 0;
    FILE *in = fopen(m_Name, "rb");
    if (in) {
        char *buf = new char[0x8000];
        unsigned int n = fread(buf, 1, 0x8000, in);
        while (n) {
            if (fwrite(buf, 1, n, f) != n)
                goto done;
            n = fread(buf, 1, 0x8000, in);
        }
        if (!ferror(in) && !ferror(f) && feof(in))
            ok = true;
done:
        if (buf)
            delete buf;
        fclose(in);
    }
    if (m_Name[0] && !m_pFile)
        m_pFile = fopen(m_Name, "ab");
    STAB_DO(if (m_bStabLost) ok = false)    // A2-MP-02: (the copy lacks what the log lost)
    return m_pFile ? ok : false;
}

// FUNCTION: MULTIPLAYER 0x1000bac0
CReplayWriter::CReplayWriter()
{
    m_pFile = 0;
    m_Name[0] = 0;
    m_bClosed = true;
    m_bStabLost = false;    // A2-MP-02
}

// FUNCTION: MULTIPLAYER 0x1000baf0
// ??_GCReplayWriter

// FUNCTION: MULTIPLAYER 0x1000bb20
bool CReplayWriter::Open(char *name, int value, bool append)
{
    Close();
    m_bClosed = false;
    m_bStabLost = false;    // A2-MP-02: a new file (or the running log reopened after its state was checked)
    SReplayFileHead head;
    head.m_nValue = value;
    m_Stream.Init(m_Buf, 0x8000, true);
    if (!append)
        head.Serialize((CMPStream *)&m_Stream);
    if (!m_Stream.error) {
        m_pFile = fopen(name, append ? "ab" : "wb");
        if (m_pFile && (append || fwrite(m_Stream.buffer, m_Stream.pos, 1, m_pFile))) {
            strcpy(m_Name, name);
            return true;
        }
    }
    Close();
    return false;
}

// Appends one chunk (the packet, stamped with the current time and offset and the machine; 0xff =
// the local machine).  A write error closes the writer for good.
// FUNCTION: MULTIPLAYER 0x1000bc20
int CReplayWriter::SendNetChunk(void *data, unsigned int size, bool reliable, unsigned char machine)
{
    SChunkData c;
    bool ok = false;
    if (!m_bClosed && m_pFile) {
        if (machine == 0xff)
            machine = MsgNet::GetDefaultIDManager()->GetLocalMachine();
        c.m_pData = (char *)data;
        c.m_nMachine = machine;
        c.m_fEnd = m_Timer.m_fTime;
        c.m_fStart = m_Timer.m_fOffset;
        c.m_nSize = size;
        m_Stream.Init(m_Buf, 0x8000, true);
        c.Serialize((CMPStream *)&m_Stream);
        ok = !m_Stream.error && fwrite(m_Stream.buffer, m_Stream.pos, 1, m_pFile);
        if (ok && s_stabCapWriter == this)
            StabCapAdd(data, size, machine);  // A2-MP-04 (only between StabCapture 1 and 3)
    }
    if (!ok) {
        m_bClosed = true;
        STAB_DO(m_bStabLost = true)     // A2-MP-02: a chunk of this file is missing
        return 0;
    }
    return 1;
}

// --- the replay file converter (.CRT$XCU slot 13) ---

// (IReplayConverter, CReplayConverter: Replay.h)

// FUNCTION: MULTIPLAYER 0x1000bd10
int CReplayConverter::ConvertFile(char *src, char *dst)
{
    FILE *in = fopen(src, "rb");
    if (in) {
        FILE *out = fopen(dst, "wb");
        if (!out)
            fclose(in);
        else {
            int r = Convert(in, out);
            fclose(in);
            STAB_SEL(r = fclose(out) ? 1 : r, fclose(out));     // MP-04: fclose writes the buffered tail
            return r;
        }
    }
    return 1;
}

// FUNCTION: MULTIPLAYER 0x1000bd80
int CReplayConverter::Convert(FILE *in, FILE *out)
{
    char buf[0x8000];
    long pos = ftell(in);
    fseek(in, 0, SEEK_END);
    unsigned int left = ftell(in);
    fseek(in, 0, SEEK_SET);
    while (left) {
        unsigned int n = fread(buf, 1, sizeof(buf), in);
        if (n != fwrite(buf, 1, n, out) || n > left) {
            fseek(in, pos, SEEK_SET);
            return 2;
        }
        left -= n;
    }
    fseek(in, pos, SEEK_SET);
    return 0;
}

// 0x1000be70 (not annotated: identical to the base's implicit constructor but for the vftable)
CReplayConverter::CReplayConverter()
{
}

// FUNCTION: MULTIPLAYER 0x1000be50
// ??_GCReplayConverter (ICF: ??_GIReplayConverter)

// FUNCTION: MULTIPLAYER 0x1000be80
// ??1CReplayConverter (the base destructor inlined; ICF: ??1IReplayConverter)

CReplayConverter g_ReplayConverter;     // 0x1005f984 (dynamic initializer 0x1004d960)

// FUNCTION: MULTIPLAYER 0x1004d960
// dynamic initializer of g_ReplayConverter

// 0x1004de70: atexit destructor thunk of g_ReplayConverter (jmp 0x1000be80; not annotated)

// --- the page records (Pages.h; their out-of-line members are in this object) ---

// FUNCTION: MULTIPLAYER 0x1000be90
SPagePlayer::SPagePlayer()
{
    m_szName[0] = 0;
    m_unused_10[0] = 0;
    m_unused_20 = true;
    m_unused_21 = false;
    m_unused_22 = false;
    m_nPing = 0;
    m_nId = -1;
    m_bLeft = false;
    m_unused_24 = false;
    m_nOwner = -1;
}

// FUNCTION: MULTIPLAYER 0x1000bec0
CPageRecord::CPageRecord()
{
    m_szName[0] = 0;
    m_szDesc[0] = 0;
    m_szAddress[0] = 0;
    m_szHostName[0] = 0;
    m_szPassword[0] = 0;
    m_szDescText[0] = 0;
    m_bBadDesc = false;
    m_nFlags = 0;
    m_nMaxPlayers = 8;
    m_nDescNumber = 0;
    m_bStarted = false;
    m_bLocked = false;
    m_nGameMode = 0;
    m_nGameType = 0;
    m_nId = -1;
    m_nPort = 0;
    m_nPing = 0;
}

// The session description string the lobby carries: "<u> <mode> <type> $<host name>$<text>$".
// FUNCTION: MULTIPLAYER 0x1000bf30
bool CPageRecord::Format()
{
    sprintf(m_szDesc, "%u %d %d $%s$%s$", m_nDescNumber, m_nGameMode, m_nGameType, m_szHostName, m_szDescText);
    return true;
}

// FUNCTION: MULTIPLAYER 0x1000bf70
bool CPageRecord::Parse()
{
    int b, c;
    unsigned int a;
    char buf[0x400];
    strcpy(buf, m_szDesc);
    if (sscanf(buf, "%u%d%d", &a, &b, &c) != 3)
        return false;
    char *p = strchr(buf, '$');
    if (!p)
        return false;
    p++;
    char *q = strchr(p, '$');
    if (!q)
        return false;
    *q++ = 0;
    char *r = strchr(q, '$');
    if (!r)
        return false;
    *r = 0;
    STAB_RETV(strlen(p) >= sizeof m_szHostName || strlen(q) >= sizeof m_szDescText, false) m_nDescNumber = a;    // MP-01: a field longer than its member marks the session bad
    m_nGameMode = b;
    m_nGameType = c;
    strcpy(m_szHostName, p);
    strcpy(m_szDescText, q);
    return true;
}

// Stage 2, MP-06 (docs/stability/STABILITY_FIXES.md): CPageModeB::Start asks whether CPageModeB::Run's reader will
// open <save>.isf: the same CReplayReader::Open (the file and its header: tag and version 1) on a reader of its own,
// closed again.  Run (0x1000f6c0) returns false with the master left in mode 3 when that Open fails.
bool StabReplayFileOk(char *name)
{
    CReplayReader *r = new CReplayReader;
    bool ok = r->Open(name);
    delete r;       // ~CReplayReader closes the file
    return ok;
}
