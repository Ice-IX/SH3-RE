// ModCampaign.cpp -- the campaign's traffic, the override role SH3OV_CAMPAIGN (docs/modernization/
// MOD_API_STEP5_WORKPLAN.md F1).  Host side: the owner's Load, Init, Evolve, RandomSpawn or Materialize for one call.
// The game's side asks through SH3MOD_OVERRIDE(SH3OV_CAMPAIGN, call, &context, &out) with its own answer in *out:
// sh3.exe CGameInfo::LoadMission (Load) and CMisUnitsConfig (Materialize), MissionEngine CMissionEngine (Init, Evolve,
// RandomSpawn).  Also the multiplayer state of a mission that is loading (MissionLoading): the simulation roles are
// not owned while a multiplayer mission loads.  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_CAMPAIGN_*
#include <string.h>

namespace sh3mod
{
namespace
{
// Whether the provider (as the mod gave it: callbacksSize, size) has the field at offset off.
bool Has(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3CampaignProvider *p = (const SH3CampaignProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}

// Load's extra layer: a .mis file under data\ of the game folder (relative, no "..", no drive or stream), present.
bool LayerOk(const char *s)
{
    size_t n = 0;
    while (n < 128 && s[n])
        n++;
    if (n == 128 || n < 10)                 // (unterminated, or shorter than "data\x.mis")
        return false;
    if (_strnicmp(s, "data", 4) != 0 || (s[4] != '\\' && s[4] != '/') || _stricmp(s + n - 4, ".mis") != 0)
        return false;
    if (strstr(s, "..") || strchr(s, ':'))
        return false;
    DWORD a = GetFileAttributesA(s);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
}

void MissionLoading(bool multiplayer)
{
    g_multiplayer = multiplayer;            // (EvMission sets it again at the mission's start, and clears it at its end)
    UpdateRoleOwned();
}

int CampaignCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3CampaignProvider *p = (const SH3CampaignProvider *)owner.callbacks;
    if (!context)
        return SH3MOD_DEFAULT;
    int r = SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_CAMPAIGN_LOAD: {
        if (!out || !Has(owner, offsetof(SH3CampaignProvider, Load)) || !p->Load)
            return SH3MOD_DEFAULT;
        SH3CampaignLayers work = *(SH3CampaignLayers *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->Load(p->user, (const SH3CampaignLoad *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (work.daysBefore < 0 || work.daysBefore > 3650 || work.daysAfter < 0 || work.daysAfter > 3650
            || (work.layer[0] && !LayerOk(work.layer))) {
            work.layer[sizeof(work.layer) - 1] = 0;
            HostLog("campaign: '%s' answered a window of %d / %d days and the layer '%s': not taken (the window is "
                    "0..3650 days, the layer a .mis file under data\\)", owner.mod->id, work.daysBefore,
                    work.daysAfter, work.layer);
            return SH3MOD_DEFAULT;
        }
        *(SH3CampaignLayers *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_CAMPAIGN_INIT:
        if (Has(owner, offsetof(SH3CampaignProvider, Init)) && p->Init) {
            CurrentScope scope(owner.mod);
            p->Init(p->user, (const SH3CampaignInit *)context);
        }
        return SH3MOD_DEFAULT;
    case SH3MOD_CAMPAIGN_EVOLVE:
        if (Has(owner, offsetof(SH3CampaignProvider, Evolve)) && p->Evolve) {
            CurrentScope scope(owner.mod);
            p->Evolve(p->user, (const SH3CampaignStep *)context);
        }
        return SH3MOD_DEFAULT;
    case SH3MOD_CAMPAIGN_SPAWN:
    case SH3MOD_CAMPAIGN_MATERIALIZE: {
        bool spawn = call == SH3MOD_CAMPAIGN_SPAWN;
        if (!out || (spawn ? !Has(owner, offsetof(SH3CampaignProvider, RandomSpawn)) || !p->RandomSpawn
                           : !Has(owner, offsetof(SH3CampaignProvider, Materialize)) || !p->Materialize))
            return SH3MOD_DEFAULT;
        sh3i32 work = *(sh3i32 *)out;
        {
            CurrentScope scope(owner.mod);
            r = spawn ? p->RandomSpawn(p->user, (const SH3CampaignSpawn *)context, &work)
                      : p->Materialize(p->user, (const SH3CampaignMaterialize *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        *(sh3i32 *)out = work != 0;
        return SH3MOD_OK; }
    default:
        return SH3MOD_DEFAULT;
    }
}

void CampaignClaimEnded(const OverrideClaim &claim)
{
    const SH3CampaignProvider *p = (const SH3CampaignProvider *)claim.callbacks;
    if (Has(claim, offsetof(SH3CampaignProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}
}
