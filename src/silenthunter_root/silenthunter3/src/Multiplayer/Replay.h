// Replay.h - the replay recorder, reader and writer of the multiplayer controllers (reconstruction; the
// original header is not attested; the names are ours).  Replay.cpp defines the members; the master creates
// them (Master.cpp: m_pReader, m_pWriterA/B) and the pages
// drive them (Pages.cpp, PageNetSession.cpp, PageModes.cpp).
#ifndef MULTIPLAYER_REPLAY_H
#define MULTIPLAYER_REPLAY_H

#include <stdio.h>

struct SReplayChunk;            // the reader's chunk list (Replay.cpp)

// The sources of replay chunks (the reader and the writer below, the client) and the mux itself are
// MessageNet's transports (MsgNet::INetTransport).
#include "../MessageNet/IMessageNet.h"

// A byte stream as MsgNet::CMsgStream (0x24 bytes here).
struct SReplayStream
{
    void          *m_pOwner;    // +0x00
    unsigned char *buffer;      // +0x04
    unsigned int   size;        // +0x08
    unsigned int   pos;         // +0x0C
    bool           writing;     // +0x10
    char           _pad11[3];
    int            m_nDepth;    // +0x14  the nesting depth of Begin / End
    bool           error;       // +0x18
    char           _pad19[3];
    int            m_nSavedPos; // +0x1C  the position saved by the outermost Begin
    bool           m_bSavedError; // +0x20  the error flag saved by it
    char           _pad21[3];

    SReplayStream() { m_pOwner = 0; error = true; }
    void Reset()
    {
        pos = 0;
        writing = true;
        error = false;
        m_nDepth = 0;
    }
    void Init(void *b, unsigned int n, bool w)
    {
        buffer = (unsigned char *)b;
        size = n;
        writing = w;
        pos = 0;
        m_nDepth = 0;
        error = false;
    }
    // a nested read: the outermost one saves the position and the error flag ...
    void Begin()
    {
        if (m_nDepth++ == 0) {
            m_bSavedError = error;
            m_nSavedPos = pos;
        }
    }
    // ... and the end of the outermost one rolls back to them after an error
    void End()
    {
        if (m_nDepth && --m_nDepth == 0 && error) {
            error = m_bSavedError;
            pos = m_nSavedPos;
        }
    }
};

// The recorder: up to three sources, one active.
class CReplayMux : public MsgNet::INetTransport
{
public:
    char            m_Buffer[0x4000];       // +0x0004
    SReplayStream   m_StreamA;              // +0x4004
    SReplayStream   m_StreamB;              // +0x4028
    SReplayStream   m_StreamC;              // +0x404C
    SReplayStream   m_StreamD;              // +0x4070
    MsgNet::INetTransport  *m_pSourceA;             // +0x4094
    MsgNet::INetTransport  *m_pSourceB;             // +0x4098
    MsgNet::INetTransport  *m_pSourceC;             // +0x409C
    unsigned char   m_nMachine;             // +0x40A0 the local machine number (the ID manager's)

    CReplayMux();
    virtual float GetTime();                                // 0
    virtual int SendNetChunk(void *data, unsigned int size, bool reliable, unsigned char machine);  // 1
    virtual void GetChunk(void **data, unsigned int *size, unsigned char *machine);   // 2
    virtual ~CReplayMux() {}                                // 3
    virtual void SetSourceA(MsgNet::INetTransport *s);              // 4
    virtual void SetSourceB(MsgNet::INetTransport *s);              // 5
    virtual void SetSourceC(MsgNet::INetTransport *s);              // 6
    virtual void ClearSourceA();                            // 7
    virtual void ClearSourceB();                            // 8
    virtual void ClearSourceC();                            // 9
    virtual void SetMachine(unsigned char machine);                        // 10
    virtual unsigned char GetMachine();                      // 11
    virtual int Write(intptr_t data, int size, bool a, unsigned char machine, bool b, bool c, bool d);  // 12
};

// The play time of the reader and the writer (our view), in seconds: both advance together; the
// pages set them apart when a recording is continued from a save.
struct STimer
{
    float m_fTime;
    float m_fOffset;

    STimer() { m_fOffset = 0; m_fTime = 0; }
    void Reset() { m_fOffset = 0; m_fTime = 0; }
};

// The reader.
class CReplayReader : public MsgNet::INetTransport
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
    int   m_nSeed;              // +0x804C

    CReplayReader();
    virtual float GetTime();                                // 0
    virtual int SendNetChunk(void *data, unsigned int size, bool reliable, unsigned char machine);  // 1
    virtual void GetChunk(void **data, unsigned int *size, unsigned char *machine);   // 2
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
    virtual int GetSeed();                                 // 13
    virtual bool GetChunkTime(float *a, float *b);          // 14
};

// The writer.
class CReplayWriter : public MsgNet::INetTransport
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
    virtual int SendNetChunk(void *data, unsigned int size, bool reliable, unsigned char machine);  // 1
    virtual void GetChunk(void **data, unsigned int *size, unsigned char *machine);   // 2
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
    // stage 2 (new slots; PageModes.cpp uses them):
    virtual int StabState();                                // 14 A2-MP-02
    virtual void StabCapture(int op);                       // 15 A2-MP-04
};

// The replay file converter (.CRT$XCU slot 13).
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
extern CReplayConverter g_ReplayConverter;  // 0x1005f984 (Replay.cpp)

#endif
