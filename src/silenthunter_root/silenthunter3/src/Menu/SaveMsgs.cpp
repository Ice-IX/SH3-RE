// SaveMsgs.cpp -- sh3.exe 0x495200-0x4960af (TU boundaries: Menu/TU_MAP.md).
// The three messages posted with a saved game (SaveMessages, called by the barracks
// message's ISaveLoad::InstantSave): the game date/time, the gameplay (realism) settings
// and the AI officers settings.  Each message is built in three layers, like Mission/MisNet.h:
//   TSaveMsg<ID>              CMessage + net id (+0x24), the registered object type
//   TSaveNetMsg<BASE, DEST>   GetInterface/GetRole/GetPhysicalDest; cancels on destruction
//   C...Msg                   payload (+0x28), Serialize, OnSend (game -> message) and
//                             OnReceive (message -> game)
// One TObjectCreator per message (.data 0x53cc98/0x53cc9c/0x53cca0, ids 0x1eb2-0x1eb4).
#include "../Kernel/Kernel.h"
#include "IMessageNet.h"      // ../MessageNet/ via /I
#include "../Utils/GameplaySettings.h"
#include "../Stability/Stability.h"
using namespace MsgNet;

// ---- other TUs
class CGame;
extern CGame* g_pGame;                                          // 0x5449b0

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

// The simulation (CGame::m_sim, game/GameSim.h CGameSim): its game time, the hour counters and the crew AI.
#include "../SH3/Game.h"
#include "../game/GameSim.h"
#include "../Mission/MisFight.h"   // CCrewAI (CGameSim::m_crewAI): its tasks' settings; float members carried as their bits
#define GameSim() (g_pGame->m_sim)

// MessageNet stream helpers: SH3/Pages/NetStream.h CNetStream (the out-of-line copies are
// in NetSettings.cpp, PageNetSync.cpp, PageBarracks.cpp and MisContacts.cpp).
#include <string.h>
#include "../SH3/Pages/NetStream.h"
typedef CNetStream CNetSyncStream;
typedef CNetStream CContactArchive;
// ---- the message layers
#include "SaveMsgTemplates.h"            // TSaveMsg, TSaveNetMsg

#define SAVE_MSG(NAME, ID) \
    public: \
        typedef TSaveNetMsg<TSaveMsg<ID>, 2> Base; \
        static const char* GetStaticName() { return #NAME; } \
        static TObjectCreator<NAME, ID> s_creator; \
        NAME(bool owned); \
        virtual ~NAME() {} \
        virtual void Serialize(CMsgStream* s); \
        virtual bool OnSend(IMessenger* messenger); \
        virtual bool OnReceive(IMessenger* messenger);

// 0x1eb2: the game date/time.
class CSaveGameDataMsg : public TSaveNetMsg<TSaveMsg<0x1eb2>, 2> {
    SAVE_MSG(CSaveGameDataMsg, 0x1eb2)
    CSaveGameDataMsg();  // defined after the bool ctor
    SGameTime m_time;               // +0x28
    int m_hours;                    // +0x38  <-> CGameSim::m_hours (+0x828; the float's bits)
    int m_seconds;                  // +0x3c  <-> CGameSim::m_seconds (+0x824)
};

// 0x1eb3: the gameplay (realism) switches.
class CSaveDifficultySettingsMsg : public TSaveNetMsg<TSaveMsg<0x1eb3>, 2> {
    SAVE_MSG(CSaveDifficultySettingsMsg, 0x1eb3)
    CSaveDifficultySettingsMsg();  // defined after the bool ctor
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
    int m_attackOrder;              // +0x28  <-> CCrewAI::m_attack (m_nOrder, m_fStartHeading, m_fTargetHeading, m_nPhase, m_fAttackTime, m_fDepth)
    int m_attackStartHeading;
    int m_attackTargetHeading;
    int m_attackPhase;
    int m_attackTime;
    int m_attackDepth;
    int m_followCourse;             // +0x40  <-> m_alert.m_nFollowCourse
    SOfficerLevels m_deck;          // +0x44  <-> settings +0x48..+0x58 (deck gun orders)
    SOfficerLevels m_aa;            // +0x58  <-> settings +0x5c..+0x6c (flak orders)
    int m_speedOrder;               // +0x6c  <-> settings +0x110: m_speed.m_nOrder (once noted as the hydrophone mode)
    int m_manGunsOrder;             // <-> settings +0x100: m_manGuns.m_nOrder (once noted as the radar mode)
    int m_manGunsTimer;             // <-> settings +0x104: m_manGuns.m_fTimer
};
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
    *(int *)&GameSim()->m_hours = m_hours;      // the float's bits: the message carries them as ints
    *(int *)&GameSim()->m_seconds = m_seconds;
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
    m_hours = *(int *)&GameSim()->m_hours;
    m_seconds = *(int *)&GameSim()->m_seconds;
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
    CCrewAI* p = GameSim()->m_crewAI;
    p->m_attack.m_nOrder = m_attackOrder;
    *(int *)&p->m_attack.m_fStartHeading = m_attackStartHeading;
    *(int *)&p->m_attack.m_fTargetHeading = m_attackTargetHeading;
    p->m_attack.m_nPhase = m_attackPhase;
    *(int *)&p->m_attack.m_fAttackTime = m_attackTime;
    *(int *)&p->m_attack.m_fDepth = m_attackDepth;
    p->m_alert.m_nFollowCourse = m_followCourse;
    p->m_gunCrew.m_deck.m_nAirTarget = m_deck.d;
    p->m_gunCrew.m_deck.m_nAllTargets = m_deck.e;
    p->m_gunCrew.m_deck.m_nTarget = m_deck.c;
    p->m_gunCrew.m_deck.m_nRange = m_deck.b;
    p->m_gunCrew.m_deck.m_nMode = m_deck.a;
    p->m_gunCrew.m_aa.m_nAirTarget = m_aa.d;
    p->m_gunCrew.m_aa.m_nAllTargets = m_aa.e;
    p->m_gunCrew.m_aa.m_nTarget = m_aa.c;
    p->m_gunCrew.m_aa.m_nRange = m_aa.b;
    p->m_gunCrew.m_aa.m_nMode = m_aa.a;
    p->m_speed.m_nOrder = m_speedOrder;
    p->m_manGuns.m_nOrder = m_manGunsOrder;
    *(int *)&p->m_manGuns.m_fTimer = m_manGunsTimer;
    return true;
}

// FUNCTION: SH3 0x00495540
bool CSaveAIOfficersSettingsMsg::OnSend(IMessenger* messenger)
{
    CCrewAI* p = GameSim()->m_crewAI;
    m_attackOrder = p->m_attack.m_nOrder;
    m_attackStartHeading = *(int *)&p->m_attack.m_fStartHeading;
    m_attackTargetHeading = *(int *)&p->m_attack.m_fTargetHeading;
    m_attackPhase = p->m_attack.m_nPhase;
    m_attackTime = *(int *)&p->m_attack.m_fAttackTime;
    m_attackDepth = *(int *)&p->m_attack.m_fDepth;
    m_followCourse = p->m_alert.m_nFollowCourse;
    m_deck.d = p->m_gunCrew.m_deck.m_nAirTarget;
    m_deck.e = p->m_gunCrew.m_deck.m_nAllTargets;
    m_deck.c = p->m_gunCrew.m_deck.m_nTarget;
    m_deck.b = p->m_gunCrew.m_deck.m_nRange;
    m_deck.a = p->m_gunCrew.m_deck.m_nMode;
    m_aa.d = p->m_gunCrew.m_aa.m_nAirTarget;
    m_aa.e = p->m_gunCrew.m_aa.m_nAllTargets;
    m_aa.c = p->m_gunCrew.m_aa.m_nTarget;
    m_aa.b = p->m_gunCrew.m_aa.m_nRange;
    m_aa.a = p->m_gunCrew.m_aa.m_nMode;
    m_speedOrder = p->m_speed.m_nOrder;
    m_manGunsOrder = p->m_manGuns.m_nOrder;
    m_manGunsTimer = *(int *)&p->m_manGuns.m_fTimer;
    return true;
}

// FUNCTION: SH3 0x004955e0
//   = CSaveGameDataMsg::GetObjectType (folded with TObjectCreator::GetType)
// FUNCTION: SH3 0x004955f0
//   = CSaveDifficultySettingsMsg::GetObjectType (folded with TObjectCreator::GetType)
// FUNCTION: SH3 0x00495600
//   = CSaveAIOfficersSettingsMsg::GetObjectType (folded with TObjectCreator::GetType)
// FUNCTION: SH3 0x00495610
//   = TSaveMsg<0x1eb4> `vector deleting destructor' adjustor{4} (jmp 0x4958c0)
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
namespace MsgNet { template <> inline void TObjectCreator<CSaveGameDataMsg, 0x1eb2>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CSaveDifficultySettingsMsg, 0x1eb3>::operator delete(void *p) { EngFree(p); } template <> inline void TObjectCreator<CSaveAIOfficersSettingsMsg, 0x1eb4>::operator delete(void *p) { EngFree(p); } }
// FUNCTION: SH3 0x004959d0
CSaveGameDataMsg::CSaveGameDataMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
}
inline CSaveGameDataMsg::CSaveGameDataMsg() : Base(false) { m_Flags = 0; }
// FUNCTION: SH3 0x00495a10
//   = CSaveGameDataMsg `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495a20
//   = CSaveGameDataMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x00495a50
CSaveDifficultySettingsMsg::CSaveDifficultySettingsMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
}
inline CSaveDifficultySettingsMsg::CSaveDifficultySettingsMsg() : Base(false) { m_Flags = 0; }
// FUNCTION: SH3 0x00495a90
//   = CSaveDifficultySettingsMsg `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495aa0
//   = CSaveDifficultySettingsMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x00495ad0
CSaveAIOfficersSettingsMsg::CSaveAIOfficersSettingsMsg(bool owned) : Base(owned)
{
    m_Flags = 0;
}

// FUNCTION: SH3 0x00495b40
//   = CSaveAIOfficersSettingsMsg `vector deleting destructor' adjustor{4}
// FUNCTION: SH3 0x00495b50
//   = CSaveAIOfficersSettingsMsg::`scalar deleting destructor'

// FUNCTION: SH3 0x00495b80
int SaveMessages(IMessenger* messenger, const char* file, const char* name)   // post the three messages with the save being written (messenger, file and name are not used here)
{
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
{
    ((CNetStream*)s)->SerializeInt(&m_hours);
    ((CNetStream*)s)->SerializeInt(&m_seconds);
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
{
    for (int i = 0; i < 17; i++)
        ((CSaveStream*)s)->SerializeInt(&m_switch[i]);
STAB_DO(if (!s->writing && s->error) CSaveDifficultySettingsMsg::OnSend(0)) }   // UI-30: a short payload keeps the current switches (OnReceive then copies them back)

// FUNCTION: SH3 0x00495e70
void CSaveAIOfficersSettingsMsg::Serialize(CMsgStream* s)
{
    CNetStream* st = (CNetStream*)s;
    CContactArchive* ar = (CContactArchive*)s;
    st->SerializeInt(&m_attackOrder);
    st->SerializeInt(&m_attackStartHeading);
    st->SerializeInt(&m_attackTargetHeading);
    st->SerializeInt(&m_attackPhase);
    st->SerializeInt(&m_attackTime);
    st->SerializeInt(&m_attackDepth);
    st->SerializeInt(&m_followCourse);
    ar->SerializeBlock(&m_deck.d, 4);
    ar->SerializeBlock(&m_deck.e, 4);
    ar->SerializeBlock(&m_deck.c, 4);
    ar->SerializeBlock(&m_deck.b, 4);
    ar->SerializeBlock(&m_deck.a, 4);
    ar->SerializeBlock(&m_aa.d, 4);
    ar->SerializeBlock(&m_aa.e, 4);
    ar->SerializeBlock(&m_aa.c, 4);
    ar->SerializeBlock(&m_aa.b, 4);
    ar->SerializeBlock(&m_aa.a, 4);
    st->SerializeInt(&m_speedOrder);
    st->SerializeInt(&m_manGunsOrder);
    st->SerializeInt(&m_manGunsTimer); STAB_DO(if (!s->writing && s->error) CSaveAIOfficersSettingsMsg::OnSend(0))   // UI-30: likewise the current officer settings
}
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
