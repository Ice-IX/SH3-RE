#define KERNEL_DEFER_OPERATORS  // FITTED (emission order, codegen-recipes item 108). GameInfoSensor.cpp -- CGameInfoTorpedo and CGameInfoMonitoringSensors (GameInfoSensor.h).
#define GIS_EMIT_ORDER  // FITTED: GameInfoSensor.h opt-in. TU name guessed; code 0x500c00-0x5016ef (see TU_MAP.md).
__declspec(dllimport) void *__cdecl operator new(unsigned int, char const *, int); void *__cdecl operator new(unsigned int); void __cdecl operator delete(void *); inline void GIS_Late(); inline void GIS_Late2(); inline void GIS_Late3(); inline void GIS_M2(); inline void GIS_M3(); inline void GIS_M4();  // FITTED: empty late inlines, defined after Serialize
#include "GameInfoSensor.h"
#include "../Kernel/EngOperators.h"
// Part of sh3.exe (game library).  Two controllers that feed CGameInfo (the career / game-state
// object, gameinfo.cpp) with what happens in the simulation:
//  - CGameInfoTorpedo rides on every torpedo: counts the torpedoes in the water (CGameInfo
//    +0x1fea68), those still heading for a known target (+0x1fea6c, its peak in +0x1fea78), and
//    keeps a list of live torpedoes ordered by target range (s_head; s_current = the one shown).
//  - CGameInfoMonitoringSensors is attached to other units: when the unit's sensors node has a
//    detection of the player boat it raises CGameInfo's "player detected" flags (detection bits:
//    1 visual, 8 active sensor; separate flags for submarine-type units 0..13 / 100..104).
// Both stop updating once CGameInfo +0x1fea58 reaches 0x4e (a game-state value, meaning not known).
static CGameInfoTorpedoClass s_rcGameInfoTorpedo;                                   // 0x5fefcc
namespace MsgNet { template <> inline IObjectCreator *TObjectCreator<CGameInfoTorpedo, GAMEINFOTORPEDO_NETTYPE>::GetCreator/**/() { return &CGameInfoTorpedo::s_creator; } template <> inline char const *TObjectCreator<CGameInfoTorpedo, GAMEINFOTORPEDO_NETTYPE>::GetName/**/() { return "sGameInfoTorpedo"; } template <> inline void TObjectCreator<CGameInfoTorpedo, GAMEINFOTORPEDO_NETTYPE>::operator delete(void *p) { EngFree(p); } template <> inline IBaseObject *TObjectCreator<CGameInfoTorpedo, GAMEINFOTORPEDO_NETTYPE>::CreateObject/**/() { return new("../MessageNet/IMessageNet.h", 285) CGameInfoTorpedo(false); } } MsgNet::TObjectCreator<CGameInfoTorpedo, GAMEINFOTORPEDO_NETTYPE> CGameInfoTorpedo::s_creator;  // 0x541c70; FITTED (emission order, codegen-recipes items 107/108): the creator members specialised in front, same bodies as IMessageNet.h (/**/: sh3match binds by the first `Name(`)
static CGameInfoMonitoringSensorsClass s_rcMonitoringSensors;                        // 0x5fefe0

int g_bShowSensors;                             // 0x5fefbc
CGameSim *g_pMonitorSim;                               // 0x5fefc0 (set by the game, sh3.exe 0x44ccda)
CGameInfoTorpedo *CGameInfoTorpedo::s_head;     // 0x5fefc4
CGameInfoTorpedo *CGameInfoTorpedo::s_current;  // 0x5fefc8

// Looks up a replicated object by its network id.
inline MsgNet::IBaseObject *FindNetObject(MsgNet::SIDNet id)     // FITTED: non-static (a static inline leaves a local COMDAT in the span)
{
    return MsgNet::GetDefaultIDManager()->FindObject(id);
}

// Range to the target unit, or 0 when it is not known.
inline float TargetRange(void *target)                          // FITTED: non-static, as FindNetObject
{
    CUnitObj *t = (CUnitObj *)target;
    if (t && t->m_a0 && t->m_a0->m_4 && t->m_a0->m_8)
        return t->m_range;
    return 0.0f;
}

// A new torpedo: one more in the water and one more running at a target.
// FUNCTION: SH3 0x00500c40
void CGameInfoTorpedo::Init()
{   s_creator.GetCreator/**/(); s_creator.GetName/**/();  // FITTED: dead direct references (item 107), no code; /**/ keeps sh3match binding the annotated lines
    if (g_pMonitorSim)
    {
        g_pMonitorSim->m_gameInfo->m_1fea68++;
        g_pMonitorSim->m_gameInfo->m_1fea6c++;
        g_pMonitorSim->m_gameInfo->m_1fea78 = g_pMonitorSim->m_gameInfo->m_1fea6c;
    }
    m_time = 0;
    m_next = 0;
    m_counted = true;
    running = true;
    m_target.SetNil();
    SetFlags(0x100);
}

// FUNCTION: SH3 0x00500cb0
CGameInfoTorpedo::CGameInfoTorpedo(CGameInfoTorpedo &other) : sController(other), CMessage(true)
{
    m_counted = other.m_counted;
    m_time = 0;
    m_next = 0;
    running = true;
}

// FUNCTION: SH3 0x00500d60
void CGameInfoTorpedo::Unlink()
{
    if (s_current == this)
        s_current = 0;
    CGameInfoTorpedo **pp = &s_head;
    while (*pp && *pp != this)
        pp = &(*pp)->m_next;
    if (*pp)
        *pp = m_next;
}

// FUNCTION: SH3 0x00500da0
sRuntimeClass *CGameInfoTorpedo::GetRuntimeClass()
{
    return &s_rcGameInfoTorpedo;
}

// FUNCTION: SH3 0x00500db0
float CGameInfoTorpedo::GetTargetRange()
{
    return TargetRange(target);
}

// FUNCTION: SH3 0x00500de0
float CGameInfoTorpedo::GetTime()
{
    return m_time;
}

// FUNCTION: SH3 0x00500df0
void *CGameInfoTorpedo::GetInterface(unsigned int iid, unsigned short role)
{
    if (iid == 0xef92d140)
        return (MsgNet::IMessage *)this;
    if (iid == GAMEINFOTORPEDO_NETTYPE)
        return this;
    return 0;
}

// FUNCTION: SH3 0x00500e20
CGameInfoMonitoringSensors::CGameInfoMonitoringSensors(sRuntimeInstance **list, CGameSim *sim, int type)
    : sController(list)
{
    m_sim = sim;
    m_sensors = 0;
    m_found = false;
    if (sim)
    {
        m_detected = false;
        bool sub = (type >= 0 && type <= 13) || (type >= 100 && type <= 104);
        m_active = false;
        m_isSub = sub;
        for (int i = 0; i < 5; i++)
            m_flags[i] = false;
        running = true;
    }
}

// FUNCTION: SH3 0x00500eb0
sRuntimeClass *CGameInfoMonitoringSensors::GetRuntimeClass()
{
    return &s_rcMonitoringSensors;
}

// FUNCTION: SH3 0x00500ec0
void CGameInfoMonitoringSensors::SetDetected()
{
    if (m_isSub)
        m_sim->m_gameInfo->m_1fead0 = true;
    else
        m_sim->m_gameInfo->m_1fead1 = true;
    m_sim->m_gameInfo->m_1fea8c = true;
}

// Per frame: find the unit's sensors node once, look for its detection of the player, set the
// flags.  For submarine-type units also: a new sensors node (or m_d8->m_4 set) is recorded in
// CGameInfo, and the "active" state requires sensor 3 within its maximum range.
// FUNCTION: SH3 0x00500f00
void CGameInfoMonitoringSensors::Action(float dt)
{
    if (!target || !m_sim || m_sim->m_gameInfo->m_1fea58 >= 0x4e)
        return;
    if (!m_found)
    {
        m_sensors = (CSensorsObj *)((sObject *)target)->HFindByID(0, 0xe3515253, 3, 0);
        if (!m_sensors)
            return;
        m_found = true;
    }
    CDetection *d;
    for (d = m_sensors->m_detections; d; d = d->m_next)
        if (d->m_target && d->m_target->m_unit == m_sim->m_player)
            break;
    if (!d)
        return;

    if (m_isSub)
    {
        if (!m_sensors->m_d8->m_4)
        {
            CGameInfo *gi = m_sim->m_gameInfo;
            if (!gi->m_1feac4 || (sObject *)gi->m_1feac4 != m_sensors)
            {
                gi->m_1feab4 = true;
                m_sim->m_gameInfo->m_1feac4 = (int)m_sensors;
            }
        }
        else
            m_sim->m_gameInfo->m_1feab5 = true;
        m_detected = (d->m_flags & 0xd) != 0;
        if (m_detected)
            m_sim->m_gameInfo->m_1fead5 = true;
        m_active = (d->m_flags & 8) && m_sensors->GetSensor(3);
        if (m_active)
        {
            if (d->m_range > m_sensors->GetSensor(3)->m_maxRange)
                m_active = false;
            if (d->m_70 == 0.0f)
                m_active = false;
        }
    }
    else
        m_detected = d->m_flags & 1;

    if (m_detected || ((d->m_flags & 0x10 || d->m_10 != 0.0f) && (d->m_flags2 & 0xd)))
        SetDetected();
    if (m_active || ((d->m_flags & 0x10 || d->m_10 != 0.0f) && (d->m_flags2 & 8)))
    {
        m_sim->m_gameInfo->m_1fea94 = true;
        m_sim->m_gameInfo->m_1fead0 = true;
    }
}

// FUNCTION: SH3 0x00501200
CGameInfoTorpedo::CGameInfoTorpedo(sRuntimeInstance **list) : sController(list), CMessage(true)
{
    Init(); GIS_Late();  // FITTED: empty late inline (emission order, item 104)
}

// FUNCTION: SH3 0x00501250
CGameInfoTorpedo::CGameInfoTorpedo(bool) : sController(0), CMessage(true)
{
    Init(); GIS_Late();  // FITTED: empty late inline (emission order, item 104)
}

// FUNCTION: SH3 0x005012a0
CGameInfoTorpedo::~CGameInfoTorpedo()
{
    Unlink(); GIS_Late();  // FITTED: empty late inline (emission order, item 104)
    if (g_pMonitorSim)
    {
        g_pMonitorSim->m_gameInfo->m_1fea68--;
        if (g_pMonitorSim->m_gameInfo->m_1fea68 == 0)
        {
            g_pMonitorSim->m_gameInfo->m_1fea6c = 0;
            g_pMonitorSim->m_gameInfo->m_1fea78 = 0;
        }
        if (m_counted)
            g_pMonitorSim->m_gameInfo->m_1fea6c--;
    }
}

// Insert into s_head: torpedoes with a known target range first, nearest target first; then
// the others by running time.
// FUNCTION: SH3 0x00501330
void CGameInfoTorpedo::Insert()
{
    CGameInfoTorpedo **pp = &s_head; GIS_Late();  // FITTED: empty late inline (emission order, item 104)
    while (*pp)
    {
        if (TargetRange(target) > 0.0f)
        {
            if (TargetRange((*pp)->target) <= 0.0f || TargetRange((*pp)->target) > TargetRange(target))
                break;
        }
        else if (TargetRange((*pp)->target) <= 0.0f && m_time < (*pp)->m_time)
            break;
        pp = &(*pp)->m_next;
    }
    m_next = *pp;
    *pp = this;
}

// Per frame: first frame inserts into the list; counts the running time; a torpedo that has lost
// its target leaves the "running at a target" count; remembers the target's network id.
// FUNCTION: SH3 0x005014a0
void CGameInfoTorpedo::Action(float dt)
{
    GIS_Late(); if (m_time == 0.0f)  // FITTED: empty late inline (emission order, item 104)
    {
        Insert();
        if (!s_current)
            s_current = s_head;
    }
    m_time += dt;
    if (g_pMonitorSim)
    {
        if (g_pMonitorSim->m_gameInfo->m_1fea58 >= 0x4e)
            return;
        if (TargetRange(target) <= 0.0f && m_counted)
        {
            g_pMonitorSim->m_gameInfo->m_1fea6c--;
            m_counted = false;
        }
    }
    if (m_target.IsNil())
    {
        CUnitObj *t = (CUnitObj *)target;
        if (t && t->m_net)
        {
            m_target = t->m_net->GetID();
            FindNetObject(m_target);
        }
    }
}

// Network copy: hook this controller onto the local model of the unit with id m_target.
// FUNCTION: SH3 0x00501590
void CGameInfoTorpedo::AttachToTarget()
{
    CUnitNet *unit = static_cast<CUnitNet *>(FindNetObject(m_target)); GIS_Late();  // FITTED: empty late inline (emission order, item 104)
    if (unit)
    {
        sObject *model = unit->m_model;
        if (model && model->IsKindOf(0x3689b344))
        {
            Link((sAutoList **)&model->controllers);
            Assign(model, 0, 0);
        }
    }
    Insert();
}

// Network message body: destination, target id (+ machine byte), running time.
// FUNCTION: SH3 0x005016a0
void CGameInfoTorpedo::Serialize(MsgNet::CMsgStream *stream)
{
    CSensorArchive *s = (CSensorArchive *)stream; GIS_M2();  // FITTED: three-level late inline (end sweep 3)
    s->Serialize(&m_To);
    s->Serialize(&m_target);
    s->SerializeUChar(&m_target.machine);
    s->SerializeInt(&m_time);
}
inline void GIS_Late() {} inline void GIS_Late2() { GIS_Late3(); } inline void GIS_Late3() {} inline void GIS_M2() { GIS_M3(); } inline void GIS_M3() { GIS_M4(); } inline void GIS_M4() {}  // FITTED (emission order)
// Inline functions of GameInfoSensor.h / IMessageNet.h whose out-of-line copies (emitted
// for the vtables) live in this TU:
// FUNCTION: SH3 0x00500c00
// CGameInfoTorpedo::GetClassID (ICF: also CGameInfoTorpedoClass::GetClassID)
// FUNCTION: SH3 0x00500c10
// CGameInfoMonitoringSensors::GetClassID (ICF: also its runtime class's)
// FUNCTION: SH3 0x00500c20
// MsgNet::TObjectCreator<CGameInfoTorpedo,0x8ca0>::GetCreator
#if 0   // defined inline in IMessageNet.h; this line tells sh3match which identical copy is which
MsgNet::IObjectCreator *MsgNet::TObjectCreator<CGameInfoTorpedo, 0x8ca0>::GetCreator()
#endif
// FUNCTION: SH3 0x00500c30
// MsgNet::TObjectCreator<CGameInfoTorpedo,0x8ca0>::GetName
#if 0
char const *MsgNet::TObjectCreator<CGameInfoTorpedo, 0x8ca0>::GetName()
#endif
// FUNCTION: SH3 0x00500d10
// CGameInfoTorpedo::IsKindOf
// FUNCTION: SH3 0x00500d40
// CGameInfoTorpedo::GetObjectType (ICF: also TObjectCreator::GetType)
// FUNCTION: SH3 0x00500d50
// CGameInfoTorpedo::GetPhysicalDest
// FUNCTION: SH3 0x00500e80
// CGameInfoMonitoringSensors::IsKindOf
// FUNCTION: SH3 0x005010e0
// MsgNet::TObjectCreator<CGameInfoTorpedo,0x8ca0>::`scalar deleting destructor'
// FUNCTION: SH3 0x00501120
// [thunk] CGameInfoTorpedo::`vector deleting destructor'`adjustor{64}'
// FUNCTION: SH3 0x00501130
// [thunk] CGameInfoTorpedo::`vector deleting destructor'`adjustor{68}'
// FUNCTION: SH3 0x00501140
// CGameInfoTorpedo::Clone
// FUNCTION: SH3 0x00501170
// CGameInfoMonitoringSensors::Clone
// FUNCTION: SH3 0x005011d0
// CGameInfoMonitoringSensorsClass::CreateInstance
// FUNCTION: SH3 0x005015f0
// CGameInfoMonitoringSensors::`scalar deleting destructor'
// FUNCTION: SH3 0x00501620
// MsgNet::TObjectCreator<CGameInfoTorpedo,0x8ca0>::CreateObject
// FUNCTION: SH3 0x00501650
// CGameInfoTorpedoClass::CreateInstance
// FUNCTION: SH3 0x00501680
// CGameInfoTorpedo::`scalar deleting destructor'
