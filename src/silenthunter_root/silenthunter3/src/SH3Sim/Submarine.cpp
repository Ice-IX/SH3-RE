// Submarine.cpp - unit_Submarine, the submarine (our file name; the runtime class name
// "unit_Submarine", its description and the property names are attested).  TU 6 of the map in
// re/archive/docs/sh3sim.md: 0x10008530-0x1000bbbf.  It opens with CSimSubNet's inline members
// (SimUnitNet.h), the first object that uses them.  Member names are ours.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "Hydro.h"
#include "SimMath.h"
#include "SimParts.h"
#include "../CommunityPatches/CPInterface.h"
#include "CPSim.h"
#include "../Stability/Stability.h"
#include "../Sim/Submarine.h"
#include "../Sim/Extensible.h"   // unit_Submarine and its records (moved there, cleanup C5)

class unit_SubmarineClass : public unit_ShipClass
{
public:
    unit_SubmarineClass();    // 0x10008710
    virtual unsigned int GetClassID() { return SUBMARINE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new unit_Submarine(list, (sObject *)id0);
    }
};

static unit_SubmarineClass s_SubmarineClass;

// The inline members of CSimSubNet (SimUnitNet.h) and of this TU's classes.
// FUNCTION: SH3SIM 0x10008530 ??0CSimSubNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x100085c0 CSimSubNet::GetClassID
// FUNCTION: SH3SIM 0x100085d0 CSimSubNet::IsKindOf
// FUNCTION: SH3SIM 0x10008620 ??_GCSimSubNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1000ba50 ??_ECSimSubNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000ba60 ??_ECSimSubNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x1000ba70 ??_ECSimSubNet@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x10008650 unit_Submarine::IsKindOf
// FUNCTION: SH3SIM 0x100086a0 unit_Submarine::Clone
// FUNCTION: SH3SIM 0x100086d0 unit_Submarine::GetClassID
// FUNCTION: SH3SIM 0x100086e0 unit_SubmarineClass::CreateInstance
// FUNCTION: SH3SIM 0x10008ce0 ??0unit_Submarine@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10008f60 ??_Gunit_Submarine@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10008f80 ??0unit_Submarine@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x10009160 ??1unit_Submarine@@UAE@XZ

// FUNCTION: SH3SIM 0x10008710
unit_SubmarineClass::unit_SubmarineClass()
{
    ExportClass("unit_Submarine", "Submarine Render Controller.", (RuntimeCategory)1001,
        new CGroupProp("Front_diveplane", "Front diveplane settings.", 0,
            new CArrayProp("Objects", "Visual front diveplane objects.", (void *)offsetof(unit_Submarine, m_Planes), 2, sizeof(char *),
                new CAllocStrProp("", "", 0,0),
            new CCopyProp("drag", "float", "Diveplane's efficiency coeficient.", (void *)offsetof(unit_Submarine, m_Planes[0].m_fDrag), 4,
            new CCopyProp("prop_fact", "float", "Propulsion (propeller) influence factor (should be 0).", (void *)offsetof(unit_Submarine, m_Planes[0].m_fPropFact), 4,0))),
        new CGroupProp("Rear_diveplane", "Rear diveplane settings.", 0,
            new CArrayProp("Objects", "Visual rear diveplane objects.", (void *)offsetof(unit_Submarine, m_Planes[1].m_pObjects), 2, sizeof(char *),
                new CAllocStrProp("", "", 0,0),
            new CCopyProp("drag", "float", "Diveplane's efficiency coeficient.", (void *)offsetof(unit_Submarine, m_Planes[1].m_fDrag), 4,
            new CCopyProp("prop_fact", "float", "Propulsion (propeller) influence factor.", (void *)offsetof(unit_Submarine, m_Planes[1].m_fPropFact), 4,0))),
        new CGroupProp("E_propulsion", "Electric propulsion settings.", 0,
            new CCopyProp("max_speed", "float", "Max submerged speed [kt].", (void *)offsetof(unit_Submarine, m_Motors.m_fMaxSpeed), 4,
            new CCopyProp("eng_power", "float", "Engine's max power [shp].", (void *)offsetof(unit_Submarine, m_Motors.m_fEngPower), 4,
            new CCopyProp("eng_rpm", "float", "Engine's max turation [rpm].", (void *)offsetof(unit_Submarine, m_Motors.m_fEngRpm), 4,0))),
        new CGroupProp("Ranges", "Range settings.", 0,
            new CGroupProp("Surfaced", "Surfaced range.", 0,
                new CCopyProp("miles", "float", "Surfaced max range [miles].", (void *)offsetof(unit_Submarine, m_Fuel.m_fRangeMiles), 4,
                new CCopyProp("knots", "float", "Surfaced speed for the given range [kt].", (void *)offsetof(unit_Submarine, m_Fuel.m_fRangeKnots), 4,0)),
            new CGroupProp("Submerged", "Submerged range.", 0,
                new CCopyProp("miles", "float", "Submerged max range [miles].", (void *)offsetof(unit_Submarine, m_Battery.m_fRangeMiles), 4,
                new CCopyProp("knots", "float", "Submerged speed for the given range [kt].", (void *)offsetof(unit_Submarine, m_Battery.m_fRangeKnots), 4,0)),0)),
        new CGroupProp("Ballast", "Ballast tanks settings.", 0,
            new CCopyProp("ManBT_flood_speed", "float", "Max main ballast tanks flood  speed [l/s].", (void *)offsetof(unit_Submarine, m_MainBallast.m_fRate), 4,0),0))))));
}
ENG_ASSERT_OFFSET(unit_Submarine, m_Motors.m_fMaxSpeed, 0x388);
ENG_ASSERT_OFFSET(unit_Submarine, m_Motors.m_fEngPower, 0x380);
ENG_ASSERT_OFFSET(unit_Submarine, m_Motors.m_fEngRpm, 0x384);
ENG_ASSERT_OFFSET(unit_Submarine, m_Fuel.m_fRangeMiles, 0x358);
ENG_ASSERT_OFFSET(unit_Submarine, m_Fuel.m_fRangeKnots, 0x360);
ENG_ASSERT_OFFSET(unit_Submarine, m_Battery.m_fRangeMiles, 0x398);
ENG_ASSERT_OFFSET(unit_Submarine, m_Battery.m_fRangeKnots, 0x3a0);
ENG_ASSERT_OFFSET(unit_Submarine, m_MainBallast.m_fRate, 0x420);
ENG_ASSERT_OFFSET(SAirWing, m_pObjects, 0x0);
ENG_ASSERT_OFFSET(SAirWing, m_vPos, 0x8);
ENG_ASSERT_OFFSET(unit_Submarine, m_Planes, 0x3bc);

// FUNCTION: SH3SIM 0x100091f0
sRuntimeClass *unit_Submarine::GetRuntimeClass()
{
    return &s_SubmarineClass;
}

// FUNCTION: SH3SIM 0x10009200
void unit_Submarine::CreateNet()
{
    new CSimSubNet(this);
}


#include "../SH3Collisions/SH3ZonesCtrl.h"   // CZonesCtrl, CZoneState, CZone (were the CSimValueSrc / CSimValueObj views)


#include "../Sim/SimScene.h"   // CGameSim::m_water
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp


// The submarine's start: the fuel and battery ranges into energies (doubles), the electric engine,
// the diveplanes, the four tanks as hydro elements (main ballast, dive tank, the two trim tanks),
// the compressed air, the start depth and speed, the folded front planes, then the bindings of the
// engines, gauges and tanks to the game's values.
// Fuel and battery are stored as the energy needed to cover the given range at the given speed:
// fuel energy = the hull drag force at that speed (SimDrag(v, C), N) x the range in metres
// (1853.9948 m per nautical mile), i.e. joules; the battery's adds a factor for the motor's
// efficiency at that power.  So the "range at speed" settings come out of the physics.
// The gauge kinds bound below (0x15.. 0x7B) are the game's value ids; their names are not
// known here.
// FUNCTION: SH3SIM 0x10009230
int unit_Submarine::Init()
{
    int r = unit_Ship::Init();
    if (r)
        return r;
    m_nSoundCtl = (intptr_t)SimFindCtl((sObject *)target, 0x2F93727A, false);
    m_fAirDepth += m_Coef[1].m_fDraught;
    m_Fuel.m_pDamage = &g_fSimNullRef;
    // the fuel: the range at the given speed as the energy for it
    double v = m_Fuel.m_fRangeKnots * 0.51499933f;
    m_Fuel.m_dLeft = v;
    double d = m_Fuel.m_fRangeMiles * 1853.9948f;
    m_Fuel.m_dCapacity = d;
    m_Fuel.m_dLeft = m_Fuel.m_dCapacity = SimDrag((float)v, m_Engine.m_fDrag) * d;
    ((SShip300 *)&m_Motors)->Init(this);                                       // the same engine record
    m_Battery.m_pDamage2 = &g_fSimNullRef;
    m_Battery.m_pDamage = &g_fSimNullRef;
    if (m_Motors.m_fDrag != 0)
        m_Coef[1].m_fDragLong = m_Motors.m_fDrag;
    if (m_Engine.m_fEngPower != 0)
        m_Motors.m_fEngRpm = (float)pow(m_Motors.m_fEngPower / m_Engine.m_fEngPower, 1.0f / 3) * m_Engine.m_fEngRpm;
    // the battery: the range at the given speed as the energy for it
    double bv = m_Battery.m_fRangeKnots * 0.51499933f;
    m_Battery.m_dLeft = bv;
    double bd = m_Battery.m_fRangeMiles * 1853.9948f;
    m_Battery.m_dCapacity = bd;
    float p = (float)(bv * SimDrag((float)bv, m_Motors.m_fDrag));
    m_Battery.m_dLeft = m_Battery.m_dCapacity = ((float)pow(p / m_Motors.m_fEngPower, 1.0f / 3) + 1) * p / bv * bd;
    for (int i = 0; i < 2; i++)
        m_Planes[i].Attach(this, 1, 2);
    // the tanks
    SHydroWet *old = m_pWet;
    m_pWet = (SHydroWet *)EngAlloc((m_nWet + 4) * sizeof(SHydroWet), 0, 0);
    memcpy(m_pWet, old, m_nWet * sizeof(SHydroWet));
    EngFree(old);
    SHydroWet *e = &m_pWet[m_nWet++];
    e->m_fShare = 0.1f;
    e->m_vPos[0] = e->m_vPos[1] = e->m_vPos[2] = 0;
    e->m_pLevel = &m_DiveTank.m_fLevel;
    float h = (m_Coef[1].m_fDisplacement - m_Coef[0].m_fDisplacement) * 0.1f;
    m_DiveTank.m_fOrder = 0.5f;
    m_DiveTank.m_fLevel = 0.5f;
    m_DiveTank.m_fVolume = h;
    m_fMassKg -= h * 0.5f;
    for (int j = 0; j != 2; j++) {
        e = &m_pWet[m_nWet++];
        float f = (j ? 1.0f - m_fFrRatio : m_fFrRatio) * 0.1f;
        e->m_fShare = f;
        e->m_vPos[2] = ((float)j - m_fFrRatio) * m_fLength * 0.4f;
        e->m_vPos[1] = e->m_vPos[0] = 0;
        e->m_pLevel = &m_Trim[j].m_fLevel;
        m_Trim[j].m_fOrder = 0.5f;
        m_Trim[j].m_fLevel = 0.5f;
        m_Trim[j].m_fVolume = (m_Coef[1].m_fDisplacement - m_Coef[0].m_fDisplacement) * f;
        m_fMassKg -= m_Trim[j].m_fVolume * 0.5f;
    }
    e = &m_pWet[m_nWet++];
    e->m_fShare = 1.0f;
    e->m_vPos[0] = e->m_vPos[1] = e->m_vPos[2] = 0;
    e->m_pLevel = &m_MainBallast.m_fLevel;
    m_MainBallast.m_fVolume = m_Coef[1].m_fDisplacement - m_Coef[0].m_fDisplacement;
    m_Air.m_fMaxPressure = 205.0f;
    m_Air.m_fPressure = 205.0f;
    m_MainBallast.m_fOrder = 0;
    m_MainBallast.m_fLevel = 0;
    // the compressed air: its volume at the tanks' pressure, and the crush depth as a pressure
    float ca = m_Air.m_fVolume;
    if (!(ca > 0))
        ca = 0;
    m_Air.m_fVolume = m_MainBallast.m_fVolume / (205.0f / (ca * 0.09677637f + 1) - 1);
    float cd = m_Pump.m_fMaxPressure;
    if (!(cd > 0))
        cd = 0;
    m_Pump.m_fMaxPressure = cd * 0.09677637f + 1;
    // a submerged start: the depth and speed of the game's record
    CUnit *rec = m_p;
    if (rec && rec->m_fY < -1.0f) {
        float depth = -rec->m_fY;
        Message(2, *(unsigned int *)&depth, 0);
        m_MainBallast.m_fLevel = m_MainBallast.m_fOrder;
        m_fMass = 1.0f / (m_MainBallast.m_fLevel * m_MainBallast.m_fVolume + m_fMassKg);
        m_vP[0] = m_vP[1] = 0;
        m_vP[2] = m_p->m_fSpeed * m_fMassKg * 0.51499933f;
        SimMul(m_vP, m_Frame.r, m_vP);
        SimScale(m_vV, m_vP, m_fMass);
        m_Frame.t[1] = m_p->m_fY + m_fGCHeight;
        ToTarget(false);
    }
    // the front diveplanes fold while surfaced with the planes at zero
    if (m_Planes[0].m_pObjects[1]) {
        float a = (float)(m_MainBallast.m_fLevel == 0 && m_Planes[0].m_fCurAngle == 0) * 1.4137166f;
        m_fPlanesFold = a;
        sObject *o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[0])->target;
        if (o)
            SimRotate(o->local.m, 2, 0, (float)sin(a), (float)cos(a));
        o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[1])->target;
        if (o)
            SimRotate(o->local.m, 0, 2, (float)sin(m_fPlanesFold), (float)cos(m_fPlanesFold));
        ((CSimRotLink *)m_Planes[0].m_pObjects[1])->running = ((CSimRotLink *)m_Planes[0].m_pObjects[0])->running =
            m_fPlanesFold == 0;
    }
    // the bindings
    sRuntimeInstance *gauges = SubFind((sObject *)m_pGame, 0x346F3CD1);
    CZonesCtrl *src = (CZonesCtrl *)SubFind((sObject *)target, ZONES_CLASSID);
    if (gauges && src) {
        for (int k = 0; k < src->GetZoneCount(); k++) {
            CZoneState *q = &src->m_pStates[k];
            SShip300 *g = &m_Engine;
            switch (q->m_pZone->m_nType) {
            case 0x16:
            case 0x38:
                g = (SShip300 *)&m_Motors;
            case 0x15:
            case 0x37: {
                unsigned int n = *q->m_pZone->GetCenter() > 0;
                if ((int)n >= m_nRecs || ((float **)g->m_pPropDamage)[n] != &g_fSimNullRef)
                    for (n = 0; (int)n < m_nRecs && ((float **)g->m_pPropDamage)[n] != &g_fSimNullRef; n++)
                        ;
                if ((int)n < m_nRecs)
                    ((float **)g->m_pPropDamage)[n] = &q->m_fLevel;
                break;
            }
            case 0x17:
                m_Battery.m_pDamage = &q->m_fLevel;
                break;
            case 0x1D:
                m_Engine.m_pDamage = &q->m_fFlood;
                break;
            case 0x1E:
                m_Motors.m_pDamage = &q->m_fFlood;
                break;
            case 0x35:
            case 0x75:
                m_Pump.m_pDamage = &q->m_fLevel;
                break;
            case 0x36:
            case 0x7B:
                m_Fuel.m_pDamage = &q->m_fLevel;
                break;
            case 0x39:
                m_Compressor.m_pDamage = &q->m_fLevel;
                break;
            case 0x3B:
                m_Battery.m_pDamage2 = &q->m_fLevel;
                break;
            }
        }
    }
    return 0;
}

// A sub-object's geometry box (the target's geometry at +0x28: min +0x70, max +0x7C).
static inline sGeometry *TargetGeo(void *target) { return ((sObject *)target)->geometry; }   // a part's object geometry

// The wetted area: the hull from its keel to its top (the box of the controller at +0x49C), then
// the parts above it, each from the level reached so far to its top; plus CSimUnit's.
// FUNCTION: SH3SIM 0x10009b20
x87float unit_Submarine::GetWetArea(float *dir, float lo, float hi)
{
    float y = m_Frame.t[1] - m_fGCHeight + m_Coef[1].m_fDraught;
    float area = 0;
    float fx = 1.0f - (float)fabs(dir[0]);
    float fy = 1.0f - (float)fabs(dir[1]);
    float fz = 1.0f - (float)fabs(dir[2]);
    CSimAttached *hull = m_pHull;
    if (hull && hull->target) {
        float top = (TargetGeo(hull->target)->bboxMax[1] - TargetGeo(hull->target)->bboxMin[1]) * 10.0f;
        if (top > 0) {
            float y1 = top + y;
            float h = (y1 < lo ? lo : (y1 > hi ? hi : y1)) - (y < lo ? lo : (y > hi ? hi : y));
            if (h > 0)
                area = (((fz * 2 + fx) * fy) * ((TargetGeo(hull->target)->bboxMax[0] - TargetGeo(hull->target)->bboxMin[0]) * 10.0f)) * h;
            y = y1;
        }
    }
    y = y < lo ? lo : (y > hi ? hi : y);
    for (int k = 0; k < 6; k++) {
        obj_Extensible *p = m_pParts[k];
        if (p && p->target) {
            float t = p->GetHeight(true) + (m_Frame.t[1] - m_fGCHeight);
            float h = (t < lo ? lo : (t > hi ? hi : t)) - y;
            if (h > 0)
                area += ((((TargetGeo(p->target)->bboxMax[2] - TargetGeo(p->target)->bboxMin[2]) * 10.0f) * fz +
                          ((TargetGeo(p->target)->bboxMax[0] - TargetGeo(p->target)->bboxMin[0]) * 10.0f) * fx) * fy) * h;
        }
    }
    return CSimUnit::GetWetArea(dir, lo, hi) + area;     // x87float: unrounded on x86
}

// The submarine's noise: the propellers' load (unit_Ship::GetNoise) plus m_fExtraNoise unless m_bNoExtraNoise.
// FUNCTION: SH3SIM 0x10009d50
x87float unit_Submarine::GetNoise()
{
    float r = (float)unit_Ship::GetNoise();
    if (!m_bNoExtraNoise)
        r += m_fExtraNoise;
    return r;
}

// The propellers' records (SShipRec, 0x20 bytes): +0x08 the order, +0x0C the turn rate, +0x10
// the propeller part (a CSimAttached), +0x14 the shaft's rate, +0x18 its angle, +0x1C declutched.
// The engine mode of each propeller at +0x390 (m_Motors.m_nMode[i]: 0 diesel, 1 diesel charging, 2
// charging only).

#define SUB_TB(t) ((t).m_bBlowing)            // a tank's blowing flag

// Put every propeller on the engine e (the diesels or the electric motors), the battery charge
// mode, and tell the controller found by Init (6: electric).
// FUNCTION: SH3SIM 0x10009d70
void unit_Submarine::SetEngines(SShip300 *e)
{
    STAB_DO(if (m_nRecs > 1) m_pRecs[1].m_fOrder = m_pRecs[0].m_fOrder) STAB_ORIG(m_pRecs[1].m_fOrder = m_pRecs[0].m_fOrder)   // SIM-11: one-screw boats
    for (int i = 0; i < m_nRecs; i++)
        m_pRecs[i].m_pOwner = e;
    SetChargeMode(m_Battery.m_dLeft < m_Battery.m_dCapacity);
    if (m_nSoundCtl)
        ((sRefTarget *)m_nSoundCtl)->Message(6, e != &m_Engine, 0);
}

// The engine modes: every propeller on its engine with the order of the first; when charging,
// the last diesel propeller that is not damaged charges, and the one before it is declutched.
// FUNCTION: SH3SIM 0x10009e00
void unit_Submarine::SetChargeMode(bool charge)
{
    int i;
    for (i = 0; i < m_nRecs; i++) {
        m_pRecs[i].m_bDeclutched = false;
        m_Motors.m_nMode[i] = m_pRecs[i].m_pOwner != &m_Engine;
        OrderPropeller(m_pRecs->m_fOrder, i);
    }
    if (charge)
        for (i = m_nRecs; i-- > 0;)
            if (m_pRecs[i].m_pOwner == &m_Engine && *((float **)m_Engine.m_pPropDamage)[i] < 0.5f) {
                m_Motors.m_nMode[i] = 2;
                if (i > 0 && *((float **)m_Engine.m_pPropDamage)[i - 1] < 0.5f) {
                    m_pRecs[i].m_bDeclutched = true;
                    OrderPropeller(1.0f, i);
                }
                break;
            }
}

#include "SimCalls.h"   // CSimSea, CSimIDFind

// The engines' step: per propeller the order (none without fuel or charge, less with damage, the
// diesels only with air), the turn rate, the power needed and the battery charge, the thrust
// while the propeller is in the water (limited by m_fMaxForce), the shaft angle; then the fuel and
// the battery used, both kept when the realism settings say so.
// (GameplaySettings switch 0 off: the battery stays full; switch 3 off: the fuel stays full;
// switch 1 off, in ComputeForces: the compressed air stays full.  Thrust astern is x -0.6.)
// FUNCTION: SH3SIM 0x10009f20
void unit_Submarine::UpdateEngines(float dt)
{
    m_fThrust = 0;
    m_Battery.m_fUse = 0;
    m_Fuel.m_fUse = 0;
    for (int i = 0; i < m_nRecs; i++) {
        SShipRec *r = &m_pRecs[i];
        SShip300 *e = r->m_pOwner;
        if (e) {
            float order;
            if (*e->m_pOn != 0 &&
                (e == &m_Engine ? m_Fuel.m_dCapacity == 0 || m_Fuel.m_dLeft != 0 : m_Battery.m_dCapacity == 0 || m_Battery.m_dLeft != 0))
                order = r->m_fTarget;
            else
                order = 0;
            float *dmg = ((float **)e->m_pPropDamage)[i];
            if (*dmg != 0 || *e->m_pDamage != 0) {
                float k = (*e->m_pDamage - 0.2f) * 2;
                k = k < 0 ? 0 : (k > 1.0f ? 1.0f : k);
                float d = *dmg;
                k = d > k ? d : k;
                order = (1.0f - k) * order;
            }
            ((float *)e->m_pRpmRatios)[i] = (float)fabs(r->m_fRate) / e->m_fEngRpm;
            float rel = ((float *)r->m_pOwner->m_pRpmRatios)[i];
            if (rel != 0) {
                float bat = m_Battery.m_dCapacity != 0 ? (float)(m_Battery.m_dLeft / m_Battery.m_dCapacity) : 1.0f;
                float avail = (2.0f - *m_Battery.m_pDamage - *m_Battery.m_pDamage2) * (2.0f - bat) * bat;
                float chg = 0;
                float inv = 1.0f / m_nRecs;
                float pw = inv * r->m_pOwner->m_fEngPower;
                float need;
                if (r->m_pOwner == &m_Engine) {
                    float f = m_fAirIntake * 2 - 1.0f;
                    if (!(f > 0))
                        f = 0;
                    order = f * order;
                    need = (3.0f - rel * 2) * pw * rel * rel;
                    if (m_Motors.m_nMode[i]) {
                        float x = (float)fabs(r->m_fRate) / m_Motors.m_fEngRpm;
                        if (m_Motors.m_nMode[i] == 1) {
                            float pe = inv * m_Motors.m_fEngPower;
                            float c = (avail - x) * pe * x;
                            if (c > 0) {
                                need += c;
                                m_Battery.m_fUse += (c / (pe * x * x) + 1.0f) * c;
                            }
                        } else if (m_Battery.m_dLeft < m_Battery.m_dCapacity) {
                            double b = m_Battery.m_dLeft / m_Battery.m_dCapacity;
                            float c = (float)((x - b * b) * (inv * m_Motors.m_fEngPower) * x);
                            if (c > 0) {
                                chg = c;
                                m_Battery.m_fUse -= c;
                            }
                        } else
                            SetEngines(&m_Engine);
                    }
                } else
                    need = (avail - rel) * pw * rel;
                if (!r->m_bDeclutched && ((sController *)r->m_pProp)->target) {
                    float rpm = r->m_fRate;
                    r->m_fEffRate = rpm;
                    if (rpm != 0) {
                        float pmax = r->m_pOwner->m_fEngPower / m_nRecs;
                        float use = (1.0f - *((CSimAttached *)r->m_pProp)->m_pBoundDamage) * pmax * rel * rel * rel;
                        chg += use;
                        if (chg > need) {
                            use -= chg - need;
                            if (!(use > 0))
                                use = 0;
                            float sg = -1.0f;
                            if (!(order < 0))
                                sg = 1.0f;
                            float lim = (float)pow(use / pmax, 1.0f / 3) * r->m_pOwner->m_fEngRpm * sg;
                            if (lim < order)
                                order = lim;
                        }
                        float s = rpm >= 0 ? 1.0f : -0.6f;
                        float v = (float)fabs(m_vBodyVel.v[2]);
                        if (!(v > 0.1f))
                            v = 0.1f;
                        need = s / v * use;
                        if (m_fMaxForce != 0 && fabs(need) > m_fMaxForce)
                            need = (need < 0 ? -1.0f : (need > 0 ? 1.0f : 0.0f)) * m_fMaxForce;
                        float *w = ((sObject *)((sController *)r->m_pProp)->target)->world.t;
                        m_fThrust += (float)((CSimSea *)&m_pGame->m_water)->Height(w[0], w[2]) < w[1] ? 0.0f : need;
                    }
                } else
                    r->m_fEffRate -= dt * r->m_fEffRate;
                float da = dt * r->m_fEffRate;
                if (!(da < 0.75f))
                    da = 0.75f;
                r->m_fAngle += da;
                SimWrap(&r->m_fAngle, 0, 6.283185f);
                if (r->m_pOwner == &m_Engine) {
                    float f = m_Engine.m_fEngPower * 0.1f / m_nRecs;
                    if (chg > f)
                        f = chg;
                    m_Fuel.m_fUse += f;
                } else
#ifdef SH3SIM_CP     // hsie.battery_min_drain: the smallest drain of the electric motors.  GWX's cave 0x1004d20e
                     // (hook 0x1000a508) works on the 64-bit sum in st0 before it is stored: from 1 W on at least
                     // BatteryMinDrainW (`fld1; fcompi; ja` keeps a smaller sum; `fcomi; fcmovb` keeps a larger one
                     // and a NaN).  The option is tested here so that with it off (or no interface) the original
                     // statement runs (F-CORE-02); the sum is a local so that it stays on the x87 stack.
                if (g_cpSim && g_cpSim->options->batteryFullDrain) {
                    double s = m_Battery.m_fUse + (chg / (r->m_pOwner->m_fEngPower / m_nRecs * rel * rel) + 1.0f) * chg;
                    float m = g_cpSim->options->batteryMinDrainW;
                    m_Battery.m_fUse = (float)(1.0f > s ? s : m >= s ? m : s);
                } else
                    m_Battery.m_fUse += (chg / (r->m_pOwner->m_fEngPower / m_nRecs * rel * rel) + 1.0f) * chg;
#else
                    m_Battery.m_fUse += (chg / (r->m_pOwner->m_fEngPower / m_nRecs * rel * rel) + 1.0f) * chg;
#endif
            }
            r->m_fRate += (order - r->m_fRate) * dt;
        }
    }
    m_vF[2] = m_fThrust + m_vF[2];
    float f = (float)(m_Fuel.m_dLeft - (1.0f - *m_Fuel.m_pDamage) * m_Fuel.m_dCapacity) * 0.1f;
    if (!(f > 0))
        f = 0;
    m_Fuel.m_fUse += f;
    double max = m_Fuel.m_dCapacity;
    double fuel = m_Fuel.m_dLeft - m_Fuel.m_fUse * dt;
    m_Fuel.m_dLeft = fuel < 0.0 ? 0.0 : (fuel > max ? max : fuel);
    max = (2.0f - *m_Battery.m_pDamage - *m_Battery.m_pDamage2) * 0.5f * m_Battery.m_dCapacity;
    double bat = m_Battery.m_dLeft - dt * m_Battery.m_fUse;
    m_Battery.m_dLeft = bat < 0.0 ? 0.0 : (bat > max ? max : bat);
    if (m_pSettings) {
        if (!m_pSettings->m_bSwitch[0]) {
            m_Battery.m_fUse = 0;
            m_Battery.m_dLeft = m_Battery.m_dCapacity;
        }
        if (!m_pSettings->m_bSwitch[3]) {
            m_Fuel.m_fUse = 0;
            m_Fuel.m_dLeft = m_Fuel.m_dCapacity;
        }
    }
}

// Blow the tank with compressed air down to the pressure p (at most to lim, 0: the bottle's
// pressure): the water out within the bottle's flow, the air used; false when it cannot.
// FUNCTION: SH3SIM 0x1000a690
bool SSub41C::Blow(unit_Submarine *s, float p, float dt, float lim)
{
    if (lim <= 0 || lim > s->m_Air.m_fPressure)
        lim = s->m_Air.m_fPressure;
    if (lim < p)
        return false;
    float m = (m_fLevel - m_fOrder) * m_fVolume;
    float ip = 1.0f / p;
    float a = (ip * lim - 1.0f) * s->m_Air.m_fFlow * dt;
    if (a < m)
        m = a;
    float c = m / s->m_Air.m_fVolume * p;
    float d = lim - p;
    if (c > d) {
        c = d;
        m = c * s->m_Air.m_fVolume * ip;
    }
    s->m_Air.m_fPressure -= c;
    m_fLevel -= m / m_fVolume;
    return true;
}

// Pump the tank out against the pressure p (none below the crush depth), by the pump's rate and
// condition; false when it cannot.
// FUNCTION: SH3SIM 0x1000a770
bool SSub41C::Pump(unit_Submarine *s, float p, float dt)
{
    if (s->m_Pump.m_fMaxPressure < p)
        return false;
    m_fLevel -= (1.0f - p / s->m_Pump.m_fMaxPressure) * (1.0f - *s->m_Pump.m_pDamage) * (s->m_Pump.m_fRate / m_fVolume) * dt;
    if (m_fLevel <= m_fOrder)
        m_fLevel = m_fOrder;
    return true;
}

// Flood the tank by the pump (as Pump, the other way).
// FUNCTION: SH3SIM 0x1000a7d0
bool SSub41C::Flood(unit_Submarine *s, float p, float dt)
{
    if (s->m_Pump.m_fMaxPressure < p)
        return false;
    m_fLevel += (1.0f - p / s->m_Pump.m_fMaxPressure) * (1.0f - *s->m_Pump.m_pDamage) * (s->m_Pump.m_fRate / m_fVolume) * dt;
    if (m_fLevel >= m_fOrder)
        m_fLevel = m_fOrder;
    return true;
}

// Blow the main ballast with the diesels' exhaust (above the depth m_fBlowPressure as a pressure): the
// rate by the diesel propellers' orders; returns it.
// FUNCTION: SH3SIM 0x1000a830
float unit_Submarine::Vent(SSub41C *t, float p, float dt)
{
    if (m_fBlowPressure < p)
        return 0;
    float q = (STAB_SEL(m_nRecs > 0 ? (float)(m_pRecs[0].m_pOwner == &m_Engine) * m_pRecs[0].m_fTarget : 0.0f, (float)(m_pRecs[0].m_pOwner == &m_Engine) * m_pRecs[0].m_fTarget) +
               STAB_SEL(m_nRecs > 1 ? (float)(m_pRecs[1].m_pOwner == &m_Engine) * m_pRecs[1].m_fTarget : 0.0f, (float)(m_pRecs[1].m_pOwner == &m_Engine) * m_pRecs[1].m_fTarget)) / m_Engine.m_fEngRpm   /* SIM-11 */ * (m_fBlowPressure / p) *
              m_fExhaustBlow * 0.5f;
    t->m_fLevel -= q / t->m_fVolume * dt;
    if (t->m_fLevel <= t->m_fOrder)
        t->m_fLevel = t->m_fOrder;
    return q;
}

#include "SimClampXform.h"   // SimClamp1

// The depth keeping towards the ordered depth (m_fOrderedDepth): at the surface everything stops; else the
// dive tank by the depth error and the dive speed, the planes by the error, the dive speed and
// the pitch (the front and rear planes swap when going astern).
// A proportional-derivative keeper: dive tank order = 0.5 + 0.5 x clamp(e/20 + v_y x 0.97)
// when diving fast, else clamp((e/12 + v_y x 0.194) x 10 / max(depth, 10)) / (1 + speed x 3.88)
// (e = ordered - actual depth, m; v_y vertical speed, m/s); planes up to 30 deg.
// FUNCTION: SH3SIM 0x1000a8d0
void unit_Submarine::DepthCtl(float depth)
{
    if (m_fOrderedDepth <= m_Coef[1].m_fDraught &&
        depth - (float)fabs(m_Frame.r.m[1][2]) * m_fLength * 0.4f < m_Coef[1].m_fDraught) {
        m_fOrderedDepth = 0;
        m_Planes[1].m_fAngle = 0;
        m_Planes[0].m_fAngle = 0;
        m_DiveTank.m_fOrder = 0.5f;
        m_Trim[1].m_fOrder = 0.5f;
        m_Trim[0].m_fOrder = 0.5f;
        return;
    }
    float e = m_fOrderedDepth - depth;
    float k;
    if (m_DiveTank.m_bBlowing) {
        k = SimClamp1(e * 0.05f + m_vV[1] * 0.970875f);
        if (fabs(k) < 0.1f)
            k = 0;
    } else {
        float d = depth > 10.0f ? depth : 10.0f;
        k = SimClamp1((e * 0.083333336f + m_vV[1] * 0.194175f) * (10.0f / d));
        k /= (float)fabs(m_vBodyVel.v[2] * 3.8835f) + 1.0f;
        if (fabs(k) < 0.05f)
            k = 0;
    }
    m_DiveTank.m_fOrder = (k + 1.0f) * 0.5f;
    int i = m_vBodyVel.v[2] < 0;
    m_Planes[i].m_fAngle = (m_vBodyVel.v[2] < 0 ? -1 : 1) * SimClamp1(-0.25f * e - m_vV[1] * 3.8835f) * 0.52359873f;
    m_Planes[i ^ 1].m_fAngle = SimClamp1((float)((m_Frame.r.m[1][2] - sin(0.24434608f) * (m_vBodyVel.v[2] < 0 ? -1 : 1) * SimClamp1(e * -0.05f)) * 13.333333f +
                                         m_vBodyAngVel.v[0] * 100.0f)) * 0.52359873f;
}

// Order a depth (at least 0.1 m) and whether to dive fast: at periscope depth or above the main
// ballast stays as it is; at the current depth the dive tank is trimmed; else the ballast is
// ordered by the depth between the surfaced and 1.2 times the submerged draught.
// FUNCTION: SH3SIM 0x1000abb0
void unit_Submarine::OrderDepth(float depth, bool on)
{
    float d = depth > 0.1f ? depth : 0.1f;
    m_fOrderedDepth = d;
    float cur = m_fGCHeight - m_Frame.t[1];
    m_MainBallast.m_bBlowing = m_DiveTank.m_bBlowing = on;
    if (on && d < m_Coef[1].m_fDraught) {
        m_MainBallast.m_fOrder = 0;
        if (m_DiveTank.m_fOrder > 0.5f)
            m_DiveTank.m_fOrder = 0.5f;
        m_DiveTank.m_bBlowing = false;
        return;
    }
    if (cur == d) {
        m_MainBallast.m_fOrder = d < m_Coef[1].m_fDraught ? m_MainBallast.m_fLevel : 1.0f;
        m_DiveTank.m_fOrder = 0.5f;
        if (fabs(0.5f - m_DiveTank.m_fLevel) > 0.2f)
            m_DiveTank.m_bBlowing = true;
        return;
    }
    float f = (d - m_Coef[0].m_fDraught) / (m_Coef[1].m_fDraught * 1.2f - m_Coef[0].m_fDraught);
    m_MainBallast.m_fOrder = f < 0 ? 0 : (f > 1.0f ? 1.0f : f);
    m_DiveTank.m_fOrder = (float)(cur - d < 0);
}

// The submarine's step: the depth keeping, the air intake (surfaced or snorkel depth) and the
// engines it allows, the main ballast, the dive tank and the trim tanks, the compressor, the
// front planes folding at the surface, the planes, the depth alarms; then the ship's step.
// Tank levels are fractions 0..1 of the tank volume (kg of water); a flooded tank adds its
// weight through obj_Hydro's flooding parts.  The diveplanes turn at 3 deg/s, the front planes
// fold at 10 deg/s.  The controller found in Init (class 0x2F93727A) gets message 4 or 5 when
// a hull end is below the submerged draught while the ballast is flooded (an alarm: which of
// the two depends on the ordered depth), and 6 (p1 1: electric) on an engine switch.
// FUNCTION: SH3SIM 0x1000ad20
void unit_Submarine::ComputeForces(float dt)
{
    float depth = m_fGCHeight - m_Frame.t[1];
    if (m_fOrderedDepth != 0)
        DepthCtl(depth);
    float *air = &m_fAirIntake;
    SimApproach(air, (float)(depth < m_fAirDepth), 0.125f, dt);
    if (*air == 0) {
        if (STAB_SEL(m_nRecs != 0 && m_pRecs->m_pOwner != (SShip300 *)&m_Motors, m_pRecs->m_pOwner != (SShip300 *)&m_Motors) && *(float *)&m_nMotorDelay != 0 && (*(float *)&m_nMotorDelay -= dt) <= 0) {
            *(float *)&m_nMotorDelay = 0;
            SetEngines((SShip300 *)&m_Motors);                                 // the same engine record
        }
    } else {
        *(float *)&m_nMotorDelay = 5.0f;
        if (*air == 1.0f && STAB_SEL(m_nRecs != 0 && m_pRecs->m_pOwner != &m_Engine, m_pRecs->m_pOwner != &m_Engine))   // SIM-11: no propellers
            SetEngines(&m_Engine);
    }
    float p = (depth > 0 ? depth : 0) * 0.09677637f + 1.0f;
    // the main ballast
    if (m_MainBallast.m_fOrder != m_MainBallast.m_fLevel) {
        if (m_MainBallast.m_fOrder > m_MainBallast.m_fLevel)
            m_MainBallast.Vent(p, dt);
        else if (!SUB_TB(m_MainBallast)) {
            if (Vent(&m_MainBallast, p, dt) < 300.0f && depth < m_Coef[1].m_fDraught * 2.5f)
                m_MainBallast.Blow(this, p, dt, 12.0f);
        } else {
            float old = m_MainBallast.m_fLevel;
            m_MainBallast.Blow(this, p, dt, 0);
            if (old >= 0.9f && m_MainBallast.m_fLevel <= 0.9f)
                SUB_TB(m_MainBallast) = false;
        }
    }
    if (m_MainBallast.m_fLevel == m_MainBallast.m_fOrder)
        SUB_TB(m_MainBallast) = false;
    // the dive tank
    if (m_DiveTank.m_fOrder != m_DiveTank.m_fLevel) {
        if (m_DiveTank.m_fOrder > m_DiveTank.m_fLevel) {
            if (SUB_TB(m_DiveTank) || !m_DiveTank.Flood(this, p, dt))
                m_DiveTank.Vent(p, dt);
        } else if (!SUB_TB(m_DiveTank) || !m_DiveTank.Blow(this, p, dt, 0))
            m_DiveTank.Pump(this, p, dt);
    }
    if (m_DiveTank.m_fLevel == 0.5f)
        SUB_TB(m_DiveTank) = false;
    // the trim tanks
    SSub41C *t = m_Trim;
    for (int k = 0; k < 2; k++, t++)
        if (t->m_fOrder != t->m_fLevel) {
            if (t->m_fOrder > t->m_fLevel)
                t->Flood(this, p, dt);
            else
                t->Pump(this, p, dt);
            if (t->m_fLevel == 0.5f)
                SUB_TB(*t) = false;
        }
    // the compressor (with air), or full air without the realism setting
    if (m_Air.m_fPressure < m_Air.m_fMaxPressure && m_fAirIntake != 0) {
        m_Air.m_fPressure += ((1.0f - *m_Compressor.m_pDamage) * m_Compressor.m_fRate * dt) / m_Air.m_fVolume * m_Air.m_fMaxPressure;
        if (m_Air.m_fPressure > m_Air.m_fMaxPressure)
            m_Air.m_fPressure = m_Air.m_fMaxPressure;
    }
    if (m_pSettings && !m_pSettings->m_bSwitch[1])
        m_Air.m_fPressure = m_Air.m_fMaxPressure;
    // the front planes fold at the surface with the planes at zero
    if (m_Planes[0].m_pObjects[1] && (m_fPlanesFold != 0 || (m_MainBallast.m_fLevel == 0 && m_Planes[0].m_fCurAngle == 0))) {
        float *a = &m_fPlanesFold;
        if (SimApproach(a, (float)(m_MainBallast.m_fLevel == 0 && m_Planes[0].m_fCurAngle == 0) * 1.4137166f, 0.17453292f, dt)) {
            sObject *o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[0])->target;
            if (o)
                SimRotate(o->local.m, 2, 0, (float)sin(*a), (float)cos(*a));
            o = (sObject *)((CSimRotLink *)m_Planes[0].m_pObjects[1])->target;
            if (o)
                SimRotate(o->local.m, 0, 2, (float)sin(*a), (float)cos(*a));
            ((CSimRotLink *)m_Planes[0].m_pObjects[0])->running = ((CSimRotLink *)m_Planes[0].m_pObjects[1])->running =
                *a == 0;
        }
    }
    if (m_fPlanesFold == 0)
        m_Planes[0].Act(this, 0.052359875f, dt);
    m_Planes[1].Act(this, 0.052359875f, dt);
    // the depth alarms: the hull's ends under the submerged draught
    if (m_nSoundCtl && m_MainBallast.m_fLevel != 0) {
        float h = depth - m_Coef[1].m_fDraught;
        if ((h - m_Frame.r.m[1][2] * m_fLength * m_fFrRatio) *
            ((1.0f - m_fFrRatio) * m_Frame.r.m[1][2] * m_fLength + h) <= 0) {
            if (m_fOrderedDepth > 1.0f)
                ((sRefTarget *)m_nSoundCtl)->Message(4, 0, 0);
            else
                ((sRefTarget *)m_nSoundCtl)->Message(5, 0, 0);
        }
    }
    unit_Ship::ComputeForces(dt);
}

// Orders: 1 diveplanes (p1 0 front / 1 rear, p2 the angle as float radians, +-30 deg);
// 2 depth (p1 the depth in m as float, p2 non-zero: dive fast, see OrderDepth); 3 an impulse (p2
// float[3]) on hull part p1; 0x900FDE93 sets m_bNoExtraNoise.
// FUNCTION: SH3SIM 0x1000b370
intptr_t unit_Submarine::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case 1:
        if (!p1 || p1 == 1)
            m_Planes[p1].m_fAngle = SimClamp(*(float *)&p2, -0.52359873f, 0.52359873f);   // 0x3F060A91, 1.4b's
        return 1;
    case 2:
        OrderDepth(*(float *)&p1, p2 != 0);
        return 1;
    case 3:
        if (p1 < 6 && m_pParts[p1])
            m_pParts[p1]->SetHeight(*(float *)&p2, false);   // the periscope order: the mast's height
        return 1;
    case 0x900FDE93:
        m_bNoExtraNoise = p1 != 0;
        break;
    }
    return unit_Ship::Message(msg, p1, p2);
}

// The submarine's debug text: the time below periscope depth, the dive speed and angle, the
// compressed air, the ballast tanks (red while blowing), the dive planes, the engine, the battery
// and fuel with their endurance, the power and rpm per knot, then the ship's lines.  Raw offsets
// of the submarine's state (+0x358..+0x480; SUB_F etc. above Init).
// FUNCTION: SH3SIM 0x1000b450
void unit_Submarine::DrawDebugText(sCamera *cam, int x, int y, char *buf)
{
    static float s_fT;
    if (m_fOrderedDepth == 0)
        s_fT = 0;
    else if (m_fGCHeight - m_Frame.t[1] < 15.0f)
        s_fT += *(float *)&m_nLastDt;
    sprintf(buf, "T: %.1f s", s_fT);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Divespeed: %.1f m/min", m_vV[1] * -60.0f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Diveangle: %.1f deg", asin(m_Frame.r.m[1][2]) * 57.295784f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "CA: %.1f atm (%.1f l)", m_Air.m_fPressure, m_Air.m_fVolume);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "MainBT: %.1f (%.1f)", m_MainBallast.m_fLevel * m_MainBallast.m_fVolume * 0.00098420645f, m_MainBallast.m_fOrder * m_MainBallast.m_fVolume * 0.00098420645f);
    cam->WriteText(x, y += 10, 0, buf, m_MainBallast.m_bBlowing ? 0xFF0000FF : -1, -1);
    sprintf(buf, "DiveBT: %.2f (%.2f)", m_DiveTank.m_fLevel * m_DiveTank.m_fVolume * 0.00098420645f, m_DiveTank.m_fOrder * m_DiveTank.m_fVolume * 0.00098420645f);
    cam->WriteText(x, y += 10, 0, buf, m_DiveTank.m_bBlowing ? 0xFF0000FF : -1, -1);
    if (m_Planes[0].m_fCurAngle != 0 || m_Planes[1].m_fCurAngle != 0) {
        sprintf(buf, "Diveplanes: r=%.1f f=%.1f deg", m_Planes[1].m_fCurAngle * 57.295784f, m_Planes[0].m_fCurAngle * 57.295784f);
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (m_nRecs) {
        const char *e = "Diesel";
        if (m_pRecs->m_pOwner != &m_Engine)
            e = "Electric";
        sprintf(buf, "%s: %i rpm", e, (int)(m_pRecs->m_fRate * 9.5492973f));
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (m_Battery.m_dCapacity != 0.0) {
        sprintf(buf, "Battery: %.1f%%", m_Battery.m_dLeft / m_Battery.m_dCapacity * 100.0);
        if (fabs(m_Battery.m_fUse) > 0.1f) {
            unsigned int t = (unsigned int)(m_Battery.m_fUse > 0 ? m_Battery.m_dLeft / m_Battery.m_fUse : (m_Battery.m_dLeft - m_Battery.m_dCapacity) / m_Battery.m_fUse);
            if (t < 60)
                sprintf(buf + strlen(buf), " (%u s)", t);
            else if ((t /= 60) < 1440)
                sprintf(buf + strlen(buf), " (%uh:%um)", t / 60, t % 60);
            else {
                t /= 60;
                sprintf(buf + strlen(buf), " (%ud:%uh)", t / 24, t % 24);
            }
            sprintf(buf + strlen(buf), " (%.1f nm)", fabs(m_vBodyVel.v[2]) / m_Battery.m_fUse * m_Battery.m_dLeft * 0.0005393758528567925);
        }
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (m_Fuel.m_dCapacity != 0.0) {
        sprintf(buf, "Fuel: %.1f%%", m_Fuel.m_dLeft / m_Fuel.m_dCapacity * 100.0);
        if (m_Fuel.m_fUse > 0.1f)
            sprintf(buf + strlen(buf), " (%.1f nm)", fabs(m_vBodyVel.v[2]) / m_Fuel.m_fUse * m_Fuel.m_dLeft * 0.0005393758528567925);
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    float a = m_vBodyVel.v[2];
    sprintf(buf, "Power: %.1f, %.1f", m_Fuel.m_fUse * 0.0013404826f,
            ((a < 0 ? -a : a) + 1.0f) * m_pRecs->m_pOwner->m_fDrag * m_vBodyVel.v[2] * a * 0.0013404826f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    if (m_vBodyVel.v[2] > 0.1f) {
        sprintf(buf, "rpm/kt=%.1f", m_pRecs->m_fRate * 9.5492973f / (m_vBodyVel.v[2] * 1.94175f));
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    unit_Ship::DrawDebugText(cam, x, y, buf);
}

// Set a plane rotation (axes a, b) of a 3x3 matrix (called by
// the turrets, inlined in CSimRotLink/CSimRotAngle::Action).   // our name
// FUNCTION: SH3SIM 0x1000ba80
void SimRotate(float (*m)[3], int a, int b, float s, float c)
{
    m[b][b] = c;
    m[a][a] = c;
    m[a][b] = s;
    m[b][a] = -s;
}
