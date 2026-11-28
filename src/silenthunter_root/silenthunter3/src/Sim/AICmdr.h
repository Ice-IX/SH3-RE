// AICmdr.h - the AI commanders of SH3Sim (FITTED file name; the runtime class names
// "cmdr_AIUnit", "cmdr_AIFight", "cmdr_AIShip" and their descriptions are attested).  The chain is
// cmdr_AIUnit (TU 20) <- cmdr_AIFight (TU 17) <- cmdr_AIShip (TU 19) <- cmdr_AIAirplane (TU 15) and
// cmdr_AIHumanSub (TU 18); cmdr_AICostalDefense (TU 16) derives from cmdr_AIFight.  The base ctors
// live in the later TUs (AIUnit 0x1001de30/0x1001df00, AIShip 0x100193b0/0x100194e0), so the first
// commander objects call them out of line.  Every member, slot and helper name is FITTED;
// re/docs/sh3sim.md.
//
// Image: SH3Sim.act.  In game terms the AI of every computer-controlled unit: cmdr_AIUnit (group,
// waypoints, formation, hostility), cmdr_AIFight (sensors, contacts, gunnery, searchlights),
// cmdr_AIShip (ship handling, anti-submarine tactics, damage reaction), cmdr_AIAirplane (flying and
// bombing), cmdr_AICostalDefense (shore batteries) and cmdr_AIHumanSub (the player's boat as an AI
// unit).  The commanders run only on the master copy of a unit.  Positions are in metres here.
#ifndef SIM_AICMDR_H
#define SIM_AICMDR_H
#include "Sim.h"

#define AIUNIT_CLASSID          0x4F5E4AE3
#define AIFIGHT_CLASSID         0xE3515253
#define AISHIP_CLASSID          0x4DCAB593
#define SIMAIUNITNET_CLASSID    0xCF4FE1C3
#define SIMAIFIGHTNET_CLASSID   0xED7A20B3
#define SIMAISHIPNET_CLASSID    0x6F9CA3E3
#define UNIT_CLASSID            0xCFEBB343      // CSimUnit (SimUnit.h)
#define SIMMSG_IID_TARGET       0x4B911073      // SIMMSG_QUERYKIND: the SSimFound interface
#define SIMMSG_IID_178          0xBEFC9973      // SIMMSG_QUERYKIND: the +0x178 interface

class cmdr_AIUnit;
struct SAIGroup;
class obj_Sensor;
class CSimAIGun;

// The unit's armament (its SIMMSG_IID_178 interface, SCostal178's layout).   // FITTED view
struct SSimArmament
{
    int           m_n0;
    SSimAutoList *m_pWeapons;               // +0x04  the guns (m_nC: a wpn_Cannon-like turret)
    SSimAutoList *m_pLights;                // +0x08  the searchlights
    obj_Sensor   *m_apSensors[4];           // +0x0C
};

// A formation of AI groups (sh3.exe's AI).   // FITTED stand-in
struct SAIFormation
{
    char        _0[0x28];
    SAIGroup  **m_ppGroups;                 // +0x28
    int         m_nGroups;                  // +0x2C
    int         _30;
    SAIGroup   *m_pLeader;                  // +0x34
};

// An AI group record of sh3.exe (one per unit): the commander's side, type and waypoints.   // FITTED stand-in
struct SAIGroup
{
    int           _0;
    cmdr_AIUnit  *m_pCmdr;                  // +0x04  the commander driving the group
    char          _8[0x28 - 0x08];
    void        **m_ppWaypoints;            // +0x28
    int           m_nWaypoints;             // +0x2C
    int           _30;
    int           m_nWaypoint;              // +0x34
    char          _38[0x4c - 0x38];
    int           m_nType;                  // +0x4C
    char          _50[0x5c - 0x50];
    int           m_nSide;                  // +0x5C
    char          _60[0x74 - 0x60];
    SAIFormation *m_pFormation;             // +0x74
    int           _78;
    int           m_n7C;                    // +0x7C
    char          _80[0x98 - 0x80];
    unsigned int  m_nSkill;                 // +0x98
};

// sh3.exe's AI manager (CGameSim +0x7ec).   // FITTED stand-in
struct CSimAIHost
{
    virtual void vf0() = 0;
    virtual void vf1() = 0;
    virtual void vf2() = 0;
    virtual void vf3() = 0;
    virtual void vf4() = 0;
    virtual void SetWaypoint(SAIGroup *g, int i) = 0;                         // +0x14
    virtual void Detach(SAIGroup *g, int unit, int p) = 0;                    // +0x18
    virtual void Disband(SAIFormation *f) = 0;                                // +0x1C
    virtual void Leave(SAIGroup *g) = 0;                                      // +0x20
    virtual void Promote(SAIGroup *g) = 0;                                    // +0x24
};

// Clear a link: detach from the target and notify the owner (CSimLink's inline pattern).   // FITTED
__forceinline void SimUnlink(CSimLink *l)   // FITTED forceinline (LTCG keeps it out of line otherwise)
{
    if (l->m_pTarget) {
        l->Remove();
        l->m_pTarget = 0;
        l->Notify();
    }
}

// AI-01 (FixAIAfterLoad; AIShip.cpp): called by the fight and ship commanders' Refresh.  With the fix on
// and c a started commander that has become master and still drives its unit: a unit controller
// without a network side (the shore battery) becomes master with it, and the commander runs again.
void SimAIAfterLoadRefresh(CSimController *c);
#define SIMMSG_AI_RESHIFT       0xA1F7E501      // AI-01: sh3.exe's SetupGroup while a save loads: redo the formation waypoint shift (new message)

// The net side of the AI commanders (0x84 bytes, vftable 0x10036810).  Refresh (0x100246b0, in a
// later object) runs the commander only on the master.
class CSimAIUnitNet : public CSimNetCtl
{
public:
    CSimAIUnitNet(CSimController *ctl) : CSimNetCtl(ctl) { CSimAIUnitNet::Refresh(); }
    virtual unsigned int GetClassID() { return SIMAIUNITNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMAIUNITNET_CLASSID || CSimNetCtl::IsKindOf(id); }
    virtual void Action(float) {}
    virtual void Refresh()
    {
        CSimController *c = m_pCtl;
        if (c->m_bMaster)
            c->running = true;
        else if (c->m_bStarted)
            c->running = false;
    }
    virtual void SerializeState(CMsgStream *s);
};

// vftable 0x10036920; ctor 0x10016640 (this eax, controller ecx).
class CSimAIFightNet : public CSimAIUnitNet
{
public:
    __declspec(noinline) CSimAIFightNet(CSimController *ctl) : CSimAIUnitNet(ctl) { CSimAIFightNet::Refresh(); }   // FITTED noinline (out of line in the original)
    virtual unsigned int GetClassID() { return SIMAIFIGHTNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMAIFIGHTNET_CLASSID || CSimAIUnitNet::IsKindOf(id); }
    virtual void Refresh()
    {
        CSimController *c = m_pCtl;
        if (c->m_bMaster)
            c->running = true;
        else if (c->m_bStarted)
            c->running = false;
        SimAIAfterLoadRefresh(c);           // AI-01: the shore battery's unit has no network side
    }
    virtual void SerializeState(CMsgStream *s);
};

// vftable 0x10036d18, 0x88 bytes (created by cmdr_AIShip::CreateNet).
class CSimAIShipNet : public CSimAIFightNet
{
public:
    int m_n84;                              // +0x84

    CSimAIShipNet(CSimController *ctl) : CSimAIFightNet(ctl) { m_n84 = 0; }
    virtual void Refresh() { m_n84 = 0; SimAIAfterLoadRefresh(m_pCtl); }   // 16 (0x1002d580; P10: the original's override, which does not call the base).  AI-01: restart on master
    virtual unsigned int GetClassID() { return SIMAISHIPNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMAISHIPNET_CLASSID || CSimAIFightNet::IsKindOf(id); }
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10025400
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x100252b0
};

// A point of a fight commander's lists (0xa8 bytes, vftable 0x10036858; ctor 0x10016950: this esi,
// list eax; Reset 0x100169f0: this eax).
class CAIPoint : public sAutoList
{
public:
    int      m_nC;                          // +0x0C
    union { int m_n10; float m_f10; };      // +0x10  time since the last sighting
    union { void *m_p14; unsigned int m_nFlags; };  // +0x14  the link's notify slot; bits 0-3: seen by sensor type, 0x10 lost, 0x20 new
    int      m_n18;                         // +0x18  the flags of the last pass
    int      m_n1C;                         // +0x1C  the unit's kind
    CSimLink m_Link;                        // +0x20
    union {
        struct { int m_n64, m_n68, m_n6C, m_n70; };
        float m_afRate[4];                  // +0x64  detection rate per sensor type
    };
    float    m_f74, m_f78, m_f7C;           // +0x74  a position
    float    m_f80, m_f84, m_f88;           // +0x80
    float    m_f8C, m_f90, m_f94;           // +0x8C
    union { int m_n98; float m_fDist; };    // +0x98
    union { int m_n9C; float m_fSpeed; };   // +0x9C  along +0x8C
    union { int m_nA0; float m_fRange; };   // +0xA0
    union { int m_nA4; float m_fAngle; };   // +0xA4  bearing in the own frame

    __declspec(noinline) CAIPoint(sAutoList **list);                       // FITTED noinline (out of line in the original)
    virtual ~CAIPoint() { Reset(); }
    __declspec(noinline) void Reset();                                     // FITTED noinline (out of line in the original, this in eax)
    __forceinline void Clear()                                             // Reset's body (inlined by LTCG in cmdr_AIFight::vf30; FITTED)
    {
        m_nC = 0;
        m_n10 = 0;
        m_p14 = (void *)(m_n18 = 0);
        m_n1C = 0;
        SimUnlink(&m_Link);
        memset(&m_n64, 0, 16);
    }
    CAIPoint &CopyFrom(CAIPoint *src);                                     // 0x10016a50 (this esi, src edi; FITTED name)
    float MaxRate();                                                       // 0x10016710 (FITTED name)
    __declspec(noinline) void SetUnit(sRefTarget *unit);                   // 0x10016780 (this ecx, unit eax; FITTED name, noinline)
};

// The unit commander (0xd8 bytes, vftable 0x10036db0, 28 slots).
class cmdr_AIUnit : public CSimLinked
{
public:
    bool          m_b9C;                    // +0x9C
    int           m_nA0;                    // +0xA0  scan marker: the fight commander that already holds this unit as a contact
    SAIGroup     *m_pGroup;                 // +0xA4
    int           m_nKind;                  // +0xA8  from the group type (SimAIKind, AIUnit.cpp: 0..6)
    SSimAutoList  m_List;                   // +0xAC  m_nC: this; in the list of all commanders (s_p45988)
    float         m_fSkill;                 // +0xBC  1; the crew skill factor 0.2..1.0
    float         m_fC0;                    // +0xC0  -500; the terrain height under the unit (m, negative: sea floor)
    int           m_nC4;
    double        m_dHostile;               // +0xC8  seconds left (a neutral's attacker counts as hostile meanwhile)
    int           m_nD0;                    // +0xD0  the number of ships attacking this unit (cmdr_AIShip::vf35)
    int           m_nD4;

    cmdr_AIUnit(sRuntimeInstance **list, sObject *owner);                  // 0x1001de30
    cmdr_AIUnit(cmdr_AIUnit &other);                                       // 0x1001df00
    virtual ~cmdr_AIUnit();                                                // AIUnit.cpp (LTCG inlines it)
    virtual unsigned int GetClassID() { return AIUNIT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIUNIT_CLASSID || CSimLinked::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);        // 0x1001e250
    virtual sRuntimeInstance *Clone() { return new cmdr_AIUnit(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1001dfd0
    virtual int Init();                                                    // 0x1001e040
    virtual void Update(float dt);                                         // 0x1001e5a0
    virtual void CreateNet() { new CSimAIUnitNet(this); }
    virtual void Leave(int p);                                             // 26 0x1001e3a0
    virtual void LeaveFormation();                                         // 27 0x1001e410
    void NextWaypoint();   /* 0x1001e4a0 (this esi; FITTED name) */   __declspec(noinline) void LeaveGroup();                                // 0x1001e380 (this eax; FITTED noinline: one caller, out of line in the original)

    CSimAIHost *AIHost() { return *(CSimAIHost **)((char *)m_pGame + 0x7ec); }
    cmdr_AIUnit *Leader()                                                  // 0x1001e360 (this eax)
    {
        SAIFormation *f = m_pGroup->m_pFormation;
        if (f && f->m_pLeader && f->m_pLeader != m_pGroup)
            return f->m_pLeader->m_pCmdr;
        return this;
    }
};

class cmdr_AIUnitClass : public CRuntimeProps
{
public:
    cmdr_AIUnitClass();                                                    // AIUnit.cpp (LTCG inlines it)
    virtual unsigned int GetClassID() { return AIUNIT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new cmdr_AIUnit(list, (sObject *)id0);
    }
};

// The fight commander (0xf8 bytes, vftable 0x10036968, 35 slots).
class cmdr_AIFight : public cmdr_AIUnit
{
public:
    SSimArmament *m_pD8;                    // +0xD8  the unit's +0x178 interface
    bool      m_bDC;                        // +0xDC  a target in a sensor's range
    bool      m_bDD;                        // +0xDD  1
    union { int m_nE0; float m_fE0; };      // +0xE0  the scan period
    union { int m_nE4; float m_fE4; };      // +0xE4  the time since the last scan
    CAIPoint *m_pE8;                        // +0xE8  list
    CAIPoint *m_pEC;                        // +0xEC  list
    union { int m_nF0; SSimAutoList *m_pUnits; };   // +0xF0  the guns engaged (wpn_Cannon's +0x11C)
    float     m_fF4;                        // +0xF4  a timer

    cmdr_AIFight(sRuntimeInstance **list, sObject *owner);                 // AIFight.cpp (LTCG inlines it)
    cmdr_AIFight(cmdr_AIFight &other);                                     // AIFight.cpp (LTCG inlines it)
    virtual ~cmdr_AIFight();                                               // AIFight.cpp (LTCG inlines it)
    virtual unsigned int GetClassID() { return AIFIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIFIGHT_CLASSID || cmdr_AIUnit::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);        // 0x10016ca0
    virtual sRuntimeInstance *Clone() { return new cmdr_AIFight(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10016b70
    virtual int Init();                                                    // 0x10016bb0
    virtual void Update(float dt)
    {
        cmdr_AIUnit::Update(dt);
        if (running) {
            m_bDD = false;
            vf30(dt);
            vf31();
            vf33();
            vf34(dt);
        }
    }
    virtual void CreateNet();                                              // 0x10016b80
    virtual void Leave(int p);                                             // 26 0x10016d20
    virtual CAIPoint *NewPoint()                                           // 28
    {
        if (!m_pEC)
            return new CAIPoint((sAutoList **)&m_pEC);
        return m_pEC;
    }
    virtual void ClearPoints();                                            // 29 0x100179d0
    virtual void vf30(float dt);                                           // 30 0x10017a30
    virtual void vf31();                                                   // 31 0x10017e80
    virtual bool vf32(int) { return true; }                                // 32 (0x10001020)
    virtual void vf33();                                                   // 33 0x10018170
    virtual void vf34(float dt);                                           // 34 0x10018d00

    __declspec(noinline) void ReleaseUnits();                              // 0x10018010 (this on the stack; FITTED noinline)
    void Detect(CAIPoint *p, cmdr_AIUnit *u, float t);                     // 0x10016d40 (p in eax; FITTED name)
    void Activate(CAIPoint *p);                                            // 0x10016890 (p in esi; FITTED name)
    bool Engage(float *pos, float delay, float range);                       // 0x10018af0 (pos in eax; FITTED name)
    void Assign(CSimAIGun *g, float yaw, float pitch, float range, float delay); // 0x100180d0 (g in eax; FITTED name)
};

class cmdr_AIFightClass : public cmdr_AIUnitClass
{
public:
    cmdr_AIFightClass();                                                   // AIFight.cpp (LTCG inlines it)
    virtual unsigned int GetClassID() { return AIFIGHT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new cmdr_AIFight(list, (sObject *)id0);
    }
};

// A link that holds a counter of its target (0x48 bytes, vftable 0x10036b1c; dtor 0x1001dcf0 and
// the members below: this in esi).
class CSimCountLink : public CSimLink
{
public:
    int *m_pCount;                          // +0x44

    CSimCountLink() { m_ppNotify = (void **)&m_pCount; m_pCount = 0; }
    ~CSimCountLink();                                                      // 0x1001dcf0
    void Set(sRefTarget *t, int *count);                                   // 0x1001dc30 (this esi, t eax, count ecx; FITTED name)
    void Clear()                                                           // 0x1001dca0 (this esi)
    {
        if (m_pCount) {
            --*m_pCount;
            m_pCount = 0;
        }
        SimUnlink(this);
    }
};

// The ship commander (0x198 bytes, vftable 0x10036b48, 40 slots).
class cmdr_AIShip : public cmdr_AIFight
{
public:
    int           m_nF8;                    // +0xF8  the ship (CSimUnit) commanded
    int           m_nFC;                    // +0xFC  the chosen target contact (CAIPoint *)
    CSimCountLink m_Target;                 // +0x100 the target unit, counted as one attacker of it
    int           m_n148;                   // +0x148 the incoming torpedo spotted last (vf30); nonzero: evading
    sVirtual     *m_p14C;                   // +0x14C  owned; the order list (CAIShipOrder, AIShip.cpp)
    SSimAutoList  m_List2;                  // +0x150  m_nC: this; the entry in the followed group's members
    sVirtual     *m_p160;                   // +0x160  owned; the groups this ship leads (CAIShipGroup)
    cmdr_AIShip  *m_p164;                   // +0x164  the group this ship follows
    float         m_f168;                   // +0x168  100 (500 from 1942 on): the deepest depth charge setting (m)
    float         m_f16C, m_f170, m_f174;   // +0x16C  the station offset to the formation leader (side, -, along the course)
    float         m_f178, m_f17C, m_f180;   // +0x178  the ship's heading vector
    int           m_n184;                   // +0x184
    union { int m_n188; float m_f188; };    // +0x188  the time to the next vf39
    int           m_n18C, m_n190;           // +0x18C
    int           m_n194;

    cmdr_AIShip(sRuntimeInstance **list, sObject *owner);                  // 0x100193b0 (this esi)
    cmdr_AIShip(cmdr_AIShip &other);                                       // 0x100194e0 (this esi, source eax)
    __declspec(noinline) virtual ~cmdr_AIShip();                           // 0x10019600; ??_G 0x100194c0 (FITTED noinline: STUB)
    virtual unsigned int GetClassID() { return AISHIP_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AISHIP_CLASSID || cmdr_AIFight::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);        // 0x10019ad0
    virtual sRuntimeInstance *Clone() { return new cmdr_AIShip(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100196e0
    __declspec(noinline) virtual int Init();                               // 0x10019740 (FITTED noinline: STUB)
    virtual void Update(float dt);                                         // 0x100199d0
    virtual void CreateNet();                                              // 0x100196f0
    virtual void Leave(int p);                                             // 26 0x10019d70
    virtual void LeaveFormation();                                         // 27 0x10019df0
    virtual CAIPoint *NewPoint();                                          // 28 0x1001a220
    virtual void ClearPoints();                                            // 29 0x1001a420
    virtual void vf30(float dt);                                           // 30 0x1001a490
    virtual bool vf32(int);                                                // 32 0x1001aae0
    virtual void vf35();                                                   // 35 0x1001a2b0
    virtual void vf36(float dt);                                           // 36 0x1001a830
    virtual void vf37(float dt);                                           // 37 0x1001cab0
    virtual void vf38();                                                   // 38 0x1001d110
    virtual void vf39();                                                   // 39 0x1001da20
    void ReshiftWaypoints();                                               // AI-01 (new)

    void Unfollow();                                                       // 0x100190d0 (this edi; FITTED name)
    void DropFollowers();                                                  // 0x1001a800 (this eax; FITTED name)
};

// The ship commander's runtime class (ctor 0x10019340, this in esi; called by the derived
// commanders' class ctors).
class cmdr_AIShipClass : public cmdr_AIFightClass
{
public:
    __declspec(noinline) cmdr_AIShipClass();                               // 0x10019340 (FITTED noinline)
    virtual unsigned int GetClassID() { return AISHIP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new cmdr_AIShip(list, (sObject *)id0);
    }
};

#endif // SIM_AICMDR_H
