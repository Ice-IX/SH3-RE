// Searchlight.cpp - wpn_Searchlight, the searchlight turret (our file name; the runtime class
// name "wpn_Searchlight", its description and the property name are attested).  TU 12 of the
// map in re/docs/sh3sim.md: 0x10010da0-0x1001144f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a ship's or coastal searchlight.  It is a turret (obj_Turret)
// that the fight commander switches on at night (SetOn) and points at a target position, optionally
// sweeping left and right around it (SimLightSweep); the visible "beam" object is shown only while
// the light is on and inside its fire/bearing sectors.  The light registers in the unit's light
// list; whether the beam reveals a target to the sensors is decided elsewhere.
#include "Turret.h"
#include "SimMath.h"
#include <math.h>

#define SEARCHLIGHT_CLASSID     0x3A90DB65
#define SIMSEARCHLIGHTNET_CLASSID 0x2DD7CB03

// The net side: a turret net (0xcc bytes, vftable 0x10035d30) with its own id; its ??_G is the
// turret net's (ICF).
class CSimSearchlightNet : public CSimTurretNet
{
public:
    CSimSearchlightNet(CSimController *ctl) : CSimTurretNet(ctl) {}
    virtual unsigned int GetClassID() { return SIMSEARCHLIGHTNET_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMSEARCHLIGHTNET_CLASSID || CSimTurretNet::IsKindOf(id); }
    virtual int OnNetMessage(CSimMsg *msg);                                 // 0x10029d90
    virtual int SendNetMessage(int msg, unsigned int p1, unsigned int p2);  // 0x10029ce0
    virtual void SerializeState(CMsgStream *s);                             // 0x10029dd0
};

// vftable 0x10035c30 (29 slots), 0x144 bytes.
class wpn_Searchlight : public obj_Turret
{
public:
    SSimAutoList m_List;                    // +0x11C  (+0x128: the owner)
    int      m_n12C;                        // +0x12C  the owner's controller found by Init (holds the light list at +8)
    char    *m_pBeam;                       // +0x130  "beam"
    int      m_n134;                        // +0x134  (float *) the target position (m) or 0
    float    m_v138[3];                     // +0x138  the sweep: signed amplitude (rad), speed (rad/s), current offset

    __declspec(noinline) wpn_Searchlight(sRuntimeInstance **list, sObject *owner) : obj_Turret(list, owner)   // FITTED noinline (out of line in the original: this in esi)
    {
        m_n12C = 0;
        m_pBeam = 0;
        m_n134 = 0;
        m_v138[0] = m_v138[1] = m_v138[2] = 0;
        m_List.m_nC = (int)this;
    }
    wpn_Searchlight(wpn_Searchlight &other) : obj_Turret(other)
    {
        m_List.m_nC = (int)this;
        m_n12C = 0;
        m_pBeam = other.m_pBeam;
        m_n134 = 0;
        m_v138[0] = other.m_v138[0];
        m_v138[1] = other.m_v138[1];
        m_v138[2] = other.m_v138[2];
    }
    virtual ~wpn_Searchlight()
    {
        DeleteBindings();
        if (m_pRoot == this && m_pBeam)     // (p9b: the original frees the "beam" name of the original instance)
            EngFree(m_pBeam);
    }
    virtual unsigned int GetClassID() { return SEARCHLIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SEARCHLIGHT_CLASSID || obj_Turret::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_Searchlight(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10011060
    virtual int Init();                                                    // 0x100110c0
    virtual void Update(float dt);                                         // 0x10011280
    virtual void CreateNet();                                              // 0x10011070
    virtual void SetOn(bool on);                                           // 28 0x10011230
};

class wpn_SearchlightClass : public obj_TurretClass
{
public:
    wpn_SearchlightClass()
    {
        ExportClass("wpn_Searchlight", "wpn_Searchlight Render Controller.", (RuntimeCategory)1001,
            new CAllocStrProp("beam", "Visual beam object.", (char **)offsetof(wpn_Searchlight, m_pBeam), 0));
    }
    virtual unsigned int GetClassID() { return SEARCHLIGHT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new wpn_Searchlight(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(wpn_Searchlight, m_pBeam, 0x130);

static wpn_SearchlightClass s_SearchlightClass;

// FUNCTION: SH3SIM 0x10010da0 CSimSearchlightNet::GetClassID
// FUNCTION: SH3SIM 0x10010db0 CSimSearchlightNet::IsKindOf
// FUNCTION: SH3SIM 0x10010df0 wpn_Searchlight::IsKindOf
// FUNCTION: SH3SIM 0x10010e40 wpn_Searchlight::Clone
// FUNCTION: SH3SIM 0x10010e70 wpn_Searchlight::GetClassID
// FUNCTION: SH3SIM 0x10010e80 wpn_SearchlightClass::CreateInstance
// FUNCTION: SH3SIM 0x10010eb0 ??0wpn_SearchlightClass@@QAE@XZ
// FUNCTION: SH3SIM 0x10010f20 ??0wpn_Searchlight@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10010f80 ??_Gwpn_Searchlight@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10010fe0 ??0wpn_Searchlight@@QAE@AAV0@@Z

// FUNCTION: SH3SIM 0x10011060
sRuntimeClass *wpn_Searchlight::GetRuntimeClass()
{
    return &s_SearchlightClass;
}

// FUNCTION: SH3SIM 0x10011070
void wpn_Searchlight::CreateNet()
{
    new CSimSearchlightNet(this);
}

// SimFindByName behind the original's inline null tests (our name, as Cannon.cpp).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// The unit, the turret, the beam (hidden until switched on), the unit's light list.
// FUNCTION: SH3SIM 0x100110c0
int wpn_Searchlight::Init()
{
    m_n12C = (int)FindController(0, 0x2DD74AF8, 0xBEFC9973);
    if (!m_n12C)
        return 1;
    if (obj_Turret::Init())
        return 1;
    if (!m_pB8)
        return 1;
    m_pBeam = (char *)SimFindNamed((sObject *)m_pB4, m_pBeam);
    if (m_pBeam)
        ((sObject *)m_pBeam)->visible = false;
    m_List.Link((sAutoList **)(m_n12C + 8));
    running = false;
    return 0;
}

// Aim the light at *aim (0: none) and sweep it by +-range at speed; the sweep keeps its side
// (random at the start) and the current offset is clamped to the new range.  Called by the
// fight commander (AIFight.cpp; this in esi, aim in eax).   // our name
// FUNCTION: SH3SIM 0x10011160
void __stdcall SimLightSweep(wpn_Searchlight *l, float *aim, float range, float speed)     // FITTED: __stdcall (the original pops its stack arguments, ret 8)
{
    l->m_n134 = (int)aim;
    l->m_v138[1] = speed;
    float s = l->m_v138[0] != 0.0f ? l->m_v138[0] : SimRandom(-1.0f, 1.0f);
    l->m_v138[0] = (s < 0.0f ? -1.0f : 1.0f) * range;
    l->m_v138[2] = SimClamp(l->m_v138[2], -range, range);
}

// Switch the light on/off (the master tells the clients, message 0x974); off hides the beam.
// FUNCTION: SH3SIM 0x10011230
void wpn_Searchlight::SetOn(bool on)
{
    if (m_bMaster && m_pNet && running != on)
        m_pNet->Message(0x974, on, 0);
    running = on;
    if (!on && m_pBeam)
        ((sObject *)m_pBeam)->visible = on;
}

// Track the target point m_n134 (a world position in metres, x 0.1 to scene units; not below the water line): the light's
// pitch towards it and its yaw (plus the sweep m_v138: amplitude, speed, phase) within the
// mount's arc; then the turret moves and the beam shows while the light bears.
// FUNCTION: SH3SIM 0x10011280
void wpn_Searchlight::Update(float dt)
{
    float *p = (float *)m_n134;
    if (p) {
        float v[3];
        sObject *host = (sObject *)((sController *)m_Link.m_pTarget)->target;
        v[0] = p[0] * 0.1f;
        v[1] = p[1] * 0.1f;
        v[2] = p[2] * 0.1f;
        if (v[1] < 0)
            v[1] = 0;
        float *at = ((sObject *)m_pB4)->world.t;
        v[0] -= at[0];
        v[1] -= at[1];
        v[2] -= at[2];
        VectorInverseRotate(v, *(float (*)[3][3])&host->local, v);
        FastNormalize(*(float (*)[3])v, *(float (*)[3])v);
        float e;
        if (v[1] >= 1.0f)
            e = 1.5707963f;
        else if (v[1] <= -1.0f)
            e = -1.5707963f;
        else
            e = (float)asin(v[1]);
        TurnPitch(e);
        float yaw = (float)atan2(v[0], v[2]);
        if (m_v138[0] != 0) {
            if (!SimApproach(&m_v138[2], m_v138[0], m_v138[1], dt))
                m_v138[0] = -m_v138[0];
            yaw += m_v138[2];
        }
        m_Yaw.m_fC = yaw + m_Yaw.m_f8;
        SimWrap(&m_Yaw.m_fC, 0, 6.2831850f);
        m_Yaw.m_f10 = SimClampAngle(m_Yaw.m_fC, *(float *)&m_nBC, m_fC0);
    }
    obj_Turret::Update(dt);
    if (m_pBeam)
        ((sObject *)m_pBeam)->visible = vf27();
}
// The net side's members are TU 30's (SimNet.cpp range 0x10029ce0-0x10029df0); written here, where
// the class is declared (FITTED placement).
// FUNCTION: SH3SIM 0x10029ce0
int CSimSearchlightNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x974) {
        sSearchlightFireMsg *m = new sSearchlightFireMsg(false);
        m->m_b38 = p1 != 0;
        SSimID id = m_ID;
        m->m_To.id = id.id;
        m->m_To.machine = id.machine;
        GetDefaultMessenger()->Post(m, 0, 0);
        return 1;
    }
    return CSimNetCtl::SendNetMessage(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x10029d90
int CSimSearchlightNet::OnNetMessage(CSimMsg *msg)
{
    if (msg->GetObjectType() == 0x974) {
        ((wpn_Searchlight *)m_pCtl)->SetOn(((sSearchlightFireMsg *)msg)->m_b38);
        return 1;
    }
    return CSimTurretNet::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x10029dd0
void CSimSearchlightNet::SerializeState(CMsgStream *s)
{
    CSimTurretNet::SerializeState(s);
    SimSerByte(s, (unsigned char *)m_pCtl + 0x3c);
}
