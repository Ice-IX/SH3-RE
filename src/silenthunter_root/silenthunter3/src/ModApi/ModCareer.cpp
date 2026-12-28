// ModCareer.cpp -- GetCareer and the mods' career data (docs/modernization/MOD_API_STEP5_WORKPLAN.md 5A, A4); the
// override role SH3OV_CAREER and SH3EV_PATROL_START (5G G2): the owner's PatrolResult, CareerEnd, CareerAwards,
// PatrolOrders or CanTransfer for one call, asked by sh3.exe's StartNewPatrol, CPageFinal::Message, UpdateCareerRank
// and CPageTransfer::CanTransfer through SH3MOD_OVERRIDE(SH3OV_CAREER, call, &context, &out) with the game's answer in
// *out.  An answer out of range keeps the game's (logged once per mod and call).
// Host side only (no game header): the career comes through GameAdapter::GetCareer, the deletion through ModHooks.h.
//
// The career data is kept per career in <career folder>\Careers.sh3mods, next to the game's Careers.cfg.  A career
// patrol's start (SH3GM_CAREER, SH3GM_CAREER_SAVE) reads the whole file, the data of every mod in it; the patrol's end
// (after SH3EV_MISSION_END) and the host's end write it back when a mod changed something, so the data of mods not
// loaded now stays.  A file with no data left is removed.  The game's deletion of a career removes it too.
//
// The file, version 1, little-endian:
//   "SH3MODC\0"  u32 version (1)  u32 mod count
//   per mod:     u16 id length, id  u32 block count
//     per block: u16 key length, key  u32 size, bytes
//   u32 FNV-1a of everything before it
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_CAREER_*
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

namespace sh3mod
{
namespace
{
const unsigned kVersion = 1;
const sh3u32 kMaxValue = 64u << 10;         // 64 KiB a value
const size_t kMaxModData = 1u << 20;        // 1 MiB a mod
const size_t kMaxKey = 63;
const unsigned kMaxFileMods = 1024, kMaxBlocks = 4096;
const long kMaxFile = 64L << 20;            // a larger file is not read
const char kMagic[8] = { 'S', 'H', '3', 'M', 'O', 'D', 'C', 0 };
const char kFileName[] = "Careers.sh3mods";

typedef std::map<std::string, std::vector<unsigned char> > Values;
struct ModValues {
    Values values;
    size_t total;
    ModValues() : total(0) {}
};
typedef std::map<std::string, ModValues> Store;    // by mod id, lower case

bool s_active = false;                      // a career patrol runs
bool s_dirty = false;                       // a mod changed the data since the file was read
std::string s_path;                         // its Careers.sh3mods
Store s_store;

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

std::string Lower(const char *s)
{
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++)
        if (r[i] >= 'A' && r[i] <= 'Z')
            r[i] = (char)(r[i] - 'A' + 'a');
    return r;
}

unsigned Fnv1a(const unsigned char *p, size_t n)
{
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

void PutText(std::vector<unsigned char> &out, const std::string &s)
{
    PutU16(out, (unsigned)s.size());
    out.insert(out.end(), s.begin(), s.end());
}

std::string ReadText(ByteReader &r)
{
    unsigned n = r.U16();
    std::string s(n, '\0');
    if (n)
        r.Bytes(&s[0], n);
    return s;
}

// The path of Careers.sh3mods for a folder that ends in a backslash.
std::string FilePath(const char *folder)
{
    std::string p = folder;
    if (!p.empty() && p[p.size() - 1] != '\\' && p[p.size() - 1] != '/')
        p += '\\';
    return p + kFileName;
}

bool ReadFile(const std::string &path, Store *store)
{
    store->clear();
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return true;                        // (no file: no data)
    std::vector<unsigned char> file;
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long size = ok ? ftell(f) : -1;
    ok = ok && size >= 12 && size <= kMaxFile && fseek(f, 0, SEEK_SET) == 0;
    if (ok) {
        file.resize((size_t)size);
        ok = fread(&file[0], 1, (size_t)size, f) == (size_t)size;
    }
    fclose(f);
    if (!ok || memcmp(&file[0], kMagic, 8) != 0)
        return false;
    size_t body = file.size() - 4;
    unsigned sum = file[body] | (file[body + 1] << 8) | (file[body + 2] << 16) | ((unsigned)file[body + 3] << 24);
    if (sum != Fnv1a(&file[0], body))
        return false;
    ByteReader r = { &file[8], &file[0] + body, true };
    if (r.U32() != kVersion)
        return false;
    unsigned mods = r.U32();
    if (mods > kMaxFileMods)
        return false;
    for (unsigned m = 0; m < mods && r.ok; m++) {
        std::string id = Lower(ReadText(r).c_str());
        unsigned blocks = r.U32();
        if (blocks > kMaxBlocks || id.empty())
            return false;
        ModValues &mv = (*store)[id];
        for (unsigned b = 0; b < blocks && r.ok; b++) {
            std::string key = ReadText(r);
            sh3u32 n = r.U32();
            if (!r.ok || n > kMaxValue || (size_t)(r.end - r.p) < n || !ValidKey(key.c_str()))
                return false;
            std::vector<unsigned char> &v = mv.values[key];
            mv.total -= v.size();
            v.assign(r.p, r.p + n);
            r.p += n;
            mv.total += n;
        }
    }
    return r.ok && r.p == r.end;
}

std::vector<unsigned char> BuildFile()
{
    std::vector<unsigned char> out(kMagic, kMagic + 8);
    PutU32(out, kVersion);
    unsigned mods = 0;
    for (Store::const_iterator it = s_store.begin(); it != s_store.end(); ++it)
        if (!it->second.values.empty())
            mods++;
    PutU32(out, mods);
    for (Store::const_iterator it = s_store.begin(); it != s_store.end(); ++it) {
        if (it->second.values.empty())
            continue;
        PutText(out, it->first);
        PutU32(out, (unsigned)it->second.values.size());
        for (Values::const_iterator v = it->second.values.begin(); v != it->second.values.end(); ++v) {
            PutText(out, v->first);
            PutU32(out, (unsigned)v->second.size());
            out.insert(out.end(), v->second.begin(), v->second.end());
        }
    }
    PutU32(out, Fnv1a(&out[0], out.size()));
    return out;
}

// Writes the data (through a temporary, then in place); no data left removes the file.
void WriteStore()
{
    if (!s_dirty || s_path.empty())
        return;
    s_dirty = false;
    bool any = false;
    for (Store::const_iterator it = s_store.begin(); it != s_store.end(); ++it)
        if (!it->second.values.empty())
            any = true;
    if (!any) {
        if (DeleteFileA(s_path.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND)
            HostLog("career data: none left, %s removed", kFileName);
        return;
    }
    std::vector<unsigned char> bytes = BuildFile();
    std::string tmp = s_path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    bool ok = f != 0;
    if (f) {
        ok = fwrite(&bytes[0], 1, bytes.size(), f) == bytes.size();
        if (fflush(f) != 0)
            ok = false;
        if (fclose(f) != 0)
            ok = false;
    }
    if (ok)
        ok = MoveFileExA(tmp.c_str(), s_path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) {
        DeleteFileA(tmp.c_str());
        HostLog("career data: %s could not be written", s_path.c_str());
    }
}

void EndCareer()
{
    WriteStore();
    s_active = false;
    s_dirty = false;
    s_path.clear();
    s_store.clear();
}
} // namespace

// ------------------------------------------------------------------------------------------- the API
int SH3MOD_CALL Api_GetCareer(SH3CareerInfo *info)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!s_active)
        return SH3MOD_E_STATE;
    if (!info || info->size < sizeof(SH3CareerInfo))
        return ApiError(mod, "GetCareer", SH3MOD_E_INVALID);
    sh3u32 size = info->size;
    memset(info, 0, sizeof(SH3CareerInfo));
    info->size = size;
    return Game().GetCareer(info);
}

int SH3MOD_CALL Api_PutCareerData(const char *key, const void *data, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!s_active)
        return SH3MOD_E_STATE;
    if (!key || !ValidKey(key) || (size && !data) || size > kMaxValue)
        return ApiError(mod, "PutCareerData", SH3MOD_E_INVALID);
    ModValues &mv = s_store[Lower(mod->id)];
    Values::iterator it = mv.values.find(key);
    size_t old = it != mv.values.end() ? it->second.size() : 0;
    if (mv.total - old + size > kMaxModData)
        return ApiError(mod, "PutCareerData", SH3MOD_E_INVALID);
    if (!size) {
        if (it != mv.values.end())
            mv.values.erase(it);
    } else {
        const unsigned char *p = (const unsigned char *)data;
        mv.values[key].assign(p, p + size);
    }
    mv.total = mv.total - old + size;
    s_dirty = true;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetCareerData(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!s_active)
        return SH3MOD_E_STATE;
    if (!key || !size)
        return ApiError(mod, "GetCareerData", SH3MOD_E_INVALID);
    *size = 0;
    Store::const_iterator m = s_store.find(Lower(mod->id));
    if (m == s_store.end())
        return SH3MOD_E_NOTFOUND;
    Values::const_iterator it = m->second.values.find(key);
    if (it == m->second.values.end())
        return SH3MOD_E_NOTFOUND;
    sh3u32 n = (sh3u32)it->second.size();
    *size = n;
    if (!buffer)
        return SH3MOD_OK;
    if (bufferSize < n)
        return ApiError(mod, "GetCareerData", SH3MOD_E_INVALID);
    memcpy(buffer, &it->second[0], n);
    return SH3MOD_OK;
}

// ------------------------------------------------------------------------------------------- the host
void CareerMission(bool start, int gameMode)
{
    EndCareer();                            // (an end writes; a start after an end that never came, too)
    if (!start || g_modCount == 0 || (gameMode != SH3GM_CAREER && gameMode != SH3GM_CAREER_SAVE))
        return;
    SH3CareerInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (Game().GetCareer(&info) != SH3MOD_OK || !info.folder[0]) {
        HostLog("career data: the career patrol has no career folder; career data is off");
        return;
    }
    s_path = FilePath(info.folder);
    if (!ReadFile(s_path, &s_store)) {
        s_store.clear();
        // (the damaged file is kept aside, not overwritten by the next write)
        std::string bad = s_path + ".bad";
        MoveFileExA(s_path.c_str(), bad.c_str(), MOVEFILE_REPLACE_EXISTING);
        HostLog("career data: %s is damaged; kept as %s.bad, the career data starts empty", s_path.c_str(), kFileName);
    }
    s_active = true;
}

void CareerDeleted(const char *careersCfg)
{
    if (!careersCfg)
        return;
    std::string p = careersCfg;
    size_t slash = p.find_last_of("\\/");
    p = (slash == std::string::npos ? std::string() : p.substr(0, slash + 1)) + kFileName;
    if (s_active && !_stricmp(p.c_str(), s_path.c_str())) {    // (not in a patrol; to be sure)
        s_store.clear();
        s_dirty = false;
    }
    DeleteFileA(p.c_str());
    std::string bad = p + ".bad";
    DeleteFileA(bad.c_str());
}

void ShutdownCareer()
{
    EndCareer();
}

// ------------------------------------------------------------------------------------------- SH3OV_CAREER (5G G2)
namespace
{
bool CareerHas(const OverrideClaim &c, size_t off, size_t n = sizeof(void *))
{
    const SH3CareerProvider *p = (const SH3CareerProvider *)c.callbacks;
    return c.callbacksSize >= off + n && p->size >= off + n;
}

void CareerRefused(const OverrideClaim &owner, const char *call)
{
    static const ModRecord *s_logged[8];
    static const char *s_call[8];
    for (int i = 0; i < 8; i++) {
        if (s_logged[i] == owner.mod && s_call[i] == call)
            return;
        if (!s_logged[i]) {
            s_logged[i] = owner.mod;
            s_call[i] = call;
            break;
        }
    }
    HostLog("career: '%s' answered %s out of range: the game's answer stands", owner.mod->id, call);
}

bool AreaName(const char *s, size_t cap)
{
    size_t n = 0;
    for (; n < cap && s[n]; n++)
        if (!((s[n] >= 'A' && s[n] <= 'Z') || (s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9')))
            return false;
    return n >= 1 && n <= 9;
}
}

int CareerCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    const SH3CareerProvider *p = (const SH3CareerProvider *)owner.callbacks;
    if (!context || !out)
        return SH3MOD_DEFAULT;
    int r = SH3MOD_DEFAULT;
    switch (call) {
    case SH3MOD_CAREER_PATROL_RESULT: {
        const SH3CareerPatrol *c = (const SH3CareerPatrol *)context;
        if (!CareerHas(owner, offsetof(SH3CareerProvider, PatrolResult)) || !p->PatrolResult)
            return SH3MOD_DEFAULT;
        SH3CareerAwards work = *(SH3CareerAwards *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->PatrolResult(p->user, c, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        bool ok = work.renown == work.renown && work.renown >= -100000.0f && work.renown <= 1000000.0f
                  && work.promotions >= 0 && work.promotions <= c->promotionsMax;
        for (int i = 0; i < 7 && ok; i++)
            ok = work.crewMedals[i] >= 0 && work.crewMedals[i] <= c->crewMedalsMax[i];
        if (!ok) {
            CareerRefused(owner, "PatrolResult");
            return SH3MOD_DEFAULT;
        }
        *(SH3CareerAwards *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_CAREER_END: {
        const SH3CareerEnd *c = (const SH3CareerEnd *)context;
        if (!CareerHas(owner, offsetof(SH3CareerProvider, CareerEnd)) || !p->CareerEnd)
            return SH3MOD_DEFAULT;
        sh3i32 work = *(sh3i32 *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->CareerEnd(p->user, c, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        // (1 ends it; 0 keeps it going, unless the boat or the war's end is a reason)
        if (work != 1 && !(work == 0 && (c->reasons & (SH3CE_BOAT | SH3CE_WAR_OVER)) == 0)) {
            CareerRefused(owner, "CareerEnd");
            return SH3MOD_DEFAULT;
        }
        *(sh3i32 *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_CAREER_AWARDS: {
        if (!CareerHas(owner, offsetof(SH3CareerProvider, CareerAwards)) || !p->CareerAwards)
            return SH3MOD_DEFAULT;
        SH3CaptainAwards work = *(SH3CaptainAwards *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->CareerAwards(p->user, (const SH3CareerCaptain *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (work.rank < 10 || work.rank > 13 || (work.medals & ~0x3ffu) != 0) {
            CareerRefused(owner, "CareerAwards");
            return SH3MOD_DEFAULT;
        }
        *(SH3CaptainAwards *)out = work;
        return SH3MOD_OK; }
    case SH3MOD_CAREER_ORDERS: {
        if (!CareerHas(owner, offsetof(SH3CareerProvider, PatrolOrders)) || !p->PatrolOrders)
            return SH3MOD_DEFAULT;
        SH3PatrolArea work = *(SH3PatrolArea *)out;
        {
            CurrentScope scope(owner.mod);
            r = p->PatrolOrders(p->user, (const SH3PatrolOrders *)context, &work);
        }
        if (r != SH3MOD_OK)
            return SH3MOD_DEFAULT;
        if (!AreaName(work.name, sizeof(work.name))) {
            CareerRefused(owner, "PatrolOrders");
            return SH3MOD_DEFAULT;
        }
        memset(((SH3PatrolArea *)out)->name, 0, sizeof(work.name));
        strcpy(((SH3PatrolArea *)out)->name, work.name);
        return SH3MOD_OK; }
    case SH3MOD_CAREER_TRANSFER: {
        if (!CareerHas(owner, offsetof(SH3CareerProvider, CanTransfer)) || !p->CanTransfer)
            return SH3MOD_DEFAULT;
        sh3i32 work = -1;                   // (-1: the game decides)
        {
            CurrentScope scope(owner.mod);
            r = p->CanTransfer(p->user, (const SH3CareerTransfer *)context, &work);
        }
        if (r != SH3MOD_OK || work == -1)
            return SH3MOD_DEFAULT;
        if (work != 0 && work != 1) {
            CareerRefused(owner, "CanTransfer");
            return SH3MOD_DEFAULT;
        }
        *(sh3i32 *)out = work;
        return SH3MOD_OK; }
    default:
        return SH3MOD_DEFAULT;
    }
}

void CareerClaimEnded(const OverrideClaim &claim)
{
    const SH3CareerProvider *p = (const SH3CareerProvider *)claim.callbacks;
    if (CareerHas(claim, offsetof(SH3CareerProvider, Release)) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

// ---- 5G G2 part 2: the career's records and changes (GameAdapter::CareerPatrol .. Flotilla, ModGame.cpp)
namespace
{
template <class T> bool Sized(T *out) { return out && out->size >= sizeof(T); }
template <class T> int CareerFill(T *out, int r, const T &full)
{
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}
// A change: a simulation mod, not in a multiplayer mission or a replay; between: also not in a mission
int CareerChange(const char *fn, ModRecord **mod, bool between)
{
    int err;
    *mod = Caller(&err);
    if (!*mod)
        return err;
    if (g_replaying || g_multiplayer || (between && g_inMission))
        return SH3MOD_E_STATE;
    if (!((*mod)->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(*mod, fn, SH3MOD_E_PRESENTATION);
    return SH3MOD_OK;
}
}

int SH3MOD_CALL Api_GetCareerPatrol(sh3i32 patrol, SH3CareerPatrol *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!Sized(out) || patrol < 1)
        return ApiError(mod, "GetCareerPatrol", SH3MOD_E_INVALID);
    SH3CareerPatrol full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    return CareerFill(out, Game().CareerPatrol(patrol, &full), full);
}

int SH3MOD_CALL Api_GetSunkShip(sh3i32 patrol, sh3i32 index, SH3SunkShip *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!Sized(out) || patrol < 1 || index < 0)
        return ApiError(mod, "GetSunkShip", SH3MOD_E_INVALID);
    SH3SunkShip full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    return CareerFill(out, Game().SunkShip(patrol, index, &full), full);
}

int SH3MOD_CALL Api_GetDestroyedUnit(sh3i32 index, SH3DestroyedUnit *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!Sized(out) || index < 0)
        return ApiError(mod, "GetDestroyedUnit", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    SH3DestroyedUnit full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    return CareerFill(out, Game().DestroyedUnit(index, &full), full);
}

int SH3MOD_CALL Api_SetRenown(float renown)
{
    ModRecord *mod;
    int r = CareerChange("SetRenown", &mod, false);
    if (r != SH3MOD_OK)
        return r;
    if (!(renown == renown && renown >= -1000000.0f && renown <= 10000000.0f))
        return ApiError(mod, "SetRenown", SH3MOD_E_INVALID);
    r = Game().CareerRenown(renown);
    if (r == SH3MOD_OK)
        HostLog("career: renown set to %.1f by '%s' (SetRenown)", renown, mod->id);
    return r;
}

int SH3MOD_CALL Api_AwardMedal(sh3i32 slot, sh3i32 awarded)
{
    ModRecord *mod;
    int r = CareerChange("AwardMedal", &mod, false);
    if (r != SH3MOD_OK)
        return r;
    if (slot < 0 || slot > 9 || (awarded != 0 && awarded != 1))
        return ApiError(mod, "AwardMedal", SH3MOD_E_INVALID);
    r = Game().CaptainMedal(slot, awarded != 0);
    if (r == SH3MOD_OK)
        HostLog("career: medal slot %d %s by '%s' (AwardMedal)", slot, awarded ? "given" : "taken", mod->id);
    return r;
}

int SH3MOD_CALL Api_SetPatrolGrid(const char *area)
{
    ModRecord *mod;
    int r = CareerChange("SetPatrolGrid", &mod, true);
    if (r != SH3MOD_OK)
        return r;
    if (!area || !AreaName(area, 12))
        return ApiError(mod, "SetPatrolGrid", SH3MOD_E_INVALID);
    r = Game().PatrolGrid(area);
    if (r == SH3MOD_OK)
        HostLog("career: patrol area set to %s by '%s' (SetPatrolGrid)", area, mod->id);
    return r;
}

int SH3MOD_CALL Api_SetFlotilla(sh3i32 flotilla)
{
    ModRecord *mod;
    int r = CareerChange("SetFlotilla", &mod, true);
    if (r != SH3MOD_OK)
        return r;
    if (flotilla <= 0)
        return ApiError(mod, "SetFlotilla", SH3MOD_E_INVALID);
    r = Game().Flotilla(flotilla);
    if (r == SH3MOD_OK)
        HostLog("career: moved to flotilla %d by '%s' (SetFlotilla)", flotilla, mod->id);
    return r;
}

void RaisePatrolStart()
{
    if (!g_eventHandlers[SH3EV_PATROL_START])
        return;
    SH3CareerInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (Game().GetCareer(&info) != SH3MOD_OK)
        return;
    SH3EvPatrolStart ev;
    memset(&ev, 0, sizeof(ev));
    ev.size = sizeof(ev);
    ev.patrol = info.patrol;
    if (Game().CareerArea(ev.area, sizeof(ev.area)) != SH3MOD_OK)
        strcpy(ev.area, "NULL");
    Raise(SH3EV_PATROL_START, &ev);
}
}
