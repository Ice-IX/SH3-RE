// SdSubCtl.cpp - "SubmarineSound": the player submarine's engine, propeller, diving and interior
// sounds (SH3Sound.act; file name not attested: no __FILE__ of its own, between
// SdSplashWave.obj and SHSound.obj by code, .bss and .CRT$XCU).
#include "SdCommon.h"
#include "../Utils/Utils.h"
#include "SdSim.h"   // unit_Ship, SonarTarget (ours)

extern int g_anSubDistances[4];     // SdMenu.cpp
sController *g_pSubCtl;

class SdSubCtl : public TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>
{
public:
    int          m_nSounds;         // +0x48  10
    SoundSourceCtl *m_pSound[10];      // +0x4C  DiveIn, ToSurface, WaveLap, TorpDoor1, Shipwake, DieselEx, DieselUw, ElectricEx, Propeller, [9] rain
    int          m_n74;             // +0x74  5: the interior sounds, a {count, array} pair like m_nSounds
    union {                         // +0x78  (Init looks the first one up through an {index, name} record)
        SoundSourceCtl *m_pInteriorSnd[5];
        struct { SdPlaylist *m_pInterior; SoundSourceCtl *m_pDiveSequence, *m_pDiveSiren; // +0x78 "DepthCranks" (a "SoundPlaylist"), +0x7C, +0x80
                 SoundSourceCtl *m_pTanksBlow, *m_pTanksFlood; };                   // +0x84, +0x88
    };
    sRuntimeInstance *m_pEngine;    // +0x8C  the propulsion object (id 0x2DD99997; +0x320 -> +0xC: shaft speed, rad/s)
    sController *m_pHydro;          // +0x90  a "SonarTarget" on the electric-engine sound: the own boat as heard on the hydrophone
    sObject     *m_pInside;         // +0x94  the interior object (player's boat only)
    EnvSim      *m_pSky;            // +0x98  the weather below the sky (m_mgr.m_nPrecipitation: raining)
    float        m_fMaxRpm;         // +0x9C  240: diesel rpm of pitch 1.0
    float        m_fMaxRpmElectric; // +0xA0  150: electric-motor rpm of pitch 1.0
    float        m_fPitch;          // +0xA4  engine pitch factor
    float        m_fVolume;         // +0xA8  engine volume (percent)
    bool         m_bSurface;        // +0xAC  stopped near the surface (wave lapping plays)
    float        m_fCrankTimer;     // +0xB0  1000 (= idle): seconds to the next hull creak
    int          m_nCrankLevel;     // +0xB4  -1: depth band of the creaks (index into g_anSubDistances)
    float        m_fCrankDelay;     // +0xB8  grows by dt/10 while deep (up to 20 s): creaks get rarer
    float        m_fSirenTimer;     // +0xBC  -1: seconds the dive siren keeps sounding
    bool         m_bEngineChange;   // +0xC0
    int          m_nEngine;         // +0xC4  1: electric, else diesel
    int          m_nFrame;          // +0xC8  g_nSoundFrame seen last

    SdSubCtl(sRuntimeInstance **list, sObject *owner);
    SdSubCtl(SdSubCtl &other);
    virtual ~SdSubCtl() { if (g_pSubCtl == this) g_pSubCtl = 0; }
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDCTL_CLASSID || TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>::IsKindOf(id); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual void Action(float dt);
    virtual bool BeforeRender(sCamera *cam, Transform3D *tr, bool) { return true; }
    void Init();
};

template <> inline TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("SubmarineSound", "SubmarineSound Render Controller.", (RuntimeCategory)1001, 0); }

// FUNCTION: SH3SOUND 0x10006aa0
SdSubCtl::SdSubCtl(sRuntimeInstance **list, sObject *owner) : TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>(list, owner)
{
    m_nSounds = 10;
    int i; for (i = 0; i < 10; i++)   // i declared before the loop: it is used by the second loop below (VC7.1 for-scope)
        m_pSound[i] = 0;
    m_n74 = 5; for (i = 0; i < 5; i++) m_pInteriorSnd[i] = 0;
    m_nEngine = 0; m_bEngineChange = false; m_pEngine = 0; m_pHydro = 0; m_pSky = 0; m_fVolume = 0; m_fPitch = 0;
    m_bSurface = false; m_pInside = 0; m_fCrankDelay = 0; m_nFrame = 0;
    m_fMaxRpm = 240.0f; m_fMaxRpmElectric = 150.0f; m_fSirenTimer = -1.0f; m_fCrankTimer = 1000.0f; m_nCrankLevel = -1;
}

// FUNCTION: SH3SOUND 0x10006b80
SdSubCtl::SdSubCtl(SdSubCtl &other) : TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>(other)
{
    m_nSounds = 10;
    int i; for (i = 0; i < 10; i++)   // (as above)
        m_pSound[i] = 0;
    m_n74 = 5; for (i = 0; i < 5; i++) m_pInteriorSnd[i] = 0;
    m_nEngine = other.m_nEngine; m_bEngineChange = false; m_pEngine = 0; m_pHydro = 0; m_fMaxRpm = other.m_fMaxRpm;   // statement order FITTED (ss5 search)
    m_fMaxRpmElectric = other.m_fMaxRpmElectric; m_pSky = 0; m_fVolume = 0; m_fPitch = 0; m_bSurface = false; m_pInside = 0;
    m_fSirenTimer = other.m_fSirenTimer; m_fCrankTimer = other.m_fCrankTimer; m_nCrankLevel = other.m_nCrankLevel;
    m_fCrankDelay = other.m_fCrankDelay; m_nFrame = 0;
}

// True when every corner of the object's box (geometry +0x70..+0x88: x, y, z bounds) lies below
// the water plane y = 0 (only the x/y corner pairs at one z are tested), recursively for the
// siblings (flags 2) and the children (flags 1)
// FUNCTION: SH3SOUND 0x10006c80
bool IsSubmerged(sObject *obj, unsigned int flags)
{
    float m10 = obj->world.m[1][0], m11 = obj->world.m[1][1], m12 = obj->world.m[1][2], ty = obj->world.t[1];
    sGeometry *g;   // read only once visible (the original tests +0xAF before it loads the geometry)
    if (obj->visible && (g = obj->geometry) != 0 && g->faceIndices) {
        float *z = &g->bboxMax[1];  // the box's top; the corners: x bboxMin[0] / bboxMax[0], y bboxMin[2] / bboxMax[2]
        float *x = &g->bboxMin[0];
        for (int i = 0; i < 2; i++, x += 3) {
            float *y = &g->bboxMin[2];
            for (int j = 0; j < 2; j++, y += 3) {
                float p[3] = { *x, *y, *z };
                if (m12 * p[1] + p[0] * m10 + m11 * p[2] + ty > 0.0f)
                    return false;
            }
        }
    }
    if (obj->sibling && (flags & 2) && !IsSubmerged(obj->sibling, flags))
        return false;
    if (obj->child && (flags & 1) && !IsSubmerged(obj->child, 2))
        return false;
    return true;
}

// Game events sent to the submarine's sound controller (the senders are in sh3.exe)
// FUNCTION: SH3SOUND 0x10006d80
int SdSubCtl::Message(int msg, unsigned int p1, unsigned int)
{
    if (!m_bFlag)
        return 0;
    switch (msg) {
    case 1:                         // torpedo tube door (1 and 2: the same sound)
    case 2:
        if (m_pSound[3]) { m_pSound[3]->Message(1, 1, 0); return 0; }
        break;
    case 4:                         // diving
        if (m_pSound[0]) { m_pSound[0]->Message(1, 1, 0); return 0; }
        break;
    case 5:                         // surfacing
        if (m_pSound[1]) { m_pSound[1]->Message(1, 1, 0); return 0; }
        break;
    case 6:                         // engine switch: p1 != 0 electric motors, else diesels
        m_bEngineChange = true;
        m_nEngine = p1 != 0;
        return 0;
    case 7:                         // dive sequence (if the game state flag at +0x1DA484 allows it), p1: with the siren for 10 s
        if (SdScene(m_pOwner)->m_gameInfo->m_1da484) {
            SoundPlay(m_pDiveSequence, true, false);
            if (p1) {
                SoundPlay(m_pDiveSiren, true, true);
                m_fSirenTimer = 10.0f;
                return 0;
            }
        }
        break;
    case 8:                         // blow the ballast tanks
        SoundPlay(m_pTanksBlow, true, false);
        return 0;
    case 9:                         // flood the tanks
        SoundPlay(m_pTanksFlood, true, false);
        break;
    }
    return 0;
}

struct SubSoundName { int index; char name[0x80]; };

// First update: finds the boat's sounds by identifier below the boat object, the creak sound in
// the interior (player boat only) and creates the dive/tank sounds there; puts a "SonarTarget"
// on the electric-engine sound's object
// FUNCTION: SH3SOUND 0x10006fe0
void SdSubCtl::Init()
{
    sObject *obj = (sObject *)target;
    SubSoundName names[9] = { { 0, "DiveIn" }, { 1, "ToSurface" }, { 2, "WaveLap" }, { 7, "ElectricEx" }, { 5, "DieselEx" },
                              { 6, "DieselUw" }, { 8, "Propeller" }, { 3, "TorpDoor1" }, { 4, "Shipwake" } };
    SubSoundName interior[1] = { { 0, "DepthCranks" } };   // initialised after names[] (store order)
    SubSoundName *n = names;
    for (int i = 9; i; i--, n++) {
        SoundSourceCtl **p = &m_pSound[n->index];
        if (!*p) {
            *p = FindSound(obj, n->name);
            if (!*p) Trace("SND: ERROR: Submarine sound not found (%s)", n->name);
        }
    }
    if (m_pOwner->IsKindOf(0x775ABC28) && SdScene(m_pOwner)->m_player == obj)
        m_pInside = SdScene(m_pOwner)->m_controlRoom;
    if (m_pInside) {
        g_pSubCtl = this; n = interior;
        SoundSourceCtl **p = &m_pInteriorSnd[n->index];
        if (!*p) {
            *p = FindSoundSource(m_pInside, n->name);
            if (!*p) Trace("SND: ERROR: Submarine interior sound not found (%s)", n->name);
        }
        m_pDiveSequence = CreateSoundSource((sRuntimeInstance **)&m_pInside->controllers, m_pInside, (unsigned int)m_pOwner, "Submarine.DiveSequence", "", 4, true, true);
        m_pDiveSiren = CreateSoundSource((sRuntimeInstance **)&m_pInside->controllers, m_pInside, (unsigned int)m_pOwner, "Submarine.DiveSiren", "", 4, true, true);
        m_pTanksFlood = CreateSoundSource((sRuntimeInstance **)&m_pInside->controllers, m_pInside, (unsigned int)m_pOwner, "Submarine.TanksFlood", "", 4, true, true);
        m_pTanksBlow = CreateSoundSource((sRuntimeInstance **)&m_pInside->controllers, m_pInside, (unsigned int)m_pOwner, "Submarine.TanksBlow", "", 4, true, true);
    }
    m_pEngine = obj->HFindByID(0, 0x2DD99997, 3, 1);
    if (m_pSound[7] && m_pSound[7]->target) {
        sObject *t = (sObject *)m_pSound[7]->target;
        sController *c = (sController *)sRuntimeClass::Create("SonarTarget", (sRuntimeInstance **)&((sObject *)m_pSound[7]->target)->controllers, 0, 0);
        if (c) {
            if (t)
                c->Assign(t, 0, 0);
            c->Reset();
        }
        m_pHydro = c;
    }
}

// Per frame (depth = -10 * world y, used as metres):
//  * engine: one of DieselEx (5), DieselUw (6: diesel while the camera is under water) or
//    ElectricEx (7) plays; rpm = |shaft speed| * 60 / 2pi; pitch is piecewise linear 0.66 / 1.0 /
//    1.45 at 0 / max / 2 max rpm, volume 90 / 98 / 100 % (silent below 4 rpm); propeller likewise;
//    interior * 0.86, exterior above water * 0.97..1 (less with depth) and silent once the hull
//    is under water; rain on deck plays above water while it rains;
//  * wake: volume 1 - 0.61 * (depth - 2) / 4, cut below 0.4;
//  * wave lap: while nearly stopped (< 5 rpm) shallower than 7 m, volume 100 - 5 * depth (>= 70);
//  * interior (player): hull creaks at random intervals once deeper than the depth bands of
//    g_anSubDistances (SdMenu.cpp), the band index picks the creak strength; the dive siren timer.
// FUNCTION: SH3SOUND 0x10007460
void SdSubCtl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bFlag) {
        Init();
        m_bFlag = true;
        return;
    }
    float depth = obj->world.t[1] * -10.0f;
    int env = g_nAmbientEnv;
    int mode = m_nEngine == 1 ? 7 : (env == 2) + 5;
    float rpm = 0.0f;
    if (m_pEngine) {
        rpm = SdShip(m_pEngine)->m_pRecs->m_fRate * 9.549297f;
        if (rpm < 0.0f)
            rpm = -rpm;
        float max = m_nEngine == 1 ? m_fMaxRpmElectric : m_fMaxRpm;
        float top = max + max;
        m_fPitch = Map(0.66f, 1.0f, 1.45f, 0.0f, max, top, rpm);
        m_fVolume = rpm > 4.0f ? Map(90.0f, 98.0f, 100.0f, 0.0f, max, top, rpm) : 0.0f;
    } else {
        m_fPitch = 1.0f;
        m_fVolume = 100.0f;
    }
    float *vol = &m_fVolume;
    sController *h = m_pHydro;
    if (h && SdSonar(h)->m_pSound) {
        SdSonar(h)->m_fVolume = *vol;
        SdSonar(m_pHydro)->m_pSound->SetPitch(m_fPitch);
    }
    float k;
    if (env == 3)
        *vol = *vol * 0.86f;
    else if (env == 1) {
        float c = 1.0f - (1.0f - 0.97f) * ((depth - 2.0f) * 0.25f);
        *vol = (c < 0.97f ? 0.97f : c > 1.0f ? 1.0f : c) * *vol;
        if (IsSubmerged(obj, 1))
            *vol = 0.0f;
        if (!m_pSky) {
            sRefTarget *sky = sObject::globallist->FindByName("Sky");
            if (sky)
                m_pSky = (EnvSim *)sky->FindSubObjectByID(0, ENVSIM_CLASSID, 0);
        }
        if (!m_pSky || !m_pSky->m_mgr.m_nPrecipitation) {
            if (m_pSound[9])
                m_pSound[9]->Message(1, 0, 0);
        } else if (m_pSound[9])
            m_pSound[9]->Message(1, 1, 1);
        k = 0.97f;
        goto volume;
    }
    if (m_pSound[9])
        m_pSound[9]->Message(1, 0, 0);
    if (env == 4)
        *vol = 0.0f;
    k = 1.0f;
volume:
    k = k * *vol;
    SoundSourceCtl **s = &m_pSound[mode];
    if (*s)
        (*s)->Message(3, (unsigned int)&m_fPitch, 0);
    if (*s)
        (*s)->Message(2, (unsigned int)&k, 0);
    if (m_pSound[8])
        m_pSound[8]->Message(3, (unsigned int)&m_fPitch, 0);
    if (m_pSound[8])
        m_pSound[8]->Message(2, (unsigned int)vol, 0);
    float wake = 1.0f - 0.61f * ((depth - 2.0f) * 0.25f);
    wake = wake < 0.4f ? 0.0f : wake > 1.0f ? 1.0f : wake;
    if (env == 2)
        wake = wake * 0.97f;
    wake = wake * *vol;
    if (m_pSound[4])
        m_pSound[4]->Message(2, (unsigned int)&wake, 0);
    bool surface = rpm < 5.0f && depth < 7.0f;
    if (m_bSurface != surface || m_nFrame != g_nSoundFrame) {
        int play = surface && env == 1;
        if (m_pSound[2])
            m_pSound[2]->Message(1, play, 1);
    }
    m_bSurface = surface;
    if (surface) {
        float x = depth * (1.0f / 6.0f);
        x = 100.0f - x * 30.0f;
        float v = x < 70.0f ? 0.0f : x > 100.0f ? 100.0f : x;
        if (m_pSound[2])
            m_pSound[2]->Message(2, (unsigned int)&v, 0);
    }
    if (m_bEngineChange || m_nFrame != g_nSoundFrame) {
        m_bEngineChange = false;
        if (m_pSound[5]) m_pSound[5]->Message(1, mode == 5, 1);
        if (m_pSound[6]) m_pSound[6]->Message(1, mode == 6, 1);
        if (m_pSound[7]) m_pSound[7]->Message(1, mode == 7, 1);
        float level = 85.0f;
        if (env != 3)
            level = 100.0f;
        if (m_pSound[0]) m_pSound[0]->Message(2, (unsigned int)&level, 0);
        if (m_pSound[1]) m_pSound[1]->Message(2, (unsigned int)&level, 0);
        if (m_pSound[3]) m_pSound[3]->Message(2, (unsigned int)&level, 0);
    }
    if (!m_pInside) {
        if (m_nFrame != g_nSoundFrame)
            m_nFrame = g_nSoundFrame;
        return;
    }
    g_fWindSpeed = depth;           // (the global's name is ours; it carries the player's depth)
    SdPlaylist *in = m_pInterior;
    if (m_nFrame != g_nSoundFrame) {
        if (env != 3 && in)
            in->Enable(false);
        if (m_nFrame != g_nSoundFrame)
            m_nFrame = g_nSoundFrame;
    }
    if (in) {
        int i;
        for (i = 3; i >= 0; i--)
            if ((float)g_anSubDistances[i] < depth)
                break;
        if (i != m_nCrankLevel) {
            m_fCrankDelay = 0;
            m_nCrankLevel = i;
        }
        if (i < 0) {
            if (depth < (float)(g_anSubDistances[0] - 2))
                m_fCrankTimer = 1000.0f;
        } else {
            if (m_fCrankTimer > 500.0f)
                m_fCrankTimer = RandomRange(5.0f, 15.0f);
            m_fCrankTimer -= dt;
            if (m_fCrankDelay < 20.0f)
                m_fCrankDelay = dt * 0.1f + m_fCrankDelay;
            if (m_fCrankTimer <= 0.0f) {
                if (env == 3) {
                    float r = RandomRange(0.0f, 100.0f);
                    if (r < 25.0f && i > 0)
                        i--;
                    if (r > 75.0f && i < in->m_nFiles - 1)
                        i++;
                    in->Select(i);
                    in->Enable(true);
                }
                m_fCrankTimer = RandomRange(m_fCrankDelay + 14.0f, m_fCrankDelay + 24.0f);
            }
        }
    }
    if (m_fSirenTimer > 0.0f && (m_fSirenTimer -= dt) < 0.0f && m_pDiveSiren)
        m_pDiveSiren->Message(1, 0, 0);
}

template class TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>;
template <> TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdSubCtl, 798192250, sRenderController, CRuntimeProps>::rtClass{};
#endif

// Header-inline members and compiler-generated functions (bound by content):
// FUNCTION: SH3SOUND 0x10006a10
//   SdSubCtl::BeforeRender (folded by ICF with the other `return true` BeforeRenders)
// FUNCTION: SH3SOUND 0x10006a20
//   TRuntime<SdSubCtl>::IsKindOf
// FUNCTION: SH3SOUND 0x10006a50
//   TRuntime<SdSubCtl>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10006a60
//   TRuntime<SdSubCtl>::GetClassID
// FUNCTION: SH3SOUND 0x10006a70
//   SdSubCtl::IsKindOf
// FUNCTION: SH3SOUND 0x10006eb0
//   TRuntime<SdSubCtl>::Clone
// FUNCTION: SH3SOUND 0x10006ee0
//   TRuntime<SdSubCtl>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10006fa0
//   SdSubCtl scalar deleting destructor

// FindSoundSource (static, eax-passed object; declared in SdCommon.h): defined after its user Init, as
// in the original, whose SdSubCtl.obj has it after Message and Init/Action after ??_GSdSubCtl (Init is
// deferred behind a later-defined callee).  SdAmbient.cpp has the same copy; ICF keeps this one.
// FUNCTION: SH3SOUND 0x10006f20
static SoundSourceCtl *FindSoundSource(sObject *obj, char *ident)
{
    CSoundFinder finder(ident);
    CObjectSweep sweep(&finder, 0, 0x19);
    return (SoundSourceCtl *)obj->HierarchySweep(&sweep, 0, 1);
}
