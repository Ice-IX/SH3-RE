// AICmdr.h - the AI commanders of SH3Sim (our file name; the runtime class names
// "cmdr_AIUnit", "cmdr_AIFight", "cmdr_AIShip" and their descriptions are attested).  The chain is
// cmdr_AIUnit (TU 20) <- cmdr_AIFight (TU 17) <- cmdr_AIShip (TU 19) <- cmdr_AIAirplane (TU 15) and
// cmdr_AIHumanSub (TU 18); cmdr_AICostalDefense (TU 16) derives from cmdr_AIFight.  The base ctors
// live in the later TUs (AIUnit 0x1001de30/0x1001df00, AIShip 0x100193b0/0x100194e0), so the first
// commander objects call them out of line.  Every member, slot and helper name is ours;
// re/archive/docs/sh3sim.md.
//
// Image: SH3Sim.act.  In game terms the AI of every computer-controlled unit: cmdr_AIUnit (group,
// waypoints, formation, hostility), cmdr_AIFight (sensors, contacts, gunnery, searchlights),
// cmdr_AIShip (ship handling, anti-submarine tactics, damage reaction), cmdr_AIAirplane (flying and
// bombing), cmdr_AICostalDefense (shore batteries) and cmdr_AIHumanSub (the player's boat as an AI
// unit).  The commanders run only on the master copy of a unit.  Positions are in metres here.
#ifndef SIM_AICMDR_H
#define SIM_AICMDR_H
#include "Sim.h"
#include "../SimData/SimData.h"     // CUnit / CUnitGroup: the unit's mission record and its formation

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
class obj_Sensor;
class wpn_Cannon;

// The unit's armament interface (query id 0xBEFC9973, SIMMSG_IID_178): unit_Ship's second base (+0x2B8)
// and unit_CostalDefense's (+0x178).  The attached weapons and sensors register in it.
struct SSimArmament
{
    int           m_nLight;                 // +0x00  (float) an extra light on the unit, added by unit_Ship::GetLight and fading (ComputeForces)
    SSimAutoList *m_pWeapons;               // +0x04  the guns (m_nMember: a wpn_Cannon)
    SSimAutoList *m_pLights;                // +0x08  the searchlights (m_nMember: a wpn_Searchlight)
    obj_Sensor   *m_apSensors[4];           // +0x0C
    SSimArmament() { m_nLight = 0; m_pWeapons = m_pLights = 0; memset(m_apSensors, 0, sizeof(m_apSensors)); }
};

// The unit's mission record is SimData's CUnit (every obj_Hydro's SSimFound::m_p, the commander's
// m_pRecord); its CUnitGroup (CUnit::m_pGroup) is the formation, m_pLeader the leading unit.  sh3.exe
// keeps the commander that drives a unit in the record's CTypeID::m_lTypeID (+0x04; the record's own
// type comes from the virtual GetTypeID): cmdr_AIUnit::Init sets it, Leave and the commander's
// destructor clear it (MisUnits.cpp's ReleaseSunkCommander reads it).
inline cmdr_AIUnit *&SimUnitCmdr(CUnit *u) { return *(cmdr_AIUnit **)&u->m_lTypeID; }

class CMisUnitsConfig;   // sh3.exe's AI manager (CGameSim::m_units; Mission/MisUnitsConfig.h): cmdr_AIUnit::AIHost (SimAIHost.h)

// AI-01 (FixAIAfterLoad; AIShip.cpp): called by the fight and ship commanders' Refresh.  With the fix on
// and c a started commander that has become master and still drives its unit: a unit controller
// without a network side (the shore battery) becomes master with it, and the commander runs again.
void SimAIAfterLoadRefresh(CSimController *c);
#define SIMMSG_AI_RESHIFT       0xA1F7E501      // AI-01: sh3.exe's SetupGroup while a save loads: redo the formation waypoint shift (new message)

// [Debug] AIAfterLoadLog (diagnostic for AI-01 on x64, 2026-12-20; AIShip.cpp): AIAfterLoad.log next to sh3.exe.
// Off by default: one test of a cached int at each log point.
#define SIMMSG_AI_DIAG          0xA1F7E502      // sh3.exe at the end of a load (with the log on): p1 the unit's index in the sweep
int  SimAILoadLogOn();
void SimAILoadLog(const char *fmt, ...);
void SimAILoadLogCmdr(const char *what, CSimController *c);     // one line: the commander's and its unit's flags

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

// vftable 0x10036920; ctor 0x10016640.
class CSimAIFightNet : public CSimAIUnitNet
{
public:
    CSimAIFightNet(CSimController *ctl) : CSimAIUnitNet(ctl) { CSimAIFightNet::Refresh(); }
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
    int m_nContactSends;                    // +0x84  the sContactMsg sends left (SendNetMessage: 6 while the target point has a type-3 rate, one per call)

    CSimAIShipNet(CSimController *ctl) : CSimAIFightNet(ctl) { m_nContactSends = 0; }
    virtual void Refresh() { m_nContactSends = 0; SimAIAfterLoadRefresh(m_pCtl); }   // 16 (0x1002d580; 1.4b's override does not call the base).  AI-01: restart on master
    virtual unsigned int GetClassID() { return SIMAISHIPNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMAISHIPNET_CLASSID || CSimAIFightNet::IsKindOf(id); }
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10025400
    virtual int SendNetMessage(int msg, uintptr_t p1, uintptr_t p2);  // 0x100252b0
};

// A point of a fight commander's lists (0xa8 bytes, vftable 0x10036858; ctor 0x10016950, Reset
// 0x100169f0).
class CAIPoint : public sAutoList
{
public:
    int      m_nLevel;                      // +0x0C  the contact level SimAIState(m_nFlags) (AIFight.cpp): 3 seen by sensor type 0/3, 2 by type 1/2, 1 lost, 0 none
    union { int m_nUnseenTimeBits; float m_fUnseenTime; }; // +0x10  time since the last sighting (the int view: the net copy, SimNetEx.cpp)
    union { void *m_pNotify; unsigned int m_nFlags; unsigned char m_cFlags; };  // +0x14  the link's notify slot (m_Link.m_ppNotify, ctor); bits 0-3: seen by sensor type, 0x10 lost, 0x20 new (sh3.exe reads the low byte)
    int      m_nLastFlags;                  // +0x18  the flags of the last pass
    int      m_nKind;                       // +0x1C  the unit's kind
    CSimLink m_Link;                        // +0x20
    union {
        struct { int m_nRateBits0, m_nRateBits1, m_nRateBits2, m_nRateBits3; };   // the int views (net copy, sContactMsg)
        float m_afRate[4];                  // +0x64  detection rate per sensor type
    };
    float    m_fPosX, m_fPosY, m_fPosZ;     // +0x74  the contact's position (Detect: its frame's t; dead-reckoned by Scan's caller 0x10017a30)
    float    m_fDirX, m_fDirY, m_fDirZ;     // +0x80  the unit direction from the own unit to the contact (Detect, Scan: normalized pos - own)
    float    m_fHeadX, m_fHeadY, m_fHeadZ;  // +0x8C  the contact's heading (Detect: its frame's z axis)
    union { int m_nDistBits; float m_fDist; };    // +0x98  (the int views: the net copy and CopyFrom)
    union { int m_nSpeedBits; float m_fSpeed; };   // +0x9C  along +0x8C
    union { int m_nRangeBits; float m_fRange; };   // +0xA0
    union { int m_nAngleBits; float m_fAngle; };   // +0xA4  bearing in the own frame

    CAIPoint(sAutoList **list);
    virtual ~CAIPoint() { Reset(); }
    void Reset();
    inline void Clear()                                             // Reset's body (inlined in cmdr_AIFight::Scan)
    {
        m_nLevel = 0;
        m_nUnseenTimeBits = 0;
        m_pNotify = (void *)(intptr_t)(m_nLastFlags = 0);
        m_nKind = 0;
        SimUnlink(&m_Link);
        memset(&m_nRateBits0, 0, 16);
    }
    CAIPoint &CopyFrom(CAIPoint *src);                                     // 0x10016a50 (our name)
    float MaxRate();                                                       // 0x10016710 (our name)
    void SetUnit(sRefTarget *unit);                   // 0x10016780 (our name)
};

// The unit commander (0xd8 bytes, vftable 0x10036db0, 28 slots).
class cmdr_AIUnit : public CSimLinked
{
public:
    bool          m_unused_9C;              // +0x9C  set false by both ctors and copied; nothing reads it (all modules checked)
    intptr_t      m_nScanMark;              // +0xA0  scan marker: the fight commander that already holds this unit as a contact
    CUnit        *m_pRecord;                // +0xA4  the unit's mission record (its SSimFound::m_p)
    int           m_nKind;                  // +0xA8  from the group type (SimAIKind, AIUnit.cpp: 0..6)
    SSimAutoList  m_List;                   // +0xAC  m_nMember: this; in the list of all commanders (s_p45988)
    float         m_fSkill;                 // +0xBC  1; the crew skill factor 0.2..1.0
    float         m_fTerrainHeight;         // +0xC0  -500; the terrain height under the unit (m, negative: sea floor)
    int           _pad_C4;                  // +0xC4  alignment of m_dHostile; nothing reads or writes it
    double        m_dHostile;               // +0xC8  seconds left (a neutral's attacker counts as hostile meanwhile)
    int           m_nAttackers;             // +0xD0  the number of ships attacking this unit (cmdr_AIShip::ChooseTarget)
    int           _pad_D4;                  // +0xD4  tail padding to 0xd8 (8-byte aligned); nothing reads or writes it

    cmdr_AIUnit(sRuntimeInstance **list, sObject *owner);                  // 0x1001de30
    cmdr_AIUnit(cmdr_AIUnit &other);                                       // 0x1001df00
    virtual ~cmdr_AIUnit();                                                // AIUnit.cpp (inlined in 1.4b)
    virtual unsigned int GetClassID() { return AIUNIT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIUNIT_CLASSID || CSimLinked::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);        // 0x1001e250
    virtual sRuntimeInstance *Clone() { return new cmdr_AIUnit(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1001dfd0
    virtual int Init();                                                    // 0x1001e040
    virtual void Update(float dt);                                         // 0x1001e5a0
    virtual void CreateNet() { new CSimAIUnitNet(this); }
    virtual void Leave(int p);                                             // 26 0x1001e3a0
    virtual void LeaveFormation();                                         // 27 0x1001e410
    void NextWaypoint();   /* 0x1001e4a0 (our name) */   void LeaveGroup();                                // 0x1001e380

    inline CMisUnitsConfig *AIHost();                                     // SimAIHost.h
    cmdr_AIUnit *Leader()                                                  // 0x1001e360
    {
        CUnitGroup *f = m_pRecord->m_pGroup;
        if (f && f->m_pLeader && f->m_pLeader != m_pRecord)
            return SimUnitCmdr(f->m_pLeader);
        return this;
    }
};

class cmdr_AIUnitClass : public CRuntimeProps
{
public:
    cmdr_AIUnitClass();                                                    // AIUnit.cpp (inlined in 1.4b)
    virtual unsigned int GetClassID() { return AIUNIT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new cmdr_AIUnit(list, (sObject *)id0);
    }
};

// The fight commander (0xf8 bytes, vftable 0x10036968, 35 slots).
ENG_HIDES(4264) class cmdr_AIFight : public cmdr_AIUnit   // Assign(wpn_Cannon *, ...) overloads sController::Assign(void *, bool *, bool *), as in 1.4b
{
public:
    SSimArmament *m_pArmament;              // +0xD8  the unit's +0x178 interface
    bool      m_bTargetInRange;             // +0xDC  a target in a sensor's range
    bool      m_bContactsScanned;           // +0xDD  1; false at each Update, then Scan: a scan pass ran with contacts held before or after (ShareContact and FireControl run only then)
    union { int m_nScanPeriodBits; float m_fScanPeriod; }; // +0xE0  the scan period
    union { int m_nSinceScanBits; float m_fSinceScan; }; // +0xE4  the time since the last scan
    CAIPoint *m_pContacts;                  // +0xE8  the contact list (Scan, Activate; sh3.exe's sensors page and ShellCounter read it)
    CAIPoint *m_pFreePoints;                // +0xEC  the free points NewPoint reuses (Scan moves dropped contacts here)
    union { intptr_t m_nUnitsAddr; SSimAutoList *m_pUnits; };   // +0xF0  the guns engaged (wpn_Cannon's +0x11C)
    float     m_fEngageWait;                // +0xF4  Engage refuses while nonzero; CountDownTimer runs it to 0 (1.4b never sets it nonzero: only 0 stores)

    obj_Sensor *GetSensor(int type);        // sh3.exe's (0x4a50f0, Menu/NavMap.cpp): m_pArmament's sensor of a type, or 0
    cmdr_AIFight(sRuntimeInstance **list, sObject *owner);                 // AIFight.cpp (inlined in 1.4b)
    cmdr_AIFight(cmdr_AIFight &other);                                     // AIFight.cpp (inlined in 1.4b)
    virtual ~cmdr_AIFight();                                               // AIFight.cpp (inlined in 1.4b)
    virtual unsigned int GetClassID() { return AIFIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIFIGHT_CLASSID || cmdr_AIUnit::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);        // 0x10016ca0
    virtual sRuntimeInstance *Clone() { return new cmdr_AIFight(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10016b70
    virtual int Init();                                                    // 0x10016bb0
    virtual void Update(float dt)
    {
        cmdr_AIUnit::Update(dt);
        if (running) {
            m_bContactsScanned = false;
            Scan(dt);
            ShareContact();
            FireControl();
            CountDownTimer(dt);
        }
    }
    virtual void CreateNet();                                              // 0x10016b80
    virtual void Leave(int p);                                             // 26 0x10016d20
    virtual CAIPoint *NewPoint()                                           // 28
    {
        if (!m_pFreePoints)
            return new CAIPoint((sAutoList **)&m_pFreePoints);
        return m_pFreePoints;
    }
    virtual void ClearPoints();                                            // 29 0x100179d0
    virtual void Scan(float dt);                                           // 30 0x10017a30
    virtual void ShareContact();                                                   // 31 0x10017e80
    virtual bool ReportContact(intptr_t) { return true; }                                // 32 (0x10001020)
    virtual void FireControl();                                                   // 33 0x10018170
    virtual void CountDownTimer(float dt);                                           // 34 0x10018d00

    void ReleaseUnits();                              // 0x10018010
    void Detect(CAIPoint *p, cmdr_AIUnit *u, float t);                     // 0x10016d40 (our name)
    void Activate(CAIPoint *p);                                            // 0x10016890 (our name)
    bool Engage(float *pos, float delay, float range);                       // 0x10018af0 (our name)
    ENG_HIDES(4263) void Assign(wpn_Cannon *g, float yaw, float pitch, float range, float delay); // 0x100180d0 (our name)
};

class cmdr_AIFightClass : public cmdr_AIUnitClass
{
public:
    cmdr_AIFightClass();                                                   // AIFight.cpp (inlined in 1.4b)
    virtual unsigned int GetClassID() { return AIFIGHT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new cmdr_AIFight(list, (sObject *)id0);
    }
};

// A link that holds a counter of its target (0x48 bytes, vftable 0x10036b1c; dtor 0x1001dcf0).
class CSimCountLink : public CSimLink
{
public:
    int *m_pCount;                          // +0x44

    CSimCountLink() { m_ppNotify = (void **)&m_pCount; m_pCount = 0; }
    ~CSimCountLink();                                                      // 0x1001dcf0
    void Set(sRefTarget *t, int *count);                                   // 0x1001dc30 (our name)
    void Clear()                                                           // 0x1001dca0
    {
        if (m_pCount) {
            --*m_pCount;
            m_pCount = 0;
        }
        SimUnlink(this);
    }
};

// The ship commander (0x198 bytes, vftable 0x10036b48, 40 slots).
class CAIShipGroup;   // AIShip.cpp

class cmdr_AIShip : public cmdr_AIFight
{
public:
    intptr_t      m_nShip;                  // +0xF8  the ship (CSimUnit) commanded
    intptr_t      m_nTargetPoint;           // +0xFC  the chosen target contact (CAIPoint *)
    CSimCountLink m_Target;                 // +0x100 the target unit, counted as one attacker of it
    intptr_t      m_nTorpedoSeen;           // +0x148 the incoming torpedo spotted last (Scan); nonzero: evading
    sVirtual     *m_pOrders;                // +0x14C  owned; the order list (CAIShipOrder, AIShip.cpp)
    SSimAutoList  m_List2;                  // +0x150  m_nMember: this; the entry in the followed group's members
    sVirtual     *m_pLedGroups;             // +0x160  owned; the groups this ship leads (CAIShipGroup)
    CAIShipGroup *m_pFollowGroup;           // +0x164  the group this ship follows
    float         m_fMaxDCDepth;            // +0x168  100 (500 from 1942 on): the deepest depth charge setting (m)
    float         m_fStationSide, m_fStationUp, m_fStationAlong; // +0x16C  the station offset to the formation leader (side, up, along the course)
    float         m_fHeadingX, m_fHeadingY, m_fHeadingZ; // +0x178  the ship's heading vector
    int           m_nStationDistBits;       // +0x184 (float) the distance to the station, SimAIShipKeep's result (Navigate); the leader choice weighs it
    union { int m_nNextDamageCheckBits; float m_fNextDamageCheck; }; // +0x188  the time to the next CheckDamage
    int           m_nDamageBits, m_nFloodBits; // +0x18C (floats) CheckDamage's rudder/propeller/flood damage sum and the weighted flooding
    int           _pad_194;                 // +0x194 tail padding to 0x198 (8-byte aligned); nothing reads or writes it

    cmdr_AIShip(sRuntimeInstance **list, sObject *owner);                  // 0x100193b0
    cmdr_AIShip(cmdr_AIShip &other);                                       // 0x100194e0
    virtual ~cmdr_AIShip();                           // 0x10019600; ??_G 0x100194c0
    virtual unsigned int GetClassID() { return AISHIP_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AISHIP_CLASSID || cmdr_AIFight::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);        // 0x10019ad0
    virtual sRuntimeInstance *Clone() { return new cmdr_AIShip(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x100196e0
    virtual int Init();                               // 0x10019740
    virtual void Update(float dt);                                         // 0x100199d0
    virtual void CreateNet();                                              // 0x100196f0
    virtual void Leave(int p);                                             // 26 0x10019d70
    virtual void LeaveFormation();                                         // 27 0x10019df0
    virtual CAIPoint *NewPoint();                                          // 28 0x1001a220
    virtual void ClearPoints();                                            // 29 0x1001a420
    virtual void Scan(float dt);                                           // 30 0x1001a490
    virtual bool ReportContact(intptr_t);                                                // 32 0x1001aae0
    virtual void ChooseTarget();                                                   // 35 0x1001a2b0
    virtual void RunGroups(float dt);                                           // 36 0x1001a830
    virtual void Navigate(float dt);                                           // 37 0x1001cab0
    virtual void AvoidCollisions();                                                   // 38 0x1001d110
    virtual void CheckDamage();                                                   // 39 0x1001da20
    void ReshiftWaypoints();                                               // AI-01 (new)

    void Unfollow();                                                       // 0x100190d0 (our name)
    void DropFollowers();                                                  // 0x1001a800 (our name)
};

// The ship commander's runtime class (ctor 0x10019340; called by the derived
// commanders' class ctors).
class cmdr_AIShipClass : public cmdr_AIFightClass
{
public:
    cmdr_AIShipClass();                               // 0x10019340
    virtual unsigned int GetClassID() { return AISHIP_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new cmdr_AIShip(list, (sObject *)id0);
    }
};

#endif // SIM_AICMDR_H
