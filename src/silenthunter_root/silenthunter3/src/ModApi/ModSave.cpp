// ModSave.cpp -- the save side file of the mod API (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP5, design
// section 13): the mods' save data (PutSaveData / GetSaveData), written next to every in-mission save as
// <folder>\<name>.sh3mods together with the list of the simulation mods, read back when that save is loaded; the
// warn-and-continue message when the simulation mods differ; SH3EV_SAVE_BEGIN / SAVE_WRITTEN / SAVE_LOADED.
// Host side only (no game header): the game reaches it through ModHooks.h, the message box through GameAdapter.
//
// The file, version 1, little-endian:
//   "SH3MODS\0"  u32 version (1)  u32 mod count
//   per mod:     u16 id length, id  u32 mod version  u32 flags (SH3MOD_AFFECTS_SIM, ...)  u32 block count
//     per block: u16 key length, key  u32 size, bytes
//   u32 tunable count
//   per tunable: u16 name length, name  f64 value    (the simulation tunables that differ from their default, WP6)
//   u32 FNV-1a of everything before it
// A block whose key starts with '@' is the host's own (a mod's keys can't): step 7's unit controls ("@controls") and
// unit data ("@unitdata") of that mod (ModUnits.cpp has their layout); step 5A's random streams ("@random",
// ModRandom.cpp).
// A mod is recorded when it affects the simulation or has save data.  A save without simulation mods, data and
// changed simulation tunables gets no file (and an older file of the same name goes).  The game's own delete of a save removes
// "<name>.*", so the file goes with its save.
#include "ModInternal.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace sh3mod
{
namespace
{
const unsigned kVersion = 1;
const sh3u32 kMaxBlock = 1u << 20;          // 1 MiB per block
const size_t kMaxModData = 4u << 20;        // 4 MiB per mod
const int kMaxKey = 63;
const unsigned kMaxRecords = 256, kMaxBlocks = 4096;
const long kMaxFile = 64L << 20;            // a larger file is not read

struct Block {
    std::string key;
    std::vector<unsigned char> bytes;
};
struct ModData {
    std::vector<Block> blocks;
    size_t total;
    ModData() : total(0) {}
};
ModData s_data[kMaxMods];                   // the running mission's save data, per loaded mod

// One mod as a save file records it.
struct Record {
    std::string id;
    sh3u32 version;
    sh3u32 flags;
    std::vector<Block> blocks;
};

typedef std::vector<std::pair<std::string, double> > TunableList;

// A load in progress: SaveLoading reads the file, the mission start (MissionSaveData) takes its data.
struct PendingLoad {
    bool active;
    std::string folder, name;
    sh3u32 flags;                           // SH3SAVE_*
    std::vector<Record> records;
    TunableList tunables;
};
PendingLoad s_load;
std::string s_loadedFolder, s_loadedName;   // the save of the running mission's SAVE_LOADED
sh3u32 s_loadedFlags = 0;

// The save being written (SaveBegin .. SaveEnd).
bool s_tmpWritten = false;                  // the temporary holds the new file

std::string SidePath(const char *folder, const char *name, const char *suffix)
{
    std::string p = folder;
    if (!p.empty() && p[p.size() - 1] != '\\' && p[p.size() - 1] != '/')
        p += '\\';
    p += name;
    p += ".sh3mods";
    p += suffix;
    for (size_t i = 0; i < p.size(); i++)
        if (p[i] == '/')
            p[i] = '\\';
    return p;
}

bool ValidKey(const char *key)
{
    size_t n = strlen(key);
    if (n == 0 || n > (size_t)kMaxKey)
        return false;
    for (size_t i = 0; i < n; i++) {
        char c = key[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
              c == '.'))
            return false;
    }
    return true;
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

// ---- writing
void Put16(std::vector<unsigned char> &out, unsigned v)
{
    out.push_back((unsigned char)v);
    out.push_back((unsigned char)(v >> 8));
}
void Put32(std::vector<unsigned char> &out, unsigned v)
{
    for (int i = 0; i < 4; i++)
        out.push_back((unsigned char)(v >> (8 * i)));
}
void PutF64(std::vector<unsigned char> &out, double v)
{
    unsigned char b[8];
    memcpy(b, &v, 8);                       // (little-endian on x86 and x64)
    out.insert(out.end(), b, b + 8);
}
void PutText(std::vector<unsigned char> &out, const std::string &s)
{
    Put16(out, (unsigned)s.size());
    out.insert(out.end(), s.begin(), s.end());
}

// The file for the running mission, or an empty vector when there is nothing to record.
std::vector<unsigned char> BuildFile()
{
    std::vector<unsigned char> out;
    unsigned count = 0;
    for (int i = 0; i < g_modCount; i++)
        if (g_mods[i].active && ((g_mods[i].info.flags & SH3MOD_AFFECTS_SIM) || !s_data[i].blocks.empty()))
            count++;
    TunableList tunables;
    SimTunableRecord(&tunables);
    if (!count && tunables.empty())
        return out;
    const char magic[8] = { 'S', 'H', '3', 'M', 'O', 'D', 'S', 0 };
    out.insert(out.end(), magic, magic + 8);
    Put32(out, kVersion);
    Put32(out, count);
    for (int i = 0; i < g_modCount; i++) {
        const ModRecord &m = g_mods[i];
        if (!m.active || (!(m.info.flags & SH3MOD_AFFECTS_SIM) && s_data[i].blocks.empty()))
            continue;
        PutText(out, m.id);
        Put32(out, m.info.version);
        Put32(out, m.info.flags);
        Put32(out, (unsigned)s_data[i].blocks.size());
        for (size_t b = 0; b < s_data[i].blocks.size(); b++) {
            const Block &blk = s_data[i].blocks[b];
            PutText(out, blk.key);
            Put32(out, (unsigned)blk.bytes.size());
            out.insert(out.end(), blk.bytes.begin(), blk.bytes.end());
        }
    }
    Put32(out, (unsigned)tunables.size());
    for (size_t i = 0; i < tunables.size(); i++) {
        PutText(out, tunables[i].first);
        PutF64(out, tunables[i].second);
    }
    Put32(out, Fnv1a(&out[0], out.size()));
    return out;
}

// ---- reading
struct Reader {
    const unsigned char *p, *end;
    bool ok;
    bool Need(size_t n)
    {
        if (!ok || (size_t)(end - p) < n)
            ok = false;
        return ok;
    }
    unsigned U16()
    {
        if (!Need(2))
            return 0;
        unsigned v = p[0] | (p[1] << 8);
        p += 2;
        return v;
    }
    unsigned U32()
    {
        if (!Need(4))
            return 0;
        unsigned v = p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
        p += 4;
        return v;
    }
    double F64()
    {
        double v = 0;
        if (!Need(8))
            return 0;
        memcpy(&v, p, 8);
        p += 8;
        return v;
    }
    std::string Text(unsigned maxLen)
    {
        unsigned n = U16();
        if (n == 0 || n > maxLen)
            ok = false;
        if (!Need(n))
            return std::string();
        std::string s((const char *)p, n);
        p += n;
        return s;
    }
};

// Parses a whole file; false (and *why) when it is not a version-1 mods file.
bool ParseFile(const std::vector<unsigned char> &file, std::vector<Record> *records, TunableList *tunables,
               const char **why)
{
    *why = "damaged";
    if (file.size() < 20 || memcmp(&file[0], "SH3MODS\0", 8) != 0) {
        *why = "not a mods file";
        return false;
    }
    size_t body = file.size() - 4;
    unsigned sum = file[body] | (file[body + 1] << 8) | (file[body + 2] << 16) | ((unsigned)file[body + 3] << 24);
    if (Fnv1a(&file[0], body) != sum)
        return false;
    Reader r = { &file[0] + 8, &file[0] + body, true };
    unsigned version = r.U32();
    if (version != kVersion) {
        *why = "a newer format";
        return false;
    }
    unsigned count = r.U32();
    if (count > kMaxRecords)
        return false;
    for (unsigned i = 0; i < count && r.ok; i++) {
        Record rec;
        rec.id = r.Text(kIdLen - 1);
        rec.version = r.U32();
        rec.flags = r.U32();
        unsigned blocks = r.U32();
        if (blocks > kMaxBlocks)
            return false;
        for (unsigned b = 0; b < blocks && r.ok; b++) {
            Block blk;
            blk.key = r.Text(kMaxKey);
            unsigned size = r.U32();
            if (size > kMaxBlock || !r.Need(size))
                return false;
            blk.bytes.assign(r.p, r.p + size);
            r.p += size;
            rec.blocks.push_back(blk);
        }
        records->push_back(rec);
    }
    unsigned nt = r.U32();
    if (nt > kMaxRecords * 4)
        return false;
    for (unsigned i = 0; i < nt && r.ok; i++) {
        std::string name = r.Text(127);
        double v = r.F64();
        tunables->push_back(std::make_pair(name, v));
    }
    return r.ok && r.p == r.end;
}

bool ReadWholeFile(const std::string &path, std::vector<unsigned char> *out, bool *exists)
{
    *exists = false;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    *exists = true;
    bool ok = fseek(f, 0, SEEK_END) == 0;
    long size = ok ? ftell(f) : -1;
    ok = ok && size >= 0 && size <= kMaxFile && fseek(f, 0, SEEK_SET) == 0;
    if (ok) {
        out->resize((size_t)size);
        ok = size == 0 || fread(&(*out)[0], 1, (size_t)size, f) == (size_t)size;
    }
    fclose(f);
    return ok;
}

bool WriteWholeFile(const std::string &path, const std::vector<unsigned char> &bytes)
{
    FILE *f = fopen(path.c_str(), "wb");
    if (!f)
        return false;
    bool ok = fwrite(&bytes[0], 1, bytes.size(), f) == bytes.size();
    if (fflush(f) != 0)
        ok = false;
    if (fclose(f) != 0)
        ok = false;
    if (!ok)
        DeleteFileA(path.c_str());
    return ok;
}

ModRecord *ActiveMod(const std::string &id)
{
    for (int i = 0; i < g_modCount; i++)
        if (g_mods[i].active && !_stricmp(g_mods[i].id, id.c_str()))
            return &g_mods[i];
    return 0;
}

void Append(std::string &list, const std::string &item)
{
    if (!list.empty())
        list += ", ";
    list += item;
}

// The simulation mods of the save against those loaded now: logs each difference; true when there is one.
bool CompareSimulationMods(const std::vector<Record> &saved, const TunableList &savedTunables, std::string *summary)
{
    std::string missing, added, changed, tunables;
    char buf[200];
    for (size_t i = 0; i < saved.size(); i++) {
        const Record &r = saved[i];
        if (!(r.flags & SH3MOD_AFFECTS_SIM))
            continue;
        ModRecord *m = ActiveMod(r.id);
        if (!m || !(m->info.flags & SH3MOD_AFFECTS_SIM)) {
            _snprintf(buf, sizeof(buf) - 1, "%s %u", r.id.c_str(), r.version);
            buf[sizeof(buf) - 1] = 0;
            HostLog("save: simulation mod '%s' version %u is not loaded (or no longer affects the simulation)",
                    r.id.c_str(), r.version);
            Append(missing, buf);
        } else if (m->info.version != r.version) {
            _snprintf(buf, sizeof(buf) - 1, "%s %u -> %u", r.id.c_str(), r.version, m->info.version);
            buf[sizeof(buf) - 1] = 0;
            HostLog("save: simulation mod '%s' was version %u, version %u is loaded", r.id.c_str(), r.version,
                    m->info.version);
            Append(changed, buf);
        }
    }
    for (int i = 0; i < g_modCount; i++) {
        const ModRecord &m = g_mods[i];
        if (!m.active || !(m.info.flags & SH3MOD_AFFECTS_SIM))
            continue;
        bool found = false;
        for (size_t k = 0; k < saved.size() && !found; k++)
            found = (saved[k].flags & SH3MOD_AFFECTS_SIM) && !_stricmp(saved[k].id.c_str(), m.id);
        if (!found) {
            HostLog("save: simulation mod '%s' version %u was not loaded when the save was made", m.id, m.info.version);
            Append(added, m.id);
        }
    }
    // the simulation tunables (WP6): the save's values against the values now (a name not in the save had its default)
    TunableList now;
    SimTunableRecord(&now);
    for (size_t i = 0; i < savedTunables.size(); i++) {
        double v;
        if (!CurrentSimTunable(savedTunables[i].first, &v)) {
            HostLog("save: tunable %s was %g; this game has no such simulation tunable", savedTunables[i].first.c_str(),
                    savedTunables[i].second);
            _snprintf(buf, sizeof(buf) - 1, "%s %g -> none", savedTunables[i].first.c_str(), savedTunables[i].second);
        } else if (v != savedTunables[i].second) {
            HostLog("save: tunable %s was %g, it is %g now", savedTunables[i].first.c_str(), savedTunables[i].second, v);
            _snprintf(buf, sizeof(buf) - 1, "%s %g -> %g", savedTunables[i].first.c_str(), savedTunables[i].second, v);
        } else
            continue;
        buf[sizeof(buf) - 1] = 0;
        Append(tunables, buf);
    }
    for (size_t i = 0; i < now.size(); i++) {
        bool found = false;
        for (size_t k = 0; k < savedTunables.size() && !found; k++)
            found = !_stricmp(savedTunables[k].first.c_str(), now[i].first.c_str());
        if (found)
            continue;
        HostLog("save: tunable %s had its default, it is %g now", now[i].first.c_str(), now[i].second);
        _snprintf(buf, sizeof(buf) - 1, "%s default -> %g", now[i].first.c_str(), now[i].second);
        buf[sizeof(buf) - 1] = 0;
        Append(tunables, buf);
    }
    if (missing.empty() && added.empty() && changed.empty() && tunables.empty())
        return false;
    *summary = "This save was made with a different set of simulation mods or tunables; the mission may not play on "
               "as it was saved.";
    if (!missing.empty())
        *summary += " Not loaded: " + missing + ".";
    if (!added.empty())
        *summary += " New: " + added + ".";
    if (!changed.empty())
        *summary += " Changed: " + changed + ".";
    if (!tunables.empty())
        *summary += " Tunables: " + tunables + ".";
    if (summary->size() > 300)
        *summary = summary->substr(0, 297) + "...";
    return true;
}

void RaiseSave(int eventId, const char *folder, const char *name, sh3u32 flags)
{
    if (!g_eventHandlers[eventId])
        return;
    SH3EvSave ev = { sizeof(SH3EvSave), folder, name, flags };
    Raise(eventId, &ev);
}

void ClearData()
{
    for (int i = 0; i < kMaxMods; i++) {
        s_data[i].blocks.clear();
        s_data[i].total = 0;
    }
}
} // namespace

// ------------------------------------------------------------------------------------------- the API
int SH3MOD_CALL Api_PutSaveData(const char *key, const void *data, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!key || !ValidKey(key) || (size && !data) || size > kMaxBlock)
        return ApiError(mod, "PutSaveData", SH3MOD_E_INVALID);
    ModData &d = s_data[mod->index];
    size_t at = d.blocks.size();
    for (size_t i = 0; i < d.blocks.size(); i++)
        if (d.blocks[i].key == key)
            at = i;
    size_t old = at < d.blocks.size() ? d.blocks[at].bytes.size() : 0;
    if (d.total - old + size > kMaxModData)
        return ApiError(mod, "PutSaveData", SH3MOD_E_INVALID);
    if (!size) {
        if (at < d.blocks.size())
            d.blocks.erase(d.blocks.begin() + at);
    } else {
        if (at == d.blocks.size()) {
            d.blocks.push_back(Block());
            d.blocks.back().key = key;
        }
        const unsigned char *p = (const unsigned char *)data;
        d.blocks[at].bytes.assign(p, p + size);
    }
    d.total = d.total - old + size;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetSaveData(const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!key || !size)
        return ApiError(mod, "GetSaveData", SH3MOD_E_INVALID);
    if (key[0] == '@') {                    // (the host's own blocks, step 7)
        *size = 0;
        return SH3MOD_E_NOTFOUND;
    }
    const ModData &d = s_data[mod->index];
    for (size_t i = 0; i < d.blocks.size(); i++) {
        if (d.blocks[i].key != key)
            continue;
        sh3u32 n = (sh3u32)d.blocks[i].bytes.size();
        *size = n;
        if (!buffer)
            return SH3MOD_OK;
        if (bufferSize < n)
            return ApiError(mod, "GetSaveData", SH3MOD_E_INVALID);
        memcpy(buffer, &d.blocks[i].bytes[0], n);
        return SH3MOD_OK;
    }
    *size = 0;
    return SH3MOD_E_NOTFOUND;
}

// ------------------------------------------------------------------------------------------- the game's hooks
void SaveBegin(const char *folder, const char *name)
{
    s_tmpWritten = false;
    if (!folder || !name)
        return;
    RaiseSave(SH3EV_SAVE_BEGIN, folder, name, 0);
    UnitsSaveBegin();                       // (step 7: the host's blocks, after the mods put theirs)
    RandomSaveBegin();                      // (step 5A)
    std::vector<unsigned char> file = BuildFile();
    if (file.empty())
        return;
    std::string tmp = SidePath(folder, name, ".tmp");
    s_tmpWritten = WriteWholeFile(tmp, file);
    if (!s_tmpWritten)
        HostLog("save '%s': the mods file %s could not be written", name, tmp.c_str());
}

void SaveEnd(const char *folder, const char *name, bool saved)
{
    if (!folder || !name)
        return;
    std::string tmp = SidePath(folder, name, ".tmp"), final = SidePath(folder, name, "");
    if (!saved) {
        if (s_tmpWritten)
            DeleteFileA(tmp.c_str());
        s_tmpWritten = false;
        return;
    }
    if (s_tmpWritten) {
        if (!MoveFileExA(tmp.c_str(), final.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            HostLog("save '%s': the mods file could not be put in place (error %lu); the save has none", name,
                    GetLastError());
            DeleteFileA(tmp.c_str());
            DeleteFileA(final.c_str());
        } else {
            HostLog("save '%s': mods file written", name);
        }
    } else {
        // nothing to record (or the write failed): an older file of this name belongs to the save it replaced
        DeleteFileA(final.c_str());
    }
    s_tmpWritten = false;
    RaiseSave(SH3EV_SAVE_WRITTEN, folder, name, 0);
}

void SaveLoading(const char *folder, const char *name)
{
    s_load.active = false;
    s_load.records.clear();
    s_load.tunables.clear();
    if (!folder || !name)
        return;
    s_load.active = true;
    g_replaying = true;                     // the game now replays the save's history (EvMission ends it)
    s_load.folder = folder;
    s_load.name = name;
    s_load.flags = 0;
    std::string path = SidePath(folder, name, "");
    std::vector<unsigned char> file;
    bool exists;
    const char *why = 0;
    if (!ReadWholeFile(path, &file, &exists)) {
        s_load.flags |= SH3SAVE_NO_RECORD;
        if (exists)
            HostLog("save '%s': the mods file %s could not be read", name, path.c_str());
    } else if (!ParseFile(file, &s_load.records, &s_load.tunables, &why)) {
        s_load.records.clear();
        s_load.tunables.clear();
        s_load.flags |= SH3SAVE_NO_RECORD;
        HostLog("save '%s': the mods file %s is %s; its data is not used", name, path.c_str(), why);
    }
    std::string summary;
    if (CompareSimulationMods(s_load.records, s_load.tunables, &summary)) {
        s_load.flags |= SH3SAVE_MODS_DIFFER;
        HostLog("save '%s': loaded with a different set of simulation mods or tunables (warned)", name);
        Game().ShowMessage(summary.c_str());
    }
}

bool MissionSaveData(int gameMode)
{
    ClearData();
    if (!g_inMission) {
        s_load.active = false;
        s_load.records.clear();
        return false;
    }
    bool fromSave = gameMode == SH3GM_SINGLE_MISSION_SAVE || gameMode == SH3GM_CAREER_SAVE;
    bool loaded = s_load.active && fromSave;
    if (loaded) {
        for (size_t i = 0; i < s_load.records.size(); i++) {
            const Record &r = s_load.records[i];
            ModRecord *m = ActiveMod(r.id);
            if (!m) {
                if (!r.blocks.empty())
                    HostLog("save '%s': the data of '%s' is dropped (the mod is not loaded)", s_load.name.c_str(),
                            r.id.c_str());
                continue;
            }
            ModData &d = s_data[m->index];
            d.blocks = r.blocks;
            for (size_t b = 0; b < d.blocks.size(); b++)
                d.total += d.blocks[b].bytes.size();
        }
        s_loadedFolder = s_load.folder;
        s_loadedName = s_load.name;
        s_loadedFlags = s_load.flags;
    }
    s_load.active = false;
    s_load.records.clear();
    return loaded;
}

void RaiseSaveLoaded()
{
    RaiseSave(SH3EV_SAVE_LOADED, s_loadedFolder.c_str(), s_loadedName.c_str(), s_loadedFlags);
}

// ---- the host's blocks (step 7)
void PutHostBlock(ModRecord *mod, const char *key, const std::vector<unsigned char> &bytes)
{
    if (!mod || mod->index < 0 || mod->index >= kMaxMods || !key || key[0] != '@')
        return;
    ModData &d = s_data[mod->index];
    for (size_t i = 0; i < d.blocks.size(); i++)
        if (d.blocks[i].key == key) {
            d.total -= d.blocks[i].bytes.size();
            d.blocks.erase(d.blocks.begin() + i);
            break;
        }
    if (bytes.empty())
        return;
    d.blocks.push_back(Block());
    d.blocks.back().key = key;
    d.blocks.back().bytes = bytes;
    d.total += bytes.size();
}

bool TakeHostBlock(ModRecord *mod, const char *key, std::vector<unsigned char> *out)
{
    out->clear();
    if (!mod || mod->index < 0 || mod->index >= kMaxMods || !key || key[0] != '@')
        return false;
    ModData &d = s_data[mod->index];
    for (size_t i = 0; i < d.blocks.size(); i++)
        if (d.blocks[i].key == key) {
            out->swap(d.blocks[i].bytes);
            d.total -= out->size();
            d.blocks.erase(d.blocks.begin() + i);
            return true;
        }
    return false;
}

void PutU16(std::vector<unsigned char> &out, unsigned v) { Put16(out, v); }
void PutU32(std::vector<unsigned char> &out, unsigned v) { Put32(out, v); }
void PutF32(std::vector<unsigned char> &out, float v)
{
    unsigned b;
    memcpy(&b, &v, 4);
    Put32(out, b);
}
void PutF64Le(std::vector<unsigned char> &out, double v) { PutF64(out, v); }

bool ByteReader::Bytes(void *out, size_t n)
{
    if (!ok || (size_t)(end - p) < n) {
        ok = false;
        return false;
    }
    if (n)
        memcpy(out, p, n);
    p += n;
    return true;
}
unsigned ByteReader::U16()
{
    unsigned char b[2] = { 0, 0 };
    Bytes(b, 2);
    return b[0] | (b[1] << 8);
}
unsigned ByteReader::U32()
{
    unsigned char b[4] = { 0, 0, 0, 0 };
    Bytes(b, 4);
    return b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24);
}
float ByteReader::F32()
{
    unsigned u = U32();
    float f;
    memcpy(&f, &u, 4);
    return f;
}
double ByteReader::F64()
{
    double v = 0;
    Bytes(&v, 8);
    return v;
}

void ReleaseSaveDataOf(ModRecord *mod)
{
    if (mod && mod->index >= 0 && mod->index < kMaxMods) {
        s_data[mod->index].blocks.clear();
        s_data[mod->index].total = 0;
    }
}

void ShutdownSaveData()
{
    ClearData();
    s_load.active = false;
    s_load.records.clear();
}
}
