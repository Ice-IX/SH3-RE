// FollowPath.cpp - "FollowPath", the exported CFollowPath (CameraBehavior.act, .\FollowPath.cpp: EngAlloc lines 29-30, 119-120, 133, 143, 209)
#include <string.h>
#include <math.h>
#include "FollowPath.h"
#include "FollowPathMsgMonitor.h"
#include "AxisRender.h"
#include "../../Stability/Stability.h"
// FUNCTION: CAMERABEHAVIOR 0x100052e0
// Moves obj to the end of its parent's child list (noinline: FITTED, cbr pass; /Ob2 inlines it otherwise).
__declspec(noinline) void MoveToLastChild(sObject *obj)
{
    if (!obj)
        return;
    sObject **pp = &obj->parent->child, *c = *pp;
    while (c != obj) { pp = &c->sibling; c = *pp; }
    *pp = obj->sibling;
    obj->sibling = 0;
    c = *pp;
    while (c) { pp = &c->sibling; c = *pp; }
    *pp = obj;
}
// "FollowPath" moves its object along the BezierWP waypoint chain that starts at Start_waypoint,
// waiting at waypoints and firing their events; with a Target_waypoint a hidden "CameraTarget#"
// object runs along that second chain and the object keeps looking at it.  (Lines 22-24: padding.)
// FUNCTION: CAMERABEHAVIOR 0x10005320
CRuntimeFollowPath::CRuntimeFollowPath()
{
    ExportClass("FollowPath", "Follow path", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CStrProp("Start_waypoint", "Start waypoint", (void *)offsetof(CFollowPath, m_szStart), 0x20,
        new(__FILE__, __LINE__) CStrProp("Target_waypoint", "Target waypoint", (void *)offsetof(CFollowPath, m_szTarget), 0x20, 0)));
}
ENG_ASSERT_OFFSET(CFollowPath, m_szStart, 0x44);
ENG_ASSERT_OFFSET(CFollowPath, m_szTarget, 0x64);
CRuntimeFollowPath g_FollowPathClass;

// FUNCTION: CAMERABEHAVIOR 0x100053c0
unsigned int CFollowPath::GetClassID() { return FOLLOWPATH_CLASSID; }

// FUNCTION: CAMERABEHAVIOR 0x10005400
CFollowPath::CFollowPath(CFollowPath &other) : sRenderController(other)
{
    m_pRoot = other.m_pRoot; strcpy(m_szStart, other.m_szStart); strcpy(m_szTarget, other.m_szTarget);
    m_nWPClassID = other.m_nWPClassID;
    m_fWait = 0; m_pTarget = 0; m_pWP = 0; m_bFrozen = false; m_bInit = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10005490
inline CFollowPath::~CFollowPath() { if (m_pTarget) { STAB_DO(if (m_pTarget->parent) m_pTarget->parent->RemoveChild(m_pTarget, true, true)) m_pTarget->DeleteMe(); } }     // GD-01: also drop the parent's reference (deferred), else CameraTarget# leaked per event

// FUNCTION: CAMERABEHAVIOR 0x100054c0
sRuntimeClass *CFollowPath::GetRuntimeClass() { return &g_FollowPathClass; }

// FUNCTION: CAMERABEHAVIOR 0x100054d0
int CFollowPath::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case FOLLOWPATH_FINDNAME: {
        char *name = ((sRefTarget *)p1)->name;
        return name && !strcmp(name, m_szStart) ? p1 : 0; }
    case FOLLOWPATH_INTERFACE: return (int)(IFollowPath *)this;
    }
    return 0;
}

// FUNCTION: CAMERABEHAVIOR 0x10005550
IBezierWP *CFollowPath::GetFirstBezierWP()
{
    sRuntimeInstance *o = m_pRoot ? (sRuntimeInstance *)m_pRoot->HierarchySweep(this, FOLLOWPATH_FINDNAME, 1)
                                  : sObject::globallist->FindByName(m_szStart);
    if (!o) return 0;
    if (!(o = o->FindSubObjectByID(0, m_nWPClassID, 0))) return 0;
    return (IBezierWP *)o->Message(BEZIERWP_INTERFACE, 0, 0);
}

// FUNCTION: CAMERABEHAVIOR 0x100055c0
CFollowPath *CFollowPath::GetTargetFP() { if (!m_pTarget) return 0; return (CFollowPath *)m_pTarget->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0); }

// FUNCTION: CAMERABEHAVIOR 0x100055e0
void CFollowPath::Stop()
{
    m_bInit = false;
    if (m_pTarget) { sController *c = (sController *)m_pTarget->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0); if (c) c->Stop(); }
    sController::Stop();
}

// FUNCTION: CAMERABEHAVIOR 0x10005620
void CFollowPath::Freeze(bool b)
{
    m_bFrozen = b;
    if (m_pTarget) { CFollowPath *fp = (CFollowPath *)m_pTarget->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0); if (fp) fp->Freeze(b); }
}

// FUNCTION: CAMERABEHAVIOR 0x10005650
void CFollowPath::GoNow()
{
    m_bFrozen = false; m_fWait = 0;
    if (m_pTarget) { CFollowPath *fp = (CFollowPath *)m_pTarget->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0); if (fp) fp->GoNow(); }
}

// FUNCTION: CAMERABEHAVIOR 0x10005800
CFollowPath::CFollowPath(sRuntimeInstance **list, sObject *root) : sRenderController(list)
{
    m_pRoot = root; m_szTarget[0] = 0; m_szStart[0] = 0;
    sRuntimeClass *rc = sRuntimeClass::GetRuntimeClass("BezierWP");
    m_nWPClassID = rc ? rc->GetClassID() : 0;
    m_fWait = 0; m_pTarget = 0; m_pWP = 0; m_bFrozen = false; m_bInit = false;
}

// The "CameraTarget#" object (class name not attested).
struct CCameraTarget : public sObject { CCameraTarget(sObject *parent) : sObject(parent, 0, 0) {} };

// FUNCTION: CAMERABEHAVIOR 0x10005880
void CFollowPath::Initialize()
{
    if (!m_pTarget && m_szTarget[0]) {
        sObject *p;
        for (p = (sObject *)target; p; p = p->parent)
            if (p->IsKindOf(9))
                break;
        if (p || (p = m_pRoot)) {
            m_pTarget = new(__FILE__, __LINE__) CCameraTarget(p);
            char *n = (char *)EngAlloc(14, __FILE__, __LINE__); m_pTarget->name = n; strcpy(n, "CameraTarget#");
            m_pTarget->visible = false;
            m_pTarget->refcount++;
            MoveToLastChild(m_pTarget);
        }
    }
    if (m_pTarget) {
        CFollowPath *fp = (CFollowPath *)m_pTarget->FindSubObjectByID(0, FOLLOWPATH_CLASSID, 0);
        if (!fp) {
            // The target object gets a FollowPath of its own on the Target_waypoint chain,
            // and a CFollowPathMsgMonitor (FollowPathMsgMonitor.cpp) attached to this
            // controller's object.  (These comment lines are line-number padding for the
            // EngAlloc calls on lines 133 and 143.)
            fp = new(__FILE__, __LINE__) CFollowPath((sRuntimeInstance **)&m_pTarget->_unk_0xa0, m_pRoot);
            fp->Assign(m_pTarget, 0, 0);
        }
        strcpy(fp->m_szStart, m_szTarget);
        fp->Reset();
        fp->m_bInit = false;
        fp->Action(0);
        ((sObject *)fp->target)->UpdateMatrix(1);
        // the target path is started at once (Action(0)) so that the camera can aim at its
        // first point in the same frame
        sController *mm = STAB_SEL(m_pTarget->FindSubObjectByID(0, FOLLOWPATHMSGMONITOR_CLASSID, 0) ? 0 : new(__FILE__, __LINE__) CFollowPathMsgMonitor((sRuntimeInstance **)&m_pTarget->controllers, m_pRoot), new(__FILE__, __LINE__) CFollowPathMsgMonitor((sRuntimeInstance **)&m_pTarget->controllers, m_pRoot));     // GD-02: one monitor per target
        STAB_DO(if (mm) mm->Assign(target, 0, 0)) STAB_ORIG(mm->Assign(target, 0, 0))     // GD-02
    }
    m_fT = 0;
    m_pWP = GetFirstBezierWP();
    if (m_pWP)
        m_fWait = m_pWP->GetWaitTime();
    m_bFrozen = false;
}

// FUNCTION: CAMERABEHAVIOR 0x10005aa0
void CFollowPath::CheckForEvents(float from, float to, IBezierWP *wp)   // a waypoint event at curve parameter in [from, to] is sent (FOLLOWPATH_EVENT, its name + this IFollowPath) to all controllers of the object
{
    for (int i = 0; i < wp->GetEventCount(); i++) {
        if (wp->GetEventCoef(i) >= from && wp->GetEventCoef(i) <= to) {
            sController *c;
            for (c = ((sObject *)target)->controllers; c; c = (sController *)c->next) {   // the interface first, in a local (rsw pass)
                int r = Message(FOLLOWPATH_INTERFACE, 0, 0); c->Message(FOLLOWPATH_EVENT, (unsigned int)wp->GetEventName(i), r); }
            for (c = (sController *)((sObject *)target)->_unk_0xa0; c; c = (sController *)c->next) {
                int r = Message(FOLLOWPATH_INTERFACE, 0, 0); c->Message(FOLLOWPATH_EVENT, (unsigned int)wp->GetEventName(i), r); }
        }
    }
}

#define FP_MAX(a, b) ((a) > (b) ? (a) : (b))
#define FP_NONZERO(a) ((a) > 0.0f ? (a) : 1e-6f)     // GD-04: a zero (or NaN) tangent length only
inline float FP_Lerp(float a, float b, float t) { return (b - a) * t + a; }
inline float FP_Length(float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// FUNCTION: CAMERABEHAVIOR 0x10005be0
void CFollowPath::ActionMove(float dt, sBezier *bz, IBezierWP *next, float (&pos)[3])   // advance the curve parameter m_fT; waits (GetWaitTime) and Freeze hold the position
{   // speed: lerp of the two waypoints' speeds over the segment (at least 0.1), converted to a parameter rate through the tangent length (x 0.1: curve in 0.1 m units, apparently); crossing t = 1 moves to the next waypoint with the leftover time
    if (m_bFrozen || m_fWait > 0) {
        m_fWait -= dt;
        if (m_fWait <= 0) m_fWait = 0;
        bz->GetPoint(pos, m_fT);
        return;
    }
    float from = m_fT, tan[3];
    bz->GetTangent(tan, from);
    float v = FP_MAX(0.1f, FP_Lerp(m_pWP->GetSpeed(), next->GetSpeed(), m_fT));
    float step = v / STAB_SEL(FP_NONZERO(FP_Length(tan)), FP_Length(tan)) * 0.1f;     // GD-04: a zero tangent gave an infinite step and a NaN position
    m_fT += step * dt;
    while (m_fT >= 1.0f && next) {
        m_fT -= 1.0f;
        CheckForEvents(from, 1.0f, m_pWP);
        m_pWP = next; from = 0;
        next = next->GetNext();
        bz = m_pWP->GetBezier();
        dt = m_fT / step;
        bz->GetTangent(tan, 0);
        v = FP_MAX(0.1f, FP_Lerp(m_pWP->GetSpeed(), next ? next->GetSpeed() : 0, m_fT));
        step = v / STAB_SEL(FP_NONZERO(FP_Length(tan)), FP_Length(tan)) * 0.1f;     // GD-04
        m_fT = step * dt;
        m_fWait = m_pWP->GetWaitTime();
    }
    CheckForEvents(from, m_fT, m_pWP);
    bz->GetPoint(pos, m_fT);
}

// FUNCTION: CAMERABEHAVIOR 0x10005ed0
void CFollowPath::Action(float dt)   // position from the curve; orientation: look at CameraTarget# if any, else along the curve tangent (up = the parent's Y axis)
{
    sObject *obj = (sObject *)target;
    if (!m_bInit) {
        Initialize();
        if (!obj->geometry)
            obj->geometry = new(__FILE__, __LINE__) AxisRenderGeom;
        m_bInit = true;
    }
    if (!obj || !m_nWPClassID)
        return;
    Transform3D &tr = obj->parent ? obj->parent->world : obj->world;
    sBezier *bz = m_pWP ? m_pWP->GetBezier() : 0;
    IBezierWP *next;
    float pos[3];
    if (m_pWP && (next = m_pWP->GetNext()))
        ActionMove(dt, bz, next, pos);
    else if (m_pWP && bz)
        bz->GetPoint(pos, 0);
    else {
        pos[0] = obj->world.t[0];
        pos[1] = obj->world.t[1];
        pos[2] = obj->world.t[2];
    }
    VectorInverseTransform(obj->local.t, tr, pos);
    float up[3] = { 0, 1.0f, 0 };
    float dir[3];
    if (m_pTarget) {
        dir[0] = m_pTarget->world.t[0] - pos[0];
        dir[1] = m_pTarget->world.t[1] - pos[1];
        dir[2] = m_pTarget->world.t[2] - pos[2];
        Normalize(dir, dir);
        VectorInverseRotate(dir, tr.m, dir);
        GetMatrix(obj->local.m, dir, up, (GetMatrixMode)5);
    } else if (bz) {
        tr.GetColumn(up, 1);
        bz->GetTangent(dir, m_fT);
        Normalize(dir, dir);
        VectorInverseRotate(dir, tr.m, dir);
        GetMatrix(obj->local.m, dir, up, (GetMatrixMode)5);
    }
    obj->local.flag = true;
}

// Header (FollowPath.h, property.h) and compiler-generated functions:
// FUNCTION: CAMERABEHAVIOR 0x100052a0
// CFollowPath::IsKindOf (exported inline: emitted with the class definition, first in the object)
// FUNCTION: CAMERABEHAVIOR 0x100052d0
// CFollowPath::SetSpeedCoef (likewise)
// FUNCTION: CAMERABEHAVIOR 0x100053d0
// CRuntimeFollowPath::IsKindOf
// FUNCTION: CAMERABEHAVIOR 0x10005680
// CStrProp::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x100056a0
// CFollowPath::operator= (implicit, exported)
// FUNCTION: CAMERABEHAVIOR 0x10005750
// CFollowPath::`vector deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10005a80
// CCameraTarget::`scalar deleting destructor'
// FUNCTION: CAMERABEHAVIOR 0x10005ba0
// CRuntimeFollowPath::CreateInstance
// defined last: the scalar deleting destructors wait for it (end phase, as in the original)
inline void __cdecl operator delete(void *p) { EngFree(p); }
