/* combat_sample.c -- the step 5D roles (API 0.7) of the Silent Hunter III mod API, one small model each:
 *
 *   a sonar with a ping cycle    SH3OV_SENSOR for every escort's active sonar (SH3SK_SONAR, the AI's): each escort
 *                                pings every 10 s (its own phase); a target it does not hold yet can only be found as
 *                                the echo comes back (the round trip at 1500 m/s, within the scan); a target it holds
 *                                is kept as the game decides.  The game's own roll still has to pass.
 *   a pattern-running torpedo    SH3OV_WEAPON_GUIDANCE for torpedoes: with the pattern on (Ctrl+Shift+F, kept in the
 *                                save), a torpedo the player's boat fires runs straight for 1200 m, then in legs of
 *                                800 m, turning back each time (the launch course and its reverse), as the FaT did.
 *                                Off, every torpedo runs as the game steers it.
 *   air cover by date            SH3OV_AIRSTRIKE: each base and target's chance in an air session scaled by the date
 *                                (x0.5 before June 1940 .. x2.5 from May 1943), decided with the game's own roll; a
 *                                strike the game did not roll takes the first squadron in range and 4 aircraft.
 *   Ctrl+Shift+4                 logs the counts of this mission.
 *
 * It is a simulation mod (SH3MOD_AFFECTS_SIM): it changes what happens.  It decides from the game's state, the round
 * data and its saved state only, never from the wall clock, so a save and its load go on the same way.  The roles are
 * claimed in SH3Mod_Init (simulation roles can't be claimed during a mission); in a multiplayer mission the host does
 * not give them to it.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> combat_sample.c /Fecombat_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyPattern, g_keyLog;

typedef struct State {                      /* the save's block */
    sh3u32 version;
    sh3i32 pattern;                         /* 1: the player's torpedoes run the pattern */
} State;
static State g_state;
static unsigned g_sonarMissed, g_sonarHeard, g_steered, g_strikesAdded, g_strikesDropped;   /* this mission */

#define PING_PERIOD 10.0
#define SOUND_SPEED 1500.0

/* ---- the sonar */
static double Now(void)
{
    SH3Time t;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    return g_api->GetTime(&t) == SH3MOD_OK ? t.missionSeconds : 0.0;
}

static int SH3MOD_CALL SonarCheck(void *user, const SH3SensorCheck *c, SH3SensorResult *r)
{
    double now, phase, ping, echo;
    (void)user;
    if (c->player || c->held || !c->gameDetected)
        return SH3MOD_DEFAULT;              /* the player's sonar, a held target, nothing found: the game's */
    now = Now();
    phase = (double)((c->observer * 2654435761u) >> 16 & 0xffff) / 65536.0 * PING_PERIOD;
    ping = floor((now - phase) / PING_PERIOD) * PING_PERIOD + phase;    /* the last ping */
    echo = ping + 2.0 * c->distance / SOUND_SPEED;
    if (echo > now)
        echo -= PING_PERIOD;                /* (its echo is still out: the ping before) */
    if (echo > now - c->dt) {
        g_sonarHeard++;
        return SH3MOD_DEFAULT;              /* an echo came back in this scan: the game's detection stands */
    }
    g_sonarMissed++;
    r->detected = 0;                        /* between echoes: nothing new */
    return SH3MOD_OK;
}

/* ---- the torpedoes */
static int SH3MOD_CALL Launch(void *user, const SH3GuidanceState *s, SH3GuidanceOrder *o)
{
    (void)user;
    if (g_state.pattern && s->weapon == SH3WK_TORPEDO && s->owner != SH3_NO_UNIT
        && s->owner == g_api->GetPlayerUnit())
        g_api->SetRoundData(s->round, "course", &o->course, sizeof(o->course));
    return SH3MOD_DEFAULT;                  /* it leaves the tube as the game set it */
}

static int SH3MOD_CALL Steer(void *user, const SH3GuidanceState *s, SH3GuidanceOrder *o)
{
    float course;
    sh3u32 n = 0;
    int leg;
    (void)user;
    if (g_api->GetRoundData(s->round, "course", &course, sizeof(course), &n) != SH3MOD_OK || n != sizeof(course))
        return SH3MOD_DEFAULT;              /* not one of the pattern's */
    leg = s->distanceRun < 1200.0f ? 0 : 1 + (int)((s->distanceRun - 1200.0f) / 800.0f);
    if (leg & 1)
        course = course >= 180.0f ? course - 180.0f : course + 180.0f;
    if (o->course == course)
        return SH3MOD_DEFAULT;
    o->course = course;
    g_steered++;
    return SH3MOD_OK;
}

/* ---- the air cover */
static float DateFactor(void)
{
    SH3Time t;
    int ym;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    if (g_api->GetTime(&t) != SH3MOD_OK)
        return 1.0f;
    ym = t.year * 100 + t.month;
    return ym < 194006 ? 0.5f : ym < 194106 ? 0.75f : ym < 194206 ? 1.0f : ym < 194305 ? 1.5f : 2.5f;
}

static int SH3MOD_CALL Pair(void *user, const SH3AirPair *p, SH3AirDecision *d)
{
    int strike = p->roll < p->chance * DateFactor();
    (void)user;
    if (strike == (p->gameStrike != 0))
        return SH3MOD_DEFAULT;
    d->strike = strike;
    if (strike) {
        d->squadron = -1;                   /* the first squadron in range */
        d->planes = 4;
        g_strikesAdded++;
    } else {
        g_strikesDropped++;
    }
    return SH3MOD_OK;
}

/* ---- events */
static void Report(const char *what)
{
    char line[256];
    sprintf(line, "%s: pattern %s; sonar %u echo(es) heard, %u check(s) between echoes; %u course order(s); air strikes "
            "%u added, %u dropped (date x%.2f)", what, g_state.pattern ? "on" : "off", g_sonarHeard, g_sonarMissed,
            g_steered, g_strikesAdded, g_strikesDropped, DateFactor());
    g_api->Log(line);
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    (void)payload;
    if (user) {
        g_state.version = 1;
        g_state.pattern = 0;                /* (a loaded save's comes next) */
    } else {
        Report("mission end");
    }
    g_sonarMissed = g_sonarHeard = g_steered = g_strikesAdded = g_strikesDropped = 0;
}

static void SH3MOD_CALL OnSave(void *user, const void *payload)
{
    State s;
    sh3u32 n = 0;
    (void)payload;
    if (user) {
        g_api->PutSaveData("state", &g_state, sizeof(g_state));
        return;
    }
    if (g_api->GetSaveData("state", &s, sizeof(s), &n) == SH3MOD_OK && n == sizeof(s) && s.version == 1)
        g_state = s;
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    if (e->binding == g_keyPattern) {
        g_state.pattern = !g_state.pattern;
        g_api->Log(g_state.pattern ? "pattern on: the player's next torpedoes run it" : "pattern off");
    } else if (e->binding == g_keyLog) {
        Report("state");
    }
}

static void SH3MOD_CALL Released(void *user)
{
    char line[64];
    sprintf(line, "role %d released", (int)(sh3iptr)user);
    g_api->Log(line);
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    static SH3SensorProvider sonar = { sizeof(SH3SensorProvider), (void *)SH3OV_SENSOR, 0, SonarCheck, Released };
    static SH3GuidanceProvider guide = { sizeof(SH3GuidanceProvider), (void *)SH3OV_WEAPON_GUIDANCE, 0, Launch, Steer, 0,
                                         Released };
    static SH3AirStrikeProvider air = { sizeof(SH3AirStrikeProvider), (void *)SH3OV_AIRSTRIKE, 0, 0, Pair, Released };
    SH3Scope scope;
    char line[128];
    int a, b, c;
    g_api = api;
    info->name = "Combat sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, SpawnAirStrike))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5D */
    memset(&scope, 0, sizeof(scope));
    scope.size = sizeof(scope);
    scope.mask = SH3SCOPE_SENSOR;
    scope.sensor = SH3SK_SONAR;
    a = api->ClaimOverride(SH3OV_SENSOR, &scope, &sonar, sizeof(sonar));
    scope.mask = SH3SCOPE_WEAPON;
    scope.weapon = SH3WK_TORPEDO;
    b = api->ClaimOverride(SH3OV_WEAPON_GUIDANCE, &scope, &guide, sizeof(guide));
    c = api->ClaimOverride(SH3OV_AIRSTRIKE, 0, &air, sizeof(air));
    sprintf(line, "claims: sonar %s, torpedoes %s, air strikes %s", a > 0 ? "ok" : "refused", b > 0 ? "ok" : "refused",
            c > 0 ? "ok" : "refused");
    api->Log(line);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_SAVE_BEGIN, OnSave, (void *)1);
    api->OnEvent(SH3EV_SAVE_LOADED, OnSave, (void *)0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyPattern = api->BindKey("pattern", "Ctrl+Shift+F");
    g_keyLog = api->BindKey("log", "Ctrl+Shift+4");
    return SH3MOD_OK;
}
