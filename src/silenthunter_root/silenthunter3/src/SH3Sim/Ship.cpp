// Ship.cpp - unit_Ship, the surface ship (our file name; the runtime class name "unit_Ship" is
// attested).  TU 5 of the map in re/archive/docs/sh3sim.md: 0x10006570-0x100086ff (its first functions
// are the net classes' inline members).  unit_Ship (Hydro.h) is the base of unit_Airplane and
// unit_Submarine.  Member names are ours.
#include <stdio.h>
#include <math.h>
#include "Hydro.h"
#include "SimMath.h"
#include "SimParts.h"
#include "CPSim.h"
#include "../Stability/Stability.h"
static unit_ShipClass s_ShipClass;
#include "../Kernel/ArgLog.h"
// The inline members of CSimAttached and CSimRotLink (SimParts.h).
// FUNCTION: SH3SIM 0x10006570 ?IsKindOf@CSimAttached@@
// FUNCTION: SH3SIM 0x100065b0 ?GetClassID@CSimRotLink@@
// FUNCTION: SH3SIM 0x100065c0 ?IsKindOf@CSimRotLink@@

// CSimShipNet's inline members (SimUnitNet.h), emitted with this object, the first that uses them.
// FUNCTION: SH3SIM 0x10006650 ??0CSimShipNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x100066c0 CSimShipNet::GetClassID
// FUNCTION: SH3SIM 0x100066d0 CSimShipNet::IsKindOf
// FUNCTION: SH3SIM 0x10006710 ??_GCSimShipNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10006730 ??1CSimShipNet@@UAE@XZ
// FUNCTION: SH3SIM 0x100083d0 ??_ECSimShipNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x100083e0 ??_ECSimShipNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x100083f0 ??_ECSimShipNet@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x10008400 ??_GCListProp@@UAEPAXI@Z

// The constructors (decorated names: both definitions read Class::Class).
// FUNCTION: SH3SIM 0x10006bc0 ??0unit_Ship@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10006d00 ??0unit_Ship@@QAE@AAV0@@Z

// FUNCTION: SH3SIM 0x10006790
sRuntimeInstance *unit_Ship::Clone()
{
    return new unit_Ship(*this);
}

// FUNCTION: SH3SIM 0x100067c0
unsigned int unit_Ship::GetClassID()
{
    return SHIP_CLASSID;
}

// FUNCTION: SH3SIM 0x100067d0
sRuntimeInstance *unit_ShipClass::CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
{
    return new unit_Ship(list, (sObject *)id0);
}

// FUNCTION: SH3SIM 0x10006800
unit_ShipClass::unit_ShipClass()
{
    ExportClass("unit_Ship", "Ship Render Controller.", (RuntimeCategory)1001,
        new CGroupProp("Propulsion", "Propulsion settings.", 0,
            new CListProp("Propellers", "Visual propeller objects.", (void *)offsetof(unit_Ship, m_pRecs), (void *)offsetof(unit_Ship, m_nRecs), sizeof(SShipRec),
                new CAllocStrProp("", "", (char **)offsetof(SShipRec, m_pProp),0),
            new CCopyProp("max_speed", "float", "Ship's max speed [kt].", (void *)offsetof(unit_Ship, m_Engine.m_fMaxSpeed), 4,
            new CCopyProp("max_force", "float", "Engine's max force [Tons].", (void *)offsetof(unit_Ship, m_fMaxForce), 4,
            new CCopyProp("eng_power", "float", "Engine's max power [bhp].", (void *)offsetof(unit_Ship, m_Engine.m_fEngPower), 4,
            new CCopyProp("eng_rpm", "float", "Engine's max turation [rpm].", (void *)offsetof(unit_Ship, m_Engine.m_fEngRpm), 4,0))))),
        new CGroupProp("Rudders", "Rudders settings.", 0,
            new CArrayProp("Objects", "Visual rudder objects.", (void *)offsetof(unit_Ship, m_Rudders.m_pObjects), 2, sizeof(char *),
                new CAllocStrProp("", "", 0,0),
            new CCopyProp("drag", "float", "Rudders' efficiency coeficient.", (void *)offsetof(unit_Ship, m_Rudders.m_fDrag), 4,
            new CCopyProp("prop_fact", "float", "Propulsion (propeller) influence factor.", (void *)offsetof(unit_Ship, m_Rudders.m_fPropFact), 4,0))),0)));
    // obj_Hydro's "drag" groups of the Surfaced/Submerged settings keep only their first two entries
    for (CProperty *p = m_pProps->m_pChild->m_pChild; p; p = p->m_pNext) {
        if (!strcmp(p->m_pszName, "Surfaced") || !strcmp(p->m_pszName, "Submerged")) {
            for (CProperty *q = p->m_pChild; q; q = q->m_pNext) {
                if (!strcmp(q->m_pszName, "drag")) {
                    delete q->m_pChild->m_pNext->m_pNext;
                    q->m_pChild->m_pNext->m_pNext = 0;
                }
            }
        }
    }
}
ENG_ASSERT_SIZE(SShipRec, 0x20);
ENG_ASSERT_OFFSET(SShipRec, m_pProp, 0x10);
ENG_ASSERT_OFFSET(unit_Ship, m_Engine.m_fMaxSpeed, 0x318);
ENG_ASSERT_OFFSET(unit_Ship, m_Engine.m_fEngPower, 0x310);
ENG_ASSERT_OFFSET(unit_Ship, m_Engine.m_fEngRpm, 0x314);
ENG_ASSERT_OFFSET(unit_Ship, m_Rudders.m_pObjects, 0x2d4);
ENG_ASSERT_OFFSET(unit_Ship, m_Rudders.m_vPos, 0x2dc);
ENG_ASSERT_OFFSET(unit_Ship, m_pRecs, 0x320);
ENG_ASSERT_OFFSET(unit_Ship, m_nRecs, 0x324);
ENG_ASSERT_OFFSET(unit_Ship, m_fMaxForce, 0x32c);

unit_Ship::unit_Ship(sRuntimeInstance **list, sObject *owner) : obj_Hydro(list, owner)
{
    memset(&m_Rudders, 0, sizeof(m_Rudders));
    m_Rudders.m_fDrag = 0.03f;
    m_Rudders.m_fPropFact = 0.05f;
    memset(&m_Engine, 0, sizeof(m_Engine));
    m_fMassKg = m_Engine.m_fEngPower = 2000.0f;
    m_Engine.m_fMaxSpeed = 10.0f;
    m_Engine.m_fEngRpm = 500.0f;
    m_pRecs = 0;
    m_nRecs = 0;
    m_nMaxForce = 0;
    m_nThrust = 0;
    m_fGCHeight = 5.0f;
    m_bPutOnWater = true;
    m_nPoints = 6;
    m_Coef[0].m_fDisplacement = 0;
    m_Coef[0].m_fDraught = 0;
    m_Coef[1].m_fDisplacement = 0;
    m_Coef[1].m_fDraught = 15.0f;
    m_pRacks = 0;
    m_pKGuns = 0;
    m_pHedgehogs = 0;
    m_fRefPower = 2238000.0f;
    m_nSoundCtl = m_nEventCamera = 0;
}

// FUNCTION: SH3SIM 0x10006ce0 ??_Gunit_Ship@@UAEPAXI@Z

unit_Ship::unit_Ship(unit_Ship &other) : obj_Hydro(other), m_Rudders(other.m_Rudders), m_Engine(other.m_Engine)
{
    m_nRecs = other.m_nRecs;
    unsigned int size = m_nRecs * sizeof(SShipRec);   // x64: SShipRec is 0x30 (x86 0x20, m_nRecs << 5)
    if (other.m_pRecs && size) {
        m_pRecs = (SShipRec *)EngAlloc(size, 0, 0);
        memcpy(m_pRecs, other.m_pRecs, size);
    } else
        m_pRecs = 0;
    for (int i = 0; i < m_nRecs; i++)
        m_pRecs[i].m_pOwner = &m_Engine;
    m_nThrust = 0; STAB_DO(m_Engine.m_pRpmRatios = m_Engine.m_pPropDamage = 0)   // SIM-13: the copy must not share the engine's owned arrays
    m_nMaxForce = other.m_nMaxForce;
    m_pRacks = 0;
    m_pKGuns = 0;
    m_pHedgehogs = 0;
    m_fRefPower = other.m_fRefPower;
    m_nSoundCtl = other.m_nSoundCtl;
    m_nEventCamera = other.m_nEventCamera;
}

// FUNCTION: SH3SIM 0x10006e30 ??1unit_Ship@@UAE@XZ
unit_Ship::~unit_Ship()
{
    if (m_pRoot == this) {
        for (int i = 0; i < 2; i++)
            if (m_Rudders.m_pObjects[i])
                EngFree(m_Rudders.m_pObjects[i]);
        for (int j = 0; j < m_nRecs; j++)
            if (m_pRecs[j].m_pProp)
                EngFree(m_pRecs[j].m_pProp);
    }
    if (m_pRecs)
        EngFree(m_pRecs);
}

// FUNCTION: SH3SIM 0x10006f00
sRuntimeClass *unit_Ship::GetRuntimeClass()
{
    return &s_ShipClass;
}

// FUNCTION: SH3SIM 0x10006f10
void unit_Ship::CreateNet()
{
    new CSimShipNet(this);
}

#include "../Sim/SimScene.h"   // CGameSim: m_equipmentLib, m_water
#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

// A control surface (rudders, diveplanes, wings): its named visual objects become rotating parts
// (CSimRotLink, axes a and b, driven by the sine and cosine of the angle), one part on the unit
// when none is found; the surface's height, the angles and the drag scaled by the mass.  The
// slots hold the names before and the parts after (cast).
// FUNCTION: SH3SIM 0x10006f40
void SAirWing::Attach(unit_Ship *unit, int a, int b)
{
    int n;
    unsigned int i;
    for (n = i = 0; i < 2; i++) {
        char *name = m_pObjects[i];
        m_pObjects[i] = 0;
        sObject *obj = SimFindNamed((sObject *)unit->target, name);
        if (obj)
            new CSimRotLink((sObject *)unit, (CSimAttached **)&m_pObjects[n++], obj, a, b, &m_fSin, &m_fCos);
    }
    if (!n) {
        new CSimRotLink((sObject *)unit, (CSimAttached **)m_pObjects, 0, a, b, &m_fSin, &m_fCos);
        m_vPos[0] = m_vPos[1] = m_vPos[2] = 0;
    } else {
        m_vPos[1] = m_vPos[0] = 0;
        m_vPos[2] = (((sObject *)((CSimRotLink *)m_pObjects[0])->target)->local.t[2] - unit->m_vCenter[2]) * 10.0f;
    }
    m_fAngle = m_fCurAngle = m_fSin = 0;
    m_fCos = 1.0f;
    m_fDrag *= unit->m_fMassKg;
}

// An engine: the settings to SI units (hp -> W, rpm -> rad/s, kt -> m/s), the drag coefficient at
// full power and speed, a value pointer per propeller.
// The coefficient C = P / ((v + 1) v^2) makes full power exactly balance the hull's front-rear
// drag at max_speed; unit_Ship::Init then uses it as the hull's FR drag coefficient.
// FUNCTION: SH3SIM 0x100070b0
void SShip300::Init(unit_Ship *ship)
{
    float power = m_fEngPower * 746.0f;
    m_fEngPower = power;
    m_fEngRpm *= 0.10471975f;
    float speed = m_fMaxSpeed * 0.51499933f;
    m_fMaxSpeed = speed;
    if (power != 0 && speed != 0)
        m_fDrag = power / SimDrag(speed, speed);
    if (ship->m_nRecs) {
        m_pRpmRatios = EngAlloc(ship->m_nRecs * 4, 0, 0);
        m_pPropDamage = EngAlloc(ship->m_nRecs * sizeof(float *), 0, 0);   // x64: pointers (x86: 4 bytes each)
        for (int i = 0; i < ship->m_nRecs; i++) {
            ((int *)m_pRpmRatios)[i] = 0;
            ((float **)m_pPropDamage)[i] = &g_fSimNullRef;
        }
    }
    m_pOn = &g_fSim108;
    m_pDamage = &g_fSimNullRef;
}

// FUNCTION: SH3SIM 0x100071b0
x87float unit_Ship::GetLight(float *dir)
{
    return CSimUnit::GetLight(dir) + *(float *)&m_nLight;     // x87float: unrounded on x86
}

// FUNCTION: SH3SIM 0x100071d0
x87float unit_Ship::GetWetArea(float *dir, float lo, float hi)
{
    float area = 0;
    if (target) {
        sGeometry *g = ((sObject *)target)->geometry;
        float top = (g->bboxMax[1] - g->bboxMin[1]) * 10.0f - m_Coef[1].m_fDraught;
        if (top > 0) {
            float bot = m_Frame.t[1] - m_fGCHeight + m_Coef[1].m_fDraught;
            float t = bot + top;
            float a = t < lo ? lo : (t > hi ? hi : t);
            float b = bot < lo ? lo : (bot > hi ? hi : bot);
            float h = a - b;
            if (h > 0) {
                float fx = (1.0f - (float)fabs(dir[0])) * *(float *)&m_nBeamBits;
                float fy = (1.0f - (float)fabs(dir[1])) * h;
                float fz = (1.0f - (float)fabs(dir[2])) * *(float *)&m_nBeamBits;
                area = (fz * 2.0f + fx) * fy;
            }
        }
    }
    return CSimUnit::GetWetArea(dir, lo, hi) + area;     // x87float: unrounded on x86
}

// A propeller's turn rate as a fraction of its engine's maximum.
inline float ShipRpmRatio(unit_Ship *s, int i)
{
    return (float)fabs(s->m_pRecs[i].m_fEffRate) / s->m_pRecs[i].m_pOwner->m_fEngRpm;
}

// The propellers' load: sum over the propellers of (|rpm| / max)^3 * power, over n * m_fRefPower, + 1e-6.
// This is the unit's noise: cmdr_AIFight::Detect multiplies it by the sensor kind's Sim.cfg
// "Noise factor" (AIFight.cpp).  CSimUnit::GetNoise returns 1e-6 for units without engines.
// FUNCTION: SH3SIM 0x100072f0
x87float unit_Ship::GetNoise()
{
    float load = 0;
    int n = m_nRecs;
    if (n) {
        for (int i = 0; i < n; i++) {
            SShip300 *e = m_pRecs[i].m_pOwner;
            if (e) {
                float r = ShipRpmRatio(this, i);
                load += r * e->m_fEngPower * r * r;
            }
        }
        load /= n * m_fRefPower;
    }
    return (x87float)load + 1e-6f;     // unrounded on x86
}

#include "../SH3Collisions/SH3ZonesCtrl.h"   // CZonesCtrl, CZoneState, CZone (were the CSimValueSrc / CSimValueObj views)

// The first sub-object of obj of a class, else SimFindCtl's search (as Hydro.cpp's HydroFind).
inline sRuntimeInstance *ShipFind(sObject *obj, unsigned int id)
{
    if (obj)
        for (sRuntimeInstance *c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    return SimFindCtl(obj, id, false);
}

// The first sub-object or controller of obj of a class, all three lists inline (as Submarine.cpp's
// SubFind).
inline sRuntimeInstance *ShipFindAll(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = (sRuntimeInstance *)obj->renderControllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}


#include "../SH3Collisions/ScalableParticleEffect.h"   // the propeller wash's ScalableParticleEffect (was the CSimFxCtl view)

// The ship's start: the two controllers it talks to (0x2FF3EF98 on the target, 0x37C60C06 of the
// game), the rudders, the engine, the propellers (each a part turning by its shaft angle, on the
// side of its x position, with the game's "@helix_bubbles" effect under it, not for airplanes),
// the engines' force per propeller, then the bindings of the engine's gauges to the game's values.
// FUNCTION: SH3SIM 0x10007450
int unit_Ship::Init()
{
    int r = obj_Hydro::Init();
    if (r)
        return r;
    m_nLight = 0;
    m_nSoundCtl = (intptr_t)SimFindCtl((sObject *)target, 0x2FF3EF98, false);
    m_nEventCamera = (intptr_t)ShipFind((sObject *)m_pGame, 0x37C60C06);
    m_Rudders.Attach(this, 0, 2);
    m_Rudders.m_vPos[1] = m_Coef[0].m_fDraught * 0.5f - m_fGCHeight;
    m_Engine.Init(this);
    if (m_Engine.m_fDrag != 0)
        m_Coef[1].m_fDragLong = m_Coef[0].m_fDragLong = m_Engine.m_fDrag;
    sObject *bubbles;
    sObject *fx;
    if (!IsKindOf(0x393E3683) && (fx = m_pGame->m_equipmentLib) != 0)   // not an airplane; the game's equipment library
        bubbles = SimFindByName(fx, "@helix_bubbles");
    else
        bubbles = 0;
    for (int i = 0; i < m_nRecs; i++) {
        SShipRec *rec = &m_pRecs[i];
        char *name = (char *)rec->m_pProp;
        sObject *obj = 0;
        rec->m_pProp = 0;
        if (target && name && *name)
            obj = SimFindByName((sObject *)target, name);
        float pos[3];
        SimPosIn(pos, obj, (sObject *)target, 0);
        int side = pos[0] > 0;
        new CSimRotAngle((sObject *)this, (CSimAttached **)&rec->m_pProp, obj, side, 1 - side, &rec->m_fAngle);
        if (obj && bubbles) {
            sObject *b = (sObject *)bubbles->Clone();
            b->RecCloneSubHierarchy(bubbles);
            b->ChangeParent(obj, false);
            b->local.t[0] = 0;
            b->local.t[1] = 0;
            b->local.t[2] = 0;
            b->local.flag = true;
            b->UpdateMatrix(1);
            ScalableParticleEffect *c = (ScalableParticleEffect *)SimFindCtlHere(b, SCALABLEPARTICLEEFFECT_CLASSID);
            if (c)
                c->Bind(this, &m_pRecs[i].m_fEffRate, -1.0f, true, -1.0f / m_Engine.m_fEngRpm, true);
        }
        rec->m_fTarget = rec->m_fRate = rec->m_fEffRate = 0;
    }
    int n = m_nRecs;
    if (n)
        m_fMaxForce = m_fMassKg * 9.81f / n * m_fMaxForce;
    m_nThrust = 0;
    sRuntimeInstance *gauges = ShipFindAll((sObject *)m_pGame, 0x346F3CD1);
    CZonesCtrl *src = (CZonesCtrl *)ShipFindAll((sObject *)target, ZONES_CLASSID);
    if (gauges && src) {
        for (int k = 0; k < src->GetZoneCount(); k++) {
            CZoneState *q = &src->m_pStates[k];
            switch (q->m_pZone->m_nType) {
            case 0x05:
            case 0x45:
            case 0x4D:
            case 0x5D:
            case 0x61:
            case 0x65:
            case 0x9D:
            case 0xA2:
            case 0xBD: {
                m_Engine.m_pDamage = &q->m_fFlood;
                unsigned int j = *q->m_pZone->GetCenter() > 0;
                if ((int)j >= m_nRecs || ((float **)m_Engine.m_pPropDamage)[j] != &g_fSimNullRef)
                    for (j = 0; (int)j < m_nRecs && ((float **)m_Engine.m_pPropDamage)[j] != &g_fSimNullRef; j++)
                        ;
                if ((int)j < m_nRecs)
                    ((float **)m_Engine.m_pPropDamage)[j] = &q->m_fLevel;
                break;
            }
            }
        }
    }
    return 0;
}

// A control surface's step: the angle towards the order at `speed`, then the water (or air, above
// the surface) force on it along its normal, from the velocity at its point, scaled by the parts'
// condition and limited to what stops the flow within dt; plus the propeller wash.
// FUNCTION: SH3SIM 0x10007a00
void SAirWing::Act(unit_Ship *unit, float speed, float dt)
{
    float *a = &m_fCurAngle;
    if (SimApproach(a, m_fAngle, speed, dt)) {
        m_fSin = (float)sin(*a);
        m_fCos = (float)cos(*a);
    }
    float k = 1.0f - *((CSimRotLink *)m_pObjects[0])->m_pBoundDamage;
    if (m_pObjects[1])
        k = (k + 1.0f - *((CSimRotLink *)m_pObjects[1])->m_pBoundDamage) * 0.5f;
    if (k != 0) {
        float *p = m_vPos;
        float v[3];
        VectorialProduct(v, unit->m_vBodyAngVel.v, *(float (*)[3])p);
        v[0] += unit->m_vBodyVel.v[0];
        v[1] += unit->m_vBodyVel.v[1];
        v[2] += unit->m_vBodyVel.v[2];
        float n[3];
        n[2] = n[1] = n[0] = 0;
        n[((CSimRotLink *)m_pObjects[0])->m_nA] = m_fCos;
        n[((CSimRotLink *)m_pObjects[0])->m_nB] = -m_fSin;
        float c = m_fDrag;
        if (unit->m_Frame.r.m[1][2] * p[2] + unit->m_Frame.r.m[1][1] * p[1] +
            unit->m_Frame.r.m[1][0] * p[0] + unit->m_Frame.t[1] > 0)
            c *= 0.00123f;
        float vn = -(v[2] * n[2] + v[1] * n[1] + v[0] * n[0]);
        k *= ((vn < 0 ? -vn : vn) + 1) * vn * c + unit->m_fThrust * m_fPropFact * m_fSin;
        if (c > unit->m_fMassKg) {
            float m = unit->GetImpulseFactor(n, p) * 0.5f;
            m *= vn;
            if (fabs(k * dt) > fabs(m))
                k = m / dt;
        }
        v[0] = n[0] * k;
        v[1] = n[1] * k;
        v[2] = n[2] * k;
        unit->AddForce(v, p);
    }
}

#include "SimCalls.h"   // CSimSea, CSimIDFind

// A propeller's order (-1: every propeller not declutched; the last error): the order clamped to
// [-1, 1], the turn rate at which the engine's power balances the drag at the order's speed;
// 1 for a bad index, 2 when the engine's value is zero (stopped).
// Target shaft rate = sign(v) x rpm_max x cbrt((|v| + 1) v^2 x C / P), v = order x max_speed
// (m/s), C the drag coefficient of SShip300::Init and P the power (W): the rate whose cubic
// power curve (GetNoise) delivers the drag power at that speed.
// FUNCTION: SH3SIM 0x10007c10
int unit_Ship::OrderPropeller(float order, int prop)
{
    if (prop >= -1 && prop < m_nRecs) {
        if (prop == -1) {
            int r = 0;
            for (int i = 0; i < m_nRecs; i++)
                if (!m_pRecs[i].m_bDeclutched) {
                    int e = OrderPropeller(order, i);
                    if (e)
                        r = e;
                }
            return r;
        }
        SShipRec *rec = &m_pRecs[prop];
        float o = order < -1.0f ? -1.0f : (order > 1.0f ? 1.0f : order);
        rec->m_fOrder = o;
        SShip300 *e = rec->m_pOwner;
#ifdef SH3SIM_CP     // stiebler.ship_speed_wind: slower in strong wind (CPSim.cpp)
        float v = g_cpSim ? (float)CPSimShipSpeed(o * e->m_fMaxSpeed) : o * e->m_fMaxSpeed;
#else
        float v = o * e->m_fMaxSpeed;
#endif
        float sg = v < 0 ? -1.0f : (v > 0 ? 1.0f : 0.0f);
        float a = v < 0 ? -v : v;
        rec->m_fTarget = (float)pow((a + 1.0f) / e->m_fEngPower * e->m_fDrag * v * v, 1.0f / 3) * e->m_fEngRpm * sg;
        if (*e->m_pOn != 0)
            return 0;
        return 2;
    }
    return 1;
}

// The engines' step: per propeller the order (none with the engine stopped, less with damage), the
// turn rate towards it, its ratio, the power, and while the propeller is in place the thrust
// (limited by m_fMaxForce, none for a ship's propeller out of the water), the shaft angle; the
// thrust into the force.
// Details: damage k = max(propeller damage, (engine damage - 0.2) x 2 clamped to 0..1) scales
// the order by (1 - k); the shaft rate follows the order with a first-order lag (rate += (order
// - rate) dt); power used = P / n x (rate / rpm_max)^3; thrust = power x (1 - part damage) /
// max(|forward speed|, 0.1 m/s), x -0.9 astern, capped by max_force; the thrust acts along the
// body's z axis (forward).
// FUNCTION: SH3SIM 0x10007d80
void unit_Ship::UpdateEngines(float dt)
{
    m_fThrust = 0;
    bool ship = GetClassID() == SHIP_CLASSID;
    for (int i = 0; i < m_nRecs; i++) {
        SShipRec *r = &m_pRecs[i];
        SShip300 *e = r->m_pOwner;
        float order = *e->m_pOn != 0 ? r->m_fTarget : 0;
        float *dmg = ((float **)e->m_pPropDamage)[i];
        if (*dmg != 0 || *e->m_pDamage != 0) {
            float k = (*e->m_pDamage - 0.2f) * 2;
            k = k < 0 ? 0 : (k > 1.0f ? 1.0f : k);
            float d = *dmg;
            k = d > k ? d : k;
            order = (1.0f - k) * order;
        }
        r->m_fRate += (order - r->m_fRate) * dt;
        ((float *)e->m_pRpmRatios)[i] = (float)fabs(r->m_fRate) / e->m_fEngRpm;
        double rel = ((float *)r->m_pOwner->m_pRpmRatios)[i];
        float use = (float)(r->m_pOwner->m_fEngPower / m_nRecs * rel * rel * rel);
        if (!r->m_bDeclutched && ((CSimAttached *)r->m_pProp)->target) {
            float rpm = r->m_fRate;
            r->m_fEffRate = rpm;
            if (rpm != 0) {
                float s = rpm >= 0 ? 1.0f : -0.9f;
                float v = (float)fabs(m_vBodyVel.v[2]);
                if (!(v > 0.1f))
                    v = 0.1f;
                use = (1.0f - *((CSimAttached *)r->m_pProp)->m_pBoundDamage) / v * s * use;
                if (m_fMaxForce != 0 && fabs(use) > m_fMaxForce)
                    use = (use < 0 ? -1.0f : (use > 0 ? 1.0f : 0.0f)) * m_fMaxForce;
                if (ship) {
                    float *w = ((sObject *)((CSimAttached *)r->m_pProp)->target)->world.t;
                    if ((float)((CSimSea *)&m_pGame->m_water)->Height(w[0], w[2]) < w[1])
                        use = 0;
                }
                m_fThrust += use;
            }
        } else
            r->m_fEffRate -= dt * r->m_fEffRate;
        float da = dt * r->m_fEffRate;
        if (!(da < 0.75f))
            da = 0.75f;
        r->m_fAngle += da;
        SimWrap(&r->m_fAngle, 0, 6.283185f);
    }
    m_vF[2] += m_fThrust;
}

// The ship's step: the hydro step, the engines (slot 42), the rudders, the light fading.
// (m_nLight: an extra light on the unit added to GetLight, e.g. from a flare or fire - its
// source is not in this file; it fades by 0.1 per second.)
// FUNCTION: SH3SIM 0x10008070
void unit_Ship::ComputeForces(float dt)
{
    obj_Hydro::ComputeForces(dt);
    UpdateEngines(dt);
    m_Rudders.Act(this, 0.17453292f, dt);
    if (*(float *)&m_nLight != 0) {
        float l = *(float *)&m_nLight - dt * 0.1f;
        if (!(l > 0))
            l = 0;
        *(float *)&m_nLight = l;
    }
}

// Message 0 is the rudder order: p1 a float angle (radians), clamped to +-40 deg; the rudders
// then turn towards it at 10 deg/s (ComputeForces: 0.17453292 rad/s).  SIMMSG_QUERYKIND answers the
// ship's second base (0xBEFC9973) and the SSimFound interface.
// FUNCTION: SH3SIM 0x100080e0
intptr_t unit_Ship::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == (int)0x9B191BF3) {
        if (p1 == 0xBEFC9973)
            return (intptr_t)(SSimArmament *)this;
        if (p1 == 0x4B911073)
            return (intptr_t)(SSimFound *)this;
    } else if (msg == 0) {
        float v = *(float *)&p1;
        m_Rudders.m_fAngle = v < -0.69813168f ? -0.69813168f : (v > 0.69813168f ? 0.69813168f : v);
        return 1;
    }
    return obj_Hydro::Message(msg, p1, p2);
}

// The ship's debug text: the turning circle (diameter, drift angle, period) while the rudder
// is over and the turn steady, the rudder, the drag and the speed, then the hull's lines.
// FUNCTION: SH3SIM 0x100081a0
void unit_Ship::DrawDebugText(sCamera *cam, int x, int y, char *buf)
{
    if (m_Rudders.m_fCurAngle != 0 && fabs(m_vBodyVel.v[2]) > 0.05f && m_vBodyAngVel.v[1] != 0 &&
        fabs(m_vBodyVel.v[2] / m_vBodyAngVel.v[1]) * 2 < 10000.0f) {
        float w = (float)fabs(m_vW[1]);
        sprintf(buf, "TCircle: %.1f m, %.1f deg, %.1f s", sqrt((double)(m_vV[0] * m_vV[0] + m_vV[2] * m_vV[2])) / w * 2,
                atan2(m_vBodyVel.v[0], m_vBodyVel.v[2]) * 57.295784f, 6.283185f / w);
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (m_Rudders.m_fCurAngle != 0) {
        sprintf(buf, "Rudders: %i deg", (int)(m_Rudders.m_fCurAngle * 57.295784f));
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    sprintf(buf, "DragZ: %.4f", (m_nRecs ? m_pRecs->m_pOwner->m_fDrag : m_Coef[0].m_fDragLong) / m_fMassKg);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Speed: %.1f kt (%.2f)", sqrt(m_vV[0] * m_vV[0] + m_vV[2] * m_vV[2]) * 1.94175f,
            m_nRecs ? m_pRecs->m_fOrder : 0.0f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    obj_Hydro::DrawDebugText(cam, x, y, buf);
}

// Wrap *v into [lo, hi) by whole periods, through the float mantissa (24 callers: the turrets, the
// submarine's planes).   // our name
// FUNCTION: SH3SIM 0x10008420
void SimWrap(float *v, float lo, float hi)
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimWrap").P(0, v, 4).F(1, lo).F(2, hi));
    if (*v < lo) {
        float r = hi - lo;
        float t = (hi - *v) / r + 8388608.0f;
        unsigned int n = *(unsigned int *)&t & 0x7FFFFF;
        *v += n * r;
    } else if (*v >= hi) {
        float r = hi - lo;
        float t = (*v - lo) / r + 8388608.0f;
        unsigned int n = *(unsigned int *)&t & 0x7FFFFF;
        *v -= n * r;
    }
}

// Move *v towards target by at most speed * dt; false when it is there (13 callers).   // our name
// FUNCTION: SH3SIM 0x100084c0
inline bool SimApproach(float *v, float target, float speed, float dt)
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimApproach").P(0, v, 4).F(1, target).F(2, speed).F(3, dt));
    float d = target - *v;
    if (d != 0) {
        speed *= dt;
        if (d < 0) {
            d = -d;
            *v -= speed < d ? speed : d;
        } else
            *v += speed < d ? speed : d;
        return true;
    }
    return false;
}
