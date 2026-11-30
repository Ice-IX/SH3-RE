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
// --- views (FITTED: names) ---

// A source of replay chunks (the reader or the writer below, through the mux).
class IReplaySource
{
public:
    virtual float GetTime() = 0;                            // 0
    virtual int SendNetChunk(int a, int size, unsigned char reliable, unsigned char machine) = 0;  // 1
    virtual void GetChunk(int *data, int *size, unsigned char *machine) = 0;   // 2
};

// A byte stream as MsgNet::CMsgStream (0x24 bytes here).
struct SReplayStream
{
    void          *m_pOwner;    // +0x00
    unsigned char *buffer;      // +0x04
    unsigned int   size;        // +0x08
    unsigned int   pos;         // +0x0C
    bool           writing;     // +0x10
    char           _pad11[3];
    int            m_n14;       // +0x14
    bool           error;       // +0x18
    char           _pad19[3];
    int            m_n1C;       // +0x1C
    bool           m_b20;       // +0x20 (the saved error flag)
    char           _pad21[3];

    SReplayStream() { m_pOwner = 0; error = true; }
    void Reset()
    {
        pos = 0;
        writing = true;
        error = false;
        m_n14 = 0;
    }
    void Init(void *b, unsigned int n, bool w)
    {
        buffer = (unsigned char *)b;
        size = n;
        writing = w;
        pos = 0;
        m_n14 = 0;
        error = false;
    }
    // a nested read: the outermost one saves the position and the error flag ...
    void Begin()
    {
        if (m_n14++ == 0) {
            m_b20 = error;
            m_n1C = pos;
        }
    }
    // ... and the end of the outermost one rolls back to them after an error
    void End()
    {
        if (m_n14 && --m_n14 == 0 && error) {
            error = m_b20;
            pos = m_n1C;
        }
    }
};

// --- the recorder: up to three sources, one active ---

class CReplayMux
{
public:
    char            m_Buffer[0x4000];       // +0x0004
    SReplayStream   m_StreamA;              // +0x4004
    SReplayStream   m_StreamB;              // +0x4028
    SReplayStream   m_StreamC;              // +0x404C
    SReplayStream   m_StreamD;              // +0x4070
    IReplaySource  *m_pSourceA;             // +0x4094
    IReplaySource  *m_pSourceB;             // +0x4098
    IReplaySource  *m_pSourceC;             // +0x409C
    bool            m_bFlag;                // +0x40A0

    CReplayMux();
    virtual float GetTime();                                // 0
    virtual int Post(int a, int b, int c, int d);           // 1
    virtual void Read(int *data, int *size, unsigned char *machine);   // 2
    virtual ~CReplayMux() {}                                // 3
    virtual void SetSourceA(IReplaySource *s);              // 4
    virtual void SetSourceB(IReplaySource *s);              // 5
    virtual void SetSourceC(IReplaySource *s);              // 6
    virtual void ClearSourceA();                            // 7
    virtual void ClearSourceB();                            // 8
    virtual void ClearSourceC();                            // 9
    virtual void SetFlag(bool flag);                        // 10
    virtual bool GetFlag();                                 // 11
    virtual int Write(int data, int size, int a, unsigned char machine, bool b, bool c, bool d);  // 12
};

// FUNCTION: MULTIPLAYER 0x1000abf0
void CReplayMux::SetSourceA(IReplaySource *s)
{
    m_pSourceA = s;
}

// FUNCTION: MULTIPLAYER 0x1000ac00
void CReplayMux::SetSourceB(IReplaySource *s)
{
    m_pSourceB = s;
}

// FUNCTION: MULTIPLAYER 0x1000ac10
void CReplayMux::SetSourceC(IReplaySource *s)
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
int CReplayMux::Post(int a, int b, int c, int d)
{
    return Write(a, b, c, d, 1, 1, 1);
}

// Incoming packet for the messenger: from source A, logged to B and C.
// FUNCTION: MULTIPLAYER 0x1000ac90
void CReplayMux::Read(int *data, int *size, unsigned char *machine)
{
    *data = 0;
    *size = 0;
    *machine = 0xff;
    if (m_pSourceA)
        m_pSourceA->GetChunk(data, size, machine);
    if (*data)
        Write(*data, *size, 0, *machine, 0, 1, 1);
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
void CReplayMux::SetFlag(bool flag)
{
    m_bFlag = flag;
}

// FUNCTION: MULTIPLAYER 0x1000ad80
bool CReplayMux::GetFlag()
{
    return m_bFlag;
}

// FUNCTION: MULTIPLAYER 0x1000ad90
// ??_GCReplayMux

// The stream's byte helpers by direction (FITTED helper: the original evaluates the arguments once).
inline void SerializeBytes(CMPStream *s, char *data, unsigned int n)
{
    if (s->writing)
        s->WriteBytes(data, n);
    else
        s->ReadBytes(data, n);
}

// (twenty-fourth pass: MATCH.  FITTED spellings: the source pointer array `ps[k]` (cl merges the load of the
// null test with the call's unless the member is reached through a non-zero index; the original reloads it
// before each call), the block around `head` (its slot is shared with toB), `cbuf` declared at C's Init; the
// loop's D accesses through `sd` while `m_StreamD.pos = i` is a member store.  docs/multiplayer.md)
// The chunk is a header byte and messages (a big-endian word: the length in the low 10 bits, the
// type for GetMessageDest); each message goes to the streams of the destinations it is sent to.
// FUNCTION: MULTIPLAYER 0x1000adb0
int CReplayMux::Write(int data, int size, int a, unsigned char machine, bool b, bool c, bool d)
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
    IReplaySource **ps = &m_pSourceA;
    int k = 0;
    if (ps[k] && m_StreamA.pos > 2)
        r = ps[k]->SendNetChunk((int)m_Buffer, m_StreamA.pos, a, machine);
    if (ps[k + 1] && m_StreamB.pos > 2)
        ps[k + 1]->SendNetChunk((int)(m_Buffer + 0x1000), m_StreamB.pos, a, machine);
    if (ps[k + 2] && m_StreamC.pos > 2)
        ps[k + 2]->SendNetChunk((int)cbuf, m_StreamC.pos, a, machine);
    return r;
}

// --- the reader ---

// A chunk of a replay file: its header (two times, the machine, the size) and the data.  The
// header is serialised with the stream's int/byte/short helpers (FITTED names).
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

// The play time of the reader and the writer (FITTED), in seconds: both advance together; the
// pages set them apart when a recording is continued from a save.
struct STimer
{
    float m_fTime;
    float m_fOffset;

    STimer() { m_fOffset = 0; m_fTime = 0; }
    void Reset() { m_fOffset = 0; m_fTime = 0; }
};

// The reader's chunk list (0x14 bytes).
struct SReplayChunk
{
    SReplayChunk *m_pNext;              // +0x0
    SChunkData    m_Data;               // +0x4

    SReplayChunk() { m_pNext = 0; }
    ~SReplayChunk();                    // 0x1000b3a0
};

// The replay file's header (FITTED names): "SH3/REP/FLE", version 1 and a value.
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

class CReplayReader : public IReplaySource
{
public:
    SReplayChunk *m_pChunk;     // +0x04
    SReplayChunk *m_pTail;      // +0x08
    char         *m_pBuf;       // +0x0C (the data of the chunk last returned)
    STimer m_Timer;             // +0x10
    FILE *m_pFile;              // +0x18
    char  m_Buf[0x8000];        // +0x1C
    unsigned int m_nLen;        // +0x801C
    SReplayStream m_Stream;     // +0x8020
    bool  m_bEof;               // +0x8044
    bool  m_bDone;              // +0x8045
    char  _pad8046[2];
    unsigned int m_nFill;       // +0x8048
    int   m_n804C;              // +0x804C

    CReplayReader();
    virtual float GetTime();                                // 0
    virtual int SendNetChunk(int a, int size, unsigned char reliable, unsigned char machine);  // 1
    virtual void GetChunk(int *data, int *size, unsigned char *machine);   // 2
    virtual ~CReplayReader() { Close(); }                   // 3
    virtual void Advance(float dt);                         // 4
    virtual bool Open(char *name);                          // 5
    virtual bool Close();                                   // 6
    virtual void SetTime(float t);                          // 7
    virtual void SetOffset(float t);                        // 8
    virtual bool IsEof();                                   // 9
    virtual void NextFile();                                // 10
    virtual void Fill();                                    // 11
    virtual bool ReadChunk();                               // 12
    virtual int GetN804C();                                 // 13
    virtual bool GetChunkTime(float *a, float *b);          // 14
};

// (twenty-third pass: the reader's small members in address order, ahead of Close, as the original
// emits them; they used to follow ReadChunk.  docs/multiplayer.md)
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
        return m_pChunk->m_Data.m_fEnd - (m_pChunk->m_Data.m_fStart - m_Timer.m_fOffset);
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
int CReplayReader::SendNetChunk(int a, int size, unsigned char reliable, unsigned char machine)
{
    Trace("CReplayReader: SendNetChunk: Active controllers found. This function should not be called.");
    Trace("_size=%u _bReliable=%d _MachineID=%d", size, reliable, machine);
    return 1;
}

// FUNCTION: MULTIPLAYER 0x1000b200
int CReplayReader::GetN804C()
{
    return m_n804C;
}

// (twenty-fourth pass: defined before Close, the first deleter of a chunk, so ??_GSReplayChunk gets its IL
// here and is compiled in place before Close and GetChunk; ReadChunk itself waits for ??_G and
// SChunkData::Serialize and is compiled in the end phase, after the inline ~SReplayChunk, which it inlines
// with the nested `delete m_pNext` left as the ??_G call, as the original has it.  The original emits it
// after Open, ours at the end of the object: docs/cl-emission-order.md, "A destructor compiled after its
// in-place callers")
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
void CReplayReader::GetChunk(int *data, int *size, unsigned char *machine)
{
    Fill();
    if (m_pBuf) {
        delete m_pBuf;
        m_pBuf = 0;
    }
    if (m_pChunk && m_pChunk->m_Data.m_fStart <= m_Timer.m_fOffset) {
        m_pBuf = m_pChunk->m_Data.m_pData;
        *data = (int)m_pBuf;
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

// (twenty-fourth pass: `inline`, defined after its in-place callers: ??_G, Close and GetChunk are compiled
// before it and call it, ReadChunk after it and inlines it.  The `d` local is FITTED (form required by
// the code): ReadChunk's inlined copy keeps &c->m_Data, Serialize's `this`, in ebx for the data pointer)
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
    m_n804C = 0;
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
    if (!ok) {
        Close();
        return false;
    }
    m_n804C = head.m_nValue;
    return true;
}



// --- the writer ---

class CReplayWriter : public IReplaySource
{
public:
    STimer m_Timer;             // +0x04
    FILE *m_pFile;              // +0x0C
    char  m_Buf[0x8000];        // +0x10
    char  m_Name[0x100];        // +0x8010
    SReplayStream m_Stream;     // +0x8110
    bool  m_bClosed;            // +0x8134
    bool  m_bStabLost;          // +0x8135 (stage 2, A2-MP-02: a chunk was dropped or a write / flush failed since
                                //  Open; in the padding: Master.cpp allocates the original's 0x8138 bytes)

    CReplayWriter();

    virtual float GetTime();                                // 0
    virtual int SendNetChunk(int a, int size, unsigned char reliable, unsigned char machine);  // 1
    virtual void GetChunk(int *data, int *size, unsigned char *machine);   // 2
    virtual ~CReplayWriter() { Close(); }                   // 3
    virtual void Advance(float dt);                         // 4
    virtual bool Open(char *name, int value, bool append);  // 5
    virtual bool Close();                                   // 6
    virtual void SetTime(float t);                          // 7
    virtual void SetOffset(float t) { m_Timer.m_fOffset = t; }   // 8 (ICF: 0x1000c080)
    virtual bool IsClosed();                                // 9
    virtual bool Save(FILE *f);                             // 10
    virtual bool SaveAs(char *name);                        // 11
    virtual FILE *SetFile(FILE *f);                         // 12
    virtual char *GetName();                                // 13
    // stage 2 (new slots; PageModes.cpp's IReplayWriterRunView):
    virtual int StabState();                                // 14 A2-MP-02
    virtual void StabCapture(int op);                       // 15 A2-MP-04
};
typedef char StabReplayWriterFits[sizeof(CReplayWriter) <= 0x8138 ? 1 : -1];   // Master.cpp's view allocates 0x8138 bytes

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
            SendNetChunk((int)(s_stabCap + i + 3), size, 0, (unsigned char)s_stabCap[i]);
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
void CReplayWriter::GetChunk(int *data, int *size, unsigned char *machine)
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
// (block order: the original keeps the "ab" fopen argument out of line and the strcpy tail last)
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
// (6 bytes: the fwrite arguments' scratch registers; ours eax/ecx/edx for file/pos/buffer, the original
// edx/eax/ecx; a cast, a FILE * local, m_Buf for the buffer and a stream helper tried)
int CReplayWriter::SendNetChunk(int data, int size, unsigned char reliable, unsigned char machine)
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
            StabCapAdd((void *)data, (unsigned int)size, machine);  // A2-MP-04 (only between StabCapture 1 and 3)
    }
    if (!ok) {
        m_bClosed = true;
        STAB_DO(m_bStabLost = true)     // A2-MP-02: a chunk of this file is missing
        return 0;
    }
    return 1;
}

// --- the replay file converter (.CRT$XCU slot 13) ---

class IReplayConverter
{
public:
    virtual ~IReplayConverter() {}
    virtual int Convert(FILE *in, FILE *out) = 0;           // 1
    virtual int ConvertFile(char *src, char *dst) = 0;      // 2
};

class CReplayConverter : public IReplayConverter
{
public:
    CReplayConverter();
    virtual int Convert(FILE *in, FILE *out);
    virtual int ConvertFile(char *src, char *dst);
};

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

// 0x1000be70 (not annotated: byte-identical to the base's implicit constructor but for the
// vftable, which this TU also emits, so sh3match cannot bind it)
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
    m_sz10[0] = 0;
    m_b20 = true;
    m_b21 = false;
    m_b22 = false;
    m_n28 = 0;
    m_nId = -1;
    m_bLeft = false;
    m_b24 = false;
    m_nOwner = -1;
}

// FUNCTION: MULTIPLAYER 0x1000bec0
CPageRecord::CPageRecord()
{
    m_szName[0] = 0;
    m_szDesc[0] = 0;
    m_szA1[0] = 0;
    m_sz173[0] = 0;
    m_szPassword[0] = 0;
    m_sz133[0] = 0;
    m_b183 = false;
    m_n184 = 0;
    m_nMaxPlayers = 8;
    m_n18C = 0;
    m_b190 = false;
    m_b191 = false;
    m_n194 = 0;
    m_n198 = 0;
    m_nId = -1;
    m_n19C = 0;
    m_n1A0 = 0;
}

// The session description string the lobby carries: "<u> <mode> <type> $<host name>$<text>$".
// FUNCTION: MULTIPLAYER 0x1000bf30
bool CPageRecord::Format()
{
    sprintf(m_szDesc, "%u %d %d $%s$%s$", m_n18C, m_n194, m_n198, m_sz173, m_sz133);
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
    STAB_RETV(strlen(p) >= sizeof m_sz173 || strlen(q) >= sizeof m_sz133, false) m_n18C = a;    // MP-01: a field longer than its member marks the session bad
    m_n194 = b;
    m_n198 = c;
    strcpy(m_sz173, p);
    strcpy(m_sz133, q);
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
