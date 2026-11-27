// Ship.cpp - unit_Ship, the surface ship (FITTED file name; the runtime class name "unit_Ship" is
// attested).  TU 5 of the map in re/docs/sh3sim.md: 0x10006570-0x100086ff (its first functions
// are the net classes' inline members).  unit_Ship (Hydro.h) is the base of unit_Airplane and
// unit_Submarine.  Member names FITTED.
#include <stdio.h>
#include <math.h>
#include "Hydro.h"
#include "SimMath.h"
#include "SimParts.h"
#include "CPSim.h"
#include "../Stability/Stability.h"
static unit_ShipClass s_ShipClass;

// The inline members of CSimAttached and CSimRotLink (SimParts.h), emitted with this object, the first
// that uses them (the control surfaces' parts).  CSimAttached::IsKindOf was annotated in BoldsLauncher.cpp
// (gap2) while no Ship code used it.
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
sRuntimeInstance *unit_ShipClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
{
    return new unit_Ship(list, (sObject *)id0);
}

// FUNCTION: SH3SIM 0x10006800
unit_ShipClass::unit_ShipClass()
{
    ExportClass("unit_Ship", "Ship Render Controller.", (RuntimeCategory)1001,
        new CGroupProp("Propulsion", "Propulsion settings.", 0,
            new CListProp("Propellers", "Visual propeller objects.", (void *)0x320, (void *)0x324, 32,
                new CAllocStrProp("", "", (char **)0x10,0),
            new CCopyProp("max_speed", "float", "Ship's max speed [kt].", (void *)0x318, 4,
            new CCopyProp("max_force", "float", "Engine's max force [Tons].", (void *)0x32C, 4,
            new CCopyProp("eng_power", "float", "Engine's max power [bhp].", (void *)0x310, 4,
            new CCopyProp("eng_rpm", "float", "Engine's max turation [rpm].", (void *)0x314, 4,0))))),
        new CGroupProp("Rudders", "Rudders settings.", 0,
            new CArrayProp("Objects", "Visual rudder objects.", (void *)0x2D4, 2, 4,
                new CAllocStrProp("", "", 0,0),
            new CCopyProp("drag", "float", "Rudders' efficiency coeficient.", (void *)0x2E8, 4,
            new CCopyProp("prop_fact", "float", "Propulsion (propeller) influence factor.", (void *)0x2EC, 4,0))),0)));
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

unit_Ship::unit_Ship(sRuntimeInstance **list, sObject *owner) : obj_Hydro(list, owner)
{
    memset(&m_2D4, 0, sizeof(m_2D4));
    m_2D4.m_f14 = 0.03f;
    m_2D4.m_f18 = 0.05f;
    memset(&m_300, 0, sizeof(m_300));
    m_f17C = m_300.m_f10 = 2000.0f;
    m_300.m_f18 = 10.0f;
    m_300.m_f14 = 500.0f;
    m_pRecs = 0;
    m_nRecs = 0;
    m_n32C = 0;
    m_n328 = 0;
    m_f180 = 5.0f;
    m_b190 = true;
    m_n294 = 6;
    m_Coef[0].m_f0 = 0;
    m_Coef[0].m_f4 = 0;
    m_Coef[1].m_f0 = 0;
    m_Coef[1].m_f4 = 15.0f;
    m_n330[0] = 0;
    m_n330[1] = 0;
    m_n330[2] = 0;
    m_f33C = 2238000.0f;
    m_n340 = m_n344 = 0;
}

// FUNCTION: SH3SIM 0x10006ce0 ??_Gunit_Ship@@UAEPAXI@Z

unit_Ship::unit_Ship(unit_Ship &other) : obj_Hydro(other), m_2D4(other.m_2D4), m_300(other.m_300)
{
    m_nRecs = other.m_nRecs;
    unsigned int size = m_nRecs << 5;
    if (other.m_pRecs && size) {
        m_pRecs = (SShipRec *)EngAlloc(size, 0, 0);
        memcpy(m_pRecs, other.m_pRecs, size);
    } else
        m_pRecs = 0;
    for (int i = 0; i < m_nRecs; i++)
        m_pRecs[i].m_pOwner = &m_300;
    m_n328 = 0; STAB_DO(m_300.m_p8 = m_300.m_pC = 0)   // SIM-13: the copy must not share the engine's owned arrays
    m_n32C = other.m_n32C;
    m_n330[0] = 0;
    m_n330[1] = 0;
    m_n330[2] = 0;
    m_f33C = other.m_f33C;
    m_n340 = other.m_n340;
    m_n344 = other.m_n344;
}

// FUNCTION: SH3SIM 0x10006e30 ??1unit_Ship@@UAE@XZ
unit_Ship::~unit_Ship()
{
    if (m_pRoot == this) {
        for (int i = 0; i < 2; i++)
            if (m_2D4.m_pNames[i])
                EngFree(m_2D4.m_pNames[i]);
        for (int j = 0; j < m_nRecs; j++)
            if (m_pRecs[j].m_p10)
                EngFree(m_pRecs[j].m_p10);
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

// SimFindByName behind the original's inline null tests (FITTED name, as Cannon.cpp).
__forceinline sObject *SimFindNamed(sObject *obj, char *name)
{
    if (obj && name && *name)
        return SimFindByName(obj, name);
    return 0;
}

// A control surface (rudders, diveplanes, wings): its named visual objects become rotating parts
// (CSimRotLink, axes a and b, driven by the sine and cosine of the angle), one part on the unit
// when none is found; the surface's height, the angles and the drag scaled by the mass.  The
// slots hold the names before and the parts after (cast).   // FITTED
// FUNCTION: SH3SIM 0x10006f40
void SAirWing::Attach(unit_Ship *unit, int a, int b)
{
    int n;
    unsigned int i;
    for (n = i = 0; i < 2; i++) {                               // FITTED form: the original zeroes i first
        char *name = m_pObjects[i];
        m_pObjects[i] = 0;
        sObject *obj = SimFindNamed((sObject *)unit->target, name);
        if (obj)
            new CSimRotLink((sObject *)unit, (CSimAttached **)&m_pObjects[n++], obj, a, b, &m_f20[1], &m_f20[2]);
    }
    if (!n) {
        new CSimRotLink((sObject *)unit, (CSimAttached **)m_pObjects, 0, a, b, &m_f20[1], &m_f20[2]);
        m_f08[0] = m_f08[1] = m_f08[2] = 0;
    } else {
        m_f08[1] = m_f08[0] = 0;
        m_f08[2] = (((sObject *)((CSimRotLink *)m_pObjects[0])->target)->local.t[2] - unit->m_vCenter[2]) * 10.0f;
    }
    m_fAngle = m_f20[0] = m_f20[1] = 0;
    m_f20[2] = 1.0f;
    m_f08[3] *= unit->m_f17C;
}

// An engine: the settings to SI units (hp -> W, rpm -> rad/s, kt -> m/s), the drag coefficient at
// full power and speed, a value pointer per propeller.   // FITTED
// The coefficient C = P / ((v + 1) v^2) makes full power exactly balance the hull's front-rear
// drag at max_speed; unit_Ship::Init then uses it as the hull's FR drag coefficient.
// FUNCTION: SH3SIM 0x100070b0
void SShip300::Init(unit_Ship *ship)
{
    float power = m_f10 * 746.0f;
    m_f10 = power;
    m_f14 *= 0.10471975f;
    float speed = m_f18 * 0.51499933f;
    m_f18 = speed;
    if (power != 0 && speed != 0)
        *(float *)&m_n1C = power / SimDrag(speed, speed);
    if (ship->m_nRecs) {
        m_p8 = EngAlloc(ship->m_nRecs * 4, 0, 0);
        m_pC = EngAlloc(ship->m_nRecs * 4, 0, 0);
        for (int i = 0; i < ship->m_nRecs; i++) {
            ((int *)m_p8)[i] = 0;
            ((float **)m_pC)[i] = &g_fSimNullRef;
        }
    }
    m_n0 = (int)&g_fSim108;
    m_n4 = (int)&g_fSimNullRef;
}

// FUNCTION: SH3SIM 0x100071b0
float unit_Ship::GetLight(float *dir)
{
    return CSimUnit::GetLight(dir) + *(float *)&m_2B8.a;
}

// FUNCTION: SH3SIM 0x100071d0
float unit_Ship::GetWetArea(float *dir, float lo, float hi)
{
    float area = 0;
    if (target) {
        char *g = *(char **)((char *)target + 0x28);
        float top = (*(float *)(g + 0x80) - *(float *)(g + 0x74)) * 10.0f - m_Coef[1].m_f4;
        if (top > 0) {
            float bot = ((float *)&m_Frame)[10] - m_f180 + m_Coef[1].m_f4;
            float t = bot + top;
            float a = t < lo ? lo : (t > hi ? hi : t);
            float b = bot < lo ? lo : (bot > hi ? hi : bot);
            float h = a - b;
            if (h > 0) {
                float fx = (1.0f - (float)fabs(dir[0])) * *(float *)&m_n18C;
                float fy = (1.0f - (float)fabs(dir[1])) * h;
                float fz = (1.0f - (float)fabs(dir[2])) * *(float *)&m_n18C;
                area = (fz * 2.0f + fx) * fy;
            }
        }
    }
    return CSimUnit::GetWetArea(dir, lo, hi) + area;
}

// A propeller's turn rate as a fraction of its engine's maximum.   // FITTED helper: the original re-reads
// m_pRecs and the record's owner for the ratio (an inline taking the unit and the index), but tests the owner
// through the loop's strength-reduced pointer; written in the loop, cl hoists m_pRecs and clobbers ecx.
inline float ShipRpmRatio(unit_Ship *s, int i)
{
    return (float)fabs(*(float *)&s->m_pRecs[i].m_n14) / s->m_pRecs[i].m_pOwner->m_f14;
}

// The propellers' load: sum over the propellers of (|rpm| / max)^3 * power, over n * m_f33C, + 1e-6.
// This is the unit's noise: cmdr_AIFight::Detect multiplies it by the sensor kind's Sim.cfg
// "Noise factor" (AIFight.cpp).  CSimUnit::vf39 returns 1e-6 for units without engines.
// FUNCTION: SH3SIM 0x100072f0
float unit_Ship::vf39()
{
    float load = 0;
    int n = m_nRecs;
    if (n) {
        for (int i = 0; i < n; i++) {
            SShip300 *e = m_pRecs[i].m_pOwner;
            if (e) {
                float r = ShipRpmRatio(this, i);
                load += r * e->m_f10 * r * r;
            }
        }
        load /= n * m_f33C;
    }
    return load + 1e-6f;
}

// The bound value providers and their records (as Hydro.cpp, Submarine.cpp).   // FITTED
class CSimValueSrc : public sRefTarget
{
public:
    int   m_n28, m_n2C, m_n30, m_n34;
    char *m_p38;
    virtual int IsValid();                                                 // 11
};
class CSimValueObj
{
public:
    virtual void Slot0() = 0;
    virtual void Slot1() = 0;
    virtual void Slot2() = 0;
    virtual void Slot3() = 0;
    virtual void Slot4() = 0;
    virtual void Slot5() = 0;
    virtual void Slot6() = 0;
    virtual float *Value() = 0;             // 7
    int m_n04;                              // +0x04
    int m_nKind;                            // +0x08
};

// The first sub-object of obj of a class, else SimFindCtl's search (as Hydro.cpp's HydroFind).   // FITTED helper
__forceinline sRuntimeInstance *ShipFind(sObject *obj, unsigned int id)
{
    if (obj)
        for (sRuntimeInstance *c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    return SimFindCtl(obj, id, false);
}

// The first sub-object or controller of obj of a class, all three lists inline (as Submarine.cpp's
// SubFind).   // FITTED helper
__forceinline sRuntimeInstance *ShipFindAll(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// SimFindCtl's non-recursive search, inline (as Hedgehog.cpp).   // FITTED helper
__forceinline sRuntimeInstance *SimFindCtlHere(sObject *obj, unsigned int id)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = (sRuntimeInstance *)obj->_unk_0xa0; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    }
    return 0;
}

// The particle effect's controller (class 0x36BAFC7F, another module's; Funnel.cpp's smoke): slot
// 14 binds it to a value of the unit (here the propeller's shaft rate, scaled by the last float).   // FITTED view
struct CSimFxCtl
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13();
    virtual void Attach(void *unit, void *value, float, int, float, int);   // 14
};

// The ship's start: the two controllers it talks to (0x2FF3EF98 on the target, 0x37C60C06 of the
// game), the rudders, the engine, the propellers (each a part turning by its shaft angle, on the
// side of its x position, with the game's "@helix_bubbles" effect under it, not for airplanes),
// the engines' force per propeller, then the bindings of the engine's gauges to the game's values.
// Written in the twenty-third pass, enabled in the twenty-fourth (DIFF: 0x30 shorter than the original since
// SimPosIn has its convention; the original keeps `this` in a stack slot and the record pointer in ebp in the
// propeller loop, and aligns ShipFind's inlined loop).  Its .rdata (CSimRotAngle's vftable, "@helix_bubbles")
// fits since the sim24 literal fixes (sh3sim.md, "Twenty-fourth pass").
// FUNCTION: SH3SIM 0x10007450
int unit_Ship::Init()
{
    int r = obj_Hydro::Init();
    if (r)
        return r;
    m_2B8.a = 0;
    m_n340 = (int)SimFindCtl((sObject *)target, 0x2FF3EF98, false);
    m_n344 = (int)ShipFind((sObject *)m_pGame, 0x37C60C06);
    ((SAirWing *)&m_2D4)->Attach(this, 0, 2);                               // FITTED cast (the rudders are a control surface)
    ((SAirWing *)&m_2D4)->m_f08[1] = m_Coef[0].m_f4 * 0.5f - m_f180;
    m_300.Init(this);
    if (*(float *)&m_300.m_n1C != 0)
        m_Coef[1].m_f10 = m_Coef[0].m_f10 = *(float *)&m_300.m_n1C;
    sObject *bubbles;
    sObject *fx;
    if (!IsKindOf(0x393E3683) && (fx = *(sObject **)((char *)m_pGame + 0xB4)) != 0)   // not an airplane; the game's effects   // FITTED view
        bubbles = SimFindByName(fx, "@helix_bubbles");
    else
        bubbles = 0;
    for (int i = 0; i < m_nRecs; i++) {
        SShipRec *rec = &m_pRecs[i];
        char *name = (char *)rec->m_p10;
        sObject *obj = 0;
        rec->m_p10 = 0;
        if (target && name && *name)
            obj = SimFindByName((sObject *)target, name);
        float pos[3];
        SimPosIn(pos, obj, (sObject *)target, 0);
        int side = pos[0] > 0;
        new CSimRotAngle((sObject *)this, (CSimAttached **)&rec->m_p10, obj, side, 1 - side, (float *)&rec->m_n18);
        if (obj && bubbles) {
            sObject *b = (sObject *)bubbles->Clone();
            b->RecCloneSubHierarchy(bubbles);
            b->ChangeParent(obj, false);
            b->local.t[0] = 0;
            b->local.t[1] = 0;
            b->local.t[2] = 0;
            b->local.flag = true;
            b->UpdateMatrix(1);
            CSimFxCtl *c = (CSimFxCtl *)SimFindCtlHere(b, 0x36BAFC7F);
            if (c)
                c->Attach(this, &m_pRecs[i].m_n14, -1.0f, 1, -1.0f / m_300.m_f14, 1);
        }
        rec->m_n8 = rec->m_nC = rec->m_n14 = 0;
    }
    int n = m_nRecs;
    if (n)
        *(float *)&m_n32C = m_f17C * 9.81f / n * *(float *)&m_n32C;
    m_n328 = 0;
    sRuntimeInstance *gauges = ShipFindAll((sObject *)m_pGame, 0x346F3CD1);
    CSimValueSrc *src = (CSimValueSrc *)ShipFindAll((sObject *)target, 0x1D477B17);
    if (gauges && src) {
        for (int k = 0; k < src->IsValid(); k++) {
            char *q = src->m_p38 + k * 0x68;
            switch ((*(CSimValueObj **)(q + 0x10))->m_nKind) {
            case 0x05:
            case 0x45:
            case 0x4D:
            case 0x5D:
            case 0x61:
            case 0x65:
            case 0x9D:
            case 0xA2:
            case 0xBD: {
                m_300.m_n4 = (int)(q + 0x1C);
                unsigned int j = *(*(CSimValueObj **)(q + 0x10))->Value() > 0;
                if ((int)j >= m_nRecs || ((float **)m_300.m_pC)[j] != &g_fSimNullRef)
                    for (j = 0; (int)j < m_nRecs && ((float **)m_300.m_pC)[j] != &g_fSimNullRef; j++)
                        ;
                if ((int)j < m_nRecs)
                    ((float **)m_300.m_pC)[j] = (float *)(q + 0x14);
                break;
            }
            }
        }
    }
    return 0;
}

// A control surface's step: the angle towards the order at `speed`, then the water (or air, above
// the surface) force on it along its normal, from the velocity at its point, scaled by the parts'
// condition and limited to what stops the flow within dt; plus the propeller wash.   // FITTED
// FUNCTION: SH3SIM 0x10007a00
void SAirWing::Act(unit_Ship *unit, float speed, float dt)
{
    float *a = &m_f20[0];
    if (SimApproach(a, m_fAngle, speed, dt)) {
        m_f20[1] = (float)sin(*a);
        m_f20[2] = (float)cos(*a);
    }
    float k = 1.0f - *((CSimRotLink *)m_pObjects[0])->m_pA4;
    if (m_pObjects[1])
        k = (k + 1.0f - *((CSimRotLink *)m_pObjects[1])->m_pA4) * 0.5f;
    if (k != 0) {
        float *p = m_f08;
        float v[3];
        VectorialProduct(v, unit->m_v2AC.v, *(float (*)[3])p);
        v[0] += unit->m_v2A0.v[0];
        v[1] += unit->m_v2A0.v[1];
        v[2] += unit->m_v2A0.v[2];
        float n[3];
        n[2] = n[1] = n[0] = 0;
        n[((CSimRotLink *)m_pObjects[0])->m_nA] = m_f20[2];
        n[((CSimRotLink *)m_pObjects[0])->m_nB] = -m_f20[1];
        float c = m_f08[3];
        if (unit->m_Frame.r.m[1][2] * p[2] + unit->m_Frame.r.m[1][1] * p[1] +
            unit->m_Frame.r.m[1][0] * p[0] + unit->m_Frame.t[1] > 0)
            c *= 0.00123f;
        float vn = -(v[2] * n[2] + v[1] * n[1] + v[0] * n[0]);
        k *= ((vn < 0 ? -vn : vn) + 1) * vn * c + *(float *)&unit->m_n328 * m_f08[4] * m_f20[1];
        if (c > unit->m_f17C) {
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

// The game's sea at +0x2A8 of CGameSim: slot 17 the water height at (x, z) (as Submarine.cpp).   // FITTED
class CSimSea
{
public:
    virtual void S00() = 0; virtual void S01() = 0; virtual void S02() = 0; virtual void S03() = 0;
    virtual void S04() = 0; virtual void S05() = 0; virtual void S06() = 0; virtual void S07() = 0;
    virtual void S08() = 0; virtual void S09() = 0; virtual void S10() = 0; virtual void S11() = 0;
    virtual void S12() = 0; virtual void S13() = 0; virtual void S14() = 0; virtual void S15() = 0;
    virtual void S16() = 0;
    virtual float Height(float x, float z) = 0;                            // 17
};

// A propeller's order (-1: every propeller not declutched; the last error): the order clamped to
// [-1, 1], the turn rate at which the engine's power balances the drag at the order's speed;
// 1 for a bad index, 2 when the engine's value is zero (stopped).
// Target shaft rate = sign(v) x rpm_max x cbrt((|v| + 1) v^2 x C / P), v = order x max_speed
// (m/s), C the drag coefficient of SShip300::Init and P the power (W): the rate whose cubic
// power curve (vf39) delivers the drag power at that speed.
// FUNCTION: SH3SIM 0x10007c10
int unit_Ship::vf41(float order, int prop)
{
    if (prop >= -1 && prop < m_nRecs) {
        if (prop == -1) {
            int r = 0;
            for (int i = 0; i < m_nRecs; i++)
                if (!m_pRecs[i].m_b1C) {
                    int e = vf41(order, i);
                    if (e)
                        r = e;
                }
            return r;
        }
        SShipRec *rec = &m_pRecs[prop];
        float o = order < -1.0f ? -1.0f : (order > 1.0f ? 1.0f : order);
        *(float *)&rec->m_n0 = o;
        SShip300 *e = rec->m_pOwner;
#ifdef SH3SIM_CP     // stiebler.ship_speed_wind: slower in strong wind (CPSim.cpp)
        float v = g_cpSim ? (float)CPSimShipSpeed(o * e->m_f18) : o * e->m_f18;
#else
        float v = o * e->m_f18;
#endif
        float sg = v < 0 ? -1.0f : (v > 0 ? 1.0f : 0.0f);
        float a = v < 0 ? -v : v;
        *(float *)&rec->m_n8 = (float)pow((a + 1.0f) / e->m_f10 * *(float *)&e->m_n1C * v * v, 1.0f / 3) * e->m_f14 * sg;
        if (*(float *)e->m_n0 != 0)
            return 0;
        return 2;
    }
    return 1;
}

// The engines' step: per propeller the order (none with the engine stopped, less with damage), the
// turn rate towards it, its ratio, the power, and while the propeller is in place the thrust
// (limited by m_f32C, none for a ship's propeller out of the water), the shaft angle; the
// thrust into the force.
// Details: damage k = max(propeller damage, (engine damage - 0.2) x 2 clamped to 0..1) scales
// the order by (1 - k); the shaft rate follows the order with a first-order lag (rate += (order
// - rate) dt); power used = P / n x (rate / rpm_max)^3; thrust = power x (1 - part damage) /
// max(|forward speed|, 0.1 m/s), x -0.9 astern, capped by max_force; the thrust acts along the
// body's z axis (forward).
// FUNCTION: SH3SIM 0x10007d80
void unit_Ship::vf42(float dt)
{
    *(float *)&m_n328 = 0;
    bool ship = GetClassID() == SHIP_CLASSID;
    for (int i = 0; i < m_nRecs; i++) {
        SShipRec *r = &m_pRecs[i];
        SShip300 *e = r->m_pOwner;
        float order = *(float *)e->m_n0 != 0 ? *(float *)&r->m_n8 : 0;
        float *dmg = ((float **)e->m_pC)[i];
        if (*dmg != 0 || *(float *)e->m_n4 != 0) {
            float k = (*(float *)e->m_n4 - 0.2f) * 2;
            k = k < 0 ? 0 : (k > 1.0f ? 1.0f : k);
            float d = *dmg;
            k = d > k ? d : k;
            order = (1.0f - k) * order;
        }
        *(float *)&r->m_nC += (order - *(float *)&r->m_nC) * dt;
        ((float *)e->m_p8)[i] = (float)fabs(*(float *)&r->m_nC) / e->m_f14;
        double rel = ((float *)r->m_pOwner->m_p8)[i];
        float use = r->m_pOwner->m_f10 / m_nRecs * rel * rel * rel;
        if (!r->m_b1C && ((CSimAttached *)r->m_p10)->target) {
            float rpm = *(float *)&r->m_nC;
            *(float *)&r->m_n14 = rpm;
            if (rpm != 0) {
                float s = rpm >= 0 ? 1.0f : -0.9f;
                float v = (float)fabs(m_v2A0.v[2]);
                if (!(v > 0.1f))
                    v = 0.1f;
                use = (1.0f - *((CSimAttached *)r->m_p10)->m_pA4) / v * s * use;
                if (*(float *)&m_n32C != 0 && fabs(use) > *(float *)&m_n32C)
                    use = (use < 0 ? -1.0f : (use > 0 ? 1.0f : 0.0f)) * *(float *)&m_n32C;
                if (ship) {
                    float *w = ((sObject *)((CSimAttached *)r->m_p10)->target)->world.t;
                    if (((CSimSea *)((char *)m_pGame + 0x2A8))->Height(w[0], w[2]) < w[1])
                        use = 0;
                }
                *(float *)&m_n328 += use;
            }
        } else
            *(float *)&r->m_n14 -= dt * *(float *)&r->m_n14;
        float da = dt * *(float *)&r->m_n14;
        if (!(da < 0.75f))
            da = 0.75f;
        *(float *)&r->m_n18 += da;
        SimWrap((float *)&r->m_n18, 0, 6.283185f);
    }
    m_vF[2] += *(float *)&m_n328;
}

// The ship's step: the hydro step, the engines (slot 42), the rudders, the light fading.
// (m_2B8.a: an extra light on the unit added to GetLight, e.g. from a flare or fire - its
// source is not in this file; it fades by 0.1 per second.)
// FUNCTION: SH3SIM 0x10008070
void unit_Ship::vf35(float dt)
{
    obj_Hydro::vf35(dt);
    vf42(dt);
    ((SAirWing *)&m_2D4)->Act(this, 0.17453292f, dt);                     // FITTED cast (the rudders are a control surface)
    if (*(float *)&m_2B8.a != 0) {
        float l = *(float *)&m_2B8.a - dt * 0.1f;
        if (!(l > 0))
            l = 0;
        *(float *)&m_2B8.a = l;
    }
}

// Message 0 is the rudder order: p1 a float angle (radians), clamped to +-40 deg; the rudders
// then turn towards it at 10 deg/s (vf35: 0.17453292 rad/s).  SIMMSG_QUERYKIND answers the
// ship's second base (0xBEFC9973) and the SSimFound interface.
// FUNCTION: SH3SIM 0x100080e0
int unit_Ship::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == (int)0x9B191BF3) {
        if (p1 == 0xBEFC9973)
            return (int)(SShipBase2 *)this;
        if (p1 == 0x4B911073)
            return (int)(SSimFound *)this;
    } else if (msg == 0) {
        float v = *(float *)&p1;
        *(float *)&m_2D4.m_n1C[0] = v < -0.69813168f ? -0.69813168f : (v > 0.69813168f ? 0.69813168f : v);
        return 1;
    }
    return obj_Hydro::Message(msg, p1, p2);
}

// The ship's debug text: the turning circle (diameter, drift angle, period) while the rudder
// is over and the turn steady, the rudder, the drag and the speed, then the hull's lines.
// FUNCTION: SH3SIM 0x100081a0
void unit_Ship::vf40(sCamera *cam, int x, int y, char *buf)
{
    if (*(float *)&m_2D4.m_n1C[1] != 0 && fabs(m_v2A0.v[2]) > 0.05f && m_v2AC.v[1] != 0 &&
        fabs(m_v2A0.v[2] / m_v2AC.v[1]) * 2 < 10000.0f) {
        volatile float w = (float)fabs(m_vW[1]);   // (P8: a float in memory, divided twice as the original)
        sprintf(buf, "TCircle: %.1f m, %.1f deg, %.1f s", sqrt((double)(m_vV[0] * m_vV[0] + m_vV[2] * m_vV[2])) / w * 2,
                atan2(m_v2A0.v[0], m_v2A0.v[2]) * 57.295784f, 6.283185f / w);
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    if (*(float *)&m_2D4.m_n1C[1] != 0) {
        sprintf(buf, "Rudders: %i deg", (int)(*(float *)&m_2D4.m_n1C[1] * 57.295784f));
        cam->WriteText(x, y += 10, 0, buf, -1, -1);
    }
    sprintf(buf, "DragZ: %.4f", (m_nRecs ? *(float *)&m_pRecs->m_pOwner->m_n1C : m_Coef[0].m_f10) / m_f17C);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Speed: %.1f kt (%.2f)", sqrt(m_vV[0] * m_vV[0] + m_vV[2] * m_vV[2]) * 1.94175f,
            m_nRecs ? *(float *)&m_pRecs->m_n0 : 0.0f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    obj_Hydro::vf40(cam, x, y, buf);
}

// Wrap *v into [lo, hi) by whole periods, through the float mantissa (v in ecx in the original;
// 24 callers: the turrets, the submarine's planes).   // FITTED name
// FUNCTION: SH3SIM 0x10008420
void SimWrap(float *v, float lo, float hi)
{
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

// Move *v towards target by at most speed * dt; false when it is there (v in ecx in the original;
// 13 callers).   // FITTED name
// FITTED inline (never inlined): its callers get no register knowledge of it (codegen-recipes.md item 39).
// FUNCTION: SH3SIM 0x100084c0
inline bool SimApproach(float *v, float target, float speed, float dt)
{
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
