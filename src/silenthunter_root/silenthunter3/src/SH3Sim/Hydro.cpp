// Hydro.cpp - obj_Hydro, the floating unit base (our file name; the runtime class name
// "obj_Hydro" is attested).  TU 4 of the map in re/docs/sh3sim.md: 0x10004750-0x1000656f.
// obj_Hydro (Hydro.h) is the base of unit_Ship, unit_Airplane and amun_Bold.  Member names are ours.
#include <stdio.h>
#include <math.h>
#include "Hydro.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixSinglePointBuoyancy, 1)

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
            new CCopyProp("params", "bool", "Display the object's parameters.", (void *)0x178, 1,
            new CCopyProp("GC", "bool", "Display the object's gravity center.", (void *)0x179, 1,
            new CCopyProp("SD", "bool", "Display the object's submerged draught.", (void *)0x17A, 1,0))),
        new CCopyProp("mass", "float", "The object's mass [Tons]. If 0, then the object's surfaced displacement is taken.", (void *)offsetof(obj_Hydro, m_f17C), 4,
        new CCopyProp("gc_height", "float", "Gravity center height from the object's bottom [m]. If 0, then the half of geometric bounding box is taken.", (void *)offsetof(obj_Hydro, m_f180), 4,
        new CCopyProp("fr_ratio", "float", "Gravity center horizontal position [>0]. 1=FRONT, 0.5=MIDDLE, 0=REAR.", (void *)offsetof(obj_Hydro, m_f184), 4,
        new CCopyProp("put_on_water", "bool", "Put the hydro object on the water at the surfaced draught.", (void *)offsetof(obj_Hydro, m_b190), 1,
        new CGroupProp("Surfaced", "The object's surfaced parameters.", 0,
            new CCopyProp("displacement", "float", "The object's displacement [Tons]. If 0 then the object's mass is taken.", (void *)0x194, 4,
            new CCopyProp("draught", "float", "The object's draught [m]. If 0, then it is taken from the object's global position.", (void *)0x198, 4,
            new CGroupProp("drag", "The object's drag (water resistance) coefs [F=C*v^2].", 0,
                new CCopyProp("LR", "float", "The object's left-right drag coef.", (void *)0x19C, 4,
                new CCopyProp("UD", "float", "The object's up-down drag coef.", (void *)0x1A0, 4,
                new CCopyProp("FR", "float", "The object's front-rear drag coef.", (void *)0x1A4, 4,0))),0))),
        new CGroupProp("Submerged", "The object's submerged parameters.", 0,
            new CCopyProp("displacement", "float", "The object's displacement [Tons]. If 0 then it is automaticaly computed.", (void *)0x1A8, 4,
            new CCopyProp("draught", "float", "The object's draught [m]. If 0, then the geometric bounding box height is taken.", (void *)0x1AC, 4,
            new CGroupProp("drag", "The object's drag (water resistance) coefs [F=C*v^2].", 0,
                new CCopyProp("LR", "float", "The object's left-right drag coef.", (void *)0x1B0, 4,
                new CCopyProp("UD", "float", "The object's up-down drag coef.", (void *)0x1B4, 4,
                new CCopyProp("FR", "float", "The object's front-rear drag coef.", (void *)0x1B8, 4,0))),0))),0))))))));
}
ENG_ASSERT_OFFSET(obj_Hydro, m_f17C, 0x17c);
ENG_ASSERT_OFFSET(obj_Hydro, m_f180, 0x180);
ENG_ASSERT_OFFSET(obj_Hydro, m_f184, 0x184);
ENG_ASSERT_OFFSET(obj_Hydro, m_b190, 0x190);

obj_Hydro::obj_Hydro(sRuntimeInstance **list, sObject *owner) : CSimUnit(list, owner)
{
    m_b178 = m_b179 = m_b17A = false;
    m_f17C = 0;
    m_f180 = 0;
    m_b190 = false;
    m_n188 = m_n18C = 0;
    m_Coef[0].m_f4 = 0;
    m_Coef[0].m_f0 = 1000.0f;
    m_Coef[0].m_f8 = m_f184 = 0.5f;
    m_Coef[0].m_f10 = 0.01f;
    m_Coef[0].m_fC = 0.3f;
    m_Coef[1].m_f0 = 0;
    m_Coef[1].m_f4 = 0;
    m_Coef[1].m_f8 = 0.5f;
    m_Coef[1].m_f10 = 0.01f;
    m_Coef[1].m_fC = 0.3f;
    memset(m_n1CC, 0, sizeof(m_n1CC));
    m_n29C = 0;
    m_p298 = 0;
    m_n294 = 1;
}

// FUNCTION: SH3SIM 0x10004f50 ??_Gobj_Hydro@@UAEPAXI@Z

obj_Hydro::obj_Hydro(obj_Hydro &other) : CSimUnit(other), m_v2A0(other.m_v2A0), m_v2AC(other.m_v2AC)
{
    m_b178 = other.m_b178;
    m_b179 = other.m_b179;
    m_b17A = other.m_b17A;
    m_f17C = other.m_f17C;
    m_f180 = other.m_f180;
    m_f184 = other.m_f184;
    m_b190 = other.m_b190;
    m_n188 = other.m_n188;
    m_n18C = other.m_n18C;
    memcpy(m_Coef, other.m_Coef, sizeof(m_Coef));
    memcpy(m_n1CC, other.m_n1CC, sizeof(m_n1CC));
    m_n294 = other.m_n294;
    m_n29C = other.m_n29C;
    unsigned int size = m_n29C * 20;
    if (other.m_p298 && size) {
        m_p298 = (char *)EngAlloc(size, 0, 0);
        memcpy(m_p298, other.m_p298, size);
    } else
        m_p298 = 0;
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
int obj_Hydro::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == (int)SIMMSG_QUERYKIND && p1 == SIMMSG_IID_TARGET)
        return (int)(SSimFound *)this;
    return CSimUnit::Message(msg, p1, p2);
}

// The hydro points (m_n1CC: m_n294 records of 5 floats: the submerged draught at the point, the
// point in the body frame, its share of the displacement) and the wetted parts (m_p298: m_n29C
// records of 20 bytes: the part's point, its share, the bound flood level).   // our views
#define HYD_PT(i) ((float *)m_n1CC + (i) * 5)
#define HYD_LEN (*(float *)&m_n188)             // length (z size)
#define HYD_BEAM (*(float *)&m_n18C)            // beam (x size)
// (the targets' bounding boxes: sObject::geometry->bboxMin / bboxMax)

// The bound value providers (as Submarine.cpp).   // FITTED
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

// The first sub-object of obj of a class, else SimFindCtl's search.   // FITTED helper
__forceinline sRuntimeInstance *HydroFind(sObject *obj, unsigned int id)
{
    if (obj)
        for (sRuntimeInstance *c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
    return SimFindCtl(obj, id, false);
}

// v = (x, y, z), the arguments evaluated right to left (as SubTorpedoSys.cpp's SimSet3).   // FITTED helper
inline void HydroSet3(float *v, float x, float y, float z)
{
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

// A body point into the world: out = f.r * p + f.t.   // FITTED helper (the original reaches the frame
// through one address: the target's local transform, the unit's frame)
inline void HydroToWorld(float *out, SSimFrame &f, float *p)
{
    out[2] = f.r.m[2][0] * p[0] + f.r.m[2][1] * p[1] + f.r.m[2][2] * p[2] + f.t[2];
    out[0] = f.r.m[0][0] * p[0] + f.r.m[0][1] * p[1] + f.r.m[0][2] * p[2] + f.t[0];
    out[1] = f.r.m[1][0] * p[0] + f.r.m[1][1] * p[1] + f.r.m[1][2] * p[2] + f.t[1];
}

// The same for vf35's points with the original's groupings there: (m20 p0 + m22 p2) + m21 p1, (m01 p1 + m00 p0)
// + m02 p2, (m10 p0 + m12 p2) + m11 p1, each + t (P8)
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
    if (m_f180 == 0)
        m_f180 = (t->geometry->bboxMax[1] - t->geometry->bboxMin[1]) * 5.0f;
    char *g = *(char **)((char *)t + 0x28);
    float z0 = *(float *)(g + 0x78);                // FITTED local (the original loads it once)
    HydroSet3(m_vCenter, (*(float *)(g + 0x7C) + *(float *)(g + 0x70)) * 0.5f, m_f180 * 0.1f + *(float *)(g + 0x74),
              (*(float *)(g + 0x84) - z0) * m_f184 + z0);
    float p[3];
    HydroToWorld(p, *(SSimFrame *)&t->local, m_vCenter);                  // FITTED cast (Transform3D's layout)
    SimScale(p, p, 10.0f);
    CSimUnitBase::SetState(p, *(SSimMat3 *)t->local.m, true, true);
    HYD_LEN = (t->geometry->bboxMax[2] - t->geometry->bboxMin[2]) * 10.0f;
    HYD_BEAM = (t->geometry->bboxMax[0] - t->geometry->bboxMin[0]) * 10.0f;
    if (HYD_LEN <= 0 || HYD_BEAM <= 0)
        return 1;
    if (m_Coef[0].m_f4 <= 0 && (m_Coef[0].m_f4 = (t->geometry->bboxMin[1] + t->local.t[1]) * -10.0f) <= 0)
        m_Coef[0].m_f4 = m_f180;
    if (m_Coef[0].m_f0 <= 0)
        m_Coef[0].m_f0 = m_f17C;
    float disp = m_Coef[0].m_f0 * 1016.047f;
    m_Coef[0].m_f0 = disp;
    if (disp < 0)
        return 1;
    if (m_Coef[1].m_f4 <= 0)
        m_Coef[1].m_f4 = (t->geometry->bboxMax[1] - t->geometry->bboxMin[1]) * 10.0f;
    if (m_Coef[0].m_f4 >= m_Coef[1].m_f4)
        m_Coef[0].m_f4 = m_Coef[1].m_f4 * 0.5f;
    m_Coef[1].m_f0 = m_Coef[1].m_f0 <= 0 ? disp / m_Coef[0].m_f4 * m_Coef[1].m_f4 : m_Coef[1].m_f0 * 1016.047f;   // FITTED operand order (cl reorders the product)
    g = *(char **)((char *)t + 0x28);
    float box[6];
    box[0] = *(float *)(g + 0x70) * 10.0f;
    box[2] = *(float *)(g + 0x78) * 10.0f;
    box[3] = *(float *)(g + 0x7C) * 10.0f;
    box[5] = *(float *)(g + 0x84) * 10.0f;
    box[1] = -m_f180;
    box[4] = box[1] + m_Coef[1].m_f4;
    SetBox(box);
    float mass = m_f17C > 0 ? m_f17C * 1016.047f : m_Coef[0].m_f0;
    m_f17C = mass;
    m_fMass = 1.0f / mass;
    SimScale(&m_Coef[0].m_f8, &m_Coef[0].m_f8, mass);
    SimScale(&m_Coef[1].m_f8, &m_Coef[1].m_f8, m_f17C);
    if (m_b190)
        m_Frame.t[1] = m_f180 - m_Coef[0].m_f4;
    if (m_n294 == 1) {
        // SIM-14 (B, FixSinglePointBuoyancy): the original leaves the point's submerged draught q[0] at 0 (the
        // memset), so vf35 jumps from the surfaced to the full submerged buoyancy; the fix sets it as the
        // n > 1 branch does, so buoyancy and drag blend between the two draughts.
        if (STAB_FIX(FixSinglePointBuoyancy))
            HYD_PT(0)[0] = m_Coef[1].m_f4;
        HYD_PT(0)[1] = 0;
        HYD_PT(0)[3] = 0;
        HYD_PT(0)[2] = m_Coef[1].m_f4 * 0.5f - m_f180;
        HYD_PT(0)[4] = 1.0f;
    } else {
        m_n294 &= 0xFE;
        float w = 1.0f / m_n294;
        for (int i = 0; i < m_n294; i++) {
            float *q = HYD_PT(i);
            float f = 1.0f - (float)((i & 1) + i + 1) / ((m_n294 - 2) / 2 + 2);
            q[0] = m_Coef[1].m_f4;
            q[1] = i == 0 || i == m_n294 - 1 ? 0 : ((i & 1) ? -HYD_BEAM : HYD_BEAM) * 0.25f;
            q[2] = m_Coef[1].m_f4 * 0.5f - m_f180;
            q[3] = (f < 0 ? m_f184 : 1.0f - m_f184) * f * HYD_LEN;
            q[4] = f > 0 ? w * m_f184 * 2 : (f < 0 ? (1.0f - m_f184) * w * 2 : w);
        }
    }
    sRuntimeInstance *gauges = HydroFind((sObject *)m_pGame, 0x346F3CD1);
    CSimValueSrc *src = (CSimValueSrc *)HydroFind((sObject *)target, 0x1D477B17);
    if (gauges && src) {
        m_n29C = 0;
        int k;
        for (k = 0; k < src->IsValid(); k++)
            if (*(float *)(*(char **)(*(char **)((char *)gauges + 0x1C) + 0x30) +
                           (*(CSimValueObj **)(src->m_p38 + k * 0x68 + 0x10))->m_nKind * 0x44 + 8) != 0)
                m_n29C++;
        if (m_n29C)
            m_p298 = (char *)EngAlloc(m_n29C * 20, 0, 0);
        int j = 0;
        for (k = 0; k < src->IsValid(); k++) {
            char *q = src->m_p38 + k * 0x68;
            char *gg = *(char **)(*(char **)((char *)gauges + 0x1C) + 0x30) + (*(CSimValueObj **)(q + 0x10))->m_nKind * 0x44;
            if (*(float *)(gg + 8) != 0) {
                float *e = (float *)(m_p298 + j);
                j += 20;
                float *v = (*(CSimValueObj **)(q + 0x10))->Value();
                e[0] = v[0] - m_vCenter[0];
                e[1] = v[1] - m_vCenter[1];
                e[2] = v[2] - m_vCenter[2];
                e[0] *= 10.0f;
                e[1] *= 10.0f;
                e[2] *= 10.0f;
                *(char **)(e + 4) = q + 0x1C;
                e[3] = *(float *)(gg + 8) * 0.01f;
            }
        }
    }
    sRuntimeInstance *f = ((sObject *)target)->subObjects->FindByID(0xA667529F, 0x7C5C6CFF, 0);
    if (f && (m_p = *(void **)((char *)f + 0x28)) != 0) {
        m_Link.Set((sRefTarget *)f);
        m_vP[1] = m_vP[0] = 0;
        m_vP[2] = ((float *)m_p)[31] * m_f17C * 0.51499933f;
        SimMul(m_vP, m_Frame.r, m_vP);
        SimScale(m_vV, m_vP, m_fMass);
    }
    m_List.m_nC = (int)this;
    m_List.Link((sAutoList **)&s_p44980);
    ToTarget(false);
    return 0;
}

// The unit's step: the rigid body, then the game's record of it (m_p: its world position, FromScene
// inlined, and its heading in degrees); a master unit sunk below 500 m is destroyed.
// (Heading = 180 deg - atan2(R[0][2], -R[2][2]), i.e. compass degrees from the body's forward axis.)
// FUNCTION: SH3SIM 0x10005a50
void obj_Hydro::Update(float dt)
{
    CSimUnit::Update(dt);
    if (m_p) {
        FromScene((SSimPos *)m_p, m_Frame.t);
        ((float *)m_p)[30] = (3.1415925f - (float)atan2(m_Frame.r.m[0][2], -m_Frame.r.m[2][2])) * 57.295784f;
    }
    if (m_bMaster && m_Frame.t[1] < -500.0f)
        Destroy(true);
}

// The hydrodynamics: the velocities in the body frame, the gravity, the flooded parts' weight
// (and the mass with it), then per hydro point the water height over it: in the water the drag
// (blended from the surfaced to the submerged coefficients by the immersion, limited to what
// stops the point within dt) and the buoyancy at the immersed half; in the air the air drag.
// Per point (share s = q[4], immersion h = water height over the point's keel):
//   h <= surfaced draught: displacement = surfaced disp. x h / draught, drag blended from the
//                          air value (0.00123 x C, the air/water density ratio) to the surfaced C;
//   h <  point height q[0]: both blended from surfaced to submerged;
//   else: fully submerged values.
//   drag  F = -(|v| + 1) C s v per body axis, v the point's velocity relative to the moving
//         wave surface, clamped so it cannot reverse the motion within dt;
//   buoyancy = displacement x s x 9.81 (N) along the world up axis, applied half-way up the
//         immersed part.
// Gravity is mass x 9.81; a flooded part adds (submerged - surfaced displacement) x level x share.
// FUNCTION: SH3SIM 0x10005b00
void obj_Hydro::vf35(float dt)
{
    VectorInverseRotate(m_v2A0.v, m_Frame.r.m, m_vV);
    VectorInverseRotate(m_v2AC.v, m_Frame.r.m, m_vW);
    float F[3], v[3], c3[3];                                                // FITTED: shared by the steps (the original's frame)
    float g = m_f17C * -9.81f;
    m_vF[0] += g * m_Frame.r.m[1][0];
    m_vF[1] += g * m_Frame.r.m[1][1];
    m_vF[2] += g * m_Frame.r.m[1][2];
    float mass = m_f17C;
    for (int i = 0; i < m_n29C; i++) {
        float *e = (float *)(m_p298 + i * 20);
        float *lvl = *(float **)(e + 4);
        if (*lvl != 0) {
            float w = (m_Coef[1].m_f0 - m_Coef[0].m_f0) * *lvl * e[3];
            float gw = w * -9.81f;
            F[0] = gw * m_Frame.r.m[1][0];
            F[1] = gw * m_Frame.r.m[1][1];
            F[2] = gw * m_Frame.r.m[1][2];
            AddForce(F, e);
            mass += w;
        }
    }
    float *q = HYD_PT(0), *end = q + m_n294 * 5;
    m_fMass = 1.0f / mass;
    for (; q != end; q += 5) {
        HydroToWorldPt(v, m_Frame, q + 1);
        float d = m_Coef[1].m_f4 * 0.5f - v[1];
        float wv = -d;
        float h = s_pSimMan->WaveHeight(v[0], v[2], &wv) + d;
        if (h > 0) {
            float *c = c3;
            float disp;
            if (h <= m_Coef[0].m_f4) {
                float k = h / m_Coef[0].m_f4;
                float a0 = m_Coef[0].m_f8 * 0.00123f;
                float a1 = m_Coef[0].m_fC * 0.00123f;
                c3[2] = m_Coef[0].m_f10 * 0.00123f;
                c3[0] = (m_Coef[0].m_f8 - a0) * k + a0;
                c3[1] = (m_Coef[0].m_fC - a1) * k + a1;
                c3[2] = (m_Coef[0].m_f10 - c3[2]) * k + c3[2];
                disp = k * m_Coef[0].m_f0;
            } else if (h < q[0]) {
                float k = (h - m_Coef[0].m_f4) / (q[0] - m_Coef[0].m_f4);
                c3[0] = (m_Coef[1].m_f8 - m_Coef[0].m_f8) * k + m_Coef[0].m_f8;
                c3[1] = (m_Coef[1].m_fC - m_Coef[0].m_fC) * k + m_Coef[0].m_fC;
                c3[2] = (m_Coef[1].m_f10 - m_Coef[0].m_f10) * k + m_Coef[0].m_f10;
                disp = (m_Coef[1].m_f0 - m_Coef[0].m_f0) * k + m_Coef[0].m_f0;
            } else {
                disp = m_Coef[1].m_f0;
                c = &m_Coef[1].m_f8;
            }
            VectorialProduct(v, m_v2AC.v, *(float (*)[3])(q + 1));
            v[0] += m_v2A0.v[0];
            v[1] += m_v2A0.v[1];
            v[2] += m_v2A0.v[2];
            v[0] = wv * m_Frame.r.m[1][0] + v[0];
            v[1] = wv * m_Frame.r.m[1][1] + v[1];
            v[2] = wv * m_Frame.r.m[1][2] + v[2];
            float m;
            // (P8: the products in the original's order, LTCG reorders unparenthesised chains; F[2]'s m is a
            // float memory variable in the original: volatile)
            F[0] = -(((((v[0] < 0 ? -v[0] : v[0]) + 1.0f) * q[4]) * c[0]) * v[0]);
            m = v[0] * m_f17C;
            if (fabs(m * q[4]) < fabs(F[0] * dt))
                F[0] = ((-1.0f / dt) * m) * q[4];
            F[1] = -(((((v[1] < 0 ? -v[1] : v[1]) + 1.0f) * c[1]) * q[4]) * v[1]);
            m = v[1] * m_f17C;
            if (fabs(m * q[4]) < fabs(F[1] * dt))
                F[1] = ((-1.0f / dt) * m) * q[4];
            F[2] = -(((((v[2] < 0 ? -v[2] : v[2]) + 1.0f) * c[2]) * q[4]) * v[2]);
            volatile float m2 = v[2] * m_f17C;
            if (fabs(m2 * q[4]) < fabs(dt * F[2]))
                F[2] = ((-1.0f / dt) * m2) * q[4];
            float b = disp * q[4] * 9.81f;
            F[0] = b * m_Frame.r.m[1][0] + F[0];
            F[1] = b * m_Frame.r.m[1][1] + F[1];
            F[2] = b * m_Frame.r.m[1][2] + F[2];
            float s = ((h < q[0] ? h : q[0]) - m_Coef[1].m_f4) * 0.5f;
            v[0] = s * m_Frame.r.m[1][0] + q[1];
            v[1] = s * m_Frame.r.m[1][1] + q[2];
            v[2] = s * m_Frame.r.m[1][2] + q[3];
            AddForce(F, v);
        } else {
            VectorialProduct(v, m_v2AC.v, *(float (*)[3])(q + 1));
            v[0] += m_v2A0.v[0];
            v[1] += m_v2A0.v[1];
            v[2] += m_v2A0.v[2];
            F[0] = (((((v[0] < 0 ? -v[0] : v[0]) + 1.0f) * m_Coef[1].m_f8) * q[4]) * v[0]) * -0.00123f;
            F[1] = (((((v[1] < 0 ? -v[1] : v[1]) + 1.0f) * m_Coef[1].m_fC) * q[4]) * v[1]) * -0.00123f;
            F[2] = (((((v[2] < 0 ? -v[2] : v[2]) + 1.0f) * m_Coef[1].m_f10) * q[4]) * v[2]) * -0.00123f;
            AddForce(F, q + 1);
        }
    }
}

// Tells the game record's owner (Message HYDRO_CLASSID, p1 0 = destroyed) before removal.
// FUNCTION: SH3SIM 0x10006160
void obj_Hydro::Destroy(bool detach)
{
    if (m_p && ((sRefTarget **)m_p)[1])
        ((sRefTarget **)m_p)[1]->Message(HYDRO_CLASSID, 0, 0);
    CSimUnit::Destroy(detach);
}

// The unit breaks up: each of the n objects becomes a floating unit of its own (hidden, with
// four hydro points, the drag scaled to this unit's mass, the displacement to its length's
// share), moving on with this unit's momentum share; then the game record is told.
// (Presumably the break-up of a sinking ship into its damage pieces; the pieces are new obj_Hydro controllers
// replicated to the other machines through m_pNet.  0.0009842064 = 1 / 1016.047, kg back to
// tons, since the piece's Init converts again.)
// FUNCTION: SH3SIM 0x100061a0
void obj_Hydro::vf32(int a, int n)
{
    sObject *t = (sObject *)target;
    if (t) {
        sObject **parts = (sObject **)a;                                    // FITTED cast (the slot is declared (int, int))
        for (int i = 0; i < n; i++) {
            sObject *part = parts[i];
            if (m_pNet)
                m_pNet->Send(part, 0, 0x2DD7AA04);
            SimSetVisibleIf(part, 0, false);
            float r = (part->geometry->bboxMax[2] - part->geometry->bboxMin[2]) / (t->geometry->bboxMax[2] - t->geometry->bboxMin[2]);
            sRuntimeInstance **list = GetRuntimeClass()->category == 1001 ? (sRuntimeInstance **)&part->_unk_0xa0
                                                                           : (sRuntimeInstance **)&part->controllers;
            obj_Hydro *h = new obj_Hydro(list, (sObject *)m_pGame);
            h->Assign(part, 0, 0);
            h->Reset();
            if (m_pNet)
                m_pNet->Send(h, 1, 0);
            h->m_n294 = 4;
            h->m_f184 = 0.5f;
            h->m_f180 = m_f180;
            SHydroCoef *c = h->m_Coef;
            memcpy(c, m_Coef, sizeof(m_Coef));
            SimScale(&c[0].m_f8, &c[0].m_f8, m_fMass);
            c[0].m_f10 = c[0].m_fC * 0.25f;
            c[0].m_f0 = r * c[0].m_f0 * 0.0009842064f;
            SimScale(&h->m_Coef[1].m_f8, &h->m_Coef[1].m_f8, m_fMass);
            h->m_Coef[1].m_f10 = h->m_Coef[1].m_fC * 0.25f;
            h->m_Coef[1].m_f0 = r * h->m_Coef[1].m_f0 * 0.0009842064f;
            h->Init();
            h->m_bStarted = true;
            h->m_vP[0] = r * m_vP[0];
            h->m_vP[1] = r * m_vP[1];
            h->m_vP[2] = r * m_vP[2];
        }
        if (m_p && ((sRefTarget **)m_p)[1])
            ((sRefTarget **)m_p)[1]->Message(HYDRO_CLASSID, 1, 0);
    }
}

// The debug text of a floating unit: its depth and position under the caller's lines, over a
// dark bar (slot 40; unit_Ship, unit_Submarine and unit_Airplane extend it).
// FUNCTION: SH3SIM 0x100063c0
void obj_Hydro::vf40(sCamera *cam, int x, int y, char *buf)
{
    sprintf(buf, "Depth: %.1f m", m_f180 - m_Frame.t[1]);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "XZ: (%.1f, %.1f) m", m_Frame.t[0], m_Frame.t[2]);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    static sMaterial s_Back(0x10101080, 0, 0, 0, 0, 0, 0, 0);
    cam->BeginDrawPrimitive(&s_Back, 4, false);
    float fy = (float)y;
    cam->DrawBitmap(10, fy + 15, 160, fy, cam->zNear * 1.001f, 1, 1, 1, 1, 0, 0, 1, 1);
    cam->EndDrawPrimitive();
}

// out = m * v: an out-of-line SimMul (SimUnit.h) for the weapons (DCRack, KGun; out edx, m ecx,
// v eax in the original).   // our name
// FUNCTION: SH3SIM 0x10006520
void SimMulM3(float *out, SSimMat3 &m, float *v)
{
    SimMul(out, m, v);
}
