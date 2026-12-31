// ModGame.cpp -- the game's side of the mod API (MOD_API_STEP1_WORKPLAN.md WP3 queries, WP4 actions): the game's own
// data and functions for ModHost.cpp's and ModActions.cpp's API functions (sh3mod::GameAdapter, ModInternal.h).
// sh3.exe only; the host test has a fake.  Called on the main thread, from a mod's API call (the host has checked the
// arguments); the mission calls only between SH3EV_MISSION_START and SH3EV_MISSION_END (the host checks g_inMission).
// The actions use the game's own paths: the command queue (SH3Commands::PostCommand), the time compression causes
// (ITimeComprManager::SetTimeCompr), the radio reports (CRadioReports::ShowRadioMessage), the message log
// (CGameInfo::PostLogMessage), the menu camera's 2D primitives and fonts (as MenuUtils.cpp and the menus draw), the
// game's key state (sInput, as KeyCmd::Update reads it) and the sound system's volume messages (as the audio settings
// page sends them).
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_UNIT_HANDLE
#include <string.h>
#include <stdio.h>
#include <vector>
#include "../game/GameSim.h"
#include "../Mission/MisUnitsHelpers.h"     // CMisUnitsConfig (CGameSim::m_units)
#include "../Mission/MisContacts.h"         // g_pContactList
#include "../Menu/MapGrid.h"                // g_pMapGrid
#include "../FileManager/FileManager.h"     // GetUserPath, GetPlayerPath
#include "../Utils/UtilsInterfaces.h"       // GetTimeCompr, GetTimeComprManager
#include "../SH3/Game.h"                    // g_pGame: the menu camera, the sound system
#include "../sh3commands/SH3Commands.h"     // PostCommand, GetCommandID
#include "../Menu/RadioReports.h"           // g_pRadioReports
#include "../Mission/MisUnitsConfig.h"      // CMisUnitsConfig::m_log2 (the radio messages)
#include "../game/gameinfo_decls.h"         // CGameInfo: PostLogMessage, IsCrewSlotFilled
#include "../menubase/menuruntime.h"        // CMenuFontList, g_MenuInputCaptured_g3
#include "../SH3/Pages/PageMessage.h"       // CPageMessage::ShowOK (the save side file's warning)
#include "../SH3/Pages/PageEventCamera.h"   // the event view (GetEventView, 5I I2)
#include "ModTunableTable.h"                // the game's tunables (WP6)
#include "../Mission/MisUnitsDestroyed.h"   // CDestroyedUnits (GetDestroyedUnit, 5G G2)
extern int g_gameMode;                      // 0x5fd914: 1 career, 7 a career's save (5G G2)
extern int g_startYear, g_startMonth, g_startDay, g_startHour, g_startMinute;   // the career's date (SetFlotilla)
void AddMinutesToDateAndTime(long date, long time, long minutes, long* outDate, long* outTime);
void UpdateFlotillaBase();                  // CareerUtils.cpp (SetFlotilla, as the transfer page)
void AdvanceCareerDays(int days);
void ModCareerFillPatrol(SH3CareerPatrol *c, int career, int patrol);   // CareerUtils.cpp (GetCareerPatrol)
#include "../Mission/Logging.h"             // CLogText (GetRadioLog, 5H H1)
#include "../Utils/TimeComprManager.h"      // CTimeComprManager's fields (GetTimeCompression, 5H H2)
#include "../Mission/ContactSettings.h"     // g_ContactSettings' report ranges (ReportContact)
extern SYSTEMTIME g_StartDate;              // 0x554a8c (MisUnitsConfig.cpp): ReportUnit's time base
unsigned long __cdecl SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to);   // 0x4b83b0 (Logging.cpp)
#include "../Sim/Hydro.h"                    // obj_Hydro::m_vBodyVel, cmdr_AIShip::m_nShip (a unit's speed)
#include "../Sim/Sim.h"                     // _SimMan::GetLight (the environment query)
#include "../Utils/utlObject.h"             // utl::FindCtl
#include "../EnvSim/SEnvMgr.h"              // EnvSim (ENVSIM_CLASSID) and its SEnvMgr
#include "../Mission/SubTargeting.h"        // g_pSubWeapon (the player's hydrophone, SH3OPT_VOLUME_HYDROPHONE)
#include "../Mission/SonarStation.h"        // CSonarStation::m_fHydrophoneVolume
#include "../SH3Collisions/ColisionableObject.h"   // the hull's hit points (GetUnitDetails)
#include "../SH3Collisions/SH3ZonesCtrl.h"  // the damage zones (GetZone, SetZoneState, 5E E3)
#include "../SH3Collisions/SH3ZonesProps.h"
#include "../Sim/AIShipParts.h"             // CAIPoint, cmdr_AIShip's groups and orders (the AI queries, step 5A A5)
#include "../Sim/DCRack.h"                  // the ship's weapons left (GetAIState)
#include "../SH3Sim/SimInline.h"         // (KGun.h's inline copy uses its SimDupBlock, as in KGun.cpp)
#include "../Sim/KGun.h"
#include "../Sim/Hedgehog.h"
#include "../game/MathInline.h"         // FtoU (the sea's nearest vertex, as CWaterObject::GetHeight)
#include "../Mission/MisSelection.h"        // CMisSelection::m_pView: the player's unit_Submarine (the masts, 5B B3)
#include "../Sim/Submarine.h"
#include "../Sim/Extensible.h"
#include "../Sensors/SensorsCtl.h"         // the player's sensors (GetSensor, 5D D1)
#include "../SH3Controllers/SensorData.h"
#include "../Sim/Sensor.h"                  // an AI unit's sensors (obj_Sensor)
#include <math.h>
// MisFight.cpp (5D D3): checks (create false) or creates an air strike as UpdateAirStrikes does
int ModAirStrikeMake(CUnit *base, int squadron, int planes, CUnit *target, unsigned seed, bool create, float *distance);
// MisUnits.cpp (5F F2): SpawnGroup, RemoveGroup, SetRoute (create / apply false checks only)
int ModGroupSpawn(const SH3SpawnGroup *g, bool create, CUnit **leader, int *units);
int ModGroupRemove(CUnit *u, bool apply, int *units);
int ModGroupRoute(CUnit *u, const SH3RoutePoint *p, int n, unsigned flags, bool apply, int *units);
// SH3/Pages/PageBarracks.cpp (5G G1): the crew's side of the adapter
int ModCrewGetMember(int member, SH3CrewMemberInfo *out); bool SubCmdBoatState(SH3BoatState *out); const char *MenuStringOf(int id); bool CrewOrderQueue(int command, sh3iptr p1, sh3iptr p2, sh3iptr p3, bool head);   // (+ step 8 WP6: SubCmd.cpp, menumanagers.cpp, AI_SM_Actions.cpp)
int ModCrewGetCompartment(int category, SH3CrewCompartmentInfo *out);
int ModCrewGetItem(int item, SH3CrewItemInfo *out);
int ModCrewSetState(int member, float fatigue, float morale);
int ModCrewSetHealth(int member, float hitPoints);
int ModCrewSetOxygen(float used);
int ModCrewMoveTo(int member, int category);

extern bool g_bActivated;                   // Main.cpp
extern CMenuFontList *g_pMenuFonts;         // Game.cpp
extern sUnitContact *g_pAimedContact;       // Mission/MisSelection.cpp: the locked contact
extern CPageMessage *g_pExitPrompt_r3;      // Game.cpp: the menus' message box

namespace sh3mod
{
int PlayWav(const char *path, float volume);    // ModSound.cpp

namespace
{
const double kUnitsPerDegree = 120000.0;    // the game's map (MenuUtils.cpp MapUnitsToDeg)

// A unit's handle: its mission id (SimData's id manager; the create and kill messages of a save carry the same
// ids), machine + 1 in the high half so that 0 is never a handle.
SH3Unit HandleOf(CUnit *u)
{
    return SH3MOD_UNIT_HANDLE(u);           // (ModFilterHooks.h: the hooks in the DLLs make the same handles)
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

bool CacheGet(SH3Unit h, Cursor &out);      // the handle table (at the end of the file, after the line-tied allocations)
void CachePut(SH3Unit h, const Cursor &c);
bool Find(SH3Unit h, Cursor &out)
{
    if (h == s_lastHandle && h != SH3_NO_UNIT && At(s_last) && HandleOf(At(s_last)) == h) {
        out = s_last;
        return true;
    }
    if (h == SH3_NO_UNIT || CacheGet(h, out))   // (checked against the live lists: a stale entry only misses)
        return h != SH3_NO_UNIT;
    bool found = false;                     // the walk enters every unit it passes, so one walk serves them all
    Cursor c = { -1, 0 };
    for (bool ok = Advance(c, true); ok; ok = Advance(c, false)) {
        CUnit *u = At(c);
        if (u) CachePut(HandleOf(u), c);
        if (u && !found && HandleOf(u) == h) { out = c; found = true; }
    }
    return found;
}

CUnit *UnitOf(SH3Unit h)
{
    Cursor c; CMisUnitsConfig *cfg = g_pSim ? g_pSim->m_units : 0;    // the player's unit at once (Find walks every mission unit)
    return h != SH3_NO_UNIT && cfg && cfg->m_pPlayerUnit && HandleOf(cfg->m_pPlayerUnit) == h ? cfg->m_pPlayerUnit : Find(h, c) ? At(c) : 0;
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

CUnit *ContactUnit(sUnitContact *c);

// A unit's speed in knots: in the 3D scene its speed through the water, as the game measures it (the forward body
// velocity, Logging.cpp GetSpeedKnots: m/s * 1.94175); the player's from the own contact the targeting refreshes every
// frame with that value, an AI ship's from its hull (cmdr_AIShip::m_nShip, which SH3Sim's AI reads as an obj_Hydro).
// A unit only on the map moves at its ordered speed, CUnit::m_fSpeed (the mission's value: 0 for the player's boat).
static float UnitSpeed(CUnit *u)
{
    if (u->m_pObject) {
        if (g_pOwnContact && g_pOwnContact->m_nSamples > 0 && ContactUnit(g_pOwnContact) == u)
            return g_pOwnContact->m_samples[0].m_fSpeed;
        sVirtual *cmdr = (sVirtual *)u->m_lTypeID;
        if (cmdr && cmdr->IsKindOf(0x4dcab593)) {           // cmdr_AIShip (as NavMap's sensor display checks it)
            obj_Hydro *hull = (obj_Hydro *)((cmdr_AIShip *)cmdr)->m_nShip;
            if (hull)
                return hull->m_vBodyVel.v[2] * 1.94175f;
        }
    }
    return u->m_fSpeed;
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
    if (u->m_eType >= 200 && u->m_eType <= 299)        // (the game's submarine types 200..203; step 1 had 100..104,
        f |= SH3UF_SUBMARINE;                          // the merchants')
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
    out->speed = UnitSpeed(u);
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

void FillContact(sUnitContact *c, SH3Contact *out)
{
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
}

// The player's current contacts: the list without the removed entries (a unit or group the mission destroyed or
// deleted keeps its contact, m_bRemoved, as a marker on the map until the mission ends: CContactsManager::RemoveContact;
// the expiry in Action skips them).  A group's contact (kind 0) and its members' (kind 1) are separate entries.
int GetContact(int index, SH3Contact *out)
{
    sUnitContact *c = g_pContactList;
    while (c && c->m_bRemoved)
        c = (sUnitContact *)c->next;
    for (int i = 0; c && i < index; i++) {
        c = (sUnitContact *)c->next;
        while (c && c->m_bRemoved)
            c = (sUnitContact *)c->next;
    }
    if (!c)
        return SH3MOD_E_NOTFOUND;
    FillContact(c, out);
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
    // the camera is a scene object: scene units (metres / 10) relative to the floating origin, so the map position
    // is (origin + t) x 10, as SH3Sim's FromSceneScaled (FromScene is for the simulation's frames, already in metres)
    out->x = ((double)o[0] + cam->world.t[0]) * 10.0;
    out->y = (o[1] + cam->world.t[1]) * 10.0f;
    out->z = ((double)o[2] + cam->world.t[2]) * 10.0;
    out->lon = out->x / kUnitsPerDegree;
    out->lat = out->z / kUnitsPerDegree;
    for (int i = 0; i < 9; i++)
        out->rotation[i] = cam->world.m[i / 3][i % 3];
    out->viewportWidth = cam->viewportRight - cam->viewportLeft;
    out->viewportHeight = cam->viewportBottom - cam->viewportTop;
    return SH3MOD_OK;
}

// The light and the sky (step 2): the simulation's light level (as IsAirWatchDark reads it) and EnvSim's sky.
int GetEnvironment(SH3Environment *out)
{
    if (!g_pSim || !g_pSim->m_lights)
        return SH3MOD_E_STATE;
    _SimMan *sim = (_SimMan *)utl::FindCtl(g_pSim->m_lights, 0x3880b761, false);
    const EnvSim *env = (const EnvSim *)g_pSim->HFindByID(0, ENVSIM_CLASSID, 3, 1);
    if (!sim || !env)
        return SH3MOD_E_STATE;
    const SEnvMgr &m = env->m_mgr;
    out->lightLevel = sim->GetLight();
    out->sunAltitude = m.m_fSunAltitude * 57.29578f;
    out->moonAltitude = m.m_fMoonAltitude * 57.29578f;
    out->moonPhase = m.m_fDayFraction;
    out->moonIllumination = (float)((1.0 - cos(6.283185307179586 * m.m_fDayFraction)) * 0.5);
    // the weather (WP5): the fields only (Clouds::GetWeather's formula, as SEnvMgr::Update's colours use it)
    const Clouds *c = m.m_pClouds;
    if (c) {
        float t = c->m_fTransition < 0 ? 0.0f : c->m_fTransition > 1.0f ? 1.0f : c->m_fTransition;
        out->clouds = c->m_nCurrentWeather;
        out->cloudWeather = (float)c->m_nCurrentWeather + ((float)c->m_nChangeToWeather - (float)c->m_nCurrentWeather) * t;
    } else {
        out->clouds = m.m_nCloudsType;
        out->cloudWeather = (float)m.m_nCloudsType;
    }
    out->fog = m.m_fog.m_nCurrent;
    out->rainIntensity = m.m_pRain ? m.m_pRain->m_fIntensity : 0.0f;
    out->windSpeed = m.m_fStartWindSpeed;
    out->windHeading = m.m_fStartWindHeading;
    out->stormFactor = m.m_fStormFactor;
    out->lightning = m.m_pFlash && m.m_pFlash->m_bActive ? 1 : 0;
    out->target.clouds = c ? c->m_nChangeToWeather : m.m_nCloudsType;
    out->target.precipitation = m.m_nPrecipitation;
    out->target.fog = m.m_fog.m_nTarget;
    out->target.windSpeed = m.m_fEndWindSpeed;
    out->target.windHeading = m.m_fEndWindHeading;
    out->nearLand = m.m_bGenActive ? 1 : 0;   // (0.2; the provider and report fields are the host's)
    // 0.5 (5B): the azimuths (the environment's: from east towards north, radians) as compass bearings, and the
    // directions of the sky positions it places the sun and the moon at
    float az[2] = { m.m_fSunAzimuth, m.m_fMoonAzimuth };
    float *bearing[2] = { &out->sunAzimuth, &out->moonAzimuth };
    for (int i = 0; i < 2; i++) {
        double b = 90.0 - az[i] * 57.29577951308232;
        b -= floor(b / 360.0) * 360.0;
        *bearing[i] = (float)b;
    }
    const float *pos[2] = { m.m_vSunPos, m.m_vMoonPos };
    float *dir[2] = { out->sunDirection, out->moonDirection };
    for (int i = 0; i < 2; i++) {
        double l = sqrt((double)pos[i][0] * pos[i][0] + (double)pos[i][1] * pos[i][1] + (double)pos[i][2] * pos[i][2]);
        for (int k = 0; k < 3; k++)
            dir[i][k] = l > 0.0 ? (float)(pos[i][k] / l) : 0.0f;
    } for (int k = 0; k < 3; k++) { out->sunPosition[k] = m.m_vSunPos[k]; out->moonPosition[k] = m.m_vMoonPos[k]; } out->sunLightHeight = m.m_pSunLight ? m.m_pSunLight->world.m[1][1] : 1.0f; out->cloudsFrom = c ? c->m_nFromWeather : out->clouds; out->cloudTransition = c ? c->m_fTransition : 1.5f;   // 0.13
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

// ------------------------------------------------------------------------------------------- the actions (WP4)
int PostCommand(int command, sh3iptr p1, sh3iptr p2, sh3iptr p3)
{
    return SH3Commands::PostCommand(command, p1, p2, p3) ? SH3MOD_OK : SH3MOD_E_REFUSED;
}

int CommandId(const char *name)
{
    return CMD_ID(SH3Commands::GetCommandID(name));
}

// Mode 18: a cause with its own limit (factor), as the game's causes lower the limit until the frame's end.
void CapTimeCompression(float cap)
{
    GetTimeComprManager()->SetTimeCompr(18, cap);
}

void CopyArg(char *dst, size_t size, const char *src)
{
    strncpy(dst, src, size - 1);
    dst[size - 1] = 0;
}

int RadioMessage(const char *from, const char *title, const char *text, bool sound)
{
    CMisUnitsConfig *units = g_pSim ? g_pSim->m_units : 0;
    if (!g_pRadioReports || !units || !units->m_pPlayerUnit)
        return SH3MOD_E_STATE;              // (ShowRadioMessage writes nothing without a player unit)
    static char f[256], t[256], m[2048];    // ShowRadioMessage takes char *; it copies them
    CopyArg(m, sizeof(m), text);
    if (from)
        CopyArg(f, sizeof(f), from);
    if (title)
        CopyArg(t, sizeof(t), title);
    g_radioSource = SH3RS_MOD;              // (5H H1: SH3OV_RADIO sees a mod's message as one)
    g_pRadioReports->ShowRadioMessage(g_pSim, &units->m_log2, m, sound, from ? f : 0, title ? t : 0);
    return SH3MOD_OK;
}

int CrewMessage(int station, const char *text)
{
    if (!g_pSim || !g_pSim->m_gameInfo || !g_pSim->m_units)
        return SH3MOD_E_STATE;
    if (station >= 0 && !g_pSim->m_gameInfo->IsCrewSlotFilled(station))
        return SH3MOD_E_NOTFOUND;           // (PostLogMessage drops the line then)
    g_pSim->m_gameInfo->PostLogMessage(text, station, g_pSim, -1, false, 0);
    return SH3MOD_OK;
}

int FontCount()
{
    return g_pMenuFonts ? g_pMenuFonts->m_count : 0;
}

// The camera the menus draw with (CGame::RenderMenus): SH3EV_RENDER's 2D layers are raised there.
sCamera *MenuCamera()
{
    return g_pGame && g_pGame->m_sim ? &g_pGame->m_sim->m_camera : 0;
}

void DrawString(float x, float yTop, const char *text, sh3u32 color, int font, int align)
{
    sCamera *cam = MenuCamera();
    CFont *f = g_pMenuFonts ? g_pMenuFonts->GetFont(font) : 0;
    if (!cam || !f)
        return;
    const float box = 4096.0f;              // the text box; flags 1 / 2 centre / right-align in it (as DrawLabel)
    if (align == SH3TA_CENTER)
        x -= box * 0.5f;
    else if (align == SH3TA_RIGHT)
        x -= box;
    static char buf[2048];
    CopyArg(buf, sizeof(buf), text);
    f->Render(cam, x, yTop, box, box, buf, (unsigned short)align, color, 1.0f, 1.0f, false, 0, 0, 0);
}

// Colour 0xRRGGBBAA as the floats of sCamera::DrawBitmap; the material's alpha is 254/255 (the value that makes it
// blended, as Kernel's line material), which the alpha makes up for.
void ColorFloats(sh3u32 c, float *r, float *g, float *b, float *a)
{
    *r = (float)((c >> 24) & 0xFF) / 255.0f;
    *g = (float)((c >> 16) & 0xFF) / 255.0f;
    *b = (float)((c >> 8) & 0xFF) / 255.0f;
    float al = (float)(c & 0xFF) / 254.0f;
    *a = al > 1.0f ? 1.0f : al;
}

void DrawMaterial(sMaterial *mat, float x, float yTop, float w, float h, sh3u32 color, const float *uv = 0)
{
    static const float kWhole[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    sCamera *cam = MenuCamera();
    if (!cam || !mat)
        return;
    if (!uv)
        uv = kWhole;
    float r, g, b, a;
    ColorFloats(color, &r, &g, &b, &a);
    cam->BeginDrawPrimitive(mat, 4, false);     // as the menus' bitmaps (DrawBitmapStretched)
    cam->DrawBitmap(x, yTop, w, h, -1.0f, r, g, b, a, uv[0], uv[1], uv[2] - uv[0], uv[3] - uv[1]);   // (start and size)
    cam->EndDrawPrimitive();
}

void DrawRect(float x, float yTop, float w, float h, sh3u32 color)
{
    static sMaterial *plain = 0;            // untextured: DrawBitmap colours it
    if (!plain)
        plain = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    DrawMaterial(plain, x, yTop, w, h, color);
}

void DrawLine(float x0, float y0, float x1, float y1, sh3u32 color)
{
    sCamera *cam = MenuCamera();
    if (!cam)
        return;
    cam->BeginLines(false);                 // as MenuUtils.cpp DrawLine
    cam->MoveTo2D(x0, y0, color);
    cam->LineTo2D(x1, y1, 0u);
    cam->EndLines();
}

// As the menus' cursors (CMenuInput::LoadCursors): the file manager's TGA loader and a material over it.
void *LoadImage(const char *gamePath, int *width, int *height)
{
    static char path[MAX_PATH];
    CopyArg(path, sizeof(path), gamePath);
    sTexture *tex = LoadTgaTexture(path, 0x29, 5, 0);
    if (!tex)
        return 0;
    *width = tex->width;
    *height = tex->height;
    return new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 1, tex, 0);
}

void DrawImage(void *image, float x, float yTop, float w, float h, sh3u32 color, const float *uv)
{
    DrawMaterial((sMaterial *)image, x, yTop, w, h, color, uv);
}

// ---- the scene's picture (5C C2): a screen-copy texture (DataFormat 3, as the sun halo's "SunBackBuffer"); its
// Update copies with the Kernel's GrabScreen from the current target (the multisampled one when there is one) into
// the texture's bottom left corner, rows counted from the bottom as the camera's viewport is.
sTexture *s_sceneTex = 0;
sMaterial *s_sceneMat = 0;
int s_sceneW = 0, s_sceneH = 0;             // the viewport s_sceneTex was made for

static int UpPow2(int n)
{
    int p = 1;
    while (p < n && p < 0x40000000)
        p <<= 1;
    return p;
}

bool CopyScene(void *camera, void **image, int *width, int *height, float uv[4])
{
    sCamera *cam = (sCamera *)camera;
    int w = cam->viewportRight - cam->viewportLeft, h = cam->viewportBottom - cam->viewportTop;
    if (w <= 0 || h <= 0)
        return false;
    if (!s_sceneTex || w != s_sceneW || h != s_sceneH) {
        int tw = sTexture::bForcePow2 ? UpPow2(w) : w, th = sTexture::bForcePow2 ? UpPow2(h) : h;
        if (tw > sTexture::maxdimensions || th > sTexture::maxdimensions)
            return false;
        char name[48];
        _snprintf(name, sizeof(name) - 1, "ModSceneTexture%dx%d", w, h);
        name[sizeof(name) - 1] = 0;
        sTexture *t = Tex.GetTexture(name);   // (one per size: a resolution change leaves the old one to the engine)
        if (!t)
            t = Tex.AddTexture(name, 0, (MatFlag)0x20, (TexFormat)9, tw, th, (DataFormat)3, (TexType)0, 1, true);
        if (!t || t->width < w || t->height < h)
            return false;
        s_sceneTex = t;
        s_sceneMat = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 1, t, 0);
        s_sceneW = w;
        s_sceneH = h;
    }
    bool made = s_sceneTex->renderTarget;   // (released by a device reset: Update makes it again and copies nothing)
    s_sceneTex->Update(0, 0, w, h, cam->viewportLeft, cam->viewportTop, 0, 0, 0);
    if (!made)
        s_sceneTex->Update(0, 0, w, h, cam->viewportLeft, cam->viewportTop, 0, 0, 0);
    if (!s_sceneTex->renderTarget || s_sceneTex->width < w || s_sceneTex->height < h)
        return false;
    *image = s_sceneMat;
    *width = w;
    *height = h;
    uv[0] = 0.0f;                           // (D3D's texture rows run top down: the copy is the last h rows)
    uv[1] = (float)(s_sceneTex->height - h) / (float)s_sceneTex->height;
    uv[2] = (float)w / (float)s_sceneTex->width;
    uv[3] = 1.0f;
    return true;
}

// ---- 3D drawing (step 3) with the scene's camera (CGameSim::DrawMuseum's).  Every point goes to camera space in
// double (map metres -> scene units, metres / 10, less the floating origin, less the camera), and the world
// transform is the identity (LoadModelViewMatrix(0)): lines with Kernel's line list (as the rain draws), quads and
// sprites with sCamera::DrawPrimitive (as the bitmap particles, camera-space points).
struct CamFrame {
    double t[3];                            // the camera's scene position, origin added back: map metres / 10
    float m[3][3];
};

void ToCamera(const CamFrame &f, const double base[3], const float *p, float out[3])
{
    double d[3] = { base[0] + p[0] * 0.1 - f.t[0], base[1] + p[1] * 0.1 - f.t[1], base[2] + p[2] * 0.1 - f.t[2] };
    for (int j = 0; j < 3; j++)
        out[j] = (float)(d[0] * f.m[0][j] + d[1] * f.m[1][j] + d[2] * f.m[2][j]);   // VectorInverseTransform
}

void PointColor(sPoint &p, sh3u32 c)
{
    ColorFloats(c, &p.r, &p.g, &p.b, &p.a);
}

// Quads in the order that faces the camera (the particles' corner order, clockwise on the screen), so that both
// sides show whatever the culling.
bool FacesCamera(const float a[3], const float b[3], const float c[3])
{
    float u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
    float v[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
    float n[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
    return n[0] * a[0] + n[1] * a[1] + n[2] * a[2] <= 0.0f;
}

void DrawShaded(const Draw3DCall &c, const CamFrame &f, const double base[3]);

void Draw3D(const Draw3DCall &c)
{
    static sMaterial *plain = 0;            // untextured: the vertex colours (as DrawRect's)
    static sPoint pts[4];
    static sPoint *list[5] = { &pts[0], &pts[1], &pts[2], &pts[3], 0 };
    sCamera *cam = (sCamera *)c.camera;
    if (!cam)
        return;
    CamFrame f;
    float o[3] = { 0.0f, 0.0f, 0.0f };
    if (g_pSim && g_pSim->m_loader && g_pSim->m_loader->World()) {
        const float *w = g_pSim->m_loader->World()->local.t;
        o[0] = w[0];
        o[1] = w[1];
        o[2] = w[2];
    }
    for (int i = 0; i < 3; i++) {
        f.t[i] = (double)o[i] + cam->world.t[i];
        for (int j = 0; j < 3; j++)
            f.m[i][j] = cam->world.m[i][j];
    }
    double base[3] = { c.origin[0] * 0.1, c.origin[1] * 0.1, c.origin[2] * 0.1 };
    if (c.kind == Draw3DCall::kTriangles) {
        DrawShaded(c, f, base);
        return;
    }
    bool world = c.layer == SH3RL_3D_WORLD;
    bool sky = c.layer == SH3RL_3D_SKY;     // (5C: the fog is already off, SkyBegin to SkyEnd)
    bool noFog = world && !(c.flags & SH3D3_FOG);
    if (noFog)
        sCamera::SetFog(0, 0, 0.0f, 0.0f, 1.0f);
    sCamera::EnableDepthTest(sky || (world && !(c.flags & SH3D3_NO_DEPTH_TEST)));
    sCamera::EnableDepthWrite(world && (c.flags & SH3D3_DEPTH_WRITE));
    if (c.flags & SH3D3_ADDITIVE)
        sCamera::SetBlendFunction((BlendFunc)5, (BlendFunc)1);     // (the particles' additive blending)
    sCamera::LoadModelViewMatrix(0);
    if (c.kind == Draw3DCall::kLines) {
        const SH3Vertex3D *v = (const SH3Vertex3D *)c.items;
        sCamera::SetLineStyle(1.0f, 0x1FFFF, false);
        cam->BeginLines(false);
        for (int i = 0; i + 1 < c.count; i += 2) {
            if (!(v[i].color & 0xFF) && !(v[i + 1].color & 0xFF))
                continue;
            float a[3], b[3];
            ToCamera(f, base, &v[i].x, a);
            ToCamera(f, base, &v[i + 1].x, b);
            cam->MoveTo3D(a, v[i].color ? v[i].color : 1u);          // (colour 0 would keep the last one)
            cam->LineTo3D(b, v[i + 1].color ? v[i + 1].color : 1u);
        }
        cam->EndLines();
        sCamera::SetLineStyle(1.0f, 0x1FFFF, false);
    } else {
        if (!plain)
            plain = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        cam->BeginDrawPrimitive(c.image ? (sMaterial *)c.image : plain, 4, false);
        if (c.kind == Draw3DCall::kQuads) {
            const SH3Vertex3D *v = (const SH3Vertex3D *)c.items;
            for (int i = 0; i + 3 < c.count; i += 4) {
                for (int k = 0; k < 4; k++) {
                    ToCamera(f, base, &v[i + k].x, &pts[k].x);
                    PointColor(pts[k], v[i + k].color);
                    pts[k].u = c.uv ? c.uv[0] + v[i + k].u * (c.uv[2] - c.uv[0]) : v[i + k].u;
                    pts[k].v = c.uv ? c.uv[1] + v[i + k].v * (c.uv[3] - c.uv[1]) : v[i + k].v;
                }
                if (!FacesCamera(&pts[0].x, &pts[1].x, &pts[2].x)) {
                    sPoint t = pts[1];
                    pts[1] = pts[3];
                    pts[3] = t;
                }
                cam->DrawPrimitive(list, false);
            }
        } else {
            const SH3Sprite3D *s = (const SH3Sprite3D *)c.items;
            static const float kU[4] = { 0.0f, 1.0f, 1.0f, 0.0f }, kV[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
            static const float kX[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, kY[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
            for (int i = 0; i < c.count; i++) {
                if (!(s[i].color & 0xFF))
                    continue;
                float p[3];
                ToCamera(f, base, &s[i].x, p);
                float h = s[i].size * 0.05f;            // half the side, scene units
                if (p[2] + h <= cam->zNear)
                    continue;                           // behind the camera
                for (int k = 0; k < 4; k++) {
                    pts[k].x = p[0] + kX[k] * h;
                    pts[k].y = p[1] + kY[k] * h;
                    pts[k].z = p[2];
                    PointColor(pts[k], s[i].color);
                    pts[k].u = c.uv ? c.uv[0] + kU[k] * (c.uv[2] - c.uv[0]) : kU[k];
                    pts[k].v = c.uv ? c.uv[1] + kV[k] * (c.uv[3] - c.uv[1]) : kV[k];
                }
                cam->DrawPrimitive(list, false);
            }
        }
        cam->EndDrawPrimitive();
    }
    if (c.flags & SH3D3_ADDITIVE)
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::EnableDepthWrite(true);
    sCamera::EnableDepthTest(world || sky);
    if (noFog)
        sCamera::SetFog(1, c.fogColor, c.fogStart, c.fogEnd, 1.0f);
}

// ---- the sky layer (5C C1).  Sky::AfterRender calls it right after the dome (SkyColor), with the camera drawing it
// (the scene's, or the water's reflection camera) and the dome's transform to that camera.
struct SkyFog { int type; unsigned color; float zmin, zmax, density; };
SkyFog s_skyFog;
sGeometry *s_skyGeometry = 0;               // the dome geometry s_skyNearest was measured on
float s_skyNearest = 0.0f;                  // its nearest vertex to its origin, scene units (unscaled)
float s_skyMain = 0.0f;                     // the layer's radius for the scene's camera (scene units; 5C C4)

bool SkyBegin(void *camera, void *dome, const void *transform, SkyLayerInfo *out)
{
    sCamera *cam = (sCamera *)camera;
    sObject *o = (sObject *)dome;
    const Transform3D *tr = (const Transform3D *)transform;
    sGeometry *g = o->geometry;
    if (!g || !g->vertices || g->numVertices <= 0 || !tr)
        return false;
    if (g != s_skyGeometry) {               // the dome's nearest point: a vertex (the far ones of a flat cap ignored)
        float far2 = 0.0f, near2 = 0.0f;
        for (int i = 0; i < g->numVertices; i++) {
            const float *v = g->vertices[i];
            float d = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
            far2 = d > far2 ? d : far2;
        }
        near2 = far2;
        for (int i = 0; i < g->numVertices; i++) {
            const float *v = g->vertices[i];
            float d = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
            if (d > far2 * 0.0001f && d < near2)
                near2 = d;
        }
        s_skyGeometry = g;
        s_skyNearest = sqrtf(near2);
    }
    float scale = 1e30f;                    // the transform's smallest axis scale
    for (int i = 0; i < 3; i++) {
        float s = sqrtf(tr->m[i][0] * tr->m[i][0] + tr->m[i][1] * tr->m[i][1] + tr->m[i][2] * tr->m[i][2]);
        scale = s < scale ? s : scale;
    }
    float off = sqrtf(tr->t[0] * tr->t[0] + tr->t[1] * tr->t[1] + tr->t[2] * tr->t[2]);   // the camera off the centre
    // a face between vertices is nearer than its corners (a chord): 0.9 of the nearest vertex is in front of the dome
    float r = s_skyNearest * scale * 0.9f - off;
    float zf = cam->zFar * 0.98f;
    r = r < zf ? r : zf;
    if (!(r > cam->zNear))
        return false;
    out->width = cam->viewportRight - cam->viewportLeft;
    out->height = cam->viewportBottom - cam->viewportTop;
    out->reflection = cam != sCamera::camlist;
    out->radius = r * 10.0f;
    if (!out->reflection)
        s_skyMain = r;
    SkyFog f = { sCamera::fogtype, (unsigned)sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity };
    s_skyFog = f;
    if (f.type)
        sCamera::SetFog(0, 0, 0.0f, 0.0f, 1.0f);
    return true;
}

void SkyEnd()
{
    sCamera::EnableDepthTest(true);
    sCamera::EnableDepthWrite(true);
    if (s_skyFog.type)
        sCamera::SetFog(s_skyFog.type, s_skyFog.color, s_skyFog.zmin, s_skyFog.zmax, s_skyFog.density);
}

// ---- mod shaders (5C C3): the engine's own shader objects (sVertexProgram, sPixelShader: assembly text, as the
// game's terrain and sun halo), drawn through its immediate primitives (FVF 0x452: position, normal, colour, four
// texture coordinates); the pixel shader as the global one (mode 1, as the sun halo's diffraction), the vertex
// program as the active one, both put back after the draw.
struct GameShader {
    sVertexProgram *vs;
    sPixelShader *ps;
    char *vsText, *psText;                  // (the objects keep pointers to them: freed after the objects)
};
char s_shaderName[] = "ModShader";

static char *CopyText(const char *t)
{
    if (!t)
        return 0;
    size_t n = strlen(t);
    char *c = new char[n + 1];
    memcpy(c, t, n + 1);
    return c;
}

void *ShaderCreate(const char *vertexAsm, const char *pixelAsm)
{
    GameShader *g = new GameShader;
    g->vsText = CopyText(vertexAsm);
    g->psText = CopyText(pixelAsm);
    g->vs = g->vsText ? new(__FILE__, __LINE__) sVertexProgram(s_shaderName, (unsigned char *)g->vsText,
                                                              (unsigned)strlen(g->vsText), false) : 0;
    g->ps = g->psText ? new(__FILE__, __LINE__) sPixelShader(s_shaderName, (unsigned char *)g->psText,
                                                            (unsigned)strlen(g->psText), false) : 0;
    return g;
}

static void ErrorText(const char *t, char *err, int n)
{
    _snprintf(err, n - 1, "%s", t ? t : "");
    err[n - 1] = 0;
    for (char *p = err; *p; p++)            // (one line in the log)
        if (*p == '\r' || *p == '\n')
            *p = ' ';
}

int ShaderCheck(void *shader, char *err, int n)
{
    GameShader *g = (GameShader *)shader;
    if (!sVertexProgram::bAvailable)        // (Init3DEngine sets it, with the device)
        return 1;
    if (g->ps && !sPixelShader::bAvailable)
        return SH3MOD_E_UNSUPPORTED;
    if (g->vs) {
        sVertexProgram *active = sVertexProgram::activeprogram;
        g->vs->Enable();                    // (Load is private: Enable loads it)
        sVertexProgram::activeprogram = active;
        if (g->vs->errorText) {
            if (strcmp(g->vs->errorText, "CreateVertexShader Error") == 0)
                return SH3MOD_E_UNSUPPORTED;
            ErrorText(g->vs->errorText, err, n);
            return SH3MOD_E_INVALID;
        }
        if (!g->vs->shader)
            return SH3MOD_E_UNSUPPORTED;
    }
    if (g->ps) {
        g->ps->Load();
        if (g->ps->errorText) {
            ErrorText(g->ps->errorText, err, n);
            return SH3MOD_E_INVALID;
        }
        if (!g->ps->shader)
            return SH3MOD_E_UNSUPPORTED;    // (CreatePixelShader refused the version)
    }
    return SH3MOD_OK;
}

void ShaderDestroy(void *shader)
{
    GameShader *g = (GameShader *)shader;
    if (g->vs)
        g->vs->DeleteMe();                  // (~ unloads it: no longer active)
    if (g->ps)
        g->ps->DeleteMe();                  // (and no longer the global pixel shader)
    delete[] g->vsText;
    delete[] g->psText;
    delete g;
}

static double s_shaderClock0 = -1.0;

static float ShaderSeconds()
{
    LARGE_INTEGER t, fq;
    if (!QueryPerformanceCounter(&t) || !QueryPerformanceFrequency(&fq) || !fq.QuadPart)
        return 0.0f;
    double s = (double)t.QuadPart / (double)fq.QuadPart;
    if (s_shaderClock0 < 0.0)
        s_shaderClock0 = s;
    return (float)fmod(s - s_shaderClock0, 1024.0);
}

void DrawShaded(const Draw3DCall &c, const CamFrame &f, const double base[3])
{
    static sMaterial *mat = 0;
    static sPoint pts[3];
    static sPoint *list[4] = { &pts[0], &pts[1], &pts[2], 0 };
    sCamera *cam = (sCamera *)c.camera;
    GameShader *g = (GameShader *)c.shader;
    if (!mat)
        mat = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 3, 0, 0);
    mat->transparent = true;                // (alpha blended, the shader's alpha)
    mat->twoSided = true;
    void *img[4] = { c.image, c.images[0], c.images[1], c.images[2] };
    const float *uv[4] = { c.uv, c.uvs[0], c.uvs[1], c.uvs[2] };
    int stages = sTextureManager::NumTMU < 4 ? sTextureManager::NumTMU : 4;
    for (int i = 0; i < 4; i++) {
        sTexture *t = i < stages && img[i] ? ((sMaterial *)img[i])->textures[0] : 0;
        if (!t && g->ps && i < stages)
            t = Tex.voidTex;                // (with a pixel shader every stage gets its coordinates)
        mat->textures[i] = t;
    }
    // the host's constants
    float k[16][4];
    memset(k, 0, sizeof(k));
    k[0][0] = cam->projX;
    k[0][2] = cam->centerX;
    k[1][1] = cam->projY;
    k[1][2] = cam->centerY;
    k[2][2] = cam->projZ;
    k[2][3] = cam->projZOffset;
    k[3][2] = 1.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            k[4 + i][j] = f.m[i][j];
    float w = (float)(cam->viewportRight - cam->viewportLeft), h = (float)(cam->viewportBottom - cam->viewportTop);
    k[7][0] = w;
    k[7][1] = h;
    k[7][2] = w > 0.0f ? 1.0f / w : 0.0f;
    k[7][3] = h > 0.0f ? 1.0f / h : 0.0f;
    k[8][0] = ShaderSeconds();
    SkyFog fog = { sCamera::fogtype, (unsigned)sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax,
                   sCamera::fogDensity };
    ColorFloats(fog.color, &k[9][0], &k[9][1], &k[9][2], &k[9][3]);
    k[9][3] = 1.0f;
    k[10][0] = fog.zmin;
    k[10][1] = fog.zmax;
    k[10][2] = fog.zmax > fog.zmin ? 1.0f / (fog.zmax - fog.zmin) : 0.0f;
    k[10][3] = fog.type ? 1.0f : 0.0f;
    k[11][0] = c.underwater ? 1.0f : 0.0f;
    k[11][1] = cam->zNear;
    k[11][2] = cam->zFar;
    k[11][3] = 0.1f;
    // the state
    bool world = c.layer == SH3RL_3D_WORLD, sky = c.layer == SH3RL_3D_SKY;
    if (fog.type)
        sCamera::SetFog(0, 0, 0.0f, 0.0f, 1.0f);
    sCamera::EnableDepthTest(sky || (world && !(c.flags & SH3D3_NO_DEPTH_TEST)));
    sCamera::EnableDepthWrite(world && (c.flags & SH3D3_DEPTH_WRITE));
    if (c.flags & SH3D3_ADDITIVE)
        sCamera::SetBlendFunction((BlendFunc)5, (BlendFunc)1);
    sCamera::LoadModelViewMatrix(0);
    ActivateMaterial(mat, true);            // (draws the game's pending primitives, with its shaders)
    PixelShaderMode psMode = sMaterial::PSMode;
    sPixelShader *psGlobal = sMaterial::pGlobalPixelShader;
    sVertexProgram *vsActive = sVertexProgram::activeprogram;
    sMaterial::SetGlobalPixelShader((PixelShaderMode)(g->ps ? 1 : 0), g->ps);
    if (g->vs) {
        g->vs->Enable();
        sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 16, k);
        if (c.vsCount)
            sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, SH3_SHADER_MOD_CONSTANT, c.vsCount,
                                            (void *)c.vsConst);
    } else
        sVertexProgram::Disable();
    if (g->ps && c.psCount)
        sPixelShader::LoadVParameters((VParamClass)0, (VParamType)0, 0, c.psCount, (void *)c.psConst);
    ActivateMaterial(mat, true);            // (now with the mod's pixel shader)
    cam->BeginDrawPrimitive(mat, 3, false);
    const SH3Vertex3D *v = (const SH3Vertex3D *)c.items;
    for (int i = 0; i + 2 < c.count; i += 3) {
        for (int p = 0; p < 3; p++) {
            const SH3Vertex3D &s = v[i + p];
            ToCamera(f, base, &s.x, &pts[p].x);
            PointColor(pts[p], s.color);
            for (int t = 0; t < 4; t++) {
                pts[p].tex[t][0] = uv[t] ? uv[t][0] + s.u * (uv[t][2] - uv[t][0]) : s.u;
                pts[p].tex[t][1] = uv[t] ? uv[t][1] + s.v * (uv[t][3] - uv[t][1]) : s.v;
            }
        }
        cam->DrawPrimitive(list, false);
    }
    cam->EndDrawPrimitive();                // (drawn with the mod's shaders)
    sVertexProgram::activeprogram = vsActive;
    sMaterial::SetGlobalPixelShader(psMode, psGlobal);
    for (int i = 0; i < 4; i++)
        mat->textures[i] = 0;               // (not counted: the images keep their textures)
    if (c.flags & SH3D3_ADDITIVE)
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::EnableDepthWrite(true);
    sCamera::EnableDepthTest(world || sky);
    if (fog.type)
        sCamera::SetFog(fog.type, fog.color, fog.zmin, fog.zmax, fog.density);
}

// ---- the sky's visibility (5C C4): the engine's occlusion queries (as the sun halo's), around a disc drawn with
// colour writes off and no depth writes, just in front of the dome (the sky layer's radius; without one, near the
// far plane): once without the depth test (its pixels on the screen), once with it (those nothing hides).
void *QueryCreate()
{
    if (!sOcclusionQuery::bAvailable)
        return 0;
    return new(__FILE__, __LINE__) sOcclusionQuery;
}

void QueryDestroy(void *q)
{
    delete (sOcclusionQuery *)q;
}

int QueryResult(void *q)
{
    sOcclusionQuery *o = (sOcclusionQuery *)q;
    if (!o->query)
        o->result = 0;                      // (a reset released it; the engine makes it again: no answer)
    else if (o->result == 0xffffffffu)
        o->Poll();
    if (o->result == 0xffffffffu)
        return -1;
    return o->result > 0x7fffffffu ? 0x7fffffff : (int)o->result;
}

void SkyQuery(void *camera, void *total, void *visible, float bearing, float elevation, float radius)
{
    static sMaterial *plain = 0;
    static sPoint pts[3];
    static sPoint *list[4] = { &pts[0], &pts[1], &pts[2], 0 };
    const int kSides = 24;
    sCamera *cam = (sCamera *)camera;
    const double rad = 3.14159265358979323846 / 180.0;
    double b = bearing * rad, e = elevation * rad;
    double m[3] = { sin(b) * cos(e), sin(e), cos(b) * cos(e) };   // the map's axes: x east, y up, z north
    float d[3];
    for (int j = 0; j < 3; j++)             // to the camera's axes (as ToCamera)
        d[j] = (float)(m[0] * cam->world.m[0][j] + m[1] * cam->world.m[1][j] + m[2] * cam->world.m[2][j]);
    float a[3] = { -d[2], 0.0f, d[0] };     // across the ray: d x up, else the camera's x
    float n = sqrtf(a[0] * a[0] + a[2] * a[2]);
    if (n < 1e-3f) {
        a[0] = 1.0f;
        a[2] = 0.0f;
    } else {
        a[0] /= n;
        a[2] /= n;
    }
    float c[3] = { d[1] * a[2] - d[2] * a[1], d[2] * a[0] - d[0] * a[2], d[0] * a[1] - d[1] * a[0] };
    float dist = s_skyMain > cam->zNear && s_skyMain < cam->zFar ? s_skyMain : cam->zFar * 0.98f;
    float r = dist * (float)tan(radius * rad);
    if (!plain) {
        plain = new(__FILE__, __LINE__) sMaterial(0xfffffffe, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);
        plain->twoSided = true;
    }
    unsigned char mask = sCamera::ColorMask;
    sCamera::LoadModelViewMatrix(0);
    sCamera::EnableDepthWrite(false);
    sCamera::SetColorMask(0);
    for (int pass = 0; pass < 2; pass++) {
        sOcclusionQuery *q = (sOcclusionQuery *)(pass ? visible : total);
        sCamera::EnableDepthTest(pass == 1);
        q->StartCounter();
        cam->BeginDrawPrimitive(plain, 3, false);
        for (int k = 0; k < kSides; k++) {
            double t0 = k * 2.0 * 3.14159265358979323846 / kSides, t1 = (k + 1) * 2.0 * 3.14159265358979323846 / kSides;
            float c0 = (float)cos(t0), s0 = (float)sin(t0), c1 = (float)cos(t1), s1 = (float)sin(t1);
            for (int j = 0; j < 3; j++) {
                (&pts[0].x)[j] = d[j] * dist;
                (&pts[1].x)[j] = d[j] * dist + (a[j] * c0 + c[j] * s0) * r;
                (&pts[2].x)[j] = d[j] * dist + (a[j] * c1 + c[j] * s1) * r;
            }
            for (int p = 0; p < 3; p++)
                PointColor(pts[p], 0xffffffffu);
            cam->DrawPrimitive(list, false);
        }
        cam->EndDrawPrimitive();
        q->StopCounter();
    }
    sCamera::SetColorMask(mask);
    sCamera::EnableDepthWrite(true);
    sCamera::EnableDepthTest(true);         // (the world layer's state, as Draw3D leaves it)
}

int KeyState(int vk)
{
    sInput *in = sInput::Input;
    if (!in || vk <= 0 || vk > 0xFF)
        return 0;
    return (in->keys[vk] != 0.0f ? 1 : 0) | (in->prevKeys[vk] != 0.0f ? 2 : 0);
}

bool KeyboardFree()
{
    return g_bActivated && !g_MenuInputCaptured_g3;
}

// The sound system's categories of the four volumes (CPageAudioSettings::SetVolume; SHSound::ApplyVolumes:
// VolumeGeneral 255, VolumeMusic 0, VolumeFx 4, VolumeSpeech 3).
int VolumeCategory(int option)
{
    switch (option) {
    case SH3OPT_VOLUME_MASTER: return 0xff;
    case SH3OPT_VOLUME_MUSIC: return 0;
    case SH3OPT_VOLUME_EFFECTS: return 4;
    case SH3OPT_VOLUME_SPEECH: return 3;
    }
    return -1;
}

// SH3OPT_VOLUME_HYDROPHONE: the player's sonar station (SoundCmd's CMD_Change_hydrophone_volume keeps its gain in
// 0.8..1.0 and sends it to the sound system while the hydrophone is on).
CSonarStation *PlayerSonarStation()
{
    return g_pSubWeapon ? g_pSubWeapon->m_pSonarStation : 0;
}

int GetVolume(int option)
{
    if (option == SH3OPT_VOLUME_HYDROPHONE) {
        CSonarStation *st = PlayerSonarStation();
        return st ? (int)floor(st->m_fHydrophoneVolume * 100.0f + 0.5f) : -1;
    }
    int cat = VolumeCategory(option);
    if (cat < 0 || !g_pGame || !g_pGame->m_sound)
        return -1;
    return (int)g_pGame->m_sound->Message(11, (uintptr_t)cat, 0);
}

void SetVolume(int option, int value)
{
    if (option == SH3OPT_VOLUME_HYDROPHONE) {
        CSonarStation *st = PlayerSonarStation();
        if (!st)
            return;
        st->m_fHydrophoneVolume = (float)value * 0.01f;
        if (st->IsActive() && !(char)st->IsHydrophoneDamaged() && g_pGame && g_pGame->m_sound)
            g_pGame->m_sound->Message(0x6E, *(unsigned int *)&st->m_fHydrophoneVolume, 0);   // SNDMSG_HYDROPHONE_VOLUME
        return;
    }
    int cat = VolumeCategory(option);
    if (cat >= 0 && g_pGame && g_pGame->m_sound)
        g_pGame->m_sound->Message(10, (uintptr_t)cat, (uintptr_t)value);
}

int PlaySound(const char *path, float volume)
{
    // the game's effects level: master x effects, as the sound system scales its own effects
    int master = GetVolume(SH3OPT_VOLUME_MASTER), fx = GetVolume(SH3OPT_VOLUME_EFFECTS);
    float level = master < 0 || fx < 0 ? volume : volume * (float)master * (float)fx / 10000.0f;
    return PlayWav(path, level);
}

int LockedTarget(SH3Contact *out)
{
    if (!g_pAimedContact)
        return SH3MOD_E_NOTFOUND;
    FillContact(g_pAimedContact, out);
    return SH3MOD_OK;
}

// The menus' modal OK box, as the load pages show their load error (the host calls it from SaveLoading).
void ShowMessage(const char *text)
{
    static char title[1] = "";
    static char buf[512];
    if (!g_pExitPrompt_r3)
        return;
    strncpy(buf, text, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = 0;
    g_pExitPrompt_r3->ShowOK(title, buf);
}

// The startup warnings (WP6): SH3MOD_STARTUP runs before the game window exists, so a plain message box.
void StartupMessage(const char *text)
{
    MessageBoxA(NULL, text, "Silent Hunter III", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
}

// The tunables registry (WP6, design 11.3): the list in ModTunableTable.h (empty in step 1), plus an end mark.
#define SH3MOD_TUNABLE_ROW(name, type, def, minimum, maximum, presentation, meaning) \
    { name, type, def, minimum, maximum, presentation, meaning },
const TunableDef kGameTunables[] = { SH3MOD_GAME_TUNABLES(SH3MOD_TUNABLE_ROW) { 0, 0, 0.0, 0.0, 0.0, false, 0 } };
typedef char TunableTableMatchesIndices[sizeof(kGameTunables) / sizeof(kGameTunables[0]) - 1 == SH3TUN_COUNT_ ? 1 : -1];
const TunableDef *Tunables(int *count)
{
    *count = (int)(sizeof(kGameTunables) / sizeof(kGameTunables[0])) - 1;
    return *count ? kGameTunables : 0;
}

// ------------------------------------------------------------------------------------------- step 7
// The game's categories of unit types (CPageLayout's GetUnitCategory, CGameInfo's renown count): 0..13 warships,
// 100.. merchants (GWX's data has 105 as well), 200..203 submarines, 300..306 aircraft, 400..408 land units.
int CategoryOf(long type)
{
    if (type >= 0 && type <= 13)
        return SH3CAT_WARSHIP;
    if (type >= 100 && type < 200)
        return SH3CAT_MERCHANT;
    if (type >= 200 && type < 300)
        return SH3CAT_SUBMARINE;
    if (type >= 300 && type < 400)
        return SH3CAT_AIRCRAFT;
    if (type >= 400 && type < 500)
        return SH3CAT_LAND;
    return SH3CAT_OTHER;
}

const unsigned kAIShipClass = 0x4dcab593;  // cmdr_AIShip (as UnitSpeed and NavMap's sensor display check it)

// A spawned unit's commander (CUnit::m_lTypeID holds it while the unit is in the 3D scene), or 0.
sVirtual *CommanderOf(CUnit *u) { return u->m_pObject ? (sVirtual *)u->m_lTypeID : 0; }

// The unit controls act on AI surface ships: their commander is a cmdr_AIShip once they are spawned (a ship whose
// commander left it at 80% damage has none: nothing steers it, a control waits).
int ControlCheck(SH3Unit h)
{
    CUnit *u = UnitOf(h);
    if (!u || (u->m_nFlags & 1))
        return SH3MOD_E_NOTFOUND;
    CMisUnitsConfig *cfg = g_pSim->m_units;
    int cat = CategoryOf(u->m_eType);
    if ((cfg && u == cfg->m_pPlayerUnit) || u->m_nCommander == 1 || u->m_nCommander == 2 ||
        (cat != SH3CAT_WARSHIP && cat != SH3CAT_MERCHANT))
        return SH3MOD_E_UNSUPPORTED;
    sVirtual *cmdr = CommanderOf(u);
    if (cmdr && !cmdr->IsKindOf(kAIShipClass))
        return SH3MOD_E_UNSUPPORTED;
    return SH3MOD_OK;
}

// A spawned ship takes the lead in the simulation (its commander re-forms the group on it, as LeaveFormation does);
// a group only on the map through the mission's own call (CMisUnitsConfig::SetGroupLeader: the leader and its
// network message, as when a leader sinks).
int SetGroupLeader(SH3Unit h, SH3Unit *previous)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    CUnitGroup *g = u->m_pGroup;
    if (!g)
        return SH3MOD_E_INVALID;
    *previous = g->m_pLeader ? HandleOf(g->m_pLeader) : SH3_NO_UNIT;
    if (g->m_pLeader == u)
        return SH3MOD_OK;
    sVirtual *cmdr = CommanderOf(u);
    if (cmdr && cmdr->IsKindOf(kAIShipClass))
        return SH3MOD_DEFAULT;
    g_pSim->m_units->SetGroupLeader(u);
    return SH3MOD_OK;
}

int CountList(SSimAutoList *l)
{
    int n = 0;
    for (; l; l = (SSimAutoList *)l->next)
        n++;
    return n;
}

// The class data from the game's platform library (CPlatformsLibrary::FindPlatform(CUnit *)), the hull's hit
// points and damage from its collisionable object (the hits SH3ColManager deals), the guns (free and engaged) and the
// flooding (as CheckDamage weighs it, about once a second) from an AI ship's commander.
int UnitDetails(SH3Unit h, SH3UnitDetails *out)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    out->category = CategoryOf(u->m_eType);
    out->groupSize = u->m_pGroup ? u->m_pGroup->m_units.m_size : 0;
    CPlatform *pl = g_pSim->m_simData ? g_pSim->m_simData->m_platforms.FindPlatform(u) : 0;
    if (pl) {
        out->tonnage = pl->m_fDisplacement;
        out->maxSpeed = pl->m_fMaxSpeed;
        out->length = pl->m_fLength;
        out->beam = pl->m_fWidth;
    }
    if (u->m_pObject) {
        ColisionableObject *c = (ColisionableObject *)utl::FindCtl(u->m_pObject, COLOBJECT_CLASSID, false);
        if (c && c->m_fHitPoints > 0.0f) {
            out->hitPoints = c->m_fHitPoints;
            float d = 1.0f - c->m_fHitPointsLeft / c->m_fHitPoints;
            out->damage = d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
        }
        sVirtual *cmdr = CommanderOf(u);
        if (cmdr && cmdr->IsKindOf(kAIShipClass)) {
            cmdr_AIShip *s = (cmdr_AIShip *)cmdr;
            out->guns = CountList(s->m_pUnits) + (s->m_pArmament ? CountList(s->m_pArmament->m_pWeapons) : 0);
            float f = *(float *)&s->m_nFloodBits;
            out->flooding = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
        }
    }
    return SH3MOD_OK;
}

// ---- step 5A A5: the AI queries.  A spawned unit's commander (CommanderOf) is a cmdr_AIUnit; a fight commander
// (cmdr_AIFight: every ship, aircraft, shore battery and the player's boat) has the contact list m_pContacts (CAIPoint,
// linked by next; a point's m_Link targets the contact's commander, whose m_pRecord is its unit, as cmdr_AIFight and
// cmdr_AIShip read it); a ship commander (cmdr_AIShip; the aircraft's and the player's derive from it) has the target
// point, the orders, the groups and CheckDamage's sums.  Positions in the simulation's frames are metres from the
// floating origin (scene units x 10), as SH3Sim's CSimController::FromScene adds them back.
const unsigned kAIUnitClass = 0x4f5e4ae3;   // cmdr_AIUnit (Sim/AICmdr.h AIUNIT_CLASSID)
const unsigned kAIFightClass = 0xe3515253;  // cmdr_AIFight (AIFIGHT_CLASSID)
const unsigned kShipClass = 0x2dd99997;     // unit_Ship (Sim/Hydro.h SHIP_CLASSID)

cmdr_AIUnit *AICommanderOf(CUnit *u)
{
    sVirtual *c = CommanderOf(u);
    return c && c->IsKindOf(kAIUnitClass) ? (cmdr_AIUnit *)c : 0;
}

SH3Unit PointUnit(const CAIPoint *p)
{
    cmdr_AIUnit *c = p ? (cmdr_AIUnit *)p->m_Link.m_pTarget : 0;
    return c && c->m_pRecord ? HandleOf(c->m_pRecord) : SH3_NO_UNIT;
}

// ---- the sensors (5D D1): the player's boat's are its CSensorsCtl's (the scene makes one for the player only), an
// AI unit's its fight commander's armament (one a kind).
static float AcosDeg(float c)
{
    c = c < -1.0f ? -1.0f : c > 1.0f ? 1.0f : c;
    return (float)(acos(c) * 57.29577951308232);
}

// 5D D1 (SH3F_CONTACT_REPORT's context): a contact's unit and its sensor flags
SH3Unit ContactUnitOf(const void *contact)
{
    CUnit *u = ContactUnit((sUnitContact *)contact);
    return u ? HandleOf(u) : SH3_NO_UNIT;
}
sh3u32 ContactFlags(const void *contact) { return ((const sUnitContact *)contact)->m_flags; }

int Sensor(SH3Unit h, int index, SH3SensorInfo *out)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    CSensorsCtl *ctl = g_pSubWeapon && g_pSubWeapon->m_pSonarStation ? g_pSubWeapon->m_pSonarStation->m_pSensors : 0;
    if (ctl && ctl->m_pUnit == u) {
        int n = 0;
        for (int i = 0; i < 10; i++) {
            CSensorData *s = (CSensorData *)ctl->m_sensors[i].Get();
            if (!s || n++ != index)
                continue;
            int t = s->m_nSensorType;
            out->kind = t == 1 ? SH3SK_VISUAL : t == 2 ? SH3SK_RADAR : t == 4 ? SH3SK_SONAR : t == 8 ? SH3SK_HYDROPHONE
                      : t == 0x10 ? SH3SK_RADAR_WARNING : t == 0x20 ? SH3SK_RADIO_DF : 0;
            out->player = 1;
            out->slot = i;
            out->on = s->m_bManned && (s->m_nFlags & 2) ? 1 : 0;
            out->available = ctl->m_bSensorActive[i] ? 1 : 0;
            out->maxRange = s->m_fMaxRange;
            out->preciseRange = s->m_fPreciseRange;
            out->minHeight = s->m_fMinHeight;
            out->maxHeight = s->m_fMaxHeight;
            out->height = s->m_fHeight;
            out->minMountHeight = s->m_fMinSensorHeight;
            out->maxMountHeight = s->m_fMaxSensorHeight;
            out->efficiency = ctl->m_fEfficiency[i];
            out->damage = ctl->m_fDamage[i];
            out->sweepPeriod = s->m_fSweepPeriod;
            out->sweepArc = s->m_fSweepArc;
            return SH3MOD_OK;
        }
        return SH3MOD_E_NOTFOUND;
    }
    cmdr_AIUnit *c = AICommanderOf(u);
    if (!c)
        return SH3MOD_E_UNSUPPORTED;
    if (!c->IsKindOf(kAIFightClass) || !((cmdr_AIFight *)c)->m_pArmament)
        return SH3MOD_E_NOTFOUND;           // (no sensors)
    static const int kKind[4] = { SH3SK_VISUAL, SH3SK_RADAR, SH3SK_HYDROPHONE, SH3SK_SONAR };
    int n = 0;
    for (int i = 0; i < 4; i++) {
        obj_Sensor *s = ((cmdr_AIFight *)c)->m_pArmament->m_apSensors[i];
        if (!s || n++ != index)
            continue;
        out->kind = s->m_nType >= 0 && s->m_nType < 4 ? kKind[s->m_nType] : 0;
        out->slot = i;
        out->on = out->available = s->m_bSwitchedOn ? 1 : 0;
        out->minRange = s->m_fMinRange;
        out->maxRange = s->m_fMaxRange;
        out->minHeight = s->m_fMinHeight;
        out->maxHeight = s->m_fMaxHeight;
        out->minBearing = AcosDeg(s->m_fMaxBearing);   // (Init keeps cos(MinBearing) in m_fMaxBearing, and so on)
        out->maxBearing = AcosDeg(s->m_fMinBearing);
        out->minElevation = AcosDeg(s->m_fMaxElevation);
        out->maxElevation = AcosDeg(s->m_fMinElevation);
        out->sensitivity = s->m_fSensitivity;
        return SH3MOD_OK;
    }
    return SH3MOD_E_NOTFOUND;
}

int AIContact(SH3Unit h, int index, SH3AIContact *out)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    cmdr_AIUnit *c = AICommanderOf(u);
    if (!c)
        return SH3MOD_E_UNSUPPORTED;
    if (!c->IsKindOf(kAIFightClass))
        return SH3MOD_E_NOTFOUND;           // (a commander without sensors holds no contact)
    CAIPoint *p = ((cmdr_AIFight *)c)->m_pContacts;
    for (int i = 0; p && i < index; i++)
        p = (CAIPoint *)p->next;
    if (!p)
        return SH3MOD_E_NOTFOUND;
    out->target = PointUnit(p);
    out->flags = p->m_nFlags & 0x7fu;
    out->level = p->m_nLevel;
    out->unseenTime = p->m_fUnseenTime;
    for (int k = 0; k < 4; k++)
        out->rate[k] = p->m_afRate[k];
    float o[3] = { 0.0f, 0.0f, 0.0f };
    if (g_pSim->m_loader && g_pSim->m_loader->World()) {
        const float *w = g_pSim->m_loader->World()->local.t;
        o[0] = w[0];
        o[1] = w[1];
        o[2] = w[2];
    }
    out->x = o[0] * 10.0f + p->m_fPosX;
    out->y = o[1] * 10.0f + p->m_fPosY;
    out->z = o[2] * 10.0f + p->m_fPosZ;
    out->range = p->m_fRange;
    out->speed = p->m_fSpeed;
    return SH3MOD_OK;
}

int SumLeft(SSimAutoList *list, bool racks)
{
    int n = 0;
    for (SSimAutoList *e = list; e; e = (SSimAutoList *)e->next) {
        if (!e->m_nMember)
            continue;
        if (racks) {
            wpn_DCRack *r = (wpn_DCRack *)e->m_nMember;
            for (int i = 0; i < r->m_nRecs && r->m_pRecs; i++)
                n += r->m_pRecs[i].m_nLeft > 0 ? r->m_pRecs[i].m_nLeft : 0;
        } else {
            wpn_KGun *k = (wpn_KGun *)e->m_nMember;
            for (int i = 0; i < k->m_nRecs && k->m_pRecs; i++)
                n += k->m_pRecs[i].m_nLeft > 0 ? k->m_pRecs[i].m_nLeft : 0;
        }
    }
    return n;
}

int AIState(SH3Unit h, SH3AIState *out)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    cmdr_AIUnit *c = AICommanderOf(u);
    if (!c)
        return SH3MOD_E_UNSUPPORTED;
    out->kind = c->m_nKind;
    out->skill = c->m_fSkill;
    out->hostileTime = c->m_dHostile > 0.0 ? (float)c->m_dHostile : 0.0f;
    out->attackers = c->m_nAttackers;
    if (c->IsKindOf(kAIFightClass))
        for (CAIPoint *p = ((cmdr_AIFight *)c)->m_pContacts; p; p = (CAIPoint *)p->next)
            out->contacts++;
    if (!c->IsKindOf(kAIShipClass))
        return SH3MOD_OK;
    cmdr_AIShip *s = (cmdr_AIShip *)c;
    out->target = PointUnit((const CAIPoint *)s->m_nTargetPoint);
    const CAIShipOrder *o = (const CAIShipOrder *)s->m_pOrders;
    out->order = o ? o->m_nType : SH3AIO_NONE;
    for (; o; o = (const CAIShipOrder *)o->next)
        out->orders++;
    const CAIShipGroup *g = (const CAIShipGroup *)s->m_pLedGroups;
    if (g)
        out->groupLeader = 1;
    else
        g = s->m_pFollowGroup;
    if (g) {
        out->groupKind = g->m_nType;
        out->groupTime = g->m_fTime > 0.0f ? g->m_fTime : 0.0f;
    }
    out->damage = *(const float *)&s->m_nDamageBits;
    out->flooding = *(const float *)&s->m_nFloodBits;
    out->evading = s->m_nTorpedoSeen != 0;
    out->guns = CountList(s->m_pUnits) + (s->m_pArmament ? CountList(s->m_pArmament->m_pWeapons) : 0);
    sVirtual *ship = (sVirtual *)s->m_nShip;
    if (ship && ship->IsKindOf(kShipClass)) {
        unit_Ship *us = (unit_Ship *)ship;
        out->depthCharges = SumLeft(us->m_pRacks, true) + SumLeft(us->m_pKGuns, false);
        for (SSimAutoList *e = us->m_pHedgehogs; e; e = (SSimAutoList *)e->next)
            if (e->m_nMember && ((wpn_Hedgehog *)e->m_nMember)->m_nLaunches > 0)
                out->hedgehogSalvos += ((wpn_Hedgehog *)e->m_nMember)->m_nLaunches;
    }
    return SH3MOD_OK;
}

// The group's members: the leader first, then the others in the group's order.
SH3Unit GroupMember(SH3Unit h, int index)
{
    CUnit *u = UnitOf(h);
    if (!u || !u->m_pGroup)
        return SH3_NO_UNIT;
    CUnitGroup *g = u->m_pGroup;
    int k = 0;
    if (g->m_pLeader) {
        if (index == 0)
            return HandleOf(g->m_pLeader);
        k = 1;
    }
    for (int i = 0; i < g->m_units.m_size; i++) {
        CUnit *m = g->m_units.m_data[i];
        if (m == g->m_pLeader)
            continue;
        if (k++ == index)
            return HandleOf(m);
    }
    return SH3_NO_UNIT;
}

// A mod's control text: the menu item keeps the pointer (MenuText::SetText), so each control id has its own buffer
// for the rest of the run (at most the host's 1024 registered ids).
struct UiText {
    unsigned control;
    char *text;
};
std::vector<UiText> s_uiTexts;

char *UiTextBuffer(unsigned control)
{
    for (size_t i = 0; i < s_uiTexts.size(); i++)
        if (s_uiTexts[i].control == control)
            return s_uiTexts[i].text;
    UiText t = { control, new char[256] };
    s_uiTexts.push_back(t);
    return t.text;
}

// A control on the game's pages (all of them are under the game's menu root, CGame), with the menu library's states:
// m_state 1 takes the mouse (CMenuInput::IsMouseOver wants 1) and its hot key (MenuButton::Action returns at 0 and
// 2); 2 is drawn but takes neither (disabled); 0 is neither drawn (the controls' Draw returns at 0) nor takes input,
// and with alpha 0 (MenuItem::Show at once) it is hidden.  A check box's state as its click sets it; the text.
// SH3UIF_TEXT_ONLY changes the text alone.
int UiControl(unsigned control, unsigned flags, const char *text)
{
    MenuItem *it = g_pGame ? g_pGame->FindByID(control, 0, true) : 0;
    if (!it)
        return SH3MOD_E_NOTFOUND;
    if (flags & SH3UIF_TEXT_ONLY) {
        if (text) {
            char *buf = UiTextBuffer(control);
            CopyText(buf, 256, text);
            it->SetText(buf);
        }
        return SH3MOD_OK;
    }
    it->Show(!(flags & SH3UIF_HIDDEN), 0.0f, true);
    it->m_state = (flags & SH3UIF_HIDDEN) ? 0 : (flags & SH3UIF_DISABLED) ? 2 : 1;
    if (it->IsKindOf(MCID_CHECK_BOX)) {
        MenuCheckBox *c = (MenuCheckBox *)it;
        c->m_checked = (flags & SH3UIF_CHECKED) != 0;
        if (!c->m_checkBoxWidth)
            c->m_focusable = c->m_checked ? 3 : 1;
    }
    if (text) {
        char *buf = UiTextBuffer(control);
        CopyText(buf, 256, text);
        it->SetText(buf);
    }
    return SH3MOD_OK;
}

// A prop: a copy of a library model's hierarchy that shares its geometries (new scene objects in no list, as a clone
// is), with no controllers, render controllers or sub-objects: it draws, it does nothing.  It hangs under the unit's
// 3D object as its equipment does (CGameSim's equipment pass), so it moves and rolls with the unit, and goes when the
// game deletes that object.  The record keeps the object and a tag in its ID[1]: before each use the prop is looked
// for among the unit's object's children (pointer and tag), so a prop deleted with its unit is never touched.
struct PropRec {
    SH3Unit unit;
    sObject *root;
    unsigned tag;
};
unsigned s_propTag = 0x5d000001;

sObject *CopyGeometry(sObject *src, sObject *parent)
{
    sObject *o = new sObject(parent, src->geometry, 0);
    o->local = src->local;
    o->local.flag = true;
    o->visible = src->visible;
    for (sObject *c = src->child; c; c = c->sibling)
        CopyGeometry(c, o);
    return o;
}

// Offset (metres in the unit's frame) and heading (degrees from the bow, clockwise seen from above) into the local
// transform: scene units are metres / 10; the frame's z is ahead (column 2), x to starboard, y up.
void PlaceProp(sObject *o, const float *offset, float heading)
{
    float a = heading * 0.017453292f, c = cosf(a), s = sinf(a);
    o->local.m[0][0] = c;    o->local.m[0][1] = 0.0f; o->local.m[0][2] = s;
    o->local.m[1][0] = 0.0f; o->local.m[1][1] = 1.0f; o->local.m[1][2] = 0.0f;
    o->local.m[2][0] = -s;   o->local.m[2][1] = 0.0f; o->local.m[2][2] = c;
    o->local.t[0] = offset[0] * 0.1f;
    o->local.t[1] = offset[1] * 0.1f;
    o->local.t[2] = offset[2] * 0.1f;
    o->local.flag = true;
    o->UpdateMatrix(1);
}

sObject *LiveProp(PropRec *p, sObject **parentOut)
{
    if (!g_inMission)
        return 0;
    CUnit *u = UnitOf(p->unit);
    sObject *parent = u ? u->m_pObject : 0;
    if (!parent)
        return 0;
    for (sObject *c = parent->child; c; c = c->sibling)
        if (c == p->root && c->ID[1] == p->tag) {
            if (parentOut)
                *parentOut = parent;
            return c;
        }
    return 0;
}

void *SpawnProp(const char *model, SH3Unit unit, const float *offset, float heading, int *err)
{
    CUnit *u = UnitOf(unit);
    sObject *lib = g_pSim ? g_pSim->m_equipmentLib : 0;
    if (!u || !u->m_pObject || !lib || !lib->child) {
        *err = SH3MOD_E_NOTFOUND;
        return 0;
    }
    char name[64];
    CopyText(name, sizeof(name), model);
    sStdNameFinder finder(name);
    sObject *src = lib->child->HierarchySweep(&finder, 0, 2);
    if (!src) {
        *err = SH3MOD_E_NOTFOUND;
        return 0;
    }
    PropRec *p = new PropRec;
    p->unit = unit;
    p->tag = s_propTag++;
    p->root = CopyGeometry(src, u->m_pObject);
    p->root->ID[1] = p->tag;
    PlaceProp(p->root, offset, heading);
    return p;
}

int MoveProp(void *prop, const float *offset, float heading)
{
    sObject *o = LiveProp((PropRec *)prop, 0);
    if (!o)
        return SH3MOD_E_NOTFOUND;
    PlaceProp(o, offset, heading);
    return SH3MOD_OK;
}

void RemoveProp(void *prop)                 // (at the mission's end the game's scene takes them with it)
{
    PropRec *p = (PropRec *)prop;
    sObject *parent = 0;
    sObject *o = LiveProp(p, &parent);
    if (o)
        parent->RemoveChild(o, false, true);
    delete p;
}

// GetRandom's seed (step 5A): the game's random state, read without drawing.  Random32 steps it (state * 0x7ff8a3ed +
// 0x2aa01d31, Kernel Math.cpp); the inverse step (0x1f6931e5 is the multiplier's inverse mod 2^32) gives the state
// before, and RandomSeed puts it back, so the game's sequence goes on untouched.  (Kernel's [Debug] RandomLog would
// list the draw and the seed.)
unsigned RandomState()
{
    unsigned next = Random32();
    unsigned state = (next - 0x2aa01d31u) * 0x1f6931e5u;
    RandomSeed(state);
    return state;
}

// GetCareer (step 5A A4): the career as the game holds it during a patrol.  g_PlayerName is the captain and the name
// of the career folder (data\cfg\Careers\<name> of the user folder, as CGameInfo's career files); the boat's names are
// those of playersettings' [PLAYER_SUBMARINE] (m_subUnitName, m_subClassName); the flotilla is the career's entry of
// m_flotList and the base m_startLocation + 750, both menu string ids (as the radio reports and the patrol records
// use them).  During a patrol m_curPatrol counts the patrols before it (SaveCareer fills record m_curPatrol; the
// radio report prints m_curPatrol + 1).
int GetCareer(SH3CareerInfo *out)
{
    CGameInfo *gi = g_pSim ? g_pSim->m_gameInfo : 0;
    if (!gi || !g_PlayerName[0])
        return SH3MOD_E_STATE;
    CopyText(out->captain, sizeof(out->captain), g_PlayerName);
    CopyText(out->boat, sizeof(out->boat), gi->m_subUnitName);
    CopyText(out->boatClass, sizeof(out->boatClass), gi->m_subClassName);
    int number = 0;
    for (const char *p = out->boat; *p; p++) {
        if (*p >= '0' && *p <= '9') {
            while (*p >= '0' && *p <= '9' && number < 100000)
                number = number * 10 + (*p++ - '0');
            break;
        }
    }
    out->boatNumber = number;
    out->boatType = g_CampaignMode;
    if (gi->m_flotillaIdx >= 0 && gi->m_flotillaIdx < 10 && gi->m_flotList[gi->m_flotillaIdx] > 0) {
        out->flotilla = gi->m_flotList[gi->m_flotillaIdx];
        CopyText(out->flotillaName, sizeof(out->flotillaName), g_MenuStrings.GetString(out->flotilla));
    }
    out->base = gi->m_startLocation + 750;
    CopyText(out->baseName, sizeof(out->baseName), g_MenuStrings.GetString(out->base));
    out->rank = g_PlayerRank;
    out->renown = g_PlayerRenown;
    out->patrol = gi->m_curPatrol + 1;
    char folder[1024];
    _snprintf(folder, sizeof(folder), "%s\\data\\cfg\\Careers\\%s\\", GetUserPath(), g_PlayerName);
    folder[sizeof(folder) - 1] = 0;
    if (strlen(folder) < sizeof(out->folder))
        strcpy(out->folder, folder);
    return SH3MOD_OK;
}

// The current patrol's area (5G G2, SH3EV_PATROL_START): CCareer::m_patrolArea, as UpdateCareerRank drew it ("NULL"
// when the boat lies in a port not its flotilla's).
int CareerArea(char *out, int size)
{
    CGameInfo *gi = g_pSim ? g_pSim->m_gameInfo : 0;
    if (!gi || !g_PlayerName[0] || !out || size < 1)
        return SH3MOD_E_STATE;
    CopyText(out, size, gi->m_patrolArea);
    return SH3MOD_OK;
}

// ---- 5G G2 part 2: the career's records and changes (the host checked the values: ModCareer.cpp).  The records are
// CGameInfo's: m_patrols[career][0..m_curPatrol-1] the finished patrols; the changes as the game's own code makes
// them (g_PlayerRenown, g_PlayerMedals as PlayerAwardMedals fills them, m_patrolArea, the transfer page's confirm).
CGameInfo *GameCareerInfo()
{
    CGameInfo *gi = g_pSim ? g_pSim->m_gameInfo : 0;
    return gi && g_PlayerName[0] && (g_gameMode == 1 || g_gameMode == 7) ? gi : 0;
}

int GameCareerPatrol(int patrol, SH3CareerPatrol *out)
{
    CGameInfo *gi = GameCareerInfo();
    if (!gi)
        return SH3MOD_E_STATE;
    if (patrol < 1 || patrol > gi->m_curPatrol)
        return SH3MOD_E_NOTFOUND;
    int career = gi->GetCurrentCareer();
    ModCareerFillPatrol(out, career, patrol - 1);
    out->finished = gi->m_careers[career][patrol - 1].m_finished ? 1 : 0;
    return SH3MOD_OK;
}

int GameSunkShip(int patrol, int index, SH3SunkShip *out)
{
    CGameInfo *gi = GameCareerInfo();
    if (!gi)
        return SH3MOD_E_STATE;
    if (patrol < 1 || patrol > gi->m_curPatrol)
        return SH3MOD_E_NOTFOUND;
    const SPatrol &p = gi->m_patrols[gi->GetCurrentCareer()][patrol - 1];
    int count = p.m_kills < 0 ? 0 : p.m_kills > 100 ? 100 : p.m_kills;
    if (index >= count)
        return SH3MOD_E_NOTFOUND;
    memcpy(out->name, p.m_sunkShips[index].m_name, sizeof(p.m_sunkShips[index].m_name));
    out->name[sizeof(p.m_sunkShips[index].m_name) - 1] = 0;
    memcpy(out->shipClass, p.m_sunkShips[index].m_class, sizeof(p.m_sunkShips[index].m_class));
    out->shipClass[sizeof(p.m_sunkShips[index].m_class) - 1] = 0;
    out->tonnage = p.m_sunkShips[index].m_tonnage;
    return SH3MOD_OK;
}

int GameDestroyedUnit(int index, SH3DestroyedUnit *out)
{
    if (!g_pSim || !g_pSim->m_units)
        return SH3MOD_E_STATE;
    const CDestroyedUnits &d = g_pSim->m_units->m_destroyed;
    CDestroyedUnit *u = d.m_pFirst;
    for (int i = 0; u && i < index && i < d.m_nCount; i++)
        u = (CDestroyedUnit *)u->next;
    if (!u || index >= d.m_nCount)
        return SH3MOD_E_NOTFOUND;
    CopyText(out->name, sizeof(out->name), u->m_pszName ? u->m_pszName : "");
    CopyText(out->unitClass, sizeof(out->unitClass), u->m_pszClass ? u->m_pszClass : "");
    out->type = u->m_eType;
    out->side = u->m_nSide;
    out->tonnage = u->m_nTonnage;
    out->date = u->m_nDate;
    out->time = u->m_nTime;
    return SH3MOD_OK;
}

int GameCareerRenown(float renown)
{
    if (!GameCareerInfo())
        return SH3MOD_E_STATE;
    g_PlayerRenown = renown;
    return SH3MOD_OK;
}

int GameCaptainMedal(int slot, bool awarded)
{
    static const int kSlotMedal[10] = { 4, 5, 6, 7, 8, 9, 10, 1, 2, 3 };   // PlayerAwardMedals' ids per slot
    CGameInfo *gi = GameCareerInfo();
    if (!gi)
        return SH3MOD_E_STATE;
    int v = awarded ? (g_PlayerMedals[slot] != -1 ? g_PlayerMedals[slot] : kSlotMedal[slot]) : -1;
    g_PlayerMedals[slot] = v;
    if (gi->m_curPatrol > 0)                // (the last finished patrol's record, PlayerAwardMedals' mirror)
        gi->m_careers[gi->GetCurrentCareer()][gi->m_curPatrol - 1].m_medals[slot] = v;
    return SH3MOD_OK;
}

int GamePatrolGrid(const char *area)
{
    CGameInfo *gi = GameCareerInfo();
    if (!gi || strlen(area) >= sizeof(gi->m_patrolArea))
        return SH3MOD_E_STATE;
    strcpy(gi->m_patrolArea, area);
    strcpy(gi->m_patrols[gi->GetCurrentCareer()][gi->m_curPatrol].m_patrolArea, area);
    return SH3MOD_OK;
}

// SetFlotilla: CPageTransfer::Message's confirm without its page (the flotilla's index in m_flotList, its base,
// the transfer's days, the base of the new date and a drawn area, as the page draws it)
int GameFlotilla(int flotilla)
{
    CGameInfo *gi = GameCareerInfo();
    if (!gi)
        return SH3MOD_E_STATE;
    int idx = -1;
    for (int i = 0; i < 10 && gi->m_flotList[i] != -1; i++)
        if (gi->m_flotList[i] == flotilla)
            idx = i;
    int f = flotilla - 0x386;
    if (idx < 0 || f < 0 || f >= gi->m_nbFlotilla || gi->m_flotillas[f].m_nbBases < 1)
        return SH3MOD_E_NOTFOUND;
    long date0, time0;                      // (active as the transfer page lists them)
    AddMinutesToDateAndTime((g_startYear * 100 + g_startMonth) * 100 + g_startDay, g_startHour * 100 + g_startMinute,
                            0x9d80, &date0, &time0);
    int last = gi->m_flotillas[f].m_nbBases - 1;
    if (date0 < (gi->m_flotillas[f].m_date[0] * 100 + gi->m_flotillas[f].m_month[0]) * 100 + 1
        || date0 >= (gi->m_flotillas[f].m_date1[last] * 100 + gi->m_flotillas[f].m_month1[last]) * 100 + 0x1f)
        return SH3MOD_E_NOTFOUND;
    gi->m_flotillaIdx = idx;
    UpdateFlotillaBase();
    AdvanceCareerDays(gi->m_transferFlotilla);
    int date = (g_startYear * 100 + g_startMonth) * 100 + g_startDay;
    for (int j = 0; j < gi->m_flotillas[f].m_nbBases; j++) {
        int end = (gi->m_flotillas[f].m_date1[j] * 100 + gi->m_flotillas[f].m_month1[j]) * 100 + 0x1f;
        if (date >= (gi->m_flotillas[f].m_date[0] * 100 + gi->m_flotillas[f].m_month[0]) * 100 + 1 && date < end) {
            gi->m_crtPort = gi->m_flotillas[f].m_base[j] - 0x2ee;
            gi->m_departurePointLong = gi->m_flotillas[f].m_departurePointLong[j];
            gi->m_departurePointLat = gi->m_flotillas[f].m_departurePointLat[j];
            gi->m_departurePointHeading = gi->m_flotillas[f].m_heading[j];
            int years = g_startYear - gi->m_flotillas[f].m_date[0];
            int r = (int)((Random32() * 2.3283064365386963e-10) * 5.0);
            strcpy(gi->m_patrolArea, gi->m_flotillas[f].m_months[years][g_startMonth - 1][g_CampaignMode][r]);
            break;
        }
    }
    return SH3MOD_OK;
}

// ---- 5H H1 part 3: the radio (CRadioReports' rule with SH3OV_RADIO's answer, CMisUnitsConfig's counters and its
// radio log m_log2, ReportUnit as the timers' reports call it)
bool GameRadioCanReceive()
{
    return g_pRadioReports && g_pSim && g_pSim->m_units && g_pRadioReports->AreRadioReportsOn();
}

int GameRadioState(SH3RadioState *out)
{
    CMisUnitsConfig *u = g_pSim ? g_pSim->m_units : 0;
    if (!u || !g_pRadioReports)
        return SH3MOD_E_STATE;
    out->canReceive = g_pRadioReports->AreRadioReportsOn() ? 1 : 0;
    out->contactReports = u->m_nReports;
    out->contactReportsAnswered = u->m_nReportsAcked;
    out->patrolReports = u->m_nPatrolReports;
    out->patrolReportsAnswered = u->m_nPatrolReportsAcked;
    out->patrolAnswer = u->m_nPatrolAnswer;
    out->logEntries = u->m_log2.m_nCount;
    return SH3MOD_OK;
}

int GameRadioLog(int index, SH3RadioLogEntry *out)
{
    CMisUnitsConfig *u = g_pSim ? g_pSim->m_units : 0;
    if (!u)
        return SH3MOD_E_STATE;
    CLogEntry *e = u->m_log2.GetEntry(index);
    if (!e)
        return SH3MOD_E_NOTFOUND;
    if (e->GetClassID() == LOG_TEXT) {      // (the radio log holds texts only)
        CLogText *t = (CLogText *)e;
        out->date = t->m_nDate;
        out->time = t->m_nTime;
        CopyText(out->title, sizeof(out->title), t->m_pszTitle ? t->m_pszTitle : "");
        CopyText(out->text, sizeof(out->text), t->m_pszText ? t->m_pszText : "");
    }
    return SH3MOD_OK;
}

int GameRadioReport(SH3Unit h)
{
    CUnit *unit = UnitOf(h);
    if (!unit)
        return SH3MOD_E_NOTFOUND;
    if (!g_pContactsMgr || !g_pSim->m_units)
        return SH3MOD_E_STATE;
    float range = g_ContactSettings.m_displayRangeOpportunity;     // (ReportUnit's own test, to tell the mod)
    if (unit->m_eType >= 0 && unit->m_eType <= 13)
        range = g_ContactSettings.m_displayRangeImportant;
    if (g_pSim->m_units->DistanceToPlayer(unit) > range * 1000.0f)
        return SH3MOD_E_REFUSED;
    g_pSim->m_units->ReportUnit(unit, SecondsBetween(&g_StartDate, &g_pSim->m_time));
    return SH3MOD_OK;
}

// ---- 5H H2: the time compression manager (Utils.dll's; its fields as TimeComprManager.h has them)
bool GameTcState(SH3TimeCompression *out)
{
    CTimeComprManager *m = static_cast<CTimeComprManager *>(GetTimeComprManager());
    if (!m)
        return false;
    out->compression = m->m_fCompr;
    out->current = m->m_fPrevCompr;
    out->limit = m->m_fPrevMax;
    out->maximum = m->m_aCompr[NUM_COMPR - 1];
    for (int i = 0; i < NUM_COMPR; i++)
        out->causes[i] = m->m_aCompr[i];
    return true;
}

bool GameTcFrameState(SH3TcFrame *out)
{
    CTimeComprManager *m = static_cast<CTimeComprManager *>(GetTimeComprManager());
    if (!m)
        return false;
    out->compression = m->m_fCompr;
    out->limit = m->m_fMax;
    out->maximum = m->m_aCompr[NUM_COMPR - 1];
    return true;
}

// ---- 5I I1: the situation as SH3Sound's SdMusic::GetState reads it (the scene's player object, scene units)
bool GameSituation(sh3i32 *situation, sh3i32 *deep)
{
    if (!g_pSim || !g_pSim->m_gameInfo)
        return false;
    *situation = g_pSim->m_gameInfo->m_reportState;
    *deep = g_pSim->m_player && g_pSim->m_player->world.t[1] < -15.0f ? 1 : 0;
    return true;
}

// ---- 5I I2: the floating origin (as GetCamera) and the event view (its page and camera, as MenuCmd finds them)
void GameSceneOrigin(float o[3])
{
    o[0] = o[1] = o[2] = 0.0f;
    if (g_pSim && g_pSim->m_loader && g_pSim->m_loader->World()) {
        const float *w = g_pSim->m_loader->World()->local.t;
        o[0] = w[0];
        o[1] = w[1];
        o[2] = w[2];
    }
}

// (step 8 WP7) Kernel.dll's texture write (TEXMGR_dx.CPP; 0, or 1 no texture, 2 not a 32-bit 2D one or not locked,
// 3 another size), and EnvSim's colour tables (SEnvMgr's EnvColors)
extern "C" __declspec(dllimport) int SH3ModKernelWriteTexture(const char *name, const unsigned int *argb, int w, int h);
int GameWriteTexture(const char *name, const sh3u32 *argb, int width, int height)
{
    switch (SH3ModKernelWriteTexture(name, argb, width, height)) {
    case 0: return SH3MOD_OK;
    case 1: return SH3MOD_E_NOTFOUND;
    case 3: return SH3MOD_E_INVALID;
    default: return SH3MOD_E_STATE;
    }
}
typedef char EnvColorSetSize[sizeof(SH3EnvColorSet) == sizeof(EnvColorSet) ? 1 : -1];
int GameEnvColorTable(int w, SH3EnvColorSet *sets, int max, int *count, bool write)
{
    const EnvSim *env = g_pSim ? (const EnvSim *)g_pSim->HFindByID(0, ENVSIM_CLASSID, 3, 1) : 0;
    EnvColors *c = env ? env->m_mgr.m_pColors : 0;
    if (!c || !c->m_pWeatherTypes)
        return SH3MOD_E_STATE;
    if (w >= c->m_nWeatherTypes)
        return SH3MOD_E_NOTFOUND;
    EnvWeatherType &t = c->m_pWeatherTypes[w];
    *count = t.count;
    if (write) {
        if (max != t.count || !t.colors)
            return SH3MOD_E_INVALID;
        memcpy(t.colors, sets, t.count * sizeof(EnvColorSet));
    } else if (t.colors && max > 0)
        memcpy(sets, t.colors, (max < t.count ? max : t.count) * sizeof(EnvColorSet));
    return SH3MOD_OK;
}
bool GameEventView(SH3EventView *v, float rotation[9], float position[3])
{
    CPageEventCamera *page = (CPageEventCamera *)(g_pGame && g_pGame->m_children ?
        ((sRuntimeInstance *)g_pGame->m_children)->FindByID(0x23000000, 0, 0) : 0);
    if (!page || !page->m_camera)
        return false;
    v->mainView = page->m_bMainView ? 1 : 0;
    v->shown = page->m_bShowInset ? 1 : 0;
    v->active = page->m_camera->Message(-0x62, 0, 0) ? 1 : 0;
    if (!v->active)
        return true;
    float left = 0.0f;
    v->event = (sh3i32)page->m_camera->Message(-0x5e, (uintptr_t)v->name, (uintptr_t)&left);   // (the name: 32 bytes)
    v->timeLeft = left;
    sRefTarget *t[3];                       // {float blur; the camera and target objects}, as CPageEventCamera::Action
    page->m_camera->Message(-0x5f, (uintptr_t)t, 0);
    v->blur = *(float *)&t[0];
    const sObject *view = (const sObject *)page->m_eventView;
    for (int i = 0; i < 9; i++)
        rotation[i] = view ? view->world.m[i / 3][i % 3] : (i % 4 ? 0.0f : 1.0f);
    for (int i = 0; i < 3; i++)
        position[i] = view ? view->world.t[i] : 0.0f;
    return true;
}

// ---- step 5B (B4): the sea.  The wave mesh is CWaterObject's geometry (65 x 65 vertices, one period of the waves,
// centred on the scene's 0, which is the floating origin).  Its x and z scales are stretched by the optical zoom
// while the game draws the scene (CGameSim::DrawMuseum), so a query from a 3D layer takes the zoom out again: the
// camera manager's behaviour answers it (0xCE48E01E, as CCameraManager::Action reads it).
struct SeaFrame {
    const float (*v)[3];
    float sx, sz, sy;                       // the sea's scales without the zoom (scene units)
    float o[3];                             // the floating origin (scene units)
};

bool GetSeaFrame(bool drawing, SeaFrame *f)
{
    if (!g_pSim || !g_pSim->m_water.geometry || !g_pSim->m_water.geometry->vertices)
        return false;
    const CWaterObject &w = g_pSim->m_water;
    float zoom = 1.0f;
    if (drawing && g_pGame && g_pGame->m_cameraManager) {
        int bits = (int)g_pGame->m_cameraManager->Message(0xCE48E01E, 0, 0);
        float z;
        memcpy(&z, &bits, sizeof(z));
        if (z > 0.0f && z < 1000.0f)
            zoom = z;
    }
    f->v = w.geometry->vertices;
    f->sx = w.m_sea.m_heightScale / zoom;
    f->sz = w.m_sea.m_scaleZ / zoom;
    f->sy = w.m_sea.m_scaleY;
    if (!(f->sx > 0.0f) || !(f->sz > 0.0f))
        return false;
    f->o[0] = f->o[1] = f->o[2] = 0.0f;
    if (g_pSim->m_loader && g_pSim->m_loader->World()) {
        const float *t = g_pSim->m_loader->World()->local.t;
        f->o[0] = t[0];
        f->o[1] = t[1];
        f->o[2] = t[2];
    }
    return true;
}

// The index of a scene coordinate in the mesh, nearest vertex (CWaterObject::GetHeight's own expression)
unsigned SeaNearest(float x, float scale)
{
    float r = 1.0f / (scale * 3.0f);
    int s = x < 0.0f ? -1 : 1;
    unsigned i = FtoU((r * x - (int)(fabs(x) * r + 0.5f) * s + 0.5f) * 64.0f);
    return i > 64 ? 64 : i;
}

int SeaHeight(double x, double z, bool bilinear, bool drawing, float *height)
{
    SeaFrame f;
    if (!GetSeaFrame(drawing, &f))
        return SH3MOD_E_STATE;
    float sx = (float)(x * 0.1 - f.o[0]), sz = (float)(z * 0.1 - f.o[2]);   // map metres -> scene units
    float h;
    if (!bilinear) {
        h = f.v[SeaNearest(sz, f.sz) * 65 + SeaNearest(sx, f.sx)][1];
    } else {                                // (EnvSim's FloatGetHeight: the floating objects)
        float u = sx / (f.sx * 3.0f) + 0.5f;
        u = (float)((u - floor(u)) * 64.0f);
        float w = sz / (f.sz * 3.0f) + 0.5f;
        w = (float)((w - floor(w)) * 64.0f);
        int ix = (int)u, iz = (int)w;
        if (ix > 63) ix = 63;
        if (iz > 63) iz = 63;
        if (ix < 0) ix = 0;                 // (a float rounding of floor near 0; the API refuses far positions)
        if (iz < 0) iz = 0;
        float fx = u - ix, fz = w - iz;
        const float (*p)[3] = &f.v[iz * 65 + ix];
        const float (*q)[3] = &f.v[iz * 65 + ix + 65];
        h = ((1.0f - fx) * p[0][1] + fx * p[1][1]) * (1.0f - fz) + ((1.0f - fx) * q[0][1] + fx * q[1][1]) * fz;
    }
    *height = h * f.sy * 10.0f;
    return SH3MOD_OK;
}

int SeaPatch(SH3SeaPatch *out, bool drawing)
{
    SeaFrame f;
    if (!GetSeaFrame(drawing, &f))
        return SH3MOD_E_STATE;
    out->originX = f.o[0] * 10.0;
    out->originZ = f.o[2] * 10.0;
    out->periodX = f.sx * 30.0f;
    out->periodZ = f.sz * 30.0f;
    for (int i = 0; i < SH3_SEA_GRID * SH3_SEA_GRID; i++)
        out->heights[i] = f.v[i][1] * f.sy * 10.0f;
    return SH3MOD_OK;
}

// ---- step 5B (B3): the optics.  The camera manager answers the active camera's type (0xCE48E00A, as HideObj asks
// it) and its optical zoom (0xCE48E01E: float bits, 0 without a zoom).
int CameraType()
{
    if (!g_pGame || !g_pGame->m_cameraManager)
        return SH3CAM_NONE;
    return (int)g_pGame->m_cameraManager->Message(0xCE48E00A, 0, 0);
}

// MOD_API_STEP5_WORKPLAN.md C1's run log: communitypatches.ini [Debug] SkyRenderLog=1 writes SkyRenderLog.txt next to
// sh3.exe, once per scene world (while a mod watches the optics, e.g. sky_sample): the main camera's planes, the sky
// dome (the object with EnvSim's Sky controller) and the scene tree in the order the engine walks it (children before
// the next sibling; AddChild puts a new child in front of the earlier ones, so later objects come first).  It decides
// how the sky layer (SH3RL_3D_SKY) can draw between the dome and the ships.  Nothing is drawn or changed.
namespace {
const unsigned kSkyClassId = 0x341631D6;    // EnvSim/Sky.h SKY_CLASSID
int s_skyLog = -1;
sObject *s_skyLogWorld = 0;

bool HasSky(sObject *o)
{
    for (sController *c = o->renderControllers; c; c = (sController *)c->next)
        if (c->IsKindOf(kSkyClassId))
            return true;
    return false;
}

sObject *FindSky(sObject *o, int depth)
{
    if (!o || depth > 40)
        return 0;
    if (HasSky(o))
        return o;
    for (sObject *c = o->child; c; c = c->sibling)
        if (sObject *s = FindSky(c, depth + 1))
            return s;
    return 0;
}

void SkyLogTree(FILE *f, sObject *o, int depth, sObject *sky, int *count)
{
    int n = 0;
    for (sObject *c = o->child; c; c = c->sibling, n++) {
        bool onPath = false;
        for (sObject *p = sky; p; p = p->parent)
            if (p == c)
                onPath = true;
        if (++*count > 400) {
            fprintf(f, "%*s(more)\n", depth * 2, "");
            return;
        }
        sMaterial *m = c->geometry && c->geometry->materials ? c->geometry->materials[0] : 0;
        fprintf(f, "%*s%d '%s'%s visible %d renderFlags %02x geometry %d transparent %d at %.0f %.0f %.0f\n", depth * 2, "",
                n, c->name ? c->name : "", c == sky ? "   <== THE SKY DOME" : onPath ? "   <== the dome's branch" : "",
                c->visible ? 1 : 0, c->renderFlags, c->geometry ? 1 : 0, m ? m->transparent : -1, c->world.t[0],
                c->world.t[1], c->world.t[2]);
        if (depth < 3 || onPath)
            SkyLogTree(f, c, depth + 1, sky, count);
    }
}

void SkyRenderLog()
{
    if (s_skyLog < 0) {
        char ini[MAX_PATH + 32];
        GamePath(ini, sizeof(ini), "communitypatches.ini");
        s_skyLog = GetPrivateProfileIntA("Debug", "SkyRenderLog", 0, ini) ? 1 : 0;
    }
    sCamera *cam = sCamera::camlist;
    if (!s_skyLog || !cam || !cam->worldObject || cam->worldObject == s_skyLogWorld)
        return;
    s_skyLogWorld = cam->worldObject;
    sObject *root = cam->worldObject;
    while (root->parent)
        root = root->parent;
    sObject *sky = FindSky(root, 0);
    char path[MAX_PATH + 32];
    GamePath(path, sizeof(path), "SkyRenderLog.txt");
    FILE *f = fopen(path, "a");
    if (!f)
        return;
    fprintf(f, "=== the main camera: zNear %g, zFar %g, at %.1f %.1f %.1f; its world '%s' (sectored %d), the root '%s'\n",
            cam->zNear, cam->zFar, cam->world.t[0], cam->world.t[1], cam->world.t[2],
            cam->worldObject->name ? cam->worldObject->name : "", cam->worldObject->IsKindOf(9) ? 1 : 0,
            root->name ? root->name : "");
    if (sky) {
        float d[3] = { sky->world.t[0] - cam->world.t[0], sky->world.t[1] - cam->world.t[1],
                       sky->world.t[2] - cam->world.t[2] };
        float s = sky->world.m[0][0] * sky->world.m[0][0] + sky->world.m[0][1] * sky->world.m[0][1]
                  + sky->world.m[0][2] * sky->world.m[0][2];
        sMaterial *m = sky->geometry && sky->geometry->materials ? sky->geometry->materials[0] : 0;
        fprintf(f, "the sky dome '%s': %.1f m from the camera (%.1f %.1f %.1f, scene units x 10), scale^2 %.3f, "
                "material transparent %d, two-sided %d, sortBias %g; the path up:", sky->name ? sky->name : "",
                sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) * 10.0f, d[0], d[1], d[2], s, m ? m->transparent : -1,
                m ? m->twoSided : -1, sky->sortBias);
        for (sObject *p = sky; p; p = p->parent)
            fprintf(f, " '%s'", p->name ? p->name : "");
        fprintf(f, "\n");
    } else
        fprintf(f, "no sky dome found under the root\n");
    int count = 0;
    fprintf(f, "the tree in the order drawn:\n'%s'\n", root->name ? root->name : "");
    SkyLogTree(f, root, 1, sky, &count);
    fclose(f);
}
}

int Optics(SH3Optics *out)
{
    SkyRenderLog();                         // (C1's run log: nothing unless [Debug] SkyRenderLog=1)
    if (!g_pSim || !sCamera::activeCamera)
        return SH3MOD_E_STATE;
    float o[3] = { 0.0f, 0.0f, 0.0f };
    if (g_pSim->m_loader && g_pSim->m_loader->World()) {
        const float *w = g_pSim->m_loader->World()->local.t;
        o[0] = w[0];
        o[1] = w[1];
        o[2] = w[2];
    }
    out->camera = CameraType();
    out->zoom = 1.0f;
    if (g_pGame && g_pGame->m_cameraManager) {
        int bits = (int)g_pGame->m_cameraManager->Message(0xCE48E01E, 0, 0);
        float z;
        memcpy(&z, &bits, sizeof(z));
        if (z > 0.0f && z < 1000.0f)
            out->zoom = z;
    }
    // heights above the sea at a scene position (metres): the map's y less the sea's nearest vertex there
    const float *e = sCamera::activeCamera->world.t;
    float sea = 0.0f;
    SeaHeight(((double)o[0] + e[0]) * 10.0, ((double)o[2] + e[2]) * 10.0, false, false, &sea);
    out->eyeAboveWater = (o[1] + e[1]) * 10.0f - sea;
    static const int kPart[3] = { 0, 1, 5 };    // unit_Submarine::m_pParts: attack, observation periscope, snorkel
    unit_Submarine *boat = g_pSubWeapon && g_pSubWeapon->m_pSelection ? g_pSubWeapon->m_pSelection->m_pView : 0;
    for (int i = 0; i < 3; i++) {
        obj_Extensible *mast = boat ? boat->m_pParts[kPart[i]] : 0;
        sObject *obj = mast ? (sObject *)mast->target : 0;
        if (!obj) {
            out->mastRaised[i] = -1.0f;
            out->mastHead[i] = 0.0f;
            continue;
        }
        out->mastRaised[i] = mast->m_fCurrent;
        // the head: the top of its geometry's box on its own up axis (the snorkel swings up)
        float h = obj->geometry ? obj->geometry->bboxMax[1] : 0.0f;
        const float *t = obj->world.t;
        float y = t[1] + h * obj->world.m[1][1];
        float x = t[0] + h * obj->world.m[1][0], z = t[2] + h * obj->world.m[1][2];
        sea = 0.0f;
        SeaHeight(((double)o[0] + x) * 10.0, ((double)o[2] + z) * 10.0, false, false, &sea);
        out->mastHead[i] = (o[1] + y) * 10.0f - sea;
    }
    return SH3MOD_OK;
}

// An air strike (5D D3; MisFight.cpp makes it as UpdateAirStrikes does).
int AirStrike(SH3Unit base, int squadron, int planes, SH3Unit target, sh3u32 seed, bool create, float *distance)
{
    CUnit *b = UnitOf(base), *t = UnitOf(target);
    if (!b || !t)
        return SH3MOD_E_NOTFOUND;
    return ModAirStrikeMake(b, squadron, planes, t, seed, create, distance);
}

// ---- 5E E3: the damage zones.  A unit's collisionable object (as UnitDetails finds it) has the zones (SH3ZonesCtrl:
// one CZoneState per zone in m_pStates, as many as the mesh has zones, CZonesCtrl::GetZoneCount read as the DLL's
// hooks read it) and the world's zone properties (SH3ZonesProps: the Zones.cfg types, the compartments' names).
ColisionableObject *HullOf(CUnit *u)
{
    return u->m_pObject ? (ColisionableObject *)utl::FindCtl(u->m_pObject, COLOBJECT_CLASSID, false) : 0;
}

// The unit's zone `index`: SH3MOD_OK (*zones, *count set), E_NOTFOUND (no such unit or index), E_UNSUPPORTED.
int ZoneOf(SH3Unit h, int index, ColisionableObject **hull, CZonesCtrl **zones, int *count)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    ColisionableObject *c = HullOf(u);
    CZonesCtrl *z = c ? (CZonesCtrl *)c->m_pZones : 0;
    int n = z && z->m_pStates ? z->CZonesCtrl::GetZoneCount() : 0;
    if (n <= 0)
        return SH3MOD_E_UNSUPPORTED;
    if (index < 0 || index >= n)
        return SH3MOD_E_NOTFOUND;
    *hull = c;
    *zones = z;
    *count = n;
    return SH3MOD_OK;
}

int Zone(SH3Unit h, int index, SH3ZoneInfo *out)
{
    ColisionableObject *c;
    CZonesCtrl *zc;
    int n;
    int r = ZoneOf(h, index, &c, &zc, &n);
    if (r != SH3MOD_OK)
        return r;
    const CZoneState &z = zc->m_pStates[index];
    out->count = n;
    out->type = z.m_pZone ? z.m_pZone->m_nType : -1;
    out->category = -1;
    out->level = z.m_fLevel;
    out->water = z.m_fWater;
    out->flood = z.m_fFlood;
    CZonesProps *p = c->m_pZonesProps ? ((CZonesPropsData *)c->m_pZonesProps)->m_pProps : 0;
    if (p && out->type >= 0 && out->type < p->m_nTypes && p->m_pTypes) {
        const CZoneType &t = p->m_pTypes[out->type];
        out->category = t.m_nCategory;
        out->hitPoints = t.m_nHitPoints;
        out->floodRate = t.m_fFloodRate;
        out->flotability = t.m_fFlotability;
        out->criticFlotation = t.m_fCriticFlotation;
        out->flags = (t.m_bCritical ? SH3ZF_CRITICAL : 0) | (t.m_bDestructible ? SH3ZF_DESTRUCTIBLE : 0);
        if (p->m_pTypeNames)
            CopyText(out->typeName, sizeof(out->typeName), p->m_pTypeNames[out->type]);
        const char *cat = out->category >= 0 ? p->GetCompartmentName(out->category) : 0;
        if (cat)
            CopyText(out->compartment, sizeof(out->compartment), cat);
    }
    return SH3MOD_OK;
}

int SetZone(SH3Unit h, int index, float level, float water, float flood)
{
    ColisionableObject *c;
    CZonesCtrl *zc;
    int n;
    int r = ZoneOf(h, index, &c, &zc, &n);
    if (r != SH3MOD_OK)
        return r;
    CZoneState &z = zc->m_pStates[index];
    if (level >= 0.0f)
        z.m_fLevel = level;
    if (water >= 0.0f)
        z.m_fWater = water;
    if (flood >= 0.0f)
        z.m_fFlood = flood;
    return SH3MOD_OK;
}

// The hull's hit points to 0: ColisionableObject::Action breaks it up at its next frame (m_nState 0, breakable).
int Sink(SH3Unit h)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    ColisionableObject *c = HullOf(u);
    if (!c || !(c->m_fHitPoints > 0.0f) || c->m_bInvulnerable || !c->m_bBreakable)
        return SH3MOD_E_UNSUPPORTED;
    if (c->m_nState >= 2 || c->m_fHitPointsLeft <= 0.0f)
        return SH3MOD_DEFAULT;
    c->m_fHitPointsLeft = 0.0f;
    return SH3MOD_OK;
}

// The campaign's units (5F F2; MisUnits.cpp builds, removes and reroutes them as the game does).
int SpawnGroup(const SH3SpawnGroup *g, bool create, SH3Unit *leader, int *units)
{
    CUnit *lead = 0;
    int r = ModGroupSpawn(g, create, &lead, units);
    if (r == SH3MOD_OK && create)
        *leader = HandleOf(lead);
    return r;
}

int RemoveGroup(SH3Unit h, bool apply, int *units)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    return ModGroupRemove(u, apply, units);
}

int SetRoute(SH3Unit h, const SH3RoutePoint *p, int count, sh3u32 flags, bool apply, int *units)
{
    CUnit *u = UnitOf(h);
    if (!u)
        return SH3MOD_E_NOTFOUND;
    return ModGroupRoute(u, p, count, flags, apply, units);
}

int RandomGroup(int index, SH3RandomGroupInfo *out)
{
    CMission *m = Mission();
    if (!m)
        return SH3MOD_E_STATE;
    if (index >= m->m_randomGroups.m_size)
        return SH3MOD_E_NOTFOUND;
    const CRandomUnitGroup *g = m->m_randomGroups.m_data[index];
    memset(out, 0, sizeof(*out));
    out->size = sizeof(*out);
    out->index = index;
    out->count = m->m_randomGroups.m_size;
    out->category = g->m_nCategory;
    CopyText(out->name, sizeof(out->name), g->m_szName);
    out->spawnChance = g->m_nSpawnChance;
    out->spawnInterval = g->m_nSpawnInterval;
    out->lastAttempt = g->m_nLastSpawn;
    out->instances = g->m_instances.m_size;
    out->templates = g->m_units.m_size;
    out->entryDate = g->m_nEntryDate;
    out->entryTime = g->m_nEntryTime;
    out->exitDate = g->m_nExitDate;
    out->exitTime = g->m_nExitTime;
    out->points = g->m_waypoints.m_size;
    out->x = g->m_dX;
    out->z = g->m_dZ;
    out->heading = g->m_fHeading;
    out->speed = g->m_fSpeed;
    return SH3MOD_OK;
}

// The unit handle table (Find): handle -> cursor, two ways per set, 8192 entries.  An entry is used only when the live
// lists still hold a unit with that handle there (At + HandleOf), so a spawned, removed or moved unit, a new mission
// or a load only make it miss, and Find walks again; the answers are the walk's.  Most units are found at once after
// one walk; a handle no unit has costs a walk each time, as before.
struct HandleSlot {
    SH3Unit h;
    Cursor c;
};
HandleSlot s_handles[4096][2];

static unsigned HandleSet(SH3Unit h)
{
    return (unsigned)((h * 2654435761u) >> 20) & 4095u;
}

bool CacheGet(SH3Unit h, Cursor &out)
{
    HandleSlot *s = s_handles[HandleSet(h)];
    for (int w = 0; w < 2; w++) {
        if (s[w].h != h || h == SH3_NO_UNIT)
            continue;
        CUnit *u = At(s[w].c);
        if (u && HandleOf(u) == h) {
            out = s[w].c;
            return true;
        }
    }
    return false;
}

void CachePut(SH3Unit h, const Cursor &c)
{
    HandleSlot *s = s_handles[HandleSet(h)];
    if (s[0].h != h) {
        s[1] = s[0];                        // (the newer one first; the older one stays in the second way)
        s[0].h = h;
    }
    s[0].c = c;
}

// (requiresOff) the community patches' options: the mod API is built only with CP_ENABLED (sh3.vcxproj)
static int ForceSwitchOff(const char *section, const char *key)
{
    int r = ::CommunityPatches::ForceOff(section, key);
    if (r == 1)
        ::CommunityPatches::RefreshPluginOptions();
    return r;
}

const GameAdapter s_adapter = {
    GetTime, PlayerUnit, UnitFirst, UnitNext, GetUnit, GetContact, GetCamera, GridName, UserFolder, ProfileFolder,
    PostCommand, CommandId, CapTimeCompression, RadioMessage, CrewMessage, FontCount, DrawString, DrawRect, DrawLine,
    LoadImage, DrawImage, KeyState, KeyboardFree, PlaySound, GetVolume, SetVolume, LockedTarget, ShowMessage,
    StartupMessage, Tunables, GetEnvironment, Draw3D,
    ControlCheck, SetGroupLeader, UnitDetails, GroupMember, UiControl, SpawnProp, MoveProp, RemoveProp,
    RandomState, GetCareer, AIContact, AIState, SeaHeight, SeaPatch, CameraType, Optics, SkyBegin, SkyEnd, CopyScene, ShaderCreate, ShaderCheck, ShaderDestroy,
    QueryCreate, QueryDestroy, QueryResult, SkyQuery, Sensor, ContactUnitOf, ContactFlags, AirStrike,
    Zone, SetZone, Sink, SpawnGroup, RemoveGroup, SetRoute, RandomGroup,
    ModCrewGetMember, ModCrewGetCompartment, ModCrewGetItem, ModCrewSetState, ModCrewSetHealth, ModCrewSetOxygen,
    ModCrewMoveTo, CareerArea, GameCareerPatrol, GameSunkShip, GameDestroyedUnit, GameCareerRenown, GameCaptainMedal,
    GamePatrolGrid, GameFlotilla, GameRadioCanReceive, GameRadioState, GameRadioLog, GameRadioReport, GameTcState,
    GameTcFrameState, GameSituation, GameSceneOrigin, GameEventView, SubCmdBoatState, MenuStringOf, CrewOrderQueue,
    GameWriteTexture, GameEnvColorTable, ForceSwitchOff
};
} // namespace

const GameAdapter &Game() { return s_adapter; }
}
