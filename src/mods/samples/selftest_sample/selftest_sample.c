/* selftest_sample.c -- a self-checking observer of the Silent Hunter III mod API.  It changes nothing in the game;
 * it checks, while you play, that what the game hands to mods keeps the promises of sh3mod.h:
 *
 *   events       the order they come in (a mission's start and end, a save's begin and end, a load), their payloads
 *                in the documented ranges, and their agreement with the queries at that moment (a music change and
 *                GetSituation, a time compression change and GetTimeCompression, an event view and GetEventView, a
 *                view change and GetOptics, a radio message and the radio log, a round and GetRound, ...)
 *   queries      every two seconds of a mission (every ten for the crew and the zones): the units, the contacts, the
 *                camera, the time, the optics, the sea, the environment, the time compression, the situation, the
 *                radio, the crew; each one's fields in range and agreeing with the others
 *   filters      the presentation filters (stars, lens, sun, cloud light, rain, reports, ambient sound, cloud
 *                textures, sonar pings, cameras, lightning): the game's value and context in range.  It passes every
 *                value through (SH3MOD_DEFAULT): nothing it sees is changed
 *   saves        a block of save data written at each save comes back unchanged at its load, and the mod's random
 *                stream goes on after the load where the save left it
 *
 * Each check counts its passes and failures.  The first failures of a check go into the mods log
 * ("FAIL <check>: what was expected, what was seen"), all of them into selftest_sample\selftest_sample.log.  The
 * tally is kept over the game's runs in selftest_sample\selftest_tally.txt (delete it to start over), so the coverage
 * grows as you play: a check that has never had its situation is "not seen yet".
 *
 *   Ctrl+Shift+T     the summary: in the mods log, and on the screen for 15 seconds
 *   a mission's end  the summary in the mods log
 *
 * It is a presentation mod (no SH3MOD_AFFECTS_SIM): a state dump with it is bit-identical to one without it.  It
 * draws its random numbers from its own streams 7 and 8, which the host seeds without touching the game's.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> selftest_sample.c /Feselftest_sample.sh3mod.dll /link /NOIMPLIB
 *        /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <direct.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

/* ------------------------------------------------------------------------------------------------ the checks */
#define CHECKS(X) \
    X(MISSION_ORDER,   "mission.order",    "a mission start comes outside a mission, its end inside one") \
    X(MISSION_FIELDS,  "mission.fields",   "a mission event's mode is a game mode; the end's mode is the start's") \
    X(SAVE_ORDER,      "save.order",       "a save's end follows its begin (same name), a load follows its mission's start") \
    X(SAVE_NAMES,      "save.names",       "a save event names its folder and its save") \
    X(SAVE_DATA,       "save.data",        "the save data written at a save comes back unchanged at its load") \
    X(SAVE_RANDOM,     "save.random",      "GetRandom goes on after a load where the save left it") \
    X(LOGIC_STEP,      "logic.step",       "a logic step's seconds, date and time are valid; replayed ones come before the start") \
    X(LOGIC_CLOCK,     "logic.clock",      "a live logic step's date and time are GetTime's") \
    X(FRAME,           "frame",            "a frame's seconds (up to 1/6), time compression and flags are valid") \
    X(SIM_STEP,        "sim.step",         "a simulation step's seconds are 0..1") \
    X(RENDER,          "render",           "a render layer is known, with a size; the sky layer has a radius") \
    X(KEY,             "key",              "a key event is one of this mod's bindings") \
    X(OWN_ONLY,        "own.only",         "the UI and unit-control events of other mods never reach this one") \
    X(COMMAND,         "command",          "a command event has an id and a name or none") \
    X(TIME,            "time",             "GetTime's fields are valid; the mission seconds never go back") \
    X(UNITS_WALK,      "units.walk",       "the unit list ends, and each unit resolves to itself") \
    X(UNITS_FIELDS,    "units.fields",     "each unit's type, side, position, heading and names are valid") \
    X(UNITS_PLAYER,    "units.player",     "exactly one unit is the player's, and it is GetPlayerUnit") \
    X(UNITS_GROUPS,    "units.groups",     "a unit's group leader resolves and is its group's member 0") \
    X(CONTACTS,        "contacts",         "the contact list ends; each contact's kind, unit and age are valid") \
    X(CAMERA,          "camera",           "GetCamera's position is finite, its rotation orthonormal, its viewport sized") \
    X(OPTICS,          "optics",           "GetOptics' camera, zoom, masts and lens effect are in range") \
    X(ENVIRONMENT,     "environment",      "GetEnvironment's light, moon, clouds, fog, rain, wind and directions are valid") \
    X(MOON_LIGHT,      "moon.light",       "the moon's lit fraction is (1 - cos(2 pi phase)) / 2") \
    X(SEA_PATCH,       "sea.patch",        "GetSeaPatch's heights are finite; its last row and column repeat the first") \
    X(SEA_HEIGHT,      "sea.height",       "SeaHeight agrees with GetSeaPatch's vertices around the point") \
    X(TC,              "tc",               "GetTimeCompression's values are finite; the compression is within its limit") \
    X(SITUATION,       "situation",        "GetSituation's fields are valid and its music is the last track that started") \
    X(EVENT_VIEW,      "event.view",       "GetEventView's view, when one runs, is valid") \
    X(RADIO,           "radio",            "GetRadioState's counts are valid and the radio log has logEntries entries") \
    X(CAREER,          "career",           "GetCareer's captain, boat, rank, patrol and folder are valid; its patrols resolve") \
    X(CAREER_DATA,     "career.data",      "career data put comes back unchanged") \
    X(CREW_COMPARTMENT, "crew.compartment", "each compartment's level is a step (0, 0.33, 0.66, 1); its values in range") \
    X(CREW_MEMBERS,    "crew.members",     "each crew record's grade, health, hit points, fatigue and morale are in range") \
    X(ZONES,           "zones",            "the player's damage zones are counted and each zone's state is 0..1") \
    X(VIEW_CHANGED,    "ev.view",          "a view change's cameras are known and follow each other") \
    X(VIEW_OPTICS,     "ev.view.optics",   "after a view change GetOptics has its camera and scene") \
    X(MAST,            "ev.mast",          "a mast event's mast and raise are in range") \
    X(TC_CHANGED,      "ev.tc",            "a time compression change changes it, follows the last, and is GetTimeCompression's") \
    X(MUSIC,           "ev.music",         "a music change follows the last and is GetSituation's music") \
    X(CAMERA_EVENT,    "ev.camera",        "an event view's start is GetEventView's; an end follows a start") \
    X(RADIO_MESSAGE,   "ev.radio",         "a radio message has a source and a text, and the radio log's last entry has it") \
    X(ROUND,           "ev.round",         "a round launched resolves through GetRound with its kind and owner") \
    X(WEAPON,          "ev.weapon",        "a weapon fired has a kind and counts; its torpedo or bomb resolves") \
    X(EXPLOSION,       "ev.explosion",     "an explosion's kind and radius are valid (a shell's radius 0)") \
    X(TORPEDO_HIT,     "ev.torpedo",       "a torpedo hit's kind, cause and damages are valid") \
    X(SHELL_IMPACT,    "ev.impact",        "a shell impact's kind, weapon and damages are valid") \
    X(DAMAGE,          "ev.damage",        "a damage event's kind is known, its hull damage 0..1 and not less after") \
    X(AI_STATE,        "ev.ai",            "an AI state change is known, its previous state the unit's last") \
    X(WEATHER,         "ev.weather",       "a weather change's targets are valid and follow the last") \
    X(ENV_INIT,        "ev.env.init",      "the environment's start has a date, a time, a position and a weather") \
    X(GROUP,           "ev.group",         "a group arranged has members, its leader among them, and a spacing") \
    X(LIGHTNING,       "ev.lightning",     "a lightning strike's distance and bearing are valid") \
    X(AIRSTRIKE,       "ev.airstrike",     "an air strike's source, aircraft and distance are valid") \
    X(CAMPAIGN,        "ev.campaign",      "a campaign action's kind and units are valid") \
    X(CREW_TICK,       "ev.crew.tick",     "the watch tick's values are valid and its levels are GetCrewCompartment's") \
    X(CASUALTY,        "ev.casualty",      "a casualty's state is GetCrewMember's health") \
    X(REPAIRED,        "ev.repaired",      "a repair's kind, compartment and item are valid") \
    X(PATROL,          "ev.patrol",        "a patrol's start is GetCareer's patrol; the career's save names the next patrol") \
    X(F_ARGS,          "f.args",           "a filter call has its id, the value, the game's and the current one") \
    X(F_STARS,         "f.stars",          "the stars' brightness is 0..4 and the moon phase 0..1") \
    X(F_LENS,          "f.lens",           "the game's lens effect is 0..3 with an amount 0..1") \
    X(F_SUN,           "f.sun",            "the sun's disc is 0 or 1 and its halo 0..1") \
    X(F_CLOUD_LIGHT,   "f.cloud.light",    "the clouds' light is finite with a direction") \
    X(F_PRECIP,        "f.precip",         "the rain's drawing values are valid") \
    X(F_REPORT,        "f.report",         "a report's kind is known and its text fits its length") \
    X(F_AMBIENT,       "f.ambient",        "an ambient loop's level and place are valid") \
    X(F_CLOUD_TEXTURE, "f.cloud.texture",  "a cloud texture has a file and a weather 0..3") \
    X(F_SONAR,         "f.sonar",          "a sonar ping's volume, interval and place are valid") \
    X(F_CAMERA,        "f.camera",         "a camera's field of view is 1..179 and its far plane beyond its near one") \
    X(F_LIGHTNING,     "f.lightning",      "a lightning strike's values and effect index are valid")

#define ENUM_(e, id, what) C_##e,
enum { CHECKS(ENUM_) C_COUNT };
#define ID_(e, id, what) id,
static const char *const kId[C_COUNT] = { CHECKS(ID_) };
#define WHAT_(e, id, what) what,
static const char *const kWhat[C_COUNT] = { CHECKS(WHAT_) };

static const SH3ModApi *g_api;
static unsigned long g_pass[C_COUNT], g_fail[C_COUNT];         /* this run */
static unsigned long g_oldPass[C_COUNT], g_oldFail[C_COUNT];   /* the earlier runs (the tally file) */
static char g_first[C_COUNT][200];                             /* the first failure (this run or an earlier one) */
static int g_logged[C_COUNT];
static int g_fileLines;
static char g_folder[260];

static void Line(const char *text) { g_api->Log(text); }

static void Pass(int c) { g_pass[c]++; }

static void Fail(int c, const char *format, ...)
{
    char detail[200], line[300];
    va_list a;
    va_start(a, format);
    _vsnprintf(detail, sizeof(detail) - 1, format, a);
    va_end(a);
    detail[sizeof(detail) - 1] = 0;
    g_fail[c]++;
    if (!g_first[c][0])
        strcpy(g_first[c], detail);
    sprintf(line, "FAIL %s: %s", kId[c], detail);
    if (g_logged[c] < 3) {
        g_logged[c]++;
        Line(line);
    }
    if (g_fileLines < 2000) {
        g_fileLines++;
        g_api->LogFile(line);
    }
}

/* one evaluation: cond passes, else the failure's text */
#define T(c, cond, ...) do { if (cond) Pass(c); else Fail(c, __VA_ARGS__); } while (0)

static int Fin(double x) { return x == x && x - x == 0.0; }
static int In(double x, double lo, double hi) { return Fin(x) && x >= lo && x <= hi; }
static int Bool(sh3i32 v) { return v == 0 || v == 1; }
static int Term(const char *s, size_t n) { return memchr(s, 0, n) != 0; }
static int Date(sh3i32 d) { return d / 10000 >= 1800 && d / 10000 <= 2200 && d / 100 % 100 >= 1 && d / 100 % 100 <= 12
                                   && d % 100 >= 1 && d % 100 <= 31; }
static int Hhmm(sh3i32 t) { return t >= 0 && t / 100 < 24 && t % 100 < 60; }
static int Hhmmss(sh3i32 t) { return t >= 0 && t / 10000 < 24 && t / 100 % 100 < 60 && t % 100 < 60; }
static int Step(float v) { return fabs(v) < 0.005 || fabs(v - 0.33) < 0.005 || fabs(v - 0.66) < 0.005 || fabs(v - 1.0) < 0.005; }
static int Known(SH3Unit u)
{
    SH3UnitInfo i;
    if (u == SH3_NO_UNIT)
        return 1;
    memset(&i, 0, sizeof(i));
    i.size = sizeof(i);
    return g_api->GetUnit(u, &i) == SH3MOD_OK && i.unit == u;
}
static int WeatherOk(const SH3Weather *w)
{
    return w->clouds >= 0 && w->clouds <= 2 && w->precipitation >= 0 && w->precipitation <= 2 && w->fog >= 0
        && w->fog <= 3 && In(w->windSpeed, 0, 200) && In(w->windHeading, 0, 360);
}

/* ------------------------------------------------------------------------------------------------ the tally */
static void TallyPath(char *path, const char *file) { sprintf(path, "%s%s", g_folder, file); }

static void TallyRead(void)
{
    char path[300], text[400], id[64];
    unsigned long p, f;
    int c;
    FILE *in;
    TallyPath(path, "selftest_tally.txt");
    in = fopen(path, "r");
    if (!in)
        return;
    while (fgets(text, sizeof(text), in)) {
        const char *bar = strchr(text, '|');
        if (sscanf(text, "%63s %lu %lu", id, &p, &f) != 3)
            continue;
        for (c = 0; c < C_COUNT; c++)
            if (!strcmp(id, kId[c])) {
                g_oldPass[c] = p;
                g_oldFail[c] = f;
                if (bar && bar[1] && bar[1] != '\n') {
                    strncpy(g_first[c], bar + 1, sizeof(g_first[c]) - 1);
                    g_first[c][strcspn(g_first[c], "\r\n")] = 0;
                }
            }
    }
    fclose(in);
}

static void TallyWrite(void)
{
    char path[300];
    int c;
    FILE *out;
    TallyPath(path, "selftest_tally.txt");
    out = fopen(path, "w");
    if (!out)
        return;
    for (c = 0; c < C_COUNT; c++)
        fprintf(out, "%s %lu %lu|%s\n", kId[c], g_oldPass[c] + g_pass[c], g_oldFail[c] + g_fail[c], g_first[c]);
    fclose(out);
}

static char g_summary[8][200];
static int g_summaryLines;
static float g_showSeconds;

static void Summary(void)
{
    int c, passed = 0, failed = 0, unseen = 0, n = 0;
    unsigned long evals = 0, fails = 0;
    char line[600], unseenIds[2000];
    unseenIds[0] = 0;
    for (c = 0; c < C_COUNT; c++) {
        unsigned long p = g_oldPass[c] + g_pass[c], f = g_oldFail[c] + g_fail[c];
        evals += g_pass[c] + g_fail[c];
        fails += g_fail[c];
        if (f)
            failed++;
        else if (p)
            passed++;
        else {
            unseen++;
            if (strlen(unseenIds) + strlen(kId[c]) + 2 < sizeof(unseenIds))
                sprintf(unseenIds + strlen(unseenIds), "%s%s", unseenIds[0] ? " " : "", kId[c]);
        }
    }
    sprintf(line, "summary: %d checks: %d passed, %d FAILED, %d not seen yet (this run: %lu evaluations, %lu failure(s))",
            C_COUNT, passed, failed, unseen, evals, fails);
    Line(line);
    g_summaryLines = 0;
    strcpy(g_summary[g_summaryLines++], line + 9);
    for (c = 0; c < C_COUNT; c++)
        if (g_oldFail[c] + g_fail[c]) {
            sprintf(line, "  FAILED %s (%lu of %lu): %s; first: %s", kId[c], g_oldFail[c] + g_fail[c],
                    g_oldPass[c] + g_pass[c] + g_oldFail[c] + g_fail[c], kWhat[c], g_first[c]);
            Line(line);
            if (g_summaryLines < 8 && n++ < 6) {
                strncpy(g_summary[g_summaryLines], line + 2, sizeof(g_summary[0]) - 1);
                g_summary[g_summaryLines++][sizeof(g_summary[0]) - 1] = 0;
            }
        }
    if (unseen) {
        sprintf(line, "  not seen yet: %s", unseenIds);
        Line(line);
    }
    TallyWrite();
}

/* ------------------------------------------------------------------------------------------------ the state */
static sh3i32 g_key;
static int g_inMission, g_mode = -1, g_multiplayer, g_justStarted, g_saveBegun, g_opticsCalls;
static char g_saveName[260];
static double g_missionSeconds;
static int g_camera = -2;                   /* the last view change's camera (-2: none yet) */
static float g_tcTo = -1.0f;                /* the last time compression change's (-1: none yet) */
static int g_musicTo = -1;                  /* the last track's state (-1: none, as the host's) */
static int g_haveWeather;
static SH3Weather g_weather;
static unsigned long g_viewsStarted;        /* bit per SH3CameraEventId */
static int g_patrolEnded = -1;
static float g_sweep, g_crewSweep;
static int g_sceneDue;
static struct { SH3Unit unit; sh3i32 state; } g_ai[1024];

static void MissionReset(void)
{
    g_camera = -2;
    g_tcTo = -1.0f;
    g_haveWeather = 0;
    g_viewsStarted = 0;
    g_missionSeconds = -1.0;
    g_sweep = g_crewSweep = 0.0f;
    g_sceneDue = 0;
    memset(g_ai, 0, sizeof(g_ai));
}

static int PlayerMode(void)                 /* a mission with the player's boat and crew */
{
    return g_inMission && (g_mode == SH3GM_SINGLE_MISSION || g_mode == SH3GM_CAREER || g_mode == SH3GM_SINGLE_MISSION_SAVE
                           || g_mode == SH3GM_CAREER_SAVE) && g_api->GetPlayerUnit() != SH3_NO_UNIT;
}
static int CareerMode(void) { return g_mode == SH3GM_CAREER || g_mode == SH3GM_CAREER_SAVE; }

/* ------------------------------------------------------------------------------------------------ the sweeps */
static void SweepTime(void)
{
    SH3Time t;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    if (g_api->GetTime(&t) != SH3MOD_OK)
        return;
    T(C_TIME, t.month >= 1 && t.month <= 12 && t.day >= 1 && t.day <= 31 && t.hour >= 0 && t.hour < 24 && t.minute >= 0
      && t.minute < 60 && t.second >= 0 && t.second < 61 && Fin(t.missionSeconds) && t.missionSeconds >= g_missionSeconds
      && In(t.timeCompression, 0, 100000) && Bool(t.paused) && Bool(t.windowActive),
      "%04d-%02d-%02d %02d:%02d:%02d, mission seconds %.3f (before %.3f), compression %g, paused %d, active %d", t.year,
      t.month, t.day, t.hour, t.minute, t.second, t.missionSeconds, g_missionSeconds, t.timeCompression, t.paused,
      t.windowActive);
    if (Fin(t.missionSeconds))
        g_missionSeconds = t.missionSeconds;
}

static void SweepUnits(void)
{
    SH3Unit h, player = g_api->GetPlayerUnit(), flagged = SH3_NO_UNIT;
    SH3UnitInfo u;
    int n = 0, players = 0, groups = 0, walkOk = 1, fieldsOk = 1, groupsOk = 1;
    char walkWhy[160] = "", fieldsWhy[200] = "", groupsWhy[160] = "";
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT; h = g_api->UnitNext(h)) {
        if (++n > 50000) {
            walkOk = 0;
            strcpy(walkWhy, "more than 50000 units: the list does not end");
            break;
        }
        memset(&u, 0, sizeof(u));
        u.size = sizeof(u);
        if (g_api->GetUnit(h, &u) != SH3MOD_OK || u.unit != h) {
            if (walkOk)
                sprintf(walkWhy, "unit %08x of the list: GetUnit gives %08x", (unsigned)h, (unsigned)u.unit);
            walkOk = 0;
            continue;
        }
        if (fieldsOk && !(u.type >= 0 && u.type < 500 && u.side >= 0 && u.side <= 2 && Fin(u.x) && Fin(u.z)
                          && In(u.lat, -90, 90) && In(u.lon, -180, 180) && Fin(u.y) && In(u.heading, 0, 360)
                          && Fin(u.speed) && Term(u.className, sizeof(u.className)) && Term(u.name, sizeof(u.name))
                          && Term(u.country, sizeof(u.country)))) {
            fieldsOk = 0;
            sprintf(fieldsWhy, "unit %08x: type %d, side %d, at %.0f %.0f (lon %.3f lat %.3f, y %.1f), heading %.1f, speed %.1f",
                    (unsigned)h, u.type, u.side, u.x, u.z, u.lon, u.lat, u.y, u.heading, u.speed);
        }
        if (u.flags & SH3UF_PLAYER) {
            players++;
            flagged = h;
        }
        if (u.groupLeader != SH3_NO_UNIT && groups < 300) {
            SH3Unit first = g_api->GroupMember(h, 0);
            groups++;
            if (groupsOk && (!Known(u.groupLeader) || first != u.groupLeader)) {
                groupsOk = 0;
                sprintf(groupsWhy, "unit %08x: leader %08x, GroupMember 0 %08x", (unsigned)h, (unsigned)u.groupLeader,
                        (unsigned)first);
            }
        }
    }
    T(C_UNITS_WALK, walkOk, "%s", walkWhy);
    T(C_UNITS_FIELDS, fieldsOk, "%s", fieldsWhy);
    if (groups)
        T(C_UNITS_GROUPS, groupsOk, "%s", groupsWhy);
    if (player != SH3_NO_UNIT)
        T(C_UNITS_PLAYER, players == 1 && flagged == player, "%d unit(s) flagged the player's (%08x), GetPlayerUnit %08x",
          players, (unsigned)flagged, (unsigned)player);
}

static void SweepContacts(void)
{
    SH3Contact c;
    int i, r = SH3MOD_OK, ok = 1;
    char why[200] = "";
    for (i = 0; i < 5000; i++) {
        memset(&c, 0, sizeof(c));
        c.size = sizeof(c);
        r = g_api->GetContact(i, &c);
        if (r != SH3MOD_OK)
            break;
        if (ok && !(c.kind >= SH3CK_GROUP && c.kind <= SH3CK_REPORTED_GROUP && Fin(c.age) && c.age >= 0 && Known(c.unit)
                    && Fin(c.x) && Fin(c.z) && In(c.lat, -90, 90) && (c.heading == -1000 || In(c.heading, 0, 360))
                    && (c.speed == -1000 || In(c.speed, 0, 1000)))) {
            ok = 0;
            sprintf(why, "contact %d: kind %d, unit %08x, age %g, at %.0f %.0f, heading %g, speed %g", i, c.kind,
                    (unsigned)c.unit, c.age, c.x, c.z, c.heading, c.speed);
        }
    }
    if (ok && r != SH3MOD_E_NOTFOUND)
        sprintf(why, "the list ends after %d contact(s) with %d, not E_NOTFOUND", i, r);
    T(C_CONTACTS, ok && r == SH3MOD_E_NOTFOUND, "%s", why);
}

static void SweepCamera(void)
{
    SH3CameraState s;
    int i, j, ok = 1;
    const float *m;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_api->GetCamera(&s) != SH3MOD_OK)
        return;
    m = s.rotation;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++) {
            double d = m[i * 3] * m[j * 3] + m[i * 3 + 1] * m[j * 3 + 1] + m[i * 3 + 2] * m[j * 3 + 2];
            if (!Fin(d) || fabs(d - (i == j ? 1.0 : 0.0)) > 0.02)
                ok = 0;
        }
    T(C_CAMERA, ok && Fin(s.x) && Fin(s.z) && Fin(s.y) && In(s.lat, -90, 90) && s.viewportWidth > 0 && s.viewportHeight > 0,
      "at %.1f %.1f %.1f, viewport %dx%d, rotation %.3f %.3f %.3f / %.3f %.3f %.3f / %.3f %.3f %.3f", s.x, s.y, s.z,
      s.viewportWidth, s.viewportHeight, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8]);
}

static void SweepOptics(void)
{
    SH3Optics o;
    int i, masts = 1;
    memset(&o, 0, sizeof(o));
    o.size = sizeof(o);
    if (g_api->GetOptics(&o) != SH3MOD_OK || g_opticsCalls++ == 0)
        return;                             /* (the first call turns the host's watch on) */
    for (i = 0; i < 3; i++)
        if (!(o.mastRaised[i] == -1.0f || In(o.mastRaised[i], 0, 1)) || !Fin(o.mastHead[i]))
            masts = 0;
    T(C_OPTICS, o.camera >= SH3CAM_NONE && o.camera <= SH3CAM_OBSERVATION_PERISCOPE && Bool(o.scene) && In(o.zoom, 0.01, 100)
      && Fin(o.eyeAboveWater) && masts && o.lensEffect >= SH3LE_NONE && o.lensEffect <= SH3LE_GLARE && In(o.lensAmount, 0, 1),
      "camera %d, scene %d, zoom %g, eye %g, masts %g %g %g (heads %g %g %g), lens %d %g", o.camera, o.scene, o.zoom,
      o.eyeAboveWater, o.mastRaised[0], o.mastRaised[1], o.mastRaised[2], o.mastHead[0], o.mastHead[1], o.mastHead[2],
      o.lensEffect, o.lensAmount);
}

static void SweepTc(void)
{
    SH3TimeCompression t;
    int i, causes = 1;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    if (g_api->GetTimeCompression(&t) != SH3MOD_OK)
        return;
    for (i = 0; i < 15; i++)
        if (!Fin(t.causes[i]))
            causes = 0;
    T(C_TC, In(t.compression, 0, 100000) && In(t.current, 0, 100000) && Fin(t.limit) && In(t.maximum, 1, 100000) && causes
      && (t.limit <= 0 || t.current <= t.limit * 1.001f + 0.001f),
      "compression %g, current %g, limit %g, maximum %g", t.compression, t.current, t.limit, t.maximum);
}

static void SweepSituation(void)
{
    SH3Situation s;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_api->GetSituation(&s) != SH3MOD_OK)
        return;
    T(C_SITUATION, s.situation >= 0 && Bool(s.deep) && s.musicState >= -1 && s.musicState == g_musicTo
      && Term(s.musicStateName, sizeof(s.musicStateName)) && Term(s.musicFile, sizeof(s.musicFile)),
      "situation %d, deep %d, music state %d (the last track's %d), track %d", s.situation, s.deep, s.musicState, g_musicTo,
      s.musicTrack);
}

static void SweepEventView(void)
{
    SH3EventView v;
    memset(&v, 0, sizeof(v));
    v.size = sizeof(v);
    if (g_api->GetEventView(&v) != SH3MOD_OK)
        return;
    T(C_EVENT_VIEW, Bool(v.active) && (!v.active || (v.event >= SH3CE_TORPEDO_LAUNCH_LEFT && v.event <= SH3CE_DEPTH_CHARGES_LAUNCH
      && Bool(v.directed) && Bool(v.mainView) && Bool(v.shown) && Fin(v.timeLeft) && In(v.blur, 0, 1)
      && Term(v.name, sizeof(v.name)) && Fin(v.pose.x) && Fin(v.pose.z) && Fin(v.pose.y))),
      "active %d, event %d, directed %d, main %d, shown %d, %g s left, blur %g", v.active, v.event, v.directed, v.mainView,
      v.shown, v.timeLeft, v.blur);
}

static void SweepRadio(void)
{
    SH3RadioState s;
    SH3RadioLogEntry e;
    int last = SH3MOD_OK, past;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_api->GetRadioState(&s) != SH3MOD_OK)
        return;
    memset(&e, 0, sizeof(e));
    e.size = sizeof(e);
    if (s.logEntries > 0)
        last = g_api->GetRadioLog(s.logEntries - 1, &e);
    past = g_api->GetRadioLog(s.logEntries, &e);
    T(C_RADIO, Bool(s.canReceive) && s.contactReports >= 0 && s.contactReportsAnswered >= 0
      && s.contactReportsAnswered <= s.contactReports && s.patrolReports >= 0 && s.patrolReportsAnswered >= 0
      && s.patrolReportsAnswered <= s.patrolReports && s.logEntries >= 0 && s.deferred >= 0 && last == SH3MOD_OK
      && past == SH3MOD_E_NOTFOUND,
      "can receive %d, contact reports %d (%d answered), patrol reports %d (%d answered), %d log entries (the last: %d, "
      "past it: %d), %d deferred", s.canReceive, s.contactReports, s.contactReportsAnswered, s.patrolReports,
      s.patrolReportsAnswered, s.logEntries, last, past, s.deferred);
}

static void SweepCrew(void)
{
    SH3CrewCompartmentInfo k;
    SH3CrewMemberInfo m;
    int i, r, ok = 1, members = 0;
    char why[200] = "";
    for (i = 0; i < SH3CC_COUNT; i++) {
        memset(&k, 0, sizeof(k));
        k.size = sizeof(k);
        r = g_api->GetCrewCompartment(i, &k);
        if (r == SH3MOD_E_STATE)
            return;
        if (r != SH3MOD_OK)
            continue;
        T(C_CREW_COMPARTMENT, k.category == i && Step(k.level) && In(k.strength, 0, 1) && In(k.damage, 0, 1)
          && In(k.flooding, 0, 1) && k.members >= 0 && k.capacity >= 0 && k.officer >= -1 && k.items >= 0,
          "compartment %d (category %d): level %g, strength %g, damage %g, flooding %g, %d member(s) of %d places, officer %d",
          i, k.category, k.level, k.strength, k.damage, k.flooding, k.members, k.capacity, k.officer);
    }
    for (i = 0; i < SH3_CREW_RECORDS; i++) {
        memset(&m, 0, sizeof(m));
        m.size = sizeof(m);
        if (g_api->GetCrewMember(i, &m) != SH3MOD_OK)
            continue;
        members++;
        if (ok && !(m.member == i && m.category >= 0 && m.category < SH3CC_COUNT && m.grade >= 0 && m.grade <= 8
                    && m.health >= 0 && m.health <= 2 && Fin(m.hitPoints) && m.hitPoints <= m.fullHitPoints + 0.01f
                    && In(m.fatigue, -0.01, m.fatigueMax + 0.01) && Fin(m.morale)
                    && m.morale >= m.moraleMin - 0.01f && m.morale <= m.moraleMax + 0.01f && Term(m.name, sizeof(m.name)))) {
            ok = 0;
            sprintf(why, "record %d (%d) '%.30s': category %d, grade %d, health %d, hit points %g of %g, fatigue %g of %g, "
                    "morale %g in %g..%g", i, m.member, m.name, m.category, m.grade, m.health, m.hitPoints, m.fullHitPoints,
                    m.fatigue, m.fatigueMax, m.morale, m.moraleMin, m.moraleMax);
        }
    }
    if (members)
        T(C_CREW_MEMBERS, ok, "%s", why);
}

static void SweepZones(void)
{
    SH3ZoneInfo z;
    SH3Unit me = g_api->GetPlayerUnit();
    int i, count, ok = 1;
    char why[200] = "";
    memset(&z, 0, sizeof(z));
    z.size = sizeof(z);
    if (g_api->GetZone(me, 0, &z) != SH3MOD_OK)
        return;
    count = z.count;
    for (i = 0; i < count && i < 2000; i++) {
        memset(&z, 0, sizeof(z));
        z.size = sizeof(z);
        if (g_api->GetZone(me, i, &z) != SH3MOD_OK || z.unit != me || z.index != i || z.count != count
            || !In(z.level, 0, 1) || !In(z.water, 0, 1) || !In(z.flood, 0, 1) || z.hitPoints < 0
            || !Term(z.typeName, sizeof(z.typeName)) || !Term(z.compartment, sizeof(z.compartment))) {
            ok = 0;
            sprintf(why, "zone %d of %d (index %d, count %d): damage %g, open %g, flooding %g, hit points %d", i, count,
                    z.index, z.count, z.level, z.water, z.flood, z.hitPoints);
            break;
        }
    }
    if (ok) {
        memset(&z, 0, sizeof(z));
        z.size = sizeof(z);
        if (g_api->GetZone(me, count, &z) != SH3MOD_E_NOTFOUND) {
            ok = 0;
            sprintf(why, "zone %d (past the %d) does not give E_NOTFOUND", count, count);
        }
    }
    T(C_ZONES, count > 0 && ok, "%d zone(s): %s", count, why);
}

/* in a 3D layer: the scene exists */
static void SweepScene(void)
{
    static SH3SeaPatch p;
    SH3Environment e;
    SH3CameraState cam;
    double lit, sd, md;
    memset(&e, 0, sizeof(e));
    e.size = sizeof(e);
    if (g_api->GetEnvironment(&e) == SH3MOD_OK) {
        sd = sqrt(e.sunDirection[0] * e.sunDirection[0] + e.sunDirection[1] * e.sunDirection[1]
                  + e.sunDirection[2] * e.sunDirection[2]);
        md = sqrt(e.moonDirection[0] * e.moonDirection[0] + e.moonDirection[1] * e.moonDirection[1]
                  + e.moonDirection[2] * e.moonDirection[2]);
        T(C_ENVIRONMENT, In(e.lightLevel, 0, 10) && In(e.sunAltitude, -180, 180) && In(e.moonAltitude, -90, 90)
          && In(e.moonPhase, 0, 1) && In(e.moonIllumination, 0, 1) && e.clouds >= 0 && e.clouds <= 2
          && In(e.cloudWeather, 0, 2) && e.fog >= 0 && e.fog <= 3 && In(e.rainIntensity, 0, 1) && In(e.windSpeed, 0, 200)
          && In(e.windHeading, 0, 360) && In(e.stormFactor, 0, 1) && Bool(e.lightning) && WeatherOk(&e.target)
          && Bool(e.nearLand) && Bool(e.weatherProvider) && In(e.sunAzimuth, 0, 360) && In(e.moonAzimuth, 0, 360)
          && fabs(sd - 1) < 0.01 && fabs(md - 1) < 0.01,
          "light %g, sun %g (azimuth %g), moon %g (azimuth %g, phase %g, lit %g), clouds %d (%g), fog %d, rain %g, wind %g "
          "from %g, storm %g, sun and moon directions %g %g long", e.lightLevel, e.sunAltitude, e.sunAzimuth, e.moonAltitude,
          e.moonAzimuth, e.moonPhase, e.moonIllumination, e.clouds, e.cloudWeather, e.fog, e.rainIntensity, e.windSpeed,
          e.windHeading, e.stormFactor, sd, md);
        lit = (1.0 - cos(6.283185307179586 * e.moonPhase)) / 2.0;
        T(C_MOON_LIGHT, fabs(lit - e.moonIllumination) < 0.02, "phase %g: lit %g, expected %g", e.moonPhase,
          e.moonIllumination, lit);
    }
    memset(&p, 0, sizeof(p));
    p.size = sizeof(p);
    memset(&cam, 0, sizeof(cam));
    cam.size = sizeof(cam);
    if (g_api->GetSeaPatch(&p) == SH3MOD_OK && g_api->GetCamera(&cam) == SH3MOD_OK) {
        int i, j, ok = 1;
        for (i = 0; i < SH3_SEA_GRID * SH3_SEA_GRID; i++)
            if (!In(p.heights[i], -100, 100))
                ok = 0;
        for (i = 0; i < SH3_SEA_GRID; i++)
            if (p.heights[i * SH3_SEA_GRID + SH3_SEA_GRID - 1] != p.heights[i * SH3_SEA_GRID]
                || p.heights[(SH3_SEA_GRID - 1) * SH3_SEA_GRID + i] != p.heights[i])
                ok = 0;
        T(C_SEA_PATCH, ok && Fin(p.originX) && Fin(p.originZ) && p.periodX > 0 && p.periodZ > 0 && p.reserved == 0,
          "origin %.1f %.1f, period %g %g, reserved %u, heights %g %g .. %g", p.originX, p.originZ, p.periodX, p.periodZ,
          (unsigned)p.reserved, p.heights[0], p.heights[1], p.heights[SH3_SEA_GRID * SH3_SEA_GRID - 1]);
        if (ok && p.periodX > 0 && p.periodZ > 0) {
            /* the camera's point (a little off a vertex): the vertices around it, in the patch's repeat */
            double x = cam.x + 0.37, z = cam.z - 0.29;
            double fx = ((x - p.originX) / p.periodX + 0.5) * (SH3_SEA_GRID - 1);
            double fz = ((z - p.originZ) / p.periodZ + 0.5) * (SH3_SEA_GRID - 1);
            int ix = (int)floor(fx), iz = (int)floor(fz);
            float v[4], lo, hi, nearest = 0.0f, bilinear = 0.0f;
            int rn, rb, near4 = 0;
            ix = ((ix % (SH3_SEA_GRID - 1)) + (SH3_SEA_GRID - 1)) % (SH3_SEA_GRID - 1);
            iz = ((iz % (SH3_SEA_GRID - 1)) + (SH3_SEA_GRID - 1)) % (SH3_SEA_GRID - 1);
            v[0] = p.heights[iz * SH3_SEA_GRID + ix];
            v[1] = p.heights[iz * SH3_SEA_GRID + ix + 1];
            v[2] = p.heights[(iz + 1) * SH3_SEA_GRID + ix];
            v[3] = p.heights[(iz + 1) * SH3_SEA_GRID + ix + 1];
            lo = hi = v[0];
            for (j = 1; j < 4; j++) {
                if (v[j] < lo) lo = v[j];
                if (v[j] > hi) hi = v[j];
            }
            rn = g_api->SeaHeight(x, z, 0, &nearest);
            rb = g_api->SeaHeight(x, z, SH3SEA_BILINEAR, &bilinear);
            for (j = 0; j < 4; j++)
                if (fabs(nearest - v[j]) < 0.0005)
                    near4 = 1;
            T(C_SEA_HEIGHT, rn == SH3MOD_OK && rb == SH3MOD_OK && near4 && bilinear >= lo - 0.0005f && bilinear <= hi + 0.0005f,
              "at %.2f %.2f (vertex %d %d): nearest %g (%d), bilinear %g (%d); the vertices around %g %g %g %g", x, z, ix, iz,
              nearest, rn, bilinear, rb, v[0], v[1], v[2], v[3]);
        }
    }
}

static void Sweep(void)
{
    SweepTime();
    SweepUnits();
    SweepContacts();
    SweepCamera();
    SweepOptics();
    SweepTc();
    SweepSituation();
    SweepEventView();
    if (PlayerMode())
        SweepRadio();
}

/* ------------------------------------------------------------------------------------------------ the events */
static void SH3MOD_CALL OnFrame(void *user, const void *payload)
{
    const SH3EvFrame *e = (const SH3EvFrame *)payload;
    (void)user;
    g_justStarted = 0;
    T(C_FRAME, In(e->realDt, 0, 1.0 / 6.0 + 0.001) && In(e->timeCompression, 0, 100000) && Bool(e->paused)
      && Bool(e->windowActive), "real seconds %g, compression %g, paused %d, active %d", e->realDt, e->timeCompression,
      e->paused, e->windowActive);
    if (g_showSeconds > 0)
        g_showSeconds -= e->realDt;
    if (!g_inMission || !Fin(e->realDt))
        return;
    g_sweep += e->realDt;
    g_crewSweep += e->realDt;
    if (g_sweep >= 2.0f) {
        g_sweep = 0.0f;
        g_sceneDue = 1;
        Sweep();
    }
    if (g_crewSweep >= 10.0f && PlayerMode()) {
        g_crewSweep = 0.0f;
        SweepCrew();
        SweepZones();
    }
}

static void SH3MOD_CALL OnSimStep(void *user, const void *payload)
{
    const SH3EvSimStep *e = (const SH3EvSimStep *)payload;
    (void)user;
    T(C_SIM_STEP, In(e->gameDt, 0, 1.0001), "game seconds %g", e->gameDt);
}

static void SH3MOD_CALL OnLogicStep(void *user, const void *payload)
{
    const SH3EvLogicStep *e = (const SH3EvLogicStep *)payload;
    SH3Time t;
    (void)user;
    T(C_LOGIC_STEP, In(e->gameDt, 0, 100000) && Date(e->date) && Hhmm(e->time) && Bool(e->replaying)
      && (!e->replaying || !g_inMission), "game seconds %g, date %d, time %04d, replaying %d (in a mission %d)", e->gameDt,
      e->date, e->time, e->replaying, g_inMission);
    if (e->replaying || !g_inMission)
        return;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    if (g_api->GetTime(&t) == SH3MOD_OK)
        T(C_LOGIC_CLOCK, t.year * 10000 + t.month * 100 + t.day == e->date && t.hour * 100 + t.minute == e->time,
          "the step's %d %04d, GetTime's %04d%02d%02d %02d%02d", e->date, e->time, t.year, t.month, t.day, t.hour, t.minute);
}

static void Panel(const SH3EvRender *e)
{
    int i;
    float y = 120.0f;
    if (g_showSeconds <= 0 || !g_summaryLines)
        return;
    g_api->DrawRect(16.0f, y - 8.0f, (float)e->width * 0.62f, 22.0f * (float)g_summaryLines + 12.0f, 0x000000b4u);
    for (i = 0; i < g_summaryLines; i++, y += 22.0f)
        g_api->DrawString(24.0f, y, g_summary[i], i ? 0xffb0a0ffu : 0xe6e6c8ffu, 7, SH3TA_LEFT);
}

static void SH3MOD_CALL OnRender(void *user, const void *payload)
{
    const SH3EvRender *e = (const SH3EvRender *)payload;
    (void)user;
    T(C_RENDER, e->layer >= SH3RL_3D_WORLD && e->layer <= SH3RL_3D_SKY && e->width > 0 && e->height > 0
      && Bool(e->underwater) && Bool(e->reflection) && (e->layer != SH3RL_3D_SKY || In(e->skyRadius, 0.001, 1e9)),
      "layer %d, %dx%d, underwater %d, reflection %d, sky radius %g", e->layer, e->width, e->height, e->underwater,
      e->reflection, e->skyRadius);
    if (e->layer == SH3RL_3D_OVERLAY && g_inMission && g_sceneDue) {
        g_sceneDue = 0;
        SweepScene();
    }
    if (e->layer == SH3RL_TOP)
        Panel(e);
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    const SH3EvMission *e = (const SH3EvMission *)payload;
    int start = user != 0;
    T(C_MISSION_ORDER, start ? !g_inMission : g_inMission, "%s while %s a mission", start ? "a start" : "an end",
      g_inMission ? "in" : "not in");
    T(C_MISSION_FIELDS, e->gameMode >= SH3GM_SINGLE_MISSION && e->gameMode <= SH3GM_CAREER_SAVE && Bool(e->multiplayer)
      && (start || !g_inMission || e->gameMode == g_mode), "%s: mode %d (the start's %d), multiplayer %d",
      start ? "start" : "end", e->gameMode, g_mode, e->multiplayer);
    MissionReset();
    if (!start) {
        g_inMission = 0;
        g_musicTo = -1;                     /* (the host forgets the last track with the mission) */
        Summary();
        return;
    }
    g_inMission = 1;
    g_justStarted = 1;
    g_mode = e->gameMode;
    g_multiplayer = e->multiplayer;
    if (CareerMode() && SH3MOD_HAS(g_api, GetCareer)) {
        SH3CareerInfo c;
        int i, r, patrols = 1;
        memset(&c, 0, sizeof(c));
        c.size = sizeof(c);
        r = g_api->GetCareer(&c);
        for (i = 1; r == SH3MOD_OK && i < c.patrol && i <= 200; i++) {
            SH3CareerPatrol p;
            memset(&p, 0, sizeof(p));
            p.size = sizeof(p);
            if (g_api->GetCareerPatrol(i, &p) != SH3MOD_OK || p.patrol != i)
                patrols = 0;
        }
        T(C_CAREER, r == SH3MOD_OK && c.captain[0] && Term(c.captain, sizeof(c.captain)) && c.boat[0]
          && Term(c.boat, sizeof(c.boat)) && Term(c.boatClass, sizeof(c.boatClass)) && c.boatType >= 0 && c.boatType <= 3
          && c.rank >= 10 && c.rank <= 13 && Fin(c.renown) && c.patrol >= 1 && Term(c.folder, sizeof(c.folder))
          && c.folder[0] && c.folder[strlen(c.folder) - 1] == '\\' && patrols,
          "GetCareer %d: the earlier patrols resolve %d; captain '%.40s', boat '%.15s', type %d, rank %d, renown %g, "
          "patrol %d, folder '%.80s'", r, patrols, c.captain, c.boat, c.boatType, c.rank, c.renown, c.patrol, c.folder);
        if (r == SH3MOD_OK) {
            unsigned char put[16], got[20];
            sh3u32 n = 0;
            for (i = 0; i < 16; i++)
                put[i] = (unsigned char)g_api->GetRandom(8);
            r = g_api->PutCareerData("selftest", put, sizeof(put));
            memset(got, 0, sizeof(got));
            i = g_api->GetCareerData("selftest", got, sizeof(got), &n);
            T(C_CAREER_DATA, r == SH3MOD_OK && i == SH3MOD_OK && n == sizeof(put) && !memcmp(put, got, sizeof(put)),
              "put %d, get %d, %u byte(s) back of 16, the same %d", r, i, (unsigned)n, !memcmp(put, got, sizeof(put)));
        }
    }
}

static void SH3MOD_CALL OnPatrolStart(void *user, const void *payload)
{
    const SH3EvPatrolStart *e = (const SH3EvPatrolStart *)payload;
    SH3CareerInfo c;
    int r;
    (void)user;
    memset(&c, 0, sizeof(c));
    c.size = sizeof(c);
    r = g_api->GetCareer(&c);
    T(C_PATROL, g_inMission && g_justStarted && g_mode == SH3GM_CAREER && r == SH3MOD_OK && c.patrol == e->patrol
      && Term(e->area, sizeof(e->area)), "patrol start %d (GetCareer %d: patrol %d), in a mission %d, mode %d, right after "
      "its start %d", e->patrol, r, c.patrol, g_inMission, g_mode, g_justStarted);
}

static void SH3MOD_CALL OnPatrolEnd(void *user, const void *payload)
{
    const SH3CareerPatrol *e = (const SH3CareerPatrol *)payload;
    (void)user;
    T(C_PATROL, e->patrol >= 1 && Term(e->area, sizeof(e->area)) && Fin(e->tonnage) && e->tonnage >= 0 && Fin(e->renown)
      && Fin(e->careerRenown) && Bool(e->completed) && Bool(e->finished) && e->crewMedalsMax[0] == 0 && e->promotionsMax == 0,
      "patrol end %d: tonnage %g, renown %g (career %g), completed %d, finished %d, medals max %d, promotions max %d",
      e->patrol, e->tonnage, e->renown, e->careerRenown, e->completed, e->finished, e->crewMedalsMax[0], e->promotionsMax);
    g_patrolEnded = e->patrol;
}

static void SH3MOD_CALL OnCareerSaved(void *user, const void *payload)
{
    const SH3EvCareerSaved *e = (const SH3EvCareerSaved *)payload;
    (void)user;
    if (g_patrolEnded > 0)
        T(C_PATROL, e->patrol == g_patrolEnded + 1, "the career saved for patrol %d after patrol %d's end", e->patrol,
          g_patrolEnded);
    g_patrolEnded = -1;
}

/* ---- saves: a block of save data at each save; at its write, the next number of stream 7 (kept in a file, by the
 * block's id); at its load, the block back and the same number */
typedef struct SaveBlock { char magic[8]; sh3u32 id; sh3u32 sum; } SaveBlock;
static sh3u32 g_saveId;

static sh3u32 Sum(const SaveBlock *b) { return (b->id * 2654435761u) ^ 0x5e1f7e57u; }

static void SH3MOD_CALL OnSave(void *user, const void *payload)
{
    const SH3EvSave *e = (const SH3EvSave *)payload;
    int id = (int)(size_t)user;
    T(C_SAVE_NAMES, e->folder && e->name && e->name[0], "event %d: folder %s, name %s", id, e->folder ? e->folder : "(none)",
      e->name ? e->name : "(none)");
    if (id == SH3EV_SAVE_BEGIN) {
        SaveBlock b;
        T(C_SAVE_ORDER, !g_saveBegun && g_inMission, "a save's begin %s, in a mission %d",
          g_saveBegun ? "after a begin without its end" : "", g_inMission);
        g_saveBegun = 1;
        strncpy(g_saveName, e->name ? e->name : "", sizeof(g_saveName) - 1);
        memcpy(b.magic, "SELFTST", 8);
        g_saveId = g_api->GetRandom(8) | 1u;
        b.id = g_saveId;
        b.sum = Sum(&b);
        T(C_SAVE_DATA, g_api->PutSaveData("selftest", &b, sizeof(b)) == SH3MOD_OK, "PutSaveData refused");
    } else if (id == SH3EV_SAVE_WRITTEN) {
        char path[300];
        FILE *out;
        T(C_SAVE_ORDER, g_saveBegun && e->name && !strcmp(e->name, g_saveName), "a save's end '%s' after the begin of '%s' (%d)",
          e->name ? e->name : "", g_saveName, g_saveBegun);
        g_saveBegun = 0;
        TallyPath(path, "selftest_saves.txt");
        out = fopen(path, "a");
        if (out) {
            fprintf(out, "%08x %08x\n", (unsigned)g_saveId, (unsigned)g_api->GetRandom(7));
            fclose(out);
        }
    } else {                                /* SH3EV_SAVE_LOADED */
        SaveBlock b;
        sh3u32 n = 0;
        int r;
        T(C_SAVE_ORDER, g_inMission && g_justStarted, "a load in a mission %d, right after its start %d", g_inMission,
          g_justStarted);
        memset(&b, 0, sizeof(b));
        r = g_api->GetSaveData("selftest", &b, sizeof(b), &n);
        if (r == SH3MOD_E_NOTFOUND)
            return;                         /* a save made without this mod */
        T(C_SAVE_DATA, r == SH3MOD_OK && n == sizeof(b) && !memcmp(b.magic, "SELFTST", 8) && b.sum == Sum(&b),
          "GetSaveData %d: %u byte(s), magic '%.7s', id %08x, sum %08x (expected %08x)", r, (unsigned)n, b.magic,
          (unsigned)b.id, (unsigned)b.sum, (unsigned)Sum(&b));
        if (r == SH3MOD_OK) {
            char path[300], text[64];
            unsigned id_, next, found = 0, expected = 0;
            FILE *in;
            TallyPath(path, "selftest_saves.txt");
            in = fopen(path, "r");
            while (in && fgets(text, sizeof(text), in))
                if (sscanf(text, "%x %x", &id_, &next) == 2 && id_ == b.id) {
                    found = 1;
                    expected = next;
                }
            if (in)
                fclose(in);
            if (found) {
                unsigned got = (unsigned)g_api->GetRandom(7);
                T(C_SAVE_RANDOM, got == expected, "save %08x: stream 7 gives %08x after the load, %08x after the save",
                  (unsigned)b.id, got, expected);
            }
        }
    }
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    T(C_KEY, e->binding == g_key && e->name && !strcmp(e->name, "summary"), "binding %d (ours %d), name %s", e->binding,
      g_key, e->name ? e->name : "(none)");
    if (e->binding == g_key) {
        Summary();
        g_showSeconds = 15.0f;
    }
}

static void SH3MOD_CALL OnOwnOnly(void *user, const void *payload)
{
    (void)payload;
    Fail(C_OWN_ONLY, "event %d reached this mod, which has no UI control and controls no unit", (int)(size_t)user);
}

static void SH3MOD_CALL OnCommand(void *user, const void *payload)
{
    const SH3EvCommand *e = (const SH3EvCommand *)payload;
    (void)user;
    T(C_COMMAND, e->command != 0 && (!e->name || e->name[0]), "command %d, name %s", e->command, e->name ? e->name : "(none)");
}

static void SH3MOD_CALL OnView(void *user, const void *payload)
{
    const SH3EvViewChanged *e = (const SH3EvViewChanged *)payload;
    (void)user;
    T(C_VIEW_CHANGED, e->camera >= SH3CAM_NONE && e->camera <= SH3CAM_OBSERVATION_PERISCOPE && e->previousCamera >= SH3CAM_NONE
      && e->previousCamera <= SH3CAM_OBSERVATION_PERISCOPE && Bool(e->scene) && Bool(e->previousScene)
      && (e->camera != e->previousCamera || e->scene != e->previousScene) && (g_camera == -2 || e->previousCamera == g_camera),
      "camera %d -> %d (the last change's %d), scene %d -> %d", e->previousCamera, e->camera, g_camera, e->previousScene,
      e->scene);
    g_camera = e->camera;
    if (g_inMission && g_opticsCalls) {
        SH3Optics o;
        memset(&o, 0, sizeof(o));
        o.size = sizeof(o);
        if (g_api->GetOptics(&o) == SH3MOD_OK)
            T(C_VIEW_OPTICS, o.camera == e->camera && o.scene == e->scene, "change to camera %d, scene %d; GetOptics %d, %d",
              e->camera, e->scene, o.camera, o.scene);
    }
}

static void SH3MOD_CALL OnMast(void *user, const void *payload)
{
    const SH3EvMastMoved *e = (const SH3EvMastMoved *)payload;
    (void)user;
    T(C_MAST, e->mast >= SH3MAST_ATTACK_PERISCOPE && e->mast <= SH3MAST_SNORKEL && e->change >= 1 && In(e->raised, 0, 1)
      && Fin(e->head), "mast %d, change %d, raised %g, head %g", e->mast, e->change, e->raised, e->head);
}

static void SH3MOD_CALL OnTc(void *user, const void *payload)
{
    const SH3EvTcChanged *e = (const SH3EvTcChanged *)payload;
    SH3TimeCompression t;
    int r;
    (void)user;
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    r = g_api->GetTimeCompression(&t);
    T(C_TC_CHANGED, In(e->from, 0, 100000) && In(e->to, 0, 100000) && e->from != e->to && e->cause >= SH3TCC_NONE
      && e->cause <= SH3TCC_MAXIMUM && e->site >= SH3TC_OTHER && e->site <= SH3TC_POLICY && (g_tcTo < 0 || e->from == g_tcTo)
      && r == SH3MOD_OK && t.current == e->to && Known(e->unit),
      "%g -> %g (the last change's %g), cause %d, site %d, unit %08x; GetTimeCompression %d: current %g", e->from, e->to,
      g_tcTo, e->cause, e->site, (unsigned)e->unit, r, t.current);
    g_tcTo = e->to;
}

static void SH3MOD_CALL OnMusic(void *user, const void *payload)
{
    const SH3EvMusicChanged *e = (const SH3EvMusicChanged *)payload;
    SH3Situation s;
    int r = SH3MOD_E_STATE;
    (void)user;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_inMission)
        r = g_api->GetSituation(&s);
    T(C_MUSIC, e->from == g_musicTo && e->to >= 0 && e->track >= -1 && Term(e->stateName, sizeof(e->stateName))
      && Term(e->file, sizeof(e->file)) && e->file[0] && (r != SH3MOD_OK || (s.musicState == e->to && s.musicTrack == e->track
      && !strcmp(s.musicFile, e->file))),
      "state %d -> %d (the last track's %d), track %d, '%.60s'; GetSituation %d: state %d, track %d, '%.60s'", e->from, e->to,
      g_musicTo, e->track, e->file, r, s.musicState, s.musicTrack, s.musicFile);
    g_musicTo = e->to;
}

static void SH3MOD_CALL OnCameraEvent(void *user, const void *payload)
{
    const SH3EvCameraEvent *e = (const SH3EvCameraEvent *)payload;
    unsigned long bit = (e->event >= 0 && e->event < 32) ? 1ul << e->event : 0;
    (void)user;
    if (e->kind == SH3CEK_STARTED) {
        SH3EventView v;
        int r;
        memset(&v, 0, sizeof(v));
        v.size = sizeof(v);
        r = g_api->GetEventView(&v);
        T(C_CAMERA_EVENT, e->event >= SH3CE_TORPEDO_LAUNCH_LEFT && e->event <= SH3CE_DEPTH_CHARGES_LAUNCH && Bool(e->directed)
          && Term(e->name, sizeof(e->name)) && r == SH3MOD_OK && v.active && v.event == e->event && !strcmp(v.name, e->name),
          "view %d '%.31s' started; GetEventView %d: active %d, view %d '%.31s'", e->event, e->name, r, v.active, v.event,
          v.name);
        g_viewsStarted |= bit;
    } else
        T(C_CAMERA_EVENT, e->kind == SH3CEK_ENDED && bit && (g_viewsStarted & bit), "kind %d of view %d '%.31s' (started: %d)",
          e->kind, e->event, e->name, (g_viewsStarted & bit) != 0);
    if (e->kind == SH3CEK_ENDED)
        g_viewsStarted &= ~bit;
}

static void SH3MOD_CALL OnRadio(void *user, const void *payload)
{
    const SH3RadioIncoming *e = (const SH3RadioIncoming *)payload;
    SH3RadioState s;
    static SH3RadioLogEntry entry;
    char start[120];
    int r = -100, found = 0;
    (void)user;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    memset(&entry, 0, sizeof(entry));
    entry.size = sizeof(entry);
    start[0] = 0;
    if (e->text)
        strncpy(start, e->text, sizeof(start) - 1);
    start[sizeof(start) - 1] = 0;
    start[strcspn(start, "\r\n")] = 0;
    if (g_api->GetRadioState(&s) == SH3MOD_OK && s.logEntries > 0) {
        r = g_api->GetRadioLog(s.logEntries - 1, &entry);
        found = r == SH3MOD_OK && strstr(entry.text, start) != 0;
    }
    T(C_RADIO_MESSAGE, e->source >= SH3RS_OTHER && e->source <= SH3RS_MOD && e->text && e->from && Bool(e->sound)
      && Bool(e->dropsTimeCompression) && found, "source %d, from %s, text '%.60s'; the log's last entry (%d of %d): '%.60s'",
      e->source, e->from ? e->from : "(none)", start, r, s.logEntries, entry.text);
}

static void SH3MOD_CALL OnRound(void *user, const void *payload)
{
    const SH3EvRoundLaunched *e = (const SH3EvRoundLaunched *)payload;
    SH3RoundInfo i;
    int r;
    (void)user;
    memset(&i, 0, sizeof(i));
    i.size = sizeof(i);
    r = g_api->GetRound(e->round, &i);
    T(C_ROUND, e->kind >= SH3WK_DEPTH_CHARGE_RACK && e->kind <= SH3WK_BOMB && e->round && r == SH3MOD_OK && i.round == e->round
      && i.kind == e->kind && i.owner == e->owner && Known(e->owner) && Fin(e->x) && Fin(e->z) && Fin(e->y) && e->reserved == 0,
      "round %08x kind %d from %08x; GetRound %d: %08x kind %d from %08x", (unsigned)e->round, e->kind, (unsigned)e->owner, r,
      (unsigned)i.round, i.kind, (unsigned)i.owner);
}

static void SH3MOD_CALL OnWeapon(void *user, const void *payload)
{
    const SH3EvWeaponFired *e = (const SH3EvWeaponFired *)payload;
    SH3RoundInfo i;
    int r = SH3MOD_OK;
    (void)user;
    memset(&i, 0, sizeof(i));
    i.size = sizeof(i);
    if (e->round)
        r = g_api->GetRound(e->round, &i);
    T(C_WEAPON, e->kind >= SH3WK_DEPTH_CHARGE_RACK && e->kind <= SH3WK_BOMB && e->count >= 0 && e->left >= -1
      && (!e->round || ((e->kind == SH3WK_TORPEDO || e->kind == SH3WK_BOMB) && r == SH3MOD_OK && i.kind == e->kind))
      && Known(e->owner) && Fin(e->x) && Fin(e->z) && e->reserved2 == 0,
      "kind %d from %08x, count %d, left %d, round %08x (GetRound %d: kind %d)", e->kind, (unsigned)e->owner, e->count,
      e->left, (unsigned)e->round, r, i.kind);
}

static void SH3MOD_CALL OnExplosion(void *user, const void *payload)
{
    const SH3EvExplosion *e = (const SH3EvExplosion *)payload;
    (void)user;
    T(C_EXPLOSION, e->kind >= SH3XK_DEPTH_CHARGE && e->kind <= SH3XK_TORPEDO && In(e->radius, 0, 100000)
      && (e->kind != SH3XK_SHELL || e->radius == 0) && Fin(e->x) && Fin(e->z) && Fin(e->y) && Known(e->owner) && Known(e->hit),
      "kind %d from %08x on %08x, radius %g", e->kind, (unsigned)e->owner, (unsigned)e->hit, e->radius);
}

static int Damage01(float v) { return v == -1.0f || In(v, 0, 1); }

static void SH3MOD_CALL OnTorpedoHit(void *user, const void *payload)
{
    const SH3EvTorpedoHit *e = (const SH3EvTorpedoHit *)payload;
    (void)user;
    T(C_TORPEDO_HIT, e->kind >= SH3TH_DETONATED && e->kind <= SH3TH_UNARMED && e->cause >= SH3TC_CONTACT
      && e->cause <= SH3TC_MAGNETIC && Damage01(e->damageBefore) && Damage01(e->damageAfter)
      && (e->kind != SH3TH_DETONATED || e->damageBefore < 0 || e->damageAfter < 0 || e->damageAfter >= e->damageBefore)
      && (e->cause != SH3TC_MAGNETIC || e->impactCos == 0) && In(e->impactCos, -1, 1) && Fin(e->x) && Fin(e->z),
      "kind %d, cause %d, damage %g -> %g, impact cos %g", e->kind, e->cause, e->damageBefore, e->damageAfter, e->impactCos);
}

static void SH3MOD_CALL OnImpact(void *user, const void *payload)
{
    const SH3EvShellImpact *e = (const SH3EvShellImpact *)payload;
    (void)user;
    T(C_SHELL_IMPACT, (e->kind == SH3IK_WATER || e->kind == SH3IK_HIT) && (e->weapon == SH3XK_SHELL || e->weapon == SH3XK_BOMB)
      && e->reserved == 0 && e->reserved2 == 0 && Damage01(e->damageBefore) && Damage01(e->damageAfter) && Fin(e->x)
      && Fin(e->z) && Fin(e->y) && Known(e->owner), "kind %d, weapon %d, damage %g -> %g, reserved %d %g", e->kind, e->weapon,
      e->damageBefore, e->damageAfter, e->reserved, e->reserved2);
}

static void SH3MOD_CALL OnDamage(void *user, const void *payload)
{
    const SH3EvDamage *e = (const SH3EvDamage *)payload;
    (void)user;
    T(C_DAMAGE, (e->kind == SH3DK_HIT || e->kind == SH3DK_COLLISION || e->kind == SH3DK_PRESSURE) && In(e->hullBefore, 0, 1)
      && In(e->hullAfter, 0, 1) && e->hullAfter >= e->hullBefore && In(e->hitPoints, 0, 1e9),
      "unit %08x, kind %d, hull %g -> %g, hit points %g", (unsigned)e->unit, e->kind, e->hullBefore, e->hullAfter,
      e->hitPoints);
}

static void SH3MOD_CALL OnAiState(void *user, const void *payload)
{
    const SH3EvAIState *e = (const SH3EvAIState *)payload;
    unsigned slot = (e->unit * 2654435761u) >> 22, k;
    sh3i32 last = 0;
    (void)user;
    for (k = 0; k < 1024; k++, slot = (slot + 1) & 1023)
        if (g_ai[slot].unit == e->unit || g_ai[slot].unit == SH3_NO_UNIT)
            break;
    if (k < 1024 && g_ai[slot].unit == e->unit)
        last = g_ai[slot].state;
    T(C_AI_STATE, e->state >= SH3AIST_PATROL && e->state <= SH3AIST_EVADE && e->state != e->previous && e->previous == last
      && e->groupKind >= 0 && e->groupKind <= 5 && Known(e->target),
      "unit %08x: state %d -> %d (its last %d), target %08x, group kind %d", (unsigned)e->unit, e->previous, e->state, last,
      (unsigned)e->target, e->groupKind);
    if (k < 1024) {
        g_ai[slot].unit = e->unit;
        g_ai[slot].state = e->state;
    }
}

static void SH3MOD_CALL OnWeather(void *user, const void *payload)
{
    const SH3EvWeatherChanged *e = (const SH3EvWeatherChanged *)payload;
    (void)user;
    T(C_WEATHER, WeatherOk(&e->previous) && WeatherOk(&e->weather) && Bool(e->received)
      && (!g_haveWeather || !memcmp(&e->previous, &g_weather, sizeof(g_weather))),
      "clouds %d -> %d, precipitation %d -> %d, fog %d -> %d, wind %g from %g -> %g from %g, received %d; the last targets "
      "%d %d %d %g %g", e->previous.clouds, e->weather.clouds, e->previous.precipitation, e->weather.precipitation,
      e->previous.fog, e->weather.fog, e->previous.windSpeed, e->previous.windHeading, e->weather.windSpeed,
      e->weather.windHeading, e->received, g_weather.clouds, g_weather.precipitation, g_weather.fog, g_weather.windSpeed,
      g_weather.windHeading);
    g_weather = e->weather;
    g_haveWeather = 1;
}

static void SH3MOD_CALL OnEnvInit(void *user, const void *payload)
{
    const SH3EvEnvInit *e = (const SH3EvEnvInit *)payload;
    (void)user;
    T(C_ENV_INIT, Bool(e->load) && Date(e->date) && Hhmmss(e->time) && In(e->lat, -90, 90) && In(e->lon, -180, 180)
      && WeatherOk(&e->weather) && Bool(e->provider), "load %d, %d %06d, at %g %g, clouds %d, precipitation %d, fog %d, wind "
      "%g from %g, provider %d", e->load, e->date, e->time, e->lon, e->lat, e->weather.clouds, e->weather.precipitation,
      e->weather.fog, e->weather.windSpeed, e->weather.windHeading, e->provider);
    g_weather = e->weather;
    g_haveWeather = 1;
}

static void SH3MOD_CALL OnGroup(void *user, const void *payload)
{
    const SH3EvGroupArranged *e = (const SH3EvGroupArranged *)payload;
    sh3u32 i;
    int leader = 0, places = 1;
    (void)user;
    for (i = 0; e->members && i < e->count; i++) {
        if (e->members[i].unit == e->leader)
            leader = 1;
        if (!Fin(e->members[i].x) || !Fin(e->members[i].z))
            places = 0;
    }
    T(C_GROUP, e->count >= 1 && e->members && leader && places && e->formation >= 0 && e->formation <= 2 && e->columns >= 0
      && In(e->spacing, 0.001, 1e6), "leader %08x (among the members %d), formation %d, %d column(s), spacing %g, %u member(s)",
      (unsigned)e->leader, leader, e->formation, e->columns, e->spacing, (unsigned)e->count);
}

static void SH3MOD_CALL OnLightning(void *user, const void *payload)
{
    const SH3EvLightning *e = (const SH3EvLightning *)payload;
    (void)user;
    T(C_LIGHTNING, In(e->distance, 0, 100000) && In(e->bearing, 0, 360) && Fin(e->height) && e->effect >= 0 && Bool(e->inView),
      "distance %g, bearing %g, height %g, effect %d, in view %d", e->distance, e->bearing, e->height, e->effect, e->inView);
}

static void SH3MOD_CALL OnAirStrike(void *user, const void *payload)
{
    const SH3EvAirStrike *e = (const SH3EvAirStrike *)payload;
    (void)user;
    T(C_AIRSTRIKE, e->source >= SH3AS_GAME && e->source <= SH3AS_SPAWN && e->planes >= 1 && e->squadron >= 0
      && In(e->distance, 0, 1e8) && Known(e->base) && Known(e->target), "source %d, base %08x, target %08x, squadron %d, %d "
      "plane(s), distance %g", e->source, (unsigned)e->base, (unsigned)e->target, e->squadron, e->planes, e->distance);
}

static void SH3MOD_CALL OnCampaign(void *user, const void *payload)
{
    const SH3EvCampaignAction *e = (const SH3EvCampaignAction *)payload;
    (void)user;
    T(C_CAMPAIGN, e->kind >= SH3CA_SPAWN && e->kind <= SH3CA_ROUTE && e->units >= 0 && e->ticket != 0
      && (e->result != SH3MOD_OK || e->units > 0), "ticket %u, kind %d, result %d, unit %08x, %d unit(s)", (unsigned)e->ticket,
      e->kind, e->result, (unsigned)e->unit, e->units);
}

static void SH3MOD_CALL OnCrewTick(void *user, const void *payload)
{
    const SH3CrewTick *e = (const SH3CrewTick *)payload;
    int i, ok = 1, same = 1;
    char why[120] = "";
    (void)user;
    for (i = 0; i < SH3CC_COUNT; i++) {
        SH3CrewCompartmentInfo k;
        if (!Step(e->level[i]) || !In(e->strength[i], 0, 1))
            ok = 0;
        memset(&k, 0, sizeof(k));
        k.size = sizeof(k);
        if (same && g_api->GetCrewCompartment(i, &k) == SH3MOD_OK && fabs(k.level - e->level[i]) > 0.0001) {
            same = 0;
            sprintf(why, "; category %d: the tick's level %g, GetCrewCompartment's %g", i, e->level[i], k.level);
        }
    }
    T(C_CREW_TICK, Date(e->date) && Hhmm(e->time) && Bool(e->surfaced) && In(e->oxygen, 0, 1) && e->wounded >= 0
      && e->lost >= 0 && ok && same, "%d %04d, surfaced %d, oxygen %g, %d wounded, %d lost, levels and strengths valid %d%s",
      e->date, e->time, e->surfaced, e->oxygen, e->wounded, e->lost, ok, why);
}

static void SH3MOD_CALL OnCasualty(void *user, const void *payload)
{
    const SH3EvCrewCasualty *e = (const SH3EvCrewCasualty *)payload;
    SH3CrewMemberInfo m;
    int r;
    (void)user;
    memset(&m, 0, sizeof(m));
    m.size = sizeof(m);
    r = g_api->GetCrewMember(e->member, &m);
    T(C_CASUALTY, (e->state == 1 || e->state == 2) && e->member >= 0 && e->member < SH3_CREW_RECORDS && e->category >= 0
      && e->category < SH3CC_COUNT && Fin(e->hitPoints) && r == SH3MOD_OK && m.health == e->state,
      "member %d in category %d: state %d, hit points %g; GetCrewMember %d: health %d", e->member, e->category, e->state,
      e->hitPoints, r, m.health);
}

static void SH3MOD_CALL OnRepaired(void *user, const void *payload)
{
    const SH3EvRepaired *e = (const SH3EvRepaired *)payload;
    (void)user;
    T(C_REPAIRED, (e->kind == SH3RK_COMPARTMENT || e->kind == SH3RK_ITEM) && e->category >= 0 && e->category < SH3CC_COUNT
      && (e->kind != SH3RK_ITEM || (e->item >= 0 && e->item < SH3_CREW_ITEMS)), "kind %d, category %d, item %d", e->kind,
      e->category, e->item);
}

static void SH3MOD_CALL OnShutdown(void *user, const void *payload)
{
    char line[320];
    (void)user;
    (void)payload;
    sprintf(line, "the game is closing: the tally is in %.260sselftest_tally.txt", g_folder);
    Line(line);
    Summary();
}

/* ------------------------------------------------------------------------------------------------ the filters */
static int SH3MOD_CALL OnFilter(void *user, const SH3FilterArgs *a)
{
    int id = (int)(size_t)user;
    T(C_F_ARGS, a->size >= sizeof(SH3FilterArgs) && a->filter == id && a->value && a->original && a->current,
      "filter %d (registered %d): value %d, original %d, current %d", a->filter, id, a->value != 0, a->original != 0,
      a->current != 0);
    if (!a->original || (!a->context && id != SH3F_STARS))
        return SH3MOD_DEFAULT;
    switch (id) {
    case SH3F_STARS: {
        float v = *(const float *)a->original;
        const SH3CtxStars *c = (const SH3CtxStars *)a->context;
        T(C_F_STARS, In(v, 0, 4) && (!c || In(c->moonPhase, 0, 1)), "brightness %g, moon phase %g", v, c ? c->moonPhase : 0.0f);
        break;
    }
    case SH3F_GAME_LENS_EFFECT: {
        const SH3LensEffect *v = (const SH3LensEffect *)a->original;
        const SH3CtxLensEffect *c = (const SH3CtxLensEffect *)a->context;
        T(C_F_LENS, v->effect >= SH3LE_NONE && v->effect <= SH3LE_GLARE && In(v->amount, 0, 1) && Bool(c->underwater)
          && c->camera >= SH3CAM_NONE && c->camera <= SH3CAM_OBSERVATION_PERISCOPE, "effect %d, amount %g, camera %d, "
          "underwater %d", v->effect, v->amount, c->camera, c->underwater);
        break;
    }
    case SH3F_SUN_VISIBILITY: {
        const SH3SunVisibility *v = (const SH3SunVisibility *)a->original;
        const SH3CtxSunVisibility *c = (const SH3CtxSunVisibility *)a->context;
        T(C_F_SUN, Bool(v->disc) && In(v->halo, 0, 1) && Fin(c->zoom) && Bool(c->underwater), "disc %d, halo %g, zoom %g",
          v->disc, v->halo, c->zoom);
        break;
    }
    case SH3F_CLOUD_LIGHT: {
        const SH3CloudLight *v = (const SH3CloudLight *)a->original;
        const SH3CtxCloudLight *c = (const SH3CtxCloudLight *)a->context;
        double d = v->direction[0] * v->direction[0] + v->direction[1] * v->direction[1] + v->direction[2] * v->direction[2];
        T(C_F_CLOUD_LIGHT, Fin(v->lightColor[0] + v->lightColor[1] + v->lightColor[2] + v->ambientColor[0]
          + v->ambientColor[1] + v->ambientColor[2] + v->lightScale) && Fin(d) && d > 0 && Bool(c->reflection)
          && c->clouds >= 0 && c->clouds <= 2, "light %g %g %g, ambient %g %g %g, scale %g, direction %g long, clouds %d",
          v->lightColor[0], v->lightColor[1], v->lightColor[2], v->ambientColor[0], v->ambientColor[1], v->ambientColor[2],
          v->lightScale, sqrt(d), c->clouds);
        break;
    }
    case SH3F_PRECIP_RENDER: {
        const SH3PrecipRender *v = (const SH3PrecipRender *)a->original;
        const SH3CtxPrecipRender *c = (const SH3CtxPrecipRender *)a->context;
        T(C_F_PRECIP, Bool(v->draw) && In(v->lengthFactor, 0, 1000) && v->kind >= SH3PK_RAIN && v->kind <= SH3PK_OFF
          && In(c->intensity, 0, 1) && c->drops >= 0 && In(c->windSpeed, 0, 200), "draw %d, length %g, kind %d, intensity %g, "
          "%d drop(s), wind %g", v->draw, v->lengthFactor, v->kind, c->intensity, c->drops, c->windSpeed);
        break;
    }
    case SH3F_REPORT_TEXT: {
        const char *v = (const char *)a->original;
        const SH3CtxReport *c = (const SH3CtxReport *)a->context;
        size_t n = strlen(v);
        T(C_F_REPORT, c->kind >= SH3RK_WEATHER && c->kind <= SH3RK_CONTACT && c->maxLength > 0 && c->maxLength <= 4096
          && n <= (size_t)c->maxLength, "kind %d, %u character(s) of at most %d", c->kind, (unsigned)n, c->maxLength);
        break;
    }
    case SH3F_AMBIENT_VOLUME: {
        float v = *(const float *)a->original;
        const SH3CtxAmbientVolume *c = (const SH3CtxAmbientVolume *)a->context;
        T(C_F_AMBIENT, In(v, 0, 10000) && c->sound >= SH3AMB_SEA && c->sound <= SH3AMB_WIND && c->place >= SH3AMB_SEA
          && c->place <= SH3AMB_HYDROPHONE && Bool(c->interior) && Fin(c->cameraHeight) && Fin(c->depth),
          "level %g, sound %d, place %d, interior %d", v, c->sound, c->place, c->interior);
        break;
    }
    case SH3F_CLOUD_TEXTURE: {
        const char *v = (const char *)a->original;
        const SH3CtxCloudTexture *c = (const SH3CtxCloudTexture *)a->context;
        T(C_F_CLOUD_TEXTURE, Term(v, 128) && v[0] && c->weather >= 0 && c->weather <= 3 && c->gameName,
          "file '%.100s', weather %d", Term(v, 128) ? v : "(not terminated)", c->weather);
        break;
    }
    case SH3F_SONAR_PING: {
        const SH3SonarPing *v = (const SH3SonarPing *)a->original;
        const SH3CtxSonarPing *c = (const SH3CtxSonarPing *)a->context;
        T(C_F_SONAR, In(v->volume, 0, 103) && In(v->interval, 0.1, 1e6) && Bool(v->play) && c->place >= 1 && c->place <= 4
          && In(c->distance, 0, 1e7) && In(c->range, 0, 1e7) && Known(c->observer), "volume %g, interval %g, play %d, from "
          "%08x at %g of %g m, place %d", v->volume, v->interval, v->play, (unsigned)c->observer, c->distance, c->range,
          c->place);
        break;
    }
    case SH3F_CAMERA: {
        const SH3CameraParams *v = (const SH3CameraParams *)a->original;
        const SH3CtxCamera *c = (const SH3CtxCamera *)a->context;
        T(C_F_CAMERA, In(v->fov, 1, 179) && In(v->nearDistance, 0, 1e7) && In(v->farDistance, 0, 1e9)
          && v->farDistance > v->nearDistance && c->environment >= 1 && c->environment <= 3 && Bool(c->freeMode)
          && Term(c->name, sizeof(c->name)), "'%.40s' (environment %d): field of view %g, near %g, far %g",
          Term(c->name, sizeof(c->name)) ? c->name : "", c->environment, v->fov, v->nearDistance, v->farDistance);
        break;
    }
    case SH3F_LIGHTNING_STRIKE: {
        const SH3LightningStrike *v = (const SH3LightningStrike *)a->original;
        const SH3CtxLightningStrike *c = (const SH3CtxLightningStrike *)a->context;
        T(C_F_LIGHTNING, In(v->distance, 0, 100000) && In(v->bearing, 0, 360) && Fin(v->height) && Bool(v->strike)
          && v->effect >= 0 && v->effect < c->effectCount && Bool(c->inView) && Bool(c->debugKey),
          "distance %g, bearing %g, height %g, effect %d of %d, strike %d", v->distance, v->bearing, v->height, v->effect,
          c->effectCount, v->strike);
        break;
    }
    default:
        break;
    }
    return SH3MOD_DEFAULT;                  /* nothing changes */
}

/* ------------------------------------------------------------------------------------------------ init */
SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    static const sh3i32 filters[] = { SH3F_STARS, SH3F_GAME_LENS_EFFECT, SH3F_SUN_VISIBILITY, SH3F_CLOUD_LIGHT,
                                      SH3F_PRECIP_RENDER, SH3F_REPORT_TEXT, SH3F_AMBIENT_VOLUME, SH3F_CLOUD_TEXTURE,
                                      SH3F_SONAR_PING, SH3F_CAMERA, SH3F_LIGHTNING_STRIKE };
    static const struct { sh3i32 id; SH3EventFn fn; } events[] = {
        { SH3EV_FRAME, OnFrame }, { SH3EV_SIM_STEP, OnSimStep }, { SH3EV_LOGIC_STEP, OnLogicStep },
        { SH3EV_RENDER, OnRender }, { SH3EV_COMMAND, OnCommand }, { SH3EV_KEY, OnKey }, { SH3EV_VIEW_CHANGED, OnView },
        { SH3EV_MAST_MOVED, OnMast }, { SH3EV_TC_CHANGED, OnTc }, { SH3EV_MUSIC_CHANGED, OnMusic },
        { SH3EV_CAMERA_EVENT, OnCameraEvent }, { SH3EV_RADIO_MESSAGE, OnRadio }, { SH3EV_ROUND_LAUNCHED, OnRound },
        { SH3EV_WEAPON_FIRED, OnWeapon }, { SH3EV_EXPLOSION, OnExplosion }, { SH3EV_TORPEDO_HIT, OnTorpedoHit },
        { SH3EV_SHELL_IMPACT, OnImpact }, { SH3EV_DAMAGE, OnDamage }, { SH3EV_AI_STATE, OnAiState },
        { SH3EV_WEATHER_CHANGED, OnWeather }, { SH3EV_ENV_INIT, OnEnvInit }, { SH3EV_GROUP_ARRANGED, OnGroup },
        { SH3EV_LIGHTNING, OnLightning }, { SH3EV_AIRSTRIKE, OnAirStrike }, { SH3EV_CAMPAIGN_ACTION, OnCampaign },
        { SH3EV_CREW_TICK, OnCrewTick }, { SH3EV_CREW_CASUALTY, OnCasualty }, { SH3EV_REPAIRED, OnRepaired },
        { SH3EV_PATROL_START, OnPatrolStart }, { SH3EV_PATROL_END, OnPatrolEnd }, { SH3EV_CAREER_SAVED, OnCareerSaved },
        { SH3EV_SHUTDOWN, OnShutdown } };
    size_t i;
    g_api = api;
    info->name = "Self-test";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;                        /* presentation: it only reads and checks */
    if (!SH3MOD_HAS(api, GetEventView))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: the checks need API 0.12 */
    if (api->GetModFolder(g_folder, sizeof(g_folder)) != SH3MOD_OK)
        g_folder[0] = 0;
    if (g_folder[0])
        _mkdir(g_folder);                   /* (the tally lives in the mod's folder) */
    TallyRead();
    for (i = 0; i < sizeof(events) / sizeof(events[0]); i++)
        api->OnEvent(events[i].id, events[i].fn, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_SAVE_BEGIN, OnSave, (void *)(size_t)SH3EV_SAVE_BEGIN);
    api->OnEvent(SH3EV_SAVE_WRITTEN, OnSave, (void *)(size_t)SH3EV_SAVE_WRITTEN);
    api->OnEvent(SH3EV_SAVE_LOADED, OnSave, (void *)(size_t)SH3EV_SAVE_LOADED);
    api->OnEvent(SH3EV_UI, OnOwnOnly, (void *)(size_t)SH3EV_UI);
    api->OnEvent(SH3EV_UNIT_CONTROL_ENDED, OnOwnOnly, (void *)(size_t)SH3EV_UNIT_CONTROL_ENDED);
    for (i = 0; i < sizeof(filters) / sizeof(filters[0]); i++)
        api->OnFilter(filters[i], OnFilter, (void *)(size_t)filters[i]);
    g_key = api->BindKey("summary", "Ctrl+Shift+T");
    return SH3MOD_OK;
}

