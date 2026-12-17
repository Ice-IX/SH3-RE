// Searchlight.cpp - wpn_Searchlight, the searchlight turret (our file name; the runtime class
// name "wpn_Searchlight", its description and the property name are attested).  TU 12 of the
// map in re/archive/docs/sh3sim.md: 0x10010da0-0x1001144f.  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: a ship's or coastal searchlight.  It is a turret (obj_Turret)
// that the fight commander switches on at night (SetOn) and points at a target position, optionally
// sweeping left and right around it (SimLightSweep); the visible "beam" object is shown only while
// the light is on and inside its fire/bearing sectors.  The light registers in the unit's light
// list; whether the beam reveals a target to the sensors is decided elsewhere.
#include "../Sim/Searchlight.h"   // wpn_Searchlight
#include "SimMath.h"
#include <math.h>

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

#include "AICmdr.h"      // SSimArmament (m_pArmament)
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

// The unit, the turret, the beam (hidden until switched on), the unit's light list.
// FUNCTION: SH3SIM 0x100110c0
int wpn_Searchlight::Init()
{
    m_pArmament = (SSimArmament *)FindController(0, 0x2DD74AF8, SIMMSG_IID_178);
    if (!m_pArmament)
        return 1;
    if (obj_Turret::Init())
        return 1;
    if (!m_pBarrel)
        return 1;
    m_pBeam = (char *)SimFindNamed((sObject *)m_pTrain, m_pBeam);
    if (m_pBeam)
        ((sObject *)m_pBeam)->visible = false;
    m_List.Link((sAutoList **)&m_pArmament->m_pLights);
    running = false;
    return 0;
}

// Aim the light at *aim (0: none) and sweep it by +-range at speed; the sweep keeps its side
// (random at the start) and the current offset is clamped to the new range.  Called by the
// fight commander (AIFight.cpp).   // our name
// FUNCTION: SH3SIM 0x10011160
void __stdcall SimLightSweep(wpn_Searchlight *l, float *aim, float range, float speed)
{
    l->m_nTargetPos = (int)aim;
    l->m_vSweep[1] = speed;
    float s = l->m_vSweep[0] != 0.0f ? l->m_vSweep[0] : SimRandom(-1.0f, 1.0f);
    l->m_vSweep[0] = (s < 0.0f ? -1.0f : 1.0f) * range;
    l->m_vSweep[2] = SimClamp(l->m_vSweep[2], -range, range);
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

// Track the target point m_nTargetPos (a world position in metres, x 0.1 to scene units; not below the water line): the light's
// pitch towards it and its yaw (plus the sweep m_vSweep: amplitude, speed, phase) within the
// mount's arc; then the turret moves and the beam shows while the light bears.
// FUNCTION: SH3SIM 0x10011280
void wpn_Searchlight::Update(float dt)
{
    float *p = (float *)m_nTargetPos;
    if (p) {
        float v[3];
        sObject *host = (sObject *)((sController *)m_Link.m_pTarget)->target;
        v[0] = p[0] * 0.1f;
        v[1] = p[1] * 0.1f;
        v[2] = p[2] * 0.1f;
        if (v[1] < 0)
            v[1] = 0;
        float *at = ((sObject *)m_pTrain)->world.t;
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
        if (m_vSweep[0] != 0) {
            if (!SimApproach(&m_vSweep[2], m_vSweep[0], m_vSweep[1], dt))
                m_vSweep[0] = -m_vSweep[0];
            yaw += m_vSweep[2];
        }
        m_Yaw.m_fOrdered = yaw + m_Yaw.m_fRest;
        SimWrap(&m_Yaw.m_fOrdered, 0, 6.2831850f);
        m_Yaw.m_fTarget = SimClampAngle(m_Yaw.m_fOrdered, *(float *)&m_nTravMin, m_fTravMax);
    }
    obj_Turret::Update(dt);
    if (m_pBeam)
        ((sObject *)m_pBeam)->visible = IsAimInSector();
}
// The net side's members are TU 30's (SimNet.cpp range 0x10029ce0-0x10029df0); written here, where
// the class is declared.
// FUNCTION: SH3SIM 0x10029ce0
int CSimSearchlightNet::SendNetMessage(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 0x974) {
        sSearchlightFireMsg *m = new sSearchlightFireMsg(false);
        m->m_bOn = p1 != 0;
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
        ((wpn_Searchlight *)m_pCtl)->SetOn(((sSearchlightFireMsg *)msg)->m_bOn);
        return 1;
    }
    return CSimTurretNet::OnNetMessage(msg);
}

// FUNCTION: SH3SIM 0x10029dd0
void CSimSearchlightNet::SerializeState(CMsgStream *s)
{
    CSimTurretNet::SerializeState(s);
    SimSerByte(s, (unsigned char *)&m_pCtl->running);     // the light on
}
