// Hydro.cpp - obj_Hydro, the floating unit base (our file name; the runtime class name
// "obj_Hydro" is attested).  TU 4 of the map in re/archive/docs/sh3sim.md: 0x10004750-0x1000656f.
// obj_Hydro (Hydro.h) is the base of unit_Ship, unit_Airplane and amun_Bold.  Member names are ours.
#include <stdio.h>
#include <math.h>
#include "Hydro.h"
#include "../Stability/Stability.h"
#include "../game/UnitInstance.h"   // CUnitInstance::m_unit
#include "../SH3Collisions/SH3ZonesProps.h"   // CZonesPropsData: the game's zone types (Zones.cfg)
STAB_SWITCH(FixSinglePointBuoyancy, 1)
#include "../Kernel/ArgLog.h"
#define SIMMSG_IID_TARGET       0x4B911073      // SIMMSG_QUERYKIND: the SSimFound interface

static obj_HydroClass s_HydroClass;

// The constructors (decorated names: both definitions read Class::Class).
// FUNCTION: SH3SIM 0x10004dd0 ??0obj_Hydro@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10004fb0 ??0obj_Hydro@@QAE@AAV0@@Z

// FUNCTION: SH3SIM 0x10004750
sRuntimeInstance *obj_Hydro::Clone()
{
    return new obj_Hydro(*this);
}

// FUNCTION: SH3SIM 0x10004780
unsigned int obj_Hydro::GetClassID()
{
    return HYDRO_CLASSID;
}

// FUNCTION: SH3SIM 0x10004790 obj_HydroClass::CreateInstance

// FUNCTION: SH3SIM 0x100047c0
obj_HydroClass::obj_HydroClass()
{
    ExportClass("obj_Hydro", "Hydro controller: controlls an object that can float", (RuntimeCategory)1001,
        new CGroupProp("Debug", "Debug display settings.", 0,
            new CCopyProp("params", "bool", "Display the object's parameters.", (void *)offsetof(obj_Hydro, m_bShowParams), 1,
            new CCopyProp("GC", "bool", "Display the object's gravity center.", (void *)offsetof(obj_Hydro, m_bShowGC), 1,
            new CCopyProp("SD", "bool", "Display the object's submerged draught.", (void *)offsetof(obj_Hydro, m_bShowDraught), 1,0))),
        new CCopyProp("mass", "float", "The object's mass [Tons]. If 0, then the object's surfaced displacement is taken.", (void *)offsetof(obj_Hydro, m_fMassKg), 4,
        new CCopyProp("gc_height", "float", "Gravity center height from the object's bottom [m]. If 0, then the half of geometric bounding box is taken.", (void *)offsetof(obj_Hydro, m_fGCHeight), 4,
        new CCopyProp("fr_ratio", "float", "Gravity center horizontal position [>0]. 1=FRONT, 0.5=MIDDLE, 0=REAR.", (void *)offsetof(obj_Hydro, m_fFrRatio), 4,
        new CCopyProp("put_on_water", "bool", "Put the hydro object on the water at the surfaced draught.", (void *)offsetof(obj_Hydro, m_bPutOnWater), 1,
        new CGroupProp("Surfaced", "The object's surfaced parameters.", 0,
            new CCopyProp("displacement", "float", "The object's displacement [Tons]. If 0 then the object's mass is taken.", (void *)offsetof(obj_Hydro, m_Coef), 4,
            new CCopyProp("draught", "float", "The object's draught [m]. If 0, then it is taken from the object's global position.", (void *)offsetof(obj_Hydro, m_Coef[0].m_fDraught), 4,
            new CGroupProp("drag", "The object's drag (water resistance) coefs [F=C*v^2].", 0,
                new CCopyProp("LR", "float", "The object's left-right drag coef.", (void *)offsetof(obj_Hydro, m_Coef[0].m_fDragSide), 4,
                new CCopyProp("UD", "float", "The object's up-down drag coef.", (void *)offsetof(obj_Hydro, m_Coef[0].m_fDragVert), 4,
                new CCopyProp("FR", "float", "The object's front-rear drag coef.", (void *)offsetof(obj_Hydro, m_Coef[0].m_fDragLong), 4,0))),0))),
        new CGroupProp("Submerged", "The object's submerged parameters.", 0,
            new CCopyProp("displacement", "float", "The object's displacement [Tons]. If 0 then it is automaticaly computed.", (void *)offsetof(obj_Hydro, m_Coef[1].m_fDisplacement), 4,
            new CCopyProp("draught", "float", "The object's draught [m]. If 0, then the geometric bounding box height is taken.", (void *)offsetof(obj_Hydro, m_Coef[1].m_fDraught), 4,
            new CGroupProp("drag", "The object's drag (water resistance) coefs [F=C*v^2].", 0,
                new CCopyProp("LR", "float", "The object's left-right drag coef.", (void *)offsetof(obj_Hydro, m_Coef[1].m_fDragSide), 4,
                new CCopyProp("UD", "float", "The object's up-down drag coef.", (void *)offsetof(obj_Hydro, m_Coef[1].m_fDragVert), 4,
                new CCopyProp("FR", "float", "The object's front-rear drag coef.", (void *)offsetof(obj_Hydro, m_Coef[1].m_fDragLong), 4,0))),0))),0))))))));
}
ENG_ASSERT_OFFSET(SHydroCoef, m_fDraught, 0x4);
ENG_ASSERT_OFFSET(SHydroCoef, m_fDragSide, 0x8);
ENG_ASSERT_OFFSET(SHydroCoef, m_fDragVert, 0xc);
ENG_ASSERT_OFFSET(SHydroCoef, m_fDragLong, 0x10);
ENG_ASSERT_OFFSET(SHydroCoef, m_fDisplacement, 0x0);
ENG_ASSERT_OFFSET(obj_Hydro, m_bShowParams, 0x178);
ENG_ASSERT_OFFSET(obj_Hydro, m_bShowGC, 0x179);
ENG_ASSERT_OFFSET(obj_Hydro, m_bShowDraught, 0x17a);
ENG_ASSERT_OFFSET(obj_Hydro, m_Coef, 0x194);
ENG_ASSERT_OFFSET(obj_Hydro, m_fMassKg, 0x17c);
ENG_ASSERT_OFFSET(obj_Hydro, m_fGCHeight, 0x180);
ENG_ASSERT_OFFSET(obj_Hydro, m_fFrRatio, 0x184);
ENG_ASSERT_OFFSET(obj_Hydro, m_bPutOnWater, 0x190);

obj_Hydro::obj_Hydro(sRuntimeInstance **list, sObject *owner) : CSimUnit(list, owner)
{
    m_bShowParams = m_bShowGC = m_bShowDraught = false;
    m_fMassKg = 0;
    m_fGCHeight = 0;
    m_bPutOnWater = false;
    m_nLengthBits = m_nBeamBits = 0;
    m_Coef[0].m_fDraught = 0;
    m_Coef[0].m_fDisplacement = 1000.0f;
    m_Coef[0].m_fDragSide = m_fFrRatio = 0.5f;
    m_Coef[0].m_fDragLong = 0.01f;
    m_Coef[0].m_fDragVert = 0.3f;
    m_Coef[1].m_fDisplacement = 0;
    m_Coef[1].m_fDraught = 0;
    m_Coef[1].m_fDragSide = 0.5f;
    m_Coef[1].m_fDragLong = 0.01f;
    m_Coef[1].m_fDragVert = 0.3f;
    memset(m_anPointsBits, 0, sizeof(m_anPointsBits));
    m_nWet = 0;
    m_pWet = 0;
    m_nPoints = 1;
}

// FUNCTION: SH3SIM 0x10004f50 ??_Gobj_Hydro@@UAEPAXI@Z

obj_Hydro::obj_Hydro(obj_Hydro &other) : CSimUnit(other), m_vBodyVel(other.m_vBodyVel), m_vBodyAngVel(other.m_vBodyAngVel)
{
    m_bShowParams = other.m_bShowParams;
    m_bShowGC = other.m_bShowGC;
    m_bShowDraught = other.m_bShowDraught;
    m_fMassKg = other.m_fMassKg;
    m_fGCHeight = other.m_fGCHeight;
    m_fFrRatio = other.m_fFrRatio;
    m_bPutOnWater = other.m_bPutOnWater;
    m_nLengthBits = other.m_nLengthBits;
    m_nBeamBits = other.m_nBeamBits;
    memcpy(m_Coef, other.m_Coef, sizeof(m_Coef));
    memcpy(m_anPointsBits, other.m_anPointsBits, sizeof(m_anPointsBits));
    m_nPoints = other.m_nPoints;
    m_nWet = other.m_nWet;
    unsigned int size = m_nWet * sizeof(SHydroWet);     // x64: 24-byte records (was * 20)
    if (other.m_pWet && size) {
        m_pWet = (SHydroWet *)EngAlloc(size, 0, 0);
        memcpy(m_pWet, other.m_pWet, size);
    } else
        m_pWet = 0;
}

// FUNCTION: SH3SIM 0x10005170
sRuntimeClass *obj_Hydro::GetRuntimeClass()
{
    return &s_HydroClass;
}

// FUNCTION: SH3SIM 0x10005180
void obj_Hydro::CreateNet()
{
    new CSimHydroNet(this);
}

// FUNCTION: SH3SIM 0x100051a0
intptr_t obj_Hydro::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == (int)SIMMSG_QUERYKIND && p1 == SIMMSG_IID_TARGET)
        return (intptr_t)(SSimFound *)this;
    return CSimUnit::Message(msg, p1, p2);
}

// The hydro points (m_Points: m_nPoints SHydroPoints) and the wetted parts (m_pWet: m_nWet SHydroWets).
// (the targets' bounding boxes: sObject::geometry->bboxMin / bboxMax)

#include "../SH3Collisions/SH3ZonesCtrl.h"   // CZonesCtrl, CZoneState, CZone (were the CSimValueSrc / CSimValueObj views)

// The first sub-object of obj of a class, else SimFindCtl's search.
inline sRuntimeInstance *HydroFind(sObject *obj, unsigned int id)
{
    if (obj)
        for (sRuntimeInstance *c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    return SimFindCtl(obj, id, false);
}

// v = (x, y, z), the arguments evaluated right to left (as SubTorpedoSys.cpp's SimSet3).
inline void HydroSet3(float *v, float x, float y, float z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

// A body point into the world: out = f.m * p + f.t (the target's local transform).
inline void HydroToWorld(float *out, Transform3D &f, float *p)
{
    out[2] = f.m[2][0] * p[0] + f.m[2][1] * p[1] + f.m[2][2] * p[2] + f.t[2];
    out[0] = f.m[0][0] * p[0] + f.m[0][1] * p[1] + f.m[0][2] * p[2] + f.t[0];
    out[1] = f.m[1][0] * p[0] + f.m[1][1] * p[1] + f.m[1][2] * p[2] + f.t[1];
}

// The same for ComputeForces's points in 1.4b's groupings: (m20 p0 + m22 p2) + m21 p1, (m01 p1 + m00 p0)
// + m02 p2, (m10 p0 + m12 p2) + m11 p1, each + t
inline void HydroToWorldPt(float *out, SSimFrame &f, float *p)
{
    float z = (f.r.m[2][0] * p[0] + f.r.m[2][2] * p[2]) + f.r.m[2][1] * p[1];
    float x = (f.r.m[0][1] * p[1] + f.r.m[0][0] * p[0]) + f.r.m[0][2] * p[2];
    float y = (f.r.m[1][0] * p[0] + f.r.m[1][2] * p[2]) + f.r.m[1][1] * p[1];
    out[2] = z + f.t[2];
    out[0] = x + f.t[0];
    out[1] = y + f.t[1];
}

// The floating unit's start: the game record, the gravity center and the start state from the
// target's box, the length and beam, the surfaced and submerged displacement and draught (tons
// into kg, a missing draught from the target's height), the box, the mass and drag, the hydro
// points (one, or pairs along the hull), the flooding parts bound to the gauges, the start speed
// of the game's record; then the unit joins the hydro list and goes to its target.
// Constants: 1016.047 kg per (long) ton; 0.51499933 m/s per knot (the game record's speed at
// float [31] is in knots).  With n > 1 hydro points they come in pairs spread along the hull
// (+-beam/4 off the centre line), weighted by fr_ratio so that the buoyancy balances at the
// gravity center.  The flooding parts come from a value source on the target (class
// 0x1D477B17) bound to the game's gauges (0x346F3CD1); exact roles of those classes unverified.
// FUNCTION: SH3SIM 0x100051e0
int obj_Hydro::Init()
{
    int r = CSimUnit::Init();
    if (r)
        return r;
    sObject *t = (sObject *)target;
    Find(t);
    if (m_fGCHeight == 0)
        m_fGCHeight = (t->geometry->bboxMax[1] - t->geometry->bboxMin[1]) * 5.0f;
    sGeometry *g = t->geometry;
    float z0 = g->bboxMin[2];
    HydroSet3(m_vCenter, (g->bboxMax[0] + g->bboxMin[0]) * 0.5f, m_fGCHeight * 0.1f + g->bboxMin[1],
              (g->bboxMax[2] - z0) * m_fFrRatio + z0);
    float p[3];
    HydroToWorld(p, t->local, m_vCenter);
    SimScale(p, p, 10.0f);
    CSimUnitBase::SetState(p, *(SSimMat3 *)t->local.m, true, true);
    m_fLength = (t->geometry->bboxMax[2] - t->geometry->bboxMin[2]) * 10.0f;
    m_fBeam = (t->geometry->bboxMax[0] - t->geometry->bboxMin[0]) * 10.0f;
    if (m_fLength <= 0 || m_fBeam <= 0)
        return 1;
    if (m_Coef[0].m_fDraught <= 0 && (m_Coef[0].m_fDraught = (t->geometry->bboxMin[1] + t->local.t[1]) * -10.0f) <= 0)
        m_Coef[0].m_fDraught = m_fGCHeight;
    if (m_Coef[0].m_fDisplacement <= 0)
        m_Coef[0].m_fDisplacement = m_fMassKg;
    float disp = m_Coef[0].m_fDisplacement * 1016.047f;
    m_Coef[0].m_fDisplacement = disp;
    if (disp < 0)
        return 1;
    if (m_Coef[1].m_fDraught <= 0)
        m_Coef[1].m_fDraught = (t->geometry->bboxMax[1] - t->geometry->bboxMin[1]) * 10.0f;
    if (m_Coef[0].m_fDraught >= m_Coef[1].m_fDraught)
        m_Coef[0].m_fDraught = m_Coef[1].m_fDraught * 0.5f;
    m_Coef[1].m_fDisplacement = m_Coef[1].m_fDisplacement <= 0 ? disp / m_Coef[0].m_fDraught * m_Coef[1].m_fDraught : m_Coef[1].m_fDisplacement * 1016.047f;
    g = t->geometry;
    float box[6];
    box[0] = g->bboxMin[0] * 10.0f;
    box[2] = g->bboxMin[2] * 10.0f;
    box[3] = g->bboxMax[0] * 10.0f;
    box[5] = g->bboxMax[2] * 10.0f;
    box[1] = -m_fGCHeight;
    box[4] = box[1] + m_Coef[1].m_fDraught;
    SetBox(box);
    float mass = m_fMassKg > 0 ? m_fMassKg * 1016.047f : m_Coef[0].m_fDisplacement;
    m_fMassKg = mass;
    m_fMass = 1.0f / mass;
    SimScale(&m_Coef[0].m_fDragSide, &m_Coef[0].m_fDragSide, mass);
    SimScale(&m_Coef[1].m_fDragSide, &m_Coef[1].m_fDragSide, m_fMassKg);
    if (m_bPutOnWater)
        m_Frame.t[1] = m_fGCHeight - m_Coef[0].m_fDraught;
    if (m_nPoints == 1) {
        // SIM-14 (B, FixSinglePointBuoyancy): the original leaves the point's submerged draught m_fDraught at 0 (the
        // memset), so ComputeForces jumps from the surfaced to the full submerged buoyancy; the fix sets it as the
        // n > 1 branch does, so buoyancy and drag blend between the two draughts.
        if (STAB_FIX(FixSinglePointBuoyancy))
            m_Points[0].m_fDraught = m_Coef[1].m_fDraught;
        m_Points[0].m_vPos[0] = 0;
        m_Points[0].m_vPos[2] = 0;
        m_Points[0].m_vPos[1] = m_Coef[1].m_fDraught * 0.5f - m_fGCHeight;
        m_Points[0].m_fShare = 1.0f;
    } else {
        m_nPoints &= 0xFE;
        float w = 1.0f / m_nPoints;
        for (int i = 0; i < m_nPoints; i++) {
            SHydroPoint *q = &m_Points[i];
            float f = 1.0f - (float)((i & 1) + i + 1) / ((m_nPoints - 2) / 2 + 2);
            q->m_fDraught = m_Coef[1].m_fDraught;
            q->m_vPos[0] = i == 0 || i == m_nPoints - 1 ? 0 : ((i & 1) ? -m_fBeam : m_fBeam) * 0.25f;
            q->m_vPos[1] = m_Coef[1].m_fDraught * 0.5f - m_fGCHeight;
            q->m_vPos[2] = (f < 0 ? m_fFrRatio : 1.0f - m_fFrRatio) * f * m_fLength;
            q->m_fShare = f > 0 ? w * m_fFrRatio * 2 : (f < 0 ? (1.0f - m_fFrRatio) * w * 2 : w);
        }
    }
    CZonesPropsData *gauges = (CZonesPropsData *)HydroFind((sObject *)m_pGame, ZONESPROPS_CLASSID);
    CZonesCtrl *src = (CZonesCtrl *)HydroFind((sObject *)target, ZONES_CLASSID);
    if (gauges && src) {
        m_nWet = 0;
        int k;
        for (k = 0; k < src->GetZoneCount(); k++)
            if (gauges->m_pProps->m_pTypes[src->m_pStates[k].m_pZone->m_nType].m_fFlotability != 0)
                m_nWet++;
        if (m_nWet)
            m_pWet = (SHydroWet *)EngAlloc(m_nWet * sizeof(SHydroWet), 0, 0);
        int j = 0;
        for (k = 0; k < src->GetZoneCount(); k++) {
            CZoneState *q = &src->m_pStates[k];
            CZoneType *gg = &gauges->m_pProps->m_pTypes[q->m_pZone->m_nType];
            if (gg->m_fFlotability != 0) {
                SHydroWet *e = &m_pWet[j++];
                float *v = q->m_pZone->GetCenter();
                e->m_vPos[0] = v[0] - m_vCenter[0];
                e->m_vPos[1] = v[1] - m_vCenter[1];
                e->m_vPos[2] = v[2] - m_vCenter[2];
                e->m_vPos[0] *= 10.0f;
                e->m_vPos[1] *= 10.0f;
                e->m_vPos[2] *= 10.0f;
                e->m_pLevel = &q->m_fFlood;
                e->m_fShare = gg->m_fFlotability * 0.01f;
            }
        }
    }
    sRuntimeInstance *f = ((sObject *)target)->subObjects->FindByID(0xA667529F, 0x7C5C6CFF, 0);
    if (f && (m_p = ((CUnitInstance *)f)->m_unit) != 0) {
        m_Link.Set((sRefTarget *)f);
        m_vP[1] = m_vP[0] = 0;
        m_vP[2] = m_p->m_fSpeed * m_fMassKg * 0.51499933f;
        SimMul(m_vP, m_Frame.r, m_vP);
        SimScale(m_vV, m_vP, m_fMass);
    }
    m_List.m_nMember = (intptr_t)this;
    m_List.Link((sAutoList **)&s_p44980);
    ToTarget(false);
    return 0;
}

// The unit's step: the rigid body, then the game's record of it (m_p: its world position, FromScene
// inlined, and its heading in degrees); a master unit sunk below 500 m is destroyed.
// (Heading = 180 deg - atan2(R[0][2], -R[2][2]), i.e. compass degrees from the body's forward axis.)
// FUNCTION: SH3SIM 0x10005a50
#if defined(SH3MOD_DLL)
extern CUnit *g_modStepUnit;     // SimUnit.cpp: the record whose body integrates now (SH3F_UNIT_STEP)
#define SH3MOD_STEP_UNIT(u) g_modStepUnit = (u);
#else
#define SH3MOD_STEP_UNIT(u)
#endif
void obj_Hydro::Update(float dt)
{
    SH3MOD_STEP_UNIT(m_p) CSimUnit::Update(dt); SH3MOD_STEP_UNIT(0)
    if (m_p) {
        FromScene(m_p, m_Frame.t);
        m_p->m_fHeading = (float)((3.1415925f - (x87float)(float)atan2(m_Frame.r.m[0][2], -m_Frame.r.m[2][2])) * 57.295784f);
    }
    if (m_bMaster && m_Frame.t[1] < -500.0f)
        Destroy(true);
}

// The hydrodynamics: the velocities in the body frame, the gravity, the flooded parts' weight
// (and the mass with it), then per hydro point the water height over it: in the water the drag
// (blended from the surfaced to the submerged coefficients by the immersion, limited to what
// stops the point within dt) and the buoyancy at the immersed half; in the air the air drag.
// Per point (share s = m_fShare, immersion h = water height over the point's keel):
//   h <= surfaced draught: displacement = surfaced disp. x h / draught, drag blended from the
//                          air value (0.00123 x C, the air/water density ratio) to the surfaced C;
//   h <  point height m_fDraught: both blended from surfaced to submerged;
//   else: fully submerged values.
//   drag  F = -(|v| + 1) C s v per body axis, v the point's velocity relative to the moving
//         wave surface, clamped so it cannot reverse the motion within dt;
//   buoyancy = displacement x s x 9.81 (N) along the world up axis, applied half-way up the
//         immersed part.
// Gravity is mass x 9.81; a flooded part adds (submerged - surfaced displacement) x level x share.
// FUNCTION: SH3SIM 0x10005b00
void obj_Hydro::ComputeForces(float dt)
{
    VectorInverseRotate(m_vBodyVel.v, m_Frame.r.m, m_vV);
    VectorInverseRotate(m_vBodyAngVel.v, m_Frame.r.m, m_vW);
    float F[3], v[3], c3[3];                                                // shared by the steps
    float g = m_fMassKg * -9.81f;
    m_vF[0] += g * m_Frame.r.m[1][0];
    m_vF[1] += g * m_Frame.r.m[1][1];
    m_vF[2] += g * m_Frame.r.m[1][2];
    float mass = m_fMassKg;
    for (int i = 0; i < m_nWet; i++) {
        SHydroWet *e = &m_pWet[i];
        float *lvl = e->m_pLevel;
        if (*lvl != 0) {
            float w = (m_Coef[1].m_fDisplacement - m_Coef[0].m_fDisplacement) * *lvl * e->m_fShare;
            float gw = w * -9.81f;
            F[0] = gw * m_Frame.r.m[1][0];
            F[1] = gw * m_Frame.r.m[1][1];
            F[2] = gw * m_Frame.r.m[1][2];
            AddForce(F, e->m_vPos);
            mass += w;
        }
    }
    SHydroPoint *q = m_Points, *end = q + m_nPoints;
    m_fMass = 1.0f / mass;
    for (; q != end; q++) {
        HydroToWorldPt(v, m_Frame, q->m_vPos);
        float d = m_Coef[1].m_fDraught * 0.5f - v[1];
        float wv = -d;
        float h = s_pSimMan->WaveHeight(v[0], v[2], &wv) + d;
        if (h > 0) {
            float *c = c3;
            float disp;
            if (h <= m_Coef[0].m_fDraught) {
                float k = h / m_Coef[0].m_fDraught;
                float a0 = m_Coef[0].m_fDragSide * 0.00123f;
                float a1 = m_Coef[0].m_fDragVert * 0.00123f;
                c3[2] = m_Coef[0].m_fDragLong * 0.00123f;
                c3[0] = (m_Coef[0].m_fDragSide - a0) * k + a0;
                c3[1] = (m_Coef[0].m_fDragVert - a1) * k + a1;
                c3[2] = (m_Coef[0].m_fDragLong - c3[2]) * k + c3[2];
                disp = k * m_Coef[0].m_fDisplacement;
            } else if (h < q->m_fDraught) {
                float k = (h - m_Coef[0].m_fDraught) / (q->m_fDraught - m_Coef[0].m_fDraught);
                c3[0] = (m_Coef[1].m_fDragSide - m_Coef[0].m_fDragSide) * k + m_Coef[0].m_fDragSide;
                c3[1] = (m_Coef[1].m_fDragVert - m_Coef[0].m_fDragVert) * k + m_Coef[0].m_fDragVert;
                c3[2] = (m_Coef[1].m_fDragLong - m_Coef[0].m_fDragLong) * k + m_Coef[0].m_fDragLong;
                disp = (m_Coef[1].m_fDisplacement - m_Coef[0].m_fDisplacement) * k + m_Coef[0].m_fDisplacement;
            } else {
                disp = m_Coef[1].m_fDisplacement;
                c = &m_Coef[1].m_fDragSide;
            }
            VectorialProduct(v, m_vBodyAngVel.v, q->m_vPos);
            v[0] += m_vBodyVel.v[0];
            v[1] += m_vBodyVel.v[1];
            v[2] += m_vBodyVel.v[2];
            v[0] = wv * m_Frame.r.m[1][0] + v[0];
            v[1] = wv * m_Frame.r.m[1][1] + v[1];
            v[2] = wv * m_Frame.r.m[1][2] + v[2];
            float m;
            // (the products in 1.4b's order)
            F[0] = -(((((v[0] < 0 ? -v[0] : v[0]) + 1.0f) * q->m_fShare) * c[0]) * v[0]);
            m = v[0] * m_fMassKg;
            if (fabs(m * q->m_fShare) < fabs(F[0] * dt))
                F[0] = ((-1.0f / dt) * m) * q->m_fShare;
            F[1] = -(((((v[1] < 0 ? -v[1] : v[1]) + 1.0f) * c[1]) * q->m_fShare) * v[1]);
            m = v[1] * m_fMassKg;
            if (fabs(m * q->m_fShare) < fabs(F[1] * dt))
                F[1] = ((-1.0f / dt) * m) * q->m_fShare;
            F[2] = -(((((v[2] < 0 ? -v[2] : v[2]) + 1.0f) * c[2]) * q->m_fShare) * v[2]);
            float m2 = v[2] * m_fMassKg;
            if (fabs(m2 * q->m_fShare) < fabs(dt * F[2]))
                F[2] = ((-1.0f / dt) * m2) * q->m_fShare;
            float b = disp * q->m_fShare * 9.81f;
            F[0] = b * m_Frame.r.m[1][0] + F[0];
            F[1] = b * m_Frame.r.m[1][1] + F[1];
            F[2] = b * m_Frame.r.m[1][2] + F[2];
            float s = ((h < q->m_fDraught ? h : q->m_fDraught) - m_Coef[1].m_fDraught) * 0.5f;
            v[0] = s * m_Frame.r.m[1][0] + q->m_vPos[0];
            v[1] = s * m_Frame.r.m[1][1] + q->m_vPos[1];
            v[2] = s * m_Frame.r.m[1][2] + q->m_vPos[2];
            AddForce(F, v);
        } else {
            VectorialProduct(v, m_vBodyAngVel.v, q->m_vPos);
            v[0] += m_vBodyVel.v[0];
            v[1] += m_vBodyVel.v[1];
            v[2] += m_vBodyVel.v[2];
            F[0] = (((((v[0] < 0 ? -v[0] : v[0]) + 1.0f) * m_Coef[1].m_fDragSide) * q->m_fShare) * v[0]) * -0.00123f;
            F[1] = (((((v[1] < 0 ? -v[1] : v[1]) + 1.0f) * m_Coef[1].m_fDragVert) * q->m_fShare) * v[1]) * -0.00123f;
            F[2] = (((((v[2] < 0 ? -v[2] : v[2]) + 1.0f) * m_Coef[1].m_fDragLong) * q->m_fShare) * v[2]) * -0.00123f;
            AddForce(F, q->m_vPos);
        }
    }
}

// Tells the game record's owner (Message HYDRO_CLASSID, p1 0 = destroyed) before removal.
// FUNCTION: SH3SIM 0x10006160
void obj_Hydro::Destroy(bool detach)
{
    if (m_p && SimUnitCmdr(m_p))
        SimUnitCmdr(m_p)->Message(HYDRO_CLASSID, 0, 0);
    CSimUnit::Destroy(detach);
}

// The unit breaks up: each of the n objects becomes a floating unit of its own (hidden, with
// four hydro points, the drag scaled to this unit's mass, the displacement to its length's
// share), moving on with this unit's momentum share; then the game record is told.
// (Presumably the break-up of a sinking ship into its damage pieces; the pieces are new obj_Hydro controllers
// replicated to the other machines through m_pNet.  0.0009842064 = 1 / 1016.047, kg back to
// tons, since the piece's Init converts again.)
// FUNCTION: SH3SIM 0x100061a0
void obj_Hydro::BreakUp(sObject **parts, int n)
{
    sObject *t = (sObject *)target;
    if (t) {
        for (int i = 0; i < n; i++) {
            sObject *part = parts[i];
            if (m_pNet)
                m_pNet->Send(part, 0, 0x2DD7AA04);
            SimSetVisibleIf(part, 0, false);
            float r = (part->geometry->bboxMax[2] - part->geometry->bboxMin[2]) / (t->geometry->bboxMax[2] - t->geometry->bboxMin[2]);
            sRuntimeInstance **list = GetRuntimeClass()->category == 1001 ? (sRuntimeInstance **)&part->renderControllers
                                                                           : (sRuntimeInstance **)&part->controllers;
            obj_Hydro *h = new obj_Hydro(list, (sObject *)m_pGame);
            h->Assign(part, 0, 0);
            h->Reset();
            if (m_pNet)
                m_pNet->Send(h, 1, 0);
            h->m_nPoints = 4;
            h->m_fFrRatio = 0.5f;
            h->m_fGCHeight = m_fGCHeight;
            SHydroCoef *c = h->m_Coef;
            memcpy(c, m_Coef, sizeof(m_Coef));
            SimScale(&c[0].m_fDragSide, &c[0].m_fDragSide, m_fMass);
            c[0].m_fDragLong = c[0].m_fDragVert * 0.25f;
            c[0].m_fDisplacement = r * c[0].m_fDisplacement * 0.0009842064f;
            SimScale(&h->m_Coef[1].m_fDragSide, &h->m_Coef[1].m_fDragSide, m_fMass);
            h->m_Coef[1].m_fDragLong = h->m_Coef[1].m_fDragVert * 0.25f;
            h->m_Coef[1].m_fDisplacement = r * h->m_Coef[1].m_fDisplacement * 0.0009842064f;
            h->Init();
            h->m_bStarted = true;
            h->m_vP[0] = r * m_vP[0];
            h->m_vP[1] = r * m_vP[1];
            h->m_vP[2] = r * m_vP[2];
        }
        if (m_p && SimUnitCmdr(m_p))
            SimUnitCmdr(m_p)->Message(HYDRO_CLASSID, 1, 0);
    }
}

// The debug text of a floating unit: its depth and position under the caller's lines, over a
// dark bar (slot 40; unit_Ship, unit_Submarine and unit_Airplane extend it).
// FUNCTION: SH3SIM 0x100063c0
void obj_Hydro::DrawDebugText(sCamera *cam, int x, int y, char *buf)
{
    sprintf(buf, "Depth: %.1f m", m_fGCHeight - m_Frame.t[1]);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "XZ: (%.1f, %.1f) m", m_Frame.t[0], m_Frame.t[2]);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    static sMaterial s_Back(0x10101080, 0, 0, 0, 0, 0, 0, 0);
    cam->BeginDrawPrimitive(&s_Back, 4, false);
    float fy = (float)y;
    cam->DrawBitmap(10, fy + 15, 160, fy, cam->zNear * 1.001f, 1, 1, 1, 1, 0, 0, 1, 1);
    cam->EndDrawPrimitive();
}

// out = m * v: an out-of-line SimMul (SimUnit.h) for the weapons (DCRack, KGun).   // our name
// FUNCTION: SH3SIM 0x10006520
void SimMulM3(float *out, SSimMat3 &m, float *v)
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimMulM3").P(1, &m, 36).P(2, v, 12));
    SimMul(out, m, v);
}
