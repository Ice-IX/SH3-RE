// Airplane.cpp - unit_Airplane, the airplane unit (our file name; the runtime class name
// "unit_Airplane", its description and the property names are attested).  TU 2 of the map in
// re/archive/docs/sh3sim.md: 0x10002c70-0x1000441f.  It is the first object that uses the units' net
// classes and the unit IsKindOf chains, so their inline members are emitted here
// (0x10002cf0-0x100030ff), as are the property classes' ??_G and CTypeID's / CEarthCoords' members.
// Member names are ours.
#include <stdio.h>
#include <math.h>
#include "Airplane.h"
#include "../Stability/Stability.h"
#include "../Kernel/ArgLog.h"
class unit_AirplaneClass : public unit_ShipClass
{
public:
    unit_AirplaneClass()
    {
        ExportClass("unit_Airplane", "unit_Airplane controller.", (RuntimeCategory)1001,
            new CGroupProp("Wings", "Wings settings.", 0,
                new CCopyProp("drag", "float", "Wings' efficiency coeficient.", (void *)offsetof(unit_Airplane, m_fDrag), 4,
                new CArrayProp("Left", "Visual front left wing objects.", (void *)offsetof(unit_Airplane, m_Wings), 2, sizeof(char *),
                    new CAllocStrProp("", "", 0, 0),
                new CArrayProp("Right", "Visual front right wing objects.", (void *)offsetof(unit_Airplane, m_Wings[1].m_pObjects), 2, sizeof(char *),
                    new CAllocStrProp("", "", 0, 0),
                new CArrayProp("Back", "Visual back wing objects.", (void *)offsetof(unit_Airplane, m_Wings[2].m_pObjects), 2, sizeof(char *),
                    new CAllocStrProp("", "", 0, 0), 0)))), 0));
    }
    virtual unsigned int GetClassID() { return AIRPLANE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new unit_Airplane(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(unit_Airplane, m_fDrag, 0x348);
ENG_ASSERT_OFFSET(unit_Airplane, m_Wings, 0x34c);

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
// CTypeID / CEarthCoords (SimData.h, the messages' positions) and the unit bases' empty slots (SimUnit.h).
// FUNCTION: SH3SIM 0x10004380 CEarthCoords::GetTypeID
// FUNCTION: SH3SIM 0x10004390 CEarthCoords::IsType
// FUNCTION: SH3SIM 0x100043b0 CTypeID::IsType
// FUNCTION: SH3SIM 0x100043d0 CTypeID::Load
// FUNCTION: SH3SIM 0x100043e0 ??_GCTypeID@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10004400 CTypeID::GetTypeID
// CSimUnit::GetNoise (0x10004410, in this object's range) is annotated in CostalDefense.cpp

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

#include "SimInline.h"   // SimFindNamed, SimFindCtlHere, SubFind, SimDupBlock, SimSerFloats, SimAngDist, SimSub3, SimMad3, SimFastSqrt, SimRandExp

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
            int k = 0;
            do {
                float *p = c->geometry->bboxMin + k * 3;
                float z = ((c->local.m[2][1] * p[1] + p[2] * c->local.m[2][2]) + c->local.m[2][0] * p[0]) + c->local.t[2];
                float x = ((c->local.m[0][0] * p[0] + c->local.m[0][1] * p[1]) + c->local.m[0][2] * p[2]) + c->local.t[0];
                sGeometry *g = t->geometry;
                if (x < g->bboxMin[0])
                    g->bboxMin[0] = x;
                else if (x > g->bboxMax[0])
                    g->bboxMax[0] = x;
                g = t->geometry;
                if (z < g->bboxMin[2])
                    g->bboxMin[2] = z;
                else if (z > g->bboxMax[2])
                    g->bboxMax[2] = z;
            } while (++k < 2);
        }
    m_fFrRatio = SimClamp(m_fFrRatio, 0.17666666f, 0.65666670f);
    int r = unit_Ship::Init();
    if (r)
        return r;
    m_nSoundCtl = (intptr_t)SimFindCtlHere((sObject *)target, 0x39D3571B);
    float tn = (float)tan(0.08726646f);
    float v = m_Engine.m_fMaxSpeed;
    float cd = (m_Engine.m_fDrag - tn * m_fMassKg * 9.81f / (((v < 0 ? -v : v) + 1.0f) * v)) * 813.00812f;
    m_Coef[1].m_fDragLong = cd;
    m_Coef[0].m_fDragLong = cd * 0.1f;
    m_Coef[0].m_fDragVert = m_Coef[0].m_fDragLong * 10.0f;
    m_Coef[0].m_fDragSide = m_Coef[0].m_fDragVert * 3.0f;
    m_Coef[1].m_fDragVert = m_Coef[1].m_fDragLong * 10.0f;
    m_Coef[1].m_fDragSide = m_Coef[1].m_fDragVert * 3.0f;
    float l = (float)sin(0.08726646f) * m_Engine.m_fMaxSpeed;
    m_fDrag = 9.81f / (((l < 0 ? -l : l) + 1.0f) * (float)cos(0.08726646f) * l * 0.00123f);
    int i;
    for (i = 0; i < 3; i++) {
        m_Wings[i].m_fDrag = m_fDrag;
        m_Wings[i].Attach(this, 1, 2);
    }
    SAirWing *rudder = &m_Rudders;
    float w = m_fLength * 0.6f;
    rudder->m_vPos[0] = 0;
    m_Wings[2].m_vPos[0] = 0;
    m_Wings[1].m_vPos[0] = w;
    m_Wings[0].m_vPos[0] = -w;
    m_Wings[0].m_vPos[2] = m_Wings[1].m_vPos[2] = (0.66666669f - m_fFrRatio) * m_fLength;
    m_Wings[2].m_vPos[2] = rudder->m_vPos[2] = (0.16666667f - m_fFrRatio) * m_fLength;
    float f = (m_fFrRatio - 0.16666667f) * 2;
    m_Wings[0].m_fDrag = f * m_Wings[0].m_fDrag * 0.5f;
    m_Wings[1].m_fDrag = f * m_Wings[1].m_fDrag * 0.5f;
    m_Wings[2].m_fDrag = (1.0f - f) * m_Wings[2].m_fDrag * 4.0f;
    rudder->m_fDrag = m_Wings[2].m_fDrag * 0.5f;
    ((sController *)rudder->m_pObjects[0])->running = false;
    for (i = 0; i != 3; i++)
        ((sController *)m_Wings[i].m_pObjects[0])->running = false;
    for (i = 0; i < m_nRecs; i++)
        ((sController *)m_pRecs[i].m_pProp)->running = false;
    m_nOrderSpeedBits = 0;
    m_fMinHeight = 0;
    m_vTarget[0] = m_vTarget[1] = m_vTarget[2] = 0;
    return 0;
}


// The airplane's step: the ship's step, the wings; with a speed order (Message 2) the autopilot
// flies towards the point m_vTarget: the height kept above m_fMinHeight (pulling up within 90% of it and
// when sinking towards it), the range of the turn limited by the height factor and to 100 m
// when the point is behind; the climb less near the stall; the throttle from the speed order
// (at least 45% of the maximum); the rudder and roll from the point's side (a full turn when
// it is behind) and the drift; the elevator from the climb angle to the point; the orders as
// the ship's propeller order and the wing messages.
// FUNCTION: SH3SIM 0x10003990
void unit_Airplane::ComputeForces(float dt)
{
    unit_Ship::ComputeForces(dt);
    for (int i = 0; i < 3; i++)
        m_Wings[i].Act(this, 0.17453292f, dt);
    if (m_fOrderSpeed != 0) {
        // The climb dy is a scalar of its own, as in 1.4b (docs/stability/FLOAT_RESTORE.md, 2026-11-30): with d[1]
        // used throughout, 0.9 % of the outputs differed and the s * s tie could take the other branch.
        float d[3];
        d[0] = m_vTarget[0] - m_Frame.t[0];
        float dy = d[1] = m_vTarget[1] - m_Frame.t[1];
        d[2] = m_vTarget[2] - m_Frame.t[2];
        float h2 = d[2] * d[2] + d[0] * d[0];
        float s = SimFastSqrt(h2);
        s = s < 1.0f ? 1.0f : (s > 3000.0f ? 3000.0f : s);
        float g = m_vV[1] < 0 ? m_vV[1] : 0;
        if (m_fMinHeight * 1.1f > g + g + m_Frame.t[1]) {
            float lim = m_fMinHeight - m_Frame.t[1];
            if (!(d[1] > lim))
                dy = lim;
        }
        float lift = 0;
        if (m_fMinHeight > 0) {
            float a = m_fMinHeight * 0.9f;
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
        float q = m_vBodyVel.v[2] / m_Engine.m_fMaxSpeed;
        q = q < 0.45f ? 0.45f : (q > 0.75f ? 0.75f : q);
        float k = (0.75f - q) * 3.3333333f;
        if (k != 0 && dy > 0)
            dy = (1.0f - k) * dy;
        d[1] = dy;
        if (h2 != s * s) {
            float y, h2m = h2;
            *(int *)&y = 0x5F3485BD - (*(int *)&h2m >> 1);
            y = ((1.5f - y * y * h2 * 0.5f) * y) * s;
            d[0] *= y;
            d[2] *= y;
        }
        FastNormalize(d, d);
        float l[3];
        VectorInverseRotate(l, m_Frame.r.m, d);
        float vmin = m_Engine.m_fMaxSpeed * 0.45f;
        float sp = m_fOrderSpeed > vmin ? m_fOrderSpeed : vmin;
        float th = (sp - m_vBodyVel.v[2]) * 0.97087502f;
        th = th < 0.1f ? 0.1f : (th > 1.0f ? 1.0f : th);
        float side = l[2] > 0 ? l[0] : -(m_Frame.r.m[1][0] < 0 ? -1.0f : 1.0f);
        float yaw = side * 5.0f + m_vBodyAngVel.v[1] * 8.0f;
        yaw = yaw < -1.0f ? -1.0f : (yaw > 1.0f ? 1.0f : yaw);
        float roll = m_vBodyVel.v[0] / m_vBodyVel.v[2] * 10.0f - (lift + 1.0f) * m_Frame.r.m[1][0] * 7.0f;
        roll = roll < -1.0f ? -1.0f : (roll > 1.0f ? 1.0f : roll); STAB_DO(if (roll != roll) roll = 0)   // SIM-03: 0/0 at zero speed
        float n[3];
        FastNormalize(n, m_vV);
        float hn = n[0] * n[0] + n[2] * n[2];
        float hd = d[2] * d[2] + d[0] * d[0];
        float pitch = (float)fabs(yaw) * 6.0f + (SimFastSqrt(hn) * d[1] - SimFastSqrt(hd) * n[1]) * 20.0f - m_vBodyAngVel.v[0] * 15.0f;
        pitch = pitch < -1.0f ? -1.0f : (pitch > 1.0f ? 1.0f : pitch);
        OrderPropeller(th, -1);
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
intptr_t unit_Airplane::Message(int msg, uintptr_t p1, uintptr_t p2)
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
            m_vTarget[0] = v[0];
            m_vTarget[1] = v[1];
            m_vTarget[2] = v[2];
        }
        m_nOrderSpeedBits = p2;                                // (the ordered speed's bits)
        return 1;
    case SIMMSG_MOVEBY: {
        float *d = (float *)p2;
        m_vTarget[0] -= d[0] * 10.0f;
        m_vTarget[1] -= d[1] * 10.0f;
        m_vTarget[2] -= d[2] * 10.0f;
        break;
    }
    }
    return unit_Ship::Message(msg, p1, p2);
}

// The airplane's debug text: the roll, the wings' angles, the engine's rpm and power, then the
// ship's lines.
// FUNCTION: SH3SIM 0x100040a0
void unit_Airplane::DrawDebugText(sCamera *cam, int x, int y, char *buf)
{
    sprintf(buf, "Ang: r=%.1f", asin(m_Frame.r.m[1][2]) * 57.295784f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Wings: l=%.1f r=%.1f b=%.1f", m_Wings[0].m_fCurAngle * 57.295784f, m_Wings[1].m_fCurAngle * 57.295784f,
            m_Wings[2].m_fCurAngle * 57.295784f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Rpm: %.1f (max: %.1f)", m_pRecs->m_fRate * 9.5492973f, m_Engine.m_fEngRpm * 9.5492973f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    sprintf(buf, "Hp: %.1f", m_Engine.m_fEngPower * 0.0013404826f);
    cam->WriteText(x, y += 10, 0, buf, -1, -1);
    unit_Ship::DrawDebugText(cam, x, y, buf);
}

// out = base + dir * k (out of line; cmdr_AIShip's Scan and Navigate call it, it lies in this
// object's range).   // our name
// FUNCTION: SH3SIM 0x10004300
void SimMadV(float *out, const float *base, const float *dir, float k)
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimMadV").P(1, base, 12).P(2, dir, 12).F(3, k));
    out[0] = k * dir[0] + base[0];
    out[1] = k * dir[1] + base[1];
    out[2] = k * dir[2] + base[2];
}

// The smaller of two values (out of line; only the AI commanders call it, AIFight.cpp and
// AIAirplane.cpp; it lies in this object's range).   // our name
// FUNCTION: SH3SIM 0x10004360
float SimMin(float a, float b)
{
    return a < b ? a : b;
}

// FUNCTION: SH3SIM 0x10025ac0 ??_EsAirplaneCmdMsg@@
//   sAirplaneCmdMsg vector deleting destructor
