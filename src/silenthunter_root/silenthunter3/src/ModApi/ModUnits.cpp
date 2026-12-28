// ModUnits.cpp -- AI unit control, the unit details query and per-unit data (docs/modernization/
// MOD_API_STEP7_WORKPLAN.md WP1).  Host side: who controls which unit and how, the checks of the API calls, the
// controls' end, the save side file's "@controls" and "@unitdata" blocks.  The simulation (SH3Sim's cmdr_AIShip)
// reads a unit's controls through the DLL link (ModFilterHooks.h's SH3MOD_UNIT_CONTROL) and reports an order's
// arrival and a leader's takeover; the game's adapter checks a unit, changes the leader of a group that is not in
// the 3D scene (a spawned group's leader changes in the simulation: a leader request, SH3MOD_UC_LEADER_NOW) and
// answers the details.  Compiled only with SH3MOD_ENABLED.
//
// "@controls": u32 count, per control: u32 unit, u32 flags, f32 throttle, f32 rudder, f32 order speed, f32 order
//              radius, f64 order x, f64 order z, u32 previous leader
// "@unitdata": u32 count, per value: u32 unit, u16 key length, key, u32 size, bytes
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3ModUnitControl
#include <math.h>
#include <string.h>
#include <string>
#include <vector>

namespace sh3mod
{
int g_unitControls = 0;
int g_unitCommands = 0;

namespace
{
const sh3u32 kControls03 = SH3UC_HOLD | SH3UC_WEAPONS_HOLD | SH3UC_ORDER | SH3UC_LEADER;   // the "@controls" block's
const sh3u32 kControls08 = SH3UC_GUNS | SH3UC_FLY;                                      // the "@controls8" block's
const sh3u32 kAllControls = kControls03 | kControls08;
const size_t kMaxControls = 4096;
const sh3u32 kMaxUnitValue = 4096;
const size_t kMaxUnitDataPerMod = 256u << 10;
const unsigned kMaxUnitValues = 65536;
const int kMaxKey = 63;

struct Control {
    SH3Unit unit;
    ModRecord *mod;
    SH3ModUnitControl c;
    SH3Unit previousLeader;
};
std::vector<Control> s_controls;

struct UnitValue {
    SH3Unit unit;
    std::string key;
    std::vector<unsigned char> bytes;
};
std::vector<UnitValue> s_unitData[kMaxMods];
size_t s_unitDataTotal[kMaxMods];

std::vector<SH3Unit> s_leaderRequests;      // units the simulation is to make their group's leader (any owner)

void Count() { g_unitControls = (int)(s_controls.size() + s_leaderRequests.size()); }

// 5E E2: the AI commands, one-shot; a unit's commander takes them at its next step (SH3MOD_UNIT_COMMAND), in order.
// One that waits kCommandFrames frames of running game time (the unit is not in the 3D scene) is dropped.
struct Command {
    SH3Unit unit;
    ModRecord *mod;
    SH3ModUnitCommand c;
    int age;
};
std::vector<Command> s_commands;
const size_t kMaxCommands = 256;
const int kCommandFrames = 8;
void CountCommands() { g_unitCommands = (int)s_commands.size(); }

int FindRequest(SH3Unit unit)
{
    for (size_t i = 0; i < s_leaderRequests.size(); i++)
        if (s_leaderRequests[i] == unit)
            return (int)i;
    return -1;
}

void CancelRequest(SH3Unit unit)
{
    int k = FindRequest(unit);
    if (k >= 0) {
        s_leaderRequests.erase(s_leaderRequests.begin() + k);
        Count();
    }
}

// The unit to lead its group: at once when it is not in the 3D scene, else by the simulation at its next step.
int NewLeader(SH3Unit unit, SH3Unit *previous)
{
    int r = Game().SetGroupLeader(unit, previous);
    if (r == SH3MOD_DEFAULT) {
        if (FindRequest(unit) < 0)
            s_leaderRequests.push_back(unit);
        Count();
        return SH3MOD_OK;
    }
    return r;
}

int FindControl(SH3Unit unit)
{
    for (size_t i = 0; i < s_controls.size(); i++)
        if (s_controls[i].unit == unit)
            return (int)i;
    return -1;
}

bool Finite(double v) { return v == v && v - v == 0.0; }

bool ValidKey(const char *key)              // as the save data's keys (ModSave.cpp)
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

// The checks of a unit action: the caller, the state, the unit, its owner.  SH3MOD_OK with *out the caller.
int ActionPrologue(const char *fn, SH3Unit unit, ModRecord **out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    *out = mod;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, fn, SH3MOD_E_PRESENTATION);
    if (unit == SH3_NO_UNIT)
        return ApiError(mod, fn, SH3MOD_E_INVALID);
    int r = Game().ControlCheck(unit);
    if (r != SH3MOD_OK)
        return r;                           // (answers about the unit, not errors of the mod)
    int i = FindControl(unit);
    if (i >= 0 && s_controls[i].mod != mod) {
        HostLog("unit %08x: '%s' controls it; %s of '%s' refused", unit, s_controls[i].mod->id, fn, mod->id);
        return ApiError(mod, fn, SH3MOD_E_REFUSED);
    }
    if (i < 0 && s_controls.size() >= kMaxControls)
        return ApiError(mod, fn, SH3MOD_E_INVALID);
    return SH3MOD_OK;
}

// The unit's entry, made for `mod` when it has none (after ActionPrologue).
Control &Entry(SH3Unit unit, ModRecord *mod)
{
    int i = FindControl(unit);
    if (i < 0) {
        Control c;
        memset(&c, 0, sizeof(c));
        c.unit = unit;
        c.mod = mod;
        s_controls.push_back(c);
        Count();
        HostLog("unit %08x: controlled by '%s'", unit, mod->id);
        return s_controls.back();
    }
    return s_controls[i];
}

void EraseIfEmpty(SH3Unit unit)
{
    int i = FindControl(unit);
    if (i >= 0 && !s_controls[i].c.flags) {
        HostLog("unit %08x: released by '%s'", unit, s_controls[i].mod->id);
        s_controls.erase(s_controls.begin() + i);
        Count();
    }
}

void RaiseEnded(ModRecord *mod, SH3Unit unit, sh3u32 flags, int reason)
{
    SH3EvUnitControlEnded ev = { sizeof(SH3EvUnitControlEnded), unit, flags, reason };
    RaiseTo(mod, SH3EV_UNIT_CONTROL_ENDED, &ev);
}

// A unit that is gone from the mission: its values go.
bool UnitExists(SH3Unit unit)
{
    SH3UnitInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    return Game().GetUnit(unit, &info) == SH3MOD_OK;
}

void DropUnitData(int m, size_t i)
{
    s_unitDataTotal[m] -= s_unitData[m][i].bytes.size();
    s_unitData[m].erase(s_unitData[m].begin() + i);
}

std::vector<std::pair<SH3Unit, int> > s_aiStates;   // SH3EV_AI_STATE: the state last raised per unit (sorted)

void ClearAll()
{
    s_aiStates.clear();
    s_commands.clear();
    CountCommands();
    s_controls.clear();
    s_leaderRequests.clear();
    Count();
    for (int m = 0; m < kMaxMods; m++) {
        s_unitData[m].clear();
        s_unitDataTotal[m] = 0;
    }
}

void ParseControls(ModRecord *mod, const std::vector<unsigned char> &b)
{
    ByteReader r = { b.empty() ? 0 : &b[0], b.empty() ? 0 : &b[0] + b.size(), true };
    unsigned n = r.U32();
    int restored = 0;
    for (unsigned i = 0; i < n && r.ok && s_controls.size() < kMaxControls; i++) {
        Control c;
        memset(&c, 0, sizeof(c));
        c.mod = mod;
        c.unit = r.U32();
        c.c.flags = r.U32() & kControls03;
        c.c.throttle = r.F32();
        c.c.rudder = r.F32();
        c.c.orderSpeed = r.F32();
        c.c.orderRadius = r.F32();
        c.c.orderX = r.F64();
        c.c.orderZ = r.F64();
        c.previousLeader = r.U32();
        // (the checks of the API calls: a damaged or edited block restores nothing the calls would refuse)
        if (!r.ok || c.unit == SH3_NO_UNIT || !c.c.flags || FindControl(c.unit) >= 0 || !Finite(c.c.throttle) ||
            !Finite(c.c.rudder) || !Finite(c.c.orderSpeed) || !Finite(c.c.orderRadius) || !Finite(c.c.orderX) ||
            !Finite(c.c.orderZ))
            continue;
        if ((c.c.flags & SH3UC_HOLD) && (c.c.throttle < -1.0f || c.c.throttle > 1.0f || c.c.rudder < -1.0f ||
                                         c.c.rudder > 1.0f))
            continue;
        if ((c.c.flags & SH3UC_ORDER) && (c.c.orderSpeed <= 0.0f || c.c.orderSpeed > 100.0f ||
                                          c.c.orderRadius < 50.0f || c.c.orderRadius > 1.0e6f))
            continue;
        if (Game().ControlCheck(c.unit) != SH3MOD_OK)
            continue;
        s_controls.push_back(c);
        restored++;
        // a leader control: the group is led by the unit again (the host's request: the game's save may not keep
        // a change the simulation made; when it does, nothing happens)
        SH3UnitInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        if ((c.c.flags & SH3UC_LEADER) && Game().GetUnit(c.unit, &info) == SH3MOD_OK && info.groupLeader != c.unit &&
            info.groupLeader != SH3_NO_UNIT && Game().ControlCheck(c.unit) == SH3MOD_OK) {
            SH3Unit was = SH3_NO_UNIT;
            NewLeader(c.unit, &was);
        }
    }
    Count();
    if (restored || !r.ok)
        HostLog("save: %d unit control(s) of '%s' restored%s", restored, mod->id, r.ok ? "" : " (the block is damaged)");
}

// An aircraft for UnitFlyTo: in the mission, not destroyed, an aircraft's type (SH3UnitInfo.type 300..399).
int AircraftCheck(SH3Unit unit)
{
    SH3UnitInfo info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (Game().GetUnit(unit, &info) != SH3MOD_OK || (info.flags & SH3UF_SUNK))
        return SH3MOD_E_NOTFOUND;
    return info.type >= 300 && info.type < 400 ? SH3MOD_OK : SH3MOD_E_UNSUPPORTED;
}

// The 0.8 controls (5E E2: SH3UC_GUNS, SH3UC_FLY), a block of their own so the "@controls" block stays as 0.3 wrote
// it.  Taken after "@controls": a gun target joins the unit's entry from there.
void ParseControls08(ModRecord *mod, const std::vector<unsigned char> &b)
{
    ByteReader r = { b.empty() ? 0 : &b[0], b.empty() ? 0 : &b[0] + b.size(), true };
    unsigned n = r.U32();
    int restored = 0;
    for (unsigned i = 0; i < n && r.ok; i++) {
        SH3Unit unit = r.U32();
        sh3u32 flags = r.U32() & kControls08;
        SH3Unit gunTarget = r.U32();
        double x = r.F64(), z = r.F64();
        float speed = r.F32(), radius = r.F32(), altitude = r.F32();
        if (!r.ok || unit == SH3_NO_UNIT || !flags || flags == kControls08)
            continue;
        int k = FindControl(unit);
        if (flags == SH3UC_GUNS) {
            if (gunTarget == SH3_NO_UNIT || gunTarget == unit || Game().ControlCheck(unit) != SH3MOD_OK ||
                (k >= 0 && s_controls[k].mod != mod) || (k < 0 && s_controls.size() >= kMaxControls))
                continue;
        } else {
            if (!Finite(x) || !Finite(z) || !Finite(speed) || !Finite(radius) || !Finite(altitude) || speed <= 0.0f ||
                speed > 1000.0f || radius < 50.0f || radius > 1.0e6f || altitude < 1.0f || altitude > 15000.0f ||
                k >= 0 || s_controls.size() >= kMaxControls || AircraftCheck(unit) != SH3MOD_OK)
                continue;
        }
        if (k < 0) {
            Control c;
            memset(&c, 0, sizeof(c));
            c.unit = unit;
            c.mod = mod;
            s_controls.push_back(c);
            k = (int)s_controls.size() - 1;
        }
        Control &c = s_controls[k];
        c.c.flags |= flags;
        if (flags == SH3UC_GUNS) {
            c.c.gunTarget = gunTarget;
        } else {
            c.c.orderX = x;
            c.c.orderZ = z;
            c.c.orderSpeed = speed;
            c.c.orderRadius = radius;
            c.c.orderAltitude = altitude;
        }
        restored++;
    }
    Count();
    if (restored || !r.ok)
        HostLog("save: %d gun target / flight control(s) of '%s' restored%s", restored, mod->id,
                r.ok ? "" : " (the block is damaged)");
}

void ParseUnitData(ModRecord *mod, const std::vector<unsigned char> &b)
{
    ByteReader r = { b.empty() ? 0 : &b[0], b.empty() ? 0 : &b[0] + b.size(), true };
    unsigned n = r.U32();
    int m = mod->index;
    for (unsigned i = 0; i < n && i < kMaxUnitValues && r.ok; i++) {
        UnitValue v;
        v.unit = r.U32();
        unsigned kn = r.U16();
        if (!kn || kn > (unsigned)kMaxKey)
            break;
        char key[kMaxKey + 1];
        r.Bytes(key, kn);
        key[kn] = 0;
        unsigned size = r.U32();
        if (!r.ok || size == 0 || size > kMaxUnitValue || s_unitDataTotal[m] + size > kMaxUnitDataPerMod)
            break;
        v.bytes.resize(size);
        if (!r.Bytes(&v.bytes[0], size) || !ValidKey(key) || v.unit == SH3_NO_UNIT)
            break;
        v.key = key;
        s_unitDataTotal[m] += size;
        s_unitData[m].push_back(v);
    }
}
} // namespace

// ------------------------------------------------------------------------------------------- the API: unit actions
// ------------------------------------------------------------------------------------------- 5E E2: the AI actions
namespace
{
// The checks of an AI command (as ActionPrologue's, without taking the unit): SH3MOD_OK with *out the caller and *info
// the unit's.  aircraft: the command is an aircraft's (else a ship's).
int CommandPrologue(const char *fn, SH3Unit unit, bool aircraft, ModRecord **out, SH3UnitInfo *info)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    *out = mod;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, fn, SH3MOD_E_PRESENTATION);
    if (unit == SH3_NO_UNIT)
        return ApiError(mod, fn, SH3MOD_E_INVALID);
    memset(info, 0, sizeof(*info));
    info->size = sizeof(*info);
    if (Game().GetUnit(unit, info) != SH3MOD_OK || (info->flags & SH3UF_SUNK))
        return SH3MOD_E_NOTFOUND;
    if (aircraft) {
        if (info->type < 300 || info->type >= 400)
            return SH3MOD_E_UNSUPPORTED;
    } else {
        int r = Game().ControlCheck(unit);
        if (r != SH3MOD_OK)
            return r;
    }
    int i = FindControl(unit);
    if (i >= 0 && s_controls[i].mod != mod) {
        HostLog("unit %08x: '%s' controls it; %s of '%s' refused", unit, s_controls[i].mod->id, fn, mod->id);
        return ApiError(mod, fn, SH3MOD_E_REFUSED);
    }
    if (s_commands.size() >= kMaxCommands) {
        HostLog("%s of '%s': %u commands wait already", fn, mod->id, (unsigned)s_commands.size());
        return ApiError(mod, fn, SH3MOD_E_INVALID);
    }
    return SH3MOD_OK;
}

int Queue(ModRecord *mod, SH3Unit unit, const SH3ModUnitCommand &c)
{
    Command q = { unit, mod, c, 0 };
    s_commands.push_back(q);
    CountCommands();
    return SH3MOD_OK;
}

SH3ModUnitCommand NewCommand(int kind)
{
    SH3ModUnitCommand c;
    memset(&c, 0, sizeof(c));
    c.kind = kind;
    return c;
}
}

int SH3MOD_CALL Api_UnitSetTarget(SH3Unit unit, SH3Unit target)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitSetTarget", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (target == SH3_NO_UNIT || target == unit)
        return ApiError(mod, "UnitSetTarget", SH3MOD_E_INVALID);
    if (!UnitExists(target))
        return SH3MOD_E_NOTFOUND;
    SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_TARGET);
    c.target = target;
    return Queue(mod, unit, c);
}

int SH3MOD_CALL Api_UnitDropCharges(SH3Unit unit, float depth)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitDropCharges", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (!Finite(depth) || depth <= 0.0f)
        return ApiError(mod, "UnitDropCharges", SH3MOD_E_INVALID);
    SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_DROP_CHARGES);
    c.depth = depth;
    return Queue(mod, unit, c);
}

int SH3MOD_CALL Api_UnitThrowCharges(SH3Unit unit, float depth, float range)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitThrowCharges", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (!Finite(depth) || depth <= 0.0f || !Finite(range) || range <= 0.0f)
        return ApiError(mod, "UnitThrowCharges", SH3MOD_E_INVALID);
    SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_THROW_CHARGES);
    c.depth = depth;
    c.range = range;
    return Queue(mod, unit, c);
}

int SH3MOD_CALL Api_UnitFireHedgehog(SH3Unit unit)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitFireHedgehog", unit, false, &mod, &info);
    return r != SH3MOD_OK ? r : Queue(mod, unit, NewCommand(SH3MOD_CMD_HEDGEHOG));
}

int SH3MOD_CALL Api_UnitStarShell(SH3Unit unit, double x, double z)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitStarShell", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (!Finite(x) || !Finite(z))
        return ApiError(mod, "UnitStarShell", SH3MOD_E_INVALID);
    SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_STAR_SHELL);
    c.x = x;
    c.z = z;
    return Queue(mod, unit, c);
}

int SH3MOD_CALL Api_UnitLeaveFormation(SH3Unit unit)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitLeaveFormation", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (info.groupLeader == SH3_NO_UNIT)
        return ApiError(mod, "UnitLeaveFormation", SH3MOD_E_INVALID);
    return Queue(mod, unit, NewCommand(SH3MOD_CMD_LEAVE_FORMATION));
}

int SH3MOD_CALL Api_UnitReleaseBombs(SH3Unit unit, sh3i32 count)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitReleaseBombs", unit, true, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (count < 0)
        return ApiError(mod, "UnitReleaseBombs", SH3MOD_E_INVALID);
    SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_RELEASE_BOMBS);
    c.count = count;
    return Queue(mod, unit, c);
}

namespace
{
bool ValidOrder(const SH3AIOrderEntry &o)
{
    bool speed = Finite(o.speed) && o.speed > 0.0f && o.speed <= 100.0f;
    bool side = Finite(o.side) && o.side >= -1.0f && o.side <= 1.0f;
    bool at = Finite(o.x) && Finite(o.z);
    switch (o.kind) {
    case SH3AO_GO:
        return speed && side && at && Finite(o.value) && o.value >= 50.0f && o.value <= 1.0e6f;
    case SH3AO_STAR_SHELL:
        return at;
    case SH3AO_ATTACK_RUN:
        return Finite(o.value) && o.value >= -1.0f && o.value <= 1.0f;
    case SH3AO_STATION:
        return Finite(o.value) && o.value > 0.0f && o.value <= 1.0e6f;
    case SH3AO_ZIGZAG:
        return speed && side && o.side != 0.0f && Finite(o.value) && o.value > 0.0f && o.value <= 1.0e6f;
    case SH3AO_FOLLOW:
        return true;
    }
    return false;
}
}

int SH3MOD_CALL Api_UnitOrders(SH3Unit unit, const SH3AIOrderEntry *orders, sh3i32 count, sh3u32 flags)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("UnitOrders", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    const sh3i32 kMaxOrders = 16;
    if (count < 0 || count > kMaxOrders || (count && !orders) || (flags & ~(sh3u32)SH3AO_APPEND))
        return ApiError(mod, "UnitOrders", SH3MOD_E_INVALID);
    for (sh3i32 i = 0; i < count; i++)
        if (!ValidOrder(orders[i]))
            return ApiError(mod, "UnitOrders", SH3MOD_E_INVALID);
    bool replace = !(flags & SH3AO_APPEND);
    size_t need = count ? (size_t)count : 1;
    if (!count && !replace)
        return SH3MOD_OK;                   // (nothing to add)
    if (s_commands.size() + need > kMaxCommands) {
        HostLog("UnitOrders of '%s': %u commands wait already", mod->id, (unsigned)s_commands.size());
        return ApiError(mod, "UnitOrders", SH3MOD_E_INVALID);
    }
    if (!count) {
        SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_ORDER);
        c.count = SH3MOD_ORDER_REPLACE;     // (no order: the list is cleared)
        return Queue(mod, unit, c);
    }
    for (sh3i32 i = 0; i < count; i++) {
        SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_ORDER);
        c.count = orders[i].kind | (i == 0 && replace ? SH3MOD_ORDER_REPLACE : 0);
        c.depth = orders[i].speed;
        c.range = orders[i].value;
        c.side = orders[i].side;
        c.x = orders[i].x;
        c.z = orders[i].z;
        Queue(mod, unit, c);
    }
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GroupTask(SH3Unit unit, SH3Unit contact, sh3i32 task)
{
    ModRecord *mod;
    SH3UnitInfo info;
    int r = CommandPrologue("GroupTask", unit, false, &mod, &info);
    if (r != SH3MOD_OK)
        return r;
    if (contact == SH3_NO_UNIT || contact == unit || task < SH3AT_HUNT || task > SH3AT_NIGHT_SEARCH)
        return ApiError(mod, "GroupTask", SH3MOD_E_INVALID);
    if (!UnitExists(contact))
        return SH3MOD_E_NOTFOUND;
    SH3ModUnitCommand c = NewCommand(SH3MOD_CMD_GROUP_TASK);
    c.target = contact;
    c.count = task;
    return Queue(mod, unit, c);
}

int SH3MOD_CALL Api_UnitFireGuns(SH3Unit unit, SH3Unit target)
{
    ModRecord *mod;
    int r = ActionPrologue("UnitFireGuns", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    if (target == SH3_NO_UNIT || target == unit)
        return ApiError(mod, "UnitFireGuns", SH3MOD_E_INVALID);
    if (!UnitExists(target))
        return SH3MOD_E_NOTFOUND;
    Control &c = Entry(unit, mod);
    c.c.flags |= SH3UC_GUNS;
    c.c.gunTarget = target;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_UnitFlyTo(SH3Unit unit, double x, double z, float altitude, float speed, float radius)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (!(mod->info.flags & SH3MOD_AFFECTS_SIM))
        return ApiError(mod, "UnitFlyTo", SH3MOD_E_PRESENTATION);
    if (unit == SH3_NO_UNIT)
        return ApiError(mod, "UnitFlyTo", SH3MOD_E_INVALID);
    int r = AircraftCheck(unit);
    if (r != SH3MOD_OK)
        return r;
    int i = FindControl(unit);
    if (i >= 0 && s_controls[i].mod != mod) {
        HostLog("unit %08x: '%s' controls it; UnitFlyTo of '%s' refused", unit, s_controls[i].mod->id, mod->id);
        return ApiError(mod, "UnitFlyTo", SH3MOD_E_REFUSED);
    }
    if (i < 0 && s_controls.size() >= kMaxControls)
        return ApiError(mod, "UnitFlyTo", SH3MOD_E_INVALID);
    if (!Finite(x) || !Finite(z) || !Finite(altitude) || !Finite(speed) || !Finite(radius) || altitude < 1.0f ||
        altitude > 15000.0f || speed <= 0.0f || speed > 1000.0f || radius < 50.0f || radius > 1.0e6f)
        return ApiError(mod, "UnitFlyTo", SH3MOD_E_INVALID);
    Control &c = Entry(unit, mod);
    c.c.flags |= SH3UC_FLY;
    c.c.orderX = x;
    c.c.orderZ = z;
    c.c.orderAltitude = altitude;
    c.c.orderSpeed = speed;
    c.c.orderRadius = radius;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_UnitHold(SH3Unit unit, float throttle, float rudder)
{
    ModRecord *mod;
    int r = ActionPrologue("UnitHold", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    if (!Finite(throttle) || !Finite(rudder) || throttle < -1.0f || throttle > 1.0f || rudder < -1.0f || rudder > 1.0f)
        return ApiError(mod, "UnitHold", SH3MOD_E_INVALID);
    Control &c = Entry(unit, mod);
    c.c.flags |= SH3UC_HOLD;
    c.c.throttle = throttle;
    c.c.rudder = rudder;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_UnitWeaponsHold(SH3Unit unit, sh3i32 on)
{
    ModRecord *mod;
    int r = ActionPrologue("UnitWeaponsHold", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    if (on) {
        Entry(unit, mod).c.flags |= SH3UC_WEAPONS_HOLD;
    } else {
        int i = FindControl(unit);
        if (i >= 0) {
            s_controls[i].c.flags &= ~(sh3u32)SH3UC_WEAPONS_HOLD;
            EraseIfEmpty(unit);
        }
    }
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_UnitOrder(SH3Unit unit, double x, double z, float speed, float radius)
{
    ModRecord *mod;
    int r = ActionPrologue("UnitOrder", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    if (!Finite(x) || !Finite(z) || !Finite(speed) || !Finite(radius) || speed <= 0.0f || speed > 100.0f ||
        radius < 50.0f || radius > 1.0e6f)
        return ApiError(mod, "UnitOrder", SH3MOD_E_INVALID);
    Control &c = Entry(unit, mod);
    c.c.flags |= SH3UC_ORDER;
    c.c.orderX = x;
    c.c.orderZ = z;
    c.c.orderSpeed = speed;
    c.c.orderRadius = radius;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_UnitRelease(SH3Unit unit, sh3u32 flags)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission || g_replaying || g_multiplayer)
        return SH3MOD_E_STATE;
    if (unit == SH3_NO_UNIT || (flags & ~kAllControls))
        return ApiError(mod, "UnitRelease", SH3MOD_E_INVALID);
    int i = FindControl(unit);
    if (i < 0)
        return SH3MOD_E_NOTFOUND;
    if (s_controls[i].mod != mod)
        return ApiError(mod, "UnitRelease", SH3MOD_E_REFUSED);
    if (!flags)
        flags = kAllControls;
    Control &c = s_controls[i];
    if (flags & c.c.flags & SH3UC_LEADER)
        CancelRequest(unit);                // (a takeover the simulation has not made yet: not any more)
    if ((flags & c.c.flags & SH3UC_LEADER) && c.previousLeader != SH3_NO_UNIT) {
        SH3Unit was = SH3_NO_UNIT;
        if (Game().ControlCheck(c.previousLeader) == SH3MOD_OK && NewLeader(c.previousLeader, &was) == SH3MOD_OK)
            HostLog("unit %08x: its group's leader is %08x again", unit, c.previousLeader);
        else
            HostLog("unit %08x: the group's previous leader %08x can't lead again; it stays", unit, c.previousLeader);
    }
    c.c.flags &= ~flags;
    EraseIfEmpty(unit);
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GroupSetLeader(SH3Unit unit)
{
    ModRecord *mod;
    int r = ActionPrologue("GroupSetLeader", unit, &mod);
    if (r != SH3MOD_OK)
        return r;
    // the lead of a group belongs to the first mod that changed it: another mod's leader control on any member
    for (int k = 0; k < 4096; k++) {
        SH3Unit member = Game().GroupMember(unit, k);
        if (member == SH3_NO_UNIT)
            break;
        int j = FindControl(member);
        if (j >= 0 && s_controls[j].mod != mod && (s_controls[j].c.flags & SH3UC_LEADER)) {
            HostLog("unit %08x: '%s' leads its group (through %08x); '%s' refused", unit, s_controls[j].mod->id,
                    member, mod->id);
            return SH3MOD_E_REFUSED;
        }
    }
    SH3Unit previous = SH3_NO_UNIT;
    r = NewLeader(unit, &previous);
    if (r != SH3MOD_OK)
        return r;                           // E_INVALID: the unit is in no group (an answer)
    Control &c = Entry(unit, mod);
    if (!(c.c.flags & SH3UC_LEADER))
        c.previousLeader = previous == unit ? SH3_NO_UNIT : previous;
    c.c.flags |= SH3UC_LEADER;
    return SH3MOD_OK;
}

// ------------------------------------------------------------------------------------------- the API: queries
int SH3MOD_CALL Api_GetUnitControl(SH3Unit unit, SH3UnitControl *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    const sh3u32 kSize03 = 112;             // a 0.3 mod's struct (it ends with padding where gunTarget is)
    if (!out || out->size < kSize03 || unit == SH3_NO_UNIT)
        return ApiError(mod, "GetUnitControl", SH3MOD_E_INVALID);
    sh3u32 size = out->size;
    bool altitude = size >= offsetof(SH3UnitControl, orderAltitude) + sizeof(float);
    memset(out, 0, altitude ? sizeof(SH3UnitControl) : kSize03);
    out->size = size;
    int i = FindControl(unit);
    if (i < 0)
        return UnitExists(unit) ? SH3MOD_OK : SH3MOD_E_NOTFOUND;
    const Control &c = s_controls[i];
    out->flags = c.c.flags;
    out->throttle = c.c.throttle;
    out->rudder = c.c.rudder;
    out->orderX = c.c.orderX;
    out->orderZ = c.c.orderZ;
    out->orderSpeed = c.c.orderSpeed;
    out->orderRadius = c.c.orderRadius;
    out->previousLeader = c.previousLeader;
    CopyString(out->owner, sizeof(out->owner), c.mod->id);
    out->gunTarget = (c.c.flags & SH3UC_GUNS) ? c.c.gunTarget : SH3_NO_UNIT;
    if (altitude)
        out->orderAltitude = c.c.orderAltitude;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetUnitDetails(SH3Unit unit, SH3UnitDetails *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!out || out->size < sizeof(SH3UnitDetails) || unit == SH3_NO_UNIT)
        return ApiError(mod, "GetUnitDetails", SH3MOD_E_INVALID);
    SH3UnitDetails full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    full.unit = unit;
    full.guns = -1;
    full.damage = -1.0f;
    full.flooding = -1.0f;
    int r = Game().UnitDetails(unit, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

// ---- step 5A A5: the AI queries (the game's side: GameAdapter::AIContact / AIState, ModGame.cpp)
int SH3MOD_CALL Api_GetAIContact(SH3Unit unit, sh3i32 index, SH3AIContact *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!out || out->size < sizeof(SH3AIContact) || unit == SH3_NO_UNIT || index < 0)
        return ApiError(mod, "GetAIContact", SH3MOD_E_INVALID);
    SH3AIContact full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    full.unit = unit;
    int r = Game().AIContact(unit, index, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

// SH3F_CONTACT_REPORT (5D D1): the game's fields in v, the mods' answer written back field by field.
void ContactReport(int site, const void *contact, float *v, unsigned fields)
{
    const GameAdapter &g = Game();
    SH3CtxContactReport ctx = { sizeof(ctx), site, fields, contact ? g.ContactUnitOf(contact) : SH3_NO_UNIT,
                                contact ? g.ContactFlags(contact) : 0u };
    SH3ContactReport r = { v[0], v[1], v[2], v[3] };
    FilterValue(SH3F_CONTACT_REPORT, &ctx, &r, sizeof(r));
    float out[4] = { r.bearing, r.range, r.angleOnBow, r.speed };
    for (int i = 0; i < 4; i++) {
        float x = out[i];
        if (!(fields & (1u << i)) || !(x - x == 0.0f) || x == v[i])
            continue;
        if (i == 0 && (x < 0.0f || x >= 360.0f)) {
            x = (float)(x - 360.0 * floor(x / 360.0));
            if (x >= 360.0f)
                x = 0.0f;
        }
        if (i == 1 && x < 0.0f)
            x = 0.0f;
        if ((i == 1 && x > 1.0e7f) || (i == 2 && fabs(x) > 360.0f) || (i == 3 && (x < 0.0f || x > 100.0f)))
            continue;                       // (beyond 10000 km, an angle past a full turn, a speed below 0 or above 100)
        v[i] = x;
    }
}

int SH3MOD_CALL Api_GetSensor(SH3Unit unit, sh3i32 index, SH3SensorInfo *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!out || out->size < sizeof(SH3SensorInfo) || unit == SH3_NO_UNIT || index < 0)
        return ApiError(mod, "GetSensor", SH3MOD_E_INVALID);
    SH3SensorInfo full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    int r = Game().Sensor(unit, index, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetAIState(SH3Unit unit, SH3AIState *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (!out || out->size < sizeof(SH3AIState) || unit == SH3_NO_UNIT)
        return ApiError(mod, "GetAIState", SH3MOD_E_INVALID);
    SH3AIState full;
    memset(&full, 0, sizeof(full));
    full.size = sizeof(full);
    full.unit = unit;
    int r = Game().AIState(unit, &full);
    if (r != SH3MOD_OK)
        return r;
    sh3u32 size = out->size;
    memcpy(out, &full, sizeof(full));
    out->size = size;
    return SH3MOD_OK;
}

SH3Unit SH3MOD_CALL Api_GroupMember(SH3Unit unit, sh3i32 index)
{
    int err;
    if (!Caller(&err) || !g_inMission || unit == SH3_NO_UNIT || index < 0)
        return SH3_NO_UNIT;
    return Game().GroupMember(unit, index);
}

// ------------------------------------------------------------------------------------------- the API: unit data
int SH3MOD_CALL Api_SetUnitData(SH3Unit unit, const char *key, const void *data, sh3u32 size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (unit == SH3_NO_UNIT || !key || !ValidKey(key) || (size && !data) || size > kMaxUnitValue)
        return ApiError(mod, "SetUnitData", SH3MOD_E_INVALID);
    if (!UnitExists(unit))
        return SH3MOD_E_NOTFOUND;
    int m = mod->index;
    std::vector<UnitValue> &list = s_unitData[m];
    size_t at = list.size();
    for (size_t i = 0; i < list.size(); i++)
        if (list[i].unit == unit && list[i].key == key)
            at = i;
    size_t old = at < list.size() ? list[at].bytes.size() : 0;
    if (s_unitDataTotal[m] - old + size > kMaxUnitDataPerMod || (at == list.size() && size && list.size() >= kMaxUnitValues))
        return ApiError(mod, "SetUnitData", SH3MOD_E_INVALID);
    if (!size) {
        if (at < list.size())
            DropUnitData(m, at);
        return SH3MOD_OK;
    }
    if (at == list.size()) {
        list.push_back(UnitValue());
        list.back().unit = unit;
        list.back().key = key;
    }
    const unsigned char *p = (const unsigned char *)data;
    list[at].bytes.assign(p, p + size);
    s_unitDataTotal[m] = s_unitDataTotal[m] - old + size;
    return SH3MOD_OK;
}

int SH3MOD_CALL Api_GetUnitData(SH3Unit unit, const char *key, void *buffer, sh3u32 bufferSize, sh3u32 *size)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (unit == SH3_NO_UNIT || !key || !size)
        return ApiError(mod, "GetUnitData", SH3MOD_E_INVALID);
    *size = 0;
    int m = mod->index;
    std::vector<UnitValue> &list = s_unitData[m];
    for (size_t i = 0; i < list.size(); i++) {
        if (list[i].unit != unit || list[i].key != key)
            continue;
        if (!UnitExists(unit)) {            // the unit left the mission: its values go
            for (size_t j = list.size(); j > 0; j--)
                if (list[j - 1].unit == unit)
                    DropUnitData(m, j - 1);
            return SH3MOD_E_NOTFOUND;
        }
        sh3u32 n = (sh3u32)list[i].bytes.size();
        *size = n;
        if (!buffer)
            return SH3MOD_OK;
        if (bufferSize < n)
            return ApiError(mod, "GetUnitData", SH3MOD_E_INVALID);
        memcpy(buffer, &list[i].bytes[0], n);
        return SH3MOD_OK;
    }
    return SH3MOD_E_NOTFOUND;
}

// ------------------------------------------------------------------------------------------- the game's side
int UnitControlOf(sh3u32 unit, SH3ModUnitControl *out)
{
    int i = FindControl(unit);
    bool request = !s_leaderRequests.empty() && FindRequest(unit) >= 0;
    if (i < 0 && !request)
        return SH3MOD_E_NOTFOUND;
    if (i >= 0)
        *out = s_controls[i].c;
    else
        memset(out, 0, sizeof(*out));
    if (request)
        out->flags |= SH3MOD_UC_LEADER_NOW;
    return SH3MOD_OK;
}

int UnitCommandOf(sh3u32 unit, SH3ModUnitCommand *out)
{
    for (size_t i = 0; i < s_commands.size(); i++)
        if (s_commands[i].unit == unit) {
            *out = s_commands[i].c;
            s_commands.erase(s_commands.begin() + i);
            CountCommands();
            return SH3MOD_OK;
        }
    return SH3MOD_E_NOTFOUND;
}

void UnitDone(sh3u32 unit, sh3u32 what)
{
    if (what == SH3UC_LEADER) {
        int k = FindRequest(unit);
        if (k >= 0) {
            s_leaderRequests.erase(s_leaderRequests.begin() + k);
            Count();
            HostLog("unit %08x: leads its group now", unit);
        }
        return;
    }
    int i = FindControl(unit);
    if ((what != SH3UC_ORDER && what != SH3UC_FLY) || i < 0 || !(s_controls[i].c.flags & what))
        return;
    ModRecord *mod = s_controls[i].mod;
    s_controls[i].c.flags &= ~what;
    HostLog("unit %08x: the %s of '%s' arrived", unit, what == SH3UC_FLY ? "flight" : "order", mod->id);
    EraseIfEmpty(unit);
    RaiseEnded(mod, unit, what, SH3CE_ARRIVED);
}

void UnitsFrame()
{
    if (!g_inMission || g_replaying)        // (a save's history: the units come and go as they did)
        return;
    SH3TimeCompression tc;
    memset(&tc, 0, sizeof(tc));
    bool running = s_commands.empty() || (Game().TcState(&tc) && tc.current > 0.0f);   // (paused: no unit steps)
    for (size_t i = s_commands.size(); running && i > 0; i--)    // (5E E2: commands nobody took)
        if (++s_commands[i - 1].age > kCommandFrames) {
            HostLog("unit %08x: command %d of '%s' not carried out (the unit is not in the 3D scene)",
                    s_commands[i - 1].unit, s_commands[i - 1].c.kind, s_commands[i - 1].mod->id);
            s_commands.erase(s_commands.begin() + (i - 1));
        }
    CountCommands();
    // the controls of units that sank or left the mission end (collected first: an owner's handler may act)
    struct Ended { SH3Unit unit; ModRecord *mod; sh3u32 flags; int reason; };
    std::vector<Ended> ended;
    for (size_t i = s_controls.size(); i > 0; i--) {
        const Control &c = s_controls[i - 1];
        SH3UnitInfo info;
        memset(&info, 0, sizeof(info));
        info.size = sizeof(info);
        int reason = 0;
        if (Game().GetUnit(c.unit, &info) != SH3MOD_OK)
            reason = SH3CE_REMOVED;
        else if (info.flags & SH3UF_SUNK)
            reason = SH3CE_SUNK;
        if (!reason) {                      // (5E E2: a gun target that sank or left ends the guns' control)
            if (!(c.c.flags & SH3UC_GUNS))
                continue;
            memset(&info, 0, sizeof(info));
            info.size = sizeof(info);
            if (Game().GetUnit(c.c.gunTarget, &info) == SH3MOD_OK && !(info.flags & SH3UF_SUNK))
                continue;
            Ended g = { c.unit, c.mod, SH3UC_GUNS, SH3CE_TARGET_GONE };
            ended.push_back(g);
            HostLog("unit %08x: the guns' target %08x of '%s' is gone", c.unit, c.c.gunTarget, c.mod->id);
            s_controls[i - 1].c.flags &= ~(sh3u32)SH3UC_GUNS;
            if (!s_controls[i - 1].c.flags)
                s_controls.erase(s_controls.begin() + (i - 1));
            continue;
        }
        Ended e = { c.unit, c.mod, c.c.flags, reason };
        ended.push_back(e);
        HostLog("unit %08x: %s; the controls of '%s' end", c.unit, reason == SH3CE_SUNK ? "sunk" : "left the mission",
                c.mod->id);
        s_controls.erase(s_controls.begin() + (i - 1));
    }
    for (size_t i = s_leaderRequests.size(); i > 0; i--)  // (a request for a unit that sank or left: nobody serves it)
        if (Game().ControlCheck(s_leaderRequests[i - 1]) != SH3MOD_OK)
            s_leaderRequests.erase(s_leaderRequests.begin() + (i - 1));
    Count();
    for (size_t i = ended.size(); i > 0; i--)
        RaiseEnded(ended[i - 1].mod, ended[i - 1].unit, ended[i - 1].flags, ended[i - 1].reason);
}

void UnitsMission(bool start, bool loaded)
{
    ClearAll();
    if (!start || !loaded)
        return;
    for (int i = 0; i < g_modCount; i++) {
        ModRecord *m = &g_mods[i];
        if (!m->active)
            continue;
        std::vector<unsigned char> b;
        if (TakeHostBlock(m, "@controls", &b)) {
            if (m->info.flags & SH3MOD_AFFECTS_SIM)
                ParseControls(m, b);
            else
                HostLog("save: the unit controls of '%s' are dropped (it is a presentation mod now)", m->id);
        }
        if (TakeHostBlock(m, "@controls8", &b) && (m->info.flags & SH3MOD_AFFECTS_SIM))
            ParseControls08(m, b);
        if (TakeHostBlock(m, "@unitdata", &b))
            ParseUnitData(m, b);
    }
}

// SH3EV_AI_STATE (5E E2): the sim reports each AI unit's state each frame while a mod listens; the mods hear of a
// change (and of a unit the host has not seen yet in this mission, previous 0).
void AIStateReport(const SH3EvAIState *in)
{
    if (!in || in->unit == SH3_NO_UNIT || g_replaying)
        return;
    std::vector<std::pair<SH3Unit, int> >::iterator it = s_aiStates.begin();
    size_t lo = 0, hi = s_aiStates.size();
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (s_aiStates[mid].first < in->unit)
            lo = mid + 1;
        else
            hi = mid;
    }
    it += lo;
    int previous = 0;
    if (it != s_aiStates.end() && it->first == in->unit) {
        if (it->second == in->state)
            return;
        previous = it->second;
        it->second = in->state;
    } else
        s_aiStates.insert(it, std::make_pair(in->unit, (int)in->state));
    SH3EvAIState ev = *in;
    ev.previous = previous;
    Raise(SH3EV_AI_STATE, &ev);
}

void UnitsSaveBegin()
{
    for (int i = 0; i < g_modCount; i++) {
        ModRecord *m = &g_mods[i];
        if (!m->active)
            continue;
        std::vector<unsigned char> b;
        unsigned n = 0, n8 = 0;
        for (size_t c = 0; c < s_controls.size(); c++)
            if (s_controls[c].mod == m) {
                n += (s_controls[c].c.flags & kControls03) != 0;
                n8 += (s_controls[c].c.flags & kControls08) != 0;
            }
        if (n) {
            PutU32(b, n);
            for (size_t c = 0; c < s_controls.size(); c++) {
                const Control &k = s_controls[c];
                if (k.mod != m || !(k.c.flags & kControls03))
                    continue;
                PutU32(b, k.unit);
                PutU32(b, k.c.flags & kControls03);
                PutF32(b, k.c.throttle);
                PutF32(b, k.c.rudder);
                PutF32(b, k.c.orderSpeed);
                PutF32(b, k.c.orderRadius);
                PutF64Le(b, k.c.orderX);
                PutF64Le(b, k.c.orderZ);
                PutU32(b, k.previousLeader);
            }
        }
        PutHostBlock(m, "@controls", b);
        b.clear();
        if (n8) {                           // (5E E2: SH3UC_GUNS, SH3UC_FLY; a unit has one of them)
            PutU32(b, n8);
            for (size_t c = 0; c < s_controls.size(); c++) {
                const Control &k = s_controls[c];
                if (k.mod != m || !(k.c.flags & kControls08))
                    continue;
                PutU32(b, k.unit);
                PutU32(b, k.c.flags & kControls08);
                PutU32(b, k.c.gunTarget);
                PutF64Le(b, k.c.orderX);
                PutF64Le(b, k.c.orderZ);
                PutF32(b, k.c.orderSpeed);
                PutF32(b, k.c.orderRadius);
                PutF32(b, k.c.orderAltitude);
            }
        }
        PutHostBlock(m, "@controls8", b);
        b.clear();
        std::vector<UnitValue> &list = s_unitData[m->index];
        for (size_t v = list.size(); v > 0; v--)          // the values of units that left the mission go
            if (!UnitExists(list[v - 1].unit))
                DropUnitData(m->index, v - 1);
        if (!list.empty()) {
            PutU32(b, (unsigned)list.size());
            for (size_t v = 0; v < list.size(); v++) {
                PutU32(b, list[v].unit);
                PutU16(b, (unsigned)list[v].key.size());
                b.insert(b.end(), list[v].key.begin(), list[v].key.end());
                PutU32(b, (unsigned)list[v].bytes.size());
                b.insert(b.end(), list[v].bytes.begin(), list[v].bytes.end());
            }
        }
        PutHostBlock(m, "@unitdata", b);
    }
}

void ReleaseUnitsOf(ModRecord *mod)
{
    for (size_t i = s_commands.size(); i > 0; i--)
        if (s_commands[i - 1].mod == mod)
            s_commands.erase(s_commands.begin() + (i - 1));
    CountCommands();
    for (size_t i = s_controls.size(); i > 0; i--)
        if (s_controls[i - 1].mod == mod) {
            if (s_controls[i - 1].c.flags & SH3UC_LEADER)
                CancelRequest(s_controls[i - 1].unit);
            s_controls.erase(s_controls.begin() + (i - 1));
        }
    Count();
    if (mod && mod->index >= 0 && mod->index < kMaxMods) {
        s_unitData[mod->index].clear();
        s_unitDataTotal[mod->index] = 0;
    }
}

void ShutdownUnits() { ClearAll(); }
} // namespace sh3mod
