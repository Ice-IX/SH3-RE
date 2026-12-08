// Airplane.cpp - unit_Airplane, the airplane unit (FITTED file name; the runtime class name
// "unit_Airplane", its description and the property names are attested).  TU 2 of the map in
// re/docs/sh3sim.md: 0x10002c70-0x1000441f.  It is the first object that uses the units' net
// classes and the unit IsKindOf chains, so their inline members are emitted here
// (0x10002cf0-0x100030ff), as are the property classes' ??_G and CSimNetVal's members.
// Member names are FITTED.
#include <stdio.h>
#include <math.h>
#include "Hydro.h"
#include "../Stability/Stability.h"
#define AIRPLANE_CLASSID        0x393E3683

// An airplane flown by the same rigid-body/hydro model as the ships: the hull's drag terms are
// reused with air-density coefficients, the wings are control surfaces (SAirWing) giving lift,
// and a simple autopilot (vf35) steers towards a point.  It floats like a hydro unit when it
// comes down on the water.
class unit_Airplane : public unit_Ship
{
public:
    float    m_fDrag;                       // +0x348  "drag": wings' efficiency coefficient
    SAirWing m_Wings[3];                    // +0x34C  left, right, back
    int      m_n3D0;                        // +0x3D0
    int     *m_p3D4;                        // +0x3D4  an outside record whose +8 is cleared when this airplane dies (unknown owner)
    int      m_n3D8;                        // +0x3D8  (float) ordered speed (m/s); 0 = autopilot off
    float    m_f3DC;                        // +0x3DC  minimum height to keep (m)
    float    m_v3E0[3];                     // +0x3E0  the autopilot's target point (world metres)

    unit_Airplane(sRuntimeInstance **list, sObject *owner) : unit_Ship(list, owner)
    {
        m_n294 = 4;
        m_b190 = false;
        m_fDrag = 1.0f;
        memset(m_Wings, 0, sizeof(m_Wings));
        m_n3D0 = 0;
        m_p3D4 = 0;
        m_n3D8 = 0;
        m_f3DC = 10.0f;
        m_v3E0[0] = m_v3E0[1] = m_v3E0[2] = 0;
    }
    unit_Airplane(unit_Airplane &other) : unit_Ship(other)
    {
        m_fDrag = other.m_fDrag;
        memcpy(m_Wings, other.m_Wings, sizeof(m_Wings));
        m_n3D0 = 0;
        m_p3D4 = 0;
        m_n3D8 = other.m_n3D8;
        m_f3DC = other.m_f3DC;
        m_v3E0[0] = other.m_v3E0[0];
        m_v3E0[1] = other.m_v3E0[1];
        m_v3E0[2] = other.m_v3E0[2];
    }
    virtual ~unit_Airplane()
    {
        if (m_pRoot == this) {
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 2; j++)
                    if (m_Wings[i].m_pObjects[j])
                        EngFree(m_Wings[i].m_pObjects[j]);
        }
        if (m_p3D4)
            m_p3D4[2] = 0;
    }
    virtual unsigned int GetClassID() { return AIRPLANE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIRPLANE_CLASSID || unit_Ship::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new unit_Airplane(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Init();
    virtual void CreateNet();
    virtual void vf35(float);
    virtual void vf40(sCamera *cam, int x, int y, char *buf);
};

class unit_AirplaneClass : public unit_ShipClass
{
public:
    unit_AirplaneClass()
    {
        ExportClass("unit_Airplane", "unit_Airplane controller.", (RuntimeCategory)1001,
            new CGroupProp("Wings", "Wings settings.", 0,
                new CCopyProp("drag", "float", "Wings' efficiency coeficient.", (void *)0x348, 4,
                new CArrayProp("Left", "Visual front left wing objects.", (void *)0x34C, 2, 4,
                    new CAllocStrProp("", "", 0, 0),
                new CArrayProp("Right", "Visual front right wing objects.", (void *)0x378, 2, 4,
                    new CAllocStrProp("", "", 0, 0),
                new CArrayProp("Back", "Visual back wing objects.", (void *)0x3A4, 2, 4,
                    new CAllocStrProp("", "", 0, 0), 0)))), 0));
    }
    virtual unsigned int GetClassID() { return AIRPLANE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new unit_Airplane(list, (sObject *)id0);
    }
};

static unit_AirplaneClass s_AirplaneClass;

// The net classes' inline members (SimUnitNet.h).
// FUNCTION: SH3SIM 0x10002cf0 CSimUnitNet::GetClassID
// FUNCTION: SH3SIM 0x10002d00 CSimUnitNet::IsKindOf
// FUNCTION: SH3SIM 0x10002d30 ??0CSimHydroNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x10002de0 CSimHydroNet::GetClassID
// FUNCTION: SH3SIM 0x10002df0 CSimHydroNet::IsKindOf
// FUNCTION: SH3SIM 0x10002e30 ??_GCSimHydroNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10002ea0 ??0CSimAirplaneNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x10002f20 CSimAirplaneNet::GetClassID
// FUNCTION: SH3SIM 0x10002f30 CSimAirplaneNet::IsKindOf
// FUNCTION: SH3SIM 0x10002f70 ??_GCSimAirplaneNet@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10002f90 ??1CSimAirplaneNet@@UAE@XZ
// FUNCTION: SH3SIM 0x100041f0 ??_ECSimHydroNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004200 ??_ECSimHydroNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004210 ??_ECSimHydroNet@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004220 ??_ECSimUnitNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004230 ??_ECSimUnitNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004240 ??_ECSimUnitNet@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004250 ??_ECSimAirplaneNet@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004260 ??_ECSimAirplaneNet@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x10004270 ??_ECSimAirplaneNet@@WHM@AEPAXI@Z
// The units' IsKindOf chains (SimUnit.h, Hydro.h) and this TU's class members.
// FUNCTION: SH3SIM 0x10003000 CSimUnitBase::IsKindOf
// FUNCTION: SH3SIM 0x10003040 CSimUnit::IsKindOf
// FUNCTION: SH3SIM 0x10003080 obj_Hydro::IsKindOf
// FUNCTION: SH3SIM 0x100030d0 unit_Ship::IsKindOf
// FUNCTION: SH3SIM 0x10003120 unit_Airplane::IsKindOf
// FUNCTION: SH3SIM 0x10003170 unit_Airplane::Clone
// FUNCTION: SH3SIM 0x100031a0 unit_Airplane::GetClassID
// FUNCTION: SH3SIM 0x100031b0 unit_AirplaneClass::CreateInstance
// FUNCTION: SH3SIM 0x100031e0 ??0unit_AirplaneClass@@QAE@XZ
// FUNCTION: SH3SIM 0x10003400 ??_Gunit_AirplaneClass@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10003420 ??0unit_Airplane@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10003490 ??_Gunit_Airplane@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100034b0 ??0unit_Airplane@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x10003540 ??1unit_Airplane@@UAE@XZ
// Property classes (property.h client view: local vftables whose ??_G call the imported dtor).
// FUNCTION: SH3SIM 0x10004280 ??_GCAllocStrProp@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100042a0 ??_GCCopyProp@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100042c0 ??_GCArrayProp@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100042e0 ??_GCGroupProp@@UAEPAXI@Z
// CSimNetVal / CSimNetPos (SimMessages.h) and the unit bases' empty slots (SimUnit.h).
// FUNCTION: SH3SIM 0x10004380 CSimNetPos::GetClassID
// FUNCTION: SH3SIM 0x10004390 CSimNetPos::IsKindOf
// FUNCTION: SH3SIM 0x100043b0 CSimNetVal::IsKindOf
// FUNCTION: SH3SIM 0x100043d0 CSimNetVal::vf2
// FUNCTION: SH3SIM 0x100043e0 ??_GCSimNetVal@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10004400 CSimNetVal::GetClassID
// CSimUnit::vf39 (0x10004410, in this object's range) is emitted in CostalDefense.obj by our link: annotated there

// FUNCTION: SH3SIM 0x100035c0
sRuntimeClass *unit_Airplane::GetRuntimeClass()
{
    return &s_AirplaneClass;
}

// FUNCTION: SH3SIM 0x100035d0
void unit_Airplane::CreateNet()
{
    new CSimAirplaneNet(this);
}

// A geometry's box (min +0x70, max +0x7C; as Funnel.cpp).   // FITTED view
struct SSimGeomBox
{
    char  _0[0x70];
    float vMin[3];                          // +0x70
    float vMax[3];                          // +0x7C
};

// The first controller of obj of a class (the a0 list, then the controllers), inline (as Ship.cpp).   // FITTED helper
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

// The airplane's start: the target's box widened (x, z) by its children's boxes, the centre of
// lift kept in [0.177, 0.657] of the length, the ship's start, the controller 0x39D3571B, the
// drag coefficients from the engine's force at a 5 degree climb at full speed (the vertical ones
// x10 and x30), the wings' efficiency for lift = weight at that speed, the wings (left, right,
// back) and the rudder placed along the body, their parts and the propellers' stopped (the
// airplane turns them itself), the autopilot off.
// (813.00812 = 1 / 0.00123: obj_Hydro scales "in air" drag by the air/water density ratio
// 0.00123, so the coefficients are pre-divided to give the intended drag in air.)
// FUNCTION: SH3SIM 0x10003600
int unit_Airplane::Init()
{
    sObject *t = (sObject *)target;
    for (sObject *c = t->child; c; c = c->sibling)
        if (c->geometry) {
            int k = 0;                                              // FITTED form: a do-while (cl unrolls a for loop of 2)
            do {
                float *p = ((SSimGeomBox *)c->geometry)->vMin + k * 3;
                float z = ((c->local.m[2][1] * p[1] + p[2] * c->local.m[2][2]) + c->local.m[2][0] * p[0]) + c->local.t[2];
                float x = ((c->local.m[0][0] * p[0] + c->local.m[0][1] * p[1]) + c->local.m[0][2] * p[2]) + c->local.t[0];
                SSimGeomBox *g = (SSimGeomBox *)t->geometry;
                if (x < g->vMin[0])
                    g->vMin[0] = x;
                else if (x > g->vMax[0])
                    g->vMax[0] = x;
                g = (SSimGeomBox *)t->geometry;
                if (z < g->vMin[2])
                    g->vMin[2] = z;
                else if (z > g->vMax[2])
                    g->vMax[2] = z;
            } while (++k < 2);
        }
    m_f184 = SimClamp(m_f184, 0.17666666f, 0.65666670f);
    int r = unit_Ship::Init();
    if (r)
        return r;
    m_n340 = (int)SimFindCtlHere((sObject *)target, 0x39D3571B);
    float tn = (float)tan(0.08726646f);
    float v = m_300.m_f18;
    float cd = (*(float *)&m_300.m_n1C - tn * m_f17C * 9.81f / (((v < 0 ? -v : v) + 1.0f) * v)) * 813.00812f;
    m_Coef[1].m_f10 = cd;
    m_Coef[0].m_f10 = cd * 0.1f;
    m_Coef[0].m_fC = m_Coef[0].m_f10 * 10.0f;
    m_Coef[0].m_f8 = m_Coef[0].m_fC * 3.0f;
    m_Coef[1].m_fC = m_Coef[1].m_f10 * 10.0f;
    m_Coef[1].m_f8 = m_Coef[1].m_fC * 3.0f;
    float l = (float)sin(0.08726646f) * m_300.m_f18;
    m_fDrag = 9.81f / (((l < 0 ? -l : l) + 1.0f) * (float)cos(0.08726646f) * l * 0.00123f);
    int i;
    for (i = 0; i < 3; i++) {
        m_Wings[i].m_f08[3] = m_fDrag;
        m_Wings[i].Attach(this, 1, 2);
    }
    SAirWing *rudder = (SAirWing *)&m_2D4;                                 // FITTED cast (the rudders are a control surface)
    float w = *(float *)&m_n188 * 0.6f;
    rudder->m_f08[0] = 0;
    m_Wings[2].m_f08[0] = 0;
    m_Wings[1].m_f08[0] = w;
    m_Wings[0].m_f08[0] = -w;
    m_Wings[0].m_f08[2] = m_Wings[1].m_f08[2] = (0.66666669f - m_f184) * *(float *)&m_n188;
    m_Wings[2].m_f08[2] = rudder->m_f08[2] = (0.16666667f - m_f184) * *(float *)&m_n188;
    float f = (m_f184 - 0.16666667f) * 2;
    m_Wings[0].m_f08[3] = f * m_Wings[0].m_f08[3] * 0.5f;
    m_Wings[1].m_f08[3] = f * m_Wings[1].m_f08[3] * 0.5f;
    m_Wings[2].m_f08[3] = (1.0f - f) * m_Wings[2].m_f08[3] * 4.0f;
    rudder->m_f08[3] = m_Wings[2].m_f08[3] * 0.5f;
    ((sController *)rudder->m_pObjects[0])->running = false;
    for (i = 0; i != 3; i++)                                               // FITTED !=: with < cl unrolls the loop, the original keeps it
        ((sController *)m_Wings[i].m_pObjects[0])->running = false;
    for (i = 0; i < m_nRecs; i++)
        ((sController *)m_pRecs[i].m_p10)->running = false;
    m_n3D8 = 0;
    m_f3DC = 0;
    m_v3E0[0] = m_v3E0[1] = m_v3E0[2] = 0;
    return 0;
}

// The engine's fast square root (as AIAirplane.cpp).   // FITTED helper
__forceinline float SimFastSqrt(float x) { *(unsigned int *)&x = (*(unsigned int *)&x >> 1) + 0x1FBC4B00; return x; }

// The airplane's step: the ship's step, the wings; with a speed order (Message 2) the autopilot
// flies towards the point m_v3E0: the height kept above m_f3DC (pulling up within 90% of it and
// when sinking towards it), the range of the turn limited by the height factor and to 100 m
// when the point is behind; the climb less near the stall; the throttle from the speed order
// (at least 45% of the maximum); the rudder and roll from the point's side (a full turn when
// it is behind) and the drift; the elevator from the climb angle to the point; the orders as
// the ship's propeller order and the wing messages.
// FUNCTION: SH3SIM 0x10003990
void unit_Airplane::vf35(float dt)
{
    unit_Ship::vf35(dt);
    for (int i = 0; i < 3; i++)
        m_Wings[i].Act(this, 0.17453292f, dt);
    if (*(float *)&m_n3D8 != 0) {
        // FLOAT_RESTORE.md (2026-11-30): the climb dy is a scalar of its own, as the original keeps it: stored once
        // to d[1] (the `lim` test reads that float), else an unrounded x87 value through the clamps and the stall
        // factor until d[1] = dy; h2 then gets a memory home (rounded to float and read back for `h2 != s * s` and
        // the inverse square root).  With d[1] used throughout, the two were the other way round (0.9 % of the
        // outputs, and the s * s tie could take the other branch).
        float d[3];
        d[0] = m_v3E0[0] - m_Frame.t[0];
        float dy = d[1] = m_v3E0[1] - m_Frame.t[1];
        d[2] = m_v3E0[2] - m_Frame.t[2];
        float h2 = d[2] * d[2] + d[0] * d[0];
        volatile float s = SimFastSqrt(h2);     // (P8: s and lim are float memory variables in the original)
        s = s < 1.0f ? 1.0f : (s > 3000.0f ? 3000.0f : s);
        float g = m_vV[1] < 0 ? m_vV[1] : 0;
        if (m_f3DC * 1.1f > g + g + m_Frame.t[1]) {
            volatile float lim = m_f3DC - m_Frame.t[1];
            if (!(d[1] > lim))
                dy = lim;
        }
        float lift = 0;
        if (m_f3DC > 0) {
            float a = m_f3DC * 0.9f;
            if (a > m_Frame.t[1]) {
                float y = m_Frame.t[1];
                lift = 1.0f - (y < 0 ? 0 : (y > a ? a : y)) / a;
                float x = lift * 900.0f + 100.0f;
                if (!(s < x))
                    s = x;
            }
        }
        if (d[2] * m_Frame.r.m[2][2] + d[0] * m_Frame.r.m[0][2] <= 0) {
            if (!(s < 100.0f))
                s = 100.0f;
            if (!(dy > 15.0f))
                dy = 15.0f;
        }
        float q = m_v2A0.v[2] / m_300.m_f18;
        q = q < 0.45f ? 0.45f : (q > 0.75f ? 0.75f : q);
        float k = (0.75f - q) * 3.3333333f;
        if (k != 0 && dy > 0)
            dy = (1.0f - k) * dy;
        d[1] = dy;
        if (h2 != s * s) {
            float y, h2m = h2;              // (P8: the bit trick on a stored copy, as the original's)
            *(int *)&y = 0x5F3485BD - (*(int *)&h2m >> 1);
            y = ((1.5f - y * y * h2 * 0.5f) * y) * s;
            d[0] *= y;
            d[2] *= y;
        }
        FastNormalize(d, d);
        float l[3];
        VectorInverseRotate(l, m_Frame.r.m, d);
        float vmin = m_300.m_f18 * 0.45f;
        float sp = *(float *)&m_n3D8 > vmin ? *(float *)&m_n3D8 : vmin;
        float th = (sp - m_v2A0.v[2]) * 0.97087502f;
        th = th < 0.1f ? 0.1f : (th > 1.0f ? 1.0f : th);
        float side = l[2] > 0 ? l[0] : -(m_Frame.r.m[1][0] < 0 ? -1.0f : 1.0f);
        float yaw = side * 5.0f + m_v2AC.v[1] * 8.0f;
        yaw = yaw < -1.0f ? -1.0f : (yaw > 1.0f ? 1.0f : yaw);
        float roll = m_v2A0.v[0] / m_v2A0.v[2] * 10.0f - (lift + 1.0f) * m_Frame.r.m[1][0] * 7.0f;
        roll = roll < -1.0f ? -1.0f : (roll > 1.0f ? 1.0f : roll); STAB_DO(if (roll != roll) roll = 0)   // SIM-03: 0/0 at zero speed
        float n[3];
        FastNormalize(n, m_vV);
        float hn = n[0] * n[0] + n[2] * n[2];
        float hd = d[2] * d[2] + d[0] * d[0];
        float pitch = (float)fabs(yaw) * 6.0f + (SimFastSqrt(hn) * d[1] - SimFastSqrt(hd) * n[1]) * 20.0f - m_v2AC.v[0] * 15.0f;
        pitch = pitch < -1.0f ? -1.0f : (pitch > 1.0f ? 1.0f : pitch);
        vf41(th, -1);
        float a = yaw * -0.52359879f, z = 0;
        Message(0, *(unsigned int *)&a, *(unsigned int *)&z);
        a = -pitch;
        Message(1, 2, *(unsigned int *)&a);
        a = lift - roll;
        Message(1, 0, *(unsigned int *)&a);
        a = roll + lift;
        Message(1, 1, *(unsigned int *)&a);
    }
}

// Orders: 1 a wing (p1 0 left / 1 right: 5 deg +- 2 deg x p2; 2 back wing / elevator: +-10 deg
// x p2; p2 a float -1..1); 2 the autopilot (p1 -> float[3] target point or 0 to keep it, p2 the
// speed as float bits, 0 = off); SIMMSG_MOVEBY shifts the target with the floating origin.
// Message 0 (the rudder) is unit_Ship's.
// FUNCTION: SH3SIM 0x10003f80
int unit_Airplane::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 1: {
        float v = *(float *)&p2 < -1.0f ? -1.0f : (*(float *)&p2 > 1.0f ? 1.0f : *(float *)&p2);
        switch (p1) {
        case 0:
        case 1:
            m_Wings[p1].m_fAngle = v * 0.034906585f + 0.08726646f;
            break;
        case 2:
            m_Wings[2].m_fAngle = v * 0.17453292f;
            break;
        }
        return 1;
    }
    case 2:
        if (p1) {
            float *v = (float *)p1;
            m_v3E0[0] = v[0];
            m_v3E0[1] = v[1];
            m_v3E0[2] = v[2];
        }
        m_n3D8 = p2;
        return 1;
    case SIMMSG_MOVEBY: {
        float *d = (float *)p2;
        m_v3E0[0] -= d[0] * 10.0f;
        m_v3E0[1] -= d[1] * 10.0f;
        m_v3E0[2] -= d[2] * 10.0f;
        break;
    }
    }
    return unit_Ship::Message(msg, p1, p2);
}

// The airplane's debug text: the roll, the wings' angles, the engine's rpm and power, then the
// ship's lines.
// FUNCTION: SH3SIM 0x100040a0
void unit_Airplane::vf40(sCamera *cam, int x, int y, char *buf)
{
    sprintf(buf, "Ang: r=%.1f", asin(m_Frame.r.m[1][2]) * 57.295784f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Wings: l=%.1f r=%.1f b=%.1f", m_Wings[0].m_f20[0] * 57.295784f, m_Wings[1].m_f20[0] * 57.295784f,
            m_Wings[2].m_f20[0] * 57.295784f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Rpm: %.1f (max: %.1f)", *(float *)&m_pRecs->m_nC * 9.5492973f, m_300.m_f14 * 9.5492973f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Hp: %.1f", m_300.m_f10 * 0.0013404826f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    unit_Ship::vf40(cam, x, y, buf);
}

// out = base + dir * k (out of line; cmdr_AIShip's vf30 and vf37 call it, it lies in this
// object's range).   // FITTED name
// FUNCTION: SH3SIM 0x10004300
void SimMadV(float *out, const float *base, const float *dir, float k)
{
    out[0] = k * dir[0] + base[0];
    out[1] = k * dir[1] + base[1];
    out[2] = k * dir[2] + base[2];
}

// The smaller of two values (out of line; only the AI commanders call it, AIFight.cpp and
// AIAirplane.cpp; it lies in this object's range).   // FITTED name
// FUNCTION: SH3SIM 0x10004360
float SimMin(float a, float b)
{
    return a < b ? a : b;
}

// FUNCTION: SH3SIM 0x10025ac0 ??_EsAirplaneCmdMsg@@
//   sAirplaneCmdMsg vector deleting destructor (gap2)
