// SdAmbient.cpp - ambient sounds (SH3Sound.act).  SdAmbient     "AmbientSound": the ambient loops of the player (ocean skyline, underwater, interior, hydrophone, radio room, wind with random gusts, local rain) and the environment the other controllers read (g_nAmbientEnv, cross-faded). SdAmbientVol  "AmbientVolume": volume modifiers of an object's sounds by object/camera position (above/below water, interior, sonar).
#include <stdio.h>
#include "SdCommon.h"
#include "../Stability/Stability.h"


int   g_nAmbientEnv;                // 1 exterior above water, 2 exterior below water, 3 interior (or periscope), 4 hydrophone
int   g_nAmbientEnvOld;             // the environment being faded out
bool  g_bCameraAboveWater;          // camera type 2 (Cam_Type_Periscope of the camera's "Environment"): the name is a guess
bool  g_bCameraBelow;               // no camera type (0)
float g_fWindSpeed;                 // name is ours: SdSubCtl stores the submarine's depth value here (hydrophone and airplane volumes)
bool  g_bUseHydrophone;             // the player listens through the hydrophone (toggled by SHSound's messages)

#include "SdAmbient.h"         // AmbientSounds, SdAmbient
#include "../ModApi/ModFilterHooks.h"   // SH3F_AMBIENT_VOLUME (the mod API, step 2 WP6; nothing without it)
#include <float.h>

// The mod API's ambient level (SH3F_AMBIENT_VOLUME).  Per loop: the level the game last set and the level last sent
// (the game's, or a mod's result).  While the game's level stands and a mod has the filter (or a mod's level is still
// out), the filter is asked again at each update and a different result is sent; a pass-through sends nothing more.
// (Zero-initialised data only, and no call without a mod: the module's data addresses and 1.4b's calls stay.  Built
// without the API (VC7.1), none of it exists.)
#if defined(SH3MOD_DLL) || defined(SH3MOD_ENABLED)
#define SH3MOD_AMB(x) x
static bool  s_ambHave[8];                  // the game has set the loop's level
static float s_ambGame[8];
static float s_ambSent[8];
static bool  s_ambModded;                   // a mod's level was sent (sent back to the game's once the filter goes)
static void ModAmbientReset()
{
    for (int i = 0; i < 8; i++)
        s_ambHave[i] = false;
    s_ambModded = false;
}
static float ModAmbientVolume(SdAmbient *a, int sound, float volume)
{
    SH3CtxAmbientVolume ctx = { sizeof(ctx), sound, g_nAmbientEnv, a->m_bInterior ? 1 : 0,
                                sCamera::camlist ? sCamera::camlist->world.t[1] : 0.0f, g_fWindSpeed, sound > 0 && sound < 8 && a->m_Snd.m_pSound[sound] ? a->m_Snd.m_pSound[sound]->volume : 0.0f };
    float v = SH3MOD_FILTER_F32(SH3F_AMBIENT_VOLUME, &ctx, volume);
    return !_finite(v) ? volume : v < 0.0f ? 0.0f : v;
}
// At each update (no cross-fade running): the current place's loop again, with the level the game set.
static void ModAmbientRefresh(SdAmbient *a, int env)
{
    if (env <= 0 || env >= 8 || !s_ambHave[env])
        return;
    bool filtering = SH3MOD_FILTERING(SH3F_AMBIENT_VOLUME);
    float v = filtering ? ModAmbientVolume(a, env, s_ambGame[env]) : s_ambGame[env];
    if (!filtering)
        s_ambModded = false;
    if (v != s_ambSent[env]) {
        s_ambSent[env] = v;
        if (filtering)
            s_ambModded = true;
        SoundSourceCtl *s = a->m_Snd.m_pSound[env];
        if (s) s->Message(2, (uintptr_t)&v, 0);
    }
}
#else
#define SH3MOD_AMB(x)
#endif
// One "Sounds" entry of AmbientVolume: a sound (by identifier) and its volume factors (1 = unchanged)
struct AmbVolEntry
{
    char  m_szIdentifier[0x40];
    float m_ObjectAboveWater;
    float m_ObjectBelowWater;
    float m_CameraAboveWater;
    float m_CameraBelowWater;
    float m_CameraInterior;
    float m_CameraSonar;
};

class SdAmbientVol : public TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>
{
public:
    float         m_ObjectWaterLevel;   // +0x48  height of the object's "water line" (world y)
    AmbVolEntry  *m_pSounds;            // +0x4C
    int           m_nSounds;            // +0x50
    bool          m_bDirty;             // +0x54  volumes must be resent
    bool          m_bAbove;             // +0x55  object above m_ObjectWaterLevel
    SoundSourceCtl **m_ppSources;          // +0x58  the sounds found for the entries
    int           m_nFrame;             // +0x5C  g_nSoundFrame seen last (changes with the environment)

    SdAmbientVol(sRuntimeInstance **list, sObject *owner) : TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>(list, owner)
        { m_bAbove = true; m_bDirty = true; m_nSounds = 0; m_pSounds = 0; m_ObjectWaterLevel = 0; m_ppSources = 0; m_nFrame = 0; }
    SdAmbientVol(SdAmbientVol &other);
    virtual ~SdAmbientVol() { EngFree(m_pSounds); EngFree(m_ppSources); }
    virtual bool IsKindOf(unsigned int id) { return id == SOUNDCTL_CLASSID || TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::IsKindOf(id); }
    virtual void Action(float dt);
};

template <> inline TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass()
    { ExportClass("AmbientSound", "AmbientSound Action Controller.", (RuntimeCategory)1000, 0); }
template <> TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::RuntimeClass::RuntimeClass();
template class TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>;
template class TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>;
// FUNCTION: SH3SOUND 0x10001c60
void SoundPlay(SoundSourceCtl *s, bool play, bool loop)
{
    if (s) s->Message(1, play, loop);
}
// FUNCTION: SH3SOUND 0x10001c80
void SoundVolume(SoundSourceCtl *s, float volume)
{
    if (s) s->Message(2, (uintptr_t)&volume, 0);
}
// FUNCTION: SH3SOUND 0x10001ca0
void SoundPitch(SoundSourceCtl *s, float pitch)
{
    if (s) s->Message(3, (uintptr_t)&pitch, 0);
}
// sphere = {x, y, z, radius}
// FUNCTION: SH3SOUND 0x10001dd0
bool InSphere(float *p, float *sphere)
{
    float dx = sphere[0] - p[0], dy = sphere[1] - p[1], dz = sphere[2] - p[2], r = sphere[3];
    return dx * dx + dy * dy + dz * dz < r * r;
}
// Is pos inside the sphere of area's geometry (geometry +0x88, in the object's local frame)?
// FUNCTION: SH3SOUND 0x10001e20
bool InRainArea(float *pos, sObject *area)
{
    if (!area->geometry) return false;
    float local[3];
    VectorInverseTransform(local, area->world, *(float (*)[3])pos);
    return InSphere(local, area->geometry->center);   // center[3] and radius
}
// A new gust (wind 0..15): wait (17 - wind) * 0.5..3.5 s (m_fTime < 0), then 5 keys of 2..6 s each, levels about 0.8..1.15; pitch 0.7 + 0.3 * ((wind - 5) * 0.02 + 0..1)
// FUNCTION: SH3SOUND 0x10001ea0
void Gust::Init(float wind)
{
    m_Keys[0].dur = RandomRangeInl(3.0f, 5.0f);
    m_Keys[0].val = 0.8f;
    m_Keys[1].dur = RandomRangeInl(2.0f, 4.0f);
    m_Keys[1].val = RandomRangeInl(0.9f, 1.05f);
    m_Keys[2].dur = RandomRangeInl(3.0f, 6.0f);
    m_Keys[2].val = RandomRangeInl(0.85f, 0.95f);
    m_Keys[3].dur = RandomRangeInl(3.0f, 6.0f);
    m_Keys[3].val = RandomRangeInl(0.95f, 1.15f);
    m_Keys[4].dur = 0;
    m_Keys[4].val = 0.8f;
    m_nKeys = 5;
    float c = RandomRangeInl(0.0f, 1.5f);
    c = c < 0.0f ? 0.0f : (c > 1.0f ? 1.0f : c);
    m_fPitch = ((wind - 5.0f) * 0.02f + c) * 0.3f + 0.7f;
    m_fTime = -((17.0f - wind) * RandomRangeInl(0.5f, 3.5f));
    m_nKey = 0;
}
// The envelope level at m_fTime (linear between keys, clamped to 0.8..1); 0 while waiting or when over
// FUNCTION: SH3SOUND 0x100020a0
float Gust::Get()
{
    if (!(m_fTime > 999.0f) && !(m_fTime < 0.0f)) {
        if (m_nKey < m_nKeys - 1) {
            if (m_fTime >= m_Keys[m_nKey].dur)
                m_fTime -= m_Keys[m_nKey++].dur;
            if (m_nKey >= m_nKeys - 1)
                m_fTime = 1000.0f;
            else {
                float v = m_Keys[m_nKey].val;
                return Clamp(0.8f, 1.0f, (m_Keys[m_nKey + 1].val - v) * (m_fTime / m_Keys[m_nKey].dur) + v);
            }
        }
    }
    return 0.0f;
}

// FUNCTION: SH3SOUND 0x10002140
SdAmbient::SdAmbient(sRuntimeInstance **list, sObject *owner) : TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>(list, owner)
{
    m_bInterior = false;
    m_nFade = 0;
    g_nAmbientEnv = 0;
    g_nAmbientEnvOld = 0;
    g_bCameraAboveWater = false;
    g_bCameraBelow = false;
    g_fWindSpeed = 0;
    g_nSoundFrame = 1;
    m_pCamMode = 0;
    m_pSky = 0;
    g_fMusicVolume = 1.0f;
    SH3MOD_AMB(ModAmbientReset();)
}

// FUNCTION: SH3SOUND 0x10002210
SdAmbient::SdAmbient(SdAmbient &other) : TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>(other)
{
    m_bInterior = false;
    m_nFade = 0;
    g_nAmbientEnv = 0;
    g_nAmbientEnvOld = 0;
    g_bCameraAboveWater = false;
    g_bCameraBelow = false;
    g_fWindSpeed = 0;
    g_nSoundFrame = 1;
    m_pCamMode = 0;
    m_pSky = other.m_pSky;
    g_fMusicVolume = 1.0f;
    SH3MOD_AMB(ModAmbientReset();)
}
// Volume (percent) of an environment's loop; above water it grows with the wind: * (0.82 + 0.18 * (wind - 4) / 11), wind clamped 4..15
// FUNCTION: SH3SOUND 0x100022b0
void SdAmbient::SetVolume(int env, float volume)
{
    if (env == 1) {
        float v = SdScene(m_pOwner)->m_water.m_sea.m_windSpeed;
        if (v < 4.0f) v = 4.0f; else if (v > 15.0f) v = 15.0f;
        float t = (v - 4.0f) / 11.0f;
        volume = (t * 0.18f + 0.82f) * volume;
    }
    SoundSourceCtl *s = m_Snd.m_pSound[env];
    SH3MOD_AMB(if (env > 0 && env < 8) {            // (the mod API: the game's level, and what goes out)
        s_ambHave[env] = true;
        s_ambGame[env] = volume;
        if (SH3MOD_FILTERING(SH3F_AMBIENT_VOLUME))
            volume = ModAmbientVolume(this, env, volume);
        s_ambSent[env] = volume;
    })
    if (s) s->Message(2, (uintptr_t)&volume, 0);
}

struct AmbientName { char name[0x80]; };
// Per frame: creates the loops once; picks the environment from the camera type, crossfades the loops over 4 updates (g_afFade), drives the wind gust (only above water, wind > 5: volume (85 + 1.5 * (wind - 5)) * level) and the local rain (raining and the camera inside the player unit's sphere)
// FUNCTION: SH3SOUND 0x10002330
void SdAmbient::Action(float dt)
{
    if (!target) return;
    sObject *owner = m_pOwner;
    if (!owner || !owner->IsKindOf(0x775ABC28)) return;
    if (!m_pCamMode) m_pCamMode = sCamera::camlist->FindSubObjectByID(0, 0x2E3DDBB1, 0);
    if (!m_pSky) {
        sRefTarget *sky = sObject::globallist->FindByName("Sky");
        if (sky) m_pSky = (EnvSim *)sky->FindSubObjectByID(0, ENVSIM_CLASSID, 0);
    }
    if (!m_bFlag || dt == 0.0f) {
        AmbientName names[8] = { "", "Ambient.OceanSkyline", "Ambient.Underwater", "Ambient.Interior", "Ambient.Hydrophone",
                                 "Ambient.RadioRoom", "Ambient.Wind", "Ambient.RainLocal" };
        AmbientName *n = &names[1];
        SoundSourceCtl **s = &m_Snd.m_pSound[1];
        for (int i = 7; i; i--, s++, n++)
            *s = CreateSoundSource((sRuntimeInstance **)&((sObject *)target)->controllers, 0, 0, n->name, 0, 4, true, true);
        m_bFlag = true;
        return;
    }
    int mode = m_pCamMode ? m_pCamMode->Message(0xCE48E028, 0, 0) : 0;
    g_bCameraAboveWater = mode == 2;
    m_bInterior = mode != 3;
    g_bCameraBelow = mode == 0;
    if (m_nFade == 0) {
        int env;
        if (g_bUseHydrophone) env = 4;
        else if (m_bInterior) env = 3;
        else env = sCamera::camlist->world.t[1] >= 0.0f ? 1 : 2;
        g_nAmbientEnv = env;
        if (env != g_nAmbientEnvOld) {
            NextSoundFrame();
            m_nFade = 4;
            SetVolume(g_nAmbientEnv, g_afFade[4]);
            SetVolume(g_nAmbientEnvOld, g_afFade[5 - m_nFade]);
            if (m_Snd.m_pSound[g_nAmbientEnv]) m_Snd.m_pSound[g_nAmbientEnv]->Message(1, 1, 1);
        } else if (env == 4)
            SetVolume(4, 100.0f - Clamp(0.0f, 60.0f, g_fWindSpeed) * 0.1f);
    } else {
        SetVolume(g_nAmbientEnv, g_afFade[--m_nFade]);
        SetVolume(g_nAmbientEnvOld, g_afFade[5 - m_nFade]);
        if (m_nFade == 0) {
            if (m_Snd.m_pSound[g_nAmbientEnvOld]) m_Snd.m_pSound[g_nAmbientEnvOld]->Message(1, 0, 0);
            g_nAmbientEnvOld = g_nAmbientEnv;
        }
    }
    SH3MOD_AMB(if (m_nFade == 0 && (SH3MOD_FILTERING(SH3F_AMBIENT_VOLUME) || s_ambModded))
        ModAmbientRefresh(this, g_nAmbientEnv);)
    float wind = Clamp(0.0f, 15.0f, SdScene(owner)->m_water.m_sea.m_windSpeed);
    if (m_Gust.m_nKeys == 0) m_Gust.Init(wind);
    float g = m_Gust.Update(dt)->Get();
    if (g != 0.0f) {
        if (wind > 5.0f && !m_Gust.m_bActive) {
            SoundPlay(m_Snd.m_pSound[6], true, true);
            SoundPitch(m_Snd.m_pSound[6], m_Gust.m_fPitch);
            m_Gust.m_bActive = true;
        }
        if (m_Gust.m_bActive) {
            if (g_nAmbientEnv == 1) {
                float t = (wind - 5.0f) * 0.1f;
                g = (t * 15.0f + 85.0f) * g;
            }
            else g = 0;
            SH3MOD_AMB(if (SH3MOD_FILTERING(SH3F_AMBIENT_VOLUME))
                g = ModAmbientVolume(this, 6, g);)
            SoundVolume(m_Snd.m_pSound[6], g);
        }
    } else if (m_Gust.m_bActive) {
        SoundPlay(m_Snd.m_pSound[6], false, false);
        m_Gust.Init(wind);
        m_Gust.m_bActive = false;
    }
    bool rain = false;
    if (STAB_SEL(m_pSky && g_nAmbientEnv == 1 && m_pSky->m_mgr.m_nPrecipitation && SdScene(owner)->m_player, m_pSky && g_nAmbientEnv == 1 && m_pSky->m_mgr.m_nPrecipitation)) /* GE-13: no player unit */ rain =InRainArea(sCamera::camlist->world.t, SdScene(owner)->m_player);
    if (m_Snd.m_pSound[7]) m_Snd.m_pSound[7]->Message(1, rain, rain);
    sRefTarget::Action(dt);
}
// Debug display: the wind value and a plot of the gust envelope (20 s at 30 updates per second)
// FUNCTION: SH3SOUND 0x100029c0
bool SdAmbient::BeforeRender(sCamera *cam, Transform3D *, bool)
{
    sObject *owner = m_pOwner;
    if (owner && owner->IsKindOf(0x775ABC28)) {
        char text[0x100];
        sprintf(text, "Wind : %.2f, p=%.2f", SdScene(owner)->m_water.m_sea.m_windSpeed, m_Gust.m_fPitch);
        cam->WriteText(0x20, 0x1F4, -1, text, -1, -1);
        Gust g = m_Gust;
        g.m_nKey = 0;
        g.m_fTime = 0;
        cam->BeginLines(false);
        cam->MoveTo2D(128.0f, 512.0f, 0xFFFF80);
        cam->LineTo2D(728.0f, 512.0f, 0u);
        int i;
        for (i = 0; i <= 20; i++) {
            cam->MoveTo2D(i * 30.0f + 128.0f, 504.0f, 0u);
            cam->LineTo2D(i * 30.0f + 128.0f, 520.0f, 0u);
        }
        cam->MoveTo2D(128.0f, 512.0f, 0u);
        cam->LineTo2D(128.0f, 712.0f, 0u);
        for (i = 0; i <= 10; i++) {
            cam->MoveTo2D(120.0f, i * 20.0f + 512.0f, 0u);
            cam->LineTo2D(136.0f, i * 20.0f + 512.0f, 0u);
        }
        float y = g.m_fPitch * 200.0f + 512.0f;
        cam->MoveTo2D(128.0f, y, 0xFF00FFFF);
        cam->LineTo2D(728.0f, y, 0u);
        cam->EndLines();
        cam->BeginLines(true);
        cam->MoveTo2D(128.0f, g.m_Keys[0].val * 200.0f + 512.0f, 0xFF00FF);
        for (i = 1; i < 600; i++) {
            if (g.m_fTime < 999.0f)         // Gust::Update, inlined here (called out of line in Action)
                g.m_fTime += 0.033f;
            cam->LineTo2D(i + 128.0f, g.Get() * 200.0f + 512.0f, 0u);
        }
        cam->EndLines();
    }
    return true;
}
// "AmbientVolume" and its property tree
// FUNCTION: SH3SOUND 0x100017a0
template <> TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::RuntimeClass::RuntimeClass()
{
    ExportClass("AmbientVolume", "AmbientVolume Action Controller.", (RuntimeCategory)1000,
        new(__FILE__, __LINE__) CCopyProp("ObjectWaterLevel", "float", "Water level (object)", OFS(SdAmbientVol, m_ObjectWaterLevel), 4,
        new(__FILE__, __LINE__) CListProp("Sounds", "Sound objects list", OFS(SdAmbientVol, m_pSounds), OFS(SdAmbientVol, m_nSounds), sizeof(AmbVolEntry),
        new(__FILE__, __LINE__) CGroupProp("Sound", "Sound object.", 0,
        new(__FILE__, __LINE__) CStrProp("Identifier", "The identifier of the sound controller", 0, 0x40,
        new(__FILE__, __LINE__) CCopyProp("ObjectAboveWater", "float?=1", "Volume modifier", OFS(AmbVolEntry, m_ObjectAboveWater), 4,
        new(__FILE__, __LINE__) CCopyProp("ObjectBelowWater", "float?=1", "Volume modifier", OFS(AmbVolEntry, m_ObjectBelowWater), 4,
        new(__FILE__, __LINE__) CCopyProp("CameraAboveWater", "float?=1", "Volume modifier", OFS(AmbVolEntry, m_CameraAboveWater), 4,
        new(__FILE__, __LINE__) CCopyProp("CameraBelowWater", "float?=1", "Volume modifier", OFS(AmbVolEntry, m_CameraBelowWater), 4,
        new(__FILE__, __LINE__) CCopyProp("CameraInterior", "float?=1", "Volume modifier", OFS(AmbVolEntry, m_CameraInterior), 4,
        new(__FILE__, __LINE__) CCopyProp("CameraSonar", "float?=0", "Volume modifier", OFS(AmbVolEntry, m_CameraSonar), 4, NULL))))))), NULL), NULL)));
}

// FUNCTION: SH3SOUND 0x10002c60
SdAmbientVol::SdAmbientVol(SdAmbientVol &other) : TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>(other)
{
    m_nSounds = other.m_nSounds;
    m_pSounds = other.m_pSounds ? (AmbVolEntry *)EngAlloc(m_nSounds * sizeof(AmbVolEntry), __FILE__, __LINE__) : 0;
    if (m_pSounds)
        memcpy(m_pSounds, other.m_pSounds, m_nSounds * sizeof(AmbVolEntry));
    m_ObjectWaterLevel = other.m_ObjectWaterLevel;
    m_ppSources = 0;
    m_bAbove = true;
    m_bDirty = true;
    m_nFrame = 0;
}
// AmbientVolume per frame: when the environment or the object's side of its water line changed, every listed sound gets volume 100 * object factor (above/below water) * camera factor (environment)
// FUNCTION: SH3SOUND 0x10002e40
void SdAmbientVol::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bFlag) {
        if (sRuntimeClass::GetRuntimeClass("SoundSource") && m_pSounds && m_nSounds > 0) {
            m_ppSources = (SoundSourceCtl **)EngAlloc(m_nSounds * sizeof(SoundSourceCtl *), __FILE__, __LINE__);
            for (int i = 0; i < m_nSounds; i++) {
                char *id = m_pSounds[i].m_szIdentifier; m_ppSources[i] = FindSoundSource(obj, id); }
        }
        m_bFlag = true;
    }
    if (dt != 0.0f) {
        m_bDirty = m_bDirty || m_nFrame != g_nSoundFrame;
        if (m_nFrame != g_nSoundFrame)
            m_nFrame = g_nSoundFrame;
        if (m_bAbove != (obj->world.t[1] >= m_ObjectWaterLevel)) {
            m_bDirty = true;
            m_bAbove = !m_bAbove;
        }
        if (m_bDirty && m_ppSources && m_pSounds) {
            for (int i = 0; i < m_nSounds; i++) {
                if (m_ppSources[i]) {
                    AmbVolEntry *e = &m_pSounds[i];
                    if (g_nAmbientEnv == 4)
                        dt = e->m_CameraSonar;
                    else if (g_nAmbientEnv == 3)
                        dt = e->m_CameraInterior;
                    else if (g_nAmbientEnv == 2)
                        dt = e->m_CameraBelowWater;
                    else
                        dt = e->m_CameraAboveWater;
                    dt = ((m_bAbove ? e->m_ObjectAboveWater : e->m_ObjectBelowWater) * 100.0f) * dt;
                    m_ppSources[i]->Message(2, (uintptr_t)&dt, 0);
                }
            }
        }
        m_bDirty = false;
    }
}

template <> TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>::rtClass;
template <> TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::RuntimeClass TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdAmbient, 812080808, sRenderController, CRuntimeProps>::rtClass{};
template <> TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::RuntimeClass TRuntime<SdAmbientVol, 815441271, sController, CRuntimeProps>::rtClass{};
#endif
// FUNCTION: SH3SOUND 0x10001ac0
//   TRuntime<SdAmbient>::IsKindOf
// FUNCTION: SH3SOUND 0x10001b10
//   TRuntime<SdAmbientVol>::IsKindOf
// FUNCTION: SH3SOUND 0x10001be0
//   CObjectSweep::Message
// FUNCTION: SH3SOUND 0x10001cc0
//   CSoundFinder::Message
// FUNCTION: SH3SOUND 0x10001e70
//   SdAmbientVol::IsKindOf
// FUNCTION: SH3SOUND 0x100021e0
//   SdAmbient::IsKindOf
// FUNCTION: SH3SOUND 0x10002c20
//   SdAmbientVol scalar deleting destructor
// FUNCTION: SH3SOUND 0x10002cf0
//   TRuntime<SdAmbient>::Clone
// FUNCTION: SH3SOUND 0x10002d20
//   TRuntime<SdAmbient>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10002d60
//   TRuntime<SdAmbientVol>::Clone
// FUNCTION: SH3SOUND 0x10002d90
//   TRuntime<SdAmbientVol>::RuntimeClass::CreateInstance
// FUNCTION: SH3SOUND 0x10009e60
//   dynamic initializer ($E1)

// FindSoundSource (static, declared in SdCommon.h): SdAmbient's copy, defined after its user
// SdAmbientVol::Action; ICF folds it into SdSubCtl's.
static SoundSourceCtl *FindSoundSource(sObject *obj, char *ident)
{
    CSoundFinder finder(ident);
    CObjectSweep sweep(&finder, 0, 0x19);
    return (SoundSourceCtl *)obj->HierarchySweep(&sweep, 0, 1);
}
