// ModTunables.cpp -- the registry of named tunables (docs/modernization/MOD_API_STEP1_WORKPLAN.md WP6, design 11.3):
// constants of the game with a name, a type, the 1.4b default, a range and a class.  The game's table comes through
// GameAdapter::Tunables (ModGame.cpp in sh3.exe); the game reads a value with SH3MOD_TUNABLE (ModHooks.h).
//   - the player:  [ModTunables] <name>=<value> in communitypatches.ini, read at startup (also without mods); it
//                  wins over mods
//   - a mod:       SetTunable / GetTunable; of two mods the last set wins (logged)
//   - saves:       simulation tunables that differ from their default are recorded in the mods file (ModSave.cpp)
//                  and compared when the save is loaded, like the simulation mods
// Host side only.
#include "ModInternal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>

namespace sh3mod
{
int g_tunablesSet = 0;

namespace
{
enum { kDefault = -1, kPlayer = -2 };       // TunableState::setBy, else the mod's index

struct TunableState {
    double value;
    int setBy;
};
const TunableDef *s_defs = 0;
int s_count = 0;
std::vector<TunableState> s_state;

void Recount()                              // g_tunablesSet: the sites ask the host only while one is set
{
    int n = 0;
    for (size_t i = 0; i < s_state.size(); i++)
        n += s_state[i].setBy != kDefault;
    g_tunablesSet = n;
}

int Find(const char *name)
{
    for (int i = 0; i < s_count; i++)
        if (!_stricmp(s_defs[i].name, name))
            return i;
    return -1;
}

bool InRange(const TunableDef &d, double v)
{
    if (!(v == v) || v < d.minimum || v > d.maximum)
        return false;
    return d.type != kTunableInt || v == floor(v);
}

const char *SetterName(int setBy)
{
    if (setBy == kPlayer)
        return "[ModTunables]";
    if (setBy >= 0 && setBy < g_modCount)
        return g_mods[setBy].id;
    return "default";
}
} // namespace

void InitTunables(const char *ini)
{
    s_defs = Game().Tunables(&s_count);
    if (!s_defs)
        s_count = 0;
    s_state.assign((size_t)s_count, TunableState());
    for (int i = 0; i < s_count; i++) {
        s_state[i].value = s_defs[i].def;
        s_state[i].setBy = kDefault;
    }
    // The player's values: every key of [ModTunables].
    static char section[16384];
    DWORD n = GetPrivateProfileSectionA("ModTunables", section, sizeof(section), ini);
    for (const char *p = section; n && *p; p += strlen(p) + 1) {
        char line[256];
        _snprintf(line, sizeof(line) - 1, "%s", p);
        line[sizeof(line) - 1] = 0;
        char *eq = strchr(line, '=');
        if (line[0] == ';' || !eq)
            continue;
        *eq = 0;
        char *name = line, *value = eq + 1;
        while (*name == ' ' || *name == '\t')
            name++;
        for (char *e = name + strlen(name); e > name && (e[-1] == ' ' || e[-1] == '\t'); *--e = 0) {}
        char *semi = strchr(value, ';');
        if (semi)
            *semi = 0;
        int i = Find(name);
        char *end;
        double v = strtod(value, &end);
        while (*end == ' ' || *end == '\t')
            end++;
        if (i < 0)
            HostLog("[ModTunables] %s: no such tunable in this game", name);
        else if (end == value || *end || !InRange(s_defs[i], v))
            HostLog("[ModTunables] %s=%s ignored: allowed %g to %g%s", name, value, s_defs[i].minimum,
                    s_defs[i].maximum, s_defs[i].type == kTunableInt ? ", whole numbers" : "");
        else {
            s_state[i].value = v;
            s_state[i].setBy = kPlayer;
            HostLog("tunable %s = %g ([ModTunables]; default %g)", s_defs[i].name, v, s_defs[i].def);
        }
    }
    Recount();
}

bool TunablesFromIni(const char *ini)
{
    char probe[8];
    return GetPrivateProfileSectionA("ModTunables", probe, sizeof(probe), ini) > 0;
}

// What the game uses: the value the player or a mod set, else the site's own (def: the table's default for a constant,
// the file's value for a property such as the lightning's).
double TunableValue(int index, double def)
{
    return index >= 0 && index < (int)s_state.size() && s_state[index].setBy != kDefault ? s_state[index].value : def;
}

int SH3MOD_CALL Api_SetTunable(const char *name, double value)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!name)
        return ApiError(mod, "SetTunable", SH3MOD_E_INVALID);
    int i = Find(name);
    if (i < 0)
        return SH3MOD_E_NOTFOUND;
    const TunableDef &d = s_defs[i];
    TunableState &st = s_state[i];
    if (!d.presentation && !(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "SetTunable", SH3MOD_E_PRESENTATION);
    if (!d.presentation && !SimChangeAllowed())
        return SH3MOD_E_STATE;
    if (!InRange(d, value))
        return ApiError(mod, "SetTunable", SH3MOD_E_INVALID);
    if (st.setBy == kPlayer) {
        if (st.value != value)
            HostLog("tunable %s: '%s' wants %g; the player's %g ([ModTunables]) stays", d.name, mod->id, value,
                    st.value);
        return SH3MOD_E_REFUSED;
    }
    if (st.setBy >= 0 && st.setBy != mod->index && st.value != value)
        HostLog("tunable %s: '%s' sets %g over '%s''s %g", d.name, mod->id, value, SetterName(st.setBy), st.value);
    st.value = value;
    st.setBy = mod->index;
    Recount();
    char line[160];
    _snprintf(line, sizeof(line) - 1, "tunable %s = %g", d.name, value);
    line[sizeof(line) - 1] = 0;
    ModLog(mod, line);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetTunable(const char *name, double *value)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!name || !value)
        return ApiError(mod, "GetTunable", SH3MOD_E_INVALID);
    int i = Find(name);
    if (i < 0)
        return SH3MOD_E_NOTFOUND;
    *value = s_state[i].value;
    return SH3MOD_OK;
}

void SimTunableRecord(std::vector<std::pair<std::string, double> > *out)
{
    for (int i = 0; i < s_count; i++)
        if (!s_defs[i].presentation && s_state[i].value != s_defs[i].def)
            out->push_back(std::make_pair(std::string(s_defs[i].name), s_state[i].value));
}

// The value a simulation tunable has now, as a save records it (its default when it is not a simulation tunable
// of this game: then the save's value always differs).
bool CurrentSimTunable(const std::string &name, double *value)
{
    int i = Find(name.c_str());
    if (i < 0 || s_defs[i].presentation)
        return false;
    *value = s_state[i].value;
    return true;
}

void ReportTunables()
{
    for (int i = 0; i < s_count; i++)
        if (s_state[i].setBy != kDefault)
            HostLog("  tunable %s = %g (%s; default %g, %s)", s_defs[i].name, s_state[i].value,
                    SetterName(s_state[i].setBy), s_defs[i].def, s_defs[i].presentation ? "presentation" : "simulation");
}

// A refused mod: its values go back to the default (a player's value stays).
void ReleaseTunablesOf(ModRecord *mod)
{
    for (int i = 0; i < s_count; i++)
        if (s_state[i].setBy == mod->index) {
            s_state[i].value = s_defs[i].def;
            s_state[i].setBy = kDefault;
        }
    Recount();
}

void ShutdownTunables()
{
    s_state.clear();
    s_defs = 0;
    s_count = 0;
    g_tunablesSet = 0;
}
}
