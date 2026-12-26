// Sim.cpp - the first /GL object of SH3Sim.act (our file name; the TU has no __FILE__ of its
// own): the base controllers' out-of-line members, _SimMan, its runtime class and the Sim.cfg
// settings.  It emits the header inlines of Sim.h (and of SimMessages.h's CSimObjMsg) at
// 0x10001000-0x100021ff.  re/archive/docs/sh3sim.md.
#include <string.h>
#include <math.h>
#include "Sim.h"
#include "../FileManager/FileManager.h"
#include "../Stability/Stability.h"
#include "../Sim/SimScene.h"   // CGameSim (ours)
#include "../Sim/SimLabel.h"   // _SimLabel (SimSetVisibleIf)
#include "../Particles/ParticleGenerator.h"   // ParticleGeneratorBase (SimDetach)
#include "../SH3Collisions/ScalableParticleEffect.h"   // SCALABLEPARTICLEEFFECT_CLASSID (SimDetach)
#include "../ModApi/ModFilterHooks.h"    // SH3F_AMBIENT_LIGHT (the mod API; the plain value without it)
#if defined(SH3MOD_DLL)
#include "../ModApi/ModTunableTable.h"   // the mod API (5E E2): AI.NightLight
#endif
// ---------------------------------------------------------------- header inlines (COMDATs)
// FUNCTION: SH3SIM 0x10001000 CSimObjMsg::GetID
// FUNCTION: SH3SIM 0x10001010 CSimNetCtl::GetObjectType
// FUNCTION: SH3SIM 0x10001020 CSimObjMsg::OnReceive
// (0x10001030 CSimNetCtl::IsKindOf: referenced only by the base vftable, emitted by its own TU)
// FUNCTION: SH3SIM 0x10001060 CSimNetCtl::GetPhysicalDest
// FUNCTION: SH3SIM 0x10001070 CSimManNet::GetClassID
// FUNCTION: SH3SIM 0x10001080 CSimManNet::IsKindOf
// FUNCTION: SH3SIM 0x10002c70 ??1CSimObjMsg@@UAE@XZ
// CSimNetCtl's adjustor thunks to its ??_G (0x1001ee80, ICF-folded with CSimManNet's).
// FUNCTION: SH3SIM 0x1002dd70 ??_ECSimNetCtl@@WEA@AEPAXI@Z
// FUNCTION: SH3SIM 0x1002dd80 ??_ECSimNetCtl@@WEE@AEPAXI@Z
// FUNCTION: SH3SIM 0x1002dd90 ??_ECSimNetCtl@@WHM@AEPAXI@Z
// FUNCTION: SH3SIM 0x10001550 ??_GCSimLinked@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10001730 ??_G_SimMan@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10001810 _SimMan::CreateNet
// FUNCTION: SH3SIM 0x10001e40 _SimMan::GetLight
// FUNCTION: SH3SIM 0x10001e50 _SimMan::Clone
// FUNCTION: SH3SIM 0x10001e80 _SimMan::IsKindOf
// FUNCTION: SH3SIM 0x10001ec0 _SimMan::GetClassID
// FUNCTION: SH3SIM 0x10001ed0 CSimLinked::GetClassID
// FUNCTION: SH3SIM 0x10001ee0 CSimLinked::OnLinkDeleted
// FUNCTION: SH3SIM 0x10001ef0 _SimManClass::CreateInstance
// FUNCTION: SH3SIM 0x10001f30 CSimController::Get45988
// FUNCTION: SH3SIM 0x10001f40 CSimController::Get44988
// FUNCTION: SH3SIM 0x10001f50 CSimController::Get44984
// FUNCTION: SH3SIM 0x10001f60 CSimController::Get44980
// FUNCTION: SH3SIM 0x10001f70 CSimController::GetSimMan
// FUNCTION: SH3SIM 0x10001f80 CSimController::GetClassID
// FUNCTION: SH3SIM 0x100020e0 CSimLinked::IsKindOf
// FUNCTION: SH3SIM 0x10002170 ??_GCSimLink@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100021e0 CSimController::IsKindOf
#include "../Kernel/ArgLog.h"
// ---------------------------------------------------------------- data
// Shared state of all controllers: the current simulation manager, and four further globals the
// controllers reach through virtuals 17-20 (meaning unknown; s_ap44988 is a 1024-entry table).
_SimMan *CSimController::s_pSimMan;
void *CSimController::s_p44980;
void *CSimController::s_p44984;
void *CSimController::s_ap44988[1024];
void *CSimController::s_p45988;

static float s_aWavesPrev[65 * 65];         // the sea grid's heights at the last Update   // our name
static float s_aWaves[65 * 65];             // wave heights of the 65x65 grid (Update: their vertical speeds)
static float s_fWavesTime;                  // the sea's time at the last Update (SetInstance: FLT_MAX, none yet)

// Sim.cfg settings with their built-in defaults (overwritten by SSimCfgLoader at DLL load).
// g_fSim108 and g_fSim124 are never read from the file (meaning unknown).
float g_fWavesAmplitude = 1.0f;
float g_fWavesAttenuation = 0.1f;
float g_fSim108 = 1.0f;
SSimAIWeapon g_SimAIWeapons[2] = { { 4000.0f, 2.0f, 10.0f }, { 500.0f, 4.0f, 6.0f } };
float g_fSim124 = 0.0f;
SSimDetection g_SimDetection[4] = {
    { 1.0f, 0.0f, 0.01f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 1.0f, 0.0f, 0.01f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 1.0f, 0.0f, 0.01f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
    { 1.0f, 0.0f, 0.01f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
};
float g_fLostContactTime = 15.0f;

static _SimManClass s_SimManClass;

// ---------------------------------------------------------------- CSimController
// Life cycle of every sim controller: the engine calls Action(dt) each frame.  Until Init()
// returns 0 the controller is not started; Init() returning 1 means "cannot run here" and the
// controller removes and deletes itself.  Once started, Action runs Update(dt) (dt in seconds)
// and then the render controller's own Action.

// The copy (Clone) shares the game, settings and master flag of the original; m_pRoot always
// points at the first controller of the clone chain.  The copy gets no network side of its own.
// FUNCTION: SH3SIM 0x100010b0
CSimController::CSimController(CSimController &other) : sRenderController(other)
{
    m_bStarted = other.m_bStarted;
    m_pRoot = &other;
    while (m_pRoot != m_pRoot->m_pRoot)
        m_pRoot = m_pRoot->m_pRoot;
    m_pGame = other.m_pGame;
    m_pSettings = other.m_pSettings;
    m_bMaster = other.m_bMaster;
    m_pNet = 0;
}

// Reference-counted delete: on the last release, every attached sub-object is released or
// deleted before the controller itself.
// FUNCTION: SH3SIM 0x10001100
void CSimController::DeleteMe()
{
    if (--refcount <= 0) {
        while (subObjects) {
            if (subObjects->IsKindOf(5)) {
                sRefTarget *t = (sRefTarget *)subObjects;
                t->Remove();
                t->DeleteMe();
            } else
                delete subObjects;
        }
        delete this;
    }
}

// Removes the controlled object from the scene (a sunk ship, an exploded shell, ...).  On the
// master machine the network side first broadcasts the destruction (message 0x96C, the
// sObjDestroyMsg net type) so the remote copies go too; a remote copy that still has a network
// side leaves the deletion to that message.
// FUNCTION: SH3SIM 0x10001160
void CSimController::Destroy(bool detach)
{
    if (m_bMaster) {
        if (m_pNet) {
            m_pNet->Message(0x96C, detach, 0);
            m_pNet->Send((sRefTarget *)target, 0, 0);
        }
        RemoveTarget(detach, true);
    } else
        RemoveTarget(detach, m_pNet == 0);
}

// Coordinate conversions.  The simulation works in world metres (CEarthCoords: doubles for x/z); the
// render scene is scaled 1:10 and its world root is moved with the camera (floating origin), so
// the root's translation x 10 is the world position of the scene origin.  ToScene/FromScene
// convert offsets in metres relative to that origin; the Scaled variants give true scene units
// (metres / 10).  FromScene* wrap the result around the world (SimWrapPos).
// FUNCTION: SH3SIM 0x10001230
void CSimController::ToScene(float *out, CEarthCoords *pos)
{
    float *o = m_pGame->m_loader->World()->local.t;
    out[0] = (float)(pos->m_dX - o[0] * 10.0f);
    out[1] = pos->m_fY - o[1] * 10.0f;
    out[2] = (float)(pos->m_dZ - o[2] * 10.0f);
}

// FUNCTION: SH3SIM 0x10001270
void CSimController::FromScene(CEarthCoords *pos, float *v)
{
    float *o = m_pGame->m_loader->World()->local.t;
    pos->m_dX = o[0] * 10.0f + v[0];
    pos->m_fY = o[1] * 10.0f + v[1];
    pos->m_dZ = o[2] * 10.0f + v[2];
    SimWrapPos(pos);
}

// FUNCTION: SH3SIM 0x100012c0
void CSimController::ToSceneScaled(float *out, CEarthCoords *pos)
{
    float *o = m_pGame->m_loader->World()->local.t;
    out[0] = (float)(pos->m_dX * 0.1f - o[0]);
    out[1] = pos->m_fY * 0.1f - o[1];
    out[2] = (float)(pos->m_dZ * 0.1f - o[2]);
}

// FUNCTION: SH3SIM 0x10001300
void CSimController::FromSceneScaled(CEarthCoords *pos, float *v)
{
    float *o = m_pGame->m_loader->World()->local.t;
    pos->m_dX = (o[0] + v[0]) * 10.0;
    pos->m_fY = (o[1] + v[1]) * 10.0f;
    pos->m_dZ = (o[2] + v[2]) * 10.0;
    SimWrapPos(pos);
}

// Default start-up: no game scene or no target object -> 1 (the controller deletes itself).  An
// object hanging directly under the world root is moved to the end of the sibling chain behind
// CGameSim+0x814, whose siblings the game updates every simulation sub-step.
// FUNCTION: SH3SIM 0x10001350
int CSimController::Init()
{
    if (!m_pGame || !target)
        return 1;
    sObject *obj = (sObject *)target;
    if (obj->parent == m_pGame->m_loader->World() && m_pGame->m_lastAction->sibling != obj) {
        m_pGame->m_loader->World()->RemoveChild(obj, false, false);
        obj->parent = m_pGame->m_loader->World();
        obj->refcount++;
        sObject **pp = &m_pGame->m_lastAction->sibling;
        for (sObject *c = *pp; c; c = *pp)
            pp = &c->sibling;
        *pp = obj;
    }
    return 0;
}

// FUNCTION: SH3SIM 0x100013e0
void CSimController::Action(float dt)
{
    if (m_bStarted) {
        Update(dt);
        sRenderController::Action(dt);
        return;
    }
    switch (Init()) {
    case 0:
        m_bStarted = true;
        sRenderController::Action(dt);
        break;
    case 1:
        sAutoList::Remove();
        DeleteMe();
        break;
    }
}

// SIMMSG_SETNET switches multiplayer replication: {master, create} creates (or refreshes) the
// network side and sets whether this machine simulates the object; create = 0 deletes it.
// SIMMSG_QUERYKIND lets FindController ask "are you a <class id>?".
// FUNCTION: SH3SIM 0x10001440
intptr_t CSimController::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    switch (msg) {
    case SIMMSG_SETNET: {
        bool *a = (bool *)p1;
        CSimNetCtl *net = m_pNet;
        if (a[1]) {
            m_bMaster = a[0];
            if (net)
                net->Refresh();
            else
                CreateNet();
            return 0;
        }
        if (net) {
            delete net;
            m_pNet = 0;
        }
        break;
    }
    case SIMMSG_QUERYKIND:
        return IsKindOf(p1) ? (intptr_t)this : 0;
    }
    return 0;
}

// ---------------------------------------------------------------- CSimLinked
// FUNCTION: SH3SIM 0x100014c0
CSimLinked::CSimLinked(sRuntimeInstance **list, sObject *owner) : CSimController(list, owner)
{
    m_Link.SetOwner(this, SIMMSG_LINKDELETED);
}

// Finds the first controller of class `id` on obj (default: the own target) or on its nearest
// ancestor that has one, and links to it (m_Link: this controller is told when it dies).  With
// p != 0 the found controller is asked (SIMMSG_QUERYKIND) for a sub-controller of class p, and
// the search goes on upwards until one answers.  Used e.g. by weapons and parts to find the unit
// they are mounted on.
// FUNCTION: SH3SIM 0x10001580
sRuntimeInstance *CSimLinked::FindController(sObject *obj, unsigned int id, unsigned int p)
{
    sRuntimeInstance *r = 0;
    sRuntimeInstance *c;
    if (!obj && !(obj = (sObject *)target))
        goto none;
top:
    for (c = (sRuntimeInstance *)obj->renderControllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(id))
            goto found;
    for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(id))
            goto found;
    goto next;
found:
    if (!p)
        goto link;
    r = (sRuntimeInstance *)c->Message(SIMMSG_QUERYKIND, p, 0);
    if (r)
        goto link;
next:
    obj = obj->parent;
    if (obj)
        goto top;
none:
    return 0;
link:
    m_Link.Set((sRefTarget *)c);
    return p ? r : c;
}

// The linked controller died: by default (OnLinkDeleted true) this controller goes with it.
// FUNCTION: SH3SIM 0x10001650
intptr_t CSimLinked::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == (int)SIMMSG_LINKDELETED) {
        if (OnLinkDeleted()) {
            sAutoList::Remove();
            DeleteMe();
        }
        return 0;
    }
    return CSimController::Message(msg, p1, p2);
}

// ---------------------------------------------------------------- _SimMan
// FUNCTION: SH3SIM 0x100016a0
_SimMan::_SimMan(sRuntimeInstance **list, sObject *owner) : CSimController(list, owner)
{
    SetInstance(this);
}

// FUNCTION: SH3SIM 0x10001750
_SimMan::_SimMan(_SimMan &other) : CSimController(other)
{
    SetInstance(this);
}

// FUNCTION: SH3SIM 0x100017b0
_SimMan::~_SimMan()
{
    if (m_pNet)
        delete m_pNet;
    s_pSimMan = 0;
}

// FUNCTION: SH3SIM 0x10001800
sRuntimeClass *_SimMan::GetRuntimeClass()
{
    return &s_SimManClass;
}

// Makes p the scene's simulation manager and resets its per-scene state and the wave-speed grid.
// FUNCTION: SH3SIM 0x10001860
void _SimMan::SetInstance(_SimMan *p)
{
    s_pSimMan = p;
    if (p) {
        p->m_fDt = 0;
        p->m_nLights = 0;
        p->m_fLight = 0;
        p->m_fFogStart = 0;
        p->m_fFogRange = 10000.0f;
        p->m_fWaves = 1.0f;
        p->m_bNightChanged = true;
    }
    memset(s_aWaves, 0, sizeof(s_aWaves));
    s_fWavesTime = 3.402823466e+38F;
}

// x rounded to the nearest integer, its sign kept (the 2^23 add below 2^23, _ftol above).   // our name
// FUNCTION: SH3SIM 0x10001f90
float SimRound(float x)
{ SH3_ARGLOG(SH3ArgRec("SH3Sim!SimRound").F(0, x));
    int s = *(int *)&x & 0x80000000;
    *(int *)&x &= 0x7fffffff;
    int n;
    if (x < 8388607.0f) {
        float t = x + 8388608.0f;
        n = *(int *)&t & 0x7fffff;
    } else
        n = (int)(x + 0.5f);
    float r = (float)n;
    *(int *)&r |= s;
    return r;
}

// The sea surface at (x, z) (metres): the height of the scene's sea grid (65x65 vertices of the water
// object's geometry, tiled with the period m_sea.m_heightScale / m_scaleZ x 30 m) scaled by m_sea.m_scaleY and
// Sim.cfg's amplitude, and through v (in: a vertical speed) the grid's vertical speed there, damped by
// the attenuation.
// FUNCTION: SH3SIM 0x100018c0
float _SimMan::WaveHeight(float x, float z, float *v)
{
    CWaterObject *w = &m_pGame->m_water;
    x = x / (w->m_sea.m_heightScale * 3.0f) * 0.1f;
    z = z / (w->m_sea.m_scaleZ * 3.0f) * 0.1f;
    float fx = (x - SimRound(x) + 0.5f) * 64.0f + 8388608.0f;
    float fz = (z - SimRound(z) + 0.5f) * 64.0f + 8388608.0f;
    int i = STAB_SEL(StabClamp(*(int *)&fz & 0x7fffff, 0, 64) * 65 + StabClamp(*(int *)&fx & 0x7fffff, 0, 64), (*(int *)&fz & 0x7fffff) * 65 + (*(int *)&fx & 0x7fffff));   // SIM-02: NaN / inf positions
    float h = w->geometry->vertices[i][1] * w->m_sea.m_scaleY;
    h = h * g_fWavesAmplitude * 10.0f;
    if (v) {
        float a = g_fWavesAttenuation * *v;
        *v = s_aWaves[i] * w->m_sea.m_scaleY * 10.0f / (a * a * 1.85f + 1.0f);
    }
    return h;
}

// The manager always starts; it creates its network side with the ID manager's current world
// set to 0 (so the net object gets a world-independent id).
// FUNCTION: SH3SIM 0x100019c0
int _SimMan::Init()
{
    SetInstance(this);
    if (m_pNet) {
        m_pNet->Refresh();
        return 0;
    }
    unsigned char world = GetDefaultIDManager()->SetCrtWorld(0);
    CreateNet();
    GetDefaultIDManager()->SetCrtWorld(world);
    return 0;
}

// Night light (the AI's 0.21 threshold).   // our name
inline bool SimDark(float light) { return light < (float)SH3MOD_TUNED(SH3TUN_AI_NIGHT_LIGHT, 0.21f); }

// Per frame: the lights (re-collected when the scene's light state changed; m_fLight the mean
// luminance x intensity of the ambient and parallel lights, m_bNightChanged set when it crossed 0.21),
// two scene ranges (m_fFogStart/m_fFogRange: the fog's start/end x m_fogDistance), the sea grid's
// vertical speeds (s_aWaves, from the heights of the last frame while the sea's m_cutoff is
// unchanged) and the sea state m_fWaves (the mean absolute height x the sea's m_scaleY / 422.5).  m_fDt keeps dt.
// FUNCTION: SH3SIM 0x10001a10
void _SimMan::Update(float dt)
{
    m_fDt = dt;
    bool dark = SimDark(m_fLight);
    if (m_nLightState != sCamera::dLightState) {
        m_nLights = 2;
        m_pGame->m_loader->World()->HierarchySweep(this, SIMMSG_LIGHT, 1);
        m_nLightState = sCamera::dLightState;
    }
    m_fLight = 0;
    int n = 0;
    for (int i = 1; i < m_nLights; i++) {
        sRefTarget *l = m_aLights[i].m_pTarget;
        if (l) {
            unsigned int id = l->GetClassID();
            if (id == 0xD || id == 0xE) {
                n++;
                float *col = ((sLight *)l)->color;
                m_fLight += (col[2] * 0.11f + col[1] * 0.59f + col[0] * 0.3f) * ((sLight *)l)->intensity;
            }
        }
    }
    if (n > 1)
        m_fLight /= n;
    if (SH3MOD_FILTERING(SH3F_AMBIENT_LIGHT))   // the mods' factors (MOD_API_STEP2_WORKPLAN.md WP2), before the night test
        m_fLight = SH3MOD_FILTER_F32(SH3F_AMBIENT_LIGHT, 0, m_fLight);
    m_bNightChanged = dark != SimDark(m_fLight);
    CGameSim *g = m_pGame;
    m_fFogStart = g->m_fogAbove.start * g->m_fogDistance * 10.0f;
    m_fFogRange = g->m_fogAbove.end * g->m_fogDistance * 10.0f;
    float *v = (float *)g->m_water.m_sea.m_mesh->vertices;
    float *p = s_aWavesPrev;
    m_fWaves = 0;
    if (dt != 0 && s_fWavesTime == g->m_water.m_sea.m_cutoff) {   // (m_cutoff: set from the environment, scene.cpp)
        // 1.4b keeps 1/dt as a float in dt's slot and multiplies by the stored value (0x10001bf6); the volatile
        // keeps that rounding under x87 (VC7.1 build), under SSE2 a float is rounded anyway (TEST_DECISIONS.md
        // item 16, FNSIM-4)
        *(volatile float *)&dt = 1.0f / dt;
        for (; p < s_aWavesPrev + 65 * 65; p++, v += 3) {
            s_aWaves[p - s_aWavesPrev] = (v[1] - *p) * *(volatile float *)&dt;
            *p = v[1];
            m_fWaves = (float)(m_fWaves + fabs(*p));
        }
    } else {
        s_fWavesTime = g->m_water.m_sea.m_cutoff;
        for (; p < s_aWavesPrev + 65 * 65; p++, v += 3) {
            *p = v[1];
            m_fWaves = (float)(m_fWaves + fabs(*p));
        }
    }
    m_fWaves = g->m_water.m_sea.m_scaleY * m_fWaves * 0.0023668639f;
}

// SIMMSG_LIGHT, sent by Update's hierarchy sweep to every light of the world: class 0xD (an
// ambient light, presumably) goes to slot 0, "SunLight" (class 0xE) to slot 1, other lights after.
// FUNCTION: SH3SIM 0x10001db0
intptr_t _SimMan::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == SIMMSG_LIGHT) {
        sRefTarget *light = (sRefTarget *)p1;
        if (light->IsKindOf(0xB)) {
            unsigned int id = light->GetClassID();
            if (id == 0xD) {
                m_aLights[0].Set(light);
                return 0;
            }
            if (id != 0xE) {
                STAB_DO(if (m_nLights >= 50) return 0) m_aLights[m_nLights++].Set(light);   // SIM-01: 50 light slots
                return 0;
            }
            if (!memcmp(light->name, "SunLight", 9))
                m_aLights[1].Set(light);
        }
    }
    return 0;
}

// ---------------------------------------------------------------- helpers
// FUNCTION: SH3SIM 0x10002000
void CSimLinked::SetLink(sRefTarget *target)
{
    m_Link.Set(target);
}

// The world wraps: x (east-west) spans 43,200 km, z (north-south) 21,600 km, centred on 0.
// (43,200 km = 21,600 arc minutes x 2,000 m, i.e. a 360 x 180 degree map; the 2 km per minute
// is just arithmetic on these constants, not a documented game unit.)
// FUNCTION: SH3SIM 0x10002060
void CSimController::SimWrapPos(CEarthCoords *pos)
{
    if (pos->m_dX > 21600000.0)
        pos->m_dX -= 43200000.0;
    if (pos->m_dX < -21600000.0)
        pos->m_dX += 43200000.0;
    if (pos->m_dZ > 10800000.0)
        pos->m_dZ -= 21600000.0;
    if (pos->m_dZ < -10800000.0)
        pos->m_dZ += 21600000.0;
}

// Re-points the link: it unhooks from the old target and hooks into the new target's
// sub-object list (so the target's death calls DeleteMe below); Set(0) notifies the owner.
// FUNCTION: SH3SIM 0x10002120
void CSimLink::Set(sRefTarget *target)
{
    if (m_pTarget == target)
        return;
    Remove();
    m_pTarget = target;
    if (target)
        Link((sAutoList **)&target->subObjects);
    else
        Notify();
}

// FUNCTION: SH3SIM 0x10002190
void CSimLink::DeleteMe()
{
    bool owned = m_bOwned;
    m_pTarget = 0;
    Notify();
    if (owned)
        sRefTarget::DeleteMe();
}

// ---------------------------------------------------------------- Sim.cfg
// Reads Data/Cfg/Sim.cfg once, from a static constructor (when the DLL loads).  Sections:
// [Mech] the wave amplitude/attenuation of WaveHeight; [AI Cannons] / [AI AA guns] the AI gunners'
// range (m), aiming error (degrees in the file, stored as radians) and fire wait (s);
// [AI detection] the time (minutes in the file, stored in seconds) after which a lost contact is
// forgotten; [Visual] [Radar] [Hydrophone] [Sonar] the detection model of each sensor kind.  Most
// detection values are stored inverted (1 / x) so the sensor code can multiply; the two speed
// factors are given in knots and stored as 1.94175 / x (1.94175 = knots per m/s), so that
// speed_in_m_s * factor = speed_in_knots / x.  Sensitivity is clamped to (0, 1).
struct SSimCfgLoader
{
    SSimCfgLoader();
};

// FUNCTION: SH3SIM 0x10002210
SSimCfgLoader::SSimCfgLoader()
{
    CIniFile ini("./Data/Cfg/Sim.cfg", false);
    g_fWavesAmplitude = ini.GetPrivateProfileFloat("Mech", "Waves amplitude", g_fWavesAmplitude);
    g_fWavesAttenuation = ini.GetPrivateProfileFloat("Mech", "Waves attenuation", g_fWavesAttenuation);
    const char *weapons[2] = { "AI Cannons", "AI AA guns" };
    int i;
    for (i = 0; i < 2; i++) {
        SSimAIWeapon *w = &g_SimAIWeapons[i];
        w->fMaxErrorAngle = ini.GetPrivateProfileFloat(weapons[i], "Max error angle", w->fMaxErrorAngle) * 0.017453292f;
        w->fMaxFireRange = ini.GetPrivateProfileFloat(weapons[i], "Max fire range", w->fMaxFireRange);
        w->fMaxFireWait = ini.GetPrivateProfileFloat(weapons[i], "Max fire wait", w->fMaxFireWait);
    }
    g_fLostContactTime = ini.GetPrivateProfileFloat("AI detection", "Lost contact time", g_fLostContactTime) * 60.0f;
    const char *sensors[4] = { "Visual", "Radar", "Hydrophone", "Sonar" };
    for (i = 0; i < 4; i++) {
        SSimDetection *d = &g_SimDetection[i];
        float f = ini.GetPrivateProfileFloat(sensors[i], "Detection time", d->fDetectionTime);
        f = f > 0.001f ? f : 0.001f;
        d->fDetectionTime = 1.0f / f;
        d->fLoseTime = ini.GetPrivateProfileFloat(sensors[i], "Lose time", d->fLoseTime);
        if (d->fLoseTime != 0.0f)
            d->fLoseTime = 1.0f / d->fLoseTime;
        f = ini.GetPrivateProfileFloat(sensors[i], "Sensitivity", d->fSensitivity);
        if (f < 1e-06f)
            f = 1e-06f;
        else if (f > 0.999999f)
            f = 0.999999f;
        d->fSensitivity = f;
        d->fHeightFactor = ini.GetPrivateProfileFloat(sensors[i], "Height factor", d->fHeightFactor);
        if (d->fHeightFactor != 0.0f)
            d->fHeightFactor = 1.0f / d->fHeightFactor;
        d->fFogFactor = ini.GetPrivateProfileFloat(sensors[i], "Fog factor", d->fFogFactor);
        if (d->fFogFactor != 0.0f)
            d->fFogFactor = 1.0f / d->fFogFactor;
        d->fLightFactor = ini.GetPrivateProfileFloat(sensors[i], "Light factor", d->fLightFactor);
        if (d->fLightFactor != 0.0f)
            d->fLightFactor = 1.0f / d->fLightFactor;
        d->fWavesFactor = ini.GetPrivateProfileFloat(sensors[i], "Waves factor", d->fWavesFactor);
        if (d->fWavesFactor != 0.0f)
            d->fWavesFactor = 1.0f / d->fWavesFactor;
        d->fEnemySurfaceFactor = ini.GetPrivateProfileFloat(sensors[i], "Enemy surface factor", d->fEnemySurfaceFactor);
        if (d->fEnemySurfaceFactor != 0.0f)
            d->fEnemySurfaceFactor = 1.0f / d->fEnemySurfaceFactor;
        d->fEnemySpeedFactor = ini.GetPrivateProfileFloat(sensors[i], "Enemy speed factor", d->fEnemySpeedFactor);
        if (d->fEnemySpeedFactor != 0.0f)
            d->fEnemySpeedFactor = 1.94175f / d->fEnemySpeedFactor;
        d->fSpeedFactor = ini.GetPrivateProfileFloat(sensors[i], "Speed factor", d->fSpeedFactor);
        if (d->fSpeedFactor != 0.0f)
            d->fSpeedFactor = 1.94175f / d->fSpeedFactor;
        d->fNoiseFactor = ini.GetPrivateProfileFloat(sensors[i], "Noise factor", d->fNoiseFactor);
        if (d->fNoiseFactor != 0.0f)
            d->fNoiseFactor = 1.0f / d->fNoiseFactor;
    }
}

static SSimCfgLoader s_SimCfgLoader;

// ---------------------------------------------------------------- hierarchy helpers
// Small helpers over the scene graph (objects: child/sibling chains; each object carries two
// controller lists, `controllers` and the second list at +0xA0) used by all controller TUs.
// FUNCTION: SH3SIM 0x100025c0
float SimClamp(float x, float lo, float hi)
{
    if (x < lo)
        return lo;
    if (x > hi)
        return hi;
    return x;
}

// FUNCTION: SH3SIM 0x100025f0
float SimMax(float a, float b)
{
    return a > b ? a : b;
}

// FUNCTION: SH3SIM 0x10002610
sRuntimeInstance *SimFindCtl(sObject *obj, unsigned int id, bool recurse)
{
    if (obj) {
        sRuntimeInstance *c;
        for (c = (sRuntimeInstance *)obj->renderControllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(id))
                return c;
        if (recurse) {
            for (sObject *ch = obj->child; ch; ch = ch->sibling) {
                sRuntimeInstance *r = SimFindCtl(ch, id, recurse);
                if (r)
                    return r;
            }
        }
    }
    return 0;
}

// SimStopCtls / SimResetCtls / SimRunCtls: stop, reset or start every controller of a list except
// `except`, optionally only those of class id (invert: only those NOT of that class).
// FUNCTION: SH3SIM 0x100026a0
void SimStopCtls(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert)
{
    for (sRuntimeInstance *c = list; c; c = (sRuntimeInstance *)c->next)
        if (c != except && (!id || (c->IsKindOf(id) ^ invert)))
            ((sController *)c)->Stop();
}

// FUNCTION: SH3SIM 0x100026e0
void SimResetCtls(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert)
{
    for (sRuntimeInstance *c = list; c; c = (sRuntimeInstance *)c->next)
        if (c != except && (!id || (c->IsKindOf(id) ^ invert)))
            ((sController *)c)->Reset();
}

// FUNCTION: SH3SIM 0x10002720
void SimRunCtls(sRuntimeInstance *list, sRuntimeInstance *except, unsigned int id, bool invert)
{
    for (sRuntimeInstance *c = list; c; c = (sRuntimeInstance *)c->next)
        if (c != except && (!id || (c->IsKindOf(id) ^ invert)))
            ((sController *)c)->running = true;
}

// FUNCTION: SH3SIM 0x10002760
void SimForAllCtls(sObject *obj, SimCtlFn fn, sRuntimeInstance *except, unsigned int id, bool invert)
{
    fn(obj->controllers, except, id, invert);
    fn((sRuntimeInstance *)obj->renderControllers, except, id, invert);
    if (obj->geometry)
        fn(((sRefTarget *)obj->geometry)->controllers, except, id, invert);
    for (sObject *ch = obj->child; ch; ch = ch->sibling)
        SimForAllCtls(ch, fn, except, id, invert);
}

// Sends a message to obj, its sub-objects and controllers and, recursively, to its children
// (id != 0: only to receivers of that class).
// FUNCTION: SH3SIM 0x100027d0
void SimMessageAll(sRefTarget *obj, int msg, uintptr_t p1, uintptr_t p2, unsigned int id)
{
    if (!obj)
        return;
    if (!id || obj->IsKindOf(id))
        obj->Message(msg, p1, p2);
    if (!obj->IsKindOf(8))
        return;
    sRuntimeInstance *c;
    for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
        if (!id || c->IsKindOf(id))
            c->Message(msg, p1, p2);
    for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
        if (!id || c->IsKindOf(id))
            c->Message(msg, p1, p2);
    for (c = (sRuntimeInstance *)((sObject *)obj)->renderControllers; c; c = (sRuntimeInstance *)c->next)
        if (!id || c->IsKindOf(id))
            c->Message(msg, p1, p2);
    for (sObject *ch = ((sObject *)obj)->child; ch; ch = ch->sibling)
        SimMessageAll(ch, msg, p1, p2, id);
}

// FUNCTION: SH3SIM 0x100028e0
void SimSetVisible(sObject *obj, bool visible)
{
    if (!obj)
        return;
    obj->visible = visible;
    for (sObject *ch = obj->child; ch; ch = ch->sibling)
        SimSetVisible(ch, visible);
}

// Shows/hides the first sub-tree that carries a _SimLabel (class 0x35D41AB3, SimLabel.cpp)
// whose label value is `key`.
// FUNCTION: SH3SIM 0x10002920
void SimSetVisibleIf(sObject *obj, int key, bool visible)
{
    if (!obj)
        return;
    for (sRuntimeInstance *c = obj->subObjects; c; c = (sRuntimeInstance *)c->next) {
        if (c->IsKindOf(SIMLABEL_CLASSID) && ((_SimLabel *)c)->m_nLabel == key) {
            SimSetVisible(obj, visible);
            return;
        }
    }
    for (sObject *ch = obj->child; ch; ch = ch->sibling)
        SimSetVisibleIf(ch, key, visible);
}

// FUNCTION: SH3SIM 0x10002990
sObject *SimFindByName(sObject *obj, const char *name)
{
    if (!obj || !name || !*name)
        return 0;
    if (obj->name && !strcmp(obj->name, name))
        return obj;
    sObject *r = 0;
    for (sObject *ch = obj->child; ch && !r; ch = ch->sibling)
        r = SimFindByName(ch, name);
    return r;
}

// Detaches the parts of a dying object: for the first object in the sub-tree that carries a
// particle generator (ParticleGeneratorBase, 0xB056FA34: aged to 1.0 and set to RUN_STOP) the
// controllers of class 0x36BAFC7F are stopped and the object is re-parented to `parent`.
// FUNCTION: SH3SIM 0x10002a20
void CSimController::SimDetach(sObject *obj, sObject *parent)
{
    if (!obj)
        return;
    bool found = false;
    sRuntimeInstance *c;
    for (c = (sRuntimeInstance *)obj->renderControllers; c; c = (sRuntimeInstance *)c->next) {
        if (c->IsKindOf(PARTICLEGENERATORBASE_CLASSID)) {
            ((ParticleGeneratorBase *)c)->m_fAge = 1.0f;
            ((ParticleGeneratorBase *)c)->m_RunMode = RUN_STOP;
            found = true;
        }
    }
    for (c = obj->controllers; c; c = (sRuntimeInstance *)c->next)
        if (c->IsKindOf(SCALABLEPARTICLEEFFECT_CLASSID))
            ((sController *)c)->Stop();
    if (found) {
        if (parent && parent != obj->parent)
            obj->ChangeParent(parent, true);
        return;
    }
    for (sObject *ch = obj->child; ch; ) {
        sObject *next = ch->sibling;
        SimDetach(ch, parent);
        ch = next;
    }
}

// Recomputes the world matrices of obj's sub-tree (flags 1: children, 2: following siblings);
// objects with flag 4 in +0xB1 are run through Action(0) instead when act is set.
// FUNCTION: SH3SIM 0x10002ae0
void SimUpdateMatrices(sObject *obj, int flags, bool act)
{
    if (!obj)
        return;
    if (flags & 2) {
        for (sObject *s = obj->sibling; s; ) {
            sObject *next = s->sibling;
            SimUpdateMatrices(s, 1, act);
            s = next;
        }
    }
    if (!(obj->renderFlags & 4)) {
        obj->UpdateMatrix(0);
        if (flags & 1)
            SimUpdateMatrices(obj->child, 3, act);
    } else if (act)
        obj->Action(0);
}

// ---------------------------------------------------------------- point transforms
inline void SimXformPt(Transform3D *t, float *p, float *out);

// The position of p (0: the origin) of obj in the frame of its ancestor anc; zero when obj is 0 or
// anc itself.   // our name
// FUNCTION: SH3SIM 0x10002b60
void SimPosIn(float *out, sObject *obj, sObject *anc, float *p)
{
    if (!obj || obj == anc) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    if (p)
        SimXformPt(&obj->local, p, out);
    else {
        out[0] = obj->local.t[0];
        out[1] = obj->local.t[1];
        out[2] = obj->local.t[2];
    }
    for (sObject *o = obj->parent; o && o != anc; o = o->parent) {
        Transform3D &t = o->local;
        float x = t.m[0][1] * out[1] + t.m[0][2] * out[2] + t.m[0][0] * out[0] + t.t[0];
        float y = t.m[1][1] * out[1] + t.m[1][2] * out[2] + t.m[1][0] * out[0] + t.t[1];
        float z = t.m[2][1] * out[1] + t.m[2][2] * out[2] + t.m[2][0] * out[0] + t.t[2];
        out[2] = z;
        out[0] = x;
        out[1] = y;
    }
}

// out = t * p (a point through a local transform).   // our name
// FUNCTION: SH3SIM 0x10002c10
void SimXformPt(Transform3D *t, float *p, float *out)
{
    float x = t->m[0][2] * p[2] + t->m[0][1] * p[1] + t->m[0][0] * p[0] + t->t[0];
    float y = t->m[1][2] * p[2] + t->m[1][0] * p[0] + t->m[1][1] * p[1] + t->t[1];
    float z = t->m[2][2] * p[2] + t->m[2][0] * p[0] + t->m[2][1] * p[1] + t->t[2];
    out[2] = z;
    out[0] = x;
    out[1] = y;
}

// FUNCTION: SH3SIM 0x10001030 ?IsKindOf@CSimNetCtl@@
//   CSimNetCtl::IsKindOf
