// AxisRotation.cpp - "AxisRotation" and its configurator "AxisRotationCfg" (CameraBehavior.act,
// __FILE__ .\AxisRotation.cpp; EngAlloc lines 14 and 26-33 must stay).
#include <stdio.h>
#include "../../Utils/TRuntime.h"   // (the original included it by the absolute path e:\ubi_projects\...\utils\TRuntime.H)
#include "AxisRotation.h"

// FUNCTION: CAMERABEHAVIOR 0x10001a00
template <>
AxisRotationCfg::Base::RuntimeClass::RuntimeClass()
{
    static char szInfo[128];
    static char szName[64];
    sprintf(szName, "%sCfg", name); sprintf(szInfo, "Parameters configurator for %s", name);
    ExportClass(szName, szInfo, (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("InstaceOccurence", "int", "The instance occurrence to be configured; 0 = all ocurrences", (void *)0x118, 4, 0));
    m_pProps->m_pChild->m_pOffset = (void *)0x50;
}
template <> AxisRotationCfg::Base::RuntimeClass AxisRotationCfg::Base::rtClass AXISROTATION_RTCLASS_INIT;   // AxisRotation turns its object about one local axis ("Axe") at up to RotationSpeed deg/s, optionally on a circle of "Radius" around the start point and between Min/Max degrees.
#include "../../Stability/Stability.h"
STAB_SWITCH(FixAxisRotationReset, 1)    // GD-12
// FUNCTION: CAMERABEHAVIOR 0x100014d0
CRuntimeAxisRotation::CRuntimeAxisRotation()
{
    ExportClass("AxisRotation", "AxisRotation Action Controller.", (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("RotationSpeed", "float", "The angular speed [deg/s]", (void *)offsetof(CAxisRotation, m_fSpeed), 4,
        new(__FILE__, __LINE__) CCopyProp("RotationInertia", "float", "The inertia of rotation", (void *)offsetof(CAxisRotation, m_fInertia), 4,
        new(__FILE__, __LINE__) CCopyProp("Radius", "float", "The radius of circle to move around [m]", (void *)offsetof(CAxisRotation, m_fRadius), 4,
        new(__FILE__, __LINE__) CGroupProp("Angles", "The minimum and maximum angles. Specify [0, 0] for unrestricted rotation", 0,
            new(__FILE__, __LINE__) CCopyProp("Min", "float", "Minimum value [deg]", (void *)0x50, 4,
            new(__FILE__, __LINE__) CCopyProp("Max", "float", "Maxmum value [deg]", (void *)0x54, 4, 0)),

        new(__FILE__, __LINE__) CCopyProp("Axe", "enum{X=0, Y=1, Z=2}", "The local axe to rotate around", (void *)offsetof(CAxisRotation, m_nAxe), 4, 0))))));
}
ENG_ASSERT_OFFSET(CAxisRotation, m_fSpeed, 0x44);
ENG_ASSERT_OFFSET(CAxisRotation, m_fInertia, 0x48);
ENG_ASSERT_OFFSET(CAxisRotation, m_fRadius, 0x4c);
ENG_ASSERT_OFFSET(CAxisRotation, m_nAxe, 0x58);
CRuntimeAxisRotation g_AxisRotationClass;
bool CAxisRotation::IsKindOf(unsigned int id) { return id == AXISROTATION_CLASSID || sController::IsKindOf(id); }
// FUNCTION: CAMERABEHAVIOR 0x10001720
sRuntimeClass *CAxisRotation::GetRuntimeClass() { return &g_AxisRotationClass; }

// Camera messages (forwarded by the camera manager to the active camera's controllers):
//   0xCE48E005 camera activated -> Reset          0xCE48E004 deactivated -> Stop
//   0xCE48E011 / 0xCE48E012  rotate input +/- on the X slot (p1: float amount, halved)
//   0xCE48E00F / 0xCE48E010  rotate input +/- on the Y slot
//   0xCE48E00E  p1 != 0: Reset (resume), 0: Stop      0xCE48E02B  angle back to 0
// The input is only taken while the controller runs and input key 2 is not held (which key
// that is in the game's binding is not known).
// FUNCTION: CAMERABEHAVIOR 0x10001730
int CAxisRotation::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0xCE48E005:
        Reset();
        return 0;
    case 0xCE48E011:
        if (running && sInput::Input->keys[2] == 0.0f)
            m_vInput[0] = *(float *)&p1 * 0.5f;
        return 0;
    case 0xCE48E012:
        if (running && sInput::Input->keys[2] == 0.0f)
            m_vInput[0] = *(float *)&p1 * -0.5f;
        return 0;
    case 0xCE48E00F:
        if (running && sInput::Input->keys[2] == 0.0f)
            m_vInput[1] = *(float *)&p1 * 0.5f;
        return 0;
    case 0xCE48E010:
        if (running && sInput::Input->keys[2] == 0.0f)
            m_vInput[1] = *(float *)&p1 * -0.5f;
        return 0;
    case 0xCE48E00E:
        if (!p1) {
            Stop(); return 0;   // sw2 pass: the Stop arm first; Reset() is then cross-jumped into E005's copy, as in the original
        }
        Reset(); return 0;
    case 0xCE48E004:
        Stop();
        return 0;
    case 0xCE48E02B:
        m_fAngle = 0;
        return 0;
    }
    return 0;
}

// out = rotation part of tr * v
// FUNCTION: CAMERABEHAVIOR 0x100018c0
void RotatePoint(float *out, Transform3D *tr, float *v)
{
    float x = tr->m[0][0] * v[0] + tr->m[0][1] * v[1] + tr->m[0][2] * v[2];
    float y = tr->m[1][0] * v[0] + tr->m[1][1] * v[1] + tr->m[1][2] * v[2];
    float z = tr->m[2][0] * v[0] + tr->m[2][1] * v[1] + tr->m[2][2] * v[2];
    out[2] = z; out[0] = x; out[1] = y;
}

// After the first Action the angles/speed are held in radians and the radius in metres; when
// the properties are saved (GetData) they are converted back to the editor units (degrees,
// 0.1 m) for the copy and restored afterwards.
// FUNCTION: CAMERABEHAVIOR 0x10001920
char *CAxisRotation::GetData(int what, int *size)
{
    if (m_bInit) {
        m_fMin *= 57.295784f;
        m_fMax *= 57.295784f;
        m_fSpeed *= 57.295784f;
        m_fRadius *= 10.0f;
    }
    char *data = sRuntimeInstance::GetData(what, size);
    if (m_bInit) {
        m_fMin *= 0.017453292f;
        m_fMax *= 0.017453292f;
        m_fSpeed *= 0.017453292f;
        m_fRadius *= 0.1f;
    }
    return data;
}

// FUNCTION: CAMERABEHAVIOR 0x100019b0
void ScaleVector(float *out, float *v, float s)
{
    out[0] = s * v[0];
    out[1] = s * v[1];
    out[2] = s * v[2];
}

// FUNCTION: CAMERABEHAVIOR 0x10001ac0
CAxisRotation::CAxisRotation(sRuntimeInstance **list, sObject *) : sController(list)
{
    m_fSpeed = 120.0f;
    m_fInertia = 0.1f;
    m_fRadius = 0;
    m_fMin = 0;
    m_fMax = 0;
    m_nAxe = 0;
    m_Tr.Init(true, true);
    float *v = m_vInput; v[0] = v[1] = v[2] = 0;      // FITTED (rsw pass): zeros through float * locals
    m_fAngle = 0;
    float *o = m_vOffset; o[0] = o[1] = o[2] = 0;
    m_bInit = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10001b70
CAxisRotation::CAxisRotation(CAxisRotation &other) : sController(other)
{
    m_fSpeed = other.m_fSpeed;
    m_fInertia = other.m_fInertia;
    m_fRadius = other.m_fRadius;
    m_fMin = other.m_fMin;
    m_fMax = other.m_fMax;
    m_nAxe = other.m_nAxe;
    m_Tr.Init(true, true);
    float *v = m_vInput; v[0] = v[1] = v[2] = 0;
    m_fAngle = 0;
    float *o = m_vOffset; o[0] = o[1] = o[2] = 0;
    m_bInit = false;
}

#define AR_MIN(a, b) ((a) < (b) ? (a) : (b))   // FITTED (cbr pass): AR_MIN, ArAdd, ArCopy, the function-scope v/a arrays of Action
inline void ArAdd(float *d, float *s) { d[0] += s[0]; d[1] += s[1]; d[2] += s[2]; } inline void ArCopy(float *d, float *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }   // FITTED
inline float FastInverse(float x)
{
    int i = 0x7EF0D000 - *(int *)&x;
    float r = *(float *)&i;
    return (2.0f - r * x) * r;
}

// Per frame.  First call: unit conversion (see GetData), start transform saved, and with a
// Radius the object is moved back by Radius along its horizontal forward (Z) axis so that it
// orbits the start point.  Then the angular speed follows the input with a first-order lag:
// speed += (input * RotationSpeed - speed) * min(dt / RotationInertia, 1) (dt is divided by the
// time compression when that is above 1).  The angle advances by speed / 30 per frame (a
// fixed 30 Hz step, not dt), is clamped to [Min, Max] unless Min == Max, and is written into
// the object's Euler angles; with a Radius the position is re-derived from the start point.
// The input is consumed (zeroed) every frame, so the keys must keep sending it.
// FUNCTION: CAMERABEHAVIOR 0x10001c00
void CAxisRotation::Action(float dt)
{
    sObject *obj = (sObject *)target; float v[3], a[3];
    if (!m_bInit) {
        if (!obj) {
            Remove();
            DeleteMe();
            return;
        }
        m_fMin *= 0.017453292f;
        m_fMax *= 0.017453292f;
        m_fSpeed *= 0.017453292f;
        m_fRadius *= 0.1f;
        if (STAB_SEL(m_nAxe > 2, m_nAxe > 3))     // GD-11: Axe 3 indexed past v[3], m_vInput[3] and the local a[3]
            m_nAxe = 0;
        m_Tr = obj->local;
        m_fCurSpeed = 0;
        if (m_fInertia == 0.0f)
            m_fInertia = 0.1f;
        if (m_fRadius != 0.0f) {

            obj->local.GetColumn(v, 2);
            v[1] = 0;
            FastNormalize(v, v);
            float r = -m_fRadius;
            ScaleVector(v, v, r);
            ArAdd(obj->local.t, v);
            obj->local.flag = true;
            ArCopy(m_vOffset, v);




        }

        obj->local.ToRadAngles(v, (AxisMode)3);
        m_fAngle = v[m_nAxe];
        m_bInit = true;
    }
    if (GetTimeCompr((E_TimeCompr)0x12) > GetTimeCompr((E_TimeCompr)1))
        dt /= GetTimeCompr((E_TimeCompr)0x12);
    float s = m_vInput[m_nAxe] * m_fSpeed; float k = AR_MIN(FastInverse(m_fInertia) * dt, 1.0f);   // the minimum evaluates its argument twice
    float c = m_fCurSpeed; m_fCurSpeed = c + (s - c) * k;
    float step = m_fCurSpeed * (1.0f / 30.0f);
    if (step != 0.0f) {

        if (m_fRadius != 0.0f) {
            v[0] = m_Tr.t[0] - obj->local.t[0];
            v[1] = m_Tr.t[1] - obj->local.t[1];
            v[2] = m_Tr.t[2] - obj->local.t[2];
            FastNormalize(v, v);
            double r = m_fRadius;   // double: kept on the x87 stack and popped (codegen-recipes item 32)
            v[0] = r * v[0]; v[1] = r * v[1]; v[2] = r * v[2];
            ArAdd(obj->local.t, v);


            VectorInverseRotate(v, obj->local.m, v);
        }
        m_fAngle = step + m_fAngle;
        if (m_fMin != m_fMax) {
            float x = m_fAngle, lo = m_fMin, hi = m_fMax;
            m_fAngle = x < lo ? lo : (x > hi ? hi : x);


        }

        obj->local.ToRadAngles(a, (AxisMode)3);
        a[m_nAxe] = m_fAngle;
        obj->local.SetRotation(a[0], a[1], a[2], (AxisMode)3);
        if (m_fRadius != 0.0f) {
            RotatePoint(v, &obj->local, v);
            obj->local.t[0] -= v[0];
            obj->local.t[1] -= v[1];
            obj->local.t[2] -= v[2];
        }
        obj->local.flag = true;
        m_vInput[0] = m_vInput[1] = m_vInput[2] = 0;
    }
}

// FUNCTION: CAMERABEHAVIOR 0x10001fe0
int CAxisRotation::Load(char *data, int size)
{
    int r = sRuntimeInstance::Load(data, size);
    if (m_bInit) {
        sObject *obj = (sObject *)target;
        for (int k = 0; k < 3; k++)     // a loop of 3 (item 37): the flag store follows the third fstp
            obj->local.t[k] -= m_vOffset[k];

        obj->local.flag = true;
        obj->UpdateMatrix(1);
    }
    m_bInit = false;
    return r;
}

// FUNCTION: CAMERABEHAVIOR 0x10002050
void CAxisRotation::Reset()
{
    sController::Reset();
    sObject *obj = (sObject *)target;
    if (obj) {
        float v[3];
        obj->local.ToRadAngles(v, (AxisMode)3);
        m_fAngle = v[STAB_SEL(m_nAxe > 2 ? 0 : m_nAxe, m_nAxe)];     // GD-11: Reset runs before Action clamps Axe
        // GD-12 (B, FixAxisRotationReset): before the first Action m_Tr is still the identity and m_fRadius in
        // 0.1 m: the orbit placement would put the object about Radius * 10 m from its parent's origin, and the
        // first Action would then take that place as the pivot.  Skip it until Action has initialised the orbit.
        if (m_fRadius != 0.0f && (m_bInit || !STAB_FIX(FixAxisRotationReset))) {
            obj->local.GetColumn(v, 2);
            v[1] = 0;
            FastNormalize(v, v);
            float r = -m_fRadius;
            ScaleVector(v, v, r);
            obj->local.t[0] = v[0] + m_Tr.t[0];
            obj->local.t[1] = v[1] + m_Tr.t[1]; obj->local.t[2] = v[2] + m_Tr.t[2];
        }
    }
}

// Header (AxisRotation.h, TRuntime.H) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100016e0
// CAxisRotation::GetClassID (folded with CRuntimeAxisRotation::GetClassID)
// FUNCTION: CAMERABEHAVIOR 0x100016f0
// CAxisRotation::IsKindOf (out of line on line 36, as AxisRender.cpp; cbr pass)
// FUNCTION: CAMERABEHAVIOR 0x100019e0
// CGroupProp::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10001ab0
// TRuntime<AxisRotationCfg,...>::GetClassID
// FUNCTION: CAMERABEHAVIOR 0x10001b40
// CAxisRotation::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10002110
// CAxisRotation::Clone
// FUNCTION: CAMERABEHAVIOR 0x10002140
// CRuntimeAxisRotation::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x10002180
// TRuntime<AxisRotationCfg,...>::RuntimeClass::CreateInstance
// FUNCTION: CAMERABEHAVIOR 0x100021c0
// TConfiguratorCtl<CAxisRotation,...>::TConfiguratorCtl(sRuntimeInstance **, sObject *)
// FUNCTION: CAMERABEHAVIOR 0x10002220
// IConfigurator::Accept
// FUNCTION: CAMERABEHAVIOR 0x10002230
// TConfiguratorCtl::Accept
// FUNCTION: CAMERABEHAVIOR 0x10002250
// TRuntime::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10002280
// TRuntime::GetRuntimeClass
// FUNCTION: CAMERABEHAVIOR 0x10002290
// TConfiguratorCtl::`vector deleting destructor' adjustor thunk (IConfigurator)
// FUNCTION: CAMERABEHAVIOR 0x100022a0
// IConfigurator::Configure
// FUNCTION: CAMERABEHAVIOR 0x10002320
// CConfiguratorSweep::Message
// FUNCTION: CAMERABEHAVIOR 0x10002370
// IConfigurator::Apply
// FUNCTION: CAMERABEHAVIOR 0x100023c0
// IConfigurator::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100023e0
// CConfiguratorSweep::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10002400
// TConfiguratorCtl::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10002480
// TConfiguratorCtl::TConfiguratorCtl(TConfiguratorCtl &)
// FUNCTION: CAMERABEHAVIOR 0x100024e0
// TRuntime::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10002450
// TRuntime<TConfiguratorCtl<CAxisRotation> >::Clone
// FUNCTION: CAMERABEHAVIOR 0x10002420
// TConfiguratorCtl::~TConfiguratorCtl (gap2_unannot, cps pass)
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
