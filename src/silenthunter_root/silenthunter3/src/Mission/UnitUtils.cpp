// UnitUtils.cpp -- small unit/sim helpers (callers all over sh3.exe). TU name is ours.
// TU: 0x4b7ef0-0x4b851f, its own object after Logging (sh3.exe: rdata 0x529fb0-0x529fbb, .data 0x53d0c4, .bss 0x5546d0-0x5547cf;
// split from Logging.cpp: Logging's ??_G pair heads its end phase, so these in-place helpers are a second object).
#include "MissionBase.h"
static const float s_minTorpDepth = 1.5f; extern const float g_unitUtils529fb4 = 2.3561945f; extern const float g_unitUtils529fb8 = -1000.0f;   // our names (tc2 pass): plain .rdata 0x529fb0/b4/b8 (only the 1.5f is read, 0x4b82e3/0x4b8315)
//------------------------------------------------------------------------------ Unit/sim helpers (callers all over sh3.exe).
#include "../Stability/Stability.h"
//------------------------------------------------------------------------------
float g_fTdcSpreadAngle = 2.3561945f;  // 0x53d0c4

// FUNCTION: SH3 0x004b7ef0
void SetTdcSpreadAngle(float v)
{
    if (v == 0.0f)
        g_fTdcSpreadAngle = 2.3561945f;
    else
        g_fTdcSpreadAngle = v;
}

// The unit helpers take SH3Sim's ship controller (unit_Ship; unit_Submarine for the motors): its CUnit
// (SSimFound::m_p), position, body-frame velocity, engine and guns (m_pWeapons: wpn_Cannon, m_n134 0 deck gun /
// 1 AA gun, m_n130 bit 0 manned, set through vf28).
#include "../Sim/Submarine.h"
#include "../Sim/Cannon.h"
#line 62

// FUNCTION: SH3 0x004b7f20
float GetUnitHeading(unit_Ship* u)
{
    if (u->m_p)
        return u->m_p->m_fHeading;
    return 0.0f;
}

// Heading of a unit's 3D object (the controller's target), degrees.

// FUNCTION: SH3 0x004b7f40
float GetObjectHeading(sController* u)
{
    if (!u)
        return 0.0f;
    float dir[3];
    ((sObject*)u->target)->world.GetColumn(dir, 2);
    return (3.1415925f - (float)atan2(dir[1], -dir[2])) * 57.295784f;
}

// FUNCTION: SH3 0x004b7f90
float GetSpeedKnots(unit_Ship* u)
{
    if (!u)
        return 0.0f;
    return u->m_v2A0.v[2] * 1.94175f;
}

// FUNCTION: SH3 0x004b7fb0
float GetDieselMaxSpeed(unit_Ship* u)
{
    if (u && u->m_nRecs)
        return u->m_nRecs * u->m_300.m_f18;
    return 0.0f;
}

// FUNCTION: SH3 0x004b7fe0
float GetMotorMaxSpeed(unit_Submarine* u)
{
    if (u && u->m_nRecs)
        return u->m_nRecs * u->m_370.m_f18;
    return 0.0f;
}

// FUNCTION: SH3 0x004b8010
float GetUnitDepth(unit_Ship* u)
{
    if (!u)
        return 0.0f;
    return u->m_Frame.t[1] - u->m_f180;
}

// Name of the map grid square of a position ("AN 1234"); spaces removed unless raw.
#include "../Menu/MapGrid.h"                                // CMapGrid::GetName 0x49f980, g_pMapGrid
char g_szGridName[256];                                     // 0x5546d0

// FUNCTION: SH3 0x004b8030
char* GetGridName(CEarthCoords* pos, bool raw)
{
    g_szGridName[0] = 0;
    float x = (int)pos->m_dX * 8.3333334e-06f;
    float z = (int)pos->m_dZ * 8.3333334e-06f;
    if (g_pMapGrid)
        strcpy(g_szGridName, g_pMapGrid->GetName(x, z));
    if (raw)
        return g_szGridName;
    char tmp[256];
    int n = 0;
    tmp[0] = 0;
    for (int i = 0; i < (int)strlen(g_szGridName); i++) {
        if (g_szGridName[i] != ' ')
            tmp[n++] = g_szGridName[i];
    }
    tmp[n] = 0;
    strcpy(g_szGridName, tmp);
    return g_szGridName;
}

// FUNCTION: SH3 0x004b8120
void SetComponentsFlag0(unit_Ship* u)
{
    if (!u)
        return;
    for (SSimAutoList* n = u->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* c = (wpn_Cannon*)n->m_nC;
        if (c->m_n134 == 0)
            c->vf28(c->m_n130 | 1);
    }
}

// FUNCTION: SH3 0x004b8160
void ClearComponentsFlag0(unit_Ship* u)
{
    if (!u)
        return;
    for (SSimAutoList* n = u->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* c = (wpn_Cannon*)n->m_nC;
        if (c->m_n134 == 0)
            c->vf28(c->m_n130 & ~1);
    }
}

// FUNCTION: SH3 0x004b81a0
bool HasDeckGun(unit_Ship* u)
{
    if (!u)
        return false;
    for (SSimAutoList* n = u->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* c = (wpn_Cannon*)n->m_nC;
        if (c->m_n134 == 0 && (c->m_n130 & 1))
            return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b81e0
void SetComponentsFlag1(unit_Ship* u)
{
    if (!u)
        return;
    for (SSimAutoList* n = u->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* c = (wpn_Cannon*)n->m_nC;
        if (c->m_n134 == 1)
            c->vf28(c->m_n130 | 1);
    }
}

// FUNCTION: SH3 0x004b8220
void ClearComponentsFlag1(unit_Ship* u)
{
    if (!u)
        return;
    for (SSimAutoList* n = u->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* c = (wpn_Cannon*)n->m_nC;
        if (c->m_n134 == 1)
            c->vf28(c->m_n130 & ~1);
    }
}

// FUNCTION: SH3 0x004b8260
bool HasAAGun(unit_Ship* u)
{
    if (!u)
        return false;
    for (SSimAutoList* n = u->m_pWeapons; n; n = (SSimAutoList*)n->next) {
        wpn_Cannon* c = (wpn_Cannon*)n->m_nC;
        if (c->m_n134 == 1 && (c->m_n130 & 1))
            return true;
    }
    return false;
}

// FUNCTION: SH3 0x004b82a0
sRuntimeInstance* FindDamageController(sObject* r)
{
    return r->subObjects->FindByID(0xa667529f, 0x7c5c6cff, 0);
}

#include "TubeSystem.h"        // wpn_SubTorpedoSys: the player's tube system (the firing-solution fields)

// Computes the gyro angles of the bow/stern solutions; bit 0/1 set when the bow/stern gyro
// is within the spread angle.
// FUNCTION: SH3 0x004b82c0
int ComputeFiringSolution(wpn_SubTorpedoSys* s, float bearing, float range, float aob, float speed,
                          float torpSpeed, float depth, float* gyro, float* gyro2)
{
    s->m_fBearing = bearing;
    s->m_fRange = range;
    s->m_fCourse = aob;
    s->m_fSpeed = speed;
    s->m_fTorpSpeed = torpSpeed;
    s->m_fDepth = depth;
    s->m_fDepth = s_minTorpDepth > depth ? s_minTorpDepth : depth;
    s->vf33();
    int result = 0;
    *gyro2 = 0.0f;
    *gyro = 0.0f;
    *gyro = s->m_fGyro[0];
    *gyro2 = s->m_fGyro[1];
    if (fabs(*gyro) <= 0.001f)
        *gyro = 0.0f;
    if (fabs(*gyro2) <= 0.001f)
        *gyro2 = 0.0f;
    if (fabs(*gyro) <= g_fTdcSpreadAngle)
        result = 1;
    if (fabs(*gyro2) <= g_fTdcSpreadAngle)
        result |= 2;
    return result;
}

// Seconds from one date/time to another.
// FUNCTION: SH3 0x004b83b0
unsigned long SecondsBetween(SYSTEMTIME* from, SYSTEMTIME* to)
{
    __int64 t;
    SystemTimeToFileTime(from, (FILETIME*)&t);
    __int64 start = t;
    SystemTimeToFileTime(to, (FILETIME*)&t);
    t -= start;
    return (long)(t / 10000000);
}

// Index of the step of a 9-entry table that a value falls into (rounded to the nearest).
// (the table is the player's SimData CSubmarine: its engine order speeds m_afEngine[0..8], +0x88)





// FUNCTION: SH3 0x004b8400
int FindStep(float v, CSubmarine* t)
{
    if (!t)
        return 4;
    int i;
    for (i = 0; i < 9; i++) {
        if (v <= t->m_afEngine[i])
            goto found;
    }
    return i;
found:
    if (t->m_afEngine[i] > (&t->m_fTorpLaunchMaxDepth)[i] && (v - (&t->m_fTorpLaunchMaxDepth)[i]) / (t->m_afEngine[i] - (&t->m_fTorpLaunchMaxDepth)[i]) < 0.5f)   // the step below: m_afEngine[i - 1]; for step 0 the float before the table, m_fTorpLaunchMaxDepth (the original reads it so)
        i--;
    return i;
}

#include "../game/gameinfo_decls.h"      // CGameInfo::PostLogMessage 0x4efb40; CGameSim
#include "../sh3commands/SH3Commands.h"   // SH3Commands::s_pSH3Commands 0x6307b8
char* __cdecl GetMenuString(int id);   // 0x403ed0 (SH3 Game.cpp; windows.h makes it GetMenuStringA)

// The simulation: the target of the commands controller (CGame attaches m_sim to it, SH3/Game.cpp).
inline CGameSim* CommandsSim()
{
    return SH3Commands::s_pSH3Commands ? (CGameSim*)SH3Commands::s_pSH3Commands->target : 0;
}

// FUNCTION: SH3 0x004b8480
CGameSim* GetCommandsSim()
{
    return CommandsSim();
}

// A2-EXE-08: the menu string copied as text, as sprintf would print a string without conversions: a NULL string
// (an id past the table) gives "", and "%%" gives "%"; cut to d[n]
static void StabCopyMsgText(char *d, const char *s, unsigned int n)
{
    unsigned int i = 0;
    if (s)
        for (; i + 1 < n && *s; i++) {
            if (s[0] == '%' && s[1] == '%')
                s++;
            d[i] = *s++;
        }
    d[i] = 0;
}

// FUNCTION: SH3 0x004b8490
void ShowGameMessage(int kind, int id, int arg)
{
    char text[512];
    STAB_RET(!CommandsSim()) STAB_DO(StabCopyMsgText(text, GetMenuString(id), sizeof text)) STAB_ORIG(sprintf(text, GetMenuString(id)))   // MIS-27: the menu string is text, not a format; no message box: nothing to show; A2-EXE-08: NULL-safe, "%%" printed as "%" as before
    CommandsSim()->m_gameInfo->PostLogMessage(text, kind, CommandsSim(), arg, false, 0);
}

// The unit is SH3Sim's floating body (Sim/Hydro.h obj_Hydro); its SSimFound::m_p (+0x130) is the game's
// record of the unit, whose position this returns.
#include "../Sim/Hydro.h"

// FUNCTION: SH3 0x004b84f0
void GetUnitPosition(void* /*unused*/, obj_Hydro* u, CEarthCoords* out)
{
    *out = *(CEarthCoords*)u->m_p;
}
