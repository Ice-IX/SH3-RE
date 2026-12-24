/* prize_sample.c -- AI unit control, UI controls, props and unit data (API 0.3, step 7) for the Silent Hunter III
 * mod API: the calls a "prize rules" mod needs, driven by keys.
 *
 *   Ctrl+Shift+1  stop: the nearest AI ship within 8 km stops (UnitHold: no throttle, rudder amidships) and holds
 *                 its fire (UnitWeaponsHold); the mod marks it in its unit data ("prize") and, when settings.ini
 *                 names a library model (Prop=), puts that model on its deck
 *   Ctrl+Shift+2  escort: the stopped ship sails to a point 3 km ahead of the boat at 6 knots (UnitOrder; the hold
 *                 ends, the weapons hold stays); arriving there ends the order (SH3EV_UNIT_CONTROL_ENDED)
 *   Ctrl+Shift+3  lead: the stopped ship leads its group (GroupSetLeader)
 *   Ctrl+Shift+4  release: every control ends (UnitRelease), the prop goes, the mark too
 * and it logs the shells and bombs that hit (SH3EV_SHELL_IMPACT, with the damage before and after), what a ship is
 * (GetUnitDetails, GroupMember), and, when settings.ini names a menu item (UiControl=, an id of the menu ini, e.g.
 * of a button of your own), takes that control's clicks as "stop".
 *
 * The host saves the controls and the unit data with the game's save and restores them at load (the ship stays
 * stopped); the prop is not saved, so the mod puts it back after a load.  It is a simulation mod
 * (SH3MOD_AFFECTS_SIM): a control changes what the AI does.  Its decisions come from the player's keys, as the
 * player's own orders do, and from the game state.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> prize_sample.c /Feprize_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyStop, g_keyEscort, g_keyLead, g_keyRelease;
static char g_propModel[64];
static sh3u32 g_uiControl;
static SH3Unit g_prize;                     /* the ship this mod stopped, or SH3_NO_UNIT */
static SH3Prop g_prop;
static int g_propWanted;                /* the prop is to go back on the prize's deck */
static sh3u32 g_waterImpacts;

static void Logf(const char *fmt, int a, int b, int c)
{
    char line[256];
    sprintf(line, fmt, a, b, c);
    g_api->Log(line);
}

static void ReadSettings(void)
{
    char v[64];
    g_api->ReadConfig("prize_sample/settings.ini", "Prize", "Prop", "", g_propModel, sizeof(g_propModel));
    g_api->ReadConfig("prize_sample/settings.ini", "Prize", "UiControl", "0", v, sizeof(v));
    g_uiControl = (sh3u32)strtoul(v, 0, 0);
}

static double Distance(const SH3UnitInfo *a, const SH3UnitInfo *b)
{
    double dx = a->x - b->x, dz = a->z - b->z;
    return sqrt(dx * dx + dz * dz);
}

/* the prop on the prize's deck; quiet: no log line when it fails (a ship not in the 3D scene yet, retried at each
 * logic step while g_propWanted) */
static void PutProp(int quiet)
{
    float deck[3] = { 0.0f, 6.0f, 0.0f };   /* metres: amidships, 6 m up */
    if (g_propModel[0] && g_prize != SH3_NO_UNIT && !g_prop) {
        g_prop = g_api->SpawnProp(g_propModel, g_prize, deck, 0.0f);
        g_propWanted = g_prop < 0;
        if (g_prop < 0) {
            if (!quiet)
                Logf("prop: %d", g_prop, 0, 0);
            g_prop = 0;
        }
    }
}

static void Release(void);

static void Stop(void)
{
    SH3UnitInfo me, u;
    SH3UnitDetails d;
    SH3Unit h, best = SH3_NO_UNIT;
    double bestDist = 8000.0;
    int r1, r2;
    me.size = u.size = sizeof(SH3UnitInfo);
    if (g_api->GetUnit(g_api->GetPlayerUnit(), &me) != SH3MOD_OK)
        return;
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT; h = g_api->UnitNext(h)) {
        if (h == me.unit || g_api->GetUnit(h, &u) != SH3MOD_OK || (u.flags & (SH3UF_SUNK | SH3UF_HUMAN))
            || !(u.flags & SH3UF_SPAWNED) || u.type < 0 || u.type >= 200)
            continue;
        if (Distance(&me, &u) < bestDist) {
            bestDist = Distance(&me, &u);
            best = h;
        }
    }
    if (best == SH3_NO_UNIT) {
        g_api->Log("stop: no ship within 8 km");
        return;
    }
    if (g_prize != SH3_NO_UNIT && g_prize != best)
        Release();                          /* one prize at a time: the previous one goes free */
    r1 = g_api->UnitHold(best, 0.0f, 0.0f);
    r2 = g_api->UnitWeaponsHold(best, 1);
    Logf("stop %08x: hold %d, weapons hold %d", (int)best, r1, r2);
    if (r1 != SH3MOD_OK)
        return;
    g_prize = best;
    g_api->SetUnitData(best, "prize", "stopped", 7);
    d.size = sizeof(d);
    if (g_api->GetUnitDetails(best, &d) == SH3MOD_OK) {
        char line[200];
        sprintf(line, "  category %d, %d gun(s), group of %d (leader %08x), %.0f GRT, %.0f m, damage %.2f",
                d.category, d.guns, d.groupSize, (unsigned)g_api->GroupMember(best, 0), d.tonnage, d.length, d.damage);
        g_api->Log(line);
    }
    PutProp(0);
}

static void Escort(void)
{
    SH3UnitInfo me;
    double a;
    int r;
    me.size = sizeof(me);
    if (g_prize == SH3_NO_UNIT || g_api->GetUnit(g_api->GetPlayerUnit(), &me) != SH3MOD_OK)
        return;
    a = me.heading * 3.14159265358979 / 180.0;
    r = g_api->UnitOrder(g_prize, me.x + sin(a) * 3000.0, me.z + cos(a) * 3000.0, 6.0f, 200.0f);
    if (r != SH3MOD_OK) {                   /* the ship stays stopped */
        Logf("escort %08x: order %d", (int)g_prize, r, 0);
        return;
    }
    Logf("escort %08x: order %d, hold released %d", (int)g_prize, r, g_api->UnitRelease(g_prize, SH3UC_HOLD));
}

static void Release(void)
{
    if (g_prize == SH3_NO_UNIT)
        return;
    Logf("release %08x: %d", (int)g_prize, g_api->UnitRelease(g_prize, 0), 0);
    if (g_prop)
        g_api->RemoveProp(g_prop);
    g_prop = 0;
    g_propWanted = 0;
    g_api->SetUnitData(g_prize, "prize", 0, 0);
    g_prize = SH3_NO_UNIT;
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    if (e->binding == g_keyStop)
        Stop();
    else if (e->binding == g_keyEscort)
        Escort();
    else if (e->binding == g_keyLead && g_prize != SH3_NO_UNIT)
        Logf("lead %08x: %d", (int)g_prize, g_api->GroupSetLeader(g_prize), 0);
    else if (e->binding == g_keyRelease)
        Release();
}

static void SH3MOD_CALL OnUi(void *user, const void *payload)
{
    const SH3EvUi *e = (const SH3EvUi *)payload;
    (void)user;
    Logf("UI control %08x: action %d", (int)e->control, e->action, 0);
    if (e->action == SH3UIA_CLICK)
        Stop();
}

static void SH3MOD_CALL OnImpact(void *user, const void *payload)
{
    const SH3EvShellImpact *e = (const SH3EvShellImpact *)payload;
    char line[160];
    (void)user;
    if (e->kind == SH3IK_WATER) {
        g_waterImpacts++;
        return;
    }
    sprintf(line, "%s from %08x hit %08x: damage %.2f -> %.2f", e->weapon == SH3XK_BOMB ? "bomb" : "shell",
            (unsigned)e->owner, (unsigned)e->hit, e->damageBefore, e->damageAfter);
    g_api->Log(line);
}

static void SH3MOD_CALL OnControlEnded(void *user, const void *payload)
{
    const SH3EvUnitControlEnded *e = (const SH3EvUnitControlEnded *)payload;
    (void)user;
    Logf("control of %08x ended: flags %x, reason %d", (int)e->unit, (int)e->flags, e->reason);
    if (e->unit == g_prize && e->reason != SH3CE_ARRIVED) {     /* sunk or gone */
        g_prize = SH3_NO_UNIT;
        g_prop = 0;                         /* (the prop went with its unit) */
        g_propWanted = 0;
    }
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    (void)payload;
    if (!user)
        Logf("mission end: %u shell(s) and bomb(s) into the water", (int)g_waterImpacts, 0, 0);
    g_prize = SH3_NO_UNIT;
    g_prop = 0;
    g_propWanted = 0;
    g_waterImpacts = 0;
}

static void SH3MOD_CALL OnLogicStep(void *user, const void *payload)
{
    SH3UnitInfo u;
    (void)user;
    (void)payload;
    u.size = sizeof(u);
    if (!g_propWanted || g_api->GetUnit(g_prize, &u) != SH3MOD_OK || !(u.flags & SH3UF_SPAWNED))
        return;
    PutProp(0);                             /* in the 3D scene now: one try, logged if it fails */
    g_propWanted = 0;
}

/* after a load: the host gave back the controls and the unit data; find the marked ship and put the prop back */
static void SH3MOD_CALL OnLoaded(void *user, const void *payload)
{
    SH3UnitControl c;
    SH3Unit h;
    char mark[16];
    sh3u32 n = 0;
    (void)user;
    (void)payload;
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT; h = g_api->UnitNext(h))
        if (g_api->GetUnitData(h, "prize", mark, sizeof(mark), &n) == SH3MOD_OK) {
            g_prize = h;
            c.size = sizeof(c);
            if (g_api->GetUnitControl(h, &c) != SH3MOD_OK)
                c.flags = 0;
            Logf("loaded: %08x is our prize, controls %x", (int)h, (int)c.flags, 0);
            PutProp(1);
            if (g_propWanted)
                g_api->Log("  the prop comes back when the ship is in the 3D scene");
            break;
        }
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    g_api = api;
    info->name = "Prize sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, GetUnitData))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 7 */
    ReadSettings();
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    api->OnEvent(SH3EV_UI, OnUi, 0);
    api->OnEvent(SH3EV_SHELL_IMPACT, OnImpact, 0);
    api->OnEvent(SH3EV_UNIT_CONTROL_ENDED, OnControlEnded, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_SAVE_LOADED, OnLoaded, 0);
    if (g_propModel[0])
        api->OnEvent(SH3EV_LOGIC_STEP, OnLogicStep, 0);
    g_keyStop = api->BindKey("stop", "Ctrl+Shift+1");
    g_keyEscort = api->BindKey("escort", "Ctrl+Shift+2");
    g_keyLead = api->BindKey("lead", "Ctrl+Shift+3");
    g_keyRelease = api->BindKey("release", "Ctrl+Shift+4");
    {
        char line[160];
        sprintf(line, "prop '%s', UI control %08x: %d", g_propModel, (unsigned)g_uiControl,
                g_uiControl ? api->RegisterUiControl(g_uiControl) : 0);
        api->Log(line);
    }
    return SH3MOD_OK;
}
