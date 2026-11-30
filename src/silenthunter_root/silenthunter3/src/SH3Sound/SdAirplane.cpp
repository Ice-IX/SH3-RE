unsigned int IcfFitSdAirplane() { return 2000; }  // FITTED: dead 6-byte ICF node (re/docs/sh3sound.md "ss4 pass").  // SdAirplane.cpp - the airplane sound controller (SH3Sound.act, __FILE__ .\SdAirplane.cpp;
// CreateInstance's EngAlloc is on line 17).  "AirplaneSound": engine/damaged engine/siren sounds
// of an airplane, pitch and volume from the engine RPM and speed.
#include "SdAirplane.h"
#include "../Utils/Utils.h"
#include "../Stability/Stability.h"
class AirplaneSoundClass : public CRuntimeProps
{
public:
    AirplaneSoundClass() { ExportClass("AirplaneSound", "AirplaneSound Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return SDAIRPLANE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1);
};

// FUNCTION: SH3SOUND 0x10001160
sRuntimeInstance *AirplaneSoundClass::CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
{ return new(__FILE__, __LINE__) SdAirplane(list, id0); }
AirplaneSoundClass g_AirplaneSoundClass;

// FUNCTION: SH3SOUND 0x10001000
SdAirplane::SdAirplane(sRuntimeInstance **list, unsigned int) : sRenderController(list)
{
    for (int i = 0; i < 3; i++) m_pSound[i] = 0; m_pEngine = 0; m_fMaxRpm = 0; m_fRpm = 0;   // a loop, as in SdShipCtl (ss5: vptr store first)
    m_nState = 0; m_pDamage = 0; m_bInit = false; m_fSirenTime = 0;
    m_fRpmScale = 0.5f; m_fPitch = 1.0f; m_fVolume = 100.0f;
}

// FUNCTION: SH3SOUND 0x10001090
SdAirplane::SdAirplane(SdAirplane &other) : sRenderController(other)
{
    for (int i = 0; i < 3; i++) m_pSound[i] = 0; m_pEngine = 0; m_pDamage = 0;
    m_nState = other.m_nState; m_fRpmScale = other.m_fRpmScale; m_fMaxRpm = other.m_fMaxRpm;
    m_fRpm = other.m_fRpm; m_fPitch = other.m_fPitch; m_fVolume = other.m_fVolume;
    m_fSirenTime = other.m_fSirenTime; m_bInit = false;   // ss5: loop + this order give the vptr store first
}

// FUNCTION: SH3SOUND 0x100010f0
sRuntimeClass *SdAirplane::GetRuntimeClass() { return &g_AirplaneSoundClass; }

// FUNCTION: SH3SOUND 0x10001100
float Clamp(float lo, float hi, float v)
{
    if (STAB_SEL(!(v >= lo), v < lo))     // GE-12: NaN gives lo
        return lo;
    if (v > hi)
        return hi;
    return v;
}

// Piecewise linear: y0 at x0, y1 at x1, y2 at x2 (two segments), clamped to y0..y2
// FUNCTION: SH3SOUND 0x100011c0
float Map(float y0, float y1, float y2, float x0, float x1, float x2, float x)
{
    float y;     // (GE-12: a zero maximum rpm gives +-inf, clamped as the original; only a NaN (0 / 0, inf * 0) is caught, by Clamp)
    if (x < x1)
        y = (x - x0) / (x1 - x0) * (y1 - y0) + y0;
    else
        y = (x - x1) / (x2 - x1) * (y2 - y1) + y1;
    return Clamp(y0, y2, y);
}

// 0x177C9549: sound the siren for 10 seconds (the sender is outside this plugin)
// FUNCTION: SH3SOUND 0x10001240
int SdAirplane::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != 0x177C9549)
        return sRenderController::Message(msg, p1, p2);
    m_fSirenTime = 10.0f;
    if (m_pSound[2])
        m_pSound[2]->Message(1, 1, 1);
    return 0;
}

struct SoundName { int index; char name[0x80]; };

// FUNCTION: SH3SOUND 0x10001280
void SdAirplane::Init()
{
    SoundName names[3] = { { 0, "Engine" }, { 1, "EngineDmg" }, { 2, "Siren" } };
    sObject *obj = (sObject *)target;
    SoundName *n = names;
    for (int i = 3; i; i--, n++) {
        if (!m_pSound[n->index]) {
            m_pSound[n->index] = FindSound(obj, n->name);
            if (!m_pSound[n->index] && (char)n->index != 2)    // approximation: the original copies the index (mov eax, edx; cmp eax, 2)
                Trace("SND: ERROR: Airplane sound not found (%s)", n->name);
        }
    }
    m_pEngine = obj->HFindByID(0, 0x2DD99997, 3, 1);
    m_pDamage = (sController *)obj->FindSubObjectByID(0, 0x393F8A7E, 2);
}

// Per frame: engine pitch 0.66 / 1.0 / 1.3 and volume 94 / 98 / 100 % at 0 / max / 2 max rpm
// (Map; rpm = angular speed * 60 / 2pi, silent below 2 rpm or with the engine off); after the
// damage controller ran, the damaged-engine loop replaces the engine; below the water surface
// everything stops.  Heard from the interior, the volume falls with the player's depth:
// * (15 - depth clamped 5..15) * 0.088; nothing under water outside or on the hydrophone.
// FUNCTION: SH3SOUND 0x100013e0
void SdAirplane::Action(float dt)
{
    if (!m_bInit) {
        Init();
        m_bInit = true;
        return;
    }
    if (dt != 0.0f) {
        int env = g_nAmbientEnv;
        sObject *obj = (sObject *)target;
        m_fPitch = 1.0f;
        m_fVolume = 100.0f;
        if (m_pEngine && m_nState < 2) {
            if (FLD(bool, m_pEngine, 0x40)) {
                if (m_fMaxRpm == 0.0f)
                    m_fMaxRpm = FLD(float, m_pEngine, 0x314) * m_fRpmScale * 9.549297f;
                m_fRpm = FLD(float, FLD(char *, m_pEngine, 0x320), 0xC) * 9.549297f;
                if (m_fRpm < 0.0f)
                    m_fRpm = -m_fRpm;
                float top = m_fMaxRpm + m_fMaxRpm;
                m_fPitch = Map(0.66f, 1.0f, 1.3f, 0.0f, m_fMaxRpm, top, m_fRpm);
                m_fVolume = m_fRpm > 2.0f ? Map(94.0f, 98.0f, 100.0f, 0.0f, m_fMaxRpm, top, m_fRpm) : 0.0f;
            } else
                m_fVolume = 0;
        }
        if (m_pDamage && m_nState < 3) {
            if (m_nState == 0 && m_pDamage->running)
                m_nState = 1;
            if (m_nState == 1 && !m_pDamage->running) {
                if (m_pSound[0])
                    m_pSound[0]->Message(1, 0, 0);
                if (m_pSound[1])
                    m_pSound[1]->Message(1, 1, 1);
                m_nState = 2;
            }
            if (m_nState == 2 && obj->world.t[1] < 0.0f) {
                if (m_pSound[0])
                    m_pSound[0]->Message(1, 0, 0);
                if (m_pSound[1])
                    m_pSound[1]->Message(1, 0, 0);
                if (m_pSound[2])
                    m_pSound[2]->Message(1, 0, 0);
                m_nState = 3;
            }
            if (m_nState < 3 && m_fSirenTime > 0.0f) {
                m_fSirenTime -= dt;
                if (m_fSirenTime < 0.0f) {
                    if (m_pSound[2])
                        m_pSound[2]->Message(1, 0, 0);
                    m_fSirenTime = 0;
                }
            }
        }
        if (env == 3)
            m_fVolume = (15.0f - Clamp(5.0f, 15.0f, g_fWindSpeed)) * 0.088f * m_fVolume;
        else if (env == 2 || env == 4)
            m_fVolume = 0;
        int i = m_nState >= 2;
        if (SoundSource *s = m_pSound[i])
            s->Message(3, (unsigned int)&m_fPitch, 0);
        if (SoundSource *s = m_pSound[i])
            s->Message(2, (unsigned int)&m_fVolume, 0);
        if (m_pSound[2])
            m_pSound[2]->Message(2, (unsigned int)&m_fVolume, 0);
    }
}
// FUNCTION: SH3SOUND 0x10001060
//   SdAirplane::IsKindOf
// FUNCTION: SH3SOUND 0x10001130
//   SdAirplane::Clone
