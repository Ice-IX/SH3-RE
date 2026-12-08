// MoveCannon.cpp - "MoveCannon" (SH3Controllers.act, __FILE__ .\MoveCannon.cpp; EngAlloc lines
// 28-32 must stay).  The scalar deleting destructor 0x1000c090 is ICF-shared with AimCannon's. Action and Message follow the original (2026-11-04); the ctors are DIFFs.
#include "../Stability/Stability.h"
#include "MoveCannon.h"
#include <stdlib.h>     // __min / __max
// FUNCTION: SH3CONTROLLERS 0x1000b860
MoveCannonClass::MoveCannonClass()
{
    ExportClass("MoveCannon", "Move cannon controller.", (RuntimeCategory)1000,
// "MoveCannon": player control of a deck or flak gun from its sight view.  It takes over the
// gun controller (class 0x3657B05F) found in the object's parents and the AimCannon
// controller (0xC0253AB7) of the gun's object.  Properties:
//   LookAtHorizon  keep the view level with the horizon while the gun's flag bit 0 is set
//                  ("when zoomed" per the editor text)
//   MinRange, MaxRange, RangeStep   range limits and wheel step, metres (500, 20000, 10)
//   TravInert      traverse sensitivity: turn input x TravInert is added to the turn rate
// Input (camera messages): 0xCE48E00F / 10 turn left / right (p1 = float amount); the turn rate
// (radians per frame added to the bearing, limited to +-pi/2) decays towards 0 by 10 x dt each
// frame.  0xCE48E011 / 12 range up / down by RangeStep x amount, at most once per frame; the
// elevation for the range comes from the gun's ballistics (gun slot 33).  On activation
// (0xCE48E005) the range is derived from the barrel's present elevation (slot 34).
// Message 0x790E9087 answers the current range (float).
// (The comment lines here pad the EngAlloc calls to their original lines 28-32.)
//
//
//
//
        new(__FILE__, __LINE__) CCopyProp("LookAtHorizon", "bool", "Look at horizon when zoomed", (void *)offsetof(MoveCannon, m_bLookAtHorizon), 1,
        new(__FILE__, __LINE__) CCopyProp("MinRange", "float", "Minimum range (in meters)", (void *)offsetof(MoveCannon, m_fMinRange), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxRange", "float", "Maximum range (in meters)", (void *)offsetof(MoveCannon, m_fMaxRange), 4,
        new(__FILE__, __LINE__) CCopyProp("RangeStep", "float", "Range step (in meters)", (void *)offsetof(MoveCannon, m_fRangeStep), 4,
        new(__FILE__, __LINE__) CCopyProp("TravInert", "float", "Travel inertia", (void *)offsetof(MoveCannon, m_fTravInert), 4, 0))))));
}
ENG_ASSERT_OFFSET(MoveCannon, m_bLookAtHorizon, 0x7c);
ENG_ASSERT_OFFSET(MoveCannon, m_fMinRange, 0x84);
ENG_ASSERT_OFFSET(MoveCannon, m_fMaxRange, 0x88);
ENG_ASSERT_OFFSET(MoveCannon, m_fRangeStep, 0x8c);
ENG_ASSERT_OFFSET(MoveCannon, m_fTravInert, 0x90);
MoveCannonClass g_MoveCannonClass;

// FUNCTION: SH3CONTROLLERS 0x1000b9f0
MoveCannon::MoveCannon(sRuntimeInstance **list, unsigned int id) : sController(list)
{
    m_bFound = false;
    m_pSight = 0;
    m_f78 = 0;
    m_f74 = 0;
    m_bLookAtHorizon = true;
    m_fMinRange = 500.0f;
    m_b7D = false;
    m_fMaxRange = 20000.0f;
    m_fRange = 500.0f;
    m_fRangeStep = 10.0f;
    m_fTravInert = 0.1f;
}

// FUNCTION: SH3CONTROLLERS 0x1000baa0
MoveCannon::MoveCannon(MoveCannon &other) : sController(other)
{
    m_bFound = false;
    m_pSight = 0;
    m_f78 = 0;
    m_f74 = 0;
    m_bLookAtHorizon = other.m_bLookAtHorizon;
    m_fMinRange = other.m_fMinRange;
    m_fMaxRange = other.m_fMaxRange;
    m_fRange = other.m_fRange;
    m_fRangeStep = other.m_fRangeStep;
    m_fTravInert = other.m_fTravInert;
    m_b7D = false;
}

#include <math.h>
#include "../Utils/utlObject.h"
// our view of the gun controller's further slots (33: the elevation for a range, 34: the range for
// an elevation) and fields (+0xE0 bearing, +0x84 the barrel controller, +0x130 flags, +0x158 the
// barrel object)
class CannonGunView : public CannonGunCtl
{
public:
    virtual float ElevationFor(float range, int) = 0;     // 33
    virtual float RangeFor(float elevation) = 0;          // 34
};
float SafeAsin(float x);    // MipMapBias.cpp (0x1000b820)

// FUNCTION: SH3CONTROLLERS 0x1000bb20
void MoveCannon::Action(float dt)
{
    sObject *obj = (sObject *)target;
    m_b7D = false;
    if (!m_bFound) {
        m_fRange = m_fMinRange;
        sRuntimeInstance *gun = 0;
        for (sObject *o = obj->parent; o; o = o->parent) {
            gun = o->FindSubObjectByID(0, CANNONGUN_CLASSID, 0);
            if (gun) {
                m_Gun.Assign((sRefTarget *)gun, 0, 0, 0);
                ((sController *)gun)->running = false;
                FLD(unsigned char, obj->parent, 0xB1) |= 4;
                m_bFound = true;
                m_pSight = utl::FindCtl(FLD(sObject *, gun, 0x2C), 0xC0253AB7, true);
                break;
            }
        }
        if (!gun)
            WriteMessage("Cannon not found!");
    }
    CannonGunView *g = (CannonGunView *)m_Gun.Get();
    if (!g) {
        running = false;
        return;
    }
    g->SetBearing(m_f74 + FLD(float, g, 0xE0));
    float v[3];
    v[0] = fastsin(FLD(float, g, 0xE0));
    v[1] = 0.0f;
    v[2] = fastcos(FLD(float, g, 0xE0));
    float *m = (float *)(FLD(char *, g, 0x84) + 0x8C);   // v = m * (sin, 0, cos), rows summed (z + y) + x
    float r0 = v[2] * m[2] + v[1] * m[1]; r0 = r0 + v[0] * m[0];
    float r1 = v[2] * m[5] + v[1] * m[4]; r1 = r1 + v[0] * m[3];
    float r2 = v[2] * m[8] + v[1] * m[7]; r2 = r2 + v[0] * m[6];
    v[2] = r2; v[0] = r0; v[1] = r1;
    float ce = fastcos(m_f78);
    v[0] = v[0] * ce;
    v[2] = ce * v[2];
    v[1] = fastsin(m_f78);
    VectorInverseRotate(v, *(float (*)[3][3])m, v);
    float e;
    if (v[1] >= 1.0f)               // SafeAsin's clamp (MipMapBias.cpp), inline: NaN reaches asin
        e = 1.5707963f;
    else if (v[1] <= -1.0f)
        e = -1.5707963f;
    else
        e = (float)asin(v[1]);
    //
    g->SetElevation(e);
    g->Action(dt);
    FLD(sObject *, g, 0x2C)->UpdateMatrix(1);
    int sign = -1;
    if (!(m_f74 < 0.0f))
        sign = 1;
    float step = (float)(sign * 10) * dt;
    if (fabs(step) > fabs(m_f74))
        step = 0.0f;
    else
        step = m_f74 - step;
    m_f74 = step;
    if (STAB_SEL(m_bLookAtHorizon && (FLD(unsigned char, g, 0x130) & 1) && obj->parent, m_bLookAtHorizon && (FLD(unsigned char, g, 0x130) & 1))) {
        float up[3], col[3];
        up[0] = 0.0f;
        up[1] = 1.0f;
        up[2] = 0.0f;
        VectorInverseRotate(up, obj->parent->world.m, up);
        obj->local.GetColumn(col, 0);
        GetMatrix(obj->local.m, up, col, (GetMatrixMode)2);
        obj->local.flag = true;
    }
}

// FUNCTION: SH3CONTROLLERS 0x1000be00
sRuntimeClass *MoveCannon::GetRuntimeClass() { return &g_MoveCannonClass; }

// FUNCTION: SH3CONTROLLERS 0x1000be10
int MoveCannon::Message(int msg, unsigned int a, unsigned int b)
{
    int sign = 1;
    float v = *(float *)&a;
    CannonGunView *g = (CannonGunView *)m_Gun.Get();
    switch (msg) {
    case (int)0xCE48E00F:
        sign = -1;
    case (int)0xCE48E010: {
        float t = (float)sign * m_fTravInert * v + m_f74;
        m_f74 = t;
        if (t > -1.5707963f) {
            if (!(t < 1.5707963f))
                t = 1.5707963f;
        } else
            t = -1.5707963f;
        m_f74 = t;
        return 1;
    }
    case (int)0xCE48E004:   // the sight is reset (and run once) while this controller stops
        if (m_pSight) {
            m_pSight->Reset();
            m_pSight->Action(0.0f);
        }
        Stop();
        break;
    case (int)0xCE48E005:   // the sight stops while this controller runs again
        if (m_pSight)
            m_pSight->Stop();
        Reset();
        if (g) {
            float col[3];
            FLD(sObject *, g, 0x158)->world.GetColumn(col, 2);
            m_fRange = g->RangeFor(SafeAsin(col[1]));
            m_f78 = g->ElevationFor(m_fRange, 0);
        }
        break;
    case (int)0xCE48E012:
        sign = -1;
    case (int)0xCE48E011:
        if (g && (FLD(unsigned char, g, 0x130) & 1) && !m_b7D) {
            float r = (float)sign * m_fRangeStep * v + m_fRange;
            // clamped with the CRT macros (__max is expanded twice: r is compared again)
            //
            //
            //
            //
            //
            m_fRange = __min(__max(r, m_fMinRange), m_fMaxRange);
            m_f78 = g->ElevationFor(m_fRange, 0);
            m_b7D = true;
            return 1;
        }
        break;
    case 0x790E9087:
        return *(int *)&m_fRange;
    }
    return 0;
}

// Header (MoveCannon.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000ba60
// MoveCannon::GetClassID (folded with MoveCannonClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000ba70
// MoveCannon::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000c020
// MoveCannon::Clone
// FUNCTION: SH3CONTROLLERS 0x1000c050
// MoveCannonClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000c090
// MoveCannon::`scalar deleting destructor' (folded with AimCannon's)
