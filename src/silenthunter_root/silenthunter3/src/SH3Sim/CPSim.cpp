// CPSim.cpp -- the community-patch features of SH3Sim.act (CPSim.h; docs/community-patches/N2.md,
// NATIVE_DLLS.md).  Not part of the original: a plain (non-/GL) TU linked after the reconstructed ones.
//
// Each helper reproduces one of GWX's SH3Sim caves (docs/community-patches/INVENTORY.md "DLL" section 2), with
// the exe's fixed addresses replaced: the H.sie / Stiebler switches by CPPluginOptions, the .pdata block
// 0x63e000 by CPLiveState (same layout), the .pconst constants by literals, g_pSim (0x554a88) by the plugin's
// own CGameSim (the unit's m_pGame, the same object), g_pGuiDials (0x5543dc) by CPLiveState::guiDials (or, with
// FixReloadDepthOwnBoat, the boat's own keel depth).  Bit-pattern compares stay integer compares, as in the caves.
#include "../CommunityPatches/CPInterface.h"
#include "CPSim.h"
#include "../Sim/SubTorpedoSys.h"   // wpn_SubTorpedoSys (CPSimIntReloadPaused's sys)
#include "../Sim/Hydro.h"           // obj_Hydro: the boat's gc_height and position
#include "../Sim/SimScene.h"        // CGameSim::m_time
#include "../Menu/Gui/GuiDials.h"   // CGuiDials (CPLiveState::guiDials)

class amun_Torpedo;
extern amun_Torpedo *g_apSimTorpedoes[];    // Torpedo.cpp (the exe's U-tanker check reads it)

static const unsigned CP_ONE = 0x3f800000;  // 1.0f
static const unsigned CP_HELD = 0x3f800001; // 1.0000001f: H.sie's "transfer held by the weather" marker

static inline unsigned CPBits(const float *p) { return *(const unsigned *)p; }

// At DLL load (a CRT initializer): find the exe's interface and publish g_apSimTorpedoes.
static const CPInterface *CPSimInit()
{
    const CPInterface *cp = CPFindInterface();
    if (cp)
        cp->live->sh3simTorpedoes = (void **)g_apSimTorpedoes;
    return cp;
}

const CPInterface *g_cpSim = CPSimInit();

// hsie.internal_reload (GWX cave 0x1004d102, hook Reload+0x188).  The depth: GWX tests g_pGuiDials+0x10, the
// PLAYER boat's depth gauge (CGuiDials::Action), for every boat with a torpedo system; the exe publishes
// &g_pGuiDials as CPLiveState::guiDials.  [HSie] FixReloadDepthOwnBoat = 1 uses the boat's own keel depth,
// gc_height (+0x180) - y (+0xb4), as unit_Submarine::ComputeForces computes it.  With no gauge (guiDials or
// *guiDials 0, where GWX's cave would fault) the boat's own keel depth is used as well.
// Called only with InternalTorpedoReload on (the caller tests it: F-CORE-02).  Returns true when the load is
// paused: the caller then does not store the new value.  The caller keeps the step's arithmetic and its `<= 0`
// test, which is of the new value even while paused (the cave compares st0): one step that would finish the
// load still completes it.
bool CPSimIntReloadPaused(const void *sys)
{
    const CPInterface *cp = g_cpSim;
    {
        CPLiveState *l = cp->live;
        if (l->intReloadWeatherBlocked != 0) {
            void *const *gd = l->guiDials;
            float depth;
            if (!cp->options->fixReloadDepthOwnBoat && gd && *gd)
                depth = ((const CGuiDials *)*gd)->m_values[0];                       // GWX: the player's gauge (dial value 0)
            else {
                const obj_Hydro *unit = (const obj_Hydro *)((const wpn_SubTorpedoSys *)sys)->m_Link.m_pTarget;   // the boat
                depth = unit->m_fGCHeight - unit->m_Frame.t[1];        // the keel: gc_height below the centre
            }
            if (!(depth >= cp->options->internalReloadMinDepth)) {
                l->intReloadState = 2;          // paused: the new value is not stored
                return true;
            }
        }
        l->intReloadState = 1;
    }
    return false;
}

// hsie.external_reload hook B (GWX cave 0x1004d031, Reload+0x212; unswitched in GWX, here part of
// ExternalTorpedoReload): weather fine again -> a held transfer restarts from full; reports held / in progress.
void CPSimExtReloadSlot(float *slot)
{
    const CPInterface *cp = g_cpSim;
    if (!cp->options->externalTorpedoReload)
        return;
    CPLiveState *l = cp->live;
    unsigned *b = (unsigned *)slot;
    if (l->extReloadWeatherBlocked == 0 && *b == CP_HELD)
        *b = CP_ONE;
    if (*b == CP_HELD)
        l->extTransferState = 3;
    else if (*b != 0 && *b != CP_ONE)
        l->extTransferState = 1;
}

// hsie.external_reload hook C (GWX cave 0x1004d096, Reload+0x2ad): the exe's abort cancels the transfer (the
// slot becomes 0 without the completion: the torpedo stays in storage); bad weather holds a transfer with more
// than 25 % left and completes one with less at once.  Called only with ExternalTorpedoReload on (the caller
// tests it: F-CORE-02).  Returns 0: the normal step (the caller's `*slot -= step` and its `<= 0` test); 1: the
// slot was set here and the transfer does not complete; 2: set here and it completes.
int CPSimExtReloadMode(float *slot)
{
    const CPInterface *cp = g_cpSim;
    CPLiveState *l = cp->live;
    if (l->extReloadAbort == 2) {
        *slot = 0;
        return 1;
    }
    if (l->extReloadWeatherBlocked == 1) {
        unsigned v = *slot > 0.25f ? CP_HELD : 0;
        *(unsigned *)slot = v;
        return v == 0 ? 2 : 1;
    }
    return 0;
}

// hsie.wolfpack_sensor (GWX cave 0x1004d15a, Detect+0x2d2).  The minute: GWX reads g_pSim (0x554a88) +0x836,
// the low byte of the game time's wMinute; the unit's m_pGame is that CGameSim.
float CPSimWolfpack(float pr, const float *maxRange, const void *target, float dist, const void *fight)
{
    const CPInterface *cp = g_cpSim;
    if (!cp->options->wolfpackSensor || CPBits(maxRange) != 0x46ea5e00)       // 29999.0f: WP_Visual
        return pr;
    CPLiveState *l = cp->live;
    if (dist > 6000.0f)
        return 0.0f;
    if (l->missionFog >= 3)
        return 0.0f;
    if (!(dist >= 1000.0f))
        return 10000.0f;
    void *o = (void *)target;
    if (o == l->wolfpackTargets[0] || o == l->wolfpackTargets[1])
        return 0.0f;
    if (!l->wolfpackTargets[0]) {
        l->wolfpackTargets[0] = o;
        return 0.0f;
    }
    if (!l->wolfpackTargets[1]) {
        l->wolfpackTargets[1] = o;
        return 0.0f;
    }
    if (!((uintptr_t)o & 0x100))
        return 0.0f;
    const CGameSim *game = ((const CSimController *)fight)->m_pGame;
    unsigned char m = game ? (unsigned char)game->m_time.wMinute & 0xf : 0;   // (GWX's cave: the minute's low byte)
    return m == 2 || m == 4 || m == 8 ? 10000.0f : 0.0f;
}

// hsie.battery_min_drain (GWX cave 0x1004d20e, UpdateEngines+0x5e8): from 1 W on, at least BatteryMinDrainW (GWX
// 22000 W); charging (negative) stays as it is.  A NaN drain stays NaN, as with the cave's fcmovb.  The code is
// in the caller (Submarine.cpp, unit_Submarine::UpdateEngines), on the unrounded sum as in the cave (F-CORE-02).

// stiebler.ship_speed_wind (GWX cave 0x1004d519, OrderPropeller+0xc2): not the player's own engine order, ahead at 1.5 ..
// 40 m/s: x0.85 from 10 m/s wind, x0.70 from 14 m/s (unsigned compares of the exe's rounded wind, as the cave).
double CPSimShipSpeed(double v)
{
    const CPInterface *cp = g_cpSim;
    if (!cp->options->shipSpeedWind)
        return v;
    CPLiveState *l = cp->live;
    if (l->playerSpeedOrder == 1 || !(v >= 1.5f) || v > 40.0f)
        return v;
    unsigned w = (unsigned)l->windSpeed;
    if (w >= 14)
        return v * 0.70f;
    if (w >= 10)
        return v * 0.85f;
    return v;
}

// stiebler.shallow_water_asdic (GWX cave 0x10032a70, the copy constructor's `return this`): a sensor with
// MinSurface 100 m^2 gets the exe's value for the sea depth (0: the feature is off, the exe writes it only with
// [Stiebler] ShallowWaterAsdic on).
void CPSimAsdic(float *minSurface, const float *otherMinSurface)
{
    unsigned v = *(const unsigned *)&g_cpSim->live->asdicMinSurface;
    if (CPBits(otherMinSurface) == 0x42c80000 && v != 0)         // 100.0f
        *(unsigned *)minSurface = v;
}
