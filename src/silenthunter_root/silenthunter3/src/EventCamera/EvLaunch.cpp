// EvLaunch.cpp - the event detectors of EventCamera.act (second C++ object of the original
// link; the file name is not attested: no __FILE__ of its own, its EngAlloc calls are the
// TRuntime.h ones).  Evidence for a separate object (re/archive/docs/eventcamera.md): the .bss order
// (EventCamera.obj's statics and runtime classes, then Bomb::Action's static and the five
// rtClass) and the .CRT$XCU table (seven contiguous slots: a TU whose COMDAT initializers follow
// non-COMDAT ones gets zero-filled slots from cl).
#include <math.h>
#include "EventCamera.h"
#include "../Stability/Stability.h"
#include "../Sim/SimScene.h"         // CGameSim (the owner: m_player)
#include "../Sim/AICmdr.h"            // cmdr_AIShip, CAIPoint, CSimLinked (EvLaunchBomb: the airplane's AI and its target)
#include "../Sim/Airplane.h"          // unit_Airplane (its bomb bay and speed)
#include "../Sim/Amun.h"              // CSimAmmo::m_pTargetInfo (EvLaunchTorpedo: the torpedo's aimed target)
void Sub3(float *out, float *a, float *b);

// FUNCTION: EVENTCAMERA 0x10002c20
sRefTarget *CEventCamera::GetTarget()
{
    if (m_pTargetObj)
        return m_pTargetObj->Get();
    return 0;
}
// FUNCTION: EVENTCAMERA 0x10002c40
void SetLocal(Transform3D &local, Transform3D &world, Transform3D &parent)
{
    VectorInverseTransform(local.t, parent, world.t);
    MatrixProductWithTranspose(local.m, world.m, parent.m);
}

// ---------------------------------------------------------------------------
// The event detectors
// ---------------------------------------------------------------------------
// Each is a controller placed on a game object (torpedo, depth charge, ship, plane) by the unit
// definitions; on its first Action it finds the event camera on its owner (the game root) and
// from then on sends it the event numbers of EventCamera.h when the moment comes.  Distances
// are in world units (squared values in the code: 400 = 20^2, 30.25 = 5.5^2).
//   EventLaunchTorpedo      4 TORPEDOCRUISE 3 s after launch; 5 TORPEDOTARGET when within 20 of
//                           its target (p2: which side); on destruction within 20 of the target,
//                           impact 6..9 by the quadrant of the target hit (front/rear,
//                           left/right); every frame -93 (launch shake when passing the camera)
//   EventLaunchDepthCharge  10 DEPTHCHARGE once, when the charge is within 5.5 of the player
//   EventLaunchShip         11 SHIPSINK when the ship's origin is below y = -0.7, then removes
//                           itself
//   EventLaunchPlane        14 PLANEEXPLOSION when the plane's torpedo controller has run and
//                           stopped while the plane is above the water; stops that event 4 s
//                           after the plane touches the water
//   EventLaunchBomb         12 PLANETORPFIRE once, when the plane is within its weapon's range
//                           of the attack target and heading at it within 15 degrees
// The three-level pointer chains in EvLaunchBomb::Action read the other plugins' weapon and
// target structures; their layouts are not reconstructed.
class EvLaunchTorpedo : public TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>
{
public:
    CEventCamera *m_pEventCamera;   // +0x48
    sAutoPointer  m_CamRef;         // UI-38 (new, fixes on only): the event camera's lifetime (m_pEventCamera is refreshed from it before use)
    int           m_nUnused;        // +0x4C
    sAutoPointer  m_Target;         // +0x50
    float         m_fCruiseTime;    // +0x7C
    int           m_bTargetSent;    // +0x80
    EvLaunchTorpedo(sRuntimeInstance **list, sObject *owner) : TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>(list, owner)
        { m_pEventCamera = 0; m_nUnused = 0; m_fCruiseTime = 0; m_bTargetSent = 0; }
    EvLaunchTorpedo(EvLaunchTorpedo &other) : TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>(other)
        { m_pEventCamera = 0; m_nUnused = 0; m_fCruiseTime = other.m_fCruiseTime; m_bTargetSent = other.m_bTargetSent; }
    virtual ~EvLaunchTorpedo();
    virtual void Action(float dt);
};

class EvLaunchDepthCharge : public TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>
{
public:
    CEventCamera *m_pEventCamera;   // +0x48
    sAutoPointer  m_CamRef;         // UI-38 (new, fixes on only): the event camera's lifetime (m_pEventCamera is refreshed from it before use)
    sController  *m_pCharge;        // +0x4C
    int           m_bSent;          // +0x50
    EvLaunchDepthCharge(sRuntimeInstance **list, sObject *owner) : TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>(list, owner)
        { m_pEventCamera = 0; m_pCharge = 0; m_bSent = 0; }
    EvLaunchDepthCharge(EvLaunchDepthCharge &other) : TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>(other)
        { m_pEventCamera = 0; m_pCharge = 0; m_bSent = other.m_bSent; }
    virtual void Action(float dt);
};

class EvLaunchShip : public TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>
{
public:
    CEventCamera *m_pEventCamera;   // +0x48
    sAutoPointer  m_CamRef;         // UI-38 (new, fixes on only): the event camera's lifetime (m_pEventCamera is refreshed from it before use)
    EvLaunchShip(sRuntimeInstance **list, sObject *owner) : TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>(list, owner)
        { m_pEventCamera = 0; }
    EvLaunchShip(EvLaunchShip &other) : TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>(other)
        { m_pEventCamera = 0; }
    virtual void Action(float dt);
};

class EvLaunchPlane : public TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>
{
public:
    CEventCamera *m_pEventCamera;   // +0x48
    sAutoPointer  m_CamRef;         // UI-38 (new, fixes on only): the event camera's lifetime (m_pEventCamera is refreshed from it before use)
    sController  *m_pTorpedo;       // +0x4C
    int           m_nState;         // +0x50
    float         m_fTimer;         // +0x54
    EvLaunchPlane(sRuntimeInstance **list, sObject *owner) : TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>(list, owner)
        { m_pEventCamera = 0; m_pTorpedo = 0; m_nState = 0; m_fTimer = 0; }
    EvLaunchPlane(EvLaunchPlane &other) : TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>(other)
        { m_pEventCamera = 0; m_pTorpedo = 0; m_nState = other.m_nState; m_fTimer = other.m_fTimer; }
    virtual void Action(float dt);
};

class EvLaunchBomb : public TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>
{
public:
    CEventCamera *m_pEventCamera;   // +0x48
    sAutoPointer  m_CamRef;         // UI-38 (new, fixes on only): the event camera's lifetime (m_pEventCamera is refreshed from it before use)
    unit_Airplane *m_pAirplane;     // +0x4C  the airplane's controller
    cmdr_AIShip  *m_pAI;            // +0x50  its AI commander
    int           m_bSent;          // +0x54
    EvLaunchBomb(sRuntimeInstance **list, sObject *owner) : TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>(list, owner)
        { m_pEventCamera = 0; m_pAI = 0; m_pAirplane = 0; m_bSent = 0; }
    EvLaunchBomb(EvLaunchBomb &other) : TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>(other)
        { m_pEventCamera = 0; m_pAI = 0; m_pAirplane = 0; m_bSent = 0; }
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool);
};

// The runtime classes of the detectors (exported TRuntime<...>::rtClass)
template <> inline TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("EventLaunchTorpedo", "EvLaunchTorpedo Action Controller.", (RuntimeCategory)1000, 0); }
template <> inline TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("EventLaunchDepthCharge", "EventLaunchDepthCharge Action Controller.", (RuntimeCategory)1000, 0); }
template <> inline TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("EventLaunchShip", "EventLaunchShip Action Controller.", (RuntimeCategory)1000, 0); }
template <> inline TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("EventLaunchPlane", "EventLaunchPlane Action Controller.", (RuntimeCategory)1000, 0); }
template <> inline TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("EventLaunchBomb", "EventLaunchBomb Action Controller.", (RuntimeCategory)1001, 0); }

template class TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>;
template <> TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>::rtClass;
template class TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>;
template <> TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>::rtClass;
template class TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>;
template <> TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>::rtClass;
template class TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>;
template <> TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>::rtClass;
template class TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>;
template <> TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchTorpedo, 937447847, sController, CRuntimeProps>::rtClass{};
template <> TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchDepthCharge, 981659972, sController, CRuntimeProps>::rtClass{};
template <> TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchShip, 989342593, sController, CRuntimeProps>::rtClass{};
template <> TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchPlane, -1983506174, sController, CRuntimeProps>::rtClass{};
template <> TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<EvLaunchBomb, -1774221838, sRenderController, CRuntimeProps>::rtClass{};
#endif

// FUNCTION: EVENTCAMERA 0x10002c90
EvLaunchTorpedo::~EvLaunchTorpedo()
{
    sRefTarget *t;
    STAB_DO(m_pEventCamera = (CEventCamera *)m_CamRef.Get())     // UI-38: no impact message to a deleted event camera at teardown
    if (target && m_pEventCamera && (t = m_Target.Get()) != 0) {
        float *p = ((sObject *)target)->world.t;
        float dx = p[0] - ((sObject *)t)->world.t[0];
        float dy = p[1] - ((sObject *)t)->world.t[1];
        float dz = p[2] - ((sObject *)t)->world.t[2];
        if (dx * dx + dy * dy + dz * dz < 400.0f) {
            Transform3D tr(false);
            SetLocal(tr, ((sObject *)target)->world, ((sObject *)t)->world); int events[4] = { 6, 7, 8, 9 };
            m_pEventCamera->Message(events[(tr.t[2] > 0.0f ? 0 : 2) + (tr.t[0] > 0.0f)], (uintptr_t)t, (uintptr_t)t);
        }
    }
}

// FUNCTION: EVENTCAMERA 0x10002dc0
void EvLaunchTorpedo::Action(float dt)
{
    if (!target)
        return;
    sObject *obj = (sObject *)target;
    if (!m_bFlag) {
        m_pEventCamera = (CEventCamera *)m_pOwner->subObjects->FindByID(0, EVENTCAMERA_CLASSID, 0);
        STAB_DO(if (m_pEventCamera) m_CamRef.Assign(m_pEventCamera, 0, 0, 0))     // UI-38: follow the event camera's lifetime
        if (m_pEventCamera) {
            sObject *s = (sObject *)obj->FindSubObjectByID(0, 0x2F39AE75, 0);   // the torpedo controller (amun_Torpedo, a CSimAmmo; x64: its m_pTargetInfo, x86 +0xA0, was read as sObject::renderControllers)
            int *id;
            if (s && (id = (int *)((CSimAmmo *)s)->m_pTargetInfo) != 0) {
                sRuntimeInstance *t = m_pOwner->HFindByID(id[1], id[2], 0, 1);
                if (t) m_Target.Assign((sRefTarget *)t, 0, 0, 0);
            }
            m_fCruiseTime = 3.0f;
        }
        m_bFlag = true;
    }
    STAB_DO(m_pEventCamera = (CEventCamera *)m_CamRef.Get())     // UI-38: 0 once the event camera is deleted
    if (!m_pEventCamera)
        return;
    m_pEventCamera->Message(-93, (uintptr_t)target, 0);
    if (m_fCruiseTime > 0.0f && (m_fCruiseTime -= dt) <= 0.0f)
        m_pEventCamera->Message(4, (uintptr_t)target, (uintptr_t)target);
    sRefTarget *t = m_Target.Get();
    if (!t)
        return;
    float *b = ((sObject *)t)->world.t;
    float *a = obj->world.t;
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    if (!(dx * dx + dy * dy + dz * dz > 400.0f) && !m_bTargetSent) {
        float dir[3], d[3];
        obj->world.GetColumn(dir, 2);
        Sub3(d, b, a);
        m_pEventCamera->Message(5, (uintptr_t)target, dir[0] * d[2] - dir[2] * d[0] > 0.0f);
        m_bTargetSent = 1;
    }
}

// FUNCTION: EVENTCAMERA 0x10002f70
void EvLaunchDepthCharge::Action(float dt)
{
    sObject *player = ((CGameSim *)m_pOwner)->m_player;
    if (!player)
        return;
    sRuntimeInstance *obj = (sRuntimeInstance *)target;
    if (!m_bFlag) {
        m_pEventCamera = (CEventCamera *)m_pOwner->subObjects->FindByID(0, EVENTCAMERA_CLASSID, 0);
        STAB_DO(if (m_pEventCamera) m_CamRef.Assign(m_pEventCamera, 0, 0, 0))     // UI-38: follow the event camera's lifetime
        m_pCharge = (sController *)obj->FindSubObjectByID(0, 0x30022BA9, 0);
        m_bFlag = true;
    }
    STAB_DO(m_pEventCamera = (CEventCamera *)m_CamRef.Get())     // UI-38: 0 once the event camera is deleted
    if (m_pEventCamera && m_pCharge && !m_bSent) {
        float *c = ((sObject *)m_pCharge->target)->world.t;
        float dx = c[0] - player->world.t[0];
        float dy = c[1] - player->world.t[1];
        float dz = c[2] - player->world.t[2];
        if (dx * dx + dy * dy + dz * dz < 30.25f) {
            m_pEventCamera->Message(10, (uintptr_t)target, (uintptr_t)player);
            m_bSent = 1;
        }
    }
}

// FUNCTION: EVENTCAMERA 0x10003040
void EvLaunchShip::Action(float dt)
{
    if (!target)
        return;
    if (!m_bFlag) {
        m_pEventCamera = (CEventCamera *)m_pOwner->subObjects->FindByID(0, EVENTCAMERA_CLASSID, 0);
        STAB_DO(if (m_pEventCamera) m_CamRef.Assign(m_pEventCamera, 0, 0, 0))     // UI-38: follow the event camera's lifetime
        m_bFlag = true;
    }
    STAB_DO(m_pEventCamera = (CEventCamera *)m_CamRef.Get())     // UI-38: 0 once the event camera is deleted
    sObject *obj = (sObject *)target;
    if (obj->world.t[1] < -0.7f) {
        if (m_pEventCamera)
            m_pEventCamera->Message(11, (uintptr_t)obj, (uintptr_t)obj);
        DeleteMe();
    }
}

// FUNCTION: EVENTCAMERA 0x100030a0
void EvLaunchPlane::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bFlag) {
        m_pEventCamera = (CEventCamera *)m_pOwner->subObjects->FindByID(0, EVENTCAMERA_CLASSID, 0);
        STAB_DO(if (m_pEventCamera) m_CamRef.Assign(m_pEventCamera, 0, 0, 0))     // UI-38: follow the event camera's lifetime
        m_pTorpedo = (sController *)obj->FindSubObjectByID(0, 0x393F8A7E, 2);
        m_bFlag = true;
        return;
    }
    STAB_DO(m_pEventCamera = (CEventCamera *)m_CamRef.Get())     // UI-38: 0 once the event camera is deleted
    if (m_fTimer == 0.0f && obj->world.t[1] <= 0.0f)
        m_fTimer = 4.0f;
    if (m_fTimer > 0.0f && (m_fTimer -= dt) < 0.0f && m_pEventCamera && m_pEventCamera->m_nEvent == 14 &&
        m_pEventCamera->GetTarget() == obj) {
        m_pEventCamera->Message(MSG_EVENT_STOP, 0, 0);
        DeleteMe();
        return;
    }
    if (m_pTorpedo && m_nState < 2) {
        if (m_nState == 0 && m_pTorpedo->running)
            m_nState = 1;
        if (m_nState == 1 && !m_pTorpedo->running) {
            if (obj->world.t[1] <= 0.0f) {
                DeleteMe();
                return;
            }
            if (m_pEventCamera)
                m_pEventCamera->Message(14, (uintptr_t)target, (uintptr_t)target);
            m_nState = 2;
        }
    }
}

// FUNCTION: EVENTCAMERA 0x100031e0
void EvLaunchBomb::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    static float cosMax = (float)cos(0.2617993652820587);
    if (!m_bFlag) {
        m_pEventCamera = (CEventCamera *)m_pOwner->subObjects->FindByID(0, EVENTCAMERA_CLASSID, 0);
        STAB_DO(if (m_pEventCamera) m_CamRef.Assign(m_pEventCamera, 0, 0, 0))     // UI-38: follow the event camera's lifetime
        m_pAI = (cmdr_AIShip *)obj->FindSubObjectByID(0, AISHIP_CLASSID, 2);
        m_pAirplane = (unit_Airplane *)obj->FindSubObjectByID(0, AIRPLANE_CLASSID, 2);
        m_bFlag = true;
        return;
    }
    STAB_DO(m_pEventCamera = (CEventCamera *)m_CamRef.Get())     // UI-38: 0 once the event camera is deleted
    if (!m_pEventCamera || m_bSent || !m_pAI)
        return;
    CAIPoint *contact = (CAIPoint *)(intptr_t)m_pAI->m_nTargetPoint;      // the chosen target contact (X3: a pointer in Sim's field)
    if (!contact || !m_pAirplane)
        return;
    CSimLinked *link = (CSimLinked *)contact->m_Link.m_pTarget;
    if (!link)
        return;
    CSimController *unit = (CSimController *)link->m_Link.m_pTarget;
    if (!unit)
        return;
    sObject *tgt = (sObject *)unit->target;
    if (!tgt)
        return;
    SSimAutoList *bomb = m_pAirplane->m_pBombs;      // the next bomb in the bay
    if (!bomb || !bomb->m_nMember)
        return;
    float *p = obj->world.t, *q = tgt->world.t;
    float dx = p[0] - q[0];
    float dy = p[1] - q[1];
    float dz = p[2] - q[2]; float r = m_pAirplane->m_vBodyVel.v[2] * 1.0f;
    if (dx * dx + dy * dy + dz * dz < r * r) {
        float dir[3], d[3];
        obj->world.GetColumn(dir, 2);
        dir[1] = 0;
        FastNormalize(dir, dir);
        Sub3(d, q, p);
        d[1] = 0;
        FastNormalize(d, d);
        float c = dir[1] * d[1] + d[0] * dir[0] + d[2] * dir[2];
        if (c > 0.0f && c > cosMax) {
            m_pEventCamera->Message(12, (uintptr_t)target, (uintptr_t)tgt);
            m_bSent = 1;
        }
    }
}

// FUNCTION: EVENTCAMERA 0x100033f0
bool EvLaunchBomb::BeforeRender(sCamera *cam, Transform3D *tr, bool) { return true; }

// Header (TRuntime.h) and compiler-generated functions:
// FUNCTION: EVENTCAMERA 0x10003400
// TRuntime<EvLaunchTorpedo>::IsKindOf
// FUNCTION: EVENTCAMERA 0x10003430
// TRuntime<EvLaunchTorpedo>::GetRuntimeClass
// FUNCTION: EVENTCAMERA 0x10003440
// TRuntime<EvLaunchTorpedo>::GetClassID
// FUNCTION: EVENTCAMERA 0x10003450
// TRuntime<EvLaunchDepthCharge>::GetClassID
// FUNCTION: EVENTCAMERA 0x10003460
// TRuntime<EvLaunchDepthCharge>::IsKindOf
// FUNCTION: EVENTCAMERA 0x10003490
// TRuntime<EvLaunchDepthCharge>::GetRuntimeClass
// FUNCTION: EVENTCAMERA 0x100034a0
// TRuntime<EvLaunchShip>::GetClassID
// FUNCTION: EVENTCAMERA 0x100034b0
// TRuntime<EvLaunchShip>::IsKindOf
// FUNCTION: EVENTCAMERA 0x100034e0
// TRuntime<EvLaunchShip>::GetRuntimeClass
// FUNCTION: EVENTCAMERA 0x100034f0
// TRuntime<EvLaunchPlane>::IsKindOf
// FUNCTION: EVENTCAMERA 0x10003520
// TRuntime<EvLaunchPlane>::GetRuntimeClass
// FUNCTION: EVENTCAMERA 0x10003530
// TRuntime<EvLaunchPlane>::GetClassID
// FUNCTION: EVENTCAMERA 0x10003540
// TRuntime<EvLaunchBomb>::GetClassID
// FUNCTION: EVENTCAMERA 0x10003550
// TRuntime<EvLaunchBomb>::IsKindOf
// FUNCTION: EVENTCAMERA 0x10003580
// TRuntime<EvLaunchBomb>::GetRuntimeClass
// FUNCTION: EVENTCAMERA 0x10003590
// TRuntime<..., sController, ...>::`scalar deleting destructor'
// FUNCTION: EVENTCAMERA 0x100035b0
// TRuntime<EvLaunchBomb>::`scalar deleting destructor'
// FUNCTION: EVENTCAMERA 0x100035d0
// EvLaunchTorpedo::`scalar deleting destructor'
// FUNCTION: EVENTCAMERA 0x100035f0
// EvLaunchTorpedo::EvLaunchTorpedo(EvLaunchTorpedo &)
// FUNCTION: EVENTCAMERA 0x10003650
// TRuntime<EvLaunchTorpedo>::Clone
// FUNCTION: EVENTCAMERA 0x10003680
// TRuntime<EvLaunchTorpedo>::RuntimeClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x100036f0
// TRuntime<EvLaunchDepthCharge>::Clone
// FUNCTION: EVENTCAMERA 0x10003750
// TRuntime<EvLaunchDepthCharge>::RuntimeClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x100037a0
// TRuntime<EvLaunchShip>::Clone
// FUNCTION: EVENTCAMERA 0x100037f0
// TRuntime<EvLaunchShip>::RuntimeClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x10003840
// TRuntime<EvLaunchPlane>::Clone
// FUNCTION: EVENTCAMERA 0x100038a0
// TRuntime<EvLaunchPlane>::RuntimeClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x10003900
// TRuntime<EvLaunchBomb>::Clone
// FUNCTION: EVENTCAMERA 0x10003960
// TRuntime<EvLaunchBomb>::RuntimeClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x10003e40
// dynamic initializer of TRuntime<EvLaunchTorpedo>::rtClass
// FUNCTION: EVENTCAMERA 0x10003e80
// dynamic initializer of TRuntime<EvLaunchDepthCharge>::rtClass
// FUNCTION: EVENTCAMERA 0x10003ec0
// dynamic initializer of TRuntime<EvLaunchShip>::rtClass
// FUNCTION: EVENTCAMERA 0x10003f00
// dynamic initializer of TRuntime<EvLaunchPlane>::rtClass
// FUNCTION: EVENTCAMERA 0x10003f40
// dynamic initializer of TRuntime<EvLaunchBomb>::rtClass
// FUNCTION: EVENTCAMERA 0x10003fa0
// atexit destructor thunk of TRuntime<EvLaunchTorpedo>::rtClass
// FUNCTION: EVENTCAMERA 0x10003fb0
// atexit destructor thunk of TRuntime<EvLaunchDepthCharge>::rtClass
// FUNCTION: EVENTCAMERA 0x10003fc0
// atexit destructor thunk of TRuntime<EvLaunchShip>::rtClass
// FUNCTION: EVENTCAMERA 0x10003fd0
// atexit destructor thunk of TRuntime<EvLaunchPlane>::rtClass
// FUNCTION: EVENTCAMERA 0x10003fe0
// atexit destructor thunk of TRuntime<EvLaunchBomb>::rtClass
