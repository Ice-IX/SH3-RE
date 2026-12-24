// ModRounds.cpp -- the rounds' handles and per-round data (docs/modernization/MOD_API_STEP5_WORKPLAN.md 5A, A3).
// Host side only.
//
// A round is one of SH3Sim's CSimAmmo controllers: a torpedo, a depth charge, a bomb or a hedgehog bomb.  The game's
// hooks name it by its address (SH3MOD_ROUND); the host gives it the next handle the first time and the same one
// after, until CSimAmmo's destructor says it is gone (SH3MOD_ROUND_GONE; asked only while the host holds a handle,
// g_rounds).  Handles are never used again in the run, so a later round at the same address gets another.  A mission
// start and end forget every round (a loaded save starts with none: the data is not saved).
#include "ModInternal.h"
#include <string.h>
#include <map>
#include <string>
#include <vector>

namespace sh3mod
{
int g_rounds = 0;

namespace
{
const sh3u32 kMaxRoundValue = 4096;
const size_t kMaxRoundDataPerMod = 64u << 10;
const size_t kMaxKey = 63;

struct RoundRec {
    const void *ammo;
    sh3i32 kind;
    SH3Unit owner;
};
std::map<const void *, SH3Round> s_byAmmo;
std::map<SH3Round, RoundRec> s_rounds;
SH3Round s_next = 1;

typedef std::map<std::string, std::vector<unsigned char> > Values;
std::map<SH3Round, Values> s_data[kMaxMods];    // per mod: round -> key -> bytes
size_t s_dataTotal[kMaxMods];

bool ValidKey(const char *key)              // as the save data's keys (ModSave.cpp)
{
    size_t n = strlen(key);
    if (n == 0 || n > kMaxKey)
        return false;
    for (size_t i = 0; i < n; i++) {
        char c = key[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
              c == '.'))
            return false;
    }
    return true;
}

void DropData(int m, SH3Round round)
{
    std::map<SH3Round, Values>::iterator it = s_data[m].find(round);
    if (it == s_data[m].end())
        return;
    for (Values::const_iterator v = it->second.begin(); v != it->second.end(); ++v)
        s_dataTotal[m] -= v->second.size();
    s_data[m].erase(it);
}

void ForgetAll()
{
    s_byAmmo.clear();
    s_rounds.clear();
    for (int m = 0; m < kMaxMods; m++) {
        s_data[m].clear();
        s_dataTotal[m] = 0;
    }
    g_rounds = 0;
}
} // namespace

// ------------------------------------------------------------------------------------------- the game's side
sh3u32 RoundOf(const void *ammo, int kind, sh3u32 owner)
{
    if (!ammo)
        return SH3_NO_ROUND;
    std::map<const void *, SH3Round>::const_iterator it = s_byAmmo.find(ammo);
    if (it != s_byAmmo.end())
        return it->second;
    SH3Round h = s_next++;
    if (!s_next)                            // (4 billion rounds: start again past 0)
        s_next = 1;
    RoundRec r = { ammo, kind, owner };
    s_byAmmo[ammo] = h;
    s_rounds[h] = r;
    g_rounds = (int)s_rounds.size();
    return h;
}

void RoundGone(const void *ammo)
{
    std::map<const void *, SH3Round>::iterator it = s_byAmmo.find(ammo);
    if (it == s_byAmmo.end())
        return;
    SH3Round h = it->second;
    s_byAmmo.erase(it);
    s_rounds.erase(h);
    for (int m = 0; m < g_modCount; m++)
        DropData(m, h);
    g_rounds = (int)s_rounds.size();
}

void RoundsMission() { ForgetAll(); }

void ReleaseRoundsOf(ModRecord *mod)
{
    if (!mod || mod->index < 0 || mod->index >= kMaxMods)
        return;
    s_data[mod->index].clear();
    s_dataTotal[mod->index] = 0;
}

void ShutdownRounds() { ForgetAll(); }

// ------------------------------------------------------------------------------------------- the API
int SH3MOD_CALL Api_GetRound(SH3Round round, SH3RoundInfo *info)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!info || info->size < sizeof(SH3RoundInfo))
        return ApiError(mod, "GetRound", SH3MOD_E_INVALID);
    std::map<SH3Round, RoundRec>::const_iterator it = s_rounds.find(round);
    if (round == SH3_NO_ROUND || it == s_rounds.end())
        return SH3MOD_E_NOTFOUND;
    info->round = round;
    info->kind = it->second.kind;
    info->owner = it->second.owner;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_SetRoundData(SH3Round round, const char *key, const void *data, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (round == SH3_NO_ROUND || !key || !ValidKey(key) || (size && !data) || size > kMaxRoundValue)
        return ApiError(mod, "SetRoundData", SH3MOD_E_INVALID);
    if (s_rounds.find(round) == s_rounds.end())
        return SH3MOD_E_NOTFOUND;
    int m = mod->index;
    Values &values = s_data[m][round];
    Values::iterator v = values.find(key);
    size_t old = v != values.end() ? v->second.size() : 0;
    if (s_dataTotal[m] - old + size > kMaxRoundDataPerMod) {
        if (values.empty())
            s_data[m].erase(round);
        return ApiError(mod, "SetRoundData", SH3MOD_E_INVALID);
    }
    s_dataTotal[m] = s_dataTotal[m] - old + size;
    if (!size) {
        if (v != values.end())
            values.erase(v);
        if (values.empty())
            s_data[m].erase(round);
        return SH3MOD_OK;
    }
    const unsigned char *p = (const unsigned char *)data;
    values[key].assign(p, p + size);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetRoundData(SH3Round round, const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (round == SH3_NO_ROUND || !key || !size)
        return ApiError(mod, "GetRoundData", SH3MOD_E_INVALID);
    *size = 0;
    std::map<SH3Round, Values>::const_iterator r = s_data[mod->index].find(round);
    if (r == s_data[mod->index].end())
        return SH3MOD_E_NOTFOUND;
    Values::const_iterator v = r->second.find(key);
    if (v == r->second.end())
        return SH3MOD_E_NOTFOUND;
    sh3u32 n = (sh3u32)v->second.size();
    *size = n;
    if (!buffer)
        return SH3MOD_OK;
    if (bufferSize < n)
        return ApiError(mod, "GetRoundData", SH3MOD_E_INVALID);
    memcpy(buffer, &v->second[0], n);
    return SH3MOD_OK;
}
} // namespace sh3mod
