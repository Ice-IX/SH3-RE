/* testmod.c -- the sample mods of the ModApi host test (run_tests.py).  One source, several DLLs, chosen by defines:
 *   TM_ID          the mod's display name (string)
 *   TM_API         the apiVersion it declares (default SH3MOD_API_VERSION)
 *   TM_NO_INIT     no SH3Mod_Init export (the host must refuse the DLL)
 *   TM_FAIL_INIT   SH3Mod_Init returns an error
 *   TM_CRASH       the frame handler writes to address 0 (the crash note test)
 *   TM_SIM         the mod declares SH3MOD_AFFECTS_SIM (zeta: recorded in the saves' mods files)
 * Every loaded mod listens to SH3EV_FRAME and SH3EV_SHUTDOWN and logs one line for each, so the test can check the
 * order of the calls in SH3Mods.log.  WP4: "good" runs every action (at mission start, and the drawing calls in the
 * 2D_HUD layer); "zeta" (loaded first) binds Ctrl+F9 before good asks for it, and sets a game option good overrides.
 * WP5: both put save data at SH3EV_SAVE_BEGIN and log what SH3EV_SAVE_LOADED gives back.
 * WP6: zeta (simulation) takes filters, overrides and tunables; good (presentation) is refused the simulation ones;
 * "clash" (simulation) declares a conflict with zeta: it registers in SH3Mod_Init (refused where zeta was first,
 * accepted elsewhere), then the host refuses it and must drop everything it got.  The exported Test_*
 * functions let the test call the API from outside a callback and from another thread.
 * Step 3: zeta is the weather provider (SH3OV_WEATHER); its Update calls SetWeather; good is refused SetWeather; both
 * log SH3EV_ENV_INIT.
 * Step 7: zeta controls two AI units (hold, weapons hold, an order, the group's leader) and keeps unit data; good is
 * refused the controls, reads them, the details and the group, spawns a prop; zeta registers a UI control first, so
 * good is refused it and registers its own; all three new events are logged.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "sh3mod.h"

#ifndef TM_API
#define TM_API SH3MOD_API_VERSION
#endif

static const SH3ModApi *g_api;
static int g_skyState = 1;      /* 5C C4: QuerySkyVisibility outside SH3EV_RENDER (zeta) */
static int g_frames;
static int IsGoodId(void) { return strcmp(TM_ID, "good") == 0; }

static void SH3MOD_CALL OnFrame(void *user, const void *payload)
{
    const SH3EvFrame *ev = (const SH3EvFrame *)payload;
    char line[96];
    (void)user;
#ifdef TM_CRASH
    *(volatile int *)0 = 1;                 /* WP7: the crash note names this mod */
#endif
    g_frames++;
    sprintf(line, "frame %d dt %.3f", g_frames, ev->size >= sizeof(SH3EvFrame) ? ev->realDt : -1.0f);
    g_api->Log(line);
}

/* WP6: the filter callbacks (user = what the callback does) */
static int SH3MOD_CALL Filter(void *user, const SH3FilterArgs *a)
{
    switch ((int)(sh3iptr)user) {
    case 1: *(float *)a->value = 0.5f; return SH3MOD_OK;          /* a factor */
    case 2: *(float *)a->value = -1.0f; return SH3MOD_OK;         /* an invalid factor: ignored (logged) */
    case 3: *(float *)a->value = 80.0f; return SH3MOD_OK;         /* proposals (MIN) */
    case 4: *(float *)a->value = 100.0f; return SH3MOD_OK;
    case 5: *(float *)a->value = 0.25f; return SH3MOD_OK;         /* REPLACE */
    case 6: strcat((char *)a->value, IsGoodId() ? " G" : " Z"); return SH3MOD_OK;   /* CHAIN: the report text */
    case 7: *(float *)a->value = 60.0f; return SH3MOD_OK;
    case 8: *(float *)a->value = 1.0f; return SH3MOD_OK;          /* a pass-through factor (step 2 WP1) */
    case 10: {                                                      /* step 3: the rain's look (good) */
        SH3PrecipRender *r = (SH3PrecipRender *)a->value;
        r->headColor = 0x0000ffffu;
        r->lengthFactor *= 2.0f;
        return SH3MOD_OK; }
    case 11: {                                                      /* 5D D1: the player's hydrophone deaf (zeta) */
        const SH3CtxSensorAvailable *c = (const SH3CtxSensorAvailable *)a->context;
        if (!c->player || c->kind != SH3SK_HYDROPHONE)
            return SH3MOD_DEFAULT;
        *(sh3i32 *)a->value = 0;
        return SH3MOD_OK; }
    case 12: {                                                      /* 5D D1: contact reports (zeta; test_host checks) */
        const SH3CtxContactReport *c = (const SH3CtxContactReport *)a->context;
        SH3ContactReport *r = (SH3ContactReport *)a->value;
        volatile float zero = 0.0f;
        char line[96];
        r->bearing += 365.0f;
        r->range = c->site == SH3CR_TDC ? -1.0f : r->range * 2.0f;
        r->angleOnBow = zero / zero;
        r->speed += 1.0f;
        sprintf(line, "contact report site %d fields %u target %08x flags %u", c->site, c->fields, c->target, c->sensorFlags);
        g_api->Log(line);
        return SH3MOD_OK; }
    case 13: ((SH3TorpedoPistol *)a->value)->armDistance += 50.0f; return SH3MOD_OK;   /* 5D D2 (zeta) */
    case 14: *(float *)a->value *= 0.5f; return SH3MOD_OK;
    case 15: *(float *)a->value *= 2.0f; return SH3MOD_OK;               /* 5D D3 (zeta) */
    case 16: *(sh3i32 *)a->value += 2; return SH3MOD_OK;
    case 17: {                                                      /* 5E E2 (zeta): a knot more, no station orders */
        SH3AIOrderEntry *o = (SH3AIOrderEntry *)a->value;
        if (o->kind == SH3AO_STATION)
            o->kind = 0;
        else
            o->speed += 1.0f;
        return SH3MOD_OK; }
    case 18: *(float *)a->value = 10.0f; return SH3MOD_OK;
    case 19:                                                        /* 5E E3 (zeta): hits do half */
        if (((const SH3CtxDamage *)a->context)->kind != SH3DK_HIT)
            return SH3MOD_DEFAULT;
        *(float *)a->value = 0.5f;
        return SH3MOD_OK;
    case 20:                                                        /* groundings three times the force */
        if (((const SH3CtxCollision *)a->context)->kind != SH3CK_GROUND)
            return SH3MOD_DEFAULT;
        *(float *)a->value = 3.0f;
        return SH3MOD_OK;
    }
    return SH3MOD_DEFAULT;
}
static const int g_weatherCallbacks[4] = { 1, 2, 3, 4 };   /* a role's callbacks struct (the test checks the size) */
static const SH3UnitAIProvider g_aiProvider = { sizeof(SH3UnitAIProvider), 0, 0, 0, 0, 0 };   /* (5E E1: no callbacks) */
static sh3i32 g_aiClaim;

/* step 3: zeta's weather provider (user 7).  Init sets the start weather; the first Update sets the target wind and
 * asks SetWeather for a fog; the later Updates change nothing */
static int g_weatherUpdates;
static int SH3MOD_CALL WeatherInit(void *user, const SH3WeatherCtx *ctx, SH3WeatherState *s)
{
    char line[128];
    sprintf(line, "w init user %d load %d game %d %d %d wind %.0f date %d", (int)(sh3iptr)user, ctx->load,
            ctx->game.clouds, ctx->game.precipitation, ctx->game.fog, ctx->game.windSpeed, ctx->date);
    g_api->Log(line);
    s->mask = SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_REPORT;
    s->weather.clouds = 2;
    s->weather.precipitation = 1;
    s->airTemperature = 12.5f;
    s->waterTemperature = 9.0f;
    s->pressure = 995.0f;
    return SH3MOD_OK;
}
static int SH3MOD_CALL WeatherUpdate(void *user, const SH3WeatherCtx *ctx, SH3WeatherState *s)
{
    char line[128];
    (void)user;
    g_weatherUpdates++;
    sprintf(line, "w update %d dt %.2f step %d game clouds %d", g_weatherUpdates, ctx->gameDt, ctx->gameStep,
            ctx->game.clouds);
    g_api->Log(line);
    if (g_weatherUpdates != 1)
        return SH3MOD_DEFAULT;
    {
        SH3WeatherState fog = *s, bad;
        int i, r;
        fog.mask = SH3WS_FOG;
        fog.weather.fog = 2;
        r = g_api->SetWeather(&fog);
        memset(&bad, 0, sizeof(bad));       /* wave sets the sea can't take: two equal wind speeds */
        bad.size = sizeof(bad);
        bad.mask = SH3WS_WAVES;
        for (i = 0; i < 4; i++) {
            bad.waves[i].windSpeed = 5.0f * (float)i;
            bad.waves[i].scale[0] = 1.0f;
            bad.waves[i].largeWavesHarmonics = 3;
        }
        bad.waves[2].windSpeed = 5.0f;
        sprintf(line, "w set weather %d; bad waves %d", r, g_api->SetWeather(&bad));
        g_api->Log(line);
    }
    s->mask = SH3WS_WIND;
    s->weather.windSpeed = 12.0f;
    s->weather.windHeading = 270.0f;
    return SH3MOD_OK;
}
static void SH3MOD_CALL WeatherRelease(void *user)
{
    char line[64];
    sprintf(line, "w release user %d", (int)(sh3iptr)user);
    g_api->Log(line);
}
static SH3WeatherProvider g_provider = { sizeof(SH3WeatherProvider), (void *)7, WeatherInit, WeatherUpdate,
                                         WeatherRelease };

static void Log2(const char *what, int a, int b)
{
    char line[128];
    sprintf(line, "%s %d %d", what, a, b);
    g_api->Log(line);
}

static void Wp6Init(const SH3ModApi *api)
{
    SH3Scope side1, side2;
    double v = 0;
    memset(&side1, 0, sizeof(side1));
    side1.size = sizeof(side1);
    side1.mask = SH3SCOPE_SIDE;
    side1.side = 1;
    side2 = side1;
    side2.side = 2;
    if (!strcmp(TM_ID, "zeta")) {
        Log2("f light", api->OnFilter(SH3F_AMBIENT_LIGHT, Filter, (void *)1), api->OnFilter(SH3F_AMBIENT_LIGHT, Filter, (void *)2));
        Log2("f dive", api->OnFilter(SH3F_CRASH_DIVE_DEPTH, Filter, (void *)4), api->OnFilter(SH3F_CRASH_DIVE_DEPTH, Filter, (void *)3));
        Log2("f moon report", api->OnFilter(SH3F_MOON_PHASE, Filter, (void *)5), api->OnFilter(SH3F_REPORT_TEXT, Filter, (void *)6));
        Log2("o weather", api->ClaimOverride(SH3OV_WEATHER, 0, &g_provider, sizeof(g_provider)),
             api->ClaimOverride(SH3OV_WEATHER, 0, &g_provider, 4));     /* (too small for SH3WeatherProvider) */
        g_aiClaim = api->ClaimOverride(SH3OV_UNIT_AI, &side1, &g_aiProvider, sizeof(g_aiProvider));
        Log2("o ai side 1", g_aiClaim, api->ClaimOverride(SH3OV_WEATHER, &side1, g_weatherCallbacks, 4));   /* WEATHER has no scopes */
        Log2("t radius player", api->SetTunable("Test.Radius", 30000.0), api->SetTunable("Test.Player", 50.0));
        Log2("t volume", api->SetTunable("Test.Volume", 0.8), 0);
        /* step 2 WP1: pass-throughs, a factor of 1 and a handler that answers SH3MOD_DEFAULT (user 9) */
        Log2("f fog pass", api->OnFilter(SH3F_CREW_FOG_DISTANCE_SEA, Filter, (void *)8),
             api->OnFilter(SH3F_CREW_FOG_DISTANCE_OBJECT, Filter, (void *)9));
        Log2("f sensor available report", api->OnFilter(SH3F_SENSOR_AVAILABLE, Filter, (void *)11),
             api->OnFilter(SH3F_CONTACT_REPORT, Filter, (void *)12));   /* 5D D1 */
        Log2("f torpedo reload", api->OnFilter(SH3F_TORPEDO_FAILURE, Filter, (void *)13),
             api->OnFilter(SH3F_RELOAD_TIME, Filter, (void *)14));     /* 5D D2 */
        Log2("f air strike", api->OnFilter(SH3F_AIRSTRIKE_ODDS, Filter, (void *)15),
             api->OnFilter(SH3F_AIRSTRIKE_SIZE, Filter, (void *)16));  /* 5D D3 */
        Log2("f ai order speed", api->OnFilter(SH3F_AI_ORDER, Filter, (void *)17),
             api->OnFilter(SH3F_UNIT_MAX_SPEED, Filter, (void *)18));  /* 5E E2 */
        Log2("f damage", api->OnFilter(SH3F_DAMAGE, Filter, (void *)19),
             api->OnFilter(SH3F_COLLISION_DAMAGE, Filter, (void *)20));  /* 5E E3 */
    } else if (!strcmp(TM_ID, "clash")) {
        Log2("f moon dive", api->OnFilter(SH3F_MOON_PHASE, Filter, (void *)5), api->OnFilter(SH3F_CRASH_DIVE_DEPTH, Filter, (void *)7));
        Log2("o weather ai side 2", api->ClaimOverride(SH3OV_WEATHER, 0, &g_provider, sizeof(g_provider)),
             api->ClaimOverride(SH3OV_UNIT_AI, &side2, &g_aiProvider, sizeof(g_aiProvider)) > 0);
        Log2("o ai side 1", api->ClaimOverride(SH3OV_UNIT_AI, &side1, &g_aiProvider, sizeof(g_aiProvider)), 0);
        Log2("t count", api->SetTunable("Test.Count", 7.0), 0);
    } else if (IsGoodId()) {
        Log2("f light report", api->OnFilter(SH3F_AMBIENT_LIGHT, Filter, (void *)1), api->OnFilter(SH3F_REPORT_TEXT, Filter, (void *)6));
        Log2("f unhooked bad", api->OnFilter(SH3F_FILE_OPEN, Filter, (void *)1), api->OnFilter(0, Filter, 0));   /* (no hook; TEXTURE_LOAD's came in 0.13) */
        Log2("f rain", api->OnFilter(SH3F_PRECIP_RENDER, Filter, (void *)10), 0);
        Log2("o music weather", api->ClaimOverride(SH3OV_MUSIC, 0, g_weatherCallbacks, 4),
             api->ClaimOverride(SH3OV_WEATHER, 0, &g_provider, sizeof(g_provider)));
        Log2("t radius volume", api->SetTunable("Test.Radius", 1000.0), api->SetTunable("Test.Volume", 1.5));
        Log2("t range none", api->SetTunable("Test.Volume", 2.5), api->SetTunable("No.Such", 1.0));
        api->GetTunable("Test.Radius", &v);
        Log2("t get radius", (int)v, api->GetTunable("No.Such", &v));
    }
}

/* WP6, zeta in a mission: simulation changes are refused outside SH3EV_MISSION_START */
static void Wp6InMission(void)
{
    char line[128];
    sprintf(line, "in mission: tunable %d filter %d release %d", g_api->SetTunable("Test.Radius", 20000.0),
            g_api->OnFilter(SH3F_AMBIENT_LIGHT, Filter, (void *)1), g_api->ReleaseOverride(g_aiClaim));
    g_api->Log(line);
}

/* WP3: every query once, at mission start; one log line each */
static void RunQueries(void)
{
    char line[256], buf[128];
    SH3Time t;
    SH3UnitInfo u;
    SH3Contact c;
    SH3CameraState cam;
    SH3Environment env;
    SH3Unit h;
    int n = 0, r;
    t.size = sizeof(t);
    r = g_api->GetTime(&t);
    sprintf(line, "q time %d %04d-%02d-%02d %02d:%02d:%02d ms %.0f tc %.0f", r, t.year, t.month, t.day, t.hour, t.minute,
            t.second, t.missionSeconds, t.timeCompression);
    g_api->Log(line);
    for (h = g_api->UnitFirst(); h != SH3_NO_UNIT; h = g_api->UnitNext(h)) {
        u.size = sizeof(u);
        r = g_api->GetUnit(h, &u);
        sprintf(line, "q unit %d %08x %s %s type %d side %d flags %02x lon %.2f leader %08x", r, h, u.className, u.name,
                u.type, u.side, u.flags, u.lon, u.groupLeader);
        g_api->Log(line);
        n++;
    }
    sprintf(line, "q units %d player %08x", n, g_api->GetPlayerUnit());
    g_api->Log(line);
    u.size = 8;                                         /* too small for API 0.1: refused */
    sprintf(line, "q small struct %d", g_api->GetUnit(g_api->GetPlayerUnit(), &u));
    g_api->Log(line);
    sprintf(line, "q no such unit %d", (u.size = sizeof(u), g_api->GetUnit(0x7777, &u)));
    g_api->Log(line);
    c.size = sizeof(c);
    r = g_api->GetContact(0, &c);
    sprintf(line, "q contact %d unit %08x kind %d speed %.0f age %.0f; next %d", r, c.unit, c.kind, c.speed, c.age,
            g_api->GetContact(1, &c));
    g_api->Log(line);
    cam.size = sizeof(cam);
    r = g_api->GetCamera(&cam);
    sprintf(line, "q camera %d %dx%d y %.0f", r, cam.viewportWidth, cam.viewportHeight, cam.y);
    g_api->Log(line);
    env.size = sizeof(env);
    r = g_api->GetEnvironment(&env);
    sprintf(line, "q environment %d light %.3f sun %.0f moon %.0f phase %.2f lit %.2f", r, env.lightLevel,
            env.sunAltitude, env.moonAltitude, env.moonPhase, env.moonIllumination);
    g_api->Log(line);
    sprintf(line, "q environment 0.2 land %d provider %d report %u air %.1f water %.1f pressure %.0f", env.nearLand,
            env.weatherProvider, env.reportMask, env.airTemperature, env.waterTemperature, env.pressure);
    g_api->Log(line);
    env.size = (sh3u32)offsetof(SH3Environment, nearLand);      /* a mod built for API 0.1 */
    r = g_api->GetEnvironment(&env);
    env.size = (sh3u32)offsetof(SH3Environment, nearLand) - 4;
    sprintf(line, "q environment 0.1 %d smaller %d", r, g_api->GetEnvironment(&env));
    g_api->Log(line);
    r = g_api->GetGridName(-5.0, 50.0, buf, sizeof(buf));
    sprintf(line, "q grid %d %s", r, buf);
    sprintf(line + strlen(line), "; outside %d", g_api->GetGridName(-50.0, 50.0, buf, sizeof(buf)));
    g_api->Log(line);
    g_api->GetProfileFolder(buf, sizeof(buf));
    sprintf(line, "q profile %s", buf);
    g_api->Log(line);
    r = g_api->ReadConfig("good/settings.ini", "Main", "Colour", "none", buf, sizeof(buf));
    sprintf(line, "q config %d %s", r, buf);
    g_api->Log(line);
    r = g_api->ReadConfig("good/missing.ini", "Main", "Colour", "none", buf, sizeof(buf));
    sprintf(line, "q config missing %d %s", r, buf);
    g_api->Log(line);
    sprintf(line, "q config outside %d %d", g_api->ReadConfig("../x.ini", "a", "b", 0, buf, sizeof(buf)),
            g_api->ReadConfig("C:/x.ini", "a", "b", 0, buf, sizeof(buf)));
    g_api->Log(line);
}

static int IsGood(void) { return strcmp(TM_ID, "good") == 0; }

/* WP4: every action once, at mission start (good); zeta sets the music volume first */
static void RunActions(void)
{
    char line[256];
    sh3i32 v = -1;
    SH3Contact c;
    int r;
    if (!IsGood()) {
        g_api->SetGameOption(SH3OPT_VOLUME_MUSIC, 60);
        return;
    }
    sprintf(line, "a command id %d; unknown %d", g_api->GetCommandId("Periscope camera"), g_api->GetCommandId("No such"));
    g_api->Log(line);
    sprintf(line, "a post %d; refused %d; invalid %d", g_api->PostCommand(42, 1, 2, 3), g_api->PostCommand(7, 0, 0, 0),
            g_api->PostCommand(0x10000, 0, 0, 0));
    g_api->Log(line);
    sprintf(line, "a cap %d; below 1 %d", g_api->CapTimeCompression(128.0f), g_api->CapTimeCompression(0.5f));
    g_api->Log(line);
    sprintf(line, "a radio %d; empty %d", g_api->RadioMessage(0, "Test", "Hello BdU", SH3RADIO_SOUND),
            g_api->RadioMessage("A", "B", "", 0));
    g_api->Log(line);
    sprintf(line, "a crew %d; unmanned %d; bad station %d", g_api->CrewMessage(SH3CREW_WATCH, "Ship sighted"),
            g_api->CrewMessage(SH3CREW_SONAR, "Contact"), g_api->CrewMessage(9, "x"));
    g_api->Log(line);
    sprintf(line, "a draw outside render %d; 3d %d", g_api->DrawRect(0, 0, 1, 1, 0xffffffffu),
            g_api->Draw3DLines(0.0, 0.0, 0.0, 0, 0, 0));
    g_api->Log(line);
    r = g_api->SetGameOption(SH3OPT_VOLUME_MUSIC, 40);
    g_api->GetGameOption(SH3OPT_VOLUME_MUSIC, &v);
    sprintf(line, "a option %d now %d; out of range %d", r, v, g_api->SetGameOption(SH3OPT_VOLUME_MASTER, 101));
    g_api->Log(line);
    r = g_api->SetGameOption(SH3OPT_VOLUME_HYDROPHONE, 95);     /* step 2 WP6: 80..100 */
    g_api->GetGameOption(SH3OPT_VOLUME_HYDROPHONE, &v);
    sprintf(line, "a hydrophone %d now %d; out of range %d", r, v, g_api->SetGameOption(SH3OPT_VOLUME_HYDROPHONE, 79));
    g_api->Log(line);
    sprintf(line, "a own log %d", g_api->LogFile("own log line\nwith a break"));
    g_api->Log(line);
    sprintf(line, "a sound %d; missing %d; outside %d", g_api->PlaySoundFile("good/ping.wav", 0.5f),
            g_api->PlaySoundFile("good/none.wav", 0.5f), g_api->PlaySoundFile("../ping.wav", 0.5f));
    g_api->Log(line);
    c.size = sizeof(c);
    r = g_api->GetLockedTarget(&c);
    sprintf(line, "a locked %d unit %08x speed %.0f", r, c.unit, c.speed);
    g_api->Log(line);
    {   /* step 3: SetWeather is the weather provider's (zeta's); good is refused, a bad state is invalid */
        SH3WeatherState s;
        memset(&s, 0, sizeof(s));
        s.size = sizeof(s);
        s.mask = SH3WS_FOG;
        r = g_api->SetWeather(&s);
        s.size = 8;
        sprintf(line, "a set weather %d; small %d", r, g_api->SetWeather(&s));
        g_api->Log(line);
    }
}

/* WP4: the 2D drawing calls, in the 2D_HUD layer (good) */
static void Draw(void)
{
    char line[160];
    SH3Image img, again, none;
    g_api->DrawRect(10.0f, 20.0f, 30.0f, 40.0f, SH3_RGBA(255, 0, 0, 128));
    g_api->DrawLine(0.0f, 0.0f, 100.0f, 50.0f, 0x00ff00ffu);
    g_api->DrawString(500.0f, 100.0f, "hello", 0xffffffffu, SH3_DEFAULT_FONT, SH3TA_CENTER);
    img = g_api->LoadImageFile("good/pic.tga");
    again = g_api->LoadImageFile("GOOD/PIC.TGA");
    none = g_api->LoadImageFile("good/none.tga");
    g_api->DrawImage(img, 5.0f, 6.0f, 0.0f, 0.0f, 0xffffffffu);
    sprintf(line, "d image %u same %d none %u; bad font %d; bad image %d", img, img == again, none,
            g_api->DrawString(0, 0, "x", 0xffffffffu, 10, 0), g_api->DrawImage(77, 0, 0, 0, 0, 0xffffffffu));
    g_api->Log(line);
    sprintf(line, "d transparent %d", g_api->DrawRect(0, 0, 5, 5, 0xffffff00u));   /* alpha 0: nothing drawn */
    g_api->Log(line);
}

/* step 3: the 3D drawing calls, in the 3D layers (good); the fake game logs what reached it */
static void Draw3D(int layer)
{
    char line[200];
    SH3Vertex3D v[4] = { { 0.0f, 0.0f, 0.0f, 0xff0000ffu, 0.0f, 0.0f }, { 10.0f, 5.0f, 0.0f, 0x00ff00ffu, 1.0f, 0.0f },
                         { 10.0f, 5.0f, 10.0f, 0xffffffffu, 1.0f, 1.0f }, { 0.0f, 0.0f, 10.0f, 0xffffffffu, 0.0f, 1.0f } };
    SH3Sprite3D s[2] = { { 1.0f, 2.0f, 3.0f, 4.0f, 0xffffffffu }, { -1.0f, -2.0f, -3.0f, 0.5f, 0x80808080u } };
    volatile double big = 1e300;
    SH3Image img = g_api->LoadImageFile("good/pic.tga");
    int lines, quads, sprites, odd, quad3, flags, image, inf, size, none, flat;
    if (layer != SH3RL_3D_WORLD) {
        sprintf(line, "d3 overlay lines %d", g_api->Draw3DLines(0.0, 0.0, 0.0, v, 2, 0));
        g_api->Log(line);
        return;
    }
    lines = g_api->Draw3DLines(1000.0, 2.0, -500.0, v, 2, SH3D3_FOG);
    quads = g_api->Draw3DQuads(1000.0, 2.0, -500.0, v, 4, img, SH3D3_DEPTH_WRITE);
    sprites = g_api->Draw3DSprites(1000.0, 2.0, -500.0, s, 2, 0, SH3D3_ADDITIVE | SH3D3_NO_DEPTH_TEST);
    odd = g_api->Draw3DLines(0.0, 0.0, 0.0, v, 3, 0);                 /* not a whole line */
    quad3 = g_api->Draw3DQuads(0.0, 0.0, 0.0, v, 3, 0, 0);
    flags = g_api->Draw3DLines(0.0, 0.0, 0.0, v, 2, 0x100);
    image = g_api->Draw3DQuads(0.0, 0.0, 0.0, v, 4, 77, 0);
    inf = g_api->Draw3DLines(big, 0.0, 0.0, v, 2, 0);
    s[1].size = -1.0f;
    size = g_api->Draw3DSprites(0.0, 0.0, 0.0, s, 2, 0, 0);
    none = g_api->Draw3DSprites(0.0, 0.0, 0.0, 0, 0, 0, 0);          /* nothing to draw */
    flat = g_api->DrawRect(0, 0, 1, 1, 0xffffffffu);                  /* a 2D call in a 3D layer */
    sprintf(line, "d3 lines %d quads %d sprites %d; odd %d quad3 %d flags %d image %d inf %d size %d none %d; 2d %d",
            lines, quads, sprites, odd, quad3, flags, image, inf, size, none, flat);
    g_api->Log(line);
}

/* 5C C3: mod shaders (the fake game: "bad" an assembly error, "card" refused by the card, "late" assembled later) */
static void Shaders(void)
{
    static const char *vs = "vs_2_0\ndcl_position v0\ndp4 oPos.x, v0, c0\n", *ps = "// lens\nps_2_0\nmov oC0, c0\n";
    char line[300];
    SH3Vertex3D v[3] = { { 0.0f, 0.0f, 0.0f, 0xffffffffu, 0.0f, 0.0f }, { 10.0f, 0.0f, 0.0f, 0xffffffffu, 1.0f, 0.0f },
                         { 0.0f, 10.0f, 0.0f, 0xffffffffu, 0.0f, 1.0f } };
    float c[8] = { 1.5f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f };
    volatile float zero = 0.0f;
    SH3ShadedDraw d;
    SH3Shader h = 0, late = 0, x = 0, many[70];
    int none, kind, pair, okc, bad, card, lt, c15, c16, cps, cstage, cnan, shortSize, odd, fog, img, draw, drawLate,
        d1, d2, gone, made = 0, refused = 0, i;
    none = g_api->CreateShader(0, 0, &x);
    kind = g_api->CreateShader(ps, 0, &x);                                         /* a ps text as the vs */
    pair = g_api->CreateShader("vs_3_0\n", ps, &x);
    okc = g_api->CreateShader(vs, ps, &h);
    bad = g_api->CreateShader(vs, "ps_2_0\nbad\n", &x);
    card = g_api->CreateShader("vs.1.1\n; card\n", 0, &x);
    lt = g_api->CreateShader(0, "ps_1_4\n; late\n", &late);
    c15 = g_api->SetShaderConstants(h, SH3SH_VERTEX, 15, 1, c);                  /* the host's */
    c16 = g_api->SetShaderConstants(h, SH3SH_VERTEX, 16, 2, c);
    cps = g_api->SetShaderConstants(h, SH3SH_PIXEL, 0, 1, c + 4);
    cstage = g_api->SetShaderConstants(h, 2, 0, 1, c);
    c[1] = zero / zero;
    cnan = g_api->SetShaderConstants(h, SH3SH_PIXEL, 0, 1, c);
    memset(&d, 0, sizeof(d));
    d.size = sizeof(d) - 4;
    shortSize = g_api->DrawShaded(&d);
    d.size = sizeof(d);
    d.shader = h;
    d.originX = 1000.0;
    d.originY = 2.0;
    d.originZ = -500.0;
    d.vertices = v;
    d.count = 2;
    odd = g_api->DrawShaded(&d);
    d.count = 3;
    d.flags = SH3D3_FOG;
    fog = g_api->DrawShaded(&d);
    d.flags = SH3D3_ADDITIVE;
    d.images[2] = 77;
    img = g_api->DrawShaded(&d);
    d.images[0] = g_api->LoadImageFile("good/pic.tga");
    d.images[2] = 0;
    d.images[3] = d.images[0];
    draw = g_api->DrawShaded(&d);
    d.shader = late;
    drawLate = g_api->DrawShaded(&d);
    d1 = g_api->DestroyShader(h);
    d.shader = h;
    gone = g_api->DrawShaded(&d);
    d2 = g_api->DestroyShader(h);
    sprintf(line, "shaders none %d kind %d pair %d ok %d bad %d card %d late %d; constants c15 %d c16 %d ps %d stage %d "
            "nan %d; draw small %d odd %d fog %d image %d ok %d late %d; destroy %d gone %d again %d", none, kind, pair,
            okc, bad, card, lt, c15, c16, cps, cstage, cnan, shortSize, odd, fog, img, draw, drawLate, d1, gone, d2);
    g_api->Log(line);
    for (i = 0; i < 70; i++) {                                                   /* the limit, "late" counted */
        int r = g_api->CreateShader(vs, 0, &many[i]);
        if (r == SH3MOD_OK)
            made++;
        else if (r == SH3MOD_E_REFUSED) {
            refused++;
            break;
        }
    }
    for (i = 0; i < made; i++)
        g_api->DestroyShader(many[i]);
    sprintf(line, "shaders made %d refused %d", made, refused);                 /* "late" left for the shutdown */
    g_api->Log(line);
}

static void SH3MOD_CALL OnKey(void *user, const void *payload)
{
    const SH3EvKey *e = (const SH3EvKey *)payload;
    char line[96];
    (void)user;
    sprintf(line, "key %s binding %d vk %02x mods %u", e->name, e->binding, e->key, e->modifiers);
    g_api->Log(line);
}

/* WP5: the save data.  good keeps "state" and "count" (and a "temp" block it removes again), zeta keeps "z" */
static void SaveBegin(const SH3EvSave *e, char *line)
{
    if (IsGood()) {
        char count[16];
        int a, b, c, d;
        sprintf(count, "%d", g_frames);
        a = g_api->PutSaveData("state", "abc", 3);
        b = g_api->PutSaveData("count", count, (sh3u32)strlen(count));
        c = g_api->PutSaveData("temp", 0, 0);
        d = g_api->PutSaveData("bad key", "x", 1);
        sprintf(line, "save begin %s put %d %d %d %d", e->name, a, b, c, d);
    } else {
        sprintf(line, "save begin %s put %d", e->name, g_api->PutSaveData("z", "zz", 2));
    }
}

static void SaveLoaded(const SH3EvSave *e, char *line)
{
    char buf[32];
    sh3u32 n = 0;
    const char *key = IsGood() ? "state" : "z";
    int r = g_api->GetSaveData(key, buf, sizeof(buf) - 1, &n);
    buf[r == SH3MOD_OK ? n : 0] = 0;
    sprintf(line, "save loaded %s flags %u %s %d '%s'", e->name, e->flags, key, r, buf);
}

/* step 7: the AI unit controls (zeta, simulation; good is refused them), unit data, the details, props (good) */
#define TM_LEADER 0x10002u
#define TM_SHIP 0x10003u
static void RunUnits(void)
{
    char line[200];
    SH3UnitControl uc;
    SH3UnitDetails ud;
    float off[3] = { 6.0f, 1.0f, -20.0f };
    int r;
    if (!strcmp(TM_ID, "zeta")) {
        r = g_api->UnitHold(TM_SHIP, 0.0f, 0.25f);                  /* (separate statements: the order of the calls) */
        Log2("u hold", r, g_api->UnitHold(TM_SHIP, 2.0f, 0.0f));
        r = g_api->UnitWeaponsHold(TM_SHIP, 1);
        Log2("u weapons", r, g_api->UnitHold(0x10001u, 0.0f, 0.0f));
        r = g_api->UnitOrder(TM_LEADER, -590000.0, 6010000.0, 18.0f, 500.0f);
        Log2("u order", r, g_api->UnitOrder(TM_LEADER, 0.0, 0.0, 18.0f, 10.0f));
        r = g_api->GroupSetLeader(TM_SHIP);
        Log2("u leader", r, g_api->UnitHold(0x99999u, 0.0f, 0.0f));
        r = g_api->SetUnitData(TM_SHIP, "prize", "held", 4);
        Log2("u data", r, g_api->SetUnitData(TM_SHIP, "bad key", "x", 1));
        uc.size = sizeof(uc);
        r = g_api->GetUnitControl(TM_SHIP, &uc);
        sprintf(line, "u control %d flags %x throttle %.2f rudder %.2f prev %08x owner %s", r, uc.flags, uc.throttle,
                uc.rudder, uc.previousLeader, uc.owner);
        g_api->Log(line);
    } else if (IsGood()) {
        sh3u32 n = 0;
        SH3Prop p, q;
        r = g_api->UnitHold(TM_SHIP, 0.0f, 0.0f);
        Log2("u refused", r, g_api->UnitRelease(TM_SHIP, 0));
        uc.size = sizeof(uc);
        r = g_api->GetUnitControl(TM_SHIP, &uc);
        sprintf(line, "u sees %d flags %x owner %s", r, uc.flags, uc.owner);
        uc.size = sizeof(uc);
        g_api->GetUnitControl(TM_LEADER, &uc);
        sprintf(line + strlen(line), "; leader unit %x", uc.flags);
        g_api->Log(line);
        ud.size = sizeof(ud);
        r = g_api->GetUnitDetails(TM_SHIP, &ud);
        sprintf(line, "u details %d cat %d guns %d group %d hp %.0f damage %.2f grt %.0f speed %.0f", r, ud.category,
                ud.guns, ud.groupSize, ud.hitPoints, ud.damage, ud.tonnage, ud.maxSpeed);
        g_api->Log(line);
        sprintf(line, "u group %08x %08x %08x", g_api->GroupMember(TM_SHIP, 0), g_api->GroupMember(TM_SHIP, 1),
                g_api->GroupMember(TM_SHIP, 2));
        g_api->Log(line);
        r = g_api->GetUnitData(TM_SHIP, "prize", 0, 0, &n);
        Log2("u other's data", r, (int)n);
        p = g_api->SpawnProp("lifeboat", TM_SHIP, off, 90.0f);
        q = g_api->SpawnProp("nothing", TM_SHIP, off, 0.0f);
        Log2("u prop", p, q);
        r = g_api->MoveProp(p, off, 45.0f);
        Log2("u prop move", r, g_api->RemoveProp(77));
        r = g_api->SetUiControl(0x5f000002u, SH3UIF_CHECKED, "Stop");
        Log2("ui set", r, g_api->SetUiControl(0x5f000001u, 0, 0));
        r = g_api->SetUiControl(0x5f000002u, SH3UIF_TEXT_ONLY, "Halt");
        Log2("ui text", r, g_api->SetUiControl(0x5f000002u, 0x10, 0));
    }
}

/* the WP2 events: one log line per event with its payload, user = the event id */
static void SH3MOD_CALL OnAny(void *user, const void *payload)
{
    char line[160];
    int id = (int)(sh3iptr)user;
    line[0] = 0;
    switch (id) {
    case SH3EV_SIM_STEP: {
        const SH3EvSimStep *e = (const SH3EvSimStep *)payload;
        sprintf(line, "sim step %.2f size %u", e->gameDt, e->size);
        break; }
    case SH3EV_LOGIC_STEP: {
        const SH3EvLogicStep *e = (const SH3EvLogicStep *)payload;
        sprintf(line, "logic step %.0f %d %04d%s", e->gameDt, e->date, e->time, e->replaying ? " replaying" : "");
        if (g_skyState == 1 && strcmp(TM_ID, "zeta") == 0) {
            float v;
            g_skyState = g_api->QuerySkyVisibility(0, 0.0f, 0.0f, 1.0f, &v);
        }
        break; }
    case SH3EV_RENDER: {
        const SH3EvRender *e = (const SH3EvRender *)payload;
        sprintf(line, "render layer %d %dx%d", e->layer, e->width, e->height);
        if (e->layer <= SH3RL_3D_OVERLAY)
            sprintf(line + strlen(line), " size %u underwater %d", e->size, e->underwater);
        if (IsGood() && e->layer != SH3RL_3D_WORLD && e->layer != SH3RL_3D_SKY) {   /* 5C C2: the scene's picture */
            SH3SceneTexture st;
            int r, d = 0;
            memset(&st, 0, sizeof(st));
            st.size = sizeof(st);
            if (e->layer == SH3RL_2D_HUD)
                g_api->RequestSceneTexture(1);
            r = g_api->GetSceneTexture(&st);
            if (r == SH3MOD_OK && e->layer == SH3RL_TOP)
                d = g_api->DrawImage(st.image, 10.0f, 20.0f, 0.0f, 0.0f, 0xffffffffu);
            sprintf(line + strlen(line), "; scene %d %dx%d uv %.3f %.3f %.3f %.3f draw %d", r, st.width, st.height,
                    st.u0, st.v0, st.u1, st.v1, d);
        }
        if (e->layer == SH3RL_2D_HUD && IsGood()) {
            Draw();
            sprintf(line + strlen(line), "; 3d in 2d %d", g_api->Draw3DLines(0.0, 0.0, 0.0, 0, 0, 0));
        }
        if (e->layer <= SH3RL_3D_OVERLAY && IsGood()) {   /* (the first world frame only: 5C C4's frames add errors) */
            static int worlds = 0;
            if (e->layer != SH3RL_3D_WORLD || worlds++ == 0)
                Draw3D(e->layer);
        }
        if (e->layer == SH3RL_3D_WORLD && strcmp(TM_ID, "zeta") == 0) {   /* 5C C3: once (zeta: few API errors) */
            static int shadersDone = 0;
            if (!shadersDone++)
                Shaders();
        }
        if (e->layer == SH3RL_3D_WORLD && !e->underwater && strcmp(TM_ID, "zeta") == 0) {   /* 5C C4 */
            static int skyFrame = 0;
            float a = 9.0f, b = 9.0f;
            int ra, rb;
            skyFrame++;
            if (skyFrame == 1) {
                volatile float zero = 0.0f;
                float nan, bad = 9.0f;
                int r[5];
                nan = zero / zero;
                r[0] = g_api->QuerySkyVisibility(SH3_SKY_QUERIES_MAX, 90.0f, 30.0f, 1.0f, &bad);
                r[1] = g_api->QuerySkyVisibility(0, 90.0f, 30.0f, 0.0f, &bad);
                r[2] = g_api->QuerySkyVisibility(0, 90.0f, 30.0f, 10.5f, &bad);
                r[3] = g_api->QuerySkyVisibility(0, nan, 30.0f, 1.0f, &bad);
                r[4] = g_api->QuerySkyVisibility(0, 90.0f, 91.0f, 1.0f, 0);
                sprintf(line + strlen(line), "; sky slot %d radius %d %d bearing %d elevation %d (%.0f) state %d",
                        r[0], r[1], r[2], r[3], r[4], bad, g_skyState);
            }
            ra = g_api->QuerySkyVisibility(0, 90.0f, 30.0f, 1.0f, &a);
            rb = g_api->QuerySkyVisibility(3, 180.0f, -10.0f, 2.5f, &b);
            sprintf(line + strlen(line), "; sky %d %d %.2f %d %.2f", skyFrame, ra, a, rb, b);
        }
        if (e->layer == SH3RL_3D_SKY) {         /* 5C: the sky layer; good draws a star just inside the dome */
            SH3Sprite3D star = { 0.0f, 0.0f, 0.0f, 50.0f, 0xffffffffu };
            star.y = e->skyRadius * 0.95f;
            sprintf(line + strlen(line), " size %u reflection %d radius %.0f", e->size, e->reflection, e->skyRadius);
            if (IsGood())
                sprintf(line + strlen(line), "; star %d", g_api->Draw3DSprites(0.0, 0.0, 0.0, &star, 1, 0, SH3D3_ADDITIVE));
        }
        break; }
    case SH3EV_DEVICE_LOST:
        sprintf(line, "device lost size %u", ((const SH3EvHeader *)payload)->size);
        break;
    case SH3EV_DEVICE_RESET:
        sprintf(line, "device reset size %u", ((const SH3EvHeader *)payload)->size);
        break;
    case SH3EV_ENV_INIT: {
        const SH3EvEnvInit *e = (const SH3EvEnvInit *)payload;
        sprintf(line, "env init size %u load %d provider %d clouds %d date %d lat %.1f", e->size, e->load, e->provider,
                e->weather.clouds, e->date, e->lat);
        break; }
    case SH3EV_UI: {
        const SH3EvUi *e = (const SH3EvUi *)payload;
        sprintf(line, "ui %08x action %d value %d size %u", e->control, e->action, e->value, e->size);
        break; }
    case SH3EV_ROUND_LAUNCHED: {       /* step 5A: the round answers; good keeps data on it */
        const SH3EvRoundLaunched *e = (const SH3EvRoundLaunched *)payload;
        SH3RoundInfo ri;
        char buf[8];
        sh3u32 n = 0;
        int q, s = 0, g = 0;
        memset(&ri, 0, sizeof(ri));
        ri.size = sizeof(ri);
        q = g_api->GetRound(e->round, &ri);
        if (IsGood()) {
            s = g_api->SetRoundData(e->round, "fuse", "deep", 4);
            g = g_api->GetRoundData(e->round, "fuse", buf, sizeof(buf), &n);
        }
        sprintf(line, "round launched kind %d round %u owner %08x y %.0f size %u; info %d kind %d owner %08x; data %d %d %u",
                e->kind, e->round, e->owner, e->y, e->size, q, ri.kind, ri.owner, s, g, n);
        break; }
    case SH3EV_UNIT_CONTROL_ENDED: {
        const SH3EvUnitControlEnded *e = (const SH3EvUnitControlEnded *)payload;
        sprintf(line, "unit control ended %08x flags %x reason %d", e->unit, e->flags, e->reason);
        break; }
    case SH3EV_TORPEDO_HIT: {
        const SH3EvTorpedoHit *e = (const SH3EvTorpedoHit *)payload;
        sprintf(line, "torpedo hit kind %d cause %d round %08x owner %08x target %08x damage %.2f %.2f cos %.2f size %u",
                e->kind, e->cause, e->round, e->owner, e->target, e->damageBefore, e->damageAfter, e->impactCos, e->size);
        break; }
    case SH3EV_AI_STATE: {
        static int count;
        const SH3EvAIState *e = (const SH3EvAIState *)payload;
        sprintf(line, "ai state %d unit %08x state %d previous %d target %08x group %d order %d size %u", ++count,
                e->unit, e->state, e->previous, e->target, e->groupKind, e->order, e->size);
        break; }
    case SH3EV_DAMAGE: {
        const SH3EvDamage *e = (const SH3EvDamage *)payload;
        sprintf(line, "damage unit %08x kind %d hull %.2f %.2f hit points %.0f size %u", e->unit, e->kind,
                e->hullBefore, e->hullAfter, e->hitPoints, e->size);
        break; }
    case SH3EV_AIRSTRIKE: {
        const SH3EvAirStrike *e = (const SH3EvAirStrike *)payload;
        sprintf(line, "air strike source %d base %08x target %08x squadron %d planes %d seeded %d distance %.0f size %u",
                e->source, e->base, e->target, e->squadron, e->planes, e->seed != 0, e->distance, e->size);
        break; }
    case SH3EV_SHELL_IMPACT: {
        const SH3EvShellImpact *e = (const SH3EvShellImpact *)payload;
        sprintf(line, "impact kind %d weapon %d owner %08x hit %08x damage %.2f %.2f size %u", e->kind, e->weapon,
                e->owner, e->hit, e->damageBefore, e->damageAfter, e->size);
        break; }
    case SH3EV_MISSION_START:
    case SH3EV_MISSION_END: {
        const SH3EvMission *e = (const SH3EvMission *)payload;
        sprintf(line, "mission %s mode %d mp %d", id == SH3EV_MISSION_START ? "start" : "end", e->gameMode, e->multiplayer);
        if (id == SH3EV_MISSION_END && IsGood()) {    /* the mission is still there during the call */
            SH3UnitInfo me;
            sh3u32 n = 0;
            me.size = sizeof(me);
            sprintf(line + strlen(line), "; player %d data %d", g_api->GetUnit(g_api->GetPlayerUnit(), &me),
                    g_api->GetSaveData("state", 0, 0, &n));
        }
        if (id == SH3EV_MISSION_START) {
            static int starts = 0;
            sh3u32 n = 0;
            if (starts++ == 0) {            /* (the later starts are the WP5 loads) */
                if (!strcmp(TM_ID, "zeta")) /* WP6: allowed in SH3EV_MISSION_START */
                    Log2("mission start tunable", g_api->SetTunable("Test.Count", 5.0), 0);
                RunQueries();
                RunActions();
                RunUnits();
                if (IsGood())
                    g_api->PutSaveData("temp", "t", 1);
            }
            if (IsGood()) {                 /* a loaded save's data is there already at the mission start */
                char more[48];
                int r = g_api->GetSaveData("state", 0, 0, &n);
                sprintf(more, "; state %d size %u", r, n);
                strcat(line, more);
            }
        }
        break; }
    case SH3EV_SAVE_BEGIN:
        SaveBegin((const SH3EvSave *)payload, line);
        break;
    case SH3EV_SAVE_WRITTEN:
        sprintf(line, "save written %s", ((const SH3EvSave *)payload)->name);
        break;
    case SH3EV_SAVE_LOADED:
        SaveLoaded((const SH3EvSave *)payload, line);
        if (!strcmp(TM_ID, "zeta")) {       /* step 7: the unit controls and data came back with the save */
            char more[96], buf[16];
            sh3u32 n = 0;
            SH3UnitControl uc;
            int r = g_api->GetUnitData(TM_SHIP, "prize", buf, sizeof(buf) - 1, &n);
            buf[r == SH3MOD_OK ? n : 0] = 0;
            uc.size = sizeof(uc);
            g_api->GetUnitControl(TM_SHIP, &uc);
            sprintf(more, "; unit data %d '%s' control %x", r, buf, uc.flags);
            strcat(line, more);
        }
        break;
    case SH3EV_COMMAND: {
        const SH3EvCommand *e = (const SH3EvCommand *)payload;
        sprintf(line, "command %d '%s' %d %d %d", e->command, e->name ? e->name : "(null)", (int)e->param[0], (int)e->param[1],
                (int)e->param[2]);
        if (e->command == 12 && !strcmp(TM_ID, "zeta"))
            Wp6InMission();
        break; }
    }
    g_api->Log(line);
}

static void SH3MOD_CALL OnShutdown(void *user, const void *payload)
{
    (void)user; (void)payload;
    g_api->Log("shutdown event");
}

#ifndef TM_NO_INIT
SH3MOD_EXPORT int SH3MOD_CALL SH3Mod_Init(const SH3ModApi *api, SH3ModInfo *info)
{
    char folder[MAX_PATH];
    g_api = api;
    info->name = TM_ID;
    info->author = "test";
    info->version = 7;
    info->apiVersion = TM_API;
#ifdef TM_SIM
    info->flags = SH3MOD_AFFECTS_SIM;
#else
    info->flags = 0;
#endif
    {   /* WP6: the declarations */
        static const char *const zetaAfter[] = { "good", 0 };
        static const char *const clashConflicts[] = { "zeta", 0 };
        static const char *const goodOff[] = { "[Stiebler] FoggyStorms", "[Stiebler] DefaultOn", "[HSie] AlreadyOff",
                                               "[Stiebler] MinWind", "[General] Enabled", "[HSie] NightVisionInExe",
                                               "[HSie] NoSuchKey", "[Stability] SetOn",
                                               "[Stability] NotSet", "garbage", 0 };
        if (!strcmp(TM_ID, "zeta"))
            info->after = zetaAfter;
        else if (!strcmp(TM_ID, "clash"))
            info->conflicts = clashConflicts;
        else if (IsGoodId())
            info->requiresOff = goodOff;
    }
    if (api->OnEvent(SH3EV_FRAME, OnFrame, 0) != SH3MOD_OK)
        return 100;
    if (api->OnEvent(SH3EV_SHUTDOWN, OnShutdown, 0) != SH3MOD_OK)
        return 101;
    {
        static const int ids[] = { SH3EV_SIM_STEP, SH3EV_LOGIC_STEP, SH3EV_RENDER, SH3EV_DEVICE_LOST, SH3EV_DEVICE_RESET,
                                   SH3EV_MISSION_START,
                                   SH3EV_MISSION_END, SH3EV_COMMAND, SH3EV_SAVE_BEGIN, SH3EV_SAVE_WRITTEN,
                                   SH3EV_SAVE_LOADED, SH3EV_ENV_INIT, SH3EV_UI, SH3EV_UNIT_CONTROL_ENDED,
                                   SH3EV_SHELL_IMPACT, SH3EV_ROUND_LAUNCHED, SH3EV_TORPEDO_HIT, SH3EV_AIRSTRIKE,
                                   SH3EV_AI_STATE, SH3EV_DAMAGE };
        int i;
        for (i = 0; i < (int)(sizeof(ids) / sizeof(ids[0])); i++)
            if (api->OnEvent(ids[i], OnAny, (void *)(sh3iptr)ids[i]) != SH3MOD_OK)
                return 110 + i;
    }
    if (api->OnEvent(999, OnFrame, 0) != SH3MOD_E_INVALID)     /* an unknown event id is refused */
        return 102;
    if (api->GetModFolder(folder, sizeof(folder)) != SH3MOD_OK)
        return 103;
    api->Log(folder);
    if (!api->IsMainThread())
        return 104;
    if (api->OnEvent(SH3EV_KEY, OnKey, 0) != SH3MOD_OK)
        return 120;
    if (api->PutSaveData("x", "y", 1) != SH3MOD_E_STATE)         /* save data belongs to a mission */
        return 121;
    if (api->UnitHold(TM_SHIP, 0.0f, 0.0f) != SH3MOD_E_STATE)
        return 122;                                              /* unit controls belong to a mission */
    {   /* step 7: zeta (loaded first) takes the UI control 0x5f000001; good is refused it and takes 0x5f000002 */
        char line[64];
        if (!strcmp(TM_ID, "zeta")) {
            Log2("ui register", api->RegisterUiControl(0x5f000001u), api->RegisterUiControl(0));
        } else if (IsGoodId()) {
            int a = api->RegisterUiControl(0x5f000001u);
            sprintf(line, "ui register %d %d", a, api->RegisterUiControl(0x5f000002u));
            api->Log(line);
        }
    }
    Wp6Init(api);
    {
        /* WP4 key bindings: zeta (loaded first) takes Ctrl+F9; good asks for it too, and for F2, which the user
         * rebinds in [ModKeys]; good's malformed key is refused */
        char line[96];
        if (IsGood()) {
            sh3i32 t = api->BindKey("toggle", "Ctrl+F9"), m, b, w;     /* (in this order: separate statements) */
            m = api->BindKey("map", "F2");
            b = api->BindKey("bad", "Ctrl+Alt+X");
            w = api->BindKey("map", "F3");
            sprintf(line, "bind toggle %d map %d bad %d twice %d", t, m, b, w);
            api->Log(line);
        } else if (!strcmp(TM_ID, "zeta")) {
            sprintf(line, "bind pause %d", api->BindKey("pause", "ctrl + f9"));
            api->Log(line);
        }
    }
    {
        SH3Time t;
        t.size = sizeof(t);
        if (api->GetTime(&t) != SH3MOD_E_STATE)     /* no mission yet */
            return 105;
        if (api->UnitFirst() != SH3_NO_UNIT)
            return 106;
    }
#ifdef TM_FAIL_INIT
    return 5;
#else
    return SH3MOD_OK;
#endif
}
#endif

SH3MOD_EXPORT void SH3MOD_CALL SH3Mod_Shutdown(void)
{
    if (g_api)
        g_api->Log("SH3Mod_Shutdown");
}

/* called by the test program, outside any callback: the host must answer SH3MOD_E_STATE */
SH3MOD_EXPORT int SH3MOD_CALL Test_LogNow(void)
{
    return g_api ? g_api->Log("outside a callback") : 1000;
}

static DWORD WINAPI ThreadProc(LPVOID p)
{
    *(int *)p = g_api ? g_api->Log("from a thread") : 1000;
    return 0;
}

/* calls the API from another thread: the host must answer SH3MOD_E_THREAD */
SH3MOD_EXPORT int SH3MOD_CALL Test_LogFromThread(void)
{
    int r = 1001;
    HANDLE h = CreateThread(0, 0, ThreadProc, &r, 0, 0);
    if (!h)
        return 1002;
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
    return r;
}

SH3MOD_EXPORT int SH3MOD_CALL Test_Frames(void) { return g_frames; }
