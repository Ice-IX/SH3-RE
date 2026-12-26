// ModRandom.cpp -- the mods' own random numbers (docs/modernization/MOD_API_STEP5_WORKPLAN.md 5A, A2): GetRandom's
// streams, one set per mod.  Host side only.
//
// A provider must never draw the game's random numbers (sh3mod.h, overrides: the game draws first), so a mod that
// needs random numbers draws them here.  Each stream is a PCG32 generator (64-bit state, the stream's own increment):
// integer arithmetic only, the same on x86 and x64.  A mission start seeds every stream afresh from the game's random
// state at that moment (read without drawing, GameAdapter::RandomState), the mod's id and the stream number; a save
// keeps the states and the seed, and its load gives them back, so the draws after a load go on as before the save.
//
// The save side file's host block "@random" of a mod: u32 seed, u32 count, per stream: u32 stream, u32 state low,
// u32 state high.
#include "ModInternal.h"
#include <string.h>
#include <map>
#include <vector>

namespace sh3mod
{
namespace
{
typedef unsigned long long u64;

unsigned s_seed = 0;                        // the game's random state at the mission's start
std::map<sh3u32, u64> s_streams[kMaxMods];  // per mod: stream -> state

u64 Fnv64(const char *s)
{
    u64 h = 0xcbf29ce484222325ull;
    for (; *s; s++)
        h = (h ^ (unsigned char)*s) * 0x100000001b3ull;
    return h;
}

u64 SplitMix(u64 x)
{
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

u64 Increment(const ModRecord *m, sh3u32 stream) { return (SplitMix(Fnv64(m->id) + stream) << 1) | 1u; }

sh3u32 Next(u64 &state, u64 inc)
{
    u64 old = state;
    state = old * 6364136223846793005ull + inc;
    sh3u32 xorshifted = (sh3u32)(((old >> 18) ^ old) >> 27);
    sh3u32 rot = (sh3u32)(old >> 59);
    return (xorshifted >> rot) | (xorshifted << ((32 - rot) & 31));
}

sh3u32 GetU32At(const std::vector<unsigned char> &b, size_t at)
{
    return (sh3u32)b[at] | ((sh3u32)b[at + 1] << 8) | ((sh3u32)b[at + 2] << 16) | ((sh3u32)b[at + 3] << 24);
}
} // namespace

sh3u32 SH3MOD_CALL Api_GetRandom(sh3u32 stream)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return 0;
    return RandomOf(mod, stream);
}

sh3u32 RandomOf(ModRecord *mod, sh3u32 stream)
{
    std::map<sh3u32, u64> &list = s_streams[mod->index];
    std::map<sh3u32, u64>::iterator it = list.find(stream);
    if (it == list.end())
        it = list.insert(std::make_pair(stream, SplitMix(((u64)s_seed << 32) ^ Fnv64(mod->id) ^ stream))).first;
    return Next(it->second, Increment(mod, stream));
}

// EvMission, after MissionSaveData: a start takes the game's random state as the seed (a load: its save's streams and
// seed); an end drops the streams.
void RandomMission(bool start, bool loaded)
{
    for (int i = 0; i < kMaxMods; i++)
        s_streams[i].clear();
    s_seed = 0;
    if (!start || !g_modCount)
        return;
    s_seed = Game().RandomState();
    if (!loaded)
        return;
    for (int i = 0; i < g_modCount; i++) {
        ModRecord *m = &g_mods[i];
        std::vector<unsigned char> b;
        if (!m->active || !TakeHostBlock(m, "@random", &b))
            continue;
        if (b.size() < 8 || b.size() != 8 + (size_t)GetU32At(b, 4) * 12) {
            HostLog("save: the random streams of '%s' are damaged; they start afresh", m->id);
            continue;
        }
        s_seed = GetU32At(b, 0);            // (every mod's block has the same seed: the save's mission seed)
        for (size_t at = 8; at < b.size(); at += 12)
            s_streams[m->index][GetU32At(b, at)] = (u64)GetU32At(b, at + 4) | ((u64)GetU32At(b, at + 8) << 32);
    }
}

// SaveBegin, before the file is built: each mod's streams as its "@random" block.
void RandomSaveBegin()
{
    for (int i = 0; i < g_modCount; i++) {
        ModRecord *m = &g_mods[i];
        if (!m->active)
            continue;
        std::vector<unsigned char> b;
        const std::map<sh3u32, u64> &list = s_streams[m->index];
        if (!list.empty()) {
            PutU32(b, s_seed);
            PutU32(b, (unsigned)list.size());
            for (std::map<sh3u32, u64>::const_iterator it = list.begin(); it != list.end(); ++it) {
                PutU32(b, it->first);
                PutU32(b, (unsigned)(it->second & 0xffffffffu));
                PutU32(b, (unsigned)(it->second >> 32));
            }
        }
        PutHostBlock(m, "@random", b);
    }
}

void ReleaseRandomOf(ModRecord *mod)
{
    if (mod && mod->index >= 0 && mod->index < kMaxMods)
        s_streams[mod->index].clear();
}

void ShutdownRandom()
{
    for (int i = 0; i < kMaxMods; i++)
        s_streams[i].clear();
    s_seed = 0;
}
} // namespace sh3mod
