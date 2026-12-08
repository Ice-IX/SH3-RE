// EffectLauncher.cpp - EffectLauncher (EffectManagers.act, first object, 0x10001000-0x1000147f; name
// not attested).  After Delay seconds the controller clones Object below its target at Position,
// oriented along Direction, then removes and deletes itself.  It launches nothing (but still
// removes itself) if the target has dropped by 0.2 or more in local y since the controller
// started (a sinking object, presumably).
#include "StdAfx.h"
#include "EffectManagers.h"

class EffectLauncher : public sController
{
public:
    float    m_fDelay;          // +0x40 "Delay"
    float    m_vDirection[3];   // +0x44 "Direction"
    float    m_vPosition[3];    // +0x50 "Position"
    sObject *m_pObject;         // +0x5C "Object"
    bool     m_bStarted;        // +0x60
    float    m_fStartY;         // +0x64 the target's local y at the start

    __forceinline EffectLauncher(sRuntimeInstance **list) : sController(list)
    {
        m_fDelay = 15.0f;
        m_vDirection[0] = 0;
        m_vDirection[2] = 0;
        m_vDirection[1] = 1.0f;
        m_vPosition[2] = 0;
        m_vPosition[1] = 0;
        m_vPosition[0] = 0;
        m_pObject = 0;
        m_fStartY = 0;
        m_bStarted = false;
    }
    EffectLauncher(EffectLauncher &other) : sController(other)
    {
        m_fDelay = other.m_fDelay;
        m_vDirection[0] = other.m_vDirection[0];
        m_vDirection[1] = other.m_vDirection[1];
        m_vDirection[2] = other.m_vDirection[2];
        m_vPosition[0] = other.m_vPosition[0];
        m_vPosition[1] = other.m_vPosition[1];
        m_vPosition[2] = other.m_vPosition[2];
        m_pObject = other.m_pObject;
        m_fStartY = 0;
        m_bStarted = false;
    }
    virtual ~EffectLauncher() {}
    virtual unsigned int GetClassID() { return EFFECTLAUNCHER_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual sRuntimeInstance *Clone();
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
};

class EffectLauncherClass : public CRuntimeProps
{
public:
    EffectLauncherClass();
    virtual unsigned int GetClassID() { return EFFECTLAUNCHER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int) { return new EffectLauncher(list); }
};

extern EffectLauncherClass g_EffectLauncherClass;

// FUNCTION: EFFECTMANAGERS 0x10001000
bool EffectLauncher::IsKindOf(unsigned int id) { return id == EFFECTLAUNCHER_CLASSID || sController::IsKindOf(id); }
// FUNCTION: EFFECTMANAGERS 0x10001030
sRuntimeClass *EffectLauncher::GetRuntimeClass() { return &g_EffectLauncherClass; }

#include "../Kernel/EngOperators.h"     // KERNEL_DEFER_OPERATORS: operator new/delete at 0x10001040/0x10001060

// out = m * v + t (m: rotation, translation at +0x24)
// FUNCTION: EFFECTMANAGERS 0x10001070
void TransformPoint(float (&out)[3], Transform3D &m, float (&v)[3])
{
    float x = m.m[0][0] * v[0] + m.m[0][1] * v[1] + m.m[0][2] * v[2] + m.t[0];
    float y = m.m[1][0] * v[0] + m.m[1][1] * v[1] + m.m[1][2] * v[2] + m.t[1];
    float z = m.m[2][0] * v[0] + m.m[2][1] * v[1] + m.m[2][2] * v[2] + m.t[2];
    out[1] = y;
    out[0] = x;
    out[2] = z;
}

// FUNCTION: EFFECTMANAGERS 0x100010d0
EffectLauncherClass::EffectLauncherClass()
{
    ExportClass("EffectLauncher", "EffectLauncher Action Controller.", (RuntimeCategory)1000,
        new CCopyProp("Delay", "float=15", "The time to wait until launching the effect", (void *)offsetof(EffectLauncher, m_fDelay), 4,
        new CCopyProp("Direction", "struct{float x=0;float y=1;float z=0;}", "Initial velocity direction", (void *)offsetof(EffectLauncher, m_vDirection), 0xC,
        new CCopyProp("Position", "struct{float x=0;float y=1;float z=0;}", "Initial position", (void *)offsetof(EffectLauncher, m_vPosition), 0xC,
        new CInstanceProp("Object", "object", "3D object to launch", (void *)offsetof(EffectLauncher, m_pObject), (sRuntimeInstance **)&sObject::globallist, 0, 0, 0)))));
}
ENG_ASSERT_OFFSET(EffectLauncher, m_fDelay, 0x40);
ENG_ASSERT_OFFSET(EffectLauncher, m_vDirection, 0x44);
ENG_ASSERT_OFFSET(EffectLauncher, m_vPosition, 0x50);
ENG_ASSERT_OFFSET(EffectLauncher, m_pObject, 0x5c);
EffectLauncherClass g_EffectLauncherClass;

// FUNCTION: EFFECTMANAGERS 0x100012f0
void EffectLauncher::Action(float dt)
{
    if (!m_pObject)
        return;
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bStarted) {
        m_bStarted = true;
        m_fStartY = obj->local.t[1];
    }
    m_fDelay -= dt;
    if (m_fDelay <= 0.0f) {
        if (m_fStartY - obj->local.t[1] < 0.2f) {
            sObject *clone = (sObject *)m_pObject->Clone();
            if (clone) {
                float dir[3], up[3];
                clone->RecCloneSubHierarchy(m_pObject);
                clone->ChangeParent(obj, false);
                clone->local.t[0] = m_vPosition[0];
                clone->local.t[1] = m_vPosition[1];
                clone->local.t[2] = m_vPosition[2];
                TransformPoint(clone->world.t, obj->world, m_vPosition);
                VectorInverseRotate(dir, obj->world.m, m_vDirection);
                clone->local.GetColumn(up, 2);
                GetMatrix(clone->local.m, dir, up, (GetMatrixMode)3);
                clone->local.flag = true;
            }
            Remove();
            DeleteMe();
        }
    }
}

// FUNCTION: EFFECTMANAGERS 0x100013f0
sRuntimeInstance *EffectLauncher::Clone() { return new EffectLauncher(*this); }

// Compiler-generated members of this object (bound by sh3match):
// FUNCTION: EFFECTMANAGERS 0x10001040
// ??2@YAPAXI@Z (operator new)
// FUNCTION: EFFECTMANAGERS 0x10001060
// ??3@YAXPAX@Z (operator delete)
// FUNCTION: EFFECTMANAGERS 0x10001210
// EffectLauncher::GetClassID (folded with EffectLauncherClass::GetClassID)
// FUNCTION: EFFECTMANAGERS 0x10001220
// ??_GCCopyProp
// FUNCTION: EFFECTMANAGERS 0x10001240
// ??_GCInstanceProp
// FUNCTION: EFFECTMANAGERS 0x10001260
// ??_GEffectLauncher
// FUNCTION: EFFECTMANAGERS 0x10001290
// EffectLauncher::EffectLauncher(EffectLauncher &)
// FUNCTION: EFFECTMANAGERS 0x10001420
// EffectLauncherClass::CreateInstance
