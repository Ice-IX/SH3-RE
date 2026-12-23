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
#include "ModTunableTable.h"                // the game's tunables (WP6)
#include "../Sim/Hydro.h"                    // obj_Hydro::m_vBodyVel, cmdr_AIShip::m_nShip (a unit's speed)
#include "../Sim/Sim.h"                     // _SimMan::GetLight (the environment query)
#include "../Utils/utlObject.h"             // utl::FindCtl
#include "../EnvSim/SEnvMgr.h"              // EnvSim (ENVSIM_CLASSID) and its SEnvMgr
#include "../Mission/SubTargeting.h"        // g_pSubWeapon (the player's hydrophone, SH3OPT_VOLUME_HYDROPHONE)
#include "../Mission/SonarStation.h"        // CSonarStation::m_fHydrophoneVolume
#include <math.h>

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

void DrawMaterial(sMaterial *mat, float x, float yTop, float w, float h, sh3u32 color)
{
    sCamera *cam = MenuCamera();
    if (!cam || !mat)
        return;
    float r, g, b, a;
    ColorFloats(color, &r, &g, &b, &a);
    cam->BeginDrawPrimitive(mat, 4, false);     // as the menus' bitmaps (DrawBitmapStretched)
    cam->DrawBitmap(x, yTop, w, h, -1.0f, r, g, b, a, 0.0f, 0.0f, 1.0f, 1.0f);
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

void DrawImage(void *image, float x, float yTop, float w, float h, sh3u32 color)
{
    DrawMaterial((sMaterial *)image, x, yTop, w, h, color);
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
    bool world = c.layer == SH3RL_3D_WORLD;
    bool noFog = world && !(c.flags & SH3D3_FOG);
    if (noFog)
        sCamera::SetFog(0, 0, 0.0f, 0.0f, 1.0f);
    sCamera::EnableDepthTest(world && !(c.flags & SH3D3_NO_DEPTH_TEST));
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
                    pts[k].u = v[i + k].u;
                    pts[k].v = v[i + k].v;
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
                    pts[k].u = kU[k];
                    pts[k].v = kV[k];
                }
                cam->DrawPrimitive(list, false);
            }
        }
        cam->EndDrawPrimitive();
    }
    if (c.flags & SH3D3_ADDITIVE)
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sCamera::EnableDepthWrite(true);
    sCamera::EnableDepthTest(world);
    if (noFog)
        sCamera::SetFog(1, c.fogColor, c.fogStart, c.fogEnd, 1.0f);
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
const TunableDef *Tunables(int *count)
{
    *count = (int)(sizeof(kGameTunables) / sizeof(kGameTunables[0])) - 1;
    return *count ? kGameTunables : 0;
}

const GameAdapter s_adapter = {
    GetTime, PlayerUnit, UnitFirst, UnitNext, GetUnit, GetContact, GetCamera, GridName, UserFolder, ProfileFolder,
    PostCommand, CommandId, CapTimeCompression, RadioMessage, CrewMessage, FontCount, DrawString, DrawRect, DrawLine,
    LoadImage, DrawImage, KeyState, KeyboardFree, PlaySound, GetVolume, SetVolume, LockedTarget, ShowMessage,
    StartupMessage, Tunables, GetEnvironment, Draw3D
};
} // namespace

const GameAdapter &Game() { return s_adapter; }
}
