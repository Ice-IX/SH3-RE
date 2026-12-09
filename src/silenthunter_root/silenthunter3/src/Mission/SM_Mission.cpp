#define SME_ACTION_PLAIN  // SM_Mission.cpp -- state-machine actions of the mission (contact queries for AI scripts).  SME_ACTION_PLAIN: SME::CAction without a DeleteMe of its own (StateMachine.h); the action class declares it
#include "MisContacts.h"
#include "../Stability/Stability.h"
// "IsContactTarget <useSubFilter>": true when the owner sees a hostile contact inside
// its target sector; stores the contact's bearing in the "ContactBearing" variable.
class CIsContactTarget : public SME::CAction {
public:
    virtual void DeleteMe() { delete this; } virtual bool Execute(void* owner, char* args);
};

// Registers the mission actions for the lifetime of the program.
class CSMMissionActions : public SME::CActionRegister {
public:
    CSMMissionActions()
    {
        //
        //
        //
        //
        //
        //
        //
        //
        SME::CAction::RegisterAction("IsContactTarget",
                                     new(__FILE__, __LINE__) CIsContactTarget,
                                     SME::EActionType_0);
    }
};

// Weapon/sensor sector of a unit (found through sVirtual::Message(0xdaf54344)).
class ITargetSector {
public:
    virtual void _v00() = 0;
    virtual void GetBearingLimits(float* lo, float* hi) = 0;   // +04, radians
};

// Owner of a running state machine; slot 14 returns the controlled object.
class ISMOwner {
public:
    virtual void _v00() = 0; virtual void _v01() = 0; virtual void _v02() = 0; virtual void _v03() = 0;
    virtual void _v04() = 0; virtual void _v05() = 0; virtual void _v06() = 0; virtual void _v07() = 0;
    virtual void _v08() = 0; virtual void _v09() = 0; virtual void _v10() = 0; virtual void _v11() = 0;
    virtual void _v12() = 0; virtual void _v13() = 0;
    virtual sRefTarget* GetObject() = 0;                         // +38
};

bool __cdecl IsSeaUnitClass(int type);                         // 0x490920
bool __cdecl IsLandType(int type);                           // 0x467340 (types 300-306)
float __cdecl BearingTo(CEarthCoords* from, float heading, CEarthCoords* to);   // 0x490a10
bool __cdecl IsAngleBetween(float angle, float lo, float hi);    // 0x490890

SME::CArgsParser g_SMArgs;                  // 0x564c90

// Only while a new visual contact has appeared (manager flag 1): look for visual sensor/reported
// enemy contacts whose bearing from the own boat lies inside [lo, hi] (radians in, degrees
// compared); subs == 0 checks sea units, otherwise types 300-306 (IsLandType by its name here,
// aircraft by MisEvTrigObj.h's).  The last match's bearing goes to the "ContactBearing" variable.
// FUNCTION: SH3 0x004c9c60
bool FindContactInSector(sRefTarget* obj, float lo, float hi, float subs)
{
    STAB_DO(if (!g_pContactsMgr || !g_pOwnContact) return false) float loDeg = lo * 57.295784f;   // MIS-34: no own contact yet / any more
    sUnitContact* own = g_pOwnContact;
    float hiDeg = hi * 57.295784f;
    int enemy = own->m_side == 1 ? 2 : (own->m_side == 2 ? 1 : -1);
    hi = -1.0f;   // FITTED: the bearing result reuses `hi` (sh3.exe 0x4c9cb2 stores -1.0f into hi's argument slot [esp+0x1c]; enemy gets the local slot)
    int found = 0;
    if (!g_pContactsMgr) return false;   // two tests: sh3.exe 0x4c9cc2 returns in place (pop edi; ret), the `||` form put the exit at the end
    if (!(g_pContactsMgr->m_newFlags & 1)) return false;
    if (subs == 0.0f) {
        for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
            if (c->m_bRemoved)
                continue;
            if (c->m_kind != CONTACT_REPORTED && c->m_kind != CONTACT_SENSOR)
                continue;
            if (!(c->m_flags & 1) || c->m_side != enemy || !c->m_nSamples || !IsSeaUnitClass(c->m_type))
                continue;
            float b = BearingTo(&own->m_samples[0].m_pos, own->m_samples[0].m_fHeading, &c->m_samples[0].m_pos);
            if (IsAngleBetween(b, loDeg, hiDeg)) {
                found++;
                hi = b;
            }
        }
        // the surface arm ends with its own copy of the tail (c2 merges the copies after the scratch
        // registers are picked: its three picks put the land loop in phase with the surface loop)
        if (!found)
            return false;
        IVariables* vars = GetLocalVarsFrom(obj);
        if (vars)
            vars->SetFloat("ContactBearing", hi);
        return true;
    } else {
        for (sUnitContact* c = g_pContactList; c; c = (sUnitContact*)c->next) {
            if (c->m_bRemoved)
                continue;
            if (c->m_kind != CONTACT_REPORTED && c->m_kind != CONTACT_SENSOR)
                continue;
            if (!(c->m_flags & 1) || c->m_side != enemy || !c->m_nSamples || !IsLandType(c->m_type))
                continue;
            float b = BearingTo(&own->m_samples[0].m_pos, own->m_samples[0].m_fHeading, &c->m_samples[0].m_pos);
            if (IsAngleBetween(b, loDeg, hiDeg)) {
                found++;
                hi = b;
            }
        }
    }
    if (!found)
        return false;
    IVariables* vars = GetLocalVarsFrom(obj);
    if (vars)
        vars->SetFloat("ContactBearing", hi);
    return true;
}

// FUNCTION: SH3 0x004c9e90
bool CIsContactTarget::Execute(void* owner, char* args)
{
    float lo, hi; sRefTarget* obj = ((ISMOwner*)owner)->GetObject();   // FITTED (hA2): lo/hi at function scope (frame slots, item 48)
    if (!obj)
        return false;
    for (sController* r = obj->controllers; r; r = (sController*)r->next) {
        ITargetSector* sector = (ITargetSector*)r->Message(0xdaf54344, 0, 0);
        if (sector) {
            g_SMArgs.Assign(args);
            float subs = g_SMArgs.GetFloatParam(1);
            lo = 0.0f; hi = 0.0f;
            sector->GetBearingLimits(&lo, &hi);
            return FindContactInSector(obj, lo, hi, subs);
        }
    }
    return false;
}

// FUNCTION: SH3 0x0051b630
// g_SMArgs's dynamic initializer (CArgsParser(0); no destructor)
// FUNCTION: SH3 0x0051b640
// FUNCTION: SH3 0x0051cc90
CSMMissionActions g_SMMissionActions;       // 0x564d34
