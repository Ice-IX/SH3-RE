// EventCamera.cpp - the event camera (EventCamera.act).
#include <string.h>
#include <math.h>
#include "EventCamera.h"
#include "../FileManager/FileManager.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
char s_szEventEnum[] = "enum {NONE = 0, TORPLAUNCH_LFT = 2, TORPLAUNCH_RGT, TORPEDOCRUISE, TORPEDOTARGET, TORPEDOIMPACT_FL, TORPEDOIMPACT_FR, TORPEDOIMPACT_BL, TORPEDOIMPACT_BR, DEPTHCHARGE, SHIPSINK, PLANETORPFIRE, PLANESINK, PLANEEXPLOSION, END_UNDERWATER, END_SURFACE, DEPTHCHARGES_LAUNCH}";

// FUNCTION: EVENTCAMERA 0x10001000
bool sCameraShake::IsActive() { return m_fTime != 0.0f; }
// FUNCTION: EVENTCAMERA 0x10001020
void Sub3(float *out, float *a, float *b) { out[0] = a[0] - b[0]; out[1] = a[1] - b[1]; out[2] = a[2] - b[2]; }
// FUNCTION: EVENTCAMERA 0x10001050
float Clamp(float lo, float hi, float v)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// Notified of the hits by the game's collision manager (CGameSim::m_colManager: its answer to 0x095BC8D4 is SH3Collisions'
// IHitListeners): an IExplosive.
#include "../SH3Collisions/Explosive.h"
#include "../SH3Collisions/RayHit.h"
class CHitListener : public IExplosive { public: CEventCamera *m_pOwner;
    CHitListener(CEventCamera *owner); virtual bool OnHit(SRayHit *hit); };
// The controllers the camera creates: camera's CameraParams and FollowPath.
#include "../camera/CameraBehavior/CameraParams.h"
#include "../camera/CameraBehavior/FollowPath.h"
// The root is sh3.exe's scene, CGameSim (m_player, m_equipmentLib the equipment library, m_colManager the collision manager).
#include "../Sim/SimScene.h"
// The camera's terrain collider: SH3Collisions' CTerrainCollider.
#include "../SH3Collisions/TerrainCollider.h"
#include "../Kernel/FastMath.h"   // Random01
static inline float RandomRange(float lo, float hi)
{
    if (lo >= hi) return hi;
    return (float)(Random01() * (double)(hi - lo)) + lo;
}
static inline int RandomSign() { return RandomRange(-1.0f, 1.0f) < 0.0f ? -1 : 1; }
#include "../ModApi/ModFilterHooks.h"   // SH3OV_CAMERA_DIRECTOR, SH3EV_CAMERA_EVENT (the mod API, 5I I2; nothing without it)
// The mod API's camera director (MOD_API_STEP5_WORKPLAN.md I2; the host's side in ModApi/ModCamera.cpp).  When an
// event view has started (StartEvent, the game's start unchanged) the owner says whether it directs it; each frame of a
// directed view (Action, after the game's path and shake) its pose replaces the event view's (m_Target: what the main
// view and the corner view show; the shake's and the hits' tests read m_Camera, the game's path, unchanged).  The
// started and ended views raise SH3EV_CAMERA_EVENT.  Only with the host; built without the API (VC7.1), none of it
// exists.  (Helpers make no virtual call.)
#if defined(SH3MOD_DLL)
#define SH3MOD_CAMDIR(x) x
static int s_modDirected;                   // the event the director directs (0: none)
static float s_modLifeTime;                 // its lifetime when it started
static void ModCameraObjects(CEventCamera *c, SH3ModCameraScene *s)
{
    sObject *src = c->m_pCameraObj ? (sObject *)c->m_pCameraObj->Get() : 0;
    sObject *dst = c->m_pTargetObj ? (sObject *)c->m_pTargetObj->Get() : 0;
    s->hasSource = src != 0;
    s->hasTarget = dst != 0;
    for (int i = 0; i < 3; i++) {
        s->source[i] = src ? src->world.t[i] : 0.0f;
        s->target[i] = dst ? dst->world.t[i] : 0.0f;
    }
}
static void ModCameraRaise(CEventCamera *c, int kind)
{
    SH3EvCameraEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.size = sizeof(ev);
    ev.kind = kind;
    ev.event = c->m_nEvent;
    ev.directed = s_modDirected != 0 && s_modDirected == c->m_nEvent;
    if (c->m_nEvent >= 0 && c->m_nEvent < MAX_EVENTS)
        memcpy(ev.name, c->m_szEvent[c->m_nEvent], sizeof(ev.name));
    ev.name[sizeof(ev.name) - 1] = 0;
    SH3MOD_DLL_RAISE(SH3EV_CAMERA_EVENT, &ev)
}
// StartEvent: a view started (m_nEvent, its priority and lifetime set)
static __declspec(noinline) void ModCameraStarted(CEventCamera *c)
{
    s_modDirected = 0;
    s_modLifeTime = c->m_fLifeTime;
    if (SH3MOD_OWNED(SH3OV_CAMERA_DIRECTOR)) {
        SH3ModCameraScene s;
        memset(&s, 0, sizeof(s));
        s.event = c->m_nEvent;
        s.priority = c->m_nPriority;
        s.lifeTime = s.timeLeft = c->m_fLifeTime;
        s.name = c->m_nEvent >= 0 && c->m_nEvent < MAX_EVENTS ? c->m_szEvent[c->m_nEvent] : "";
        ModCameraObjects(c, &s);
        sh3i32 direct = 0;
        if (SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_EVENT, &s, &direct) == SH3MOD_OK && direct == 1)
            s_modDirected = c->m_nEvent;
    }
    ModCameraRaise(c, SH3CEK_STARTED);
}
// StartEvent(MSG_EVENT_STOP) of a running view
static __declspec(noinline) void ModCameraEnded(CEventCamera *c)
{
    ModCameraRaise(c, SH3CEK_ENDED);
    s_modDirected = 0;
}
// Action: the directed view's pose for this frame
static __declspec(noinline) void ModCameraFrame(CEventCamera *c)
{
    SH3ModCameraScene s;
    memset(&s, 0, sizeof(s));
    s.event = c->m_nEvent;
    s.priority = c->m_nPriority;
    s.lifeTime = s_modLifeTime;
    s.timeLeft = c->m_fLifeTime;
    s.name = c->m_nEvent >= 0 && c->m_nEvent < MAX_EVENTS ? c->m_szEvent[c->m_nEvent] : "";
    ModCameraObjects(c, &s);
    Transform3D &w = c->m_Target.world;
    for (int i = 0; i < 9; i++)
        s.rotation[i] = w.m[i / 3][i % 3];
    for (int i = 0; i < 3; i++)
        s.position[i] = w.t[i];
    if (SH3MOD_OVERRIDE(SH3OV_CAMERA_DIRECTOR, SH3MOD_CAMDIR_FRAME, &s, &s) != SH3MOD_OK)
        return;
    for (int i = 0; i < 9; i++)
        w.m[i / 3][i % 3] = s.rotation[i];
    for (int i = 0; i < 3; i++)
        w.t[i] = s.position[i];
}
#else
#define SH3MOD_CAMDIR(x)
#endif
// FUNCTION: EVENTCAMERA 0x10001090
EventPropsClass::EventPropsClass()
{
    ExportClass("EventProps", "EventProps User Data.", (RuntimeCategory)1002,
        new(__FILE__, __LINE__) CCopyProp("Event", s_szEventEnum, "Event managed by these waypoints", (void *)offsetof(EventProps, m_nEvent), 4,
        new(__FILE__, __LINE__) CCopyProp("Priority", "int", "Priority (higher value -> higher priority)", (void *)offsetof(EventProps, m_nPriority), 4,
        new(__FILE__, __LINE__) CCopyProp("IntrSamePrio", "enum{NO, YES, CONDITIONAL}", "Interrupt same priority (conditional=on same key)", (void *)offsetof(EventProps, m_nIntrSamePrio), 4,
        new(__FILE__, __LINE__) CCopyProp("LifeTime", "float", "Event lifetime", (void *)offsetof(EventProps, m_fLifeTime), 4,
        new(__FILE__, __LINE__) CStrProp("WpCameraStart", "The name of the start waypoint for camera", (void *)offsetof(EventProps, m_szCameraStart), 0x20,
        new(__FILE__, __LINE__) CStrProp("WpTargetStart", "The name of the start waypoint for target", (void *)offsetof(EventProps, m_szTargetStart), 0x20, 0)))))));
}
ENG_ASSERT_OFFSET(EventProps, m_nEvent, 0x18);
ENG_ASSERT_OFFSET(EventProps, m_nPriority, 0x1c);
ENG_ASSERT_OFFSET(EventProps, m_nIntrSamePrio, 0x20);
ENG_ASSERT_OFFSET(EventProps, m_fLifeTime, 0x24);
ENG_ASSERT_OFFSET(EventProps, m_szCameraStart, 0x28);
ENG_ASSERT_OFFSET(EventProps, m_szTargetStart, 0x48);
EventPropsClass g_EventPropsClass;
inline EventProps::EventProps(sRuntimeInstance **list) : sRuntimeInstance(list) { m_szTargetStart[0] = 0; m_szCameraStart[0] = 0; m_nEvent = 0; m_nIntrSamePrio = 0; m_fLifeTime = 10.0f; m_nPriority = 0x80; }
// FUNCTION: EVENTCAMERA 0x100012a0
bool EventProps::IsKindOf(unsigned int classID) { return classID == EVENTPROPS_CLASSID || sRuntimeInstance::IsKindOf(classID); }
// FUNCTION: EVENTCAMERA 0x100012d0
EventProps::EventProps(EventProps &other) : sRuntimeInstance(other)
{
    strcpy(m_szCameraStart, other.m_szCameraStart); strcpy(m_szTargetStart, other.m_szTargetStart);
    m_fLifeTime = other.m_fLifeTime; m_nEvent = other.m_nEvent; m_nPriority = other.m_nPriority; m_nIntrSamePrio = other.m_nIntrSamePrio;
}
// FUNCTION: EVENTCAMERA 0x10001330
sRuntimeClass *EventProps::GetRuntimeClass() { return &g_EventPropsClass; }
// FUNCTION: EVENTCAMERA 0x10001340
void ShakeAxis(Transform3D *tr, int axis, float phase, float amplitude)
{
    float sign = -1.0f;
    if (!(phase < 0.0f)) sign = 1.0f; phase = phase * sign + 0.5f; int n = (int)floor((double)phase); float f = phase - n - 0.5f;
    if (n & 1) f = -f; tr->Rotate(axis, sign * (f * amplitude), 1);
}
// FUNCTION: EVENTCAMERA 0x100013c0
void sCameraShake::Apply(Transform3D &tr)
{
    if (m_fTime > 0.0f) {
        float t = m_fTime / (m_fDuration * m_fFrequency); float a = (1.008f - t * t) * m_fMagnitude;
        ShakeAxis(&tr, 0, m_fTime * m_fAxis[0], a); ShakeAxis(&tr, 1, m_fTime * m_fAxis[1], a); ShakeAxis(&tr, 2, m_fTime * m_fAxis[2], a);
    }
}
// FUNCTION: EVENTCAMERA 0x10001440
void sCameraShake::Start(float magnitude, float frequency, float duration)
{
    m_fTime = 0.001f; m_fMagnitude = RandomRange(magnitude * 0.8f, magnitude * 1.2f);
    m_fFrequency = RandomRange(frequency * 0.8f, frequency * 1.2f); m_fDuration = RandomRange(duration * 0.8f, duration * 1.2f);
    int s = RandomSign(); m_fAxis[0] = RandomRange(0.4f, 0.6f) * s;
    s = RandomSign(); m_fAxis[1] = RandomRange(0.8f, 1.0f) * s;
    s = RandomSign(); m_fAxis[2] = RandomRange(0.35f, 0.5f) * s;
}
// FUNCTION: EVENTCAMERA 0x100016c0
void sCameraShake::Update(float dt)
{
    if (m_fTime > 0.0f) {
        m_fTime += dt * m_fFrequency;
        if (m_fTime > m_fDuration * m_fFrequency) m_fTime = 0;
    }
}
// ---------------------------------------------------------------------------------------
// How the event camera works (CEventCamera, below)
//
// Setup (constructor): two private objects, m_Camera (moved along the camera path; it gets a
// "TerrainCollider" so the camera does not go through terrain) and m_Target (the view: it
// copies m_Camera's world transform each frame, plus the shake).  Each gets a "CameraParams"
// (view angle 2 * atan(0.5) = about 53 degrees, near 0.1, far 10000, exterior environment).
// The torpedo-impact effect values come from data/cfg/EventCamera.cfg, section
// [TorpedoImpact]: ShakeMagnitude (0.03), ShakeFrequency (30), ShakeDuration (2 s),
// BlurIntensity (1, clamped to 0..1), BlurDuration (2 s).
//
// First Action: finds "EventCamera_Waypoints" in the scene and indexes its children by their
// EventProps event number, and registers a hit listener with the game.
//
// Starting event N (StartEvent): ignored while the option is off, or if no waypoint object
// exists for N.  If an event is running, a new one replaces it only with a higher Priority
// (a running depth-charge event that receives another depth charge just has its lifetime
// renewed).  GetEventSetup decides which objects the camera and target paths are attached
// to (event 1: the player's boat, left/right tube from the torpedo's side; event 5: the
// torpedo itself; event 10: the destination object; otherwise camera on the source, target
// on the destination).  A FollowPath controller (CameraBehavior.act) then runs m_Camera from
// WpCameraStart with WpTargetStart as its look-at path, and auto pointers watch the two
// objects so the event stops when one of them disappears.
//
// Each frame (Action): LifeTime counts down (0 -> stop), the blur time and the shake run
// down, the camera path is advanced and the view transform is updated.
//
// The game reads the result through the messages (EventCamera.h): -100 to place its render
// camera, -95 for the blur amount, -94 for the caption ("Torpedo Impact Front Left", ...).
//
// Camera shake (sCameraShake): a triangle-wave rotation about each axis with random signs
// and weights (X 0.4..0.6, Y 0.8..1.0, Z 0.35..0.5); magnitude, frequency and duration are
// randomized by +-20%; the amplitude decays as (1.008 - t^2) over the duration.
// ---------------------------------------------------------------------------------------
inline void Detach(sObject *obj, sObject *parent);   // defined after StartEvent
inline CEventCameraClass::CEventCameraClass()
    { ExportClass("EventCamera", "EventCamera Action Controller.", (RuntimeCategory)0, 0); }

// FUNCTION: EVENTCAMERA 0x10002470
CEventCamera::CEventCamera(sRuntimeInstance **list, sObject *root)
    : sController(list), m_Camera(0, 0, 0), m_Target(0, 0, 0)
{
    m_pRoot = root; m_pWaypoints = 0;
    m_pReg = 0;     // UI-38
    memset(m_pEventWaypoint, 0, sizeof(m_pEventWaypoint));   // no event waypoints yet

    m_pTargetStart = 0;
    m_pCameraStart = 0;
    m_pWaypoint = 0;
    m_fLifeTime = 0;
    m_fBlurTime = 0;
    m_fBlurIntensity = 0;
    m_bEnabled = false;
    m_bInitialized = false;
    m_bActive = false;
    m_Camera.refcount++;
    m_Camera.name = new(__FILE__, __LINE__) char[16];
    if (m_Camera.name) strcpy(m_Camera.name, "EventCamera");
    m_pTargetObj = 0;
    m_pCameraObj = 0;
    m_nPriority = 0;
    m_nEvent = 0;
    m_nUnused = 0;
    sRuntimeInstance *params = sRuntimeClass::Create("CameraParams", &m_Target.subObjects, 0, 0);
    if (params) {
        float fov = ((float)atan(0.5) + (float)atan(0.5)) * 57.295784f;
        ((CCameraParams *)params)->m_fClip = 0.099999994f;
        ((CCameraParams *)params)->m_fFar = 10000.0f;
        ((CCameraParams *)params)->m_nEnvironment = 3;
        ((CCameraParams *)params)->m_fAngle = fov;
        params = sRuntimeClass::Create("CameraParams", &m_Camera.subObjects, 0, 0);
        ((CCameraParams *)params)->m_fAngle = fov;
        ((CCameraParams *)params)->m_fClip = 0.099999994f;
        ((CCameraParams *)params)->m_fFar = 10000.0f;
        ((CCameraParams *)params)->m_nEnvironment = 3;
        ((CCameraParams *)params)->m_bFreeMode = 1;
    }
    sController *collider = (sController *)sRuntimeClass::Create("TerrainCollider", (sRuntimeInstance **)&m_Camera.controllers, (uintptr_t)m_pRoot, 0);
    if (collider) {
        ((CTerrainCollider *)collider)->m_fRadius = 0.1f;
        ((CTerrainCollider *)collider)->m_nNotify = (intptr_t)this;   // X3: SH3Collisions keeps the pointer (x64: its field must be intptr_t)
        ((CTerrainCollider *)collider)->m_nNotifyMsg = -91;
        collider->Message(MSG_SET_MASK, 4, 0);
        collider->Assign(&m_Camera, 0, 0);
        collider->Reset();
    }
    for (int j = 0; j < MAX_EVENTS; j++)
        m_szEvent[j][0] = 0;
    strcpy(m_szEvent[0], "None");
    strcpy(m_szEvent[1], "Torpedo Launch");
    strcpy(m_szEvent[2], "Torpedo Launch Left");
    strcpy(m_szEvent[3], "Torpedo Launch Right");
    strcpy(m_szEvent[4], "Torpedo Cruise");
    strcpy(m_szEvent[5], "Torpedo Target");
    strcpy(m_szEvent[6], "Torpedo Impact Front Left");
    strcpy(m_szEvent[7], "Torpedo Impact Front Right");
    strcpy(m_szEvent[8], "Torpedo Impact Rear Left");
    strcpy(m_szEvent[9], "Torpedo Impact Rear Right");
    strcpy(m_szEvent[10], "Depth Charges");
    strcpy(m_szEvent[11], "Ship Sink");
    strcpy(m_szEvent[12], "Plane Firing Torpedo");
    strcpy(m_szEvent[13], "Plane Sink");
    strcpy(m_szEvent[14], "Plane Explosion");
    strcpy(m_szEvent[15], "End Mission Underwater");
    strcpy(m_szEvent[16], "End Mission Surface");
    strcpy(m_szEvent[17], "Depth Charges Launch");
    CIniFile ini("data/cfg/EventCamera.cfg", false);
    m_fShakeMagnitude = ini.GetPrivateProfileFloat("TorpedoImpact", "ShakeMagnitude", 0.03f);
    m_fShakeFrequency = ini.GetPrivateProfileFloat("TorpedoImpact", "ShakeFrequency", 30.0f);
    m_fShakeDuration = ini.GetPrivateProfileFloat("TorpedoImpact", "ShakeDuration", 2.0f);
    float blur = ini.GetPrivateProfileFloat("TorpedoImpact", "BlurIntensity", 1.0f);
    if (blur < 0.0f)
        blur = 0.0f;
    else if (blur > 1.0f)
        blur = 1.0f;
    m_fBlurIntensityCfg = blur;
    m_fBlurDuration = ini.GetPrivateProfileFloat("TorpedoImpact", "BlurDuration", 2.0f);
    UpdateEnabled();
    m_pListener = new(__FILE__, __LINE__) CHitListener(this);
}
// FUNCTION: EVENTCAMERA 0x10001710
CEventCamera::~CEventCamera()
{
    if (m_pCameraStart) m_pCameraStart->DeleteMe(); if (m_pTargetStart) m_pTargetStart->DeleteMe();
    if (m_pRoot && m_Camera.parent == m_pRoot) m_pRoot->RemoveChild(&m_Camera, false, false);
    if (m_pCameraObj) delete m_pCameraObj; if (m_pTargetObj) delete m_pTargetObj;
    if (StabOn() && m_pListener && m_pReg && m_RegRef.Get())    // UI-38: the registry kept m_pListener after its delete (a later hit called the freed listener)
        ((IHitListeners *)m_pReg)->Unregister(m_pListener);
    if (m_pListener) delete m_pListener;
}
// FUNCTION: EVENTCAMERA 0x100017a0
bool CEventCamera::IsKindOf(unsigned int classID) { return classID == EVENTCAMERA_CLASSID || sController::IsKindOf(classID); }
CEventCameraClass g_EventCameraClass;
// FUNCTION: EVENTCAMERA 0x100017d0
sRuntimeClass *CEventCamera::GetRuntimeClass() { return &g_EventCameraClass; }
// FUNCTION: EVENTCAMERA 0x100017e0
sObject *FindChild(sObject *parent, char *name)
    { sStdNameFinder finder(name); return parent->child ? parent->child->HierarchySweep(&finder, 0, 2) : 0; }
// FUNCTION: EVENTCAMERA 0x10001840
void Attach(sObject *obj, sObject *parent, int ref, Transform3D *tr)
{
    if (obj) {
        obj->ChangeParent(parent, true);
        if (tr) obj->local = *tr;
        else obj->local.Init(true, true); obj->local.flag = true; obj->UpdateMatrix(1); obj->refcount += ref;
    }
}
// FUNCTION: EVENTCAMERA 0x100018a0
bool CEventCamera::GetEventSetup(int *event, sObject *src, sObject *dst, sObject **camParent, sObject **tgtParent, Transform3D *camTr, Transform3D *tgtTr)
{
    static Transform3D identity(true);
    switch (*event) {
    case 1: {
        sObject *player = ((CGameSim *)m_pRoot)->m_player; *camParent = player; *tgtParent = player; *event = src->local.t[0] <= 0.0f ? 2 : 3;
        *tgtTr = identity; *camTr = *tgtTr;
        if (src->local.t[2] <= 0.0f) { camTr->t[2] -= 1.0f; camTr->Rotate(1, 3.1415925f, 1); }
        return true;
    }
    case 5:
        *camParent = src; *tgtParent = src; *tgtTr = identity; *camTr = *tgtTr;
        if (dst) camTr->m[0][0] = -1.0f;
        return true;
    case 10: *camParent = dst; *tgtParent = dst; *tgtTr = identity; *camTr = *tgtTr; return true;
    default: *camParent = src; *tgtParent = dst; break;
    }
    *tgtTr = identity; *camTr = *tgtTr;
    return true;
}
// FUNCTION: EVENTCAMERA 0x10002a50
void CEventCamera::Action(float dt)
{
    if (!m_pRoot->IsKindOf(0x775ABC28)) return;
    if (!m_bInitialized) {
        m_pWaypoints = FindChild(((CGameSim *)m_pRoot)->m_equipmentLib, "EventCamera_Waypoints");
        if (m_pWaypoints) {
            for (sObject *o = m_pWaypoints->child; o; o = o->sibling) {
                EventProps *props = (EventProps *)o->subObjects->FindByID(0, EVENTPROPS_CLASSID, 0);
                if (props && props->m_nEvent > 0 && props->m_nEvent < MAX_EVENTS) m_pEventWaypoint[props->m_nEvent] = o;
            }
        }
        if (m_pListener) {
            sVirtual *game = ((CGameSim *)m_pRoot)->m_colManager;
            if (game) {
                IHitListeners *reg = (IHitListeners *)game->Message(0x095BC8D4, 0, 0);
                if (reg)
                    reg->Register(m_pListener);
                if (reg && StabOn() && game->IsKindOf(5)) {     // UI-38: remember the registry and follow its owner's lifetime
                    m_pReg = reg;
                    m_RegRef.Assign((sRefTarget *)game, 0, 0, 0);
                }
            }
        }
        m_bInitialized = true;
        return;
    }
    if (!m_pWaypoints) return;
    if (!m_Camera.parent)
        m_pRoot->AddChild(&m_Camera);
    if (m_fLifeTime > 0.0f && (m_fLifeTime -= dt) < 0.0f)
        StartEvent(MSG_EVENT_STOP, 0, 0);
    if (m_fBlurTime > 0.0f)
        m_fBlurTime -= dt;
    m_Shake.Update(dt);
    m_Camera.Action(0.0001f);
    m_Target.world = m_Camera.world;
    m_Shake.Apply(m_Target.world);
    SH3MOD_CAMDIR(if (SH3MOD_OWNED(SH3OV_CAMERA_DIRECTOR) && m_bActive && s_modDirected && s_modDirected == m_nEvent) ModCameraFrame(this);)
}
// FUNCTION: EVENTCAMERA 0x10001b50
void CEventCamera::StartEvent(int event, sObject *src, sObject *dst)
{
    if (event == MSG_EVENT_STOP && m_bActive) {
        SH3MOD_CAMDIR(if (SH3MOD_LINKED && (s_modDirected || SH3MOD_DLL_LISTENING(SH3EV_CAMERA_EVENT))) ModCameraEnded(this);)
        sController *ctl = (sController *)((sRuntimeInstance *)m_Camera.renderControllers)->FindByID(0, 0x1FEABC00, 0);
        if (ctl) {
            ctl->Stop(); delete ctl;
        }
        if (m_pWaypoint) {
            Detach(m_pCameraStart, m_pWaypoint);
            Detach(m_pTargetStart, m_pWaypoint);
            m_pTargetStart = 0; m_pCameraStart = 0;
            m_pWaypoint = 0;
        }
        if (m_pCameraObj) {
            delete m_pCameraObj; m_pCameraObj = 0;
        }
        if (m_pTargetObj) {
            delete m_pTargetObj; m_pTargetObj = 0;
        }
        m_nPriority = 0; m_nEvent = 0;
        m_bActive = false;
        return;
    }
    if (!m_bEnabled || event < 0 || event >= MAX_EVENTS) return;
    sObject *camParent = 0; sObject *tgtParent = 0;
    Transform3D camTr(false); Transform3D tgtTr(false);
    if (!GetEventSetup(&event, src, dst, &camParent, &tgtParent, &camTr, &tgtTr)) return;
    if (!m_pEventWaypoint[event]) return;
    EventProps *props = (EventProps *)m_pEventWaypoint[event]->subObjects->FindByID(0, EVENTPROPS_CLASSID, 0);
    if (m_bActive) {
        if (m_nEvent == 10 && props->m_nEvent == 10)
            m_fLifeTime = props->m_fLifeTime;
        if (props->m_nPriority <= m_nPriority)
            return;
        StartEvent(MSG_EVENT_STOP, 0, 0);
    }
    m_pWaypoint = m_pEventWaypoint[event];
    m_pTargetStart = 0;
    m_pCameraStart = 0;
    m_nPriority = props->m_nPriority;
    m_nEvent = props->m_nEvent;
    m_fLifeTime = props->m_fLifeTime;
    for (sObject *o = m_pWaypoint->child; o; o = o->sibling) {
        if (!m_pCameraStart && FindChild(o, props->m_szCameraStart))
            m_pCameraStart = o;
        if (!m_pTargetStart && FindChild(o, props->m_szTargetStart))
            m_pTargetStart = o;
    }
    Attach(m_pCameraStart, camParent, 1, &camTr);
    Attach(m_pTargetStart, tgtParent, 1, &tgtTr);
    sController *path = (sController *)sRuntimeClass::Create("FollowPath", (sRuntimeInstance **)&m_Camera.renderControllers, (uintptr_t)m_pRoot, 0);
    if (path) {
        path->Assign(&m_Camera, 0, 0);
        path->Reset();
        strcpy(((CFollowPath *)path)->m_szStart, props->m_szCameraStart);
        strcpy(((CFollowPath *)path)->m_szTarget, props->m_szTargetStart);
        path->Action(0);
    }
    m_pCameraObj = new(__FILE__, __LINE__) sAutoPointer;
    m_pCameraObj->Assign(camParent, 0, this, MSG_EVENT_STOP);
    m_pTargetObj = new(__FILE__, __LINE__) sAutoPointer;
    m_pTargetObj->Assign(tgtParent, 0, this, MSG_EVENT_STOP);
    sController *ctl = utl::FindCtl(&m_Camera, 0xCA406B0B, false);
    if (ctl)
        ctl->Reset();
    m_bActive = true;
    SH3MOD_CAMDIR(if (SH3MOD_OWNED(SH3OV_CAMERA_DIRECTOR) || SH3MOD_DLL_LISTENING(SH3EV_CAMERA_EVENT)) ModCameraStarted(this);)
}
// Puts a start waypoint back below its waypoint object (inlined into StartEvent).
inline void Detach(sObject *obj, sObject *parent)
{
    if (obj) { obj->ChangeParent(parent, true); obj->local.Init(true, true); obj->local.flag = true; obj->UpdateMatrix(1); obj->refcount--; }
}
// FUNCTION: EVENTCAMERA 0x10001f50
intptr_t CEventCamera::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case -98:
        UpdateEnabled();
        return m_bActive;
    case -96:
        UpdateEnabled();
        return (intptr_t)&m_Target;
    case -95: {
        if (!p1) return 0;
        UpdateEnabled(); memset((void *)p1, 0, 3 * sizeof(sRefTarget *));   // x64: the whole record (was 12)
        float *blur = (float *)p1; sRefTarget **obj = (sRefTarget **)p1;
        blur[0] = Clamp(0.0f, 1.0f, m_fBlurIntensity / m_fBlurDuration * m_fBlurTime); obj[1] = m_pCameraObj ? m_pCameraObj->Get() : 0;
        obj[2] = m_pTargetObj ? m_pTargetObj->Get() : 0;
        return 0;
    }
    case -94:
        UpdateEnabled();
        if (p1) strcpy((char *)p1, m_szEvent[m_nEvent]);
        if (p2) *(float *)p2 = m_fLifeTime;
        return m_nEvent;
    case -99:
        UpdateEnabled();
    default:
        if (!m_pWaypoints) return 0;
        break;
    case -91: {
        if (m_nEvent != 15 && m_nEvent != 16) return 0;
        sController *ctl = utl::FindCtl(&m_Camera, 0x1FEABC00, false);
        if (ctl) { ctl->Stop(); return 0; }
        return Message(MSG_EVENT_STOP, 0, 0);
    }
    }
    switch (msg) {
    case -100:
        UpdateEnabled();
        if (m_bActive) {
            sObject *cam = p1 ? (sObject *)p1 : sCamera::camlist; cam->world = m_Target.world;
            return 0;
        }
        break;
    case -93:
        UpdateEnabled();
        if ((m_nEvent == 2 || m_nEvent == 3) && p1) {
            sObject *o = (sObject *)p1; float dx = o->world.t[0] - m_Camera.world.t[0];
            float dy = o->world.t[1] - m_Camera.world.t[1]; float dz = o->world.t[2] - m_Camera.world.t[2];
            if (dx * dx + dy * dy + dz * dz < 0.36f && !m_Shake.IsActive()) {
                m_Shake.Start(0.04f, 3.0f, 3.0f);
                return 0;
            }
        }
        break;
    case -92:
        UpdateEnabled(); OnHit((sObject *)p1);
        return 0;
    case MSG_EVENT_STOP:
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
    case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: {
#define PLAYER (((CGameSim *)m_pRoot)->m_player)
        UpdateEnabled(); StartEvent(msg, (sObject *)p1, (sObject *)p2);
        if (!PLAYER || !m_pCameraObj) return 0;
        float d[3]; sObject *obj = (sObject *)m_pCameraObj->Get();
        if (obj) {
            Sub3(d, PLAYER->local.t, obj->local.t);
            if (Normalize(d, d) * 10.0f > GetGameplaySettings()->m_fRangeLimit - 2000.0f) {
                StartEvent(MSG_EVENT_STOP, 0, 0);
                break;
            }
        }
        if (!m_pTargetObj) return 0;
        obj = (sObject *)m_pTargetObj->Get();
        if (!obj) return 0;
        Sub3(d, PLAYER->local.t, obj->local.t);
        if (Normalize(d, d) * 10.0f > GetGameplaySettings()->m_fRangeLimit - 2000.0f)
            StartEvent(MSG_EVENT_STOP, 0, 0);
        break;
    }
    }
    return 0;
}
inline CHitListener::CHitListener(CEventCamera *owner) { m_pOwner = owner; }
// FUNCTION: EVENTCAMERA 0x10002420
bool CHitListener::OnHit(SRayHit *hit)
{
    CEventCamera *ec = m_pOwner;
    if (ec && ec->m_bActive && ec->m_nEvent == 5 && (sObject *)hit->m_pSource && ((sObject *)hit->m_pSource)->IsKindOf(0x2F39AE75))
        ec->OnHit((sObject *)((sController *)hit->m_pSource)->target);   // the torpedo controller's object (was read as sObject::parent: the same offset on x86 and x64, X64_CLASSID_CASTS.tsv)
    return false;
}
// FUNCTION: EVENTCAMERA 0x100019f0
void CEventCamera::OnHit(sObject *obj)
{
    if (obj && m_pTargetObj && obj == m_pTargetObj->Get()) { m_Shake.Start(m_fShakeMagnitude, m_fShakeFrequency, m_fShakeDuration); m_fBlurTime = m_fBlurDuration; m_fBlurIntensity = m_fBlurIntensityCfg; }
}
inline void CEventCamera::UpdateEnabled() { m_bEnabled = GetGameplaySettings()->m_bSwitch[12] == 0; }
inline EventProps::~EventProps() {}

// Header (EventCamera.h, TRuntime.h) and compiler-generated functions:
// FUNCTION: EVENTCAMERA 0x10001080
// IExplosive::OnHit (folded with OnCollision / OnImpact)
// FUNCTION: EVENTCAMERA 0x10001250
// CCopyProp::`scalar deleting destructor' (local)
// FUNCTION: EVENTCAMERA 0x10001270
// CStrProp::`scalar deleting destructor' (local)
// FUNCTION: EVENTCAMERA 0x10001290
// EventProps::GetClassID (folded with EventPropsClass::GetClassID)
// FUNCTION: EVENTCAMERA 0x10001700
// CEventCamera::GetClassID (folded with CEventCameraClass::GetClassID)
// FUNCTION: EVENTCAMERA 0x10001a50
// EventProps::Clone
// FUNCTION: EVENTCAMERA 0x10001a80
// EventPropsClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x10001ae0
// EventProps::`scalar deleting destructor'
// FUNCTION: EVENTCAMERA 0x10001b10
// IExplosive::`scalar deleting destructor' (folded with CHitListener's)
// FUNCTION: EVENTCAMERA 0x10001b30
// CEventCamera::`scalar deleting destructor'
// FUNCTION: EVENTCAMERA 0x10001f30
// sAutoPointer::`scalar deleting destructor' (local)
// FUNCTION: EVENTCAMERA 0x10002be0
// CEventCameraClass::CreateInstance
// FUNCTION: EVENTCAMERA 0x10002c70
// CRuntimeProps-derived `scalar deleting destructor' (EventPropsClass, CEventCameraClass, the RuntimeClasses)
// FUNCTION: EVENTCAMERA 0x10003de0
// dynamic initializer of g_EventPropsClass
// FUNCTION: EVENTCAMERA 0x10003e00
// dynamic initializer of EventCameraClass
// FUNCTION: EVENTCAMERA 0x10003f80
// atexit destructor thunk of g_EventPropsClass
// FUNCTION: EVENTCAMERA 0x10003f90
// atexit destructor thunk of EventCameraClass
