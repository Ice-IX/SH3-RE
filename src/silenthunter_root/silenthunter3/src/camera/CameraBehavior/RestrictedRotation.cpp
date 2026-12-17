// RestrictedRotation.cpp - "RestrictedRotation" (CameraBehavior.act).
#include <math.h>
#include "RestrictedRotation.h"
#include "ElasticPendulum.h"
#include "../../Sim/Cannon.h"   // wpn_Cannon (CANNON_CLASSID): m_pGunBarrel, the barrel
#define RR_MIN(a, b) ((a) < (b) ? (a) : (b))
#define RR_MAX(a, b) ((a) > (b) ? (a) : (b))
#define RR_F(p) (*(float *)&(p))
#define RR_PI 3.1415925f

// RestrictedRotation: a look-around head for fixed viewpoints (e.g. an interior or bridge
// position).  Turn input (0xCE48E00F/10 azimuth, 0xCE48E011/12 elevation; p1 = float
// amount, 0.03 rad per unit) sets a target rate that the actual rate follows with a 0.1 s lag;
// azimuth and elevation are clamped to their Min/Max (degrees; defaults -180..180, -10..70).
// With "Targetable" a target object (0xCE48E026) is tracked in azimuth instead of the keys.
// "Tight" decides whether the view's up axis follows the parent or stays the world vertical
// (0xCE48E027 with p1 == 1 switches Tight off at run time).  On activation the angles are
// taken over from the current orientation (SetFromTarget).
// FUNCTION: CAMERABEHAVIOR 0x10008db0
CRuntimeRestrictedRotation::CRuntimeRestrictedRotation()
{
    ExportClass("RestrictedRotation", "RestrictedRotation Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CGroupProp("Azimunth", "The azimuth parameters", 0,
            new(__FILE__, __LINE__) CCopyProp("Min", "float", "Minimum value [deg]", (void *)offsetof(CRestrictedRotation, m_fAzMin), 4,
            new(__FILE__, __LINE__) CCopyProp("Max", "float", "Maxmum value [deg]", (void *)offsetof(CRestrictedRotation, m_fAzMax), 4, 0)),

        new(__FILE__, __LINE__) CGroupProp("Elevation", "The elevation parameters", 0,
            new(__FILE__, __LINE__) CCopyProp("Min", "float", "Minimum value [deg]", (void *)offsetof(CRestrictedRotation, m_fElMin), 4,
            new(__FILE__, __LINE__) CCopyProp("Max", "float", "Maxmum value [deg]", (void *)offsetof(CRestrictedRotation, m_fElMax), 4, 0)),

        new(__FILE__, __LINE__) CCopyProp("Tight", "bool", "The object tight with parent. False means it keeps world Y axe", (void *)offsetof(CRestrictedRotation, m_bTight), 1,
        new(__FILE__, __LINE__) CCopyProp("Targetable", "bool", "The object can look at a target", (void *)offsetof(CRestrictedRotation, m_bTargetable), 1, 0)))));
}
ENG_ASSERT_OFFSET(CRestrictedRotation, m_fAzMin, 0x70);
ENG_ASSERT_OFFSET(CRestrictedRotation, m_fAzMax, 0x74);
ENG_ASSERT_OFFSET(CRestrictedRotation, m_fElMin, 0x84);
ENG_ASSERT_OFFSET(CRestrictedRotation, m_fElMax, 0x88);
ENG_ASSERT_OFFSET(CRestrictedRotation, m_bTight, 0x99);
ENG_ASSERT_OFFSET(CRestrictedRotation, m_bTargetable, 0x98);
CRuntimeRestrictedRotation g_RestrictedRotationClass;

// FUNCTION: CAMERABEHAVIOR 0x10009000
CRestrictedRotation::CRestrictedRotation(sRuntimeInstance **list, sObject *) : sController(list)
{
    m_bTight = false;
    m_bTargetable = false;
    m_fAzInput = m_fAzSpeed = m_fAz = 0;
    m_fElInput = m_fElSpeed = m_fEl = 0;
    m_bInit = false;
    m_fAzMin = -180.0f;
    m_fAzMax = 180.0f;
    m_fElMin = -10.0f;
    m_fElMax = 70.0f;
}

// FUNCTION: CAMERABEHAVIOR 0x100090b0
CRestrictedRotation::CRestrictedRotation(CRestrictedRotation &other) : sController(other)
{
    m_fAzMin = other.m_fAzMin;
    m_fAzMax = other.m_fAzMax;
    m_fElMin = other.m_fElMin;
    m_fElMax = other.m_fElMax;
    m_bTight = other.m_bTight;
    m_bTargetable = other.m_bTargetable;
    m_fAzInput = m_fAzSpeed = m_fAz = 0;
    m_fElInput = m_fElSpeed = m_fEl = 0;
    m_bInit = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10009140
sRuntimeClass *CRestrictedRotation::GetRuntimeClass() { return &g_RestrictedRotationClass; }

// FUNCTION: CAMERABEHAVIOR 0x10009150
void CRestrictedRotation::Init()
{
    m_fAzSpeed = 0;
    m_fAzInput = 0;
    m_fElSpeed = 0;
    m_fElInput = 0;
    m_fAzMin *= 0.017453292f;
    m_fAzMax *= 0.017453292f;
    m_fElMin *= 0.017453292f;
    m_fElMax *= 0.017453292f;
    m_fAz *= 0.017453292f;
    m_fEl *= 0.017453292f;
}

// FUNCTION: CAMERABEHAVIOR 0x100091d0
void CRestrictedRotation::Action(float dt)
{
    if (!target)
        return;
    if (!m_bInit) {
        Init();
        m_bInit = true;
    }
    if (GetTimeCompr((E_TimeCompr)0x12) > GetTimeCompr((E_TimeCompr)1))
        dt /= GetTimeCompr((E_TimeCompr)0x12);
    sObject *obj = (sObject *)target;
    sObject *parent = obj->parent;
    float up[3];
    up[0] = 0;
    up[1] = 1.0f;
    up[2] = 0;
    if (!m_bTight) {
        up[0] = parent->world.m[1][0];
        up[1] = parent->world.m[1][1];
        up[2] = parent->world.m[1][2];
    }
    float z[3];
    parent->local.GetColumn(z, 2);
    GetMatrix(obj->local.m, up, z, (GetMatrixMode)3);
    sRefTarget *t = m_Target.Get();
    if (t) {
        float d[3];
        VectorInverseTransform(d, parent->world, ((sObject *)t)->world.t);
        m_fAz = (float)atan2(d[0], -d[2]) + RR_PI;
    }
    float k = RR_MIN(dt * 10.0f, 1.0f);


    m_fAzSpeed = (m_fAzInput - m_fAzSpeed) * k + m_fAzSpeed;
    m_fAz += m_fAzSpeed;
    m_fAz = m_fAz < -RR_PI ? m_fAz + 2 * RR_PI : (m_fAz > RR_PI ? m_fAz - 2 * RR_PI : m_fAz);

    m_fAz = RR_MIN(RR_MAX(m_fAz, m_fAzMin), m_fAzMax);
    m_fAzInput = 0;
    m_fElSpeed = (m_fElInput - m_fElSpeed) * k + m_fElSpeed;
    m_fEl += m_fElSpeed;
    m_fEl = RR_MIN(RR_MAX(m_fEl, m_fElMin), m_fElMax);
    m_fElInput = 0;
    obj->local.Rotate(1, m_fAz, 1);
    obj->local.Rotate(0, m_fEl, 1);
    obj->local.flag = true;
}

// FUNCTION: CAMERABEHAVIOR 0x100094c0
void CRestrictedRotation::SetFromTarget()
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    float a[3];
    a[0] = 0;
    a[1] = 1.0f;
    a[2] = 0;
    sController *c = FindController(0x3657B05F, obj, false);
    if (c) {
        Transform3D t;
        if (!m_bTight) {
            float *r = obj->parent->world.m[1];
            a[0] = r[0];
            a[1] = r[1];
            a[2] = r[2];
        }
        float z[3];
        ((sObject *)((wpn_Cannon *)c)->m_pGunBarrel)->world.GetColumn(z, 2);
        GetMatrix(t.m, a, z, (GetMatrixMode)3);
        t.ToRadAngles(a, (AxisMode)4);
    } else
        obj->local.ToRadAngles(a, (AxisMode)3);
    m_fAz = a[1];
    m_fEl = a[0];
}

// FUNCTION: CAMERABEHAVIOR 0x100095a0
int CRestrictedRotation::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (!running)
        return 0;
    switch (msg) {
    case 0xCE48E005:
        SetFromTarget();
        return 0;
    case 0xCE48E00F:
        if (m_Target.Get())
            break;
        m_fAzInput = RR_F(p1) * 0.03f;
        return *(int *)&m_fAz;
    case 0xCE48E010:
        if (m_Target.Get())
            break;
        m_fAzInput = RR_F(p1) * -0.03f;
        return *(int *)&m_fAz;
    case 0xCE48E011:
        m_fElInput = RR_F(p1) * 0.03f;
        return *(int *)&m_fEl;
    case 0xCE48E012:
        m_fElInput = RR_F(p1) * -0.03f;
        return *(int *)&m_fEl;
    case 0xCE48E025:
        return *(int *)&m_fAz;
    case 0xCE48E026:
        if (!m_bTargetable)
            break;
        m_Target.Assign((sRefTarget *)p1, 0, 0, 0);
        return 0;
    case 0xCE48E027:
        m_bTight = p1 != 1;
        return 0;
    case 0xCE48E02B:
        m_fEl = 0;
        m_fAz = 0;
    }
    return 0;
}

// Header (RestrictedRotation.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10008ff0
// CRestrictedRotation::GetClassID (folded with the runtime class's)
// FUNCTION: CAMERABEHAVIOR 0x10009080
// CRestrictedRotation::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10009410
// CRestrictedRotation::Clone
// FUNCTION: CAMERABEHAVIOR 0x10009440
// CRuntimeRestrictedRotation::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10009480
// CRestrictedRotation::`scalar deleting destructor'
