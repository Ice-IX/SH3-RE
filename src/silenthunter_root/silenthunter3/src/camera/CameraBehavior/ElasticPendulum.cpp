// ElasticPendulum.cpp - "CElasticPendulum" and "CMechPendulum" (CameraBehavior.act, __FILE__
// .\ElasticPendulum.cpp; EngAlloc lines 39-41 must stay).
#include <float.h>
#include <math.h>
#include "ElasticPendulum.h"
#include "../../Utils/UtilsMisc.h"
// (FollowPath.h is not included: CFollowPath's exported inlines start FollowPath.obj)
//

// FUNCTION: CAMERABEHAVIOR 0x10004830
float InvSqrt(float x)
{
    int i = 0x5F3485BD - (*(int *)&x >> 1);
    float r = *(float *)&i;
    return (1.5f - r * r * x * 0.5f) * r;
}

// The mechanical controller (another plugin's class 0x2DD74AF8): only what is used here.
struct CBMech : public sController
{
    bool  m_bActive;                // +0x40
    char  _pad[0x8C - 0x41];
    float m_Rot[3][3];              // +0x8C  its orientation (row 1 = up)
    virtual void v14(); virtual void v15(); virtual void v16(); virtual void v17(); virtual void v18();
    virtual void v19(); virtual void v20(); virtual void v21(); virtual void v22(); virtual void v23();
    virtual void v24(); virtual void v25();
    virtual void ToMech(float *out, float *in);     // slot 26
};

// Properties of "CElasticPendulum": Elasticity (k/mass, default 10), Dumper (damping, default
// 0.8, see ElasticPendulum.h for the formula), MaxAngle (deg from the Y axis, default 180).
// "CMechPendulum" has the same properties and takes its force from a mechanical controller.
// (These lines are line-number padding for the EngAlloc calls on lines 39-41.)
//
// FUNCTION: CAMERABEHAVIOR 0x10004860
CRuntimeElasticPendulum::CRuntimeElasticPendulum()
{
    ExportClass("CElasticPendulum", "CElasticPendulum Render Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("Elasticity", "float", "The k/mass constant", (void *)offsetof(CElasticPendulum, m_fElasticity), 4,
        new(__FILE__, __LINE__) CCopyProp("Dumper", "float", "The dumping coeficient C/mass constant [0..1]", (void *)offsetof(CElasticPendulum, m_fDumper), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxAngle", "float", "The maximum angle with Y axis", (void *)offsetof(CElasticPendulum, m_fMaxAngle), 4, 0))));
}
ENG_ASSERT_OFFSET(CElasticPendulum, m_fElasticity, 0x40);
ENG_ASSERT_OFFSET(CElasticPendulum, m_fDumper, 0x44);
ENG_ASSERT_OFFSET(CElasticPendulum, m_fMaxAngle, 0x48);
CRuntimeElasticPendulum g_ElasticPendulumClass;

// FUNCTION: CAMERABEHAVIOR 0x10004950
CElasticPendulum::CElasticPendulum(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_fElasticity = 10.0f;
    m_fDumper = 0.8f;
    m_fMaxAngle = 180.0f;
    m_pOwner = owner;
    float *a = m_vAngles; a[0] = a[1] = a[2] = 0;       // FITTED (rsw pass): zeros through float * locals
    float *v = m_vVel; v[0] = v[1] = v[2] = 0;          // stay behind the vptr/constant stores (ctor) and
    float *f = m_vForce; f[0] = f[1] = f[2] = 0;        // the float updates (Init), as in the original
    m_bInit = false;
    m_bAlign = false;
}

// FUNCTION: CAMERABEHAVIOR 0x100049f0
CElasticPendulum::CElasticPendulum(CElasticPendulum &other) : sController(other)
{
    m_fElasticity = other.m_fElasticity;
    m_fDumper = other.m_fDumper;
    m_fMaxAngle = other.m_fMaxAngle;
    m_pOwner = other.m_pOwner;
    m_vAngles[0] = m_vAngles[1] = m_vAngles[2] = 0;
    m_vForce[0] = m_vForce[1] = m_vForce[2] = 0;
    m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
    m_bInit = false;
    m_bAlign = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10004a50
sRuntimeClass *CElasticPendulum::GetRuntimeClass() { return &g_ElasticPendulumClass; }

// FUNCTION: CAMERABEHAVIOR 0x10004a60
inline void CElasticPendulum::Init()
{
    m_fDumper = 2.0f * sqrtf(m_fElasticity) * m_fDumper;
    m_fElasticity *= 9.81f;
    m_fMaxAngle *= 0.017453292f;
    float *v = m_vVel; v[0] = v[1] = v[2] = 0;
    float *a = m_vAngles; a[0] = a[1] = a[2] = 0;
    m_bInit = true;
}

// FUNCTION: CAMERABEHAVIOR 0x10004aa0
void CElasticPendulum::Reset()
{
    sController::Reset();
    m_vVel[0] = m_vVel[1] = m_vVel[2] = 0;
    m_vAngles[0] = m_vAngles[1] = m_vAngles[2] = 0;
    m_vForce[0] = m_vForce[1] = m_vForce[2] = 0;
}

// FUNCTION: CAMERABEHAVIOR 0x10004ad0
CRuntimeMechPendulum::CRuntimeMechPendulum()
{
    ExportClass("CMechPendulum", "A pendulum controller which works on a mechanical object", (RuntimeCategory)1000, 0);
}
CRuntimeMechPendulum g_MechPendulumClass;

// FUNCTION: CAMERABEHAVIOR 0x10004b20
CMechPendulum::CMechPendulum(sRuntimeInstance **list, sObject *owner) : CElasticPendulum(list, owner)
{
    m_pMech = 0;
    float *p = m_vPos; p[0] = p[1] = p[2] = 0;  // FITTED (rsw pass): the vptr store then precedes the zeros
}

// FUNCTION: CAMERABEHAVIOR 0x10004ba0
CMechPendulum::CMechPendulum(CMechPendulum &other) : CElasticPendulum(other)
{
    m_pMech = 0;
    float *p = m_vPos; p[0] = p[1] = p[2] = 0;  // FITTED (rsw pass): through a float *, as ShocksCollision's Mech ctor
}

// FUNCTION: CAMERABEHAVIOR 0x10004bd0
sRuntimeClass *CMechPendulum::GetRuntimeClass() { return &g_MechPendulumClass; }

// FUNCTION: CAMERABEHAVIOR 0x10004be0
sController *FindController(unsigned int id, sObject *obj, bool bRunning)
{
    for (; obj; obj = obj->parent) {
        sController *c;
        for (c = (sController *)obj->_unk_0xa0; c; c = (sController *)c->next)
            if (c->IsKindOf(id) && (!bRunning || c->running))
                return c;
        for (c = obj->controllers; c; c = (sController *)c->next)
            if (c->IsKindOf(id) && (!bRunning || c->running))
                return c;
    }
    return 0;
}

// FUNCTION: CAMERABEHAVIOR 0x10004d70
void CElasticPendulum::Action(float dt)
{
    if (!m_bInit)
        Init();
    sObject *obj = (sObject *)target;
    if (obj && !(dt <= FLT_MIN)) {     // NaN proceeds: test ah,41h / jnp (rsw pass)
    if (m_bAlign) {
        float z[3];
        obj->local.GetColumn(z, 2);
        GetMatrix(obj->local.m, m_vForce, z, (GetMatrixMode)3);
        m_bAlign = false;
    } else {
        float *an = m_vAngles; Transform3D &tr = obj->local;     // FITTED (rsw pass): an before &obj->local, loops of 3 below
        tr.ToRadAngles(m_vAngles, (AxisMode)1);
        for (float t = dt; t > 0.0005f; t -= dt) {
            dt = t < 0.033333335f ? t : 0.033333335f;
            float col[3], a[3];
            tr.GetColumn(col, 1);
            VectorialProduct(a, col, m_vForce);
            float k = m_fElasticity;
            a[0] *= k;
            a[1] *= k;
            a[2] *= k;
            float c = -m_fDumper;
            a[0] += c * m_vVel[0];
            a[1] += c * m_vVel[1];
            a[2] += c * m_vVel[2];
            for (int i3 = 0; i3 < 3; i3++) m_vVel[i3] += a[i3] * dt;
            m_vVel[1] = 0;
            for (int i4 = 0; i4 < 3; i4++) an[i4] += dt * m_vVel[i4];
            if (m_vAngles[0] > m_fMaxAngle) {
                m_vAngles[0] = m_fMaxAngle;
                m_vVel[0] = 0;
            } else if (m_vAngles[0] < -m_fMaxAngle) {
                m_vAngles[0] = -m_fMaxAngle;
                m_vVel[0] = 0;
            }
            if (m_vAngles[2] > m_fMaxAngle) {
                m_vAngles[2] = m_fMaxAngle;
                m_vVel[2] = 0;
            } else if (m_vAngles[2] < -m_fMaxAngle) {
                m_vAngles[2] = -m_fMaxAngle;
                m_vVel[2] = 0;
            }
            tr.SetRotation(m_vAngles[0], m_vAngles[1], m_vAngles[2], (AxisMode)1);
        }
    }
    obj->local.flag = true;
    m_vForce[0] = m_vForce[1] = m_vForce[2] = 0;
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10004fe0
void CMechPendulum::Init()
{
    sObject *obj = (sObject *)target;
    if (!obj || !m_pOwner || !m_pOwner->IsKindOf(GAMECAMERA_CLASSID))
        return;
    if (!m_pMech) {
        m_pMech = FindController(MECHCONTROLLER_CLASSID, obj, false);
        if (!m_pMech) {
            m_pMech = m_pOwner ? FindController(MECHCONTROLLER_CLASSID, FLD(sObject *, m_pOwner, 0x7F8), false) : 0;
            if (!m_pMech)
                WriteLog("CMechPendulum: Warning, no mechanical controller found for %s object and parents\n",
                         obj->name ? obj->name : "UNKNOWN");
        }
    }
    if (m_pMech) {
        if (!((CBMech *)m_pMech)->m_bActive) return;
        ScaleVector(m_vPos, obj->local.t, 10.0f);
        ((CBMech *)m_pMech)->ToMech(m_vPos, m_vPos);
    } else {
        m_vPos[0] = m_vPos[1] = m_vPos[2] = 0;
    }
    m_bAlign = true;
    CElasticPendulum::Init();

}

float InvSqrt(float x);
// The force for this frame: the object's displacement since the last frame (positions in 0.1 m,
// in the mechanical controller's frame) divided by dt * 9.81 and limited to length 1, plus the
// controller's up axis; without a mechanical controller just "up" (0, 1, 0).
// FUNCTION: CAMERABEHAVIOR 0x100050e0
void CMechPendulum::Action(float dt)
{
    if (!m_bInit)
        Init();
    sObject *obj;
    if (dt <= FLT_MIN || !(obj = (sObject *)target))   // test ah,41h / jnp
        return;
    float f[3]; float d[3];
    if (m_pMech) {
        float *pos = m_vPos;

        d[0] = pos[0];
        d[1] = pos[1];
        d[2] = pos[2];
        pos[0] = obj->local.t[0] * 10.0f;
        pos[1] = obj->local.t[1] * 10.0f;
        pos[2] = obj->local.t[2] * 10.0f;
        ((CBMech *)m_pMech)->ToMech(pos, pos);
        d[0] -= pos[0];
        d[1] -= pos[1];
        d[2] -= pos[2];
        VectorInverseRotate(d, ((CBMech *)m_pMech)->m_Rot, d);
        double s = 1.0f / (dt * 9.81f);   // double s, inv: kept on the x87 stack and popped (codegen-recipes item 32)
        d[0] *= s;
        d[1] *= s;
        d[2] *= s;
        float l = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (l > 1.0f) {
            double inv = InvSqrt(l);
            d[0] *= inv;
            d[1] *= inv;
            d[2] *= inv;
        }
        float *up = ((CBMech *)m_pMech)->m_Rot[1];
        f[0] = d[0] + up[0];
        f[1] = d[1] + up[1];
        f[2] = d[2] + up[2];
    } else {
        f[0] = 0;
        f[1] = 1.0f;
        f[2] = 0;
    }
    m_vForce[0] += f[0];
    m_vForce[1] += f[1];
    m_vForce[2] += f[2];
    CElasticPendulum::Action(dt);
}

// Header (ElasticPendulum.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x10004b00
// CRuntimeElasticPendulum::`scalar deleting destructor' (the ICF survivor of every CRuntimeProps-derived ??_G)
// FUNCTION: CAMERABEHAVIOR 0x100049b0
// CElasticPendulum::GetClassID (folded with CRuntimeElasticPendulum::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x100049c0
// CElasticPendulum::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10004b60
// CMechPendulum::GetClassID
// FUNCTION: CAMERABEHAVIOR 0x10004b70
// CMechPendulum::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10004c60
// CElasticPendulum::Clone
// FUNCTION: CAMERABEHAVIOR 0x10004c90
// CRuntimeElasticPendulum::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10004cc0
// CMechPendulum::Clone
// FUNCTION: CAMERABEHAVIOR 0x10004d10
// CRuntimeMechPendulum::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x1000b8e0
// dynamic initializer (cbr pass, gap2_unannot)
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
