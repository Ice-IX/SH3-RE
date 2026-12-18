// CPHsieSensors.cpp -- H.sie V16B1 sensors / weapons / dive features (work package WP5,
// docs/community-patches/PLAN.md section 2; docs/community-patches/WP5.md): the dispatcher entries of
// hsie.diesel_damage, hsie.hydrophone_fix, hsie.crashdive_blues, hsie.fog_warning, hsie.periscopes and
// hsie.snorkelling, the exe parts of hsie.night_vision and hsie.periscope_vibration, and the hooks of
// WP5's host files (CPHsieSensors.h): wo/wp_range_inaccuracy, radar_fix, hydrophone_fix, war_news,
// torpedo_failure, pistol_switch_all_tubes.  The reload features are in CPHsieReload.cpp.
//
// Credit: H.sie (V16B1 hardcode fixes, with the people he credits; night vision with Makman94 and Rubini).
// Re-implemented from the documented logic (docs/community-patches/INVENTORY.md "H.sie A", "H.sie C", DLL);
// no patch code is copied.  The pure parts are in CPHsieSensorsCalc.cpp.
#ifdef CP_ENABLED
#include <string.h>
#include "../Menu/Gui/GuiDials.h"
#include "CommunityPatches.h"
#include "CPShared.h"
#include "CPHooks.h"
#include "CPHsieCore.h"
#include "CPHsieSensors.h"
#include "../Utils/TimeComprManager.h"   // CTimeComprManager (core::TimeCompr)

// ---- game data the features read (declared as the game's own headers do) ----
extern bool g_bDieselsInUse;                       // 0x547080 (SH3/Pages/PageBarracks.cpp): the diesel-room watch layout (surface, diesels in use)
extern float g_sunDirection[3];             // 0x541cec (game/Terrain.cpp); [1] = the sun's height
#include "../Mission/MisContacts.h"        // sUnitContact
extern sUnitContact* g_pOwnContact;         // 0x554698 (Mission/MisContacts.cpp)
#include "../Mission/SubTargeting.h"      // g_pSubWeapon 0x5546c4
#include "../Sim/Submarine.h"             // unit_Submarine (m_pParts: the periscopes)
#include "../Sim/Extensible.h"
#include "../Sim/SubTorpedoSys.h"
#include "../Sim/Torpedo.h"
#include "../Mission/MisSelection.h"   // CMisSelection::m_pView

namespace
{
// Views at the offsets the patch uses (named in INVENTORY "H.sie C" conventions; our headers that declare
// these objects need include paths of other projects).
inline unit_Submarine* Sub()                // the player boat (g_pGuiDials->m_sub)
{
    return cp::core::PlayerSub();
}
inline float OwnSpeedKnots()                // the own contact's last reported speed (knots)
{
    return g_pOwnContact ? g_pOwnContact->m_samples[0].m_fSpeed : 0.0f;
}
inline CTDC* TDC()
{
    return g_pSubWeapon ? g_pSubWeapon->m_pTDC : 0;
}
inline unit_Submarine* SelectedSub()        // the boat the periscopes belong to
{
    if (!g_pSubWeapon)
        return 0;
    CMisSelection* sel = g_pSubWeapon->m_pSelection;
    return sel ? sel->m_pView : 0;
}
// the pistol bit of tube `tube`'s torpedo (cave 0x634149): 0 when any object is missing
int TorpedoPistol(int tube)
{
    CTDC* tdc = TDC();
    wpn_SubTorpedoSys* ts = tdc ? tdc->m_pTubes : 0;
    if (!ts || tube < 0 || tube >= ts->m_nTubes)            // (AimTorpedo's own `index < count`; the patch reads past it)
        return 0;
    STorpTube* tubes = ts->m_pTubes;
    amun_Torpedo* torp = tubes ? (amun_Torpedo*)tubes[tube].m_pTorpedo : 0;
    STorpSteer* steer = torp ? torp->m_pSteer : 0;          // the pistol
    return steer ? (steer->m_bMagnetic & 1) : 0;
}
// hsie.pistol_switch_all_tubes (cave 0x633fcc): the pistol of every selected tube (0..5: the patch assumes
// six) of `tdc`: impact 0 / magnetic 1
void PistolAllSelectedTubesOf(CTDC* tdc, int v)
{
    if (!tdc)
        return;
    wpn_SubTorpedoSys* ts = tdc->m_pTubes;
    unsigned mask = tdc->m_nSelected;
    if (!ts)
        return;
    STorpTube* tubes = ts->m_pTubes;
    int n = ts->m_nTubes;
    for (int t = 0; t <= 5 && t < n; t++) {
        if (!(mask & (1u << t)) || !tubes)
            continue;
        amun_Torpedo* torp = (amun_Torpedo*)tubes[t].m_pTorpedo;
        if (!torp)
            continue;
        STorpSteer* steer = torp->m_pSteer;             // the pistol
        if (steer)
            steer->m_bMagnetic = v == 1;
    }
}
inline unsigned Bits(float f)
{
    unsigned u;
    memcpy(&u, &f, sizeof(u));
    return u;
}
}

namespace cp
{
namespace hooks
{

// ============================================================ per-second dispatcher entries (CPHooks.h)

// H.sie V16B1: hsie.diesel_damage (dispatcher 0x635073)
void HsieDieselDamage()
{
    const CommunityPatchOptions::Hsie& o = g_cp.hsie;
    if (!o.dieselDamageFix)
        return;
    CommunityPatchState::Hsie& s = g_cps.hsie;
    CTimeComprManager* tc = core::TimeCompr();
    if (g_bDieselsInUse) {
        if (Bits(s.curTel) == 0x3f800000u && Bits(s.prevTel) != 0x3f800000u)
            core::Report(0, 4894, 0.0f);                    // LI: flank acknowledged
        unit_Submarine* sub = Sub();
        float** e = sub ? (float**)sub->m_Engine.m_pPropDamage : 0;     // the engine's per-propeller damage values (the two diesels)
        if (Bits(tc->m_fCompr) == Bits(s.lastTC) && !(g_pGuiDials->m_values[2] + g_pGuiDials->m_values[3] < 0.0f)
            && e && e[0] && e[1]) {
            hsie::DieselParams p;
            p.pdso = o.dieselPdso;
            p.threshold = o.dieselPThreshold;
            for (int k = 0; k < 3; k++) {
                p.factor[k] = o.dieselFactor[k];
                p.exponent[k] = o.dieselExponent[k];
            }
            int damaged, destroyed;
            hsie::DieselCountOf(*e[0], *e[1], &damaged, &destroyed);
            double prob = hsie::DieselProbabilityOf(s.curTel, damaged, p);
            if (prob > p.threshold) {
                prob = hsie::DieselPerRealSecondOf(prob, tc->m_fCompr);
                if (core::RandomFloat(0.0f, 1.0f) < prob && destroyed < 2) {
                    bool coin = hsie::DieselTieOf(*e[0], *e[1], destroyed) && core::RandomChance(0.5f);
                    float* hit = e[hsie::DieselEngineOf(*e[0], *e[1], destroyed, coin)];
                    float add = damaged == 0 ? core::RandomFloat(0.01f, 0.59f) : core::RandomFloat(0.3f, 1.0f);
                    *hit = hsie::DieselDamageOf(*hit, add);
                    tc->m_fCompr = 1.0f;                       // the patch writes the manager's field directly
                    if (Bits(*hit) != 0x3f800000u)
                        core::Report(0, 4893, 0.0f);        // LI: cut the power or risk a breakdown
                }
            }
        }
    }
    s.lastTC = tc->m_fCompr;
}

// H.sie V16B1: hsie.hydrophone_fix, the deafness state (dispatcher 0x635212)
void HsieHydrophone()
{
    if (!g_cp.hsie.hydrophoneFix)
        return;
    hsie::HydrophoneStepOf(core::Depth(), core::BoatClass(), g_bDieselsInUse, g_cps.hsie.curTel, &g_cps.hsie.hydCount,
                           &g_cps.hsie.hydDeaf);
}

// H.sie V16B1: hsie.crashdive_blues (dispatcher 0x6355e5): when the dive tank's blowing flag (+0x440, H.sie's
// "crash dive") goes off, the tank's level (+0x438) is set back to 0.5
void HsieCrashDiveBlues()
{
    if (!g_cp.hsie.crashDiveBluesFix)
        return;
    unit_Submarine* sub = Sub();
    if (!sub)
        return;
    unsigned char now = sub->m_DiveTank.m_bBlowing;
    if (hsie::CrashDiveEndOf(now, g_cps.hsie.crashDivePrev))
        sub->m_DiveTank.m_fLevel = 0.5f;
    g_cps.hsie.crashDivePrev = now;
}

// H.sie V16B1: hsie.fog_warning (dispatcher 0x63561c).  The fog code comes from the weather snapshot.
void HsieFogWarning()
{
    if (!g_cp.hsie.fogWarning)
        return;
    // the mission fog is CP_SHARED.missionFog because our SH3Sim reads it too (wolfpack sensor)
    int fog = CP_SHARED.missionFog;
    int msg = hsie::FogWarningOf(fog, g_cps.hsie.fogPrev, core::Depth(), core::BoatClass());
    if (msg) {
        core::Report(5, msg, 0.0f);                         // 4818 fog sighted / 4814 fog has cleared
        CTimeComprManager* tc = core::TimeCompr();
        float capped;
        if (hsie::TCCapOf(tc->m_fCompr, g_cp.hsie.fogWarningMaxTC, &capped))
            tc->m_fCompr = capped;
    }
    g_cps.hsie.fogPrev = fog;
}

// H.sie V16B1: hsie.periscopes (dispatcher 0x635696): the vibration flag and lowering both periscopes
void HsiePeriscopes()
{
    const CommunityPatchOptions::Hsie& o = g_cp.hsie;
    if (!o.periscopesFix)
        return;
    bool vibration, lower;
    hsie::PeriscopesOf(core::Depth(), core::BoatClass(), OwnSpeedKnots(), o.periscopeBlurKnots, o.periscopeLowerKnots,
                       &vibration, &lower);
    // the vibration flag is CP_SHARED.periscopeVibration (H.sie: 0x63e138) because our CameraBehavior reads it
    CP_SHARED.periscopeVibration = vibration ? 1 : 0;
    if (!lower)
        return;
    unit_Submarine* sub = SelectedSub();
    if (!sub)
        return;
    obj_Extensible* attack = sub->m_pParts[0];              // the attack periscope; the patch does not test it
    obj_Extensible* observation = sub->m_pParts[1];
    if (attack)
        attack->m_fWanted = 0.0f;                               // the periscope's wanted height: lowered
    if (observation)
        observation->m_fWanted = 0.0f;
}

// H.sie V16B1: hsie.snorkelling (dispatcher 0x63572c): after the delay the telegraph is capped by the wind
void HsieSnorkelling()
{
    const CommunityPatchOptions::Hsie& o = g_cp.hsie;
    if (!o.snorkellingFix)
        return;
    if (hsie::SnorkelStepOf(g_bDieselsInUse, core::Depth(), &g_cps.hsie.snorkelCount, (unsigned)o.snorkelDelaySeconds))
        core::CapTelegraph(hsie::SnorkelCapOf(g_cps.hsie.windSpeed, o.snorkelSlowWind, o.snorkelStopWind));
}

// ============================================================ scene hooks (CPHooks.h)

// H.sie V16B1: hsie.night_vision (EnvSim FogTable::GetRange cave in the patch): the factor of the fog far
// value by the sun's height.  With NightVisionInExe=0 our EnvSim applies it (CPPluginOptions::nightVisionFix),
// so the exe must not apply it a second time.
float NightFogFactor()
{
    const CommunityPatchOptions::Hsie& o = g_cp.hsie;
    if (!o.nightVisionFix || !o.nightVisionInExe)
        return 1.0f;
    return core::NightFactorOf(g_sunDirection[1], o.nightVisionFactor, 0.0f, -0.2588f);
}

// H.sie V16B1: hsie.periscope_vibration, exe form of the CameraBehavior part (the drops effect while the flag
// is set; WP3's ScenePostEffect draws it above the water).  Our CameraBehavior shows it as well (the same
// effect).
bool PeriscopeVibrationActive()
{
    // the flag lives in CP_SHARED because our CameraBehavior reads it
    return g_cp.hsie.periscopesFix && CP_SHARED.periscopeVibration == 1;
}

// All WP5 state is in g_cps.hsie and CP_SHARED, which SceneLoad has zeroed already.
void SensorsOnSceneLoad()
{
}

// ============================================================ hooks in WP5's host files (CPHsieSensors.h)

// H.sie V16B1: hsie.wp_range_inaccuracy (CTDC::Observe, cave 0x6331ca)
float TdcObservedRange(float range)
{
    return g_cp.hsie.wpRangeInaccuracy ? (float)core::RangeRoundOf(range) : range;
}

// H.sie V16B1: hsie.wo_range_inaccuracy (MisCmd::ReportContact, cave 0x6331a2)
x87float WatchOfficerRange(float hundreds, bool inKm)   // (x86 returns the product unrounded; ReportContact prints it as a double: X87Float.h)
{
    if (!g_cp.hsie.woRangeInaccuracy)
        return inKm ? (x87float)hundreds * 0.1f : (x87float)hundreds * 100.0f;
    return hsie::WatchOfficerRangeOf(hundreds, inKm, g_cp.hsie.fixWOKmRounding);
}

// H.sie V16B1: hsie.radar_fix (CRadarStation::Aim, cave 0x6332aa): the first Aim of a scene finds the
// station switched off.  (The patch stores a dword 0 at the flag, which also clears the three bytes behind
// it; only the flag is cleared here.)
bool RadarStationManned(bool* manned)
{
    if (g_cp.hsie.radarFix && g_cps.hsie.radarInitDone != 1) {
        *manned = false;
        g_cps.hsie.radarInitDone = 1;
    }
    return *manned;
}

// H.sie V16B1: hsie.radar_fix, the off path (cave 0x63326b): kept while the boat is shallower than the class
// depth (the turret is still deactivated by vanilla's SetActive(0))
bool RadarStationOff(bool manned)
{
    if (!g_cp.hsie.radarFix)
        return false;
    return hsie::RadarClearMannedOf(core::Depth(), core::BoatClass()) ? false : manned;
}

// H.sie V16B1: hsie.hydrophone_fix (CSpeedTask::Update, cave 0x633575): the follow orders are cancelled
int HydrophoneFollowOrder(int order)
{
    return g_cp.hsie.hydrophoneFix && g_cps.hsie.hydDeaf == 1 ? 0 : order;
}

// H.sie V16B1: hsie.hydrophone_fix (CSonarStation::IsHydrophoneOn, cave 0x633529; recorded on every call)
void HydrophoneStation(int sensor)
{
    g_cps.hsie.hydSensorId = sensor;
}

// H.sie V16B1: hsie.hydrophone_fix (CSensorsCtl::UpdateSensorStates, cave 0x63353d)
bool HydrophoneSensorActive(int i)
{
    return !(g_cp.hsie.hydrophoneFix && i == g_cps.hsie.hydSensorId && g_cps.hsie.hydDeaf != 0);
}

// H.sie V16B1: hsie.night_vision in the visual sensors' fog term (CSensorsCtl::Action's g_fSensorMoon)
float SensorNightFog(float fogEnd)
{
    float f = NightFogFactor();
    return f == 1.0f ? fogEnd : fogEnd * f;
}

// H.sie V16B1: hsie.war_news (CRadioMessageList::Update, cave 0x63324d)
bool WarNewsKeepTC()
{
    return g_cp.hsie.warNewsNoTCDrop;
}

// H.sie V16B1: hsie.external_torpedo_reload, the dive command lockout (SH3Commands::Action, cave 0x633492).
// FixReloadLockoutIndex: test the command about to run; off: H.sie's test of the queue's first command.
bool DiveCommandBlocked(const int* cmds, int i)
{
    if (!g_cp.hsie.externalTorpedoReload)
        return false;
    int c = cmds[g_cp.hsie.fixReloadLockoutIndex ? i : 0];
    bool report;
    // the reload state is CP_SHARED.extReloadAbort because our SH3Sim reads it
    bool blocked = hsie::DiveLockoutOf(CP_SHARED.extReloadAbort, c, &g_cps.hsie.extDiveRequest, &report);
    if (report)
        core::Report(2, 4823, hsie::DiveWaitMinutesOf(g_cps.hsie.extDiveWait));   // we must wait %2.0f minutes
    return blocked;
}

// H.sie V16B1: hsie.torpedo_failure (SubCmd::AimTorpedo, cave 0x63404a): a dud runs at 25 m
float TorpedoLaunchDepth(float depth, int tube)
{
    const CommunityPatchOptions::Hsie& o = g_cp.hsie;
    if (!o.torpedoFailure)
        return depth;
    int day = core::DayNumber();
    int magnetic = TorpedoPistol(tube);
    float p = hsie::DudProbabilityOf(depth, g_cps.hsie.windSpeed, magnetic, day, o.dudImpact, o.dudMagnetic);
    if (core::RandomChance(p)) {
        depth = 25.0f;
        if (o.dudShowMessage)
            core::Report(1, 2320, 0.0f);                    // "Dud torpedoes"
    }
    return depth;
}

// H.sie V16B1: hsie.pistol_switch_all_tubes (SubCmd::ExecuteCmd's SetTorpedoFlag call, cave 0x633fcc)
int PistolAllSelectedTubes(void* tdc, int v)
{
    if (g_cp.hsie.pistolSwitchAllTubes)
        PistolAllSelectedTubesOf((CTDC*)tdc, v);
    return v;
}

} // namespace hooks
} // namespace cp
#endif
