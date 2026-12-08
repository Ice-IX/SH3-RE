// FreeMove.cpp - "FreeMove", the exported CFreeMove (CameraBehavior.act, __FILE__ .\FreeMove.cpp; EngAlloc lines 30-39 must stay).
#include <string.h>
#include <math.h>
#include "FreeMove.h"
#include "../../Utils/utlObject.h"
#include "../../Stability/Stability.h"
#define FM_MIN(a, b) ((a) < (b) ? (a) : (b))
#define FM_MAX(a, b) ((a) > (b) ? (a) : (b))
#define FM_CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
inline float FastInverse0(float x) { *(int *)&x = 0x7EF0D000 - *(int *)&x; return x; }     struct sFindInterface : public sVirtual   // Asks the objects of a hierarchy for an interface (answer to message m_nID).
{
    unsigned int m_nID;
    sFindInterface(unsigned int id) { m_nID = id; }
    virtual int Message(int msg, unsigned int p1, unsigned int p2)
    { return p1 ? ((sVirtual *)p1)->Message(m_nID, 0, 0) : 0; }
};
struct IHeightLimit { virtual void Limit(float *out, float *in) = 0; };    // slot 0 (name not attested)

inline void FM_Copy(float *o, float *v) { for (int i = 0; i < 3; i++) o[i] = v[i]; } inline void FM_Zero(float *v) { v[0] = v[1] = v[2] = 0; }          // FITTED (cps): vector helpers
inline void FM_Scale(float *v, float s) { for (int i = 0; i < 3; i++) v[i] *= s; } inline void FM_Add(float *o, float *v) { for (int i = 0; i < 3; i++) o[i] += v[i]; }
inline void FM_Mul(float *o, float s, float *v) { for (int i = 0; i < 3; i++) o[i] = s * v[i]; } inline void FM_Lerp(float *v, float *t, float k) { for (int i = 0; i < 3; i++) v[i] = (t[i] - v[i]) * k + v[i]; }
// FUNCTION: CAMERABEHAVIOR 0x10006920
CRuntimeFreeMove::CRuntimeFreeMove()
{
    ExportClass("FreeMove", "Free Move", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("MoveSpeed", "float?=3", "The speed of movement [m/s]", (void *)offsetof(CFreeMove, m_fMoveSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("MoveInertia", "float?=0.05", "The inertia of movement", (void *)offsetof(CFreeMove, m_fMoveInertia), 4,
        new(__FILE__, __LINE__) CCopyProp("MoveRun", "float?=7", "The Coeficient to apply on movement in run mode [m/s]", (void *)offsetof(CFreeMove, m_fMoveRun), 4,
        new(__FILE__, __LINE__) CCopyProp("RotationSpeed", "float?=120", "The angular speed [deg/s]", (void *)offsetof(CFreeMove, m_fRotSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("RotationInertia", "float?=0.2", "The inertia of rotation", (void *)offsetof(CFreeMove, m_fRotInertia), 4,
        new(__FILE__, __LINE__) CCopyProp("RotationRun", "float?=2", "The Coeficient to apply on rotation in run mode", (void *)offsetof(CFreeMove, m_fRotRun), 4,
        new(__FILE__, __LINE__) CCopyProp("InclAngle", "float?=0", "The maximum angle with the vertical [deg]", (void *)offsetof(CFreeMove, m_fInclAngle), 4,
        new(__FILE__, __LINE__) CCopyProp("InclInertia", "float?=0", "The inertia of inclination from vertical", (void *)offsetof(CFreeMove, m_fInclInertia), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxAngle", "float", "Maximum rotation angle arround X axe [deg]", (void *)offsetof(CFreeMove, m_fMaxAngle), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxHeight", "float", "Maximum height of for the camera [m]", (void *)offsetof(CFreeMove, m_fMaxHeight), 4, 0)))))))))));
}
ENG_ASSERT_OFFSET(CFreeMove, m_fMoveSpeed, 0x40);
ENG_ASSERT_OFFSET(CFreeMove, m_fMoveInertia, 0x44);
ENG_ASSERT_OFFSET(CFreeMove, m_fMoveRun, 0x48);
ENG_ASSERT_OFFSET(CFreeMove, m_fRotSpeed, 0x4c);
ENG_ASSERT_OFFSET(CFreeMove, m_fRotInertia, 0x50);
ENG_ASSERT_OFFSET(CFreeMove, m_fRotRun, 0x54);
ENG_ASSERT_OFFSET(CFreeMove, m_fInclAngle, 0x58);
ENG_ASSERT_OFFSET(CFreeMove, m_fInclInertia, 0x5c);
ENG_ASSERT_OFFSET(CFreeMove, m_fMaxAngle, 0x60);
ENG_ASSERT_OFFSET(CFreeMove, m_fMaxHeight, 0x68);
CRuntimeFreeMove g_FreeMoveClass;

// FUNCTION: CAMERABEHAVIOR 0x10006c10
unsigned int CFreeMove::GetClassID() { return FREEMOVE_CLASSID; }

// FUNCTION: CAMERABEHAVIOR 0x10006c50
CFreeMove::~CFreeMove() {}

// FUNCTION: CAMERABEHAVIOR 0x10006c60
sRuntimeClass *CFreeMove::GetRuntimeClass() { return &g_FreeMoveClass; }

// FUNCTION: CAMERABEHAVIOR 0x10006d30
CFreeMove::CFreeMove(sRuntimeInstance **list, sObject *) : sController(list)
{
    m_fMoveSpeed = 3.0f;
    m_fMoveInertia = 0.05f;
    m_fMoveRun = 7.0f;
    m_fRotSpeed = 120.0f;
    m_fRotInertia = 0.2f;
    m_fRotRun = 2.0f;
    m_fInclAngle = 0;
    m_fInclInertia = 0;
    m_fMaxAngle = 90.0f;
    m_fMaxHeight = 10000.0f;
    m_bInit = false;
    m_b64 = false;
    m_pRef = 0;
    FM_Zero(m_vMove);
    FM_Zero(m_vRot);
    m_fSpeedCoef = 1.0f;
}

// FUNCTION: CAMERABEHAVIOR 0x10006dd0
CFreeMove::CFreeMove(CFreeMove &other) : sController(other)
{
    m_fMoveSpeed = other.m_fMoveSpeed;
    m_fMoveInertia = other.m_fMoveInertia;
    m_fMoveRun = other.m_fMoveRun;
    m_fRotSpeed = other.m_fRotSpeed;
    m_fRotInertia = other.m_fRotInertia;
    m_fRotRun = other.m_fRotRun;
    m_fInclAngle = other.m_fInclAngle;
    m_fInclInertia = other.m_fInclInertia;
    m_fMaxAngle = other.m_fMaxAngle;
    m_fMaxHeight = other.m_fMaxHeight;
    m_bInit = false;
    m_b64 = false;
    m_pRef = 0;
    m_vMove[0] = m_vMove[1] = m_vMove[2] = 0;
    m_vRot[0] = m_vRot[1] = m_vRot[2] = 0;
    m_fSpeedCoef = 1.0f;
}

// FUNCTION: CAMERABEHAVIOR 0x10006e70
void CFreeMove::Initialize()
{
    FM_Zero(m_vVel);
    FM_Zero(m_vRotVel);
    sObject *obj = (sObject *)target;
    if (m_pRef) {
        FM_Copy(m_vPos, m_pRef->world.t);
        m_vPos[1] = FM_MAX(1.0f, STAB_SEL(m_pRef->geometry ? FLD(float, m_pRef->geometry, 0x80) : 0.0f, FLD(float, m_pRef->geometry, 0x80)) + m_vPos[1] + 0.3f);     // GD-16: a reference object without geometry
        FM_Copy(obj->world.t, m_vPos);
        sObject *parent = obj->parent;
        memcpy(obj->world.m, m_pRef->world.m, sizeof(obj->world.m));
        if (parent)
            WorldToLocal(obj->local, obj->world, parent->world);
        m_pRef->local.ToRadAngles(m_vAngles, (AxisMode)3);
    } else {
        m_vPos[0] = obj->local.t[0];
        m_vPos[1] = obj->local.t[1];
        m_vPos[2] = obj->local.t[2];
        obj->local.ToRadAngles(m_vAngles, (AxisMode)3);
    }
    m_vMove[0] = m_vMove[1] = m_vMove[2] = 0;
    m_vRot[0] = m_vRot[1] = m_vRot[2] = 0;
    m_fSpeedCoef = 1.0f;
}

#define FM_F(p) (*(float *)&(p))
// Camera messages: 0xCE48E005 activation (p1 != 0: start from scratch), 0xCE48E004 stop,
// 0xCE48E007 jump to the reference object p1 (its position, raised to just above its
// geometry, and its orientation), and the input messages (p1 = float amount, p2 = run):
//   0xCE48E013 / 14  forward / back        0xCE48E015 / 16  left / right
//   0xCE48E017 / 18  up / down             0xCE48E019 / 1A  yaw + / -
//   0xCE48E01B / 1C  pitch + / -
// Input accumulates until the next Action consumes it.
// FUNCTION: CAMERABEHAVIOR 0x10006fe0
int CFreeMove::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0xCE48E005:
        if (p1)
            Initialize();
        Reset();
        return 0;
    case 0xCE48E004:
        Stop();
        return 0;
    case 0xCE48E007:
        m_pRef = (sObject *)p1;
        Initialize();
        return 0;
    case 0xCE48E013: m_vMove[2] += FM_F(p1); if (p2) m_fSpeedCoef = m_fMoveRun; return 0;
    case 0xCE48E014: m_vMove[2] -= FM_F(p1); if (p2) m_fSpeedCoef = m_fMoveRun; return 0;
    case 0xCE48E015: m_vMove[0] -= FM_F(p1); if (p2) m_fSpeedCoef = m_fMoveRun; return 0;
    case 0xCE48E016: m_vMove[0] += FM_F(p1); if (p2) m_fSpeedCoef = m_fMoveRun; return 0;
    case 0xCE48E017: m_vMove[1] += FM_F(p1); if (p2) m_fSpeedCoef = m_fMoveRun; return 0;
    case 0xCE48E018: m_vMove[1] -= FM_F(p1); if (p2) m_fSpeedCoef = m_fMoveRun; return 0;
    case 0xCE48E019: m_vRot[1] += FM_F(p1); return 0;
    case 0xCE48E01A: m_vRot[1] -= FM_F(p1); return 0;
    case 0xCE48E01B: m_vRot[0] += FM_F(p1); return 0;
    case 0xCE48E01C: m_vRot[0] -= FM_F(p1); return 0;
    }
    return 0;
}

// FUNCTION: CAMERABEHAVIOR 0x100071f0
static sRuntimeInstance *FindInterface(sObject *obj, int depth)
{
    sFindInterface f(0x1651784D);
    return utl::FullHSweep::Sweep(obj, &f, 0, depth);
}

// FUNCTION: CAMERABEHAVIOR 0x100072b0
void CFreeMove::Action(float dt)
{
    if (!target)
        return;
    if (!m_bInit) {
        Initialize();
        m_bInit = true;
        return;
    }
    if (GetTimeCompr((E_TimeCompr)0x12) > GetTimeCompr((E_TimeCompr)1))
        dt /= GetTimeCompr((E_TimeCompr)0x12);
    float d[3];
    d[0] = m_vMove[0];
    d[1] = m_vMove[1];
    d[2] = m_vMove[2];
    sObject *obj = (sObject *)target;
    float len = Normalize(d, d);
    float s = m_fMoveSpeed * m_fSpeedCoef;
    FM_Scale(d, s);
    float k = FM_MIN(FastInverse0(m_fMoveInertia) * dt, 1.0f);
    FM_Lerp(m_vVel, d, k);
    FM_Mul(d, dt, m_vVel);
    if (len != 0 || sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) > 0.0001f)
        TransformPoint(obj->local.t, &obj->local, d);
    FM_Copy(d, m_vRot);
    float r = m_fRotSpeed * 0.017453292f;
    d[0] *= r; d[1] *= r; d[2] *= r;      // d[0] with r still in st(0), d[1], d[2] with the stored r (the original's rounding)
    k = FM_MIN(FastInverse0(m_fRotInertia) * dt, 1.0f);
    FM_Lerp(m_vRotVel, d, k);
    FM_Mul(d, dt, m_vRotVel);
    obj->local.ToRadAngles(m_vAngles, (AxisMode)3);
    FM_Add(m_vAngles, d);
    float q = m_vRotVel[1] / (m_fRotRun * (m_fRotSpeed * 0.017453292f));
    if (!(fabsf(q) < 1.0f))
        q = (float)(q < 0 ? -1 : 1);
    float t = -((m_fInclAngle * 0.017453292f) * q);
    k = FM_MIN(FastInverse0(m_fInclInertia) * dt, 1.0f);
    float x = m_vAngles[0];
    float a = m_vAngles[2];
    m_vAngles[2] = (t - a) * k + a;
    float hi = DegToRad(m_fMaxAngle), lo = -hi;
    m_vAngles[0] = FM_CLAMP(x, lo, hi);
    obj->local.SetRotation(m_vAngles[0], m_vAngles[1], m_vAngles[2], (AxisMode)3);
    if (m_fMaxHeight * 0.1f < obj->local.t[1]) {
        IHeightLimit *h = (IHeightLimit *)FindInterface(obj, 0x1C);
        if (h) {
            float v[3];
            v[1] = m_fMaxHeight * 0.1f - obj->local.t[1];
            v[0] = 0;
            v[2] = 0;
            h->Limit(v, v);
            obj->local.t[0] += v[0];
            obj->local.t[1] += v[1];
            obj->local.t[2] += v[2];
        } else
            obj->local.t[1] = m_fMaxHeight * 0.1f;
    }
    obj->local.flag = true;
    m_vMove[0] = m_vMove[1] = m_vMove[2] = 0;
    m_vRot[0] = m_vRot[1] = m_vRot[2] = 0;
    m_fSpeedCoef = 1.0f;
}

// Header (FreeMove.h, Utils) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100067c0
// CFreeMove::IsKindOf (exported inline: emitted with the class definition, first in the object)
// FUNCTION: CAMERABEHAVIOR 0x100067f0
// CFreeMove::operator= (implicit, exported)
// FUNCTION: CAMERABEHAVIOR 0x10006c20
// CRuntimeFreeMove::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10006c70
// sFindInterface::Message
// FUNCTION: CAMERABEHAVIOR 0x10006ca0
// CFreeMove::`vector deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10007240
// CFreeMove::Clone
// FUNCTION: CAMERABEHAVIOR 0x10007270
// CRuntimeFreeMove::CreateInstance
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
