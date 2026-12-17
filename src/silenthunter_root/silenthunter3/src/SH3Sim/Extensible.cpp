// Extensible.cpp - obj_Extensible, the extensible parts of a submarine (periscopes, antennas, the
// snorkel), and the parts that share its object in the map: obj_Snorkel, obj_ConningTower and
// obj_Pendulum (our file name; the runtime class names, their descriptions, the property names
// and the type enum are attested).  TU 32 (33-35) of the map in re/archive/docs/sh3sim.md:
// 0x1002e730-0x1002f66f.  Whether Snorkel, ConningTower and Pendulum were separate objects is not
// known (their initializers are XCU slots 52-54).  The inline members (GetClassID, IsKindOf,
// Clone, CreateInstance) lie in TU 31's class-definition block in the original
// (0x1002de70-0x1002e45f); defined here.  Member names are ours.
#include "Extensible.h"
#include "SimMath.h"
#include "SimUnit.h"
#include <math.h>
#include "../Stability/Stability.h"
#include "../Sim/Submarine.h"   // unit_Submarine: the masts' and the tower's slots (ours)
#include "../Sim/SimScene.h"    // CGameSim::m_player
// vftable 0x10038fe8 (30 slots), 0xd4 bytes.
class obj_Snorkel : public obj_Extensible
{
public:
    bool m_bVertical;                       // +0xCC  extends straight up (else it swings up)
    union { int m_nSavedAirDepthBits; float m_fSavedAirDepth; };      // +0xD0  the submarine's m_fAirDepth (snorkel depth) saved when retracted

    obj_Snorkel(sRuntimeInstance **list, sObject *owner) : obj_Extensible(list, owner)
    {
        m_nType = 5;
        m_nSavedAirDepthBits = 0;
    }
    obj_Snorkel(obj_Snorkel &other) : obj_Extensible(other) { m_nSavedAirDepthBits = 0; }
    virtual unsigned int GetClassID() { return SNORKEL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SNORKEL_CLASSID || obj_Extensible::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new obj_Snorkel(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002ecc0
    virtual int Init();                                                    // 0x1002ecd0
    virtual void Update(float dt);                                         // 0x1002ef10
    virtual void SetTarget(float f);                                       // 27 0x1002ee90
};

class obj_SnorkelClass : public obj_ExtensibleClass
{
public:
    obj_SnorkelClass() { ExportClass("obj_Snorkel", "obj_Snorkel Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return SNORKEL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Snorkel(list, (sObject *)id0);
    }
};

// vftable 0x10038bf0 (26 slots), 0xac bytes: a CSimAttached that registers in the submarine.
class obj_ConningTower : public CSimAttached
{
public:
    obj_ConningTower(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner) {}
    obj_ConningTower(obj_ConningTower &other) : CSimAttached(other) {}
    virtual unsigned int GetClassID() { return CONNINGTOWER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == CONNINGTOWER_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new obj_ConningTower(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002f130
    virtual int Init();                                                    // 0x1002f140
};

class obj_ConningTowerClass : public CRuntimeProps
{
public:
    obj_ConningTowerClass() { ExportClass("obj_ConningTower", "obj_ConningTower Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return CONNINGTOWER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_ConningTower(list, (sObject *)id0);
    }
};

// A hanging object (what it is used for in the game data is not visible here) that swings with
// the motion of the hull it hangs from: a damped pendulum of natural frequency sqrt(g / length).
// vftable 0x10038da8 (26 slots), 0xd0 bytes.
class obj_Pendulum : public CSimAttached
{
public:
    union { int m_nStiffnessBits; float m_fStiffness; };   // +0xAC  the stiffness (g / length; Init)
    float m_fDamping;                       // +0xB0  0.05: the damping ratio, then the damping
    float m_aPosVel[6];                     // +0xB4  the last position (metres), the angular velocity
    bool  m_bFirstStep;                     // +0xCC

    obj_Pendulum(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)
    {
        m_nStiffnessBits = 0;
        m_bFirstStep = false;
        m_fDamping = 0.05f;
    }
    obj_Pendulum(obj_Pendulum &other) : CSimAttached(other)
    {
        m_nStiffnessBits = other.m_nStiffnessBits;
        m_fDamping = other.m_fDamping;
        m_bFirstStep = false;
    }
    virtual unsigned int GetClassID() { return PENDULUM_CLASSID; }
    // (the chain skips CSimAttached's id)
    virtual bool IsKindOf(unsigned int id) { return id == PENDULUM_CLASSID || CSimController::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new obj_Pendulum(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002f1a0
    virtual int Init();                                                    // 0x1002f1b0
    virtual void Update(float dt);                                         // 0x1002f2f0
};

class obj_PendulumClass : public CRuntimeProps
{
public:
    obj_PendulumClass() { ExportClass("obj_Pendulum", "obj_Pendulum Controller.", (RuntimeCategory)1000, 0); }
    virtual unsigned int GetClassID() { return PENDULUM_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Pendulum(list, (sObject *)id0);
    }
};

// The target geometry's box.
inline float *SimGeomMin(sObject *o) { return o->geometry->bboxMin; }
inline float *SimGeomMax(sObject *o) { return o->geometry->bboxMax; }

static obj_ExtensibleClass s_ExtensibleClass;
static obj_SnorkelClass s_SnorkelClass;
static obj_ConningTowerClass s_ConningTowerClass;
static obj_PendulumClass s_PendulumClass;

// FUNCTION: SH3SIM 0x1002de70 obj_Extensible::GetFraction
// FUNCTION: SH3SIM 0x1002de80 obj_Extensible::GetClassID
// FUNCTION: SH3SIM 0x1002de90 obj_Extensible::IsKindOf
// FUNCTION: SH3SIM 0x1002ded0 obj_Extensible::Clone
// FUNCTION: SH3SIM 0x1002df00 obj_ExtensibleClass::CreateInstance
// FUNCTION: SH3SIM 0x1002df30 obj_Snorkel::GetClassID
// FUNCTION: SH3SIM 0x1002df40 obj_Snorkel::IsKindOf
// FUNCTION: SH3SIM 0x1002df90 obj_Snorkel::Clone
// FUNCTION: SH3SIM 0x1002dfd0 obj_SnorkelClass::CreateInstance
// FUNCTION: SH3SIM 0x1002e020 obj_ConningTower::GetClassID
// FUNCTION: SH3SIM 0x1002e030 obj_ConningTower::IsKindOf
// FUNCTION: SH3SIM 0x1002e070 obj_ConningTower::Clone
// FUNCTION: SH3SIM 0x1002e0b0 obj_ConningTowerClass::CreateInstance
// FUNCTION: SH3SIM 0x1002e110 obj_Pendulum::GetClassID
// FUNCTION: SH3SIM 0x1002e120 obj_Pendulum::IsKindOf
// FUNCTION: SH3SIM 0x1002e160 obj_Pendulum::Clone
// FUNCTION: SH3SIM 0x1002e1c0 obj_PendulumClass::CreateInstance
// FUNCTION: SH3SIM 0x1002e3a0 ??0CSimExtensibleNet@@QAE@PAVCSimController@@@Z
// FUNCTION: SH3SIM 0x1002e420 CSimExtensibleNet::GetClassID
// FUNCTION: SH3SIM 0x1002e430 CSimExtensibleNet::IsKindOf
// FUNCTION: SH3SIM 0x1002e830 ??0obj_Extensible@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x1002e8a0 ??0obj_Extensible@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x1002f0e0 ??_Gobj_Extensible@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x1002e730
obj_ExtensibleClass::obj_ExtensibleClass()
{
    ExportClass("obj_Extensible", "comp_Extensible Controller.", (RuntimeCategory)1000,
        new CCopyProp("type", "enum{PERISCOPE_ATTAK, PERISCOPE_OBS, PERISCOPE_SKY, ANTENNA_RADIO, ANTENNA_RADAR, SNORKEL}",
            "The extensible's type.", (void *)offsetof(obj_Extensible, m_nType), 4,
        new CCopyProp("max_height", "float", "Max extended height [m].", (void *)offsetof(obj_Extensible, m_fMaxHeight), 4,
        new CCopyProp("ext_time", "float", "Extension time [s].", (void *)offsetof(obj_Extensible, m_fExtTime), 4, 0))));
}
ENG_ASSERT_OFFSET(obj_Extensible, m_nType, 0xac);
ENG_ASSERT_OFFSET(obj_Extensible, m_fMaxHeight, 0xc0);
ENG_ASSERT_OFFSET(obj_Extensible, m_fExtTime, 0xb0);

// FUNCTION: SH3SIM 0x1002e920
sRuntimeClass *obj_Extensible::GetRuntimeClass()
{
    return &s_ExtensibleClass;
}

// FUNCTION: SH3SIM 0x1002e930
void obj_Extensible::CreateNet()
{
    new CSimExtensibleNet(this);
}

// The submarine keeps one slot per type at +0x4A0 (0 attack periscope, 1 observation periscope,
// 2 sky periscope, 3 radio antenna, 4 radar antenna, 5 snorkel); it counts these parts in its
// GetWetArea up to their current height (GetHeight(true), slot 28), so a raised mast adds to
// the area the submarine shows between two heights.  m_pBoundDamage (CSimAttached) points at the part's damage value 0..1.
// Register in the submarine (+0x4A0 by type), the speed from ext_time, the travel from max_height
// (0: the geometry's height) and the retracted/extended heights in the submarine's frame.
// FUNCTION: SH3SIM 0x1002e960
int obj_Extensible::Init()
{
    if (CSimAttached::Init())
        return 1;
    sObject *obj = (sObject *)target;
    if (!FindController(0, SUBMARINE_CLASSID, 0))
        return 1;
    CSimUnit *sub = (CSimUnit *)m_Link.m_pTarget;
    STAB_RETV((unsigned)m_nType > 5, 1) m_ppSelf = (CSimAttached **)&((unit_Submarine *)sub)->m_pParts[m_nType];   // SIM-09: mast type outside 0..5
    if (m_ppSelf)
        *m_ppSelf = this;
    m_fExtTime = 1.0f / (m_fExtTime > 0.001f ? m_fExtTime : 0.001f);
    m_fRetractedY = obj->local.t[1];
    if (m_fMaxHeight != 0)
        m_fMaxHeight *= 0.1f;
    else
        m_fMaxHeight = SimGeomMax(obj)[1] - SimGeomMin(obj)[1];
    m_fMaxHeight += m_fRetractedY;
    float p[3];
    SimPosIn(p, obj, (sObject *)sub->target, 0);
    m_fRetractedHeight = ((p[1] + SimGeomMax(obj)[1]) - sub->m_vCenter[1]) * 10.0f + ((obj_Hydro *)sub)->m_fGCHeight;
    m_fExtendedHeight = (m_fMaxHeight - m_fRetractedY) * 10.0f + m_fRetractedHeight;
    return 0;
}

// FUNCTION: SH3SIM 0x1002eab0
void obj_Extensible::SetTarget(float f)
{
    m_fWanted = SimClamp(f, 0.0f, 1.0f);
    running = true;
}

// FUNCTION: SH3SIM 0x1002eb10
float obj_Extensible::GetHeight(bool abs)
{
    float h = (m_fExtendedHeight - m_fRetractedHeight) * m_fCurrent;
    if (abs)
        h += m_fRetractedHeight;
    return h;
}

// FUNCTION: SH3SIM 0x1002eb50
void obj_Extensible::SetHeight(float h, bool abs)
{
    if (abs) {
        SetTarget((SimClamp(h, m_fRetractedHeight, m_fExtendedHeight) - m_fRetractedHeight) / (m_fExtendedHeight - m_fRetractedHeight));
        return;
    }
    float d = m_fExtendedHeight - m_fRetractedHeight;
    float v = SimClamp(h, 0.0f, d);
    SetTarget(v / d);
}

// Moves towards the wanted fraction at (1 - damage) / ext_time per second; a destroyed part
// (damage 1) drops to 0 and is hidden.
// FUNCTION: SH3SIM 0x1002ec10
void obj_Extensible::Update(float dt)
{
    if (*m_pBoundDamage == 1.0f) {
        m_fWanted = m_fCurrent = 0;
        if (target)
            SimSetVisible((sObject *)target, false);
        running = false;
    }
    if (m_fCurrent != m_fWanted)
        SimApproach(&m_fCurrent, m_fWanted, (1.0f - *m_pBoundDamage) * m_fExtTime, dt);
    ((sObject *)target)->local.t[1] = (m_fMaxHeight - m_fRetractedY) * m_fCurrent + m_fRetractedY;
}

// ---------------------------------------------------------------- obj_Snorkel
// FUNCTION: SH3SIM 0x1002ecc0
sRuntimeClass *obj_Snorkel::GetRuntimeClass()
{
    return &s_SnorkelClass;
}

// Register in the submarine (+0x4A0 by type) and fit the travel: upright (local up . y > 0.9) it
// extends straight up as obj_Extensible does; otherwise it swings up from its tilt (asin) to pi/2,
// the extended height the geometry's top above the retracted one.  The submarine's snorkel depth
// (+0x34C) is kept for Update.
// FUNCTION: SH3SIM 0x1002ecd0
int obj_Snorkel::Init()
{
    if (CSimAttached::Init())
        return 1;
    sObject *obj = (sObject *)target;
    if (!FindController(0, SUBMARINE_CLASSID, 0))
        return 1;
    CSimUnit *sub = (CSimUnit *)m_Link.m_pTarget;
    STAB_RETV((unsigned)m_nType > 5, 1) m_ppSelf = (CSimAttached **)&((unit_Submarine *)sub)->m_pParts[m_nType];   // SIM-09: mast type outside 0..5
    if (m_ppSelf)
        *m_ppSelf = this;
    float p[3];
    SimPosIn(p, obj, (sObject *)sub->target, 0);
    m_fExtTime = 1.0f / (m_fExtTime > 0.001f ? m_fExtTime : 0.001f);
    m_bVertical = obj->local.m[1][1] > 0.9f;
    if (m_bVertical) {
        m_fRetractedY = obj->local.t[1];
        if (m_fMaxHeight != 0)
            m_fMaxHeight *= 0.1f;
        else
            m_fMaxHeight = SimGeomMax(obj)[1] - SimGeomMin(obj)[1];
        m_fMaxHeight += m_fRetractedY;
        m_fRetractedHeight = ((p[1] + SimGeomMax(obj)[1]) - sub->m_vCenter[1]) * 10.0f + ((obj_Hydro *)sub)->m_fGCHeight;
        m_fExtendedHeight = (m_fMaxHeight - m_fRetractedY) * 10.0f + m_fRetractedHeight;
    } else {
        m_fRetractedY = SimAsin(obj->local.m[1][1]);
        m_fMaxHeight = 1.5707963f;
        m_fRetractedHeight = (p[1] - sub->m_vCenter[1]) * 10.0f + ((obj_Hydro *)sub)->m_fGCHeight;
        m_fExtendedHeight = SimGeomMax(obj)[1] * 10.0f + m_fRetractedHeight;
    }
    m_nSavedAirDepthBits = *(int *)&((unit_Submarine *)sub)->m_fAirDepth;
    return 0;
}

// FUNCTION: SH3SIM 0x1002ee90
void obj_Snorkel::SetTarget(float f)
{
    if (m_bVertical) {
        obj_Extensible::SetTarget(f);
        return;
    }
    float v = f < m_fCurrent ? 0.0f : (f > m_fCurrent ? 1.0f : m_fCurrent);
    m_fWanted = v;
    running = v != m_fCurrent;
}

// Move to the wanted fraction (slower with damage, *m_pBoundDamage): straight up, or swung up through the
// rotation; the submarine's snorkel depth (+0x34C) is the head's height once out.
// FUNCTION: SH3SIM 0x1002ef10
void obj_Snorkel::Update(float dt)
{
    sObject *obj = (sObject *)target;
    CSimUnit *sub = (CSimUnit *)m_Link.m_pTarget;
    running = SimApproach(&m_fCurrent, m_fWanted, (1.0f - *m_pBoundDamage) * m_fExtTime, dt);
    float h = (m_fMaxHeight - m_fRetractedY) * m_fCurrent + m_fRetractedY;
    if (m_bVertical) {
        obj->local.t[1] = h;
        if (m_fCurrent == 0) {
            ((unit_Submarine *)sub)->m_fAirDepth = m_fSavedAirDepth;
            return;
        }
    } else {
        obj->local.m[1][1] = obj->local.m[2][2] = fastsin(h);
        float c = fastcos(h);
        obj->local.m[2][1] = c;
        obj->local.m[1][2] = -c;
        if (m_fCurrent != 1.0f) {
            ((unit_Submarine *)sub)->m_fAirDepth = m_fSavedAirDepth;
            return;
        }
    }
    float g = GetHeight(true);
    ((unit_Submarine *)sub)->m_fAirDepth = m_fSavedAirDepth > g ? m_fSavedAirDepth : g;
}

// ---------------------------------------------------------------- CSimRotLink, CSimRotAngle (SimParts.h)
// (SimRotate is Submarine.cpp's 0x1000ba80, inlined here)
// FUNCTION: SH3SIM 0x1002f020
void CSimRotLink::Action(float)
{
    float c = *m_pCos;
    SimRotate(((sObject *)target)->local.m, m_nA, m_nB, *m_pSin, c);
}

// FUNCTION: SH3SIM 0x1002f070
void CSimRotAngle::Action(float)
{
    float c = fastcos(*m_pAngle);
    SimRotate(((sObject *)target)->local.m, m_nA, m_nB, fastsin(*m_pAngle), c);
}

// ---------------------------------------------------------------- obj_ConningTower
// FUNCTION: SH3SIM 0x1002f130
sRuntimeClass *obj_ConningTower::GetRuntimeClass()
{
    return &s_ConningTowerClass;
}

// The conning tower registers as the submarine's hull part (+0x49C, used for its wet area).
// FUNCTION: SH3SIM 0x1002f140
int obj_ConningTower::Init()
{
    if (CSimAttached::Init())
        return 1;
    if (!FindController(0, SUBMARINE_CLASSID, 0))
        return 1;
    m_ppSelf = &((unit_Submarine *)m_Link.m_pTarget)->m_pHull;
    if (m_ppSelf)
        *m_ppSelf = this;
    running = false;
    return 0;
}

// ---------------------------------------------------------------- obj_Pendulum
// FUNCTION: SH3SIM 0x1002f1a0
sRuntimeClass *obj_Pendulum::GetRuntimeClass()
{
    return &s_PendulumClass;
}

// The hull it hangs from (the target's, else the player's), a random stiffness from the pendulum's
// length (the geometry's depth) and the damping.
// FUNCTION: SH3SIM 0x1002f1b0
int obj_Pendulum::Init()
{
    if (!m_Link.m_pTarget && !FindController(0, 0x2DD7AA02, 0)
        && (!m_pGame || !FindController(m_pGame->m_player, 0x2DD7AA02, 0)))
        return 1;
    CSimUnit *h = (CSimUnit *)m_Link.m_pTarget;
    if (!h->m_bStarted) {
        ((sObject *)h->target)->Action(0);
        if (!h->m_bStarted)
            return 1;
    }
    sObject *obj = (sObject *)target;
    m_aPosVel[0] = obj->local.t[0] * 10.0f;
    m_aPosVel[1] = obj->local.t[1] * 10.0f;
    m_aPosVel[2] = obj->local.t[2] * 10.0f;
    h->GetPointVelocity(m_aPosVel, m_aPosVel);
    m_aPosVel[3] = m_aPosVel[4] = m_aPosVel[5] = 0;
    float k = SimRandom(1.0f, 2.0f) * 0.1f;
    m_bFirstStep = true;
    m_fStiffness = k / (float)fabs(SimGeomMin(obj)[1]);
    m_fDamping = (float)sqrt(m_fStiffness) * m_fDamping * 2.0f;
    m_fStiffness *= 9.81f;
    return 0;
}

// Swing with the hull's acceleration (in the hull's frame, scaled by g and limited to 1 g, plus
// the hull's up axis): the first step only aligns the pendulum, then a damped spring turns its
// up axis in steps of at most 0.1 s.
// FUNCTION: SH3SIM 0x1002f2f0
void obj_Pendulum::Update(float dt)
{
    CSimUnit *h = (CSimUnit *)m_Link.m_pTarget;
    sObject *obj = (sObject *)target;
    if (dt <= 0.0005f || *(float *)&h->m_nLastDt <= 0.0005f)    // (a NaN dt goes on, as 1.4b)
        return;
    float old[3];
    old[1] = m_aPosVel[1];
    old[0] = m_aPosVel[0];
    old[2] = m_aPosVel[2];
    float *v = m_aPosVel;
    v[0] = obj->local.t[0] * 10.0f;
    v[1] = obj->local.t[1] * 10.0f;
    v[2] = obj->local.t[2] * 10.0f;
    h->GetPointVelocity(v, v);
    float a[3];
    a[0] = v[0] - old[0];
    a[1] = v[1] - old[1];
    a[2] = v[2] - old[2];
    VectorInverseRotate(a, h->m_Frame.r.m, a);
    float k = 1.0f / (*(float *)&h->m_nLastDt * 9.81f);
    a[0] *= k;
    a[1] *= k;
    a[2] *= k;
    float *a2 = &a[2];
    float l2 = *a2 * *a2 + a[1] * a[1] + a[0] * a[0];
    if (l2 > 1.0f) {
        float y, l2m = l2;
        *(int *)&y = 0x5F3485BD - (*(int *)&l2m >> 1);
        y = (1.5f - y * y * l2 * 0.5f) * y;
        a[0] *= y;
        a[1] *= y;
        a[2] *= y;
    }
    a[0] += h->m_Frame.r.m[1][0];
    a[1] += h->m_Frame.r.m[1][1];
    a[2] += h->m_Frame.r.m[1][2];
    if (m_bFirstStep) {
        float z[3];
        z[0] = obj->local.m[0][2];
        z[1] = obj->local.m[1][2];
        z[2] = obj->local.m[2][2];
        GetMatrix(obj->local.m, a, z, (GetMatrixMode)3);
        m_bFirstStep = false;
        obj->local.flag = true;
        return;
    }
    MatrixTranspose(obj->local.m);
    float t = dt;
    if (t > 0.0005f) {
        float *w = &m_aPosVel[3];
        float *y = obj->local.m[1];
        do {
            float s = t < 0.1f ? t : 0.1f;
            float c[3];
            VectorialProduct(c, *(float (*)[3])y, a);
            float kk = m_fStiffness;
            float d = -m_fDamping;
            c[0] = d * w[0] + c[0] * kk;
            c[1] = d * w[1] + kk * c[1];
            c[2] = d * w[2] + kk * c[2];
            w[0] += c[0] * s;
            w[1] += c[1] * s;
            w[2] += c[2] * s;
            VectorialProduct(c, *(float (*)[3])w, *(float (*)[3])y);
            y[0] += c[0] * s;
            y[1] += c[1] * s;
            y[2] += c[2] * s;
            Normalize(*(float (*)[3])y, *(float (*)[3])y);
            t -= s;
        } while (t > 0.0005f);
    }
    VectorialProduct(obj->local.m[0], obj->local.m[2], obj->local.m[1]);
    Normalize(obj->local.m[0], obj->local.m[0]);
    VectorialProduct(obj->local.m[2], obj->local.m[1], obj->local.m[0]);
    Normalize(obj->local.m[2], obj->local.m[2]);
    MatrixTranspose(obj->local.m);
    obj->local.flag = true;
}
// FUNCTION: SH3SIM 0x10031c10
//   dynamic initializer ($E4)
// FUNCTION: SH3SIM 0x10032630
//   dynamic initializer ($E5)
// FUNCTION: SH3SIM 0x10032660
//   dynamic initializer ($E8)
// FUNCTION: SH3SIM 0x10032690
//   dynamic initializer ($E11)
