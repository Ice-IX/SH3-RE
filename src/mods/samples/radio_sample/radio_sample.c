/* radio_sample.c -- the step 5H calls (API 0.11) of the Silent Hunter III mod API: the radio and time compression.
 *
 *   the BdU's traffic            SH3F_RADIO_MESSAGE: the campaign's messages and the BdU's replies to the player's
 *                                reports get the settings' Prefix and a space before their text (once).
 *   far contacts                 SH3OV_TC_POLICY's Cause: a new contact's cause (RADIO_REPORT, ENEMY_DETECTED,
 *                                AIR_ENEMY_DETECTED) for a unit farther than FarContactKm from the boat is lifted,
 *                                so time compression goes on; nearer ones, and every other cause, are the game's.
 *   the events                   SH3EV_RADIO_MESSAGE counts the messages received; SH3EV_TC_CHANGED logs each drop
 *                                of the compression with its cause.
 *   Ctrl+Shift+K                 logs GetRadioState, the radio log's last entry (GetRadioLog) and
 *                                GetTimeCompression.
 *
 * It is a simulation mod (SH3MOD_AFFECTS_SIM): SH3OV_TC_POLICY is a simulation role.  It decides from the game's
 * values only.
 *
 * Chosen in radio_sample\settings.ini ([Radio] Prefix=Decoded: ; [TimeCompression] FarContactKm=20).
 *
 * Build: cl /nologo /LD /O2 /W4 /I<path to ModApi> radio_sample.c /Feradio_sample.sh3mod.dll /link /NOIMPLIB /NOEXP
 */
#define _CRT_SECURE_NO_WARNINGS     /* (the plain C library calls, as on every compiler) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sh3mod.h"

static const SH3ModApi *g_api;
static sh3i32 g_keyLog;
static char g_prefix[64];                   /* settings */
static float g_farMetres;
static unsigned g_rewritten, g_received, g_lifted, g_drops;     /* this mission */

static const char *CauseName(int cause)
{
    static const char *const names[] = { "time stop", "real time", "sound effects", "particles", "3D render",
                                         "land", "critical damage", "crew efficiency", "hunted", "attacking",
                                         "radio report", "enemy detected", "aircraft detected", "character",
                                         "maximum" };
    return cause >= 0 && cause < 15 ? names[cause] : "none seen";
}

/* SH3F_RADIO_MESSAGE (chain, char[4096]): the BdU's traffic gets the prefix */
static int SH3MOD_CALL RadioText(void *user, const SH3FilterArgs *a)
{
    const SH3CtxRadioMessage *c = (const SH3CtxRadioMessage *)a->context;
    char *text = (char *)a->value, copy[4096];
    size_t n = strlen(g_prefix), max;
    (void)user;
    if (!c || c->size < sizeof(*c) || !n)
        return SH3MOD_DEFAULT;
    if (c->source != SH3RS_CAMPAIGN && c->source != SH3RS_CONTACT_REPLY && c->source != SH3RS_PATROL_REPLY)
        return SH3MOD_DEFAULT;
    if (!strncmp(text, g_prefix, n))
        return SH3MOD_DEFAULT;              /* (already there: another mod's or a repeat) */
    max = c->maxLength > 0 && c->maxLength < (sh3i32)sizeof(copy) ? (size_t)c->maxLength : sizeof(copy) - 1;
    strncpy(copy, text, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = 0;
    _snprintf(text, max, "%s %s", g_prefix, copy);
    text[max] = 0;
    g_rewritten++;
    return SH3MOD_OK;
}

/* SH3OV_TC_POLICY Cause: a far contact does not stop time compression */
static int SH3MOD_CALL Cause(void *user, const SH3CtxTcCause *c, float *limit)
{
    SH3UnitInfo u, me;
    double dx, dz;
    char line[160];
    (void)user;
    if (c->cause != SH3TCC_RADIO_REPORT && c->cause != SH3TCC_ENEMY_DETECTED && c->cause != SH3TCC_AIR_ENEMY_DETECTED)
        return SH3MOD_DEFAULT;
    if (c->unit == SH3_NO_UNIT)
        return SH3MOD_DEFAULT;
    memset(&u, 0, sizeof(u));
    u.size = sizeof(u);
    memset(&me, 0, sizeof(me));
    me.size = sizeof(me);
    if (g_api->GetUnit(c->unit, &u) != SH3MOD_OK || g_api->GetUnit(g_api->GetPlayerUnit(), &me) != SH3MOD_OK)
        return SH3MOD_DEFAULT;
    dx = u.x - me.x;
    dz = u.z - me.z;
    if (sqrt(dx * dx + dz * dz) <= g_farMetres)
        return SH3MOD_DEFAULT;
    g_lifted++;
    sprintf(line, "far contact: '%s' at %.1f km, %s lifted", u.name, sqrt(dx * dx + dz * dz) / 1000.0,
            CauseName(c->cause));
    g_api->Log(line);
    *limit = c->maximum;
    return SH3MOD_OK;
}

static void SH3MOD_CALL OnMessage(void *user, const void *payload)
{
    (void)user;
    (void)payload;
    g_received++;
}

static void SH3MOD_CALL OnTcChanged(void *user, const void *payload)
{
    const SH3EvTcChanged *e = (const SH3EvTcChanged *)payload;
    char line[128];
    (void)user;
    if (e->to >= e->from)
        return;
    g_drops++;
    sprintf(line, "time compression %g -> %g: %s", e->from, e->to, CauseName(e->cause));
    g_api->Log(line);
}

static void LogRadio(void)
{
    SH3RadioState s;
    SH3RadioLogEntry *e;
    SH3TimeCompression t;
    char line[256];
    memset(&s, 0, sizeof(s));
    s.size = sizeof(s);
    if (g_api->GetRadioState(&s) == SH3MOD_OK) {
        sprintf(line, "radio: %s; contact reports %d (%d answered), patrol reports %d (%d answered), %d log entries",
                s.canReceive ? "receiving" : "nothing heard", (int)s.contactReports, (int)s.contactReportsAnswered,
                (int)s.patrolReports, (int)s.patrolReportsAnswered, (int)s.logEntries);
        g_api->Log(line);
        e = (SH3RadioLogEntry *)calloc(1, sizeof(*e));
        if (e && s.logEntries > 0) {
            e->size = sizeof(*e);
            if (g_api->GetRadioLog(s.logEntries - 1, e) == SH3MOD_OK) {
                sprintf(line, "radio log's last: %.60s: %.120s", e->title, e->text);
                g_api->Log(line);
            }
        }
        free(e);
    }
    memset(&t, 0, sizeof(t));
    t.size = sizeof(t);
    if (g_api->GetTimeCompression(&t) == SH3MOD_OK) {
        sprintf(line, "time compression: %g asked, %g last frame, limit %g (maximum %g)", t.compression, t.current,
                t.limit, t.maximum);
        g_api->Log(line);
    }
    sprintf(line, "this mission: %u message(s) received, %u rewritten, %u far contact(s) lifted, %u drop(s)",
            g_received, g_rewritten, g_lifted, g_drops);
    g_api->Log(line);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    (void)user;
    if (((const SH3EvKey *)payload)->binding == g_keyLog)
        LogRadio();
}

static void SH3MOD_CALL OnMission(void *user, const void *payload)
{
    char line[160];
    (void)payload;
    if (!user) {
        sprintf(line, "mission end: %u message(s), %u rewritten, %u far contact(s) lifted, %u drop(s)", g_received,
                g_rewritten, g_lifted, g_drops);
        g_api->Log(line);
    }
    g_rewritten = g_received = g_lifted = g_drops = 0;
}

static SH3TcPolicyProvider g_policy = { sizeof(SH3TcPolicyProvider), 0, 0, Cause, 0, 0 };

SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char line[160], v[32];
    sh3i32 claim;
    g_api = api;
    info->name = "Radio sample";
    info->author = "SH3 mod API samples";
    info->version = 1;
    info->apiVersion = SH3MOD_API_VERSION;
    info->flags = SH3MOD_AFFECTS_SIM;
    if (!SH3MOD_HAS(api, GetTimeCompression))
        return SH3MOD_E_UNSUPPORTED;        /* an older game build: no step 5H */
    api->ReadConfig("radio_sample/settings.ini", "Radio", "Prefix", "Decoded:", g_prefix, sizeof(g_prefix));
    api->ReadConfig("radio_sample/settings.ini", "TimeCompression", "FarContactKm", "20", v, sizeof(v));
    g_farMetres = (float)atof(v) * 1000.0f;
    if (g_farMetres < 1000.0f)
        g_farMetres = 1000.0f;
    claim = api->ClaimOverride(SH3OV_TC_POLICY, 0, &g_policy, sizeof(g_policy));
    sprintf(line, "settings: prefix '%s'; contacts beyond %.0f km keep time compression (%s)", g_prefix,
            g_farMetres / 1000.0f, claim > 0 ? "the policy claimed" : "the policy is another mod's");
    api->Log(line);
    api->OnFilter(SH3F_RADIO_MESSAGE, RadioText, 0);
    api->OnEvent(SH3EV_RADIO_MESSAGE, OnMessage, 0);
    api->OnEvent(SH3EV_TC_CHANGED, OnTcChanged, 0);
    api->OnEvent(SH3EV_MISSION_START, OnMission, (void *)1);
    api->OnEvent(SH3EV_MISSION_END, OnMission, (void *)0);
    api->OnEvent(SH3EV_KEY, OnKey, 0);
    g_keyLog = api->BindKey("log", "Ctrl+Shift+K");
    return SH3MOD_OK;
}
