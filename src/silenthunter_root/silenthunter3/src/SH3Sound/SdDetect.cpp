// SdDetect.cpp - "SonarSound": the active sonar ping heard from the ships that ping the player
// (SH3Sound.act).
#include "SdDetect.h"
#include "../Stability/Stability.h"
STAB_SWITCH(FixSonarPingRanking, 1)
#include "../ModApi/ModFilterHooks.h"   // SH3F_SONAR_PING (the mod API, 5D D1; nothing without it)
#if defined(SH3MOD_DLL)
class SdDetect;
static void ModPing(SdDetect *d);
#endif

sAutoList *g_pDetectList;           // every SdDetect (to let only one pinging ship be heard)

class SonarSoundClass : public CRuntimeProps
{
public:
    SonarSoundClass() { ExportClass("SonarSound", "SonarSound Render Controller.", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return SDDETECT_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t id1);
};
// FUNCTION: SH3SOUND 0x100035e0
sRuntimeInstance *SonarSoundClass::CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
{ return new(__FILE__, __LINE__) SdDetect(list, id0); }
SonarSoundClass g_SonarSoundClass;

// FUNCTION: SH3SOUND 0x10002ff0
unsigned int SdDetect::GetClassID() { return SDDETECT_CLASSID; }
// FUNCTION: SH3SOUND 0x10003000
bool SdDetect::IsKindOf(unsigned int id) { return id == SDDETECT_CLASSID || id == SOUNDCTL_CLASSID || sRenderController::IsKindOf(id); }
// FUNCTION: SH3SOUND 0x10003030
sRuntimeClass *SdDetect::GetRuntimeClass() { return &g_SonarSoundClass; }
// FUNCTION: SH3SOUND 0x10003040
void SdDetect::Recalc() { float t = m_fDist * 0.00134952762f; if (!m_bActive) t += 2.0f; m_fTimer = t + 1.0f; }
// FUNCTION: SH3SOUND 0x10003060
bool SdDetect::BeforeRender(sCamera *, Transform3D *, bool) { return true; }
// Recalc: next ping in dist * 0.0013495 + 1 s (+2 s when not m_bActive); 0.0013495 = 2 / 1482: the echo's round trip at the speed of sound in water, dist in metres


// FUNCTION: SH3SOUND 0x10003070
SdDetect::SdDetect(sRuntimeInstance **list, uintptr_t) : sRenderController(list)
{
    m_fTimer = 1000.0f; m_fDist = 0; m_bActive = false; m_fSpeed = 0; m_nCount = 0; m_pPing = 0; m_pSonar = 0; m_pPlatform = 0; m_bInit = false;
    m_pLink = new(__FILE__, __LINE__) CListLink(&g_pDetectList, this);
}

// FUNCTION: SH3SOUND 0x10003130
SdDetect::SdDetect(SdDetect &other) : sRenderController(other)
{
    m_fTimer = other.m_fTimer; m_fDist = other.m_fDist; m_bActive = other.m_bActive; m_fSpeed = other.m_fSpeed; m_nCount = other.m_nCount;
    m_pPing = 0; m_pSonar = 0; m_pPlatform = 0; m_bInit = false;
    m_pLink = new(__FILE__, __LINE__) CListLink(&g_pDetectList, this);
}

// First update: only a sonar of type 3 (sensor id 0x1BCC4223, +0xAC == 3; active sonar,
// apparently) on a platform (id 0x4DCAB593) keeps the controller; it moves to the platform
// parent's list at +0xA0 and creates its "Sonar.Ping" sound.  Then, while that sonar is the
// platform's current sensor and its target is the player's unit within the sensor range
// (sensor +0xB4), pings are heard in the interior and on the hydrophone -- only from the one
// most relevant pinging ship (m_nCount <= 1: active pingers first, then the nearest).
// FUNCTION: SH3SOUND 0x100031c0
void SdDetect::Action(float dt)
{
    if (!target)
        return;
    sObject *obj = (sObject *)target;
    if (!m_bInit) {
        m_pSonar = (obj_Sensor *)obj->HFindByID(0, SENSOR_CLASSID, 3, 0);
        if (m_pSonar && m_pSonar->m_nType == 3) {
            m_pPlatform = 0;
            for (; obj; obj = obj->parent) {
                m_pPlatform = (cmdr_AIShip *)obj->HFindByID(0, AISHIP_CLASSID, 3, 0);
                if (m_pPlatform)
                    break;
            }
            if (m_pPlatform) {
                Remove();
                Link((sAutoList **)&((sObject *)m_pPlatform->target)->renderControllers);
                SoundSourceCtl *ping = m_pPing = (SoundSourceCtl *)sRuntimeClass::Create("SoundSource", (sRuntimeInstance **)&controllers, 0, 0);
                if (ping) {
                    strcpy(ping->SoundInfo::name, "Sonar.Ping");
                    ping->category = 4;
                    ping->Assign(target, 0, 0);
                    ping->Reset();
                    ping->Action(-1.0f);
                    m_bInit = true;
                }
            }
        }
        if (!m_bInit) {
            Remove();
            DeleteMe();
            return;
        }
    }
    if (dt != 0.0f) {
        // GE-08 (B, FixSonarPingRanking): the original resets m_nCount only while the sonar is the platform's
        // current sensor, and the ranking below counts every other entry with its last values, also escorts
        // that stopped tracking the player long ago; two of them can push the current pinger out (m_nCount > 1).
        // The fix marks an entry as not tracking (-1) unless it reaches the ranking this frame, and ranks only
        // entries that are tracking (an entry later in the list has its value from the last frame).
        if (STAB_FIX(FixSonarPingRanking))
            m_nCount = -1;
        cmdr_AIShip *p = m_pPlatform;
        if (p->m_nTargetPoint) {
            if (m_pSonar == (p->m_pArmament ? p->m_pArmament->m_apSensors[3] : 0)) {
                m_nCount = -1;
                obj_Sensor *sonar = p->m_pArmament ? p->m_pArmament->m_apSensors[3] : 0;
                CAIPoint *tgt = (CAIPoint *)(intptr_t)p->m_nTargetPoint;   // X3: a pointer in Sim's field
                if (tgt->m_Link.m_pTarget && ((sObject *)tgt->m_Link.m_pTarget)->parent == p->m_pGame->m_player) {
                    m_fRange = sonar->m_fMaxRange;
                    m_fDist = tgt->m_fRange;
                    if (!(m_fDist > m_fRange)) {
                        m_fSpeed = tgt->m_afRate[3];
                        m_bActive = (tgt->m_nFlags >> 3) & 1;
                        if (m_bActive || m_fSpeed != 0.0f) {
                            m_nCount = 0;
                            for (sAutoList *l = g_pDetectList; l; l = l->next) {
                                SdDetect *o = (SdDetect *)((CListLink *)l)->m_pOwner;
                                if (o != this && (!STAB_FIX(FixSonarPingRanking) || (o->m_bInit && o->m_nCount >= 0))
                                    && (!m_bActive || o->m_bActive)
                                    && (m_bActive != o->m_bActive
                                        || ((!(m_fSpeed > 0.0f) || !(o->m_fSpeed <= 0.0f))
                                            && ((!(m_fSpeed > 0.0f) && !(o->m_fSpeed <= 0.0f)) || !(m_fDist < o->m_fDist)))))
                                    m_nCount++;
                            }
                            if (m_nCount <= 1) {
                                if (m_fTimer > 100.0f)
                                    Recalc();
                                m_fTimer -= dt;
                                if (m_fTimer <= 0.0f) {
#if defined(SH3MOD_DLL)
                                    if (SH3MOD_FILTERING(SH3F_SONAR_PING))
                                        ModPing(this);
                                    else
#endif
                                    {
                                    if (g_nAmbientEnv == 3 || g_nAmbientEnv == 4)
                                        Ping();
                                    Recalc();
                                    }
                                }
                                sRefTarget::Action(dt);
                                return;
                            }
                        }
                    }
                }
                m_fTimer = 1000.0f;
            }
        }
    }
}

#if defined(SH3MOD_DLL)
// SH3F_SONAR_PING (MOD_API_STEP5_WORKPLAN.md D1): the game's ping and its next interval, as Ping and Recalc work
// them out (the same random number, drawn only when the game plays the ping), then the mods' answer.
static void ModPing(SdDetect *d)
{
    SH3SonarPing p;
    p.play = g_nAmbientEnv == 3 || g_nAmbientEnv == 4;
    p.volume = 0.0f;
    if (p.play) {
        float ratio = d->m_fDist / d->m_fRange;
        float v = d->m_bActive ? 1.0f : RandomRangeInl(0.88f, 0.94f);
        v = (100.0f - ratio * 21.0f) * v;
        if (g_nAmbientEnv == 4 && (v += 3.0f) > 100.0f)
            v = 100.0f;
        p.volume = v;
    }
    float t = d->m_fDist * 0.00134952762f;
    if (!d->m_bActive)
        t += 2.0f;
    p.interval = t + 1.0f;
    float gameVolume = p.volume, gameInterval = p.interval;
    sh3i32 gamePlay = p.play;
    SH3CtxSonarPing ctx = { sizeof(ctx), SH3MOD_UNIT_HANDLE(d->m_pPlatform->m_pRecord), d->m_fDist, d->m_fRange,
                            d->m_bActive ? 1 : 0, g_nAmbientEnv };
    SH3MOD_FILTER_VALUE(SH3F_SONAR_PING, &ctx, &p, sizeof(p));
    if (!(p.volume - p.volume == 0.0f))
        p.volume = gameVolume;
    else if (p.volume < 0.0f)
        p.volume = 0.0f;
    else if (p.volume > 100.0f)
        p.volume = 100.0f;
    if (!(p.interval - p.interval == 0.0f) || p.interval < 0.1f)
        p.interval = gameInterval;
    if (gamePlay && p.play) {
        d->m_pPing->SetVolume(p.volume);
        d->m_pPing->Play(0, 0);
        d->m_pPing->Action(0.001f);
        d->m_pPing->Play(1, 0);
        d->m_pPing->Action(0.001f);
    }
    d->m_fTimer = p.interval;
}
#endif

// One ping: volume (100 - 21 * dist / range) % (times 0.88..0.94 at random when not m_bActive),
// +3 on the hydrophone (max 100)
// FUNCTION: SH3SOUND 0x100034b0
void SdDetect::Ping()
{
    float ratio = m_fDist / m_fRange;
    float v = m_bActive ? 1.0f : RandomRangeInl(0.88f, 0.94f);
    v = (100.0f - ratio * 21.0f) * v;
    if (g_nAmbientEnv == 4 && (v += 3.0f) > 100.0f)
        v = 100.0f;
    m_pPing->SetVolume(v);
    m_pPing->Play(0, 0);
    m_pPing->Action(0.001f);
    m_pPing->Play(1, 0);
    m_pPing->Action(0.001f);
}

// FUNCTION: SH3SOUND 0x100030f0
//   SdDetect scalar deleting destructor
// FUNCTION: SH3SOUND 0x100035b0
//   SdDetect::Clone
