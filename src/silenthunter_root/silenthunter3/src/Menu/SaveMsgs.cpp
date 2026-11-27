// SaveMsgs.cpp -- sh3.exe 0x495200-0x4960af (TU boundaries: Menu/TU_MAP.md).
// The three messages posted with a saved game (SaveMessages, called by the barracks
// message's ISaveLoad::InstantSave): the game date/time, the gameplay (realism) settings
// and the AI officers settings.  Each message is built in three layers, like Mission/MisNet.h:
//   TSaveMsg<ID>              CMessage + net id (+0x24), the registered object type
//   TSaveNetMsg<BASE, DEST>   GetInterface/GetRole/GetPhysicalDest; cancels on destruction
//   C...Msg                   payload (+0x28), Serialize, OnSend (game -> message) and
//                             OnReceive (message -> game)
#define MSGNET_CREATOR_GETCREATOR_FIRST  // (FITTED: IMessageNet.h opt-in) One TObjectCreator per message (.data 0x53cc98/0x53cc9c/0x53cca0, ids 0x1eb2-0x1eb4).
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I
#include "../Utils/GameplaySettings.h"
#ifdef STAB_ENABLED                         // stage-2 fixes (Stability/Stability.h)
#include "../Stability/Stability.h"
#else                                       // the byte-identical build: the original tokens (no include: it takes a $L number)
#define STAB_RET(cond)
#define STAB_RETV(cond, v)
#define STAB_DO(stmt)
#define STAB_ORIG(stmt)         stmt;
#define STAB_SEL(fixed, orig)   orig
#endif
#line 14
using namespace MsgNet;

// ---- other TUs
class CGame;
extern CGame* g_pGame;                                          // 0x5449b0

// The AI officers settings (CGameSim+0x7f0).
struct CAIOfficersSettings {
    char _pad_00[0x10];
    int m_10;                       // +0x10
    int m_14;                       // +0x14
    int m_18;                       // +0x18
    int m_1c;                       // +0x1c
    int m_20;                       // +0x20
    int m_24;                       // +0x24
    char _pad_28[0x34 - 0x28];
    int m_34;                       // +0x34
    char _pad_38[0x48 - 0x38];
    int m_48;                       // +0x48  deck gun crew orders, 5 ints (Menu.cpp: fire at will / hold, range, aim point)
    int m_4c;                       // +0x4c
    int m_50;                       // +0x50
    int m_54;                       // +0x54
    int m_58;                       // +0x58
    int m_5c;                       // +0x5c  flak crew orders, 5 ints (Menu.cpp: fire / hold, range, target type, closing targets)
    int m_60;                       // +0x60
    int m_64;                       // +0x64
    int m_68;                       // +0x68
    int m_6c;                       // +0x6c
    char _pad_70[0x100 - 0x70];
    int m_100;                      // +0x100 radar mode (a CMD_Radar_* command id, Menu.cpp)
    int m_104;                      // +0x104
    char _pad_108[0x110 - 0x108];
    int m_110;                      // +0x110 hydrophone mode (a CMD_Hydrophone / Follow_* command id, Menu.cpp)
};

struct SGameTime {                  // _SYSTEMTIME
    unsigned short wYear;
    unsigned short wMonth;
    unsigned short wDayOfWeek;
    unsigned short wDay;
    unsigned short wHour;
    unsigned short wMinute;
    unsigned short wSecond;
    unsigned short wMilliseconds;
};

// The parts of CGameSim (SH3/GameShared.h) used here.
struct CGameSimS {
    char _pad_000[0x7f0];
    CAIOfficersSettings* m_7f0;     // +0x7f0
    char _pad_7f4[0x824 - 0x7f4];
    int m_824;                      // +0x824
    int m_828;                      // +0x828
    SGameTime m_time;               // +0x82c the in-game date and time
};
struct CGameS {
    char _pad_000[0xd8];
    CGameSimS* m_sim;               // +0xd8
};
#define GameSim() (((CGameS*)g_pGame)->m_sim)

// MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream (the out-of-line copies are
// in NetSettings.cpp, PageNetSync.cpp, PageBarracks.cpp and MisContacts.cpp).
#include <string.h>
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CNetSyncStream;
typedef CNetStream CContactArchive;  inline void L2_1(); inline void L2_2(); inline void L3_1(); inline void L3_2(); inline void L3_3(); inline void L4_1(); inline void L4_2(); inline void L4_3(); inline void L4_4(); inline void L5_1(); inline void L5_2(); inline void L5_3(); inline void L5_4(); inline void L5_5(); inline void Lpad_0(); inline void Lpad_1();  // FITTED: empty late inlines (emission order, codegen-recipes item 109), defined after the last Serialize
#define SM_HEAP_PAD(n) inline void n##0(); inline void n##1(); inline void n##2(); inline void n##3(); inline void n##4(); inline void n##5(); inline void n##6(); inline void n##7(); inline void n##8(); inline void n##9();  // FITTED (no code): unused declarations that shift c1xx's heap so the TSaveMsg adjustor thunks tie as in sh3.exe (E, D, C; codegen-recipes item 109)
SM_HEAP_PAD(SM_Pad0_) SM_HEAP_PAD(SM_Pad1_) SM_HEAP_PAD(SM_Pad2_) SM_HEAP_PAD(SM_Pad3_) SM_HEAP_PAD(SM_Pad4_) SM_HEAP_PAD(SM_Pad5_) SM_HEAP_PAD(SM_Pad6_) SM_HEAP_PAD(SM_Pad7_) SM_HEAP_PAD(SM_Pad8_) SM_HEAP_PAD(SM_Pad9_) SM_HEAP_PAD(SM_Pad10_) SM_HEAP_PAD(SM_Pad11_) SM_HEAP_PAD(SM_Pad12_) SM_HEAP_PAD(SM_Pad13_) SM_HEAP_PAD(SM_Pad14_) SM_HEAP_PAD(SM_Pad15_) SM_HEAP_PAD(SM_Pad16_)  // FITTED (see SM_HEAP_PAD) ---- the message layers
template <unsigned short ID>
class TSaveMsg : public CMessage {
public:
    SIDNet m_netID;                              // +24
    TSaveMsg(bool owned) : CMessage(owned) {}
    static void operator delete(void* p) { EngFree(p); L2_1(); }  // FITTED: empty late inline (emission order, codegen-recipes item 108)
    virtual ~TSaveMsg()
    {
        if (!m_netID.IsNil())
            GetDefaultIDManager()->ReleaseID(m_netID);
    }
    virtual unsigned short GetObjectType() { return ID; }
    virtual SIDNet& GetID() { return m_netID; }
    virtual void Serialize(CMsgStream* s) = 0;
};

template <class BASE, unsigned int DEST>
class TSaveNetMsg : public BASE {
public:
    TSaveNetMsg(bool owned) : BASE(owned) {}
    virtual ~TSaveNetMsg()
    {
        if (m_bStatic && (m_Flags & 0x84))
            GetDefaultMessenger()->CancelMessage(this);
    }
    virtual void* GetInterface(unsigned int iid, unsigned short cls)
    {
        if (iid == 0xef92d140 && cls == 0)
            return static_cast<IMessage*>(this);
        return 0;
    }
    virtual unsigned short GetRole() { return 0; }
    virtual unsigned int GetPhysicalDest() { return DEST; }
};

#define SAVE_MSG(NAME, ID) \
    public: \
        typedef TSaveNetMsg<TSaveMsg<ID>, 2> Base; \
        static const char* GetStaticName() { return #NAME; } \
        static TObjectCreator<NAME, ID> s_creator; \
        __declspec(noinline) NAME(bool owned); \
        virtual ~NAME() {} \
        virtual void Serialize(CMsgStream* s); \
        virtual bool OnSend(IMessenger* messenger); \
        virtual bool OnReceive(IMessenger* messenger);

// 0x1eb2: the game date/time.
class CSaveGameDataMsg : public TSaveNetMsg<TSaveMsg<0x1eb2>, 2> {
    SAVE_MSG(CSaveGameDataMsg, 0x1eb2)
    CSaveGameDataMsg();  // defined after the bool ctor (FITTED, emission order)
    SGameTime m_time;               // +0x28
    int m_38;                       // +0x38  -> CGameSim+0x828
    int m_3c;                       // +0x3c  -> CGameSim+0x824
};

// 0x1eb3: the gameplay (realism) switches.
class CSaveDifficultySettingsMsg : public TSaveNetMsg<TSaveMsg<0x1eb3>, 2> {
    SAVE_MSG(CSaveDifficultySettingsMsg, 0x1eb3)
    CSaveDifficultySettingsMsg();  // defined after the bool ctor (FITTED, emission order)
    int m_switch[17];               // +0x28  GameplaySettings::m_bSwitch
};

// Five settings of the AI officers settings (raw 4-byte fields in the stream).
struct SOfficerLevels {
    int a, b, c, d, e;
    SOfficerLevels() { a = 1; b = 2; c = 0; d = 2; e = 1; }
};

// 0x1eb4: the AI officers settings.
class CSaveAIOfficersSettingsMsg : public TSaveNetMsg<TSaveMsg<0x1eb4>, 2> {
    SAVE_MSG(CSaveAIOfficersSettingsMsg, 0x1eb4)
    int m_28;                       // +0x28
    int m_2c;
    int m_30;
    int m_34;
    int m_38;
    int m_3c;
    int m_40;                       // +0x40
    SOfficerLevels m_44;            // +0x44  <-> settings +0x48..+0x58 (deck gun orders)
    SOfficerLevels m_58;            // +0x58  <-> settings +0x5c..+0x6c (flak orders)
    int m_6c;                       // +0x6c  <-> settings +0x110 (hydrophone mode)
    int m_70;                       //        <-> settings +0x100 (radar mode)
    int m_74;                       //        <-> settings +0x104
};
namespace MsgNet { template <> inline IObjectCreator *TObjectCreator<CSaveGameDataMsg, 0x1eb2>::GetCreator/**/() { return &CSaveGameDataMsg::s_creator; } template <> inline char const *TObjectCreator<CSaveGameDataMsg, 0x1eb2>::GetName/**/() { return "CSaveGameDataMsg"; } template <> inline IObjectCreator *TObjectCreator<CSaveDifficultySettingsMsg, 0x1eb3>::GetCreator/**/() { return &CSaveDifficultySettingsMsg::s_creator; } template <> inline char const *TObjectCreator<CSaveDifficultySettingsMsg, 0x1eb3>::GetName/**/() { return "CSaveDifficultySettingsMsg"; } template <> inline IObjectCreator *TObjectCreator<CSaveAIOfficersSettingsMsg, 0x1eb4>::GetCreator/**/() { return &CSaveAIOfficersSettingsMsg::s_creator; } template <> inline char const *TObjectCreator<CSaveAIOfficersSettingsMsg, 0x1eb4>::GetName/**/() { return "CSaveAIOfficersSettingsMsg"; } }  // FITTED (emission order, codegen-recipes items 107/108): creator members specialised, bodies as IMessageNet.h; /**/: sh3match binds by the first `Name(`
TObjectCreator<CSaveGameDataMsg, 0x1eb2> CSaveGameDataMsg::s_creator;                       // 0x53cc98
TObjectCreator<CSaveDifficultySettingsMsg, 0x1eb3> CSaveDifficultySettingsMsg::s_creator;   // 0x53cc9c
TObjectCreator<CSaveAIOfficersSettingsMsg, 0x1eb4> CSaveAIOfficersSettingsMsg::s_creator;   // 0x53cca0

// FUNCTION: SH3 0x00495200
//   = TObjectCreator<CSaveGameDataMsg>::GetCreator
// FUNCTION: SH3 0x00495210
//   = TObjectCreator<CSaveGameDataMsg>::GetName
// FUNCTION: SH3 0x00495220
//   = TObjectCreator<CSaveDifficultySettingsMsg>::GetCreator
// FUNCTION: SH3 0x00495230
//   = TObjectCreator<CSaveDifficultySettingsMsg>::GetName
// FUNCTION: SH3 0x00495240
//   = TObjectCreator<CSaveAIOfficersSettingsMsg>::GetCreator
// FUNCTION: SH3 0x00495250
//   = TObjectCreator<CSaveAIOfficersSettingsMsg>::GetName

// FUNCTION: SH3 0x00495260
bool CSaveGameDataMsg::OnReceive(IMessenger* messenger)   // loading: the saved date/time back into the sim
{
    GameSim()->m_time.wYear = m_time.wYear;
    GameSim()->m_time.wMonth = m_time.wMonth;
    GameSim()->m_time.wDay = m_time.wDay;
    GameSim()->m_time.wDayOfWeek = m_time.wDayOfWeek;
    GameSim()->m_time.wHour = m_time.wHour;
    GameSim()->m_time.wMinute = m_time.wMinute;
    GameSim()->m_time.wSecond = m_time.wSecond;
    GameSim()->m_time.wMilliseconds = m_time.wMilliseconds;
    GameSim()->m_828 = m_38;
    GameSim()->m_824 = m_3c;
    return true;
}

// FUNCTION: SH3 0x00495350
bool CSaveGameDataMsg::OnSend(IMessenger* messenger)   // saving: snapshot of the sim's date/time
{
    m_time.wYear = GameSim()->m_time.wYear;
    m_time.wMonth = GameSim()->m_time.wMonth;
    m_time.wDay = GameSim()->m_time.wDay;
    m_time.wDayOfWeek = GameSim()->m_time.wDayOfWeek;
    m_time.wHour = GameSim()->m_time.wHour;
    m_time.wMinute = GameSim()->m_time.wMinute;
    m_time.wSecond = GameSim()->m_time.wSecond;
    m_time.wMilliseconds = GameSim()->m_time.wMilliseconds;
    m_38 = GameSim()->m_828;
    m_3c = GameSim()->m_824;
    return true;
}

// FUNCTION: SH3 0x00495440
bool CSaveDifficultySettingsMsg::OnReceive(IMessenger* messenger)   // the 17 realism switches of the save become the current ones
{
    for (int i = 0; i < 17; i++)
        GetGameplaySettings()->m_bSwitch[i] = m_switch[i];
    return true;
}

// FUNCTION: SH3 0x00495470
bool CSaveDifficultySettingsMsg::OnSend(IMessenger* messenger)
{
    for (int i = 0; i < 17; i++)
        m_switch[i] = GetGameplaySettings()->m_bSwitch[i];
    return true;
}

// FUNCTION: SH3 0x004954a0
bool CSaveAIOfficersSettingsMsg::OnReceive(IMessenger* messenger)
{
    CAIOfficersSettings* p = GameSim()->m_7f0;
    p->m_10 = m_28;
    p->m_14 = m_2c;
    p->m_18 = m_30;
    p->m_1c = m_34;
    p->m_20 = m_38;
    p->m_24 = m_3c;
    p->m_34 = m_40;
    p->m_54 = m_44.d;
    p->m_58 = m_44.e;
    p->m_50 = m_44.c;
    p->m_4c = m_44.b;
    p->m_48 = m_44.a;
    p->m_68 = m_58.d;
    p->m_6c = m_58.e;
    p->m_64 = m_58.c;
    p->m_60 = m_58.b;
    p->m_5c = m_58.a;
    p->m_110 = m_6c;
    p->m_100 = m_70;
    p->m_104 = m_74;
    return true;
}

// FUNCTION: SH3 0x00495540
bool CSaveAIOfficersSettingsMsg::OnSend(IMessenger* messenger)
{
    CAIOfficersSettings* p = GameSim()->m_7f0;
    m_28 = p->m_10;
    m_2c = p->m_14;
    m_30 = p->m_18;
    m_34 = p->m_1c;
    m_38 = p->m_20;
    m_3c = p->m_24;
    m_40 = p->m_34;
    m_44.d = p->m_54;
    m_44.e = p->m_58;
    m_44.c = p->m_50;
    m_44.b = p->m_4c;
    m_44.a = p->m_48;
    m_58.d = p->m_68;
    m_58.e = p->m_6c;
    m_58.c = p->m_64;
    m_58.b = p->m_60;
    m_58.a = p->m_5c;
    m_6c = p->m_110;
    m_70 = p->m_100;
    m_74 = p->m_104;
    return true;
}

// FUNCTION: SH3 0x004955e0
//   = CSaveGameDataMsg::GetObjectType (folded with TObjectCreator::GetType)
// FUNCTION: SH3 0x004955f0
//   = CSaveDifficultySettingsMsg::GetObjectType (folded with TObjectCreator::GetType)
// FUNCTION: SH3 0x00495600
//   = CSaveAIOfficersSettingsMsg::GetObjectType (folded with TObjectCreator::GetType)
// FUNCTION: SH3 0x00495610
//   = TSaveMsg<0x1eb4> `vector deleting destructor' adjustor{4} (jmp 0x4958c0; the three are bound in emission order E, D, C)
// FUNCTION: SH3 0x00495620
//   = TSaveMsg<0x1eb3> `vector deleting destructor' adjustor{4} (jmp 0x495850)
// FUNCTION: SH3 0x00495630
//   = TSaveMsg<0x1eb2> `vector deleting destructor' adjustor{4} (jmp 0x4957e0)
// FUNCTION: SH3 0x00495640
//   = TSaveNetMsg<TSaveMsg<0x1eb2>,2> `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495650
//   = TSaveNetMsg<TSaveMsg<0x1eb2>,2>::~TSaveNetMsg
// FUNCTION: SH3 0x004956c0
//   = TSaveNetMsg<TSaveMsg<0x1eb3>,2> `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x004956d0
//   = TSaveNetMsg<TSaveMsg<0x1eb3>,2>::~TSaveNetMsg
// FUNCTION: SH3 0x00495740
//   = TSaveNetMsg<TSaveMsg<0x1eb4>,2> `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495750
//   = TSaveNetMsg<TSaveMsg<0x1eb4>,2>::~TSaveNetMsg
// FUNCTION: SH3 0x004957c0
//   = TSaveNetMsg<TSaveMsg<0x1eb2>,2>::`scalar deleting destructor'
// FUNCTION: SH3 0x004957e0
//   = TSaveMsg<0x1eb2>::`scalar deleting destructor'
// FUNCTION: SH3 0x00495830
//   = TSaveNetMsg<TSaveMsg<0x1eb3>,2>::`scalar deleting destructor'
// FUNCTION: SH3 0x00495850
//   = TSaveMsg<0x1eb3>::`scalar deleting destructor'
// FUNCTION: SH3 0x004958a0
//   = TSaveNetMsg<TSaveMsg<0x1eb4>,2>::`scalar deleting destructor'
// FUNCTION: SH3 0x004958c0
//   = TSaveMsg<0x1eb4>::`scalar deleting destructor'
// FUNCTION: SH3 0x00495910
//   = TObjectCreator<CSaveGameDataMsg>::`scalar deleting destructor'
// FUNCTION: SH3 0x00495950
//   = TObjectCreator<CSaveDifficultySettingsMsg>::`scalar deleting destructor'
// FUNCTION: SH3 0x00495990
//   = TObjectCreator<CSaveAIOfficersSettingsMsg>::`scalar deleting destructor'
namespace MsgNet { template <> inline void TObjectCreator<CSaveGameDataMsg, 0x1eb2>::operator delete(void *p) { EngFree(p); L3_1(); } template <> inline void TObjectCreator<CSaveDifficultySettingsMsg, 0x1eb3>::operator delete(void *p) { EngFree(p); L3_1(); } template <> inline void TObjectCreator<CSaveAIOfficersSettingsMsg, 0x1eb4>::operator delete(void *p) { EngFree(p); L3_1(); } }  // FITTED (emission order, codegen-recipes item 108)
// FUNCTION: SH3 0x004959d0
CSaveGameDataMsg::CSaveGameDataMsg(bool owned) : Base(owned)
{   L4_1();  // FITTED: empty late inline (emission order, item 109)
    m_Flags = 0;
}
inline CSaveGameDataMsg::CSaveGameDataMsg() : Base(false) { m_Flags = 0; L4_1(); }  // FITTED (emission order)
// FUNCTION: SH3 0x00495a10
//   = CSaveGameDataMsg `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495a20
//   = CSaveGameDataMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x00495a50
CSaveDifficultySettingsMsg::CSaveDifficultySettingsMsg(bool owned) : Base(owned)
{   L4_1();  // FITTED: empty late inline (emission order, item 109)
    m_Flags = 0;
}
inline CSaveDifficultySettingsMsg::CSaveDifficultySettingsMsg() : Base(false) { m_Flags = 0; L4_1(); }  // FITTED (emission order)
// FUNCTION: SH3 0x00495a90
//   = CSaveDifficultySettingsMsg `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495aa0
//   = CSaveDifficultySettingsMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x00495ad0
CSaveAIOfficersSettingsMsg::CSaveAIOfficersSettingsMsg(bool owned) : Base(owned)
{   L4_1();  // FITTED: empty late inline (emission order, item 109)
    m_Flags = 0;
}

// FUNCTION: SH3 0x00495b40
//   = CSaveAIOfficersSettingsMsg `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495b50
//   = CSaveAIOfficersSettingsMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x00495b80
int SaveMessages(IMessenger* messenger, const char* file, const char* name)   // post the three messages with the save being written (messenger, file and name are not used here)
{   CSaveGameDataMsg::s_creator.GetCreator/**/(); CSaveGameDataMsg::s_creator.GetName/**/(); CSaveDifficultySettingsMsg::s_creator.GetCreator/**/(); CSaveDifficultySettingsMsg::s_creator.GetName/**/(); CSaveAIOfficersSettingsMsg::s_creator.GetCreator/**/(); CSaveAIOfficersSettingsMsg::s_creator.GetName/**/();  // FITTED: dead direct references (item 107), no code
    GetDefaultMessenger()->Post(new CSaveGameDataMsg, 0, 0);
    GetDefaultMessenger()->Post(new CSaveDifficultySettingsMsg, 0, 0);
    GetDefaultMessenger()->Post(new CSaveAIOfficersSettingsMsg(false), 0, 0);
    return 1;
}

// FUNCTION: SH3 0x00495c80
//   = TObjectCreator<CSaveGameDataMsg>::CreateObject
// FUNCTION: SH3 0x00495cb0
//   = TObjectCreator<CSaveDifficultySettingsMsg>::CreateObject
// FUNCTION: SH3 0x00495ce0
//   = TObjectCreator<CSaveAIOfficersSettingsMsg>::CreateObject

// FUNCTION: SH3 0x00495d10
void CSaveGameDataMsg::Serialize(CMsgStream* s)
{   L5_1();  // FITTED: empty late inline (emission order, codegen-recipes item 108)
    ((CNetStream*)s)->SerializeInt(&m_38);
    ((CNetStream*)s)->SerializeInt(&m_3c);
    CNetSyncStream* st = (CNetSyncStream*)s;
    st->Serialize((SIDNet*)&m_time.wYear);
    st->Serialize((SIDNet*)&m_time.wMonth);
    st->Serialize((SIDNet*)&m_time.wDay);
    st->Serialize((SIDNet*)&m_time.wDayOfWeek);
    st->Serialize((SIDNet*)&m_time.wHour);
    st->Serialize((SIDNet*)&m_time.wMinute);
    st->Serialize((SIDNet*)&m_time.wSecond);
    st->Serialize((SIDNet*)&m_time.wMilliseconds);
}

// The gameplay switches go through inline copies of the stream helpers.
class CSaveStream : public CMsgStream {
public:
    bool WriteInt(unsigned int v)   // ints are stored big-endian; an overrun sets the stream's error flag
    {
        if (error)
            return false;
        if (pos + 4 > size) {
            error = true;
            return false;
        }
        unsigned char* p = buffer + pos;
        p[0] = ((unsigned char*)&v)[3];
        p[1] = ((unsigned char*)&v)[2];
        p[2] = ((unsigned char*)&v)[1];
        p[3] = ((unsigned char*)&v)[0];
        pos += 4;
        return true;
    }
    bool ReadInt(void* v)
    {
        if (error)
            return false;
        if (pos + 4 > size) {
            error = true;
            return false;
        }
        unsigned int x = *(unsigned int*)(buffer + pos);
        ((unsigned char*)v)[0] = ((unsigned char*)&x)[3];
        ((unsigned char*)v)[1] = ((unsigned char*)&x)[2];
        ((unsigned char*)v)[2] = ((unsigned char*)&x)[1];
        ((unsigned char*)v)[3] = ((unsigned char*)&x)[0];
        pos += 4;
        return true;
    }
    void SerializeInt(void* v)
    {
        if (writing)
            WriteInt(*(unsigned int*)v);
        else
            ReadInt(v);
    }
};

// FUNCTION: SH3 0x00495db0
void CSaveDifficultySettingsMsg::Serialize(CMsgStream* s)
{   L5_1();  // FITTED: empty late inline (emission order, codegen-recipes item 108)
    for (int i = 0; i < 17; i++)
        ((CSaveStream*)s)->SerializeInt(&m_switch[i]);
STAB_DO(if (!s->writing && s->error) CSaveDifficultySettingsMsg::OnSend(0)) }   // UI-30: a short payload keeps the current switches (OnReceive then copies them back)

// FUNCTION: SH3 0x00495e70
void CSaveAIOfficersSettingsMsg::Serialize(CMsgStream* s)
{   L5_1();  // FITTED: empty late inline (emission order, codegen-recipes item 108)
    CNetStream* st = (CNetStream*)s;
    CContactArchive* ar = (CContactArchive*)s;
    st->SerializeInt(&m_28);
    st->SerializeInt(&m_2c);
    st->SerializeInt(&m_30);
    st->SerializeInt(&m_34);
    st->SerializeInt(&m_38);
    st->SerializeInt(&m_3c);
    st->SerializeInt(&m_40);
    ar->SerializeBlock(&m_44.d, 4);
    ar->SerializeBlock(&m_44.e, 4);
    ar->SerializeBlock(&m_44.c, 4);
    ar->SerializeBlock(&m_44.b, 4);
    ar->SerializeBlock(&m_44.a, 4);
    ar->SerializeBlock(&m_58.d, 4);
    ar->SerializeBlock(&m_58.e, 4);
    ar->SerializeBlock(&m_58.c, 4);
    ar->SerializeBlock(&m_58.b, 4);
    ar->SerializeBlock(&m_58.a, 4);
    st->SerializeInt(&m_6c);
    st->SerializeInt(&m_70);
    st->SerializeInt(&m_74); STAB_DO(if (!s->writing && s->error) CSaveAIOfficersSettingsMsg::OnSend(0))   // UI-30: likewise the current officer settings
}
inline void L2_1() { L2_2(); } inline void L2_2() {} inline void L3_1() { L3_2(); } inline void L3_2() { L3_3(); } inline void L3_3() {} inline void L4_1() { L4_2(); } inline void L4_2() { L4_3(); } inline void L4_3() { L4_4(); } inline void L4_4() {} inline void L5_1() { L5_2(); } inline void L5_2() { L5_3(); } inline void L5_3() { L5_4(); } inline void L5_4() { L5_5(); } inline void L5_5() {}  // FITTED (emission order, codegen-recipes item 109)
// FUNCTION: SH3 0x0051b350
//   = dynamic initializer of CSaveGameDataMsg::s_creator
// FUNCTION: SH3 0x0051b370
//   = dynamic initializer of CSaveDifficultySettingsMsg::s_creator
// FUNCTION: SH3 0x0051b390
//   = dynamic initializer of CSaveAIOfficersSettingsMsg::s_creator
// FUNCTION: SH3 0x0051c970
//   = atexit destructor of CSaveGameDataMsg::s_creator
// FUNCTION: SH3 0x0051c9a0
//   = atexit destructor of CSaveDifficultySettingsMsg::s_creator
// FUNCTION: SH3 0x0051c9d0
//   = atexit destructor of CSaveAIOfficersSettingsMsg::s_creator
