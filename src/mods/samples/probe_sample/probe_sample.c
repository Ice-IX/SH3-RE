/* probe_sample.c -- the step 5A calls (API 0.4) of the Silent Hunter III mod API, read and logged.  It changes
 * nothing in the game:
 *
 *   at a career patrol's start  the career (GetCareer) and a count kept in the career data (GetCareerData /
 *                               PutCareerData): the career's mission starts this mod has seen (a new patrol or a
 *                               loaded save), one more each time
 *   at every mission start      the first numbers of its random stream 1 (GetRandom)
 *   each round launched         a torpedo, depth charge, bomb or hedgehog bomb (SH3EV_ROUND_LAUNCHED): its handle,
 *                               kind, owner and position, checked with GetRound, numbered in its round data
 *                               (SetRoundData / GetRoundData)
 *   Ctrl+Shift+5                the nearest AI ship within 8 km that has an AI commander (it is in the 3D scene):
 *                               what its AI holds (GetAIState) and its contacts (GetAIContact, the first eight)
 *
 * It is a presentation mod (no SH3MOD_AFFECTS_SIM): it only reads.  Its random numbers come from its own stream,
 * which the host seeds without touching the game's, so a state dump with it is bit-identical to one without it.
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> probe_sample.c /Feprobe_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyProbe;
static int g_rounds;                        /* rounds seen this mission */

static void Line(const char *text) { g_api->Log(text); }

static const char *KindName(int kind)
{
    switch (kind) {
    case SH3AIK_SUBMARINE: return "submarine";
    case SH3AIK_ESCORT: return "escort";
    case SH3AIK_MERCHANT: return "merchant";
    case SH3AIK_WARSHIP: return "warship";
    case SH3AIK_AIRCRAFT: return "aircraft";
    case SH3AIK_LAND: return "land unit";
    default: return "other";
    }
}

static void Career(void)
{
    SH3CareerInfo c;
    char line[600];
    unsigned char b[4];
    sh3u32 n = 0, seen = 0;
    int r;
    memset(&c, 0, sizeof(c));
    c.size = sizeof(c);
    r = g_api->GetCareer(&c);
    if (r != SH3MOD_OK) {
        sprintf(line, "career: %d", r);
        Line(line);
        return;
    }
    sprintf(line, "career: captain '%s', %s (%s, number %d, type %d), flotilla %d '%s', base %d '%s', rank %d, "
            "renown %.0f, patrol %d", c.captain, c.boat, c.boatClass, c.boatNumber, c.boatType, c.flotilla,
            c.flotillaName, c.base, c.baseName, c.rank, c.renown, c.patrol);
    Line(line);
    sprintf(line, "career folder: %s", c.folder);
    Line(line);
    if (g_api->GetCareerData("patrols", b, sizeof(b), &n) == SH3MOD_OK && n == 4)
        seen = b[0] | (b[1] << 8) | (b[2] << 16) | ((sh3u32)b[3] << 24);
    sprintf(line, "career data: %u earlier mission start(s) in this career", (unsigned)seen);
    Line(line);
    seen++;
    b[0] = (unsigned char)seen; b[1] = (unsigned char)(seen >> 8);
    b[2] = (unsigned char)(seen >> 16); b[3] = (unsigned char)(seen >> 24);
    r = g_api->PutCareerData("patrols", b, 4);
    if (r != SH3MOD_OK) {
        sprintf(line, "career data: put %d", r);
        Line(line);
    }
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    const SH3EvMission *e = (const SH3EvMission *)payload;
    char line[120];
    if (!user) {
        sprintf(line, "mission end: %d round(s) launched", g_rounds);
        Line(line);
        return;
    }
    g_rounds = 0;
    {
        unsigned a = (unsigned)g_api->GetRandom(1), b = (unsigned)g_api->GetRandom(1), c = (unsigned)g_api->GetRandom(1);
        sprintf(line, "mission start (mode %d): random stream 1: %08x %08x %08x", e->gameMode, a, b, c);
        Line(line);
    }
    if (e->gameMode == SH3GM_CAREER || e->gameMode == SH3GM_CAREER_SAVE)
        Career();
}

/* after a load: the stream goes on from the save */
static void SH3MOD_CALL OnLoaded(void *user, const void *payload)
{
    char line[80];
    (void)user;
    (void)payload;
    sprintf(line, "save loaded: random stream 1 goes on: %08x", (unsigned)g_api->GetRandom(1));
    Line(line);
}

static void SH3MOD_CALL OnRound(void *user, const void *payload)
{
    const SH3EvRoundLaunched *e = (const SH3EvRoundLaunched *)payload;
    SH3RoundInfo ri;
    char line[200], tag[16];
    sh3u32 n = 0;
    int r;
    (void)user;
    g_rounds++;
    sprintf(tag, "#%d", g_rounds);
    g_api->SetRoundData(e->round, "probe", tag, (sh3u32)strlen(tag));
    memset(&ri, 0, sizeof(ri));
    ri.size = sizeof(ri);
    r = g_api->GetRound(e->round, &ri);
    memset(tag, 0, sizeof(tag));
    g_api->GetRoundData(e->round, "probe", tag, sizeof(tag) - 1, &n);
    sprintf(line, "round %u (%s): kind %d from %08x at %.0f %.0f, depth %.1f; GetRound %d: kind %d, owner %08x",
            (unsigned)e->round, tag, e->kind, (unsigned)e->owner, e->x, e->z, e->y, r, ri.kind, (unsigned)ri.owner);
    Line(line);
}

static void Probe(void)
{
    SH3UnitInfo me, u;
    SH3AIState s;
    SH3AIContact c;
    SH3Unit h, best = SH3_NO_UNIT;
    double bestDist = 8000.0;
    char line[300];
    int i;
    me.size = u.size = sizeof(SH3UnitInfo);
    if (g_api->GetUnit(g_api->GetPlayerUnit(), &me) != SH3MOD_OK)
        return;
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT; h = g_api->UnitNext(h)) {
        double dx, dz, d;
        if (h == me.unit || g_api->GetUnit(h, &u) != SH3MOD_OK || (u.flags & (SH3UF_SUNK | SH3UF_HUMAN))
            || !(u.flags & SH3UF_SPAWNED) || u.type < 0 || u.type >= 200)
            continue;
        dx = u.x - me.x;
        dz = u.z - me.z;
        d = sqrt(dx * dx + dz * dz);
        if (d < bestDist && g_api->GetAIState(h, &s) == SH3MOD_OK) {
            bestDist = d;
            best = h;
        }
    }
    if (best == SH3_NO_UNIT) {
        Line("probe: no AI ship within 8 km");
        return;
    }
    g_api->GetAIState(best, &s);
    sprintf(line, "probe %08x at %.0f m: %s, skill %.1f, %d contact(s), hostile %.0f s, %d attacker(s), target %08x",
            (unsigned)best, bestDist, KindName(s.kind), s.skill, s.contacts, s.hostileTime, s.attackers,
            (unsigned)s.target);
    Line(line);
    sprintf(line, "  order %d (%d queued), group kind %d%s, %.0f s left, damage %.2f, flooding %.2f, evading %d, "
            "%d gun(s), %d depth charge(s), %d hedgehog salvo(s)", s.order, s.orders, s.groupKind,
            s.groupLeader ? " (leader)" : "", s.groupTime, s.damage, s.flooding, s.evading, s.guns, s.depthCharges,
            s.hedgehogSalvos);
    Line(line);
    for (i = 0; i < 8; i++) {
        memset(&c, 0, sizeof(c));
        c.size = sizeof(c);
        if (g_api->GetAIContact(best, i, &c) != SH3MOD_OK)
            break;
        sprintf(line, "  contact %d: %08x%s, flags %02x, level %d, unseen %.0f s, rates %.2f %.2f %.2f %.2f, "
                "at %.0f m, %.1f m/s", i, (unsigned)c.target, c.target == me.unit ? " (us)" : "", (unsigned)c.flags,
                c.level, c.unseenTime, c.rate[0], c.rate[1], c.rate[2], c.rate[3], c.range, c.speed);
        Line(line);
    }
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    (void)user;
    if (e->binding == g_keyProbe)
        Probe();
}

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    g_api = api;
    info->name = "Probe sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = 0;                        /* presentation: it only reads */
    if (!SH3MOD_HAS(api, GetAIState))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5A */
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_SAVE_LOADED, OnLoaded, 0);
    api->OnEvent(SH3EV_ROUND_LAUNCHED, OnRound, 0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyProbe = api->BindKey("probe", "Ctrl+Shift+5");
    return SH3MOD_OK;
}
