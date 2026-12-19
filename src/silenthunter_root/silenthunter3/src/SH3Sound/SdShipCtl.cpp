// SdShipCtl.cpp - "ShipSound": engine, propeller, ship wake and sinking sounds of a ship, with a
// low-detail mix beyond LodDistance, and the hydrophone targets of the ship (SH3Sound.act).
#include <stdio.h>
#include "SdShipCtl.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixSinkingShipHydrophone, 1)

extern SMicrophone *g_pListener;    // SHSound.cpp
int g_nShipCount;
sRuntimeInstance *CreateController(char *name, sRuntimeInstance **list, void *target, bool reset, unsigned int id0, unsigned int id1);

template <> TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass();
// FUNCTION: SH3SOUND 0x10005540
template <> TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::RuntimeClass::RuntimeClass() { ExportClass("ShipSound", "Manages all sounds on a ship.", (RuntimeCategory)1000, new(__FILE__, __LINE__) CCopyProp("StdByMaxRpm", "float", "At standard RPM the sounds parameters are default", (void *)offsetof(SdShipCtl, m_fStdByMaxRpm), 4,
    new(__FILE__, __LINE__) CCopyProp("LodDistance", "float", "Distance where low sound detail is activated (engine units)", (void *)offsetof(SdShipCtl, m_fLodDistance), 4, NULL))); }
ENG_ASSERT_OFFSET(SdShipCtl, m_fStdByMaxRpm, 0x48);
ENG_ASSERT_OFFSET(SdShipCtl, m_fLodDistance, 0x50);

// FUNCTION: SH3SOUND 0x10005670
SdShipCtl::SdShipCtl(sRuntimeInstance **list, sObject *owner) : TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>(list, owner)
{
    for (int i = 0; i < 5; i++)
        m_pSound[i] = 0;
    m_fStdByMaxRpm = 0.5f; m_fPitch = 1.0f; m_fPropPitch = 1.0f; m_fVolume = 100.0f; m_fLodDistance = 30.0f;
    m_pEngine = 0; m_pHydro = 0; m_pHydroProp = 0; m_fMaxRpm = 0; m_fRpm = 0; m_bLowDetail = false; m_bSinking = false; m_nId = 0;
}

// FUNCTION: SH3SOUND 0x10005720
SdShipCtl::SdShipCtl(SdShipCtl &other) : TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>(other)
{
    for (int i = 0; i < 5; i++)
        m_pSound[i] = 0;
    m_pEngine = 0; m_pHydro = 0; m_pHydroProp = 0;
    m_fStdByMaxRpm = other.m_fStdByMaxRpm; m_fMaxRpm = other.m_fMaxRpm; m_fRpm = other.m_fRpm; m_fPitch = other.m_fPitch;
    m_fPropPitch = other.m_fPropPitch; m_fVolume = other.m_fVolume; m_fLodDistance = other.m_fLodDistance;
    m_bLowDetail = other.m_bLowDetail; m_bSinking = false; m_nId = 0;
}

// Debug display: the ship's rpm / reference rpm, pitches and volume at its screen position ("*": low detail)
// FUNCTION: SH3SOUND 0x100057b0
bool SdShipCtl::BeforeRender(sCamera *cam, Transform3D *, bool)
{
    sObject *obj = (sObject *)target;
    float local[3], screen[3];
    char text[0x100];
    VectorInverseTransform(local, cam->world, obj->world.t);
    if (cam->ProjectToViewport(screen, local)) {
        char *name = obj->name ? obj->name : "(null)";
        sprintf(text, "Ship%s: %s %.0f/%.0frpm\nPitch %.3f(h:%.3f)\nVolume %.3f", m_bLowDetail ? "*" : "", name,
                (double)m_fRpm, (double)(m_fMaxRpm / m_fStdByMaxRpm), (double)m_fPitch, (double)m_fPropPitch, (double)m_fVolume);
        cam->WriteText((int)screen[0], (int)screen[1], -1, text, -1, -1);
    }
    return true;
}

struct ShipSoundName { int index; char name[0x80]; };

// First update: creates the sinking sounds ("Ship.Sink", its 3D range set from the ship's size:
// min = 4 * geometry radius (+0x94), max = 10 * min, kept against the library by mask 0xFFFFFCFF;
// and "Ship.Sink_hyd" for the hydrophone), finds the ship's other sounds by identifier, and puts
// two "SonarTarget"s on the ship (engine and "hyd_propeller") for the player's hydrophone
// FUNCTION: SH3SOUND 0x10005890
void SdShipCtl::Init()
{
    m_nId = g_nShipCount++;
    sObject *obj = (sObject *)target;
    SoundSourceCtl *s = (SoundSourceCtl *)sRuntimeClass::Create("SoundSource", (sRuntimeInstance **)&obj->controllers, 0, 0);
    if (s) {
        if (obj)
            s->Assign(obj, 0, 0);
        s->Reset();
    }
    m_pSound[0] = s;
    if (s) {
        strcpy(s->SoundInfo::name, "Ship.Sink");
        strcpy(s->m_szIdentifier, "Sink");
        s->Action(-1.0f);
        if (obj->geometry) {
            float r = obj->geometry->radius;
            s->m_nFlags = 0xFFFFFCFF;
            r = r * 4.0f;
            s->minRadius = r;
            s->maxRadius = r * 10.0f;
        }
    }
    s = (SoundSourceCtl *)sRuntimeClass::Create("SoundSource", (sRuntimeInstance **)&obj->controllers, 0, 0);
    if (s) {
        if (obj)
            s->Assign(obj, 0, 0);
        s->Reset();
        strcpy(s->SoundInfo::name, "Ship.Sink_hyd");
        strcpy(s->m_szIdentifier, "Sink_hyd");
        s->Action(-1.0f);
    }
    ShipSoundName names[5] = { { 0, "Sink" }, { 1, "Engine" }, { 2, "Propeller" }, { 3, "Shipwake" }, { 4, "mix" } };
    ShipSoundName *n = names;
    for (int i = 5; i; i--, n++) {
        if (!m_pSound[n->index]) {
            m_pSound[n->index] = FindSound((sObject *)target, n->name);
            if (!m_pSound[n->index])
                Trace("SND: ERROR: Ship sound not found (%s/%s)", n->name, obj && obj->name ? obj->name : "-");
        }
    }
    m_pEngine = obj->HFindByID(0, 0x2DD99997, 3, 1);
    sController *c = (sController *)sRuntimeClass::Create("SonarTarget", (sRuntimeInstance **)&obj->controllers, 0, 0);
    if (c) {
        if (obj)
            c->Assign(obj, 0, 0);
        c->Reset();
    }
    m_pHydro = c;
    c = (sController *)sRuntimeClass::Create("SonarTarget", (sRuntimeInstance **)&obj->controllers, 0, 0);
    if (c) {
        if (obj)
            c->Assign(obj, 0, 0);
        c->Reset();
    }
    m_pHydroProp = c;
    if (c)
        strcpy(SdSonar(c)->m_szIdent, "hyd_propeller");
}

// Per frame:
//  * sinking (world y < -0.5): the sink loop starts, the other sounds stop for good; the
//    hydrophone target switches to "Sink_hyd", 60..100 % as y goes from -20 to -2;
//  * engine: rpm = |shaft speed| * 60 / 2pi; pitch 0.66 / 1.0 / 1.45 and volume 94 / 98 / 100 %
//    at 0 / ref / 2 ref rpm, ref = StdByMaxRpm * the engine's maximum (silent below 2 rpm);
//    propeller pitch 0.66 + 0.84 * (rpm - 12) / 36, clamped 0.66..1.5 (rpm / 10 for engines
//    whose ref is >= 100 rpm); the hydrophone targets get the same volume and pitches;
//  * level of detail: closer than LodDistance to the camera receiver, engine + propeller +
//    wake play; farther, only the single "mix" loop (switching re-runs the loop once).
// FUNCTION: SH3SOUND 0x10005c90
void SdShipCtl::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!obj)
        return;
    if (!m_bFlag) {
        Init();
        m_bFlag = true;
        return;
    }
    if (dt == 0.0f)
        return;
    if (!m_bSinking && obj->world.t[1] < -0.5f) {
        if (m_pSound[0])
            m_pSound[0]->Message(1, 1, 1);
        m_bSinking = true;
        if (m_pSound[1]) m_pSound[1]->Message(1, 0, 0);
        m_pSound[1] = 0;
        if (m_pSound[2]) m_pSound[2]->Message(1, 0, 0);
        m_pSound[2] = 0;
        if (m_pSound[3]) m_pSound[3]->Message(1, 0, 0);
        m_pSound[3] = 0;
        if (m_pSound[4]) m_pSound[4]->Message(1, 0, 0);
        m_pSound[4] = 0;
        if (m_pHydro) {
            sVirtual *h = SdSonar(m_pHydro)->Sound();     // GE-29: 0 once the sound is deleted (1.4b: m_pSound)
            if (h) {
                if (STAB_FIX(FixSinkingShipHydrophone))
                    h->Message(1, 0, 0);    // GE-07 (B, FixSinkingShipHydrophone): stop the loop before deleting it
                delete h;
                SdSonar(m_pHydro)->m_pSound = 0;
            }
            if (m_pHydro)
                delete m_pHydro;
            m_pHydro = (sController *)CreateController("SonarTarget", (sRuntimeInstance **)&obj->controllers, obj, true, 0, 0);
            if (m_pHydro)
                strcpy(SdSonar(m_pHydro)->m_szIdent, "Sink_hyd");
        }
        if (m_pHydroProp) {
            // GE-07 (B, FixSinkingShipHydrophone): the original tests the sound of the SonarTarget just created
            // for "Sink_hyd" (0 until its first Action), so the "hyd_propeller" sound is never deleted and, if it
            // was playing, loops on at its last volume until the wreck is removed.  The fix tests the propeller
            // target's own sound and stops it before deleting it.
            if (STAB_FIX(FixSinkingShipHydrophone) ? SdSonar(m_pHydroProp)->Sound() != 0     // GE-29: Sound()
                                                   : SdSonar(m_pHydro)->Sound() != 0) {
                sVirtual *h = SdSonar(m_pHydroProp)->Sound();
                if (h && STAB_FIX(FixSinkingShipHydrophone))
                    h->Message(1, 0, 0);
                if (h)
                    delete h;
                SdSonar(m_pHydroProp)->m_pSound = 0;
            }
            if (m_pHydroProp)
                delete m_pHydroProp;
            m_pHydroProp = 0;
        }
    }
    int env = g_nAmbientEnv;
    sRuntimeInstance *engine = m_pEngine;
    float *vol = &m_fVolume;
    m_fPitch = 1.0f;
    m_fPropPitch = 1.0f;
    *vol = 100.0f;
    if (engine) {
        if (SdShip(engine)->m_bStarted) {
            if (m_fMaxRpm == 0.0f)
                m_fMaxRpm = SdShip(engine)->m_Engine.m_fEngRpm * m_fStdByMaxRpm * 9.549297f;
            m_fRpm = SdShip(engine)->m_pRecs->m_fRate * 9.549297f;
            if (m_fRpm < 0.0f)
                m_fRpm = -m_fRpm;
            float top = m_fMaxRpm + m_fMaxRpm;
            m_fPitch = Map(0.66f, 1.0f, 1.45f, 0.0f, m_fMaxRpm, top, m_fRpm);
            *vol = m_fRpm > 2.0f ? Map(94.0f, 98.0f, 100.0f, 0.0f, m_fMaxRpm, top, m_fRpm) : 0.0f;
            float rpm = m_fMaxRpm < 100.0f ? m_fRpm : m_fRpm * 0.1f;
            float t = (rpm - 12.0f) * (1.0f / 36.0f);
            m_fPropPitch = Clamp(0.66f, 1.5f, t * 0.84f + 0.66f);
        } else
            *vol = 0.0f;
    }
    sController *h = m_pHydro;
    if (h && SdSonar(h)->Sound()) {     // GE-29: a deleted sound is not touched (1.4b: m_pSound)
        if (!m_bSinking) {
            SdSonar(h)->m_fVolume = *vol;
            SdSonar(m_pHydro)->m_pSound->SetPitch(m_fPitch);
        } else
        {
            float t = (obj->world.t[1] - -20.0f) * (1.0f / 18.0f);
            SdSonar(h)->m_fVolume = Clamp(60.0f, 100.0f, t * 40.0f + 60.0f);
        }
    }
    h = m_pHydroProp;
    if (h && SdSonar(h)->m_pSound) {
        SdSonar(h)->m_fVolume = *vol;
        SdSonar(m_pHydroProp)->m_pSound->SetPitch(m_fPropPitch);
    }
    if (env == 3)
        *vol = *vol * 0.99f;
    else if (env == 4)
        *vol = 0.0f;
    if (m_bSinking) {
        float v = 0.0f;
        if (env != 4)
            v = 100.0f;
        if (m_pSound[0])
            m_pSound[0]->Message(2, (uintptr_t)&v, 0);
    }
    bool changed = false;
    int again = 0;
    do {
        sObject *l = SdScene(m_pOwner)->m_loader->World();
        float d[3];
        float *p = l->world.t;
        d[0] = obj->world.t[0] - p[0];
        d[1] = obj->world.t[1] - p[1];
        d[2] = obj->world.t[2] - p[2];
        if (m_bLowDetail) {
            if (m_pSound[4]) m_pSound[4]->Message(3, (uintptr_t)&m_fPitch, 0);
            if (m_pSound[4]) m_pSound[4]->Message(2, (uintptr_t)vol, 0);
            if (!changed && g_pListener) {
                float x = d[0] - g_pListener->m_vPos[0], y = d[1] - g_pListener->m_vPos[1], z = d[2] - g_pListener->m_vPos[2];
                if (x * x + y * y + z * z < m_fLodDistance * m_fLodDistance) {
                    m_bLowDetail = false;
                    changed = true;
                    again = 1;
                }
            }
        } else {
            if (m_pSound[1]) m_pSound[1]->Message(3, (uintptr_t)&m_fPitch, 0);
            if (m_pSound[1]) m_pSound[1]->Message(2, (uintptr_t)vol, 0);
            if (m_pSound[2]) m_pSound[2]->Message(3, (uintptr_t)&m_fPropPitch, 0);
            if (m_pSound[2]) m_pSound[2]->Message(2, (uintptr_t)vol, 0);
            float w = (env == 2 ? 0.97f : 1.0f) * *vol;
            if (m_pSound[3]) m_pSound[3]->Message(2, (uintptr_t)&w, 0);
            if (!changed && g_pListener) {
                float x = d[0] - g_pListener->m_vPos[0], y = d[1] - g_pListener->m_vPos[1], z = d[2] - g_pListener->m_vPos[2];
                if (x * x + y * y + z * z >= m_fLodDistance * m_fLodDistance) {
                    m_bLowDetail = true;
                    changed = true;
                    again = 1;
                }
            }
        }
    } while (again--);
    if (changed) {
        if (m_pSound[1]) m_pSound[1]->Message(1, !m_bLowDetail, 1);
        if (m_pSound[2]) m_pSound[2]->Message(1, !m_bLowDetail, 1);
        if (m_pSound[3]) m_pSound[3]->Message(1, !m_bLowDetail, 1);
        if (m_pSound[4]) m_pSound[4]->Message(1, m_bLowDetail, 1);
    }
}

template class TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>;
template <> TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::rtClass;
#if _MSC_VER >= 1900    // C++: an explicit specialization of a static data member without an initializer only declares it
                        // (VC7.1 took the line(s) above as the definition): define it here, in the same place
template <> TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::RuntimeClass TRuntime<SdShipCtl, 804515736, sRenderController, CRuntimeProps>::rtClass{};
#endif

// Header-inline members and compiler-generated functions:
// FUNCTION: SH3SOUND 0x100055f0
//   TRuntime<SdShipCtl>::GetClassID
// FUNCTION: SH3SOUND 0x10005600
//   TRuntime<SdShipCtl>::IsKindOf
// FUNCTION: SH3SOUND 0x10005630
//   TRuntime<SdShipCtl>::GetRuntimeClass
// FUNCTION: SH3SOUND 0x10005640
//   SdShipCtl::IsKindOf
// FUNCTION: SH3SOUND 0x100056f0
//   SdShipCtl scalar deleting destructor
// FUNCTION: SH3SOUND 0x10005c20
//   TRuntime<SdShipCtl>::Clone
// FUNCTION: SH3SOUND 0x10005c50
//   TRuntime<SdShipCtl>::RuntimeClass::CreateInstance
