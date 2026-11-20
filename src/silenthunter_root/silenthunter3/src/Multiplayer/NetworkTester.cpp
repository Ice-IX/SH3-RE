// NetworkTester.cpp - the "Network.Tester.1" render controller and its test message CNTMessage
// (Multiplayer.act, 0x100091e0-0x1000a76f; no __FILE__ string: the file name is a reconstruction).
// The tester posts CNTMessages on four "bars" (reliable/unreliable, static/dynamic) and plots
// what arrives; the messages carry four equal values that the receiver checks.
// Runtime class 0x1005f968 (dynamic initializer 0x1004d900), CNTMessage's creator 0x1005812c
// (.data, registered by 0x1004d940).  No /GS (docs/multiplayer.md).
//
// A developer stress test of MessageNet: the session server ("Master" on the page) sends, every
// frame, two static messages with a dispatch rate of 0.2 (bars 0, 1: reliable / unreliable) and
// the static message arrays with rate 5 (bars 2, 3); every machine also sends 1..100 empty
// messages.  The value carried is the messenger time / 15 s folded into a -1..1 saw tooth, so
// the received level should follow the sent one.  m_Size counts the messages sent on a bar, so
// "SENT" minus "RECEIVED" is the number dropped.  Which of 0x100/no flag means reliable is taken
// from the page's labels.
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "MultiplayerShared.h"
#include "MPStream.h"
#include <math.h>

using namespace MsgNet;

#define NETWORKTESTER_CLASSID 0x0654F669
#define CNTMESSAGE_TYPE       0x1A4E
#define NETWORKTESTER_MSGS    4000
#define NETWORKTESTER_FRAMES  924
#define MP_VK_F9              0x78

// The object creator of a message (statically initialised, registered by the dynamic
// initializer), as SH3Collisions' TColCreator.   // FITTED name
template <class T, unsigned short ID>
class TMPCreator : public IObjectCreator
{
public:
    TMPCreator() { Register(this); }
    virtual ~TMPCreator() { UnRegister(ID); }
    virtual unsigned short GetType() { return ID; }
    virtual char const *GetName() { return T::GetStaticName(); }
    virtual IBaseObject *CreateObject() { return new T(false); }
    virtual void vf03() {}
    virtual IObjectCreator *GetCreator() { return &T::s_creator; }
    static void operator delete(void *p) { EngFree(p); }
};

// The test message (0xBC bytes).
class CNTMessage : public CMessage
{
public:
    float         m_Values[36];     // +0x24  [0..3] carry the same value
    char          m_Bar;            // +0xB4  0..3, -1: none
    unsigned int  m_Size;           // +0xB8  payload size

    static const char *GetStaticName() { return "CNTMessage"; }
    static TMPCreator<CNTMessage, CNTMESSAGE_TYPE> s_creator;

    CNTMessage(bool bStatic) : CMessage(bStatic) {}
    virtual ~CNTMessage() {}
    virtual unsigned short GetObjectType();
    virtual unsigned int GetPhysicalDest();
    virtual void Serialize(CMsgStream *s);
    static void operator delete(void *p) { EngFree(p); }
};

class NetworkTester : public sRenderController, public IBaseObject
{
public:
    float        m_LastVal[5];      // +0x44  last value received per bar ([4]: the value sent)
    unsigned int m_Recv[5];         // +0x58  messages received per bar
    unsigned int m_MaxSize[5];      // +0x6C  biggest payload per bar
    unsigned int m_RecvPerFrame[NETWORKTESTER_FRAMES];   // +0x80
    unsigned int m_SentPerFrame[NETWORKTESTER_FRAMES];   // +0xEF0
    int          m_nFrame;          // +0x1D60
    int          m_n1D64;           // +0x1D64
    bool         m_b1D68;           // +0x1D68
    bool         m_bObjectServer;   // +0x1D69
    bool         m_bServer;         // +0x1D6A
    SIDNet       m_ID;              // +0x1D6C
    CNTMessage  *m_pMsgA;           // +0x1D70
    CNTMessage  *m_pMsgB;           // +0x1D74
    CNTMessage  *m_MsgsA[NETWORKTESTER_MSGS];   // +0x1D78
    CNTMessage  *m_MsgsB[NETWORKTESTER_MSGS];   // +0x5BF8
    CNTMessage  *m_MsgsC[NETWORKTESTER_MSGS];   // +0x9A78

    NetworkTester(sRuntimeInstance **list);
    virtual ~NetworkTester();
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool render);
    virtual void AfterRender(sCamera *cam, Transform3D *tr, bool render) {}
    virtual void DrawLevel(sCamera *cam, float level, int row, unsigned int color);
    virtual void WriteLine(sCamera *cam, char *text, int row, unsigned int color);
    virtual void DrawGraph(sCamera *cam, unsigned int *values, int frame, int total, unsigned int color, char *text, int y);
    virtual void DrawBar(sCamera *cam, int x, int y, unsigned int value, unsigned int max, unsigned int color);
    virtual unsigned int LerpColor(unsigned int c0, unsigned int c1, float t);

    // IBaseObject
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual unsigned short GetObjectType();
    virtual SIDNet &GetID();
    virtual bool HandleMessage(IBaseObject *sender);
};

class NetworkTesterClass : public CRuntimeProps
{
public:
    NetworkTesterClass() { ExportClass("Network.Tester.1", "Network Tester runtime", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return NETWORKTESTER_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == NETWORKTESTER_CLASSID || sAutoList::IsKindOf(classID); }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new NetworkTester(list);
    }
};

NetworkTesterClass g_NetworkTesterClass;       // 0x1005f968
// The number of static messages posted per frame on bars 2 and 3 (.data 0x10058124, 0x10058128;
// FITTED names).
static int g_nStaticA = 1;
static int g_nStaticB = 1;
TMPCreator<CNTMessage, CNTMESSAGE_TYPE> CNTMessage::s_creator;    // 0x1005812c

// FUNCTION: MULTIPLAYER 0x10009220
NetworkTester::~NetworkTester()
{
    TIDManager<IBaseObject> *mgr = GetDefaultIDManager();
    if (mgr)
        mgr->ReleaseID(m_ID);
    m_pMsgA->m_bStatic = false;
    m_pMsgB->m_bStatic = false;
    m_pMsgA->DeleteMe();
    m_pMsgB->DeleteMe();
    for (int i = 0; i < NETWORKTESTER_MSGS; i++) {
        if (m_MsgsA[i]) {
            m_MsgsA[i]->m_bStatic = false;
            m_MsgsA[i]->DeleteMe();
        }
        if (m_MsgsB[i]) {
            m_MsgsB[i]->m_bStatic = false;
            m_MsgsB[i]->DeleteMe();
        }
        if (m_MsgsC[i]) {
            m_MsgsC[i]->m_bStatic = false;
            m_MsgsC[i]->DeleteMe();
        }
    }
}

// Ctrl+F9 toggles the page.  Every frame the server posts the two static messages (bars 0, 1) and the
// static message arrays (bars 2, 3), and every machine posts 1..100 dynamic messages; the value sent
// is the messenger's time scaled to a saw tooth.
// FUNCTION: MULTIPLAYER 0x10009300
void NetworkTester::Action(float dt)
{
    sInput *in = sInput::Input;
    if (in->keys[MP_VK_F9] > in->prevKeys[MP_VK_F9] && in->keys[MP_VK_CONTROL] != 0.0f)
        m_b1D68 = !m_b1D68;
    IMessenger *messenger = GetDefaultMessenger();
    if (!messenger) {
        Trace("CNetworkTester: Action(): No messenger!");
        return;
    }
    m_nFrame++;
    m_n1D64++;
    if (m_nFrame >= NETWORKTESTER_FRAMES)
        m_nFrame = 0;
    if (m_n1D64 >= NETWORKTESTER_FRAMES)
        m_n1D64 = 0;
    m_RecvPerFrame[m_nFrame] = 0;
    m_SentPerFrame[m_n1D64] = 0;
    m_LastVal[4] = ((IMessengerStats *)messenger)->GetTime() * (1.0f / 15.0f);
    int n = (int)m_LastVal[4];
    if (m_LastVal[4] == n)
        n--;
    n = n / 2 * 2 + 1;
    m_LastVal[4] -= n;
    int i;
    if (m_bServer) {
        for (i = 0; i < 4; i++)
            m_LastVal[i] = m_LastVal[4];
        m_pMsgA->m_To = m_ID;
        m_pMsgA->m_Bar = 0;
        m_pMsgA->m_Values[0] = m_LastVal[0];
        m_pMsgA->m_Values[1] = m_LastVal[0];
        m_pMsgA->m_Values[2] = m_LastVal[0];
        m_pMsgA->m_Values[3] = m_LastVal[0];
        m_pMsgA->m_Flags |= 0x100;
        m_pMsgA->m_DispatchRate = 0.2f;
        m_pMsgB->m_To = m_ID;
        m_pMsgB->m_Bar = 1;
        m_pMsgB->m_Values[0] = m_LastVal[1];
        m_pMsgB->m_Values[1] = m_LastVal[1];
        m_pMsgB->m_Values[2] = m_LastVal[1];
        m_pMsgB->m_Values[3] = m_LastVal[1];
        m_pMsgB->m_DispatchRate = 0.2f;
        m_pMsgA->m_Size = ++m_MaxSize[0];
        m_pMsgB->m_Size = ++m_MaxSize[1];
        messenger->Post(m_pMsgA, 0, 0);
        messenger->Post(m_pMsgB, 0, 0);
        m_SentPerFrame[m_n1D64] += 2;
        if (!m_MsgsA[0] || !(m_MsgsA[0]->m_Flags & 0x80)) {
            for (i = 0; i < g_nStaticA; i++) {
                m_MsgsA[i]->m_To = m_ID;
                m_MsgsA[i]->m_Bar = 2;
                m_MsgsA[i]->m_Values[0] = m_LastVal[2];
                m_MsgsA[i]->m_Values[1] = m_LastVal[2];
                m_MsgsA[i]->m_Values[2] = m_LastVal[2];
                m_MsgsA[i]->m_Values[3] = m_LastVal[2];
                m_MsgsA[i]->m_Flags |= 0x100;
                m_MsgsA[i]->m_DispatchRate = 5.0f;
                m_MsgsA[i]->m_Size = ++m_MaxSize[2];
                messenger->Post(m_MsgsA[i], 0, 0);
                m_SentPerFrame[m_n1D64]++;
            }
        }
        if (!m_MsgsB[0] || !(m_MsgsB[0]->m_Flags & 0x80)) {
            for (i = 0; i < g_nStaticB; i++) {
                m_MsgsB[i]->m_To = m_ID;
                m_MsgsB[i]->m_Bar = 3;
                m_MsgsB[i]->m_Values[0] = m_LastVal[3];
                m_MsgsB[i]->m_Values[1] = m_LastVal[3];
                m_MsgsB[i]->m_Values[2] = m_LastVal[3];
                m_MsgsB[i]->m_Values[3] = m_LastVal[3];
                m_MsgsB[i]->m_DispatchRate = 5.0f;
                m_MsgsB[i]->m_Size = ++m_MaxSize[3];
                messenger->Post(m_MsgsB[i], 0, 0);
                m_SentPerFrame[m_n1D64]++;
            }
        }
    }
    if (!m_MsgsC[0] || !(m_MsgsC[0]->m_Flags & 0x80)) {
        unsigned int count = Random32() % 100 + 1;
        for (unsigned int k = 0; k < count; k++) {
            m_MsgsC[k]->m_To = m_ID;
            m_MsgsC[k]->m_Bar = -1;
            m_MsgsC[k]->m_Values[0] = 0;
            m_MsgsC[k]->m_Values[1] = 0;
            m_MsgsC[k]->m_Values[2] = 0;
            m_MsgsC[k]->m_Values[3] = 0;
            m_MsgsC[k]->m_DispatchRate = 5.0f;
            m_MsgsC[k]->m_Size = 0;
            messenger->Post(m_MsgsC[k], 0, 0);
            m_SentPerFrame[m_n1D64]++;
        }
    }
}

// FUNCTION: MULTIPLAYER 0x100097b0
int NetworkTester::Message(int msg, unsigned int p1, unsigned int p2)
{
    return sRenderController::Message(msg, p1, p2);
}

// FUNCTION: MULTIPLAYER 0x100097c0
void NetworkTester::DrawLevel(sCamera *cam, float level, int row, unsigned int color)
{
    cam->BeginLines(false);
    unsigned int c = LerpColor(color, 0xFFFFFFFF, level);
    float x1 = level * 924.0f + 50.0f;
    int y = 350 - row * 40;
    for (int i = 0; i < 20; i++, y++) {
        cam->MoveTo2D(50.0f, (float)y, color);
        cam->LineTo2D(x1, (float)y, c);
    }
    cam->EndLines();
}

// FUNCTION: MULTIPLAYER 0x10009870
void NetworkTester::WriteLine(sCamera *cam, char *text, int row, unsigned int color)
{
    cam->WriteText(50, 352 - row * 40, -1, text, color, -1);
}

// The history of one counter: its name with the maximum and the average, then one bar per frame,
// oldest first (the history is a ring; `frame` is the newest entry).
// FUNCTION: MULTIPLAYER 0x100098a0
void NetworkTester::DrawGraph(sCamera *cam, unsigned int *values, int frame, int total, unsigned int color, char *text, int y)
{
    char line[0x400];
    char stats[0x400];
    int x = 0;
    unsigned int max = values[0];
    unsigned int sum = values[0];
    int i;
    for (i = 1; i < total; i++) {
        if (values[i] > max)
            max = values[i];
        sum += values[i];
    }
    if (!max)
        max = 1;
    unsigned int avg = sum / total;
    strcpy(line, text);
    sprintf(stats, "  MAX=%u, AVG=%u", max, avg);
    strcat(line, stats);
    cam->WriteText(50, y, -1, line, color, -1);
    for (i = frame + 1; i < total; i++, x++)
        DrawBar(cam, 50 + x, y - 20, values[i], max, color);
    for (i = 0; i <= frame; i++, x++)
        DrawBar(cam, 50 + x, y - 20, values[i], max, color);
}

// FUNCTION: MULTIPLAYER 0x10009a50
void NetworkTester::DrawBar(sCamera *cam, int x, int y, unsigned int value, unsigned int max, unsigned int color)
{
    unsigned int pixels = value * 50 / max;
    if (value > max)
        Trace("Hmmm... bigger!!");
    cam->BeginLines(false);
    float fx = (float)x;
    cam->MoveTo2D(fx, (float)(y - 50), color);
    cam->LineTo2D(fx, (float)(pixels + y - 50), color);
    cam->EndLines();
}

// FUNCTION: MULTIPLAYER 0x10009af0
unsigned int NetworkTester::LerpColor(unsigned int c0, unsigned int c1, float t)
{
    unsigned int out;
    for (unsigned int i = 0; i < 4; i++)
        ((unsigned char *)&out)[i] = (unsigned char)((((unsigned char *)&c1)[i] - ((unsigned char *)&c0)[i]) * t
                                                     + ((unsigned char *)&c0)[i]);
    return out;
}

// FUNCTION: MULTIPLAYER 0x10009b40
unsigned short NetworkTester::GetObjectType()
{
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10009b50
SIDNet &NetworkTester::GetID()
{
    return m_ID;
}

// FUNCTION: MULTIPLAYER 0x10009b60
bool NetworkTester::HandleMessage(IBaseObject *sender)
{
    if (sender->GetObjectType() != CNTMESSAGE_TYPE) {
        Trace("CNT: Error. Unknown message received.");
        return false;
    }
    m_RecvPerFrame[m_nFrame]++;
    CNTMessage *msg = (CNTMessage *)sender;
    if (msg->m_Bar == -1)
        return true;
    if (msg->m_Bar < 0 || msg->m_Bar >= 4) {
        Trace("CNT: Bad parameter received at message 0x%X (BAR=%d)", CNTMESSAGE_TYPE, msg->GetObjectType());
        return true;
    }
    m_LastVal[msg->m_Bar] = msg->m_Values[0];
    m_Recv[msg->m_Bar]++;
    m_MaxSize[msg->m_Bar] = m_MaxSize[msg->m_Bar] > msg->m_Size ? m_MaxSize[msg->m_Bar] : msg->m_Size;
    for (int i = 0; i < 3; i++)
        for (int j = i + 1; j < 4; j++)
            if (msg->m_Values[i] != msg->m_Values[j]) {
                Trace("CNT: Error. Message has different values:");
                for (int k = 0; k < 4; k++)
                    Trace("CNT: VAL[%d]=%f", k, msg->m_Values[k]);
                return true;
            }
    return true;
}

// FUNCTION: MULTIPLAYER 0x10009ca0
void *NetworkTester::GetInterface(unsigned int iid, unsigned short role)
{
    return 0;
}

// FUNCTION: MULTIPLAYER 0x10009cb0
// (ICF: also the creator's GetType)
unsigned short CNTMessage::GetObjectType()
{
    return CNTMESSAGE_TYPE;
}

// FUNCTION: MULTIPLAYER 0x10009cc0
unsigned int CNTMessage::GetPhysicalDest()
{
    return 1;
}

// FUNCTION: MULTIPLAYER 0x10009d90
NetworkTester::NetworkTester(sRuntimeInstance **list) : sRenderController(list)
{
    TIDManager<IBaseObject> *mgr = GetDefaultIDManager();
    if (mgr) {
        SIDNet id = mgr->RegisterObject(this);
        m_ID = id;
        m_bObjectServer = mgr->IsObjectServer();
        m_bServer = ((IIDManagerServer *)mgr)->IsServer();
    } else {
        m_ID.SetNil();
        m_bObjectServer = true;
        m_bServer = true;
    }
    running = true;
    for (int i = 0; i < 5; i++) {
        m_LastVal[i] = 0;
        m_Recv[i] = 0;
        m_MaxSize[i] = 0;
    }
    m_b1D68 = false;
    m_pMsgA = new CNTMessage(true);
    m_pMsgB = new CNTMessage(true);
    for (int i = 0; i < NETWORKTESTER_MSGS; i++) {
        m_MsgsA[i] = 0;
        m_MsgsB[i] = 0;
        m_MsgsC[i] = 0;
    }
    for (int i = 0; i < NETWORKTESTER_MSGS; i++) {
        m_MsgsA[i] = new CNTMessage(true);
        m_MsgsB[i] = new CNTMessage(true);
        m_MsgsC[i] = new CNTMessage(true);
    }
    m_nFrame = 0;
    m_n1D64 = 0;
    for (int i = 0; i < NETWORKTESTER_FRAMES; i++) {
        m_RecvPerFrame[i] = 0;
        m_SentPerFrame[i] = 0;
    }
}

// The statistics page: the role, one level per bar, the counters per bar and the two histories.
// FUNCTION: MULTIPLAYER 0x1000a010
bool NetworkTester::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (m_b1D68) {
        unsigned int colors[5] = { 0xFFFFFFFF, 0xFF0000FF, 0x00FF00FF, 0x0000FFFF, 0x00FFFFFF };
        char line[0x400];
        char title[0x400];
        char stats[4][0x400];
        strcpy(title, "Network Tester: ");
        if (m_bServer)
            strcat(title, "Master, ");
        else
            strcat(title, "Slave, ");
        if (m_bObjectServer)
            strcat(title, "Server.");
        else
            strcat(title, "Client.");
        WriteLine(cam, title, 0, 0xFFFFFFFF);
        int i;
        for (i = 0; i < 5; i++)
            DrawLevel(cam, (float)fabs(m_LastVal[i]), i + 1, colors[i]);
        for (i = 0; i < 4; i++) {
            if (m_MaxSize[i] == 0)
                m_MaxSize[i] = 1;
            sprintf(stats[i], " --- RECEIVED: %lu  SENT: %lu DROPPED: %lu %%DROPPED: %.2f%%", m_Recv[i], m_MaxSize[i],
                    m_MaxSize[i] - m_Recv[i], (float)(m_MaxSize[i] - m_Recv[i]) / (float)m_MaxSize[i] * 100.0f);
        }
        strcpy(line, "RELIABLE,   STATIC,  Dispatch Rate>0 ");
        strcat(line, stats[0]);
        WriteLine(cam, line, 1, 0xFF);
        strcpy(line, "UNreliable, STATIC,  Dispatch Rate>0 ");
        strcat(line, stats[1]);
        WriteLine(cam, line, 2, 0xFF);
        strcpy(line, "RELIABLE,   DYNAMIC, NO Dispatch Rate ");
        strcat(line, stats[2]);
        WriteLine(cam, line, 3, 0xFF);
        strcpy(line, "UNreliable, DYNAMIC, NO Dispatch Rate ");
        strcat(line, stats[3]);
        WriteLine(cam, line, 4, 0xFF);
        DrawGraph(cam, m_RecvPerFrame, m_nFrame, NETWORKTESTER_FRAMES, 0xFFFF, "Read per frame:", 550);
        DrawGraph(cam, m_SentPerFrame, m_n1D64, NETWORKTESTER_FRAMES, 0xFF0000FF, "Write per frame:", 450);
    }
    return true;
}

// The message stream's big-endian dword writer (MPStream.h; the TU's only out-of-line stream helper).
// FUNCTION: MULTIPLAYER 0x1000a3f0
bool CMPStream::WriteInt(unsigned int v)
{
    if (!Check(4))
        return false;
    unsigned char *p = buffer + pos;
    p[0] = ((unsigned char *)&v)[3];
    p[1] = ((unsigned char *)&v)[2];
    p[2] = ((unsigned char *)&v)[1];
    p[3] = ((unsigned char *)&v)[0];
    pos += 4;
    return true;
}

// The stream's dword helpers inlined (FITTED: TU-local copies of CMPStream::WriteInt/ReadInt; the
// original inlines both here while WriteInt also has an out-of-line copy).
static __forceinline bool WriteIntI(CMPStream *s, unsigned int v)
{
    if (!s->Check(4))
        return false;
    unsigned char *p = s->buffer + s->pos;
    p[0] = ((unsigned char *)&v)[3];
    p[1] = ((unsigned char *)&v)[2];
    p[2] = ((unsigned char *)&v)[1];
    p[3] = ((unsigned char *)&v)[0];
    s->pos += 4;
    return true;
}

static __forceinline bool ReadIntI(CMPStream *s, void *v)
{
    if (s->error)
        return false;
    if (s->pos + 4 > s->size) {
        s->error = true;
        return false;
    }
    unsigned int x = *(unsigned int *)(s->buffer + s->pos);
    ((unsigned char *)v)[0] = ((unsigned char *)&x)[3];
    ((unsigned char *)v)[1] = ((unsigned char *)&x)[2];
    ((unsigned char *)v)[2] = ((unsigned char *)&x)[1];
    ((unsigned char *)v)[3] = ((unsigned char *)&x)[0];
    s->pos += 4;
    return true;
}

static __forceinline void SerializeIntI(CMPStream *s, void *v)
{
    if (s->writing)
        WriteIntI(s, *(unsigned int *)v);
    else
        ReadIntI(s, v);
}

// The four float values go through a float by-value helper (FITTED form, twenty-fourth pass: the value is
// copied into the parameter slot before the error test, the error flag is reloaded per path and the bytes
// are reloaded from that slot, as in the original; the original's per-field read locals and the constant
// order (4 in ebp before true in bl) come from the `while` loop, which cl unrolls).
static __forceinline bool WriteFloatI(CMPStream *s, float v)
{
    return WriteIntI(s, *(unsigned int *)&v);
}

static __forceinline void SerializeFloatI(CMPStream *s, float *v)
{
    if (s->writing)
        WriteFloatI(s, *v);
    else
        ReadIntI(s, v);
}

// FUNCTION: MULTIPLAYER 0x1000a470
void CNTMessage::Serialize(CMsgStream *st)
{
    CMPStream *s = (CMPStream *)st;
    s->SerializeShort((short *)&m_To.id);
    s->SerializeByte(&m_To.machine);
    s->SerializeByte((unsigned char *)&m_Bar);
    int i = 0;
    while (i < 4)
        SerializeFloatI(s, &m_Values[i++]);
    SerializeIntI(s, &m_Size);
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: MULTIPLAYER 0x100091e0
// NetworkTesterClass::GetClassID
// FUNCTION: MULTIPLAYER 0x100091f0
// NetworkTesterClass::IsKindOf
// FUNCTION: MULTIPLAYER 0x1000a440
// NetworkTesterClass::CreateInstance
// FUNCTION: MULTIPLAYER 0x100092f0
// NetworkTester::AfterRender
// FUNCTION: MULTIPLAYER 0x10009ff0
// ??_GNetworkTester
// FUNCTION: MULTIPLAYER 0x1000a3c0
// ??_GCNTMessage
// FUNCTION: MULTIPLAYER 0x10009ce0
// TMPCreator<CNTMessage>::GetName
// FUNCTION: MULTIPLAYER 0x10009cf0
// TMPCreator<CNTMessage>::CreateObject
// FUNCTION: MULTIPLAYER 0x10009cd0
// TMPCreator<CNTMessage>::GetCreator
// FUNCTION: MULTIPLAYER 0x10009d30
// ??_GTMPCreator<CNTMessage>
// FUNCTION: MULTIPLAYER 0x1004d900
// dynamic initializer of g_NetworkTesterClass
// FUNCTION: MULTIPLAYER 0x1004de30
// atexit destructor thunk of g_NetworkTesterClass
// FUNCTION: MULTIPLAYER 0x1004d940
// dynamic initializer of CNTMessage::s_creator
// FUNCTION: MULTIPLAYER 0x1004de40
// atexit destructor thunk of CNTMessage::s_creator
// FUNCTION: MULTIPLAYER 0x10009d70
// adjustor thunk of ??_GNetworkTester (IBaseObject)
// FUNCTION: MULTIPLAYER 0x10009d80
// adjustor thunk of ??_GCNTMessage (IMessage)
