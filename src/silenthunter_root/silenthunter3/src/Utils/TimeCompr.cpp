// TimeCompr.cpp - the time compression manager (Utils.dll 0x100063d0-0x10006c30): a static
// network object (MsgNet::CMessage) that holds the requested compression, the limits
// per cause (data/cfg: GetComprName/SetCompr) and the stop/resume listeners.
// /YuStdAfx.h (layouts/utils.py PCH_USERS): placement new is then a PCH inline whose IL comes
// after _Construct, which puts the list's head-node _Buynode() after remove as in the original.
#include "StdAfx.h"
#define KERNEL_DEFER_OPERATORS
#include "../Kernel/Kernel.h"
#include <list>
#include "../MessageNet/IMessageNet.h"
#include "UtilsInterfaces.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

#define COMPR_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define COMPR_MAX(a, b) (((a) > (b)) ? (a) : (b))

#define NUM_COMPR 15

// The MessageNet stream helpers as Utils.dll's headers had them (inline; see
// SH3/Pages/NetSettings.h for sh3.exe's copies).
class CComprStream : public MsgNet::CMsgStream
{
public:
    bool ReadInt(void *v)
    {
        if (error)
            return false;
        if (pos + 4 > size) {
            error = true;
            return false;
        }
        unsigned int x = *(unsigned int *)(buffer + pos);
        ((unsigned char *)v)[0] = ((unsigned char *)&x)[3];
        ((unsigned char *)v)[1] = ((unsigned char *)&x)[2];
        ((unsigned char *)v)[2] = ((unsigned char *)&x)[1];
        ((unsigned char *)v)[3] = ((unsigned char *)&x)[0];
        pos += 4;
        return true;
    }
    bool WriteInt(unsigned int v);
    void SerializeInt(void *v)
    {
        if (writing)
            WriteInt(*(unsigned int *)v);
        else
            ReadInt(v);
    }
};

// The causes that can limit time compression; index = m_aCompr slot.  The names are the
// keys sh3.exe uses when it loads the limits (GetComprName/SetCompr).  0 TimeStop and
// 1 RealTime are presumably the "no compression" levels; 14 "Maximum" is the overall cap,
// restored as the current limit every frame (vf11).
struct SComprName
{
    int         id;
    char const *name;
};

static SComprName const s_ComprNames[NUM_COMPR] = {
    { 0, "TimeStop" }, { 1, "RealTime" }, { 2, "SoundEffects" }, { 3, "Particles" },
    { 4, "3DRender" }, { 5, "LandProximity" }, { 6, "CriticalDamage" }, { 7, "CrewEfficiency" },
    { 8, "HunterState" }, { 9, "PrayState" }, { 10, "RadioReport" }, { 11, "EnemyDetected" },
    { 12, "AirEnemyDetected" }, { 13, "CharacterAnim" }, { 14, "Maximum" },
};

// MsgNet::SIDNet as Utils.dll's header had it (inline constructor; IMessageNet.h's client view
// declares it noinline, which would call the import).
struct SComprID
{
    unsigned short id;
    unsigned char  machine;

    SComprID() { id = 0xFFFF; machine = 0xFF; }
};

class CTimeComprManager : public MsgNet::CMessage, public ITimeComprManager
{
public:
    float m_fPrevCompr;             // +0x28  compression of the last Update
    float m_fCompr;                 // +0x2C  requested compression
    float m_fPrevMax;               // +0x30  limit of the last Update
    float m_fMax;                   // +0x34  current limit (lowest limit of this frame's causes)
    float m_aCompr[NUM_COMPR];      // +0x38  limit per cause (time factor; 1.0 by default)
    float m_fFrameTime;             // +0x74  set by sh3.exe each frame (vf09); unit not visible here
    SComprID m_ID;                  // +0x78

    std::list<ITimeComprListener *> m_listeners; SH3_STL_PAD                 // +0x7C

    CTimeComprManager(bool bStatic);
    virtual ~CTimeComprManager()
    {
        m_listeners.clear();
    }

    // MsgNet::IBaseObject
    virtual unsigned short GetObjectType() { return 0xead6; }
    virtual MsgNet::SIDNet &GetID() { return *(MsgNet::SIDNet *)&m_ID; }
    // MsgNet::IMessage
    virtual unsigned int GetPhysicalDest() { return 1; }
    virtual void Serialize(MsgNet::CMsgStream *stream);
    virtual bool OnReceive(MsgNet::IMessenger *messenger);

    // ITimeComprManager
    virtual void Init();
    virtual void Release();
    virtual char const *GetComprName(int index);
    virtual void SetCompr(int index, float value);
    virtual float GetCompr(int index);
    virtual void vf06(int cmd, float value);
    virtual void SetTimeCompr(int mode, float factor);
    virtual int IsLimited();
    virtual void vf09(int t);
    virtual float GetFrameTime();
    virtual void vf11();
    virtual void vf12(int listener);
    virtual void vf13(int listener);
};

static CTimeComprManager s_TimeComprManager(true);

// FUNCTION: UTILS 0x10006430
ITimeComprManager *GetTimeComprManager()
{
    return &s_TimeComprManager;
}

// FUNCTION: UTILS 0x10006440
bool CTimeComprManager::OnReceive(MsgNet::IMessenger *messenger)
{
    return true;
}

// FUNCTION: UTILS 0x10006450
void CTimeComprManager::Release()
{
    m_fPrevCompr = m_fCompr = 1.0f;
    m_fPrevMax = m_fMax = 1.0f;
    MsgNet::GetDefaultIDManager()->ReleaseID(*(MsgNet::SIDNet *)&m_ID);
}

// FUNCTION: UTILS 0x10006480
char const *CTimeComprManager::GetComprName(int index)
{
    for (int i = 0; i < NUM_COMPR; i++)
        if (index == s_ComprNames[i].id)
            return s_ComprNames[i].name;
    return 0;
}

// FUNCTION: UTILS 0x100064b0
void CTimeComprManager::SetCompr(int index, float value)
{
    if (index < NUM_COMPR)
    {
        if (value < 0.0f)
            value = 0.0f;
        m_aCompr[index] = value;
    }
}

// FUNCTION: UTILS 0x100064e0
float CTimeComprManager::GetCompr(int index)
{
    if (index < NUM_COMPR)
        return m_aCompr[index];
    return m_fPrevCompr;
}

// Player commands.  Doubling/halving work on the integer part (from 0, "double" gives 1;
// halving 1 gives 0, i.e. a time stop).  Doubling is capped by the current limit.  Command
// 18 computes min(0, max(compr, value)) as compiled, which never exceeds 0.
// FUNCTION: UTILS 0x10006500
void CTimeComprManager::vf06(int cmd, float value)
{
    switch (cmd)
    {
    case 0:
        m_fCompr = 0;
        break;
    case 1:
        m_fCompr = 1.0f;
        break;
    case 18:
        m_fCompr = COMPR_MIN(0.0f, COMPR_MAX(m_fCompr, value));
        break;
    case 16:
        m_fCompr = m_fCompr == 0.0f ? 1.0f : (float)((int)m_fCompr * 2);
        if (m_fCompr > m_fMax)
            m_fCompr = m_fMax;
        break;
    case 17:
        m_fCompr = (float)((int)m_fCompr / 2);
        break;
    }
}

// Applies a cause for this frame: the limit drops to that cause's limit (mode 0..14) or to
// `factor` (mode 18), and the compression is clamped to it.  Limits only go down until the
// next vf11 resets them to "Maximum".
// FUNCTION: UTILS 0x10006620
void CTimeComprManager::SetTimeCompr(int mode, float factor)
{
    if (mode < NUM_COMPR)
        m_fMax = COMPR_MIN(m_fMax, m_aCompr[mode]);
    else if (mode == 18)
        m_fMax = COMPR_MIN(m_fMax, factor);
    m_fCompr = COMPR_MIN(m_fCompr, m_fMax);
}

// FUNCTION: UTILS 0x10006680
int CTimeComprManager::IsLimited()
{
    return m_fCompr < m_fMax;
}

// FUNCTION: UTILS 0x100066a0
void CTimeComprManager::vf09(int t)
{
    *(int *)&m_fFrameTime = t;
}

// FUNCTION: UTILS 0x100066b0
float CTimeComprManager::GetFrameTime()
{
    return m_fFrameTime;
}

#include "../Kernel/EngOperators.h"

inline bool CComprStream::WriteInt(unsigned int v)
{
    if (error)
        return false;
    if (pos + 4 > size) {
        error = true;
        return false;
    }
    unsigned char *p = buffer + pos;
    unsigned int x = v;
    p[0] = ((unsigned char *)&x)[3];
    p[1] = ((unsigned char *)&x)[2];
    p[2] = ((unsigned char *)&x)[1];
    p[3] = ((unsigned char *)&x)[0];
    pos += 4;
    return true;
}

// FUNCTION: UTILS 0x10006730
float GetTimeCompr(E_TimeCompr which)
{
    if (which < NUM_COMPR)
        return s_TimeComprManager.m_aCompr[which];
    return s_TimeComprManager.m_fPrevCompr;
}

// FUNCTION: UTILS 0x10006750
void CTimeComprManager::Init()
{
    m_fPrevCompr = m_fCompr = 1.0f;
    m_fPrevMax = m_fMax = 1.0f;
    m_fFrameTime = 0;
    MsgNet::SIDNet id = MsgNet::GetDefaultIDManager()->RegisterObject(this);
    m_ID.id = id.id;
    m_ID.machine = id.machine;
}

// Network form (multiplayer): the compression and the limit as big-endian 32-bit values.
// FUNCTION: UTILS 0x100067a0
void CTimeComprManager::Serialize(MsgNet::CMsgStream *stream)
{
    ((CComprStream *)stream)->SerializeInt(&m_fCompr);
    ((CComprStream *)stream)->SerializeInt(&m_fMax);
}

// End of frame: tells the listeners when the compression went to 0 (OnTimeStop) or left 0
// (OnTimeResume), remembers this frame's values and resets the limit to "Maximum".
// FUNCTION: UTILS 0x10006930
void CTimeComprManager::vf11()
{
    if (m_fPrevCompr != m_fCompr && (m_fPrevCompr == 0.0f || m_fCompr == 0.0f))
    {
        for (std::list<ITimeComprListener *>::iterator it = m_listeners.begin(); it != m_listeners.end(); ++it)
        {
            if (m_fCompr == 0.0f)
                (*it)->OnTimeStop();
            else
                (*it)->OnTimeResume();
        }
    }
    m_fPrevCompr = m_fCompr;
    m_fPrevMax = m_fMax;
    m_fMax = m_aCompr[NUM_COMPR - 1];
}

// FUNCTION: UTILS 0x10006b40
void CTimeComprManager::vf13(int listener)
{
    m_listeners.remove(*(ITimeComprListener **)&listener);
}

// FUNCTION: UTILS 0x10006b50
CTimeComprManager::CTimeComprManager(bool bStatic) : MsgNet::CMessage(bStatic)
{
    m_fPrevCompr = m_fCompr = 1.0f;
    m_fPrevMax = m_fMax = 1.0f;
    for (int i = 0; i < NUM_COMPR; i++)
        m_aCompr[i] = 1.0f;
    m_fFrameTime = 0;
}

// FUNCTION: UTILS 0x10006c00
void CTimeComprManager::vf12(int listener)
{
    m_listeners.push_back(*(ITimeComprListener **)&listener);
}

// Compiler-generated / template / inline members:
// FUNCTION: UTILS 0x100063d0
// ?ReadInt@CComprStream@@QAE_NPAX@Z
// FUNCTION: UTILS 0x100066c0
// ??_GITimeComprManager@@UAEPAXI@Z
// FUNCTION: UTILS 0x100066e0
// ?WriteInt@CComprStream@@QAE_NI@Z
// FUNCTION: UTILS 0x100067f0
// ?clear@?$list@...
// FUNCTION: UTILS 0x10006830
// ?_Buynode@?$list@... (next, prev, value)
// FUNCTION: UTILS 0x100068c0
// ?_Incsize@?$list@...
// FUNCTION: UTILS 0x100069b0
// ?remove@?$list@...
// FUNCTION: UTILS 0x10006a10
// ?_Buynode@?$list@... (head)
// FUNCTION: UTILS 0x10006aa0
// ??1CTimeComprManager@@UAE@XZ
// FUNCTION: UTILS 0x10006af0
// ?GetObjectType@CTimeComprManager@@UAEGXZ
// FUNCTION: UTILS 0x10006b00
// ?GetID@CTimeComprManager@@UAEAAUSIDNet@MsgNet@@XZ
// FUNCTION: UTILS 0x10006b10
// ?GetPhysicalDest@CTimeComprManager@@UAEIXZ
// FUNCTION: UTILS 0x10006b20
// ??_E thunk (IMessage)
// FUNCTION: UTILS 0x10006b30
// ??_E thunk (ITimeComprManager)
// FUNCTION: UTILS 0x10006be0
// ??_GCTimeComprManager@@UAEPAXI@Z
