/* career_sample.c -- the step 5G calls (API 0.10) of the Silent Hunter III mod API: the crew and the career.
 *
 *   a watch system               SH3F_CREW_FATIGUE: a fit man's fatigue at work grows by 3/Watches of the game's
 *                                (settings: 2 watches x1.5, 3 the game's, 4 x0.75); the rest in the quarters is the
 *                                game's.
 *   renown by tonnage class      SH3F_RENOWN: a ship sunk of less than SmallTonnage GRT gives SmallFactor of the
 *                                game's renown, one of LargeTonnage GRT or more LargeFactor; the patrol's bonuses are
 *                                the game's.
 *   the career's events          SH3EV_PATROL_START (the area), SH3EV_PATROL_END (the patrol's results),
 *                                SH3EV_CAREER_SAVED are logged.
 *   Ctrl+Shift+J                 logs the last finished patrol's record (GetCareerPatrol) and its first sunk ship
 *                                (GetSunkShip), and this mission's counts.
 *
 * It is a simulation mod (SH3MOD_AFFECTS_SIM): its filters change the crew's fatigue and the career's renown.  It
 * decides from the game's values only.
 *
 * Chosen in career_sample\settings.ini ([Watch] Watches=4; [Renown] SmallTonnage=2000, SmallFactor=0.5,
 * LargeTonnage=10000, LargeFactor=1.5).
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> career_sample.c /Fecareer_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyLog;
static int g_watches;                       /* settings */
static int g_lightTonnage, g_heavyTonnage;
static float g_lightFactor, g_heavyFactor;
static int g_lastPatrol;                    /* the last patrol that ended (SH3EV_PATROL_END), 0 for none seen */
static unsigned g_tired, g_weighed;         /* this mission: fatigue changes, ships' renown changed */

/* SH3F_CREW_FATIGUE (multiply): the factor of a fit man's fatigue at work */
static int SH3MOD_CALL Fatigue(void *user, const SH3FilterArgs *a)
{
    const SH3CtxCrewFatigue *c = (const SH3CtxCrewFatigue *)a->context;
    (void)user;
    if (!c || c->size < sizeof(*c) || c->resting || g_watches == 3)
        return SH3MOD_DEFAULT;
    g_tired++;
    *(float *)a->value = 3.0f / (float)g_watches;
    return SH3MOD_OK;
}

/* SH3F_RENOWN (multiply): the factor of a sunk ship's renown by its tonnage class */
static int SH3MOD_CALL Renown(void *user, const SH3FilterArgs *a)
{
    const SH3CtxRenown *c = (const SH3CtxRenown *)a->context;
    char line[160];
    float f = 1.0f, game = *(const float *)a->original;
    (void)user;
    if (!c || c->size < sizeof(*c) || c->kind != SH3RN_UNIT || c->tonnage <= 0)
        return SH3MOD_DEFAULT;
    if (c->tonnage < g_lightTonnage)
        f = g_lightFactor;
    else if (c->tonnage >= g_heavyTonnage)
        f = g_heavyFactor;
    if (f == 1.0f)
        return SH3MOD_DEFAULT;
    g_weighed++;
    sprintf(line, "renown: '%s' (%d GRT) %.1f -> %.1f", c->name ? c->name : "?", (int)c->tonnage, game, game * f);
    g_api->Log(line);
    *(float *)a->value = f;
    return SH3MOD_OK;
}

static void SH3MOD_CALL OnPatrolStart(void *user, const void *payload)
{
    const SH3EvPatrolStart *e = (const SH3EvPatrolStart *)payload;
    char line[96];
    (void)user;
    sprintf(line, "patrol %d starts: area %s", (int)e->patrol, e->area);
    g_api->Log(line);
}

static void SH3MOD_CALL OnPatrolEnd(void *user, const void *payload)
{
    const SH3CareerPatrol *e = (const SH3CareerPatrol *)payload;
    char line[192];
    (void)user;
    g_lastPatrol = e->patrol;
    sprintf(line, "patrol %d ended: %d ship(s), %.0f GRT, renown %.1f (career %.1f)%s", (int)e->patrol, (int)e->ships,
            e->tonnage, e->renown, e->careerRenown, e->finished ? ", the career is over" : "");
    g_api->Log(line);
}

static void SH3MOD_CALL OnSaved(void *user, const void *payload)
{
    const SH3EvCareerSaved *e = (const SH3EvCareerSaved *)payload;
    char line[64];
    (void)user;
    sprintf(line, "career saved for patrol %d", (int)e->patrol);
    g_api->Log(line);
}

static void LogCareer(void)
{
    SH3CareerPatrol p;
    SH3SunkShip s;
    char line[192];
    int patrol = g_lastPatrol > 0 ? g_lastPatrol : 1, r;
    sprintf(line, "this mission: %u fatigue change(s) by the watch system (%d watches), %u ship(s) weighed", g_tired,
            g_watches, g_weighed);
    g_api->Log(line);
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    r = g_api->GetCareerPatrol(patrol, &p);
    if (r != SH3MOD_OK) {
        sprintf(line, "patrol %d: no record (%d)", patrol, r);
        g_api->Log(line);
        return;
    }
    sprintf(line, "patrol %d: area %s, %d ship(s), %.0f GRT, renown %.1f", (int)p.patrol, p.area, (int)p.ships,
            p.tonnage, p.renown);
    g_api->Log(line);
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_api->GetSunkShip(patrol, 0, &s) == SH3MOD_OK) {
        sprintf(line, "patrol %d's first ship: '%s' (%s), %.0f GRT", patrol, s.name, s.shipClass, s.tonnage);
        g_api->Log(line);
    }
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    (void)user;
    if (((const SH3EvKey *)payload)->binding == g_keyLog)
        LogCareer();
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    char line[128];
    (void)payload;
    if (!user) {
        sprintf(line, "mission end: %u fatigue change(s), %u ship(s) weighed", g_tired, g_weighed);
        g_api->Log(line);
    }
    g_tired = g_weighed = 0;
}

static float SettingF(const char *section, const char *key, const char *def, float lo, float hi)
{
    char v[32];
    float f;
    g_api->ReadConfig("career_sample/settings.ini", section, key, def, v, sizeof(v));
    f = (float)atof(v);
    return f < lo ? lo : f > hi ? hi : f;
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char line[192];
    g_api = api;
    info->name = "Career sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, SetFlotilla))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5G */
    g_watches = (int)SettingF("Watch", "Watches", "4", 2.0f, 4.0f);
    g_lightTonnage = (int)SettingF("Renown", "SmallTonnage", "2000", 0.0f, 1000000.0f);
    g_lightFactor = SettingF("Renown", "SmallFactor", "0.5", 0.0f, 10.0f);
    g_heavyTonnage = (int)SettingF("Renown", "LargeTonnage", "10000", 0.0f, 1000000.0f);
    g_heavyFactor = SettingF("Renown", "LargeFactor", "1.5", 0.0f, 10.0f);
    sprintf(line, "settings: %d watches; renown x%.2f below %d GRT, x%.2f from %d GRT", g_watches, g_lightFactor,
            g_lightTonnage, g_heavyFactor, g_heavyTonnage);
    api->Log(line);
    api->OnFilter(SH3F_CREW_FATIGUE, Fatigue, 0);
    api->OnFilter(SH3F_RENOWN, Renown, 0);
    api->OnEvent(SH3EV_PATROL_START, OnPatrolStart, 0);
    api->OnEvent(SH3EV_PATROL_END, OnPatrolEnd, 0);
    api->OnEvent(SH3EV_CAREER_SAVED, OnSaved, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyLog = api->BindKey("log", "Ctrl+Shift+J");
    return SH3MOD_OK;
}
