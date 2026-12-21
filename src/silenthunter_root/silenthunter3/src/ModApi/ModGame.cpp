// ModGame.cpp -- the game's side of the mod API queries (MOD_API_STEP1_WORKPLAN.md WP3): reads the game's own data
// for ModHost.cpp's API functions (sh3mod::GameAdapter, ModInternal.h).  sh3.exe only; the host test has a fake.
// Everything here only reads.  Called on the main thread, from a mod's API call; the mission queries only between
// SH3EV_MISSION_START and SH3EV_MISSION_END (ModHost.cpp checks g_inMission).
#include "ModInternal.h"
#include <string.h>
#include <stdio.h>
#include "../game/GameSim.h"
#include "../Mission/MisUnitsHelpers.h"     // CMisUnitsConfig (CGameSim::m_units)
#include "../Mission/MisContacts.h"         // g_pContactList
#include "../Menu/MapGrid.h"                // g_pMapGrid
#include "../FileManager/FileManager.h"     // GetUserPath, GetPlayerPath
#include "../Utils/UtilsInterfaces.h"       // GetTimeCompr

extern bool g_bActivated;                   // Main.cpp

namespace sh3mod
{
namespace
{
const double kUnitsPerDegree = 120000.0;    // the game's map (MenuUtils.cpp MapUnitsToDeg)

// A unit's handle: its mission id (SimData's id manager; the create and kill messages of a save carry the same
// ids), machine + 1 in the high half so that 0 is never a handle.
SH3Unit HandleOf(CUnit *u)
{
    return ((SH3Unit)(u->m_ID.machine + 1) << 16) | u->m_ID.id;
}

void CopyText(char *dst, size_t size, const char *src)
{
    if (!src)
        src = "";
    strncpy(dst, src, size - 1);
    dst[size - 1] = 0;
}

// The units in a fixed order: the mission's loose units, then each group's members.  g == -1: the loose list.
struct Cursor {
    int g, k;
};

CMission *Mission()
{
    return g_pSim ? g_pSim->m_mission : 0;
}

CUnit *At(const Cursor &c)
{
    CMission *m = Mission();
    if (!m)
        return 0;
    if (c.g < 0)
        return c.k < m->m_units.m_size ? m->m_units.m_data[c.k] : 0;
    if (c.g >= m->m_groups.m_size)
        return 0;
    CUnitGroup *grp = m->m_groups.m_data[c.g];
    return c.k < grp->m_units.m_size ? grp->m_units.m_data[c.k] : 0;
}

// The next position holding a unit (from c, c included when `inclusive`); false at the end.
bool Advance(Cursor &c, bool inclusive)
{
    CMission *m = Mission();
    if (!m)
        return false;
    if (!inclusive)
        c.k++;
    for (;;) {
        int n = c.g < 0 ? m->m_units.m_size : (c.g < m->m_groups.m_size ? m->m_groups.m_data[c.g]->m_units.m_size : -1);
        if (n < 0)
            return false;
        if (c.k < n)
            return true;
        c.g++;
        c.k = 0;
    }
}

// The last position returned by UnitFirst / UnitNext (a mod walks the list in order: each step is O(1)).
Cursor s_last = { -1, 0 };
SH3Unit s_lastHandle = SH3_NO_UNIT;

bool Find(SH3Unit h, Cursor &out)
{
    if (h == s_lastHandle && s_lastHandle != SH3_NO_UNIT) {
        CUnit *u = At(s_last);
        if (u && HandleOf(u) == h) {
            out = s_last;
            return true;
        }
    }
    Cursor c = { -1, 0 };
    for (bool ok = Advance(c, true); ok; ok = Advance(c, false)) {
        CUnit *u = At(c);
        if (u && HandleOf(u) == h) {
            out = c;
            return true;
        }
    }
    return false;
}

CUnit *UnitOf(SH3Unit h)
{
    Cursor c;
    return Find(h, c) ? At(c) : 0;
}

// ------------------------------------------------------------------------------------------- the adapter
int GetTime(SH3Time *out)
{
    if (!g_pSim)
        return SH3MOD_E_STATE;
    const SYSTEMTIME &t = g_pSim->m_time;
    out->year = t.wYear;
    out->month = t.wMonth;
    out->day = t.wDay;
    out->hour = t.wHour;
    out->minute = t.wMinute;
    out->second = t.wSecond;
    out->missionSeconds = (double)g_pSim->m_hours * 3600.0 + g_pSim->m_seconds;
    out->timeCompression = GetTimeCompr((E_TimeCompr)0x12);
    out->paused = GetTimeCompr((E_TimeCompr)0x12) == GetTimeCompr((E_TimeCompr)0) ? 1 : 0;
    out->windowActive = g_bActivated ? 1 : 0;
    return SH3MOD_OK;
}

SH3Unit PlayerUnit()
{
    CMisUnitsConfig *cfg = g_pSim ? g_pSim->m_units : 0;
    return cfg && cfg->m_pPlayerUnit ? HandleOf(cfg->m_pPlayerUnit) : SH3_NO_UNIT;
}

SH3Unit UnitFirst()
{
    Cursor c = { -1, 0 };
    if (!Advance(c, true))
        return s_lastHandle = SH3_NO_UNIT;
    s_last = c;
    return s_lastHandle = HandleOf(At(c));
}

SH3Unit UnitNext(SH3Unit h)
{
    Cursor c;
    if (!Find(h, c) || !Advance(c, false))
        return SH3_NO_UNIT;
    s_last = c;
    return s_lastHandle = HandleOf(At(c));
}

int GetUnit(SH3Unit h, SH3UnitInfo *out)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    CMisUnitsConfig *cfg = g_pSim->m_units;
    out->unit = h;
    out->type = (sh3i32)u->m_eType;
    out->side = (sh3i32)u->m_nSide;
    sh3u32 f = 0;
    if (u->m_pObject)
        f |= SH3UF_SPAWNED;
    if (u->m_nFlags & 1)
        f |= SH3UF_SUNK;
    if (cfg && u == cfg->m_pPlayerUnit)
        f |= SH3UF_PLAYER;
    if (u->m_nCommander == 1 || u->m_nCommander == 2)
        f |= SH3UF_HUMAN;
    if (u->m_eType >= 100 && u->m_eType <= 104)
        f |= SH3UF_SUBMARINE;
    if (u->m_pGroup && u->m_pGroup->m_pLeader == u)
        f |= SH3UF_GROUP_LEADER;
    out->flags = f;
    CopyText(out->className, sizeof(out->className), u->m_pszClass);
    CopyText(out->name, sizeof(out->name), u->m_pszName);
    CopyText(out->country, sizeof(out->country), u->m_pszCountry);
    out->x = u->m_dX;
    out->z = u->m_dZ;
    out->lon = u->m_dX / kUnitsPerDegree;
    out->lat = u->m_dZ / kUnitsPerDegree;
    out->y = u->m_fY;
    out->heading = u->m_fHeading;
    out->speed = u->m_fSpeed;
    out->groupLeader = u->m_pGroup && u->m_pGroup->m_pLeader ? HandleOf(u->m_pGroup->m_pLeader) : SH3_NO_UNIT;
    return SH3MOD_OK;
}

// The unit record behind a contact: only a CUnit (0x20001000; groups and random group instances are not units).
CUnit *ContactUnit(sUnitContact *c)
{
    CTypeID *t = c->m_pUnit;
    if (!t || t->GetTypeID() != 0x20001000)
        return 0;
    return static_cast<CUnit *>(static_cast<CMapPos *>(static_cast<CEarthCoords *>(t)));
}

int GetContact(int index, SH3Contact *out)
{
    sUnitContact *c = g_pContactList;
    for (int i = 0; c && i < index; i++)
        c = (sUnitContact *)c->next;
    if (!c)
        return SH3MOD_E_NOTFOUND;
    CUnit *u = ContactUnit(c);
    const ContactSample &s = c->m_samples[0];
    out->unit = u ? HandleOf(u) : SH3_NO_UNIT;
    out->kind = c->m_kind;
    out->side = c->m_side;
    out->sensorFlags = c->m_flags;
    out->x = s.m_pos.m_dX;
    out->z = s.m_pos.m_dZ;
    out->lon = s.m_pos.m_dX / kUnitsPerDegree;
    out->lat = s.m_pos.m_dZ / kUnitsPerDegree;
    out->heading = s.m_fHeading;
    out->speed = s.m_fSpeed;
    double now = g_pSim ? (double)g_pSim->m_hours * 3600.0 + g_pSim->m_seconds : 0.0;
    double age = now - (double)s.m_time;
    out->age = age > 0.0 ? (float)age : 0.0f;
    return SH3MOD_OK;
}

int GetCamera(SH3CameraState *out)
{
    sCamera *cam = sCamera::activeCamera;
    if (!cam)
        return SH3MOD_E_STATE;
    float o[3] = { 0.0f, 0.0f, 0.0f };
    if (g_pSim && g_pSim->m_loader && g_pSim->m_loader->World()) {
        const float *w = g_pSim->m_loader->World()->local.t;
        o[0] = w[0];
        o[1] = w[1];
        o[2] = w[2];
    }
    out->x = o[0] * 10.0 + cam->world.t[0];     // as SH3Sim's FromScene
    out->y = o[1] * 10.0f + cam->world.t[1];
    out->z = o[2] * 10.0 + cam->world.t[2];
    out->lon = out->x / kUnitsPerDegree;
    out->lat = out->z / kUnitsPerDegree;
    for (int i = 0; i < 9; i++)
        out->rotation[i] = cam->world.m[i / 3][i % 3];
    out->viewportWidth = cam->viewportRight - cam->viewportLeft;
    out->viewportHeight = cam->viewportBottom - cam->viewportTop;
    return SH3MOD_OK;
}

int GridName(double lon, double lat, char *buffer, sh3u32 size)
{
    if (!g_pMapGrid)
        return SH3MOD_E_STATE;
    const char *name = g_pMapGrid->GetName(lon, lat);
    if (!name || !name[0] || !_stricmp(name, "NO GRID"))
        return SH3MOD_E_NOTFOUND;
    if (strlen(name) + 1 > size)
        return SH3MOD_E_INVALID;
    strcpy(buffer, name);
    return SH3MOD_OK;
}

const char *UserFolder() { return GetUserPath(); }
const char *ProfileFolder() { return GetPlayerPath(); }

const GameAdapter s_adapter = {
    GetTime, PlayerUnit, UnitFirst, UnitNext, GetUnit, GetContact, GetCamera, GridName, UserFolder, ProfileFolder
};
} // namespace

const GameAdapter &Game() { return s_adapter; }
}
