// SEnvMgr.cpp - EnvSim.act, 0x10006130-0x1000e88f (no __FILE__ of its own: every `new` of the
// TU is a plain one; the header and ../MessageNet/IMessageNet.h are attested).  Breadth-first
// reconstruction: the date/time helpers, the manager's construction and MessageNet plumbing, the
// three messages, the "EnvSim" render controller and its runtime class (the property tree), the
// astronomy, the manager's update/animation/weather and the debug display.  The TU's file name is
// assumed from the header.
#include "SEnvMgr.h"
#include <math.h>
#include <float.h>
#include "../Modernization/FloatState.h"   // SH3_X87_PC
#include <stdio.h>
#include <string.h>
#ifdef ENVSIM_CP
#include "CPEnvSim.h"
#endif
#include "../Stability/Stability.h"
#include "../Kernel/ArgLog.h"
#include "../ModApi/ModFilterHooks.h"    // SH3F_MOON_PHASE, SH3F_LIGHT_COLOR (the mod API; the plain value without it)
#include "../ModApi/ModTunableTable.h"   // Weather.PolarMinWind (0.13)

// ---- the mod API's hooks here (MOD_API_STEP2_WORKPLAN.md WP2); each runs only when a mod has the filter
// The lunation the sky uses: a mod's value is wrapped into 0..1 (UpdateMoonPhase picks a tile of 16 from it).
static float ModMoonPhase(const EnvDate &d, float phase)
{
    SH3CtxMoon ctx = { sizeof(ctx), d.m_nYear, d.m_nMonth, d.m_nDay, d.m_nHour, d.m_nMinute, d.m_nSecond };
    float v = SH3MOD_FILTER_F32(SH3F_MOON_PHASE, &ctx, phase);
    if (v != phase)
        v -= (float)floor(v);
    return v;
}

// A fog distance (the full-fog end); the start stays at most the new end.
static void ModFogEnd(int filter, float *start, float *end, float metresPerUnit, int fogType)
{
    SH3CtxFog ctx = { sizeof(ctx), *start, metresPerUnit, fogType };
    float v = SH3MOD_FILTER_F32(filter, &ctx, *end);
    if (v != *end) {
        *end = v;
        if (*start > v)
            *start = v;
    }
}

// A scene light's colour and intensity (the sun's diffuse follows its colour, as the table sets both).  A
// result with a value that is not finite is dropped; an unchanged result writes nothing (WP7's pass-through test).
// The colour table sets every light's colour each update, but only the sun's intensity: the ambient light and the
// sun's reflection keep the scene file's.  So the filter always starts from the game's intensity: once a mod changed
// it, the game's value is kept here (while the light still has the value written) and given back when a mod no
// longer changes it.  (A new scene's light has another value: the game's again.)
static float s_modGameIntensity[3], s_modWrittenIntensity[3];
static bool s_modIntensityKept[3];

static void ModLightColor(int kind, sLight *l, bool diffuse, float weather, float sunAltitude)
{
    SH3CtxLight ctx = { sizeof(ctx), kind, weather, sunAltitude * 57.29578f };
    float gameIntensity = l->intensity;
    if (s_modIntensityKept[kind]) {         // (written only once a mod changed the intensity: pass-through writes none)
        if (l->intensity == s_modWrittenIntensity[kind])
            gameIntensity = s_modGameIntensity[kind];
        s_modIntensityKept[kind] = false;
    }
    SH3LightColor c = { l->color[0], l->color[1], l->color[2], gameIntensity };
    SH3LightColor game = c;
    SH3MOD_FILTER_VALUE(SH3F_LIGHT_COLOR, &ctx, &c, sizeof(c));
    float k = c.r + c.g + c.b + c.intensity;
    if (!memcmp(&c, &game, sizeof(c)) || !(k - k == 0.0f)) {   // unchanged, or NaN / infinite: the game's values
        if (l->intensity != gameIntensity)  // (only when a mod changed it before: no write otherwise)
            l->intensity = gameIntensity;
        return;
    }
    if (c.intensity != gameIntensity) {
        s_modGameIntensity[kind] = gameIntensity;
        s_modWrittenIntensity[kind] = c.intensity;
        s_modIntensityKept[kind] = true;
    }
    l->color[0] = c.r;
    l->color[1] = c.g;
    l->color[2] = c.b;
    l->intensity = c.intensity;
    if (diffuse) {
        l->diffuse[0] = c.r;
        l->diffuse[1] = c.g;
        l->diffuse[2] = c.b;
    }
}

// ---- WP5: the weather.  The targets the environment moves to (Animate's weather step sets them).
static void ModWeatherGet(SEnvMgr *m, SH3Weather *w)
{
    w->clouds = m->m_pClouds ? m->m_pClouds->m_nChangeToWeather : m->m_nCloudsType;
    w->precipitation = m->m_nPrecipitation;
    w->fog = m->m_fog.m_nTarget;
    w->windSpeed = m->m_fEndWindSpeed;
    w->windHeading = m->m_fEndWindHeading;
}

// SH3F_WEATHER_TRANSITION, after the game's step and our native options: a changed result is applied with the game's
// rules (SetWeather's): clouds 0..2; precipitation 0..2 and only under rain clouds (the rain's target intensity
// follows it, as in the step); fog in the cloud type's range and 3 while it rains; a wind speed of at least 0 and a
// heading in 0..360 (a value that is not finite keeps the game's).  An unchanged result changes nothing.
static void ModWeatherStep(SEnvMgr *m, const SH3Weather &previous, int period)
{
    SH3CtxWeather ctx = { sizeof(ctx), previous, m->m_fMinWindSpeed, m->m_fMaxWindSpeed, m->m_fStormFactor,
                          (float)period / 3600.0f };
    SH3Weather game, w;
    ModWeatherGet(m, &game);
    w = game;
    SH3MOD_FILTER_VALUE(SH3F_WEATHER_TRANSITION, &ctx, &w, sizeof(w));
    if (!memcmp(&w, &game, sizeof(w)))
        return;
    int clouds = w.clouds < 0 ? 0 : w.clouds > 2 ? 2 : w.clouds;
    if (m->m_pClouds)
        m->m_pClouds->m_nChangeToWeather = clouds;
    m->m_nCloudsType = clouds;
    int rain = clouds != 2 ? 0 : w.precipitation < 0 ? 0 : w.precipitation > 2 ? 2 : w.precipitation;
    m->m_nPrecipitation = rain;
    if (m->m_pRain)
        m->m_pRain->m_fTargetIntensity = (float)rain * 0.5f;
    int fmin, fmax;
    m->GetFogRange(clouds, &fmin, &fmax);
    int fog = w.fog < fmin ? fmin : w.fog > fmax ? fmax : w.fog;
    m->m_fog.m_nTarget = rain ? 3 : fog;
    if (_finite(w.windSpeed))
        m->m_fEndWindSpeed = w.windSpeed < 0.0f ? 0.0f : w.windSpeed;
    if (_finite(w.windHeading))
        m->m_fEndWindHeading = w.windHeading - (float)floor(w.windHeading / 360.0f) * 360.0f;
}

// SH3F_WEATHER_DUE (0.13), every frame on the master: whether a weather change starts (the game's timer test first).
static bool ModWeatherDue(SEnvMgr *m, bool due, float dt, int period)
{
    SH3CtxWeatherDue ctx = { sizeof(ctx), m->m_fWeatherTimer, (float)period, dt };
    sh3i32 v = due ? 1 : 0;
    SH3MOD_FILTER_VALUE(SH3F_WEATHER_DUE, &ctx, &v, sizeof(v));
    return v != 0;
}

// SH3F_WEATHER_START (0.13): the targets the master's weather change starts from, before its draws.  Only what the
// result changes is written: the cloud type (m_nCloudsType; the cloud roll starts from the cloud object's own state),
// the precipitation, the fog target, the wind target and heading, each in the game's range.
static void ModWeatherStart(SEnvMgr *m, int period)
{
    SH3Weather game, w;
    ModWeatherGet(m, &game);
    SH3CtxWeather ctx = { sizeof(ctx), game, m->m_fMinWindSpeed, m->m_fMaxWindSpeed, m->m_fStormFactor,
                          (float)period / 3600.0f };
    w = game;
    SH3MOD_FILTER_VALUE(SH3F_WEATHER_START, &ctx, &w, sizeof(w));
    if (w.clouds != game.clouds)
        m->m_nCloudsType = w.clouds < 0 ? 0 : w.clouds > 2 ? 2 : w.clouds;
    if (w.precipitation != game.precipitation)
        m->m_nPrecipitation = w.precipitation < 0 ? 0 : w.precipitation > 2 ? 2 : w.precipitation;
    if (w.fog != game.fog)
        m->m_fog.m_nTarget = w.fog < 0 ? 0 : w.fog > 3 ? 3 : w.fog;
    if (_finite(w.windSpeed) && w.windSpeed != game.windSpeed)
        m->m_fEndWindSpeed = w.windSpeed < 0.0f ? 0.0f : w.windSpeed;
    if (_finite(w.windHeading) && w.windHeading != game.windHeading)
        m->m_fEndWindHeading = w.windHeading - (float)floor(w.windHeading / 360.0f) * 360.0f;
}

// SH3F_WIND_TARGET (0.13): the change's wind target after the game's maximum clamp (or Stiebler's rule); rolled is
// the target before it.  The result is used as it is (at least 0).
static void ModWindTarget(SEnvMgr *m, float rolled)
{
    SH3CtxWindTarget ctx = { sizeof(ctx), rolled, m->m_fMinWindSpeed, m->m_fMaxWindSpeed };
    float v = m->m_fEndWindSpeed;
    SH3MOD_FILTER_VALUE(SH3F_WIND_TARGET, &ctx, &v, sizeof(v));
    if (_finite(v) && v != m->m_fEndWindSpeed)
        m->m_fEndWindSpeed = v < 0.0f ? 0.0f : v;
}

// SH3EV_WEATHER_CHANGED: the targets before and after (received: from the multiplayer host or a save being loaded).
static void ModWeatherChanged(SEnvMgr *m, const SH3Weather &previous, bool received)
{
    SH3EvWeatherChanged ev;
    ev.size = sizeof(ev);
    ev.previous = previous;
    ModWeatherGet(m, &ev.weather);
    ev.received = received ? 1 : 0;
    SH3MOD_DLL_RAISE(SH3EV_WEATHER_CHANGED, &ev)
}

// SH3F_LIGHTNING: the lightning effect on or off after the game's own rule.
static void ModLightning(Flash *flash, float weather, float stormFactor)
{
    SH3CtxLightning ctx = { sizeof(ctx), weather, stormFactor };
    flash->m_bActive = SH3MOD_FILTER_I32(SH3F_LIGHTNING, &ctx, flash->m_bActive ? 1 : 0) != 0;
}

// SH3F_WAVE_PARAMS (step 5B, B4): the sea's parameters UpdateWaves has just set (`harm`: the interpolated harmonics,
// before the 0.1 test that rebuilds the waves).  A changed, valid result is written back, with the same rebuild test.
static void ModWaveParams(SEnvMgr *m, int lo, int hi, float t, float harm)
{
    CSeaWaves &sea = EnvGameRoot(m->m_pRoot)->m_water.m_sea;
    SH3CtxWaveParams ctx = { sizeof(ctx), m->m_fStartWindSpeed, lo, hi, t };
    SH3WaveParams p, game;
    p.scale[0] = sea.m_heightScale;
    p.scale[1] = sea.m_scaleY;
    p.scale[2] = sea.m_scaleZ;
    p.scale[3] = sea.m_scaleNormal;
    p.bumpAmplitude = sea.m_normalScale;
    p.fresnel = sea.m_fresnel;
    p.largeWavesHarmonics = harm;
    p.largeWavesCoef = sea.m_cutoffScale;
    p.seaSpeed = sea.m_timeScale;
    p.reflIntensity = sea.m_reflIntensity;
    p.reflBias = sea.m_reflBias;
    p.windCoef = sea.m_bumpScrollSpeed;
    game = p;
    SH3MOD_FILTER_VALUE(SH3F_WAVE_PARAMS, &ctx, &p, sizeof(p));
    if (!memcmp(&p, &game, sizeof(p)))
        return;
    const float *f = &p.scale[0];
    for (size_t i = 0; i < sizeof(p) / sizeof(float); i++)
        if (!_finite(f[i]))
            return;
    if (!(p.scale[0] > 0.0f) || !(p.scale[2] > 0.0f) || p.largeWavesHarmonics < 0.0f || p.largeWavesHarmonics > 32.0f)
        return;
    sea.m_heightScale = p.scale[0];
    sea.m_scaleY = p.scale[1];
    sea.m_scaleZ = p.scale[2];
    sea.m_scaleNormal = p.scale[3];
    sea.m_normalScale = p.bumpAmplitude;
    sea.m_fresnel = p.fresnel;
    sea.m_cutoffScale = p.largeWavesCoef;
    sea.m_timeScale = p.seaSpeed;
    sea.m_reflIntensity = p.reflIntensity;
    sea.m_reflBias = p.reflBias;
    sea.m_bumpScrollSpeed = p.windCoef;
    if (fabs(p.largeWavesHarmonics - sea.m_cutoff) > 0.1f) {
        sea.m_cutoff = p.largeWavesHarmonics;
        sea.Init();
    }
}

// ---- step 3 (MOD_API_STEP3_WORKPLAN.md WP2): the weather provider (SH3OV_WEATHER) and SH3EV_ENV_INIT.  Nothing here
// runs while no mod owns the weather or listens to SH3EV_ENV_INIT.  The game's weather step keeps running (its random
// numbers are drawn); the provider's state is applied after it, with the game's rules, and its last targets again
// after every game step.
static SEnvMgr *s_modEnvInit;           // Init ran: SH3EV_ENV_INIT and the provider's Init at the next Animate
static bool s_modOwned;                 // a provider owned the weather in the last frame
static bool s_modLimits;                // SH3WS_WIND_LIMITS: kept, set again every frame (RandomWeather resets them)
static float s_modMinWind, s_modMaxWind;
static int s_modLightning = -1;         // SH3WS_LIGHTNING: kept (-1: the game's rule)
static SH3WeatherState s_modLast;       // the provider's targets (mask: the target fields it has set)

static const sh3u32 kModTargets = SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_FOG | SH3WS_WIND;

// The rain's target intensity (0..1): the precipitation level's 0, 0.5, 1, or a provider's (5B).
static float ModRainTarget(const SEnvMgr *m)
{
    return m->m_pRain ? m->m_pRain->m_fTargetIntensity : (float)m->m_nPrecipitation * 0.5f;
}

static void ModWeatherFill(SEnvMgr *m, SH3WeatherState *s)
{
    memset(s, 0, sizeof(*s));
    s->size = sizeof(*s);
    ModWeatherGet(m, &s->weather);
    s->precipIntensity = ModRainTarget(m);
    s->windSpeedNow = m->m_fStartWindSpeed;
    s->windHeadingNow = m->m_fStartWindHeading;
    s->minWindSpeed = m->m_fMinWindSpeed;
    s->maxWindSpeed = m->m_fMaxWindSpeed;
    s->lightning = m->m_pFlash && m->m_pFlash->m_bActive ? 1 : 0;
    for (int i = 0; i < 4; i++) {
        const EnvWaveParams &w = m->m_waves[i];
        SH3WaveSet &o = s->waves[i];
        o.windSpeed = w.m_fWindSpeed;
        memcpy(o.scale, w.m_vScale, sizeof(o.scale));
        memcpy(o.bumpScale, w.m_vBumpScale, sizeof(o.bumpScale));
        o.fresnel = w.m_fFresnelCoef;
        o.largeWavesHarmonics = w.m_nLargeWavesArmonics;
        o.largeWavesCoef = w.m_fLargeWavesCoef;
        o.seaSpeed = w.m_fSeaSpeed;
        o.reflIntensity = w.m_fReflIntensity;
        o.reflBias = w.m_fReflBias;
        o.windCoef = w.m_fWindCoef;
    }
}

static void ModWeatherClock(const SEnvMgr *m, sh3i32 *date, sh3i32 *time, double *lon, double *lat)
{
    *date = (m->m_date.m_nYear * 100 + m->m_date.m_nMonth) * 100 + m->m_date.m_nDay;
    *time = (m->m_date.m_nHour * 100 + m->m_date.m_nMinute) * 100 + m->m_date.m_nSecond;
    *lon = m->m_fLongitude * 57.29577951308232;
    *lat = m->m_fLatitude * 57.29577951308232;
}

static bool ModFinite(float v) { return _finite(v) != 0; }

// The provider's state with the game's rules (SetWeather's): clouds 0..2; precipitation 0..2 and only under rain
// clouds; fog in the cloud type's range and 3 while it rains; the winds at least 0, the headings in 0..360; a value
// that is not finite keeps the game's.  5B: SH3WS_FOG_IN_RAIN (with the fog, or kept from the provider's last fog)
// opens the rain clouds' fog range to 0..3 and drops the "3 while it rains"; SH3WS_PRECIP_INTENSITY sets the rain's
// target intensity and the level from it.  `start`: the start weather (Init) is there at once, as SEnvMgr::Init sets the
// mission's, not faded in.  Otherwise a target equal to the environment's changes nothing (step 3 WP5: so a provider
// that returns the game's weather leaves every value as the game set it, the ones that follow a target included:
// the cloud type, the rain's target intensity).
static float ModHeading(float h)            // (the game's own headings run 0..360, 360 included)
{
    return h < 0.0f || h > 360.0f ? h - (float)floor(h / 360.0f) * 360.0f : h;
}

static void ModWeatherApply(SEnvMgr *m, const SH3WeatherState &s, bool start)
{
    bool waves = false;
    int nowClouds = m->m_pClouds ? m->m_pClouds->m_nChangeToWeather : m->m_nCloudsType;
    bool intensity = (s.mask & SH3WS_PRECIP_INTENSITY) && ModFinite(s.precipIntensity);
    float target = !intensity ? 0.0f : s.precipIntensity < 0.0f ? 0.0f : s.precipIntensity > 1.0f ? 1.0f : s.precipIntensity;
    bool fogInRain = (((s.mask & SH3WS_FOG) ? s.mask : s_modLast.mask) & SH3WS_FOG_IN_RAIN) != 0;
    // a level without an intensity after the provider's intensity: the target goes back to the level's
    bool endIntensity = (s.mask & SH3WS_PRECIPITATION) && !intensity && (s_modLast.mask & SH3WS_PRECIP_INTENSITY);
    if ((s.mask & (SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_FOG | SH3WS_PRECIP_INTENSITY))
        && (start || ((s.mask & SH3WS_CLOUDS) && s.weather.clouds != nowClouds)
            || ((s.mask & SH3WS_PRECIPITATION) && s.weather.precipitation != m->m_nPrecipitation)
            || ((s.mask & SH3WS_FOG) && s.weather.fog != m->m_fog.m_nTarget)
            || (intensity && s.precipIntensity != ModRainTarget(m)) || endIntensity)) {   // (as given: 5B B7)
        int clouds = nowClouds;
        if (s.mask & SH3WS_CLOUDS)
            clouds = s.weather.clouds < 0 ? 0 : s.weather.clouds > 2 ? 2 : s.weather.clouds;
        int rain = m->m_nPrecipitation;
        if (s.mask & SH3WS_PRECIPITATION)
            rain = s.weather.precipitation < 0 ? 0 : s.weather.precipitation > 2 ? 2 : s.weather.precipitation;
        if (intensity)
            rain = target <= 0.0f ? 0 : target < 0.75f ? 1 : 2;
        if (clouds != 2)
            rain = 0;
        float rainTarget = intensity && rain ? target : (float)rain * 0.5f;
        int fog = (s.mask & SH3WS_FOG) ? s.weather.fog : m->m_fog.m_nTarget;
        int fmin, fmax;
        m->GetFogRange(clouds, &fmin, &fmax);
        if (fogInRain && clouds == 2)
            fmin = 0;
        fog = fog < fmin ? fmin : fog > fmax ? fmax : fog;
        if (rain && !fogInRain)
            fog = 3;
        if (start || clouds != nowClouds) {
            if (m->m_pClouds) {
                m->m_pClouds->m_nChangeToWeather = clouds;
                if (start)
                    m->m_pClouds->m_nCurrentWeather = clouds;
            }
            m->m_nCloudsType = clouds;
        }
        if (start || rain != m->m_nPrecipitation || ((intensity || endIntensity) && rainTarget != ModRainTarget(m))) {
            m->m_nPrecipitation = rain;
            if (m->m_pRain) {
                m->m_pRain->m_fTargetIntensity = rainTarget;
                if (start)
                    m->m_pRain->m_fIntensity = rainTarget;
            }
        }
        if (start && m->m_pRoot)
            EnvGameRoot(m->m_pRoot)->m_precipitation = rainTarget;
        m->m_fog.m_nTarget = fog;
        if (start) {
            m->m_fog.m_nCurrent = fog;
            m->m_nFogType = fog;
        }
        // the mission's copy, as the game's weather step keeps it (ENV_MISSION(m_nFog) = the fog target): the
        // mission's air patrols (MisFight: none above fog 1), the community patches' weather snapshot and meter
        if (m->m_pRoot && EnvGameRoot(m->m_pRoot)->m_mission)
            EnvGameRoot(m->m_pRoot)->m_mission->m_nFog = m->m_fog.m_nTarget;
    }
    if (s.mask & SH3WS_WIND) {              // (5B: a target equal to the environment's is left alone, as above)
        if (ModFinite(s.weather.windSpeed) && s.weather.windSpeed != m->m_fEndWindSpeed) {
            m->m_fEndWindSpeed = s.weather.windSpeed < 0.0f ? 0.0f : s.weather.windSpeed;
            if (m->m_bGenActive && m->m_fEndWindSpeed > 6.0f)    // near a port the game caps the target at 6 m/s
                m->m_fEndWindSpeed = 6.0f;  // after us: cap it here as well, so the next frame's targets compare equal
        }
        if (ModFinite(s.weather.windHeading) && s.weather.windHeading != m->m_fEndWindHeading)
            m->m_fEndWindHeading = ModHeading(s.weather.windHeading);
    }
    if (s.mask & SH3WS_WIND_LIMITS) {
        if (ModFinite(s.minWindSpeed) && ModFinite(s.maxWindSpeed) && s.minWindSpeed >= 0.0f
            && s.maxWindSpeed >= s.minWindSpeed) {
            s_modLimits = true;
            s_modMinWind = s.minWindSpeed;
            s_modMaxWind = s.maxWindSpeed;
        }
    }
    if (s_modLimits) {
        m->m_fMinWindSpeed = s_modMinWind;
        m->m_fMaxWindSpeed = s_modMaxWind;
    }
    if (s.mask & SH3WS_WIND_NOW) {
        if (ModFinite(s.windSpeedNow)) {
            float v = s.windSpeedNow < m->m_fMinWindSpeed ? m->m_fMinWindSpeed : s.windSpeedNow;
            m->m_fStartWindSpeed = v > m->m_fMaxWindSpeed ? m->m_fMaxWindSpeed : v;
            if (m->m_pClouds)
                m->m_pClouds->m_fWindSpeed = m->m_fStartWindSpeed;
            if (m->m_pRoot)
                EnvGameRoot(m->m_pRoot)->m_water.m_foam->m_wind = m->m_fStartWindSpeed;
        }
        if (ModFinite(s.windHeadingNow)) {
            m->m_fStartWindHeading = ModHeading(s.windHeadingNow);
            if (m->m_pClouds)
                m->m_pClouds->SetWindHeading(m->m_fStartWindHeading);
        }
        waves = true;                       // (UpdateWaves writes the sea's wind and the waves for the speed)
    }
    if (s.mask & SH3WS_LIGHTNING)
        s_modLightning = s.lightning ? 1 : 0;
    if ((s.mask & SH3WS_WAVES) && SH3ModWavesValid(s.waves)) {     // (sets the sea can't take: the game's stay)
        for (int i = 0; i < 4; i++) {
            const SH3WaveSet &w = s.waves[i];
            EnvWaveParams &o = m->m_waves[i];
            o.m_fWindSpeed = w.windSpeed;
            memcpy(o.m_vScale, w.scale, sizeof(o.m_vScale));
            memcpy(o.m_vBumpScale, w.bumpScale, sizeof(o.m_vBumpScale));
            o.m_fFresnelCoef = w.fresnel;
            o.m_nLargeWavesArmonics = w.largeWavesHarmonics;
            o.m_fLargeWavesCoef = w.largeWavesCoef;
            o.m_fSeaSpeed = w.seaSpeed;
            o.m_fReflIntensity = w.reflIntensity;
            o.m_fReflBias = w.reflBias;
            o.m_fWindCoef = w.windCoef;
        }
        waves = true;
    }
    if (waves)
        m->UpdateWaves(0.0f);               // the whole sea at once; a new harmonics count rebuilds it (m_sea.Init)
}

// What the provider has set stays its own: the target fields of s join s_modLast.  (5B: the fog-in-rain flag goes
// with the fog it came with, the intensity with the precipitation: a level or a fog without them ends them.)
static void ModWeatherKeep(const SH3WeatherState &s)
{
    if (s.mask & SH3WS_CLOUDS) s_modLast.weather.clouds = s.weather.clouds;
    if (s.mask & SH3WS_PRECIPITATION) {
        s_modLast.weather.precipitation = s.weather.precipitation;
        if (!(s.mask & SH3WS_PRECIP_INTENSITY))
            s_modLast.mask &= ~(sh3u32)SH3WS_PRECIP_INTENSITY;
    }
    if (s.mask & SH3WS_PRECIP_INTENSITY) {
        s_modLast.precipIntensity = s.precipIntensity;
        s_modLast.mask |= SH3WS_PRECIP_INTENSITY;
    }
    if (s.mask & SH3WS_FOG) {
        s_modLast.weather.fog = s.weather.fog;
        s_modLast.mask = (s_modLast.mask & ~(sh3u32)SH3WS_FOG_IN_RAIN) | (s.mask & SH3WS_FOG_IN_RAIN);
    }
    if (s.mask & SH3WS_WIND) {
        s_modLast.weather.windSpeed = s.weather.windSpeed;
        s_modLast.weather.windHeading = s.weather.windHeading;
    }
    s_modLast.mask |= s.mask & kModTargets;
}

static void ModWeatherCall(SEnvMgr *m, int call, const SH3WeatherCtx *ctx, bool start)
{
    SH3WeatherState s;
    ModWeatherFill(m, &s);
    if (SH3MOD_OVERRIDE(SH3OV_WEATHER, call, ctx, &s) != SH3MOD_OK)
        return;
    ModWeatherApply(m, s, start);
    ModWeatherKeep(s);
}

// Once per Animate, after the weather step (step: the game's own step ran in this frame; received: the weather came
// from a save being loaded or the multiplayer host; previous: the targets before the step).
static void ModWeatherFrame(SEnvMgr *m, float dt, bool step, bool received, const SH3Weather &previous)
{
    bool owned = SH3MOD_OWNED(SH3OV_WEATHER);
    bool init = s_modEnvInit == m;
    if (init)
        s_modEnvInit = 0;
    if (!owned && s_modOwned) {             // the claim ended (or a multiplayer mission): the game's weather again
        s_modOwned = false;
        s_modLimits = false;
        s_modLightning = -1;
        s_modLast.mask = 0;
    }
    bool started = false;
    if (owned) {
        if (!s_modOwned || init) {
            s_modOwned = true;
            s_modLast.mask = 0;
        }
        SH3Weather before;
        if (step)
            before = previous;
        else
            ModWeatherGet(m, &before);
        SH3WeatherCtx ctx;
        memset(&ctx, 0, sizeof(ctx));
        ctx.size = sizeof(ctx);
        ModWeatherGet(m, &ctx.game);
        ModWeatherClock(m, &ctx.date, &ctx.time, &ctx.lon, &ctx.lat);
        ctx.minWindSpeed = m->m_fMinWindSpeed;
        ctx.maxWindSpeed = m->m_fMaxWindSpeed;
        ctx.stormFactor = m->m_fStormFactor;
        ctx.nearLand = m->m_bGenActive ? 1 : 0;
        ctx.gamePrecipIntensity = ModRainTarget(m);
        if (init) {
            ctx.load = received ? 1 : 0;
            SH3WeatherState s;
            ModWeatherFill(m, &s);
            if (SH3MOD_OVERRIDE(SH3OV_WEATHER, SH3MOD_WEATHER_INIT, &ctx, &s) == SH3MOD_OK) {
                ModWeatherApply(m, s, true);
                ModWeatherKeep(s);
                started = true;
            }
        } else {
            ctx.gameDt = dt;
            ctx.gameStep = step ? 1 : 0;
            if (step && s_modLast.mask) {   // the game's step never shows: the provider's targets again
                SH3WeatherState again = s_modLast;
                ModWeatherApply(m, again, false);
            }
            ModWeatherCall(m, SH3MOD_WEATHER_UPDATE, &ctx, false);
        }
        SH3WeatherState pending;
        ModWeatherFill(m, &pending);
        if (SH3MOD_OVERRIDE(SH3OV_WEATHER, SH3MOD_WEATHER_PENDING, 0, &pending) == SH3MOD_OK) {
            ModWeatherApply(m, pending, init);
            ModWeatherKeep(pending);
        }
        if (s_modLimits) {                  // (RandomWeather set the season's limits again this frame)
            m->m_fMinWindSpeed = s_modMinWind;
            m->m_fMaxWindSpeed = s_modMaxWind;
        }
        if (!init && SH3MOD_DLL_LISTENING(SH3EV_WEATHER_CHANGED)) {
            SH3Weather now;
            ModWeatherGet(m, &now);
            if (memcmp(&now, &before, sizeof(now)))
                ModWeatherChanged(m, before, false);
        }
    }
    if (init && SH3MOD_DLL_LISTENING(SH3EV_ENV_INIT)) {
        SH3EvEnvInit ev;
        memset(&ev, 0, sizeof(ev));
        ev.size = sizeof(ev);
        ev.load = received ? 1 : 0;
        ModWeatherClock(m, &ev.date, &ev.time, &ev.lon, &ev.lat);
        ModWeatherGet(m, &ev.weather);
        ev.provider = started ? 1 : 0;
        SH3MOD_DLL_RAISE(SH3EV_ENV_INIT, &ev)
    }
}
STAB_SWITCH(FixSunDeclination, 1)
STAB_SWITCH(FixEnvDateAfterLoad, 1)
STAB_SWITCH(FixSeaWindDirection, 1)
extern unsigned int g_dwShipWakeColor;      // ShipWakeRender.cpp: the fast particle colours
extern unsigned int g_dwShipWakeColor2;

// FUNCTION: ENVSIM 0x10006130
EnvDate::EnvDate()
{
    m_nYear = 1900;
    m_nMonth = 1;
    m_nDay = 1;
    m_nHour = 0;
    m_nMinute = 0;
    m_nSecond = 0;
    m_nZone = 0;
}

extern int g_nDaysInMonth[12];      // .data 0x1001d078, defined in Clouds.cpp

// FUNCTION: ENVSIM 0x10006160
int EnvDate::DaysInMonth()
{
    int days = g_nDaysInMonth[m_nMonth - 1];
    if (m_nMonth == 2 && IsLeapYear())
        return 29;
    return days;
}

// FUNCTION: ENVSIM 0x100061b0
void EnvDate::NextDay()
{
    int days = DaysInMonth();
    if (++m_nDay > days) {
        m_nDay -= days;
        if (++m_nMonth > 12) {
            m_nYear++;
            m_nMonth -= 12;
        }
    }
}

// FUNCTION: ENVSIM 0x100061f0
void EnvDate::PrevDay()
{
    int day = --m_nDay;
    if (day < 1) {
        if (--m_nMonth < 1) {
            m_nMonth += 12;
            m_nYear--;
        }
        m_nDay = DaysInMonth() + day;
    }
}

// FUNCTION: ENVSIM 0x10006230
void EnvDate::SetTime(float seconds)
{
    m_nHour = (int)(seconds * (1.0f / 3600));
    float rest = seconds - m_nHour * 3600;
    m_nMinute = (int)(rest * (1.0f / 60));
    m_nSecond = (int)(rest - m_nMinute * 60);
}

// FUNCTION: ENVSIM 0x10006290
float EnvDate::GetTime()
{
    return m_nHour * 3600.0f + m_nMinute * 60.0f + m_nSecond;
}

// FUNCTION: ENVSIM 0x100062b0
double GreenwichSiderealTime(double t)
{
    double a = (((0.000387933 - t * (1.0 / 38710000.0)) * t + 36525.0 * 360.98564736629) * t + 280.46061837) * (PI / 180.0);
    return a - floor(a * (1.0 / (2 * PI))) * (2 * PI);
}

// FUNCTION: ENVSIM 0x10006300
void SphericalToCartesian(float a, float b, float r, float *out)
{
#if defined(_M_X64)
    // (X4, run_diff_x64.py: x86 multiplies the cosf / sinf result on the x87 stack at 53 bits and rounds once at the
    // store; the same products in double give x64 the x86 bits: cos a * cb is exact in double, then one rounding to
    // 53 bits and one to float, as on x86.  vs/x87_sites.py lists the x86 functions of this kind)
    float cb = cosf(b);
    out[0] = (float)((double)cosf(a) * cb * r);
    out[1] = sinf(b) * r;
    out[2] = (float)((double)sinf(a) * cb * r);
#else
    float cb = cosf(b);
    out[0] = cosf(a) * cb * r;
    out[1] = sinf(b) * r;
    out[2] = sinf(a) * cb * r;
#endif
}

// The bright-star catalogue (.data 0x1001d0a8, 500 records of 0x18): right ascension and
// declination in degrees and the visual magnitude; the position on the sky dome is computed
// (0x10007a00) and the magnitude turned into a brightness (0x10006de0).  The names are ours.
EnvStar g_Stars[500] = {
    {100.7283f, -16.663f, -1.46f},
    {95.7106f, -52.6675f, -0.72f},
    {213.3287f, 19.4142f, -0.04f},
    {218.9436f, -60.6202f, -0.01f},
    {278.8145f, 38.7399f, 0.03f},
    {78.2495f, 45.9436f, 0.08f},
    {78.0333f, -8.258f, 0.12f},
    {114.1614f, 5.3404f, 0.38f},
    {23.9664f, -57.4906f, 0.46f},
    {88.1161f, 7.3994f, 0.5f},
    {210.0679f, -60.1332f, 0.61f},
    {297.0933f, 8.7403f, 0.77f},
    {68.2628f, 16.4077f, 0.85f},
    {246.5839f, -26.323f, 0.96f},
    {200.6382f, -10.9015f, 0.98f},
    {115.5546f, 28.1479f, 1.14f},
    {343.7285f, -29.8899f, 1.16f},
    {191.1945f, -59.4158f, 1.25f},
    {309.9313f, 45.1009f, 1.25f},
    {185.9493f, -62.8224f, 1.33f},
    {218.9445f, -60.6205f, 1.33f},
    {151.4241f, 12.2124f, 1.35f},
    {104.1647f, -28.903f, 1.5f},
    {187.0952f, -56.8373f, 1.63f},
    {262.5524f, -37.0699f, 1.63f},
    {80.6118f, 6.3059f, 1.64f},
    {80.7825f, 28.5648f, 1.65f},
    {138.1589f, -69.5096f, 1.68f},
    {83.4186f, -1.2323f, 1.7f},
    {185.9518f, -62.8227f, 1.73f},
    {331.2755f, -47.2062f, 1.74f},
    {192.9612f, 56.2306f, 1.77f},
    {121.9977f, -47.1884f, 1.78f},
    {50.1858f, 49.6846f, 1.79f},
    {165.1614f, 62.0203f, 1.79f},
    {106.5893f, -26.3127f, 1.84f},
    {275.2124f, -34.412f, 1.85f},
    {125.3716f, -59.348f, 1.86f},
    {206.39f, 49.5621f, 1.86f},
    {263.4312f, -42.9681f, 1.87f},
    {88.9637f, 44.9447f, 1.9f},
    {250.8387f, -68.9395f, 1.92f},
    {98.7063f, 16.443f, 1.93f},
    {305.4266f, -56.8983f, 1.94f},
    {130.8311f, -54.5257f, 1.96f},
    {95.1241f, -17.9297f, 1.98f},
    {141.282f, -8.4405f, 1.98f},
    {112.85f, 31.9982f, 1.98f},
    {31.09f, 23.2251f, 2.0f},
    {239.3522f, 26.061f, 2.0f},
    {283.0415f, -26.3613f, 2.02f},
    {37.9545f, 89.2641f, 2.02f},
    {10.2735f, -18.2603f, 2.04f},
    {84.5584f, -1.9677f, 2.05f},
    {210.924f, -36.1321f, 2.06f},
    {86.3459f, -9.6861f, 2.06f},
    {1.4516f, 28.8124f, 2.06f},
    {16.7339f, 35.3545f, 2.06f},
    {263.1547f, 12.5918f, 2.08f},
    {222.6763f, 74.1555f, 2.08f},
    {339.9256f, -47.1468f, 2.1f},
    {46.2264f, 40.7645f, 2.12f},
    {176.6205f, 14.8498f, 2.14f},
    {189.683f, -48.6856f, 2.17f},
    {305.108f, 40.0957f, 2.2f},
    {136.5384f, -43.2297f, 2.21f},
    {82.3625f, -0.3346f, 2.23f},
    {233.1442f, 26.8806f, 2.23f},
    {268.8605f, 51.4937f, 2.23f},
    {9.4153f, 56.263f, 2.23f},
    {138.9374f, -59.0648f, 2.25f},
    {120.456f, -39.8613f, 2.25f},
    {30.2059f, 42.0902f, 2.26f},
    {200.4815f, 55.1855f, 2.27f},
    {1.638f, 58.8716f, 2.27f},
    {251.7197f, -34.2079f, 2.29f},
    {204.1755f, -53.2132f, 2.3f},
    {219.6477f, -47.1753f, 2.3f},
    {218.0797f, -41.9398f, 2.31f},
    {239.3428f, -22.4813f, 2.32f},
    {164.7115f, 56.6514f, 2.37f},
    {5.9579f, -42.5829f, 2.39f},
    {325.4329f, 9.645f, 2.39f},
    {264.7565f, -39.0066f, 2.41f},
    {345.3397f, 27.8132f, 2.42f},
    {256.8775f, -15.6633f, 2.43f},
    {177.8044f, 53.9728f, 2.44f},
    {319.3511f, 62.374f, 2.44f},
    {110.5289f, -29.2043f, 2.45f},
    {311.0525f, 33.7866f, 2.46f},
    {13.4187f, 60.4465f, 2.47f},
    {345.568f, 14.9354f, 2.49f},
    {140.1407f, -54.7965f, 2.5f},
    {44.9155f, 3.8938f, 2.53f},
    {208.101f, -47.0436f, 2.55f},
    {248.6005f, -10.4673f, 2.56f},
    {167.865f, 20.796f, 2.56f},
    {82.6307f, -17.8566f, 2.58f},
    {183.3054f, -17.2642f, 2.59f},
    {181.4385f, -50.4442f, 2.6f},
    {284.8576f, -29.9535f, 2.6f},
    {228.5766f, -9.2002f, 2.61f},
    {154.309f, 20.0932f, 2.61f},
    {240.631f, -19.6706f, 2.62f},
    {89.0785f, 37.2101f, 2.62f},
    {84.459f, -34.1f, 2.64f},
    {27.9695f, 20.563f, 2.64f},
    {187.9388f, -23.1212f, 2.65f},
    {235.4526f, 6.5822f, 2.65f},
    {223.8109f, -42.9344f, 2.68f},
    {208.0749f, 18.6426f, 2.68f},
    {20.6396f, 59.9756f, 2.68f},
    {188.5432f, -68.8605f, 2.69f},
    {161.1549f, -49.1561f, 2.69f},
    {261.8401f, -37.2584f, 2.69f},
    {73.4333f, 33.0886f, 2.69f},
    {108.8438f, -37.0066f, 2.7f},
    {274.4489f, -29.8516f, 2.7f},
    {220.6997f, 27.2843f, 2.7f},
    {295.9707f, 10.4902f, 2.72f},
    {242.9297f, -3.5692f, 2.74f},
    {245.8263f, 61.6277f, 2.74f},
    {199.4385f, -36.4503f, 2.75f},
    {222.0252f, -15.836f, 2.75f},
    {160.2915f, -64.132f, 2.76f},
    {83.2464f, -5.9413f, 2.77f},
    {265.2498f, 4.5888f, 2.77f},
    {247.0156f, 21.5972f, 2.77f},
    {232.9498f, -41.0008f, 2.78f},
    {76.3461f, -5.1507f, 2.79f},
    {262.3247f, 52.3378f, 2.79f},
    {5.932f, -77.5309f, 2.8f},
    {183.1182f, -58.471f, 2.8f},
    {276.2202f, -25.4537f, 2.81f},
    {121.3519f, -24.1582f, 2.81f},
    {249.8422f, 31.6978f, 2.81f},
    {248.1913f, -28.1145f, 2.82f},
    {194.9178f, 11.2277f, 2.83f},
    {2.6646f, 14.9057f, 2.83f},
    {81.5251f, -20.7992f, 2.84f},
    {237.6731f, -63.284f, 2.85f},
    {260.2843f, -55.4855f, 2.85f},
    {57.7457f, 31.7367f, 2.85f},
    {29.3066f, -61.812f, 2.86f},
    {333.7717f, -60.5104f, 2.86f},
    {326.0743f, -16.3591f, 2.87f},
    {56.1272f, 23.9514f, 2.87f},
    {295.8536f, 45.0086f, 2.87f},
    {94.9845f, 22.5396f, 2.88f},
    {112.85f, 31.9985f, 2.88f},
    {228.5502f, -68.4973f, 2.89f},
    {238.9552f, -25.9722f, 2.89f},
    {244.5359f, -25.4748f, 2.89f},
    {286.6975f, -21.1053f, 2.89f},
    {58.6229f, 39.8671f, 2.89f},
    {111.1089f, 8.3912f, 2.9f},
    {193.4188f, 38.5887f, 2.9f},
    {322.232f, -5.7921f, 2.91f},
    {102.1745f, -50.5553f, 2.93f},
    {45.29f, 53.3122f, 2.93f},
    {340.1636f, 29.9591f, 2.94f},
    {261.9924f, -49.8396f, 2.95f},
    {186.8154f, -16.2394f, 2.95f},
    {58.9246f, -13.6511f, 2.95f},
    {330.804f, -0.5634f, 2.96f},
    {145.7536f, 24.0052f, 2.98f},
    {100.2139f, 25.1823f, 2.98f},
    {270.6479f, -30.4293f, 2.99f},
    {285.7776f, 13.7863f, 2.99f},
    {74.5937f, 43.7515f, 2.99f},
    {199.0504f, -22.9091f, 3.0f},
    {181.8861f, -22.3416f, 3.0f},
    {83.6637f, 21.1136f, 3.0f},
    {31.6423f, 34.7513f, 3.0f},
    {146.4629f, -64.8395f, 3.01f},
    {327.7285f, -37.6014f, 3.01f},
    {166.7137f, 44.7698f, 3.01f},
    {54.8391f, 47.629f, 3.01f},
    {94.5982f, -30.0399f, 3.02f},
    {105.2339f, -23.759f, 3.02f},
    {266.0213f, -40.1097f, 3.03f},
    {217.514f, 38.5283f, 3.03f},
    {206.6481f, -42.2259f, 3.04f},
    {34.2041f, -3.2068f, 3.04f},
    {190.7967f, -67.835f, 3.05f},
    {154.8377f, 41.7521f, 3.05f},
    {230.1821f, 71.834f, 3.05f},
    {288.1401f, 67.575f, 3.07f},
    {252.1192f, -37.964f, 3.08f},
    {304.5515f, -14.9407f, 3.08f},
    {292.1759f, 27.8535f, 3.08f},
    {308.5156f, -47.4664f, 3.11f},
    {273.5583f, -36.781f, 3.11f},
    {161.7902f, -15.9287f, 3.11f},
    {133.1864f, 6.1372f, 3.11f},
    {87.2997f, -35.7804f, 3.12f},
    {173.3647f, -62.743f, 3.13f},
    {142.4244f, -56.8132f, 3.13f},
    {253.618f, -55.9141f, 3.13f},
    {223.9743f, -41.9052f, 3.13f},
    {139.4999f, 34.6053f, 3.13f},
    {258.2436f, 24.8946f, 3.14f},
    {133.939f, 48.2363f, 3.14f},
    {258.3252f, 36.8644f, 3.16f},
    {99.0575f, -43.1514f, 3.17f},
    {280.6341f, -27.0441f, 3.17f},
    {75.7515f, 41.168f, 3.17f},
    {142.3597f, 51.8988f, 3.17f},
    {257.158f, 65.7765f, 3.17f},
    {219.6038f, -64.7624f, 3.19f},
    {75.8362f, -22.438f, 3.19f},
    {71.7872f, 6.876f, 3.19f},
    {253.8207f, 9.4512f, 3.2f},
    {317.7015f, 30.0202f, 3.2f},
    {266.614f, -37.029f, 3.21f},
    {354.3145f, 77.3555f, 3.21f},
    {229.5198f, -40.4683f, 3.22f},
    {302.1818f, -0.971f, 3.23f},
    {322.0058f, 70.3413f, 3.23f},
    {57.0002f, -74.391f, 3.24f},
    {44.0903f, -40.5039f, 3.24f},
    {243.9193f, -4.5716f, 3.24f},
    {284.2677f, 32.6197f, 3.24f},
    {111.9094f, -43.1966f, 3.25f},
    {274.6726f, -2.9232f, 3.26f},
    {101.9174f, -61.8836f, 3.27f},
    {68.2295f, -55.1477f, 3.27f},
    {210.8801f, -26.4445f, 3.27f},
    {259.734f, -24.9517f, 3.27f},
    {342.9989f, -16.0875f, 3.27f},
    {9.1641f, 30.5864f, 3.27f},
    {92.9634f, 22.5229f, 3.28f},
    {225.2832f, -25.0874f, 3.29f},
    {230.9529f, 59.1409f, 3.29f},
    {15.9632f, -46.9859f, 3.31f},
    {77.6715f, -16.2637f, 3.31f},
    {183.2427f, 57.3102f, 3.31f},
    {153.1363f, -69.7894f, 3.32f},
    {157.5597f, -61.4275f, 3.32f},
    {285.9539f, -27.7489f, 3.32f},
    {257.1421f, -43.1793f, 3.33f},
    {260.2947f, -56.333f, 3.34f},
    {116.7977f, -24.7331f, 3.34f},
    {269.0679f, -9.7708f, 3.34f},
    {167.9035f, 15.7019f, 3.34f},
    {63.4453f, -62.598f, 3.35f},
    {332.2793f, 57.9543f, 3.35f},
    {80.4901f, -2.4414f, 3.36f},
    {290.7477f, 3.0147f, 3.36f},
    {100.6192f, 12.9485f, 3.36f},
    {126.5281f, 60.8857f, 3.36f},
    {229.8186f, -44.5114f, 3.37f},
    {203.0317f, -0.3403f, 3.37f},
    {193.2642f, 3.6681f, 3.38f},
    {131.0297f, 6.6028f, 3.38f},
    {27.6942f, 63.4247f, 3.38f},
    {45.4932f, 38.6466f, 3.39f},
    {153.852f, -61.0818f, 3.4f},
    {339.7426f, 10.5698f, 3.4f},
    {66.4523f, 15.7612f, 3.4f},
    {227.1673f, -51.9115f, 3.41f},
    {21.5485f, -43.5768f, 3.41f},
    {206.6234f, -41.4397f, 3.41f},
    {239.1998f, -38.2561f, 3.41f},
    {27.5562f, 29.333f, 3.41f},
    {310.1183f, -66.3846f, 3.42f},
    {266.1198f, 27.7382f, 3.42f},
    {311.0714f, 61.6556f, 3.43f},
    {137.4121f, -58.7614f, 3.44f},
    {285.8983f, -4.9603f, 3.44f},
    {153.4784f, 23.667f, 3.44f},
    {11.5435f, 57.5436f, 3.44f},
    {16.5214f, -10.4487f, 3.45f},
    {282.0581f, 33.3035f, 3.45f},
    {153.5192f, 43.1643f, 3.45f},
    {118.876f, -52.8471f, 3.47f},
    {104.9312f, -27.8619f, 3.47f},
    {40.1744f, 3.0242f, 3.47f},
    {59.4764f, 12.3504f, 3.47f},
    {299.1339f, 19.3555f, 3.47f},
    {228.3728f, 33.4986f, 3.47f},
    {258.0914f, 14.4463f, 3.48f},
    {341.8989f, 24.3367f, 3.48f},
    {168.945f, 33.3676f, 3.48f},
    {341.3887f, -51.5814f, 3.49f},
    {25.4111f, -16.1883f, 3.5f},
    {225.0146f, 40.5864f, 3.5f},
    {275.8161f, -45.9988f, 3.51f},
    {283.6873f, -21.1743f, 3.51f},
    {123.4504f, 9.3403f, 3.52f},
    {144.6187f, 10.1201f, 3.52f},
    {151.1524f, 17.0073f, 3.52f},
    {341.971f, 65.9357f, 3.52f},
    {236.7505f, -3.279f, 3.53f},
    {331.9231f, 5.9515f, 3.53f},
    {66.4249f, 19.0706f, 3.53f},
    {109.2842f, 22.0758f, 3.53f},
    {250.2956f, 39.015f, 3.53f},
    {148.7759f, -54.3291f, 3.54f},
    {172.6309f, -31.5815f, 3.54f},
    {263.6797f, -15.3697f, 3.54f},
    {55.2112f, -9.921f, 3.54f},
    {83.0956f, 9.9024f, 3.54f},
    {214.0473f, -45.8282f, 3.55f},
    {86.1716f, -14.8392f, 3.55f},
    {301.0021f, -66.3278f, 3.56f},
    {33.683f, -51.7433f, 3.56f},
    {229.6549f, -36.0826f, 3.56f},
    {64.0013f, -33.9194f, 3.56f},
    {169.2079f, -14.5049f, 3.56f},
    {4.2198f, -9.1014f, 3.56f},
    {252.2355f, -37.9345f, 3.57f},
    {303.8214f, -12.7011f, 3.57f},
    {115.357f, 24.5189f, 3.57f},
    {23.7291f, 48.3744f, 3.57f},
    {275.5139f, 72.7066f, 3.57f},
    {233.4957f, -27.9709f, 3.58f},
    {108.8044f, 16.6316f, 3.58f},
    {217.4169f, 30.5916f, 3.58f},
    {184.657f, -60.1237f, 3.59f},
    {142.1786f, -40.246f, 3.6f},
    {85.59f, -22.4685f, 3.6f},
    {20.3795f, -8.4438f, 3.6f},
    {78.7939f, -6.8971f, 3.6f},
    {50.5287f, 8.8532f, 3.6f},
    {102.3735f, 34.0227f, 3.6f},
    {135.0545f, 47.3551f, 3.6f},
    {115.8678f, -37.8462f, 3.61f},
    {152.0344f, -12.1076f, 3.61f},
    {177.0326f, 2.0428f, 3.61f},
    {194.7111f, -71.2802f, 3.62f},
    {265.205f, -64.7036f, 3.62f},
    {261.6431f, -60.6461f, 3.62f},
    {129.7145f, -52.7434f, 3.62f},
    {252.7623f, -42.2809f, 3.62f},
    {22.2012f, 15.0888f, 3.62f},
    {344.9042f, 42.0571f, 3.62f},
    {308.8026f, 14.4198f, 3.63f},
    {56.5461f, 23.9014f, 3.63f},
    {41.7594f, 27.0542f, 3.63f},
    {175.8051f, -66.4509f, 3.64f},
    {312.7301f, -58.6448f, 3.65f},
    {189.7732f, -1.1754f, 3.65f},
    {64.2377f, 15.5081f, 3.65f},
    {210.7561f, 64.6145f, 3.65f},
    {270.6843f, -50.0973f, 3.66f},
    {233.8945f, -29.6153f, 3.66f},
    {346.6966f, -21.4438f, 3.66f},
    {8.5435f, 53.622f, 3.66f},
    {235.9705f, 15.5765f, 3.67f},
    {141.9056f, 63.2824f, 3.67f},
    {130.395f, -33.0051f, 3.68f},
    {324.3336f, -16.8894f, 3.68f},
    {189.7732f, -1.1754f, 3.68f},
    {231.4384f, 29.2783f, 3.68f},
    {145.9679f, -62.2766f, 3.69f},
    {49.3235f, -21.9382f, 3.69f},
    {348.6534f, 3.009f, 3.69f},
    {72.1352f, 5.5212f, 3.69f},
    {28.5187f, -51.853f, 3.7f},
    {55.4754f, 23.9571f, 3.7f},
    {268.9563f, 29.2517f, 3.7f},
    {88.5308f, -14.1736f, 3.71f},
    {237.0821f, 4.6278f, 3.71f},
    {298.2147f, 6.2738f, 3.71f},
    {175.8513f, 48.0571f, 3.71f},
    {220.9277f, 2.1021f, 3.72f},
    {72.9111f, 2.3603f, 3.72f},
    {318.2011f, 37.8373f, 3.72f},
    {315.7777f, 43.7276f, 3.72f},
    {88.854f, 54.2817f, 3.72f},
    {117.6238f, -40.4459f, 3.73f},
    {27.248f, -10.5818f, 3.73f},
    {52.6291f, -9.6262f, 3.73f},
    {271.2436f, 9.5564f, 3.73f},
    {320.9538f, -22.6287f, 3.74f},
    {342.5019f, -7.8457f, 3.74f},
    {51.1149f, 9.5594f, 3.74f},
    {135.6061f, -46.8981f, 3.75f},
    {266.3457f, 2.7234f, 3.75f},
    {244.9273f, 19.2698f, 3.75f},
    {74.7447f, 41.0047f, 3.75f},
    {268.1676f, 56.8811f, 3.75f},
    {336.8277f, 58.159f, 3.75f},
    {236.0146f, 77.7944f, 3.751f},
    {244.3761f, 75.7553f, 3.753f},
    {251.4926f, 82.0372f, 3.755f},
    {263.0541f, 86.5864f, 3.757f},
    {324.0024f, -77.6172f, 3.76f},
    {83.2972f, -62.522f, 3.76f},
    {251.3652f, -58.9549f, 3.76f},
    {65.0134f, 17.4265f, 3.76f},
    {331.1748f, 25.1005f, 3.76f},
    {41.7584f, 55.6895f, 3.76f},
    {126.2987f, -65.9719f, 3.77f},
    {285.423f, -21.8175f, 3.77f},
    {311.2432f, -9.6806f, 3.77f},
    {309.3296f, 15.7344f, 3.77f},
    {55.4466f, 42.4225f, 3.77f},
    {337.3094f, 50.0253f, 3.77f},
    {288.9881f, 53.2774f, 3.77f},
    {107.2961f, -70.4164f, 3.78f},
    {162.8659f, -58.5869f, 3.78f},
    {105.2857f, 20.6454f, 3.79f},
    {110.6538f, 27.898f, 3.79f},
    {303.0139f, 46.589f, 3.79f},
    {292.1113f, 51.6242f, 3.79f},
    {233.1016f, 10.7034f, 3.8f},
    {233.1016f, 10.7051f, 3.8f},
    {154.3103f, 20.0921f, 3.8f},
    {46.5318f, 44.6673f, 3.8f},
    {264.5126f, 46.0321f, 3.8f},
    {146.8551f, 59.2728f, 3.8f},
    {87.2959f, -20.891f, 3.81f},
    {155.9155f, -16.5817f, 3.81f},
    {84.0587f, -2.6273f, 3.81f},
    {156.5093f, -58.4836f, 3.82f},
    {68.4003f, -30.6636f, 3.82f},
    {247.0967f, 2.0908f, 3.82f},
    {296.2895f, 18.4097f, 3.82f},
    {138.9344f, 37.0135f, 3.82f},
    {353.7805f, 46.1813f, 3.82f},
    {220.3872f, -78.8351f, 3.83f},
    {208.805f, -41.8578f, 3.83f},
    {271.3977f, 28.7545f, 3.83f},
    {55.2941f, 32.1315f, 3.83f},
    {162.6316f, 34.4811f, 3.83f},
    {297.091f, 70.1412f, 3.83f},
    {133.4781f, -60.4526f, 3.84f},
    {158.7956f, -47.9658f, 3.84f},
    {129.7414f, -46.4701f, 3.84f},
    {334.7703f, -1.6397f, 3.84f},
    {66.4302f, 15.8525f, 3.84f},
    {275.3944f, 21.7423f, 3.84f},
    {235.1587f, 26.4535f, 3.84f},
    {172.1129f, 69.607f, 3.84f},
    {55.9019f, -64.9628f, 3.85f},
    {242.7176f, -63.5604f, 3.85f},
    {86.5248f, -51.0826f, 3.85f},
    {153.1556f, -41.873f, 3.85f},
    {95.0706f, -33.4107f, 3.85f},
    {108.1953f, -26.6847f, 3.85f},
    {278.1208f, -8.2852f, 3.85f},
    {157.5449f, 9.5645f, 3.85f},
    {238.5397f, 15.8057f, 3.85f},
    {188.7357f, -48.2662f, 3.86f},
    {63.0865f, -42.4196f, 3.86f},
    {272.693f, -21.0738f, 3.86f},
    {268.6342f, 37.2561f, 3.86f},
    {187.3612f, -71.8572f, 3.87f},
    {227.1097f, -48.5498f, 3.87f},
    {208.8946f, -44.5608f, 3.87f},
    {82.3591f, -35.5065f, 3.87f},
    {47.4919f, -29.1741f, 3.87f},
    {103.0138f, -24.12f, 3.87f},
    {68.9709f, -14.4025f, 3.87f},
    {55.7118f, 24.2125f, 3.87f},
    {13.4949f, 38.2292f, 3.87f},
    {187.8375f, 70.0638f, 3.87f},
    {1.7224f, -46.0257f, 3.88f},
    {202.0337f, -39.1501f, 3.88f},
    {238.4477f, -29.0701f, 3.88f},
    {220.1067f, -5.4465f, 3.88f},
    {137.9428f, 2.5219f, 3.88f},
    {147.4776f, 26.2425f, 3.88f},
    {246.4191f, -78.7901f, 3.89f},
    {169.6787f, -54.2169f, 3.89f},
    {43.4969f, -9.099f, 3.89f},
    {184.3358f, -0.3895f, 3.89f},
    {298.6067f, 34.9491f, 3.89f},
    {244.5583f, 46.432f, 3.89f},
    {346.8869f, -45.5182f, 3.9f},
    {125.7894f, -3.7424f, 3.9f},
    {297.4816f, 0.8757f, 3.9f},
    {166.6115f, -58.7038f, 3.91f},
    {186.3307f, -49.954f, 3.91f},
    {131.0826f, -45.8579f, 3.91f},
    {233.1821f, -14.624f, 3.91f},
    {144.3264f, -0.9158f, 3.91f},
    {60.1234f, 5.8519f, 3.91f},
    {16.5724f, -55.5123f, 3.92f},
    {318.3316f, 5.0389f, 3.92f},
    {254.5929f, 30.9992f, 3.92f},
    {289.6931f, -17.9427f, 3.93f},
    {114.7132f, -9.4335f, 3.93f},
    {68.4543f, -3.4533f, 3.93f},
    {5.9392f, -43.9568f, 3.94f},
    {170.3321f, 10.8038f, 3.94f},
    {130.4612f, 18.3361f, 3.94f},
    {313.8268f, 40.9737f, 3.94f},
    {115.614f, -72.4861f, 3.95f},
    {22.296f, -49.3299f, 3.95f},
    {236.9434f, -33.477f, 3.95f},
    {98.6261f, -19.2128f, 3.95f},
    {341.0308f, 23.3019f, 3.95f},
    {42.6746f, 52.5594f, 3.95f},
    {200.4853f, 55.1819f, 3.95f},
    {298.7155f, -73.0474f, 3.96f},
    {182.2561f, -52.0905f, 3.96f},
    {89.4039f, -42.8173f, 3.96f},
};

// Delta T (TT - UT) in seconds for the years 1620-1998 in steps of two (.data 0x1001ff88, used
// by DeltaT 0x10006340).  The name is ours.
signed char g_DeltaT[190] = {
    121, 112, 103, 95, 88, 82, 77, 72, 68, 63, 60, 56, 53, 51, 48, 46, 44, 42, 40, 38,
    35, 33, 31, 29, 26, 24, 22, 20, 18, 16, 14, 12, 11, 10, 9, 8, 7, 7, 7, 7,
    7, 7, 8, 8, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11,
    11, 11, 12, 12, 12, 12, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15, 15, 16, 16,
    16, 16, 16, 16, 16, 16, 15, 15, 14, 13, 13, 13, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 11, 10, 9, 8, 7, 6, 6, 5, 5, 5, 6, 6, 6, 7, 7, 7, 7, 8, 8,
    8, 7, 6, 5, 3, 1, -1, -3, -4, -5, -6, -5, -6, -6, -6, -6, -6, -7, -6, -5,
    -3, 0, 3, 5, 8, 10, 13, 16, 18, 20, 21, 22, 24, 24, 24, 24, 24, 24, 24, 24,
    24, 25, 26, 27, 28, 29, 30, 31, 31, 32, 33, 34, 35, 37, 38, 40, 42, 45, 47, 49,
    51, 52, 54, 55, 56, 57, 58, 60, 62, 63,
};

int g_n10020048 = 1;                // .data 0x10020048 (0x1000d8c0)
float g_f1002004c = 111319.484f;      // .data 0x1002004c (0x1000cdf0): metres per degree of latitude

// The astronomy of the sky: sun, moon and star positions for a date, time and place (Meeus,
// Astronomical Algorithms).  Every function name is ours (no symbols); the bodies follow the
// binary.  T is in Julian centuries from J2000.0.
#define ENV_DEG 0.017453292f
#define ENV_DEGD 0.017453291681077746     // the double the astronomy multiplies by (0x10016fd0)
// Delta T = TT - UT in seconds (Espenak's polynomials outside the table)
// FUNCTION: ENVSIM 0x10006340
double DeltaT(double t)
{
    double y = t * 100.0 + 2000.0;
    double t2 = t * t;
    if (y < 948.0)
        return 44.1 * t2 + 497.0 * t + 2177.0;
    if ((y < 948.0 || y > 1620.0) && y <= 2000.0) {
        int i = ((int)y - 1620) / 2;
        if (i < 0)
            return g_DeltaT[0];
        if (i > 189)
            i = 189;
        return g_DeltaT[i];
    }
    return (t + 1.0) * 102.0 + 25.3 * t2;
}

// The moon's longitude periodic terms (sum of l, degrees; Meeus, Astronomical Algorithms ch. 47),
// D, M, M', F in radians, E the eccentricity factor.  Transcribed in the binary's evaluation
// order (re/archive/tools/res_x87.py).
// FUNCTION: ENVSIM 0x10006420
double MoonLongitudeTerms(double D, double M, double Mp, double F, double E, double E2)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!MoonLongitudeTerms").D(0, D).D(2, M).D(4, Mp).D(6, F).D(8, E).D(10, E2));
    double t1 = (D + D) - M;
    double t2 = (D + D) + Mp;
    double t3 = (D + D) - Mp;
    double t4 = F + F;
    double t5 = D * 4.0;
    double t6 = Mp * 3.0;
    double t7 = (D + D) + M;
    double t8 = D + M;
    double t9 = M + M;
    double t10 = (D + D)
        - (M + M);
    double t11 = t5 - M;
    double t12 = D * 3.0;
    return (((((((((((sin(t7 - (Mp + Mp))) * 0.000691)
        + ((sin(t1 - t4)) * 0.000596)) * E)
        - ((((sin((t9 + (D + D)) - Mp)) * 0.0007)
        + ((sin(t9 - Mp)) * 0.000713)) * E2))
        + ((((((((((((((((((((sin(t1 - Mp)) * 0.057066)
        + ((sin(t1)) * 0.045758)) * E)
        + ((sin((D + D)
        - (Mp + Mp))) * 0.058793))
        + ((sin(t2)) * 0.053322))
        - (((sin(M - Mp)) * E) * 0.040923))
        - ((sin(D)) * 0.03472))
        + (((((((sin(Mp)) * 6.288774)
        + ((sin(Mp + Mp)) * 0.213618))
        + ((sin(t3)) * 1.274027))
        + ((sin(D + D)) * 0.658314))
        - (((sin(M)) * E) * 0.185116))
        - ((sin(t4)) * 0.114332)))
        + ((((sin((D + D) - t4)) * 0.015327)
        - (((sin(M + Mp)) * E) * 0.030383))
        - ((sin(t4 + Mp)) * 0.012528)))
        + ((sin(t5 - Mp)) * 0.010675))
        + ((sin(Mp - t4)) * 0.01098))
        + ((sin(t6)) * 0.010034))
        + (((((sin(t5 - (Mp + Mp))) * 0.008548)
        - (((sin(t7 - Mp)) * E) * 0.007888))
        - (((sin(t7)) * E) * 0.006766))
        - ((sin(D - Mp)) * 0.005163)))
        + ((((sin(t1 + Mp)) * 0.004036)
        + ((sin(t8)) * 0.004987)) * E))
        + ((((((sin((D + D) - t6)) * 0.003665)
        + ((sin((Mp + Mp)
        + (D + D))) * 0.003994))
        + ((sin(t5)) * 0.003861))
        - (((sin(M - (Mp + Mp))) * E) * 0.002689))
        - ((sin(t4 + t3)) * 0.002602)))
        + (((sin(t1 - (Mp + Mp))) * E) * 0.00239))
        + ((((((((sin(t10)) * E2) * 0.002236)
        - ((sin(D + Mp)) * 0.002348))
        - (((sin((Mp + Mp) + M)) * E) * 0.00212))
        - (((sin(t9)) * E2) * 0.002069))
        + (((sin(t10 - Mp)) * E2) * 0.002048))
        - ((sin(t2 - t4)) * 0.001773)))
        + (((((((sin(t11 - Mp)) * E) * 0.001215)
        - ((sin(t4 + (D + D))) * 0.001595))
        - ((sin(t4 + (Mp + Mp))) * 0.00111))
        - ((sin(t12 - Mp)) * 0.000892))
        - (((sin(t7 + Mp)) * E) * 0.00081)))
        + (((sin(t11 - (Mp + Mp))) * E) * 0.000759)))
        + ((sin(t5 + Mp)) * 0.000549))
        + ((sin(Mp * 4.0)) * 0.000537))
        + ((((((((sin(t11)) * E) * 0.00052)
        - ((sin(D - (Mp + Mp))) * 0.000487))
        - (((sin(t7 - t4)) * E) * 0.000399))
        - ((sin((Mp + Mp) - t4)) * 0.000381))
        + (((sin(t8 + Mp)) * E) * 0.000351))
        - ((sin(t12 - (Mp + Mp))) * 0.00034)))
        + (((((sin((Mp + Mp) + t1)) * E) * 0.000327)
        + ((sin(t5 - t6)) * 0.00033))
        - (((sin(t9 + Mp)) * E2) * 0.000323)))
        + (((sin(t8 - Mp)) * E) * 0.000299))
        + ((sin(t6 + (D + D))) * 0.000294);
}
// The moon's latitude periodic terms (sum of b, degrees; Meeus ch. 47); transcribed as above.
// FUNCTION: ENVSIM 0x10006890
double MoonLatitudeTerms(double D, double M, double Mp, double F, double E, double E2)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!MoonLatitudeTerms").D(0, D).D(2, M).D(4, Mp).D(6, F).D(8, E).D(10, E2));
    double t1 = (D + D) - Mp;
    double t2 = Mp + Mp;
    double t3 = (D + D)
        - (Mp + Mp);
    double t4 = (D + D) - M;
    double t5 = (D + D) + Mp;
    double t6 = t4 - Mp;
    double t7 = (D + D) + M;
    double t8 = M - Mp;
    double t9 = D * 4.0;
    double t10 = (D * 4.0) - Mp;
    double t11 = 3.0 * F;
    double t12 = M + Mp;
    double t13 = Mp * 3.0;
    double t14 = t9 - t2;
    double t15 = t2 + (D + D);
    double t16 = t4 + Mp;
    double t17 = t7 - Mp;
    double t18 = (D + D)
        - (M + M);
    double t19 = D + M;
    double t20 = D + Mp;
    double t21 = t9 - M;
    return (((((((((((((((((((((sin(t4 + F)) * 0.002211)
        + ((sin(t6 - F)) * 0.002065))
        + ((sin(t6 + F)) * 0.002463)) * E)
        + (((sin(t5 + F)) * 0.0042)
        - (((sin(t7 - F)) * E) * 0.003359)))
        - (((sin(t8 - F)) * E) * 0.00187))
        + (((((((((((((sin(t1 + F)) * 0.055413)
        + ((sin(Mp + F)) * 0.280602))
        + ((sin((D + D) - F)) * 0.173237))
        + ((sin(Mp - F)) * 0.277693))
        + ((sin(t1 - F)) * 0.046271))
        + ((sin(F)) * 5.128122))
        + (((sin(t4 - F)) * E) * 0.008216))
        + ((sin(t5 - F)) * 0.009266))
        + ((sin(t2 - F)) * 0.008822))
        + ((sin((D + D) + F)) * 0.032573))
        + ((sin(t3 - F)) * 0.004324))
        + ((sin(t2 + F)) * 0.017198)))
        + (((((((sin(t10 - F)) * 0.001828)
        - (((sin(M + F)) * E) * 0.001794))
        - ((sin(t11)) * 0.001749))
        - (((sin(t8 + F)) * E) * 0.001565))
        - ((sin(D + F)) * 0.001491))
        - (((sin(t12 + F)) * E) * 0.001475)))
        + (((sin(t13 + F)) * 0.001107)
        - (((((sin(t12 - F)) * 0.00141)
        + ((sin(M - F)) * 0.001344)) * E)
        + ((sin(D - F)) * 0.001335))))
        + ((sin(t10 + F)) * 0.000833))
        + ((sin(t9 - F)) * 0.001021))
        + ((((((((sin(t16 - F)) * E) * 0.000491)
        + ((sin(Mp - t11)) * 0.000777))
        + ((sin(t14 + F)) * 0.000671))
        + ((sin((D + D) - t11)) * 0.000607))
        + ((sin(t15 - F)) * 0.000596))
        - ((sin(t3 + F)) * 0.000451)))
        + ((((((sin(((D + D) - t13) - F)) * 0.000421)
        + ((sin(t15 + F)) * 0.000422))
        + ((sin(t13 - F)) * 0.000439))
        - (((sin(t17 + F)) * E) * 0.000366))
        - (((sin(t7 + F)) * E) * 0.000351)))
        + ((sin(t9 + F)) * 0.000331))
        + ((((((sin(t18 - F)) * E2) * 0.000302)
        + (((sin(t16 + F)) * E) * 0.000315))
        - ((sin(t11 + Mp)) * 0.000283))
        - (((sin((t7 + Mp) - F)) * E) * 0.000229)))
        + ((((sin(t19 - F))
        + (sin(t19 + F))) * E) * 0.000223))
        + (((((sin((t4 - t2) - F)) * E) * 0.000181)
        - (((((sin((M - t2) - F))
        + (sin(t17 - F))) * E) * 0.00022)
        + ((sin(t20 + F)) * 0.000185)))
        - (((sin((t2 + M) + F)) * E) * 0.000177)))
        + ((sin(t14 - F)) * 0.000176))
        + ((((((sin((t21 - Mp) - F)) * E) * 0.000166)
        - ((sin(t20 - F)) * 0.000164))
        + ((sin((t9 + Mp) - F)) * 0.000132))
        - ((sin((D - Mp) - F)) * 0.000119)))
        + (((sin(t18 + F)) * E2) * 0.000107))
        + (((sin(t21 - F)) * E) * 0.000115);
}

// The stars' brightness from their magnitude (0x10006de0, called once)
// FUNCTION: ENVSIM 0x10006de0
void InitStarBrightness()
{
    float first = g_Stars[0].m_fMag;
    double inv = 1.0f / exp(g_Stars[499].m_fMag - first);
    for (int i = 0; i < 500; i++)
        g_Stars[i].m_fMag = (float)(1.0f - exp(g_Stars[i].m_fMag - first) * inv);
}

static inline void InitStarPoint(sPoint &p)
{
    p.x = 0;
    p.y = 0;
    p.z = 0;
    p.r = 1.0f;
    p.g = 1.0f;
    p.b = 1.0f;
    p.a = 1.0f;
    p.u = 0;
    p.v = 0;
    p.su = 0;
    p.sv = 0;
    memset(p.uv23, 0, sizeof(p.uv23));
}

// Draws the stars above the horizon as small twinkling crosses
// FUNCTION: ENVSIM 0x10006e50
bool DrawStars(sCamera *cam, float scale, float daylight)
{
    if (daylight == 1.0f)
        return false;
    sPoint p0, p1, p2, p3;
    InitStarPoint(p0);
    float k = (1.0f - daylight) * cam->scaleX * scale * 3.0f / (float)(cam->viewportRight - cam->viewportLeft);
    InitStarPoint(p1);
    InitStarPoint(p2);
    InitStarPoint(p3);
    sPoint *list[4];
    list[0] = &p0;
    list[1] = &p1;
    list[2] = &p2;
    list[3] = &p3;
    int fog = sCamera::fogtype;
    sCamera::SetFog(0, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
    sCamera::EnableDepthWrite(false);
    cam->BeginDrawPrimitive(cam->geometry->materials[0], 4, false);
    for (EnvStar *s = g_Stars; s < g_Stars + 500; s++) {
        if (s->m_vPos[1] == -1.0f)
            continue;
        float v[3];
        VectorInverseRotate(v, cam->world.m, s->m_vPos);
        if (v[2] <= 0)
            continue;
        float size = k * s->m_fMag;
        if ((int)(5.0f * (Random32() * 2.3283064365386963e-10)) == 0)
            size = ((float)(0.4f * (Random32() * 2.3283064365386963e-10)) + 0.6f) * size;
        float h = size * 0.7f;
        p0.x = v[0] - size;
        p0.y = v[1];
        p0.z = v[2];
        p1.x = v[0];
        p1.y = v[1] + h;
        p1.z = v[2];
        p2.x = v[0] + size;
        p2.y = v[1];
        p2.z = v[2];
        p3.x = v[0];
        p3.y = v[1] - h;
        p3.z = v[2];
        cam->DrawPrimitive(list, false);
        p0.x = v[0] - h;
        p0.y = v[1];
        p0.z = v[2];
        p1.x = v[0];
        p1.y = v[1] + size;
        p1.z = v[2];
        p2.x = v[0] + h;
        p2.y = v[1];
        p2.z = v[2];
        p3.x = v[0];
        p3.y = v[1] - size;
        p3.z = v[2];
        cam->DrawPrimitive(list, false);
    }
    cam->EndDrawPrimitive();
    sCamera::SetFog(fog, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
    sCamera::EnableDepthWrite(true);
    return true;
}

// The time zone of a longitude (radians), in hours
// FUNCTION: ENVSIM 0x10007340
void EnvDate::SetZoneFromLongitude(float lon)
{
    m_nZone = SH3_FTOL(floor(0.06666667f * (lon * 57.295784f) + 0.5f));     // D13: x86's _ftol2_sse result on x64 too
}

// Changes the time zone, moving the local time with it
// FUNCTION: ENVSIM 0x10007380
void EnvDate::SetZone(int zone)
{
    int old = m_nZone;
    if (zone == old)
        return;
    m_nZone = zone;
    float t = zone * 3600.0f + (m_nHour * 3600.0f + m_nMinute * 60.0f + m_nSecond - old * 3600.0f);
    if (t < 0.0) {
        t += 86400.0f;
        PrevDay();
    } else if (t > 86400.0f) {
        t -= 86400.0f;
        NextDay();
    }
    SetTime(t);


}

// FUNCTION: ENVSIM 0x10007440
void EnvDate::MoveToLongitude(float lon)
{
    int zone = (int)floor(0.06666667f * (lon * 57.295784f) + 0.5f);
    int old = m_nZone;
    if (zone == old)
        return;
    m_nZone = zone;
    float t = zone * 3600.0f + (m_nHour * 3600.0f + m_nMinute * 60.0f + m_nSecond - old * 3600.0f);
    if (t < 0.0) {
        t += 86400.0f;
        PrevDay();
    } else if (t > 86400.0f) {
        t -= 86400.0f;
        NextDay();
    }
    SetTime(t);


}

// The Julian day (Meeus ch. 7)
// FUNCTION: ENVSIM 0x10007530
double EnvDate::JulianDay()
{
    int y = m_nYear;
    int m = m_nMonth;
    double d = m_nHour * (1.0 / 24) + m_nMinute * (1.0 / 1440) + m_nSecond * (1.0 / 86400) + m_nDay;
    if (m == 1 || m == 2) {
        y--;
        m += 12;
    }
    double a = floor(y * (double)0.01f);     // 3b: the product unrounded as on the x87 (exact in a double; float: 1900 gives 19, not 18)
    double b = 2.0 - a + floor(a * 0.25);
    if (y < 1583 && (y < 1582 || m < 10 || m == 10 && d <= 15.0))
        b = 0;
    double jd = floor((y + 4716.0) * 365.25);
    _clearfp();
    _controlfp(0, 0x300);
    SH3_SET_X87_PC();     // (x64: none, Modernization/FloatState.h) 3b: 53-bit in the VS2022 build (Modernization/FloatState.h), 64-bit (0) as the original in VC7.1
    return jd + d + floor((m + 1) * 30.6001) + b - 1524.5;
}

// The sun's apparent right ascension and the sine of its declination (Meeus ch. 25, low accuracy)
// FUNCTION: ENVSIM 0x10007660
static void SunEquatorial(double T, double *ra, double *sinDec)
{ SH3_ARGLOG(SH3ArgRec("EnvSim!SunEquatorial").D(0, T));
    double T2 = T * T;
    double M = ((T * 35999.05029 + 357.52911) - T2 * 0.0001537) * ENV_DEGD;
    double om = (125.04452f - T * 1934.1362f) * ENV_DEGD;
    double C = (0.019993 - T * 0.000101) * sin(M + M) + sin(M * 3.0) * 0.000289 + ((1.914602 - T * 0.004817) - T2 * 1.4e-05) * sin(M);    // P4b: the original's sum tree
    double L = ((((T * 36000.76983 + T2 * 0.0003032) + 280.46646) + C) - 0.00569 - sin(om) * 0.00478) * ENV_DEGD;
    double e0 = T2 * T * 5.036111e-07 + ((23.4392911 - T * 0.01300417) - T2 * 1.638889e-07);     // P4b: summed first
    double eps = (e0 + cos(om) * 0.00256) * ENV_DEGD;
    *ra = atan2(cos(eps) * sin(L), cos(L));
    *sinDec = sin(eps) * sin(L);
}

// FUNCTION: ENVSIM 0x10007790
double DayFraction(EnvDate *date)   // the lunation phase: synodic months since JD 2423407 (a new moon), fractional part
{
    double jd = (date->JulianDay() - 2423407.0) * (1.0 / 29.5306);
    return jd - (int)jd;
}

// The nutation in longitude and obliquity (Meeus ch. 22, low accuracy), radians
// FUNCTION: ENVSIM 0x100077c0
void Nutation(double T, double *dpsi, double *deps)
{
    double t = DeltaT(T) * 3.168808781402895e-10 + T;
    double om = (125.04452f - t * 1934.1362f) * ENV_DEGD;
    double L = (36000.7698 * t + 280.4665) * ENV_DEGD;
    L += L;
    double Lp = (481267.8813 * t + 218.3165) * ENV_DEGD;
    Lp += Lp;
    *dpsi = sin(om + om) * 1.0180505037572648e-06 + ((sin(om) * 0.00477778 + sin(L) * 0.00036667) - sin(Lp) * 6.389e-05) * ENV_DEGD;
    double y = cos(om) * 0.00255556 + cos(Lp) * 2.778e-05;     // P4b: the original's sum tree
    *deps = ((y + cos(L) * 0.00015833) - cos(om + om) * 2.5e-05) * ENV_DEGD;
}

// Equatorial to horizontal coordinates for a place (longitude, latitude in radians)
// FUNCTION: ENVSIM 0x100078b0
void HorizontalCoords(double T, float lon, float lat, double ra, double dec, float *az, float *alt)
{
    double T2 = T * T;      // P4b: T^2 once (the original's stored temporary)
    double gmst = GreenwichSiderealTime(DeltaT(T) * 3.168808781402895e-10 + T);
    double dpsi, deps; Nutation(T, &dpsi, &deps);
    double e0 = T2 * T * 5.036111e-07 + ((23.4392911 - T * 0.01300417) - T2 * 1.638889e-07);     // P4b: summed first
    double ce = cos((e0 + cos((125.04452f - T * 1934.1362f) * ENV_DEGD) * 0.00256) * ENV_DEGD + deps);
    double lst = ce * dpsi + gmst;      // P4b: the original adds gmst before lon
    double H = (lst + lon) - ra; double cH = cos(H);
    double cl = cos(lat);
    double sl = sin(lat);
    float a = (float)atan2(sin(H), sl * cH - tan(dec) * cl);
    *az = a;
    *az = (a + 3.1415925f) - (float)floor((a + 3.1415925f) * 0.15915495f) * 6.283185f;
    *alt = (float)asin(sl * sin(dec) + cl * cos(dec) * cH);
}

// The stars' positions on a dome of the given radius (0x10007a00)
// FUNCTION: ENVSIM 0x10007a00
void StarPositions(float lon, float lat, EnvDate *date, float radius)
{
    EnvDate d = *date;
    d.SetZone(0);
    double T = (d.JulianDay() - 2451545.0) * 2.7378507871321012e-05;
    double T2 = T * T;
    double gmst = GreenwichSiderealTime(DeltaT(T) * 3.168808781402895e-10 + T);
    double dpsi, deps;
    Nutation(T, &dpsi, &deps);
    double e0 = T2 * T * 5.036111e-07 + ((23.4392911 - T * 0.01300417) - T2 * 1.638889e-07);     // P4b: summed first
    double ce = cos((e0 + cos((125.04452f - T * 1934.1362f) * ENV_DEGD) * 0.00256) * ENV_DEGD + deps);
    float cl = (float)cos(lat);
    float sl = (float)sin(lat);
    double lst0 = ce * dpsi + gmst; float lst = (float)(lst0 + lon);      // P4b: gmst before lon, as the original
    for (EnvStar *s = g_Stars; s < g_Stars + 500; s++) {
        float dec = s->m_fDec * ENV_DEG;
        double H = lst - s->m_fRA * ENV_DEG;
        float cH = (float)cos(H);       // P4b: cos(H) rounded to float, both uses (the original's stored value)
        float az = 4.712389f - (float)atan2(sin(H), (double)(cH * sl) - tan(dec) * cl);
        az -= (float)floor(az * 0.15915495f) * 6.283185f;
        float alt = (float)asin(cos(dec) * cH * cl + sl * sin(dec));     // P4b: the original's product order
        if (!(alt < -0.31415924f)) {    // P4b: a NaN altitude takes this branch, as the original
            float ca = (float)cos(alt);
            s->m_vPos[0] = (float)(cos(az) * ca * radius);
            s->m_vPos[1] = (float)(sin(alt) * radius);
            s->m_vPos[2] = (float)(sin(az) * ca * radius);
        } else {
            s->m_vPos[2] = 0;
            s->m_vPos[1] = 0;
            s->m_vPos[0] = 0;
            s->m_vPos[1] = -1.0f;
        }
    }
}

// SH3F_STARS (the mod API, step 5B): DrawStars with the brightness a mod gave (in place of 1 - daylight).  While the
// game draws the stars, the twinkle draws the game's random numbers exactly as DrawStars (at 0 nothing is drawn,
// the numbers still are); by day, when the game draws none, from a random sequence of its own.
static unsigned s_starsSeed = 0x2545f491u;
static unsigned StarsRandom(bool own)
{
    if (!own)
        return Random32();
    s_starsSeed = s_starsSeed * 1664525u + 1013904223u;
    return s_starsSeed;
}

#if _MSC_VER >= 1400
__declspec(noinline)                        // (DrawStars keeps its own call: the game's path stays the game's)
#endif
static bool ModDrawStars(sCamera *cam, const SEnvMgr *m)
{
    float daylight = m->m_fSunLight;
    bool gameDraws = daylight != 1.0f;
    SH3CtxStars ctx = { sizeof(ctx), m->m_fSunAltitude * 57.29578f, m->m_fMoonAltitude * 57.29578f, m->m_fDayFraction };
    float game = 1.0f - daylight;
    float b = SH3MOD_FILTER_F32(SH3F_STARS, &ctx, game);
    if (b == game)                          // the game's value: the caller draws them as the game
        return false;
    if (!_finite(b) || b < 0.0f)
        b = 0.0f;
    else if (b > 4.0f)
        b = 4.0f;
    if (!gameDraws && b == 0.0f)
        return true;
    bool own = !gameDraws;
    sPoint p0, p1, p2, p3;
    InitStarPoint(p0);
    InitStarPoint(p1);
    InitStarPoint(p2);
    InitStarPoint(p3);
    float k = b * cam->scaleX * m->m_fStarsRadius * 3.0f / (float)(cam->viewportRight - cam->viewportLeft);
    sPoint *list[4] = { &p0, &p1, &p2, &p3 };
    int fog = sCamera::fogtype;
    sCamera::SetFog(0, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
    sCamera::EnableDepthWrite(false);
    cam->BeginDrawPrimitive(cam->geometry->materials[0], 4, false);
    for (EnvStar *s = g_Stars; s < g_Stars + 500; s++) {
        if (s->m_vPos[1] == -1.0f)
            continue;
        float v[3];
        VectorInverseRotate(v, cam->world.m, s->m_vPos);
        if (v[2] <= 0)
            continue;
        float size = k * s->m_fMag;
        if ((int)(5.0f * (StarsRandom(own) * 2.3283064365386963e-10)) == 0)
            size = ((float)(0.4f * (StarsRandom(own) * 2.3283064365386963e-10)) + 0.6f) * size;
        if (b == 0.0f)                      // (none drawn: the random numbers only)
            continue;
        float h = size * 0.7f;
        p0.x = v[0] - size; p0.y = v[1]; p0.z = v[2];
        p1.x = v[0]; p1.y = v[1] + h; p1.z = v[2];
        p2.x = v[0] + size; p2.y = v[1]; p2.z = v[2];
        p3.x = v[0]; p3.y = v[1] - h; p3.z = v[2];
        cam->DrawPrimitive(list, false);
        p0.x = v[0] - h; p0.y = v[1]; p0.z = v[2];
        p1.x = v[0]; p1.y = v[1] + size; p1.z = v[2];
        p2.x = v[0] + h; p2.y = v[1]; p2.z = v[2];
        p3.x = v[0]; p3.y = v[1] - size; p3.z = v[2];
        cam->DrawPrimitive(list, false);
    }
    cam->EndDrawPrimitive();
    sCamera::SetFog(fog, sCamera::fogcolor, sCamera::fogZmin, sCamera::fogZmax, sCamera::fogDensity);
    sCamera::EnableDepthWrite(true);
    return true;
}

// The sun's horizontal position for a place and date
// FUNCTION: ENVSIM 0x10007c10
bool SunHorizontal(float lon, float lat, EnvDate *date, float *alt, float *az, float *unused)
{
    EnvDate d = *date;
    d.SetZone(0);
    double T = (d.JulianDay() - 2451545.0) * 2.7378507871321012e-05;
    double ra, dec;
    SunEquatorial(T, &ra, &dec);
    // GC-06 (B, FixSunDeclination): SunEquatorial gives sin(declination); HorizontalCoords wants the angle.  The
    // original passes the sine (up to 0.65 degrees towards the equator at the solstices).
    if (STAB_FIX(FixSunDeclination))
        dec = asin(dec);
    float a, h;
    HorizontalCoords(T, lon, lat, ra, dec, &a, &h);
    a = 1.5707963f - a;
    *az = a - (float)floor(a * 0.15915495f) * 6.283185f;
    *alt = h;
    return true;
}

// The moon's apparent right ascension and declination (Meeus ch. 47)
// FUNCTION: ENVSIM 0x10007ce0
void MoonEquatorial(double T, double *ra, double *dec)
{
    double T2 = T * T;
    double T3 = T2 * T;
    double T4 = T2 * T2;
    double Lp = ((T3 * 1.855835023689734e-06 + ((T * 481267.88123421 + 218.3164477) - T2 * 0.0015786)) - T4 * 1.5338834862103876e-08) * ENV_DEGD;
    double D = ((T3 * 1.8319447192361523e-06 + ((T * 445267.1114034 + 297.8501921) - T2 * 0.0018819)) - T4 * 8.844469995135542e-09) * ENV_DEGD;
    double M = (T3 * 4.083299305839118e-08 + ((T * 35999.0502909 + 357.5291092) - T2 * 0.0001536)) * ENV_DEGD;
    double Mp = ((T2 * 0.0087414 + T3 * 1.4347408140719379e-05 + T * 477198.8675055 + 134.9633964) - T4 * 6.797172376291463e-08) * ENV_DEGD;
    double F = ((T3 * 2.8360748723766307e-07 + ((T * 483202.0175233 + 93.272095) - T2 * 0.0036539)) - T4 * 1.1583324645839848e-09) * ENV_DEGD;
    double A1 = (T * 131.849 + 119.75) * ENV_DEGD;
    double E = (1.0 - T * 0.002516) - T2 * 7.4e-06;
    double b = MoonLatitudeTerms(D, M, Mp, F, E, E * E);
    double beta = ((sin(Lp - Mp) * 0.000127 + sin((T * 481266.484 + 313.45) * ENV_DEGD) * 0.000382
                    + ((sin(A1 + F) + sin(A1 - F)) * 0.000175 - sin(Lp) * 0.002235)) - sin(Mp + Lp) * 0.000115 + b) * ENV_DEGD;
    double dpsi, deps;
    Nutation(T, &dpsi, &deps);
    double e0 = T2 * T * 5.036111e-07 + ((23.4392911 - T * 0.01300417) - T2 * 1.638889e-07);     // P4b: summed first
    double eps = (e0 + cos((125.04452f - T * 1934.1362f) * ENV_DEGD) * 0.00256) * ENV_DEGD + deps;
    double l = MoonLongitudeTerms(D, M, Mp, F, E, E * E);
    double l3 = sin((T * 479264.29 + 53.09) * ENV_DEGD) * 0.000318 + sin(Lp - F) * 0.001962 + sin(A1) * 0.003958;   // P4b: the original's sum tree
    double lambda = (l3 + l) * ENV_DEGD + Lp; lambda += dpsi;
    double se = sin(eps);
    double ce = cos(eps);
    *ra = atan2(sin(lambda) * ce - tan(beta) * se, cos(lambda));
    *dec = asin(sin(beta) * ce + cos(beta) * se * sin(lambda));
}

// The moon's horizontal position for a place and date
// FUNCTION: ENVSIM 0x10008050
bool MoonHorizontal(float lon, float lat, EnvDate *date, float *alt, float *az, float *unused)   // P4b: the callers pass m_unused_B4 (as SunHorizontal's)
{
    EnvDate d = *date;
    d.SetZone(0);
    double T = (d.JulianDay() - 2451545.0) * 2.7378507871321012e-05;
    T = DeltaT(T) * 3.168808781402895e-10 + T;
    double ra, dec;
    MoonEquatorial(T, &ra, &dec);
    float a, h;
    HorizontalCoords(T, lon, lat, ra, dec, &a, &h);
    a = 1.5707963f - a;
    *az = a - (float)floor(a * 0.15915495f) * 6.283185f;
    *alt = h;
    return true;
}

// yyyymmdd -> year, month, day
// FUNCTION: ENVSIM 0x100081a0
void SplitDate(int ymd, int *y, int *m, int *d)
{
    *y = ymd / 10000;
    int mm = (ymd - *y * 10000) / 100;
    *m = mm;
    *d = ymd - (*y * 100 + mm) * 100;
}

// 0xRRGGBBxx -> r, g, b in 0..1
// FUNCTION: ENVSIM 0x10008200
void ColorToRGB(float *out, unsigned int c)
{
    out[0] = (float)(c >> 24) * 0.003921569f;
    out[1] = (float)(c >> 16 & 0xFF) * 0.003921569f;
    out[2] = (float)(c >> 8 & 0xFF) * 0.003921569f;
}

// The two sky entries around a sun altitude (skipping entries without a texture) and the blend
// FUNCTION: ENVSIM 0x10008280
void FindSkyTextures(int *lo, int *hi, float *t, EnvSkyParams *sky, float alt)
{
    int i;
    for (i = 0; i < 12; i++)
        if (sky[i + 1].m_fSunAltitudeAngle * ENV_DEG < alt)    // P4b fix: the entry BELOW i (the original tests sky[i + 1])
            break;
    *lo = i;
    while (*lo > 0 && sky[*lo].m_nSkyTextureIndex < 0)
        --*lo;
    *hi = i + 1; STAB_DO(if (*hi > 12) *hi = 12)   // GC-09: no entry below the altitude: m_sky[13] is past the table
    while (*hi < 12 && sky[*hi].m_nSkyTextureIndex < 0)
        ++*hi;
    float a = sky[*lo].m_fSunAltitudeAngle * ENV_DEG;
    STAB_DO(*t = a - sky[*hi].m_fSunAltitudeAngle * ENV_DEG != 0.0f ? (a - alt) / (a - sky[*hi].m_fSunAltitudeAngle * ENV_DEG) : 0.0f) STAB_ORIG(*t = (a - alt) / (a - sky[*hi].m_fSunAltitudeAngle * ENV_DEG))   // GC-09: equal angles (0/0)
}

// The same, every entry
// FUNCTION: ENVSIM 0x100083b0
void FindSkyEntries(int *lo, int *hi, float *t, EnvSkyParams *sky, float alt)
{
    int i;
    for (i = 0; i < 12; i++)
        if (sky[i + 1].m_fSunAltitudeAngle * ENV_DEG < alt)    // P4b fix: the entry BELOW i (the original tests sky[i + 1])
            break;
    *lo = i;
    *hi = i + 1; STAB_DO(if (*hi > 12) *hi = 12)   // GC-09: no entry below the altitude: m_sky[13] is past the table
    float a = sky[*lo].m_fSunAltitudeAngle * ENV_DEG;
    STAB_DO(*t = a - sky[*hi].m_fSunAltitudeAngle * ENV_DEG != 0.0f ? (a - alt) / (a - sky[*hi].m_fSunAltitudeAngle * ENV_DEG) : 0.0f) STAB_ORIG(*t = (a - alt) / (a - sky[*hi].m_fSunAltitudeAngle * ENV_DEG))   // GC-09      // P4b: re-read through hi, as the original
}

// FUNCTION: ENVSIM 0x100084a0
SEnvMgr::SEnvMgr(sCamera *cam, sRuntimeInstance *root)
{
    m_pMoonObj = 0;
    m_pSunObj = 0;
    m_pSky = 0;
    m_pSun = 0;
    m_pMoon = 0;
    m_pClouds = 0;
    m_pFlash = 0;
    m_pRain = 0;
    m_pColors = 0;
    if (root && root->GetClassID() == GAMEROOT_CLASSID)
        m_pRoot = root;
    else
        m_pRoot = 0;
    m_pCamera = cam;
    m_fUpdateTime = 60.0f;
    m_fSunReflectAngle = 60.0f;
    m_pEnvData = 0;
    m_pAmbientLight = 0;
    m_pSunLight = 0;
    m_pSunReflection = 0;
    m_fX = 0;
    m_fZ = 0;
    m_fOverHorizon = 20.0f;
    m_fUnderHorizon = 10.0f;
    m_fLightOverHorizon = 25.0f;
    m_fSunRadius = 900.0f;
    m_fMoonRadius = 899.0f;
    m_fStarsRadius = 901.0f;
    m_fSunLight = 0;
    m_nMoonSide = 0;
    m_fSunAltitudeAngleScale = 1.0f;
    m_fMaxUnderwaterSunLightAngle = 15.0f;
    m_fSunHaloStartFade = 5.0f;
    m_fSunHaloEndFade = -5.0f;
    m_fSunHaloReflectionStartFade = 5.0f;
    m_fSunHaloReflectionFade = -5.0f;
    InitStarBrightness();
    int i;
    for (i = 0; i < 13; i++) {
        m_sky[i].m_fSunRelativeSize = 1.0f;
        m_sky[i].m_nSkyTextureIndex = 0;
        m_sky[i].m_fSunAltitudeAngle = (6 - i) * 15.0f;
    }
    for (i = 0; i < 4; i++) {
        m_waves[i].m_vScale[0] = 20.0f;
        m_waves[i].m_vScale[1] = 0.33f;
        m_waves[i].m_vScale[2] = 20.0f;
        m_waves[i].m_vScale[3] = 2.6f;
        m_waves[i].m_vBumpScale[0] = 16.0f;
        m_waves[i].m_vBumpScale[1] = 20.0f;
        m_waves[i].m_vBumpScale[2] = 0.1f;
        m_waves[i].m_fFresnelCoef = 17.0f;
        m_waves[i].m_nLargeWavesArmonics = 3;
        m_waves[i].m_fLargeWavesCoef = 0.2f;
        m_waves[i].m_fSeaSpeed = 1.0f;
        m_waves[i].m_fReflIntensity = 1.0f;
        m_waves[i].m_fReflBias = 0;
        m_waves[i].m_fWindCoef = 5.0f;
    }
    m_waves[0].m_fWindSpeed = 0;
    m_fStartWindSpeed = 0;
    m_fEndWindSpeed = 0;
    m_pFastGenClass = 0;
    m_pMsg = 0;
    m_pTimeMsg = 0;
    m_pDateTimeMsg = 0;
    m_pOwner = 0;
    m_waves[2].m_fWindSpeed = 8.0f;
    m_fStartWindHeading = 8.0f;
    m_fEndWindHeading = 8.0f;
    m_fFoamIncreaseSpeed = 1.0f;
    m_fFoamDecreaseSpeed = 1.0f;
    m_fFoamIncreaseAngleMin = 1.0f;
    m_fWindHeadingChangeSpeed = 1.0f;
    m_fWindSpeedChangeSpeed = 1.0f;
    m_waves[1].m_fWindSpeed = 4.0f;
    m_waves[3].m_fWindSpeed = 15.0f;
    m_bFoamUseSlope = true;
    m_fFoamIncreaseAngleMax = 1.33f;
    m_fFoamTextureScale = 40.0f;
    m_fFoamMaskTextureScale = 4.0f;
    m_fFoamAnimationSpeed = 9.0f;
    m_fFoamWindSpeed = 0.04f;
    m_bUseControllersWeatherData = true;
}

// FUNCTION: ENVSIM 0x10008770
SEnvMgr::~SEnvMgr()
{
    if (m_pMsg)
        delete m_pMsg;
    if (m_pTimeMsg)
        delete m_pTimeMsg;
    if (m_pDateTimeMsg)
        delete m_pDateTimeMsg;
    MsgNet::GetDefaultIDManager()->ReleaseID(m_ID);
}

// The fog types allowed with a cloud type
// FUNCTION: ENVSIM 0x100087e0
inline void SEnvMgr::GetFogRange(int clouds, int *min, int *max)
{
    switch (clouds) {
    case 0: *min = 0; *max = 1;
    case 1: *min = 0; *max = 1; break;
    default:
        *min = 1;
        *max = 3;
    }
}

// The weather rules: cloud type 0 clear, 1 overcast, 2 rain clouds (Clouds' enum); precipitation
// only under rain clouds; fog is clamped to 0..1 under clear/overcast skies and 1..3 under rain
// clouds, and is 3 (heaviest) while it rains.  The wind (heading in degrees, speed in m/s) becomes
// the target the current wind drifts to (Animate).
// FUNCTION: ENVSIM 0x10008820
void SEnvMgr::SetWeather(int fog, int clouds, int precipitation, int windHeading, float windSpeed)
{
    if (m_pClouds)
        m_pClouds->m_nChangeToWeather = clouds;
    m_nCloudsType = clouds;
    if (clouds == 2)
        m_nPrecipitation = precipitation;
    else
        m_nPrecipitation = 0;
    int min, max;
    GetFogRange(clouds, &min, &max);
    if (fog <= min)
        fog = min;
    if (fog >= max)
        fog = max;
    if (m_nPrecipitation)
        fog = 3;
    m_fog.SetTarget(fog);
    m_fEndWindSpeed = windSpeed;
    m_fEndWindHeading = (float)windHeading;
}

// FUNCTION: ENVSIM 0x100088c0
void SEnvMgr::GetWeather(int *fog, int *clouds, int *precipitation, int *windHeading, float *windSpeed)
{
    *fog = m_fog.m_nTarget;
    if (m_pClouds)
        *clouds = m_pClouds->m_nChangeToWeather;
    else
        *clouds = m_nCloudsType;
    *precipitation = m_nPrecipitation;
    *windHeading = (int)m_fStartWindHeading;
    *windSpeed = m_fStartWindSpeed;
}

// The clock: advances the time of day; true when the sky has to be updated
// dt in seconds of game time; the clock is GMT.  Longitude and latitude come from the camera's
// world position: x or z * 0.01 / 120 = degrees (the scene's units are 10 m and the map has
// 120 km per degree).  Sun and moon positions are recomputed every m_fUpdateTime seconds or when
// the camera moved by more than 0.01 degree.
// FUNCTION: ENVSIM 0x10008920
bool SEnvMgr::UpdateTime(float dt)
{
    bool update = false;
    float t = m_fTime + dt;
    m_fTime = t;
    if (t > 86400.0f) {
        m_fTime = t - 86400.0f;
        m_fLastUpdate = t - 86400.0f;
        m_date.NextDay();
    }
    m_date.SetTime(m_fTime);
    if (m_pCamera && m_pRoot) {
        float lon = m_fLongitude;
        float lat = m_fLatitude;
        float *player = EnvGameRoot(m_pRoot)->m_player->local.t;          // the player's position in its sector
        float *pos = EnvGameRoot(m_pRoot)->m_loader->root->local.t;       // the world root's offset
        m_localDate = m_date;
        m_fLongitude = 0.017453292f * (0.0083333f * ((player[0] + pos[0]) * 0.01f));
        m_fLatitude = 0.017453292f * (0.0083333f * ((player[2] + pos[2]) * 0.01f));
        m_localDate.MoveToLongitude(m_fLongitude);
        if (fabs(lon - m_fLongitude) > 0.0001745329f || fabs(lat - m_fLatitude) > 0.0001745329f)
            update = true;
    }
    if (m_fLastUpdate + m_fUpdateTime <= m_fTime || update) {      // P4b fix: <= (the original updates on equality too)
        update = true;
        STAB_DO(while (m_fLastUpdate <= m_fTime) { float o = m_fLastUpdate; volatile float n = o + m_fUpdateTime; m_fLastUpdate = n; if (n <= o) m_fLastUpdate = m_fTime + 1.0f; }) STAB_ORIG(while (m_fLastUpdate <= m_fTime) m_fLastUpdate += m_fUpdateTime)   // GC-08: UpdateTime <= 0 or below half an ulp of the time never ends the loop: the stored float sum (as 1.4b reloads it) does not grow; a NaN ends it as the original.  The volatile keeps the no-progress test working under x87 (VC7.1 build); not needed under SSE2
        SunHorizontal(m_fLongitude, m_fLatitude, &m_date, &m_fSunAltitude, &m_fSunAzimuth, m_unused_94);
        if (m_fSunAltitude > 0.0f)
            m_fSunAltitude = m_fSunAltitudeAngleScale * m_fSunAltitude;
        float alt = -(m_fMaxUnderwaterSunLightAngle * 0.017453292f);
        if (!(alt > m_fSunAltitude))    // P4b: a NaN takes the sun altitude, as the original
            alt = m_fSunAltitude;
        SphericalToCartesian(m_fSunAzimuth, alt, m_fSunRadius, m_vSunPos);
        MoonHorizontal(m_fLongitude, m_fLatitude, &m_date, &m_fMoonAltitude, &m_fMoonAzimuth, m_unused_B4);
        SphericalToCartesian(m_fMoonAzimuth, m_fMoonAltitude, m_fMoonRadius, m_vMoonPos);
        m_fDayFraction = (float)DayFraction(&m_date);
        if (SH3MOD_FILTERING(SH3F_MOON_PHASE))
            m_fDayFraction = ModMoonPhase(m_date, m_fDayFraction);
    }
    m_fog.Update(dt);
    return update;
}

// The sun: light level, disc and halo colours, the sun light and its reflection
// m_fSunLight: 1 above OverHorizon, 0 below UnderHorizon (angles in radians), linear through
// twilight with a step of LightOverHorizon at the horizon.  Colours come from EnvColors by
// weather and sun altitude; the halo fades between SunHaloStartFade and SunHaloEndFade.
// FUNCTION: ENVSIM 0x10008b60
bool SEnvMgr::UpdateSun()
{
    sObject *sun = m_pSunObj;
    if (!sun)
        return false;
    STAB_RETV(!sun->geometry, false) sun->visible = sun->geometry->bboxMax[1] + sun->world.t[1] > 0.0f;   // GC-07: a "Sun" object without geometry
    m_fSunLight = 1.0f;
    if (m_fSunAltitude < m_fUnderHorizon)
        m_fSunLight = 0;
    else if (m_fSunAltitude < m_fOverHorizon) {
        if (m_fSunAltitude < 0.0f)
            m_fSunLight = (1.0f - m_fLightOverHorizon) * (1.0f - m_fSunAltitude / m_fUnderHorizon);
        else
            m_fSunLight = 1.0f - (1.0f - m_fSunAltitude / m_fOverHorizon) * m_fLightOverHorizon;
    }
    if (m_pSun && m_pColors) {
        float w = 0.0f;
        if (m_pClouds)
            w = m_pClouds->GetWeather();
        unsigned int color = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwSun));
        unsigned int halo = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwSunHalo));
        float a = (m_fSunHaloStartFade - m_fSunAltitude) / (m_fSunHaloStartFade - m_fSunHaloEndFade);
        if (a > 1.0f)
            a = 1.0f;
        else if (a < 0.0f)
            a = 0.0f;
        halo = halo & 0xFFFFFF00 | (unsigned char)(int)((1.0f - a) * 255.0f);
        float refl = (m_fSunAltitude - m_fSunHaloReflectionFade) / (m_fSunHaloReflectionStartFade - m_fSunHaloReflectionFade);
        if (refl > 1.0f)
            refl = 1.0f;
        else if (refl < 0.0f)
            refl = 0.0f;
        int lo, hi;
        float t;
        FindSkyEntries(&lo, &hi, &t, m_sky, m_fSunAltitude);
        float size = m_sky[lo].m_fSunRelativeSize;
        m_pSun->SetParams(m_vSunPos, color, halo, refl, (m_sky[hi].m_fSunRelativeSize - size) * t + size);
    }
    if (m_pSunLight) {
        float x[3];
        x[0] = 1.0f;
        x[1] = 0;
        x[2] = 0;
        GetMatrix(m_pSunLight->local.m, m_vSunPos, x, (GetMatrixMode)2);
        m_pSunLight->local.flag = true;
    }
    if (m_pSunReflection) {
        float d[3], x[3];
        d[0] = m_vSunPos[0] * -1.0f;
        x[0] = 1.0f;
        x[1] = 0;
        d[2] = m_vSunPos[2] * -1.0f;
        x[2] = 0;
        d[1] = 0;
        Normalize(d, d);
        d[1] = -(float)tan(m_fSunReflectAngle * 0.017453292f);
        GetMatrix(m_pSunReflection->local.m, d, x, (GetMatrixMode)2);
        m_pSunReflection->local.flag = true;
    }
    return true;
}

// The moon's phase: picks the tile of the 4x4 phase texture and mirrors the quad
// FUNCTION: ENVSIM 0x10008eb0
void SEnvMgr::UpdateMoonPhase()
{
    if (!m_pMoonObj)
        return;
    float f = m_fDayFraction + 0.03125f;
    sGeometry *geom = m_pMoonObj->geometry;
    unsigned int mask = 0;
    if (f > 1.0f)
        f -= 1.0f;
    float r = f * 16.0f + 0.5f; r += 8388608.0f;   // P4 fix: two adds (cl folded 0.5f + 2^23 into 2^23, losing the rounding)
    int phase = (*(int *)&r & 0x7FFFFF) - 1;
    STAB_RET(!geom || geom->numTexCoords < 4 || !geom->texCoords) EnvVec2 *uv = (EnvVec2 *)geom->texCoords;   // GC-07: the moon quad needs 4 UVs
    float base[2];
    base[0] = (float)(phase & 3) * 0.25f;
    base[1] = (float)(phase >> 2) * 0.25f;
    int i;
    for (i = 0; i < 2; i++) {
        mask |= uv[0][i] - uv[2][i] > 0.1f ? 1 << i * 4 : 0;
        mask |= uv[1][i] - uv[3][i] > 0.1f ? 2 << i * 4 : 0;
        mask |= uv[2][i] - uv[0][i] > 0.1f ? 4 << i * 4 : 0;
        mask |= uv[3][i] - uv[1][i] > 0.1f ? 8 << i * 4 : 0;
    }
    for (i = 0; i < 2; i++) {
        uv[0][i] = ((mask & 1 << i * 4) ? 0.25f : 0.0f) + base[i];
        uv[1][i] = ((mask & 2 << i * 4) ? 0.25f : 0.0f) + base[i];
        uv[2][i] = ((mask & 4 << i * 4) ? 0.25f : 0.0f) + base[i];
        uv[3][i] = ((mask & 8 << i * 4) ? 0.25f : 0.0f) + base[i];
    }
    if (phase != 0 && phase != 8)
        m_nMoonSide = phase > 7 ? 1 : -1;
    else
        m_nMoonSide = 0;
}

// FUNCTION: ENVSIM 0x100090e0
bool SEnvMgr::UpdateSky()
{
    if (m_pSky) {
        m_pSky->SetSunDirection(m_vSunPos);
        int lo, hi;
        float t;
        FindSkyTextures(&lo, &hi, &t, m_sky, m_fSunAltitude);
        m_pSky->SetBlend(lo, hi, t);
    }
    return true;
}

static inline float WaveLerp(float a, float b, float t) { return (b - a) * t + a; }

// The sea: the wave parameters of the current wind speed, into the game root
// The four "WavesProperties" entries are keyed by wind speed; every parameter is interpolated
// linearly between the two entries around the current wind.  The bump scales change by at most
// 0.1 per second, the large-wave harmonics rebuild the wave surface only when they change by more
// than 0.1, and the wave direction is the wind heading + 180 degrees (waves run downwind).
// FUNCTION: ENVSIM 0x10009150
void SEnvMgr::UpdateWaves(float dt)
{
    if (!m_pRoot)
        return;
    int hi;
    for (hi = 0; hi < 3u; hi++)
        if (!(m_waves[hi].m_fWindSpeed < m_fStartWindSpeed))
            break;
    int lo = hi - 1;
    if (lo < 0)
        lo = 0;
    else if (lo > 3)
        lo = 3;
    float t;
    if (lo < hi) {
        t = (m_fStartWindSpeed - m_waves[lo].m_fWindSpeed) / (m_waves[hi].m_fWindSpeed - m_waves[lo].m_fWindSpeed);
        if (t < 0.0f)
            t = 0.0f;
        else if (t > 1.0f)
            t = 1.0f;
    } else
        t = 0.0f;
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_heightScale = WaveLerp(m_waves[lo].m_vScale[0], m_waves[hi].m_vScale[0], t);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_scaleY = WaveLerp(m_waves[lo].m_vScale[1], m_waves[hi].m_vScale[1], t);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_scaleZ = WaveLerp(m_waves[lo].m_vScale[2], m_waves[hi].m_vScale[2], t);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_scaleNormal = WaveLerp(m_waves[lo].m_vScale[3], m_waves[hi].m_vScale[3], t);
    float lu = WaveLerp(m_waves[lo].m_vBumpScale[0], m_waves[hi].m_vBumpScale[0], t);
    float lv = WaveLerp(m_waves[lo].m_vBumpScale[1], m_waves[hi].m_vBumpScale[1], t);     // P4b: both before the floors (lv is kept as a float across the call, as the original)
    float bu = (float)floor(lu + 0.5f); float bv = (float)floor(lv + 0.5f);
    sRuntimeInstance *root = m_pRoot;
    float d = bu - EnvGameRoot(root)->m_water.m_sea.m_bumpU;
    if (!(fabs(d) < dt * 0.1f)) {       // P4b: NaN tests as the original
        int s = -1;
        if (!(d < 0.0f))
            s = 1;
        bu = (float)s * dt * 0.1f + EnvGameRoot(root)->m_water.m_sea.m_bumpU;
    }
    d = bv - EnvGameRoot(root)->m_water.m_sea.m_bumpV;
    if (!(fabs(d) < dt * 0.1f)) {
        int s = -1;
        if (!(d < 0.0f))
            s = 1;
        bv = (float)s * dt * 0.1f + EnvGameRoot(root)->m_water.m_sea.m_bumpV;
    }
    EnvGameRoot(root)->m_water.m_sea.m_bumpU = bu;
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_bumpV = bv;
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_normalScale = WaveLerp(m_waves[lo].m_vBumpScale[2], m_waves[hi].m_vBumpScale[2], t);
    STAB_DO(EnvGameRoot(m_pRoot)->m_water.m_sea.m_fresnel = (m_pClouds ? m_pClouds->GetFresnel() : 1.0f) * WaveLerp(m_waves[lo].m_fFresnelCoef, m_waves[hi].m_fFresnelCoef, t)) STAB_ORIG(EnvGameRoot(m_pRoot)->m_water.m_sea.m_fresnel = m_pClouds->GetFresnel() * WaveLerp(m_waves[lo].m_fFresnelCoef, m_waves[hi].m_fFresnelCoef, t))   // GC-07: no Clouds child
    float harm = (float)m_waves[hi].m_nLargeWavesArmonics * t + (1.0f - t) * (float)m_waves[lo].m_nLargeWavesArmonics;
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_cutoffScale = WaveLerp(m_waves[lo].m_fLargeWavesCoef, m_waves[hi].m_fLargeWavesCoef, t);
    if (fabs(harm - EnvGameRoot(m_pRoot)->m_water.m_sea.m_cutoff) > 0.1f) {
        EnvGameRoot(m_pRoot)->m_water.m_sea.m_cutoff = harm;
        (&EnvGameRoot(m_pRoot)->m_water.m_sea)->Init();     // P4b fix: the waves are EMBEDDED (CWaterObject::m_sea), not a pointer; a virtual call (sh3.exe's)
    }
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_timeScale = WaveLerp(m_waves[lo].m_fSeaSpeed, m_waves[hi].m_fSeaSpeed, t);
    STAB_DO(EnvGameRoot(m_pRoot)->m_water.m_sea.m_reflIntensity = (m_pClouds ? m_pClouds->GetReflectionIntensity() : 1.0f) * WaveLerp(m_waves[lo].m_fReflIntensity, m_waves[hi].m_fReflIntensity, t)) STAB_ORIG(EnvGameRoot(m_pRoot)->m_water.m_sea.m_reflIntensity = m_pClouds->GetReflectionIntensity() * WaveLerp(m_waves[lo].m_fReflIntensity, m_waves[hi].m_fReflIntensity, t))   // GC-07: no Clouds child
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_reflBias = WaveLerp(m_waves[lo].m_fReflBias, m_waves[hi].m_fReflBias, t);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_bumpScrollSpeed = WaveLerp(m_waves[lo].m_fWindCoef, m_waves[hi].m_fWindCoef, t);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_windDir[0] = (float)sin((m_fStartWindHeading + 180.0f) * 0.017453292f);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_windDir[1] = 0;
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_windDir[2] = (float)cos((m_fStartWindHeading + 180.0f) * 0.017453292f);
    EnvGameRoot(m_pRoot)->m_water.m_sea.m_windSpeed = m_fStartWindSpeed;
    if (SH3MOD_FILTERING(SH3F_WAVE_PARAMS))     // the mod API (step 5B): the interpolated parameters
        ModWaveParams(this, lo, hi, t, harm);
    m_fog.m_fScale = EnvGameRoot(m_pRoot)->m_water.m_sea.m_heightScale / m_waves[0].m_vScale[0];
}

// The weather state into the weather message
// FUNCTION: ENVSIM 0x100095a0
void SEnvMgr::FillWeatherMsg(double x, double z, unsigned int seed)
{
    ENV_MISSION(m_nWindRand) = 2;
    ENV_MISSION(m_nCloudsRand) = 2;
    ENV_MISSION(m_nPrecipitationRand) = 2;
    ENV_MISSION(m_nFogRand) = 2;
    m_pMsg->m_fStormFactor = m_fStormFactor;
    m_pMsg->m_fMinWindSpeed = m_fMinWindSpeed;
    m_pMsg->m_fMaxWindSpeed = m_fMaxWindSpeed;
    m_pMsg->m_nFog = (char)ENV_MISSION(m_nFog);
    m_pMsg->m_nFogVar = (char)ENV_MISSION(m_nFogRand);
    m_pMsg->m_nClouds = (char)ENV_MISSION(m_nClouds);
    m_pMsg->m_nCloudsVar = (char)ENV_MISSION(m_nCloudsRand);
    m_pMsg->m_nPrecipitation = (char)ENV_MISSION(m_nPrecipitation);
    m_pMsg->m_nPrecipitationVar = (char)ENV_MISSION(m_nPrecipitationRand);
    m_pMsg->m_nWindHeading = ENV_MISSION(m_nWindHeading);
    m_pMsg->m_fWindSpeed = ENV_MISSION(m_fWindSpeed);
    m_pMsg->m_nWindVar = (char)ENV_MISSION(m_nWindRand);
    m_pMsg->m_nWeatherHours = ENV_MISSION(m_nWeatherInterval);
    m_pMsg->m_fWindSpeedTarget = m_fEndWindSpeed;
    m_pMsg->m_fWindHeadingTarget = m_fEndWindHeading;
    m_pMsg->m_fWindSpeedNow = m_fStartWindSpeed;
    m_pMsg->m_fWindHeadingNow = m_fStartWindHeading;
    m_pMsg->m_nSeed = seed;
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_fRainTarget = m_pRain->m_fTargetIntensity;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainCam[0] = m_pRain->m_vCamPos[0];   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainCam[1] = m_pRain->m_vCamPos[1];   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainCam[2] = m_pRain->m_vCamPos[2];   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainCam[3] = m_pRain->m_fTimeSinceDraw;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainWind[0] = m_pRain->m_fWindSpeed;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainWind[1] = m_pRain->m_fWindSpeedTarget;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainWind[2] = m_pRain->m_fWindHeading;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainWind[3] = m_pRain->m_fWindHeadingTarget;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pRain != 0, true)) m_pMsg->m_vRainWind[4] = m_pRain->m_fWindTimer;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_nCloudsChange = m_pClouds->m_nChangeToWeather;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_fCloudsFogG = m_pClouds->m_fFogG;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_fCloudsRainDarkening = m_pClouds->m_fRainDarkening;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_nCloudsCurrent = m_pClouds->m_nCurrentWeather;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_fCloudsScrollU = m_pClouds->m_fScrollU;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_fCloudsScrollV = m_pClouds->m_fScrollV;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_bCloudsChanging = m_pClouds->m_bChanging;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_nCloudsFrom = m_pClouds->m_nFromWeather;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_nCloudsTo = m_pClouds->m_nToWeather;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_fCloudsTransition = m_pClouds->m_fTransition;   // GC-07: no Rain / Clouds child
    if (STAB_SEL(m_pClouds != 0, true)) m_pMsg->m_fCloudsWindAngle = m_pClouds->m_fWindAngle;   // GC-07: no Rain / Clouds child
    m_pMsg->m_nFogCurrent = m_fog.m_nCurrent;
    m_pMsg->m_nFogTarget = m_fog.m_nTarget;
    m_pMsg->m_fFogSpeed = m_fog.m_fSpeed;
    m_pMsg->m_fFogBlend = m_fog.m_fBlend;
    m_pMsg->m_fFogScale = m_fog.m_fScale;
    m_pMsg->m_nHour = m_date.m_nHour;
    m_pMsg->m_nMinute = m_date.m_nMinute;
    m_pMsg->m_nSecond = m_date.m_nSecond;
}

// A random weather for the season and the latitude (multiplayer master)
// `year` is the position in the year from the game date (0 = 1 January, 1 = about 2 July, mirrored
// after it, flipped in the southern hemisphere: 0 = midwinter, 1 = midsummer).  m_fSeason is 0
// at the solstices and 1 at the equinoxes; its level (0..2) and the half of the year pick the cloud
// type, the level is the precipitation; weather periods last max(0.1, 1 - w) * 96 hours (w = year weighted by latitude, below; 96 in
// midwinter, 9.6 in midsummer), and the minimum wind is 0.45 m/s (7.5 m/s beyond 60 degrees latitude), the maximum
// 15 m/s.  Within 20 degrees of the equator the season matters less.  z is in scene units (10 m:
// z * 8.3333e-5 = degrees).
// FUNCTION: ENVSIM 0x100099e0
void SEnvMgr::RandomWeather(double x, double z, unsigned int seed)
{
    m_dLon = x;
    m_dLat = z;
    RandomSeed(seed);
    sRuntimeInstance *root = m_pRoot;
    float year = (float)fabs((float)(EnvGameRoot(root)->m_time.wMonth - 1) * 30.5f + EnvGameRoot(root)->m_time.wDay - 1.0f) * 0.0054644807f;
    if (year > 1.0f)
        year = 2.0f - year;
    // P4b: the flipped year: the original flips the STORED (float-rounded) year (docs/stability/FLOAT_RESTORE.md)
    float yearStored = year;
    float yr = z < 0.0 ? 1.0f - yearStored : year;
    float d = (float)fabs(yr - 0.5f);
    float s = 1.0f - (d + d);
    m_fSeason = s;
    double lat = z * 8.3333e-05;
    double w = yr;
    double alat = fabs(lat);
    if (alat < 20.0) {
        double k = alat * 0.05;
        w = w * k + (1.0 - k); }
    int level;
    if (s < 0.33f)
        level = 0;
    else if (s < 0.66f)
        level = 1;
    else
        level = 2;
    int half = yr < 0.5f ? 1 : 2;
    int clouds;
    if (level == 0)
        clouds = half != 1;
    else if (level == 1)
        clouds = (half != level) + 1;
    else
        clouds = 2;
    EnvGameRoot(root)->m_mission->m_nWindRand = 2;
    ENV_MISSION(m_nCloudsRand) = 2;
    ENV_MISSION(m_nPrecipitationRand) = 2;
    ENV_MISSION(m_nFogRand) = 2;
    ENV_MISSION(m_nClouds) = clouds;
    ENV_MISSION(m_nPrecipitation) = level;
    double h = 1.0f - w;        // P4b fix: the latitude-weighted w (was year), as the original
    if (!(h > 0.1))             // P4b: a NaN clamps too (the original's test)
        h = 0.1;
    h *= 96.0;
    if (h < 5.0)
        h = 5.0;
    ENV_MISSION(m_nWeatherInterval) = (int)h;
    m_fMinWindSpeed = 0.45f;
    if (lat > 60.0 || lat < -60.0)
        m_fMinWindSpeed = (float)SH3MOD_TUNED(SH3TUN_WEATHER_POLAR_MIN_WIND, 7.5);    // (mod API 0.13: Weather.PolarMinWind)
    m_fStormFactor = (float)w;
    m_fMaxWindSpeed = 15.0f;
}

static float s_fDateTimeTimer;      // .bss 0x10020208

// The multiplayer clock: the master sends the date and time every 20 s, the others take it
// FUNCTION: ENVSIM 0x10009c40
void SEnvMgr::SetTime(float dt, int scale)
{
    if (m_bMaster) {
        s_fDateTimeTimer += dt;
        if (s_fDateTimeTimer > 20.0) {
            s_fDateTimeTimer = 0.0f;
            m_pDateTimeMsg->m_nDate = (m_date.m_nYear * 100 + m_date.m_nMonth) * 100 + m_date.m_nDay;
            *(float *)&m_pDateTimeMsg->m_nTime = m_date.GetTime();
            MsgNet::GetDefaultMessenger()->Post(m_pDateTimeMsg, 0, 0);
        }
    } else if (m_bNetDateTime) {
        SplitDate(m_nNetDate, &m_date.m_nYear, &m_date.m_nMonth, &m_date.m_nDay);
        m_date.SetTime(*(float *)&m_nNetDateTime);
        m_fTime = *(float *)&m_nNetDateTime;
        m_bNetDateTime = false;
        m_fLastUpdate = *(float *)&m_nNetDateTime;
    }
}

// FUNCTION: ENVSIM 0x10009d50
void SEnvMgr::ConfigObject(unsigned int cfg)
{
    if (!cfg)
        m_bMaster = true;
    else if (cfg & 1)
        m_bMaster = false;
}

// FUNCTION: ENVSIM 0x10009d70
int SEnvMgr::InstantSave(IMessenger *messenger, char const *const file, char const *const name)
{
    FillWeatherMsg(0.0, 0.0, Random32());
    messenger->Post(m_pMsg, 0, 0);
    m_pTimeMsg->m_nTime = m_pOwner->m_nTimeScale;
    messenger->Post(m_pTimeMsg, 0, 0);
    m_pDateTimeMsg->m_nDate = (m_date.m_nYear * 100 + m_date.m_nMonth) * 100 + m_date.m_nDay;
    *(float *)&m_pDateTimeMsg->m_nTime = m_date.GetTime();
    messenger->Post(m_pDateTimeMsg, 0, 0);
    return 1;
}

// FUNCTION: ENVSIM 0x10009e40
EnvSimClass::EnvSimClass()
{
    ExportClass("EnvSim", "EnvSim Render Controller.", (RuntimeCategory)1001,
    new CGroupProp("Debug", "Debug setings", 0,
    new CCopyProp("ShowInfo", "bool", "Show debug info", (void *)offsetof(EnvSim, m_bShowInfo), 1, 0), 
    new CCopyProp("UseCotrollersWeatherData", "bool", "If true get weather info from controllers, if false use mission info.", (void *)offsetof(EnvSim, m_mgr.m_bUseControllersWeatherData), 1, 
    new CCopyProp("UpdateTime", "float", "Update sky from time to time (in seconds)", (void *)offsetof(EnvSim, m_mgr.m_fUpdateTime), 4, 
    new CGroupProp("Horizon", "Horizon setings", 0,
    new CCopyProp("OverHorizon", "float", "Angle (in deg) over the horizon when a celestial object will start to set or end to rise", (void *)offsetof(EnvSim, m_mgr.m_fOverHorizon), 4, 
    new CCopyProp("UnderHorizon", "float", "Angle (in deg) under the horizon when a celestial object will start to rise or end to set", (void *)offsetof(EnvSim, m_mgr.m_fUnderHorizon), 4, 
    new CCopyProp("LightOverHorizon", "float", "Percent of the sun light decreasing over the horizon", (void *)offsetof(EnvSim, m_mgr.m_fLightOverHorizon), 4, 
    new CCopyProp("SunAltitudeAngleScale", "float", "0 .. 1 The angle between the sun and the horizon is multiplied with this value", (void *)offsetof(EnvSim, m_mgr.m_fSunAltitudeAngleScale), 4, 
    new CCopyProp("SunReflectAngle", "float", "0 .. 90 The angle between the sun reflect light and horizontal plane", (void *)offsetof(EnvSim, m_mgr.m_fSunReflectAngle), 4, 
    new CCopyProp("MaxUnderwaterSunLightAngle", "float", "0 .. 90 The maximum angle between the sun and horizontal plane during night", (void *)offsetof(EnvSim, m_mgr.m_fMaxUnderwaterSunLightAngle), 4, 
    new CCopyProp("SunHaloStartFade", "float", "-90 .. 90 The angle between the sun and the horizon where the halo starts to fade", (void *)offsetof(EnvSim, m_mgr.m_fSunHaloStartFade), 4, 
    new CCopyProp("SunHaloEndFade", "float", "-90 .. 90 The angle between the sun and the horizon where the halo becomes invisible", (void *)offsetof(EnvSim, m_mgr.m_fSunHaloEndFade), 4, 
    new CCopyProp("SunHaloReflectionStartFade", "float", "-90 .. 90 The angle between the sun and the horizon where the halo starts to fade", (void *)offsetof(EnvSim, m_mgr.m_fSunHaloReflectionStartFade), 4, 
    new CCopyProp("SunHaloReflectionFade", "float", "-90 .. 90 The angle between the sun and the horizon where the halo becomes invisible", (void *)offsetof(EnvSim, m_mgr.m_fSunHaloReflectionFade), 4, 0)))))))))), 
    new CGroupProp("SkyObjRadius", "Celestial objects radius (distance) relative to camera position", 0,
    new CCopyProp("SunRadius", "float", "Sun radius (in meters)", (void *)offsetof(EnvSim, m_mgr.m_fSunRadius), 4, 
    new CCopyProp("MoonRadius", "float", "Moon radius (in meters)", (void *)offsetof(EnvSim, m_mgr.m_fMoonRadius), 4, 
    new CCopyProp("StarsRadius", "float", "Stars radius (in meters)", (void *)offsetof(EnvSim, m_mgr.m_fStarsRadius), 4, 0))), 
    new CGroupProp("Wind", "Wind direction and speed", 0,
    new CCopyProp("StartWindSpeed", "float", "Wind speed (in meters/second)", (void *)offsetof(EnvSim, m_mgr.m_fStartWindSpeed), 4, 
    new CCopyProp("StartWindHeading", "float", "0 - 360, 0 = North", (void *)offsetof(EnvSim, m_mgr.m_fStartWindHeading), 4, 
    new CCopyProp("EndWindSpeed", "float", "Wind speed (in meters/second)", (void *)offsetof(EnvSim, m_mgr.m_fEndWindSpeed), 4, 
    new CCopyProp("EndWindHeading", "float", "0 - 360, 0 = North", (void *)offsetof(EnvSim, m_mgr.m_fEndWindHeading), 4, 
    new CCopyProp("WindHeadingChangeSpeed", "float", "The current wind heading changes to the target heading with this speed", (void *)offsetof(EnvSim, m_mgr.m_fWindHeadingChangeSpeed), 4, 
    new CCopyProp("WindSpeedChangeSpeed", "float", "The current wind speed changes to the target wind speed with this speed", (void *)offsetof(EnvSim, m_mgr.m_fWindSpeedChangeSpeed), 4, 
    new CArrayProp("WavesProperties", "The waves properties for different wind speeds", (void *)offsetof(EnvSim, m_mgr.m_waves), 4, sizeof(EnvWaveParams),
    new CGroupProp("WavesProperties", "", 0,
    new CCopyProp("WindSpeed", "float", "The wind speed for these values", (void *)offsetof(EnvWaveParams, m_fWindSpeed), 4, 
    new CGroupProp("Scale", "", 0,
    new CCopyProp("X", "float", "Water Scale on X", (void *)offsetof(EnvWaveParams, m_vScale[0]), 4, 
    new CCopyProp("Y", "float", "Water Scale on Y", (void *)offsetof(EnvWaveParams, m_vScale[1]), 4, 
    new CCopyProp("Z", "float", "Water Scale on Z", (void *)offsetof(EnvWaveParams, m_vScale[2]), 4, 
    new CCopyProp("Normal", "float", "Water Scale on Y", (void *)offsetof(EnvWaveParams, m_vScale[3]), 4, 0)))), 
    new CGroupProp("BumpScale", "", 0,
    new CCopyProp("U", "float", "The horizontal scale", (void *)offsetof(EnvWaveParams, m_vBumpScale[0]), 4, 
    new CCopyProp("V", "float", "The height scale", (void *)offsetof(EnvWaveParams, m_vBumpScale[1]), 4, 
    new CCopyProp("Amplitude", "float", "The amplitude scale", (void *)offsetof(EnvWaveParams, m_vBumpScale[2]), 4, 0))), 
    new CCopyProp("FresnelCoef", "float", "Fresnel Reflection coefficient", (void *)offsetof(EnvWaveParams, m_fFresnelCoef), 4, 
    new CCopyProp("LargeWavesArmonics", "int", "Supress large waves first armonics", (void *)offsetof(EnvWaveParams, m_nLargeWavesArmonics), 4, 
    new CCopyProp("LargeWavesCoef", "float", "Large waves supression coefficient", (void *)offsetof(EnvWaveParams, m_fLargeWavesCoef), 4, 
    new CCopyProp("SeaSpeed", "float", "The speed of sea waves movement", (void *)offsetof(EnvWaveParams, m_fSeaSpeed), 4, 
    new CCopyProp("ReflIntensity", "float", "Reflection intensity (1)", (void *)offsetof(EnvWaveParams, m_fReflIntensity), 4, 
    new CCopyProp("ReflBias", "float", "Reflection bias (0)", (void *)offsetof(EnvWaveParams, m_fReflBias), 4, 
    new CCopyProp("WindCoef", "float", "The wind coef used for surface bump movement speed", (void *)offsetof(EnvWaveParams, m_fWindCoef), 4, 0)))))))))), 0), 0))))))), 
    new CGroupProp("Fog", "Fog parameters", 0,
    new CCopyProp("StartFog", "enum{FogNone,FogLight,FogMedium,FogHeavy}", "Start fog type 0..4", (void *)offsetof(EnvSim, m_mgr.m_fog.m_nCurrent), 4, 
    new CCopyProp("EndFog", "enum{FogNone,FogLight,FogMedium,FogHeavy}", "End fog type 0..4", (void *)offsetof(EnvSim, m_mgr.m_fog.m_nTarget), 4, 
    new CCopyProp("FogChangeSpeed", "float", "Change speed for fog type", (void *)offsetof(EnvSim, m_mgr.m_fog.m_fSpeed), 4, 0))), 
    new CArrayProp("FogDistances", "The fog distances", (void *)offsetof(EnvSim, m_mgr.m_fog.m_params), 4, sizeof(FogWeatherParams),
    new CGroupProp("FogDistances", "", 0,
    new CCopyProp("ObjectsRelativeZMin", "float", "", (void *)offsetof(FogWeatherParams, m_fNear), 4, 
    new CCopyProp("ObjectsRelativeZMax", "float", "", (void *)offsetof(FogWeatherParams, m_fFar), 4, 
    new CCopyProp("UnderwaterObjectsRelativeZMin", "float", "", (void *)offsetof(FogWeatherParams, m_fDensityMin), 4, 
    new CCopyProp("UnderwaterObjectsRelativeZMax", "float", "", (void *)offsetof(FogWeatherParams, m_fDensityMax), 4, 
    new CCopyProp("CloudsRelativeZMin", "float", "", (void *)offsetof(FogWeatherParams, m_fA), 4, 
    new CCopyProp("CloudsRelativeZMax", "float", "", (void *)offsetof(FogWeatherParams, m_fB), 4, 
    new CCopyProp("SkyRelativeZMin", "float", "", (void *)offsetof(FogWeatherParams, m_fC), 4, 
    new CCopyProp("SkyRelativeZMax", "float", "", (void *)offsetof(FogWeatherParams, m_fD), 4, 
    new CCopyProp("SeaRelativeZMin", "float", "", (void *)offsetof(FogWeatherParams, m_fE), 4, 
    new CCopyProp("SeaRelativeZMax", "float", "", (void *)offsetof(FogWeatherParams, m_fF), 4, 
    new CCopyProp("YScaleForFog", "float", "The Y(height) component of the vertex position is multiplied with this value before fog distance computation on clouds", (void *)offsetof(FogWeatherParams, m_fG), 4, 0))))))))))), 0), 
    new CGroupProp("SeaFoam", "Sea foam settings", 0,
    new CCopyProp("UseSlope", "bool", "If true take into consideration edge angles when computing wave peaks, otherwise consider only relative height", (void *)offsetof(EnvSim, m_mgr.m_bFoamUseSlope), 1, 
    new CCopyProp("IncreaseSpeed", "float", "The new foam is generated with this speed", (void *)offsetof(EnvSim, m_mgr.m_fFoamIncreaseSpeed), 4, 
    new CCopyProp("DecreaseSpeed", "float", "Existing foam is destroyed with this speed", (void *)offsetof(EnvSim, m_mgr.m_fFoamDecreaseSpeed), 4, 
    new CCopyProp("IncreaseAngleMin", "float", "The wave peak angle where we start to increase the foam quantity", (void *)offsetof(EnvSim, m_mgr.m_fFoamIncreaseAngleMin), 4, 
    new CCopyProp("IncreaseAngleMax", "float", "The wave peak angle where the increase speed is maximum", (void *)offsetof(EnvSim, m_mgr.m_fFoamIncreaseAngleMax), 4, 
    new CCopyProp("TextureScale", "float", "Foam texture scale coeff", (void *)offsetof(EnvSim, m_mgr.m_fFoamTextureScale), 4, 
    new CCopyProp("MaskTextureScale", "float", "Foam mask texture scale coeff", (void *)offsetof(EnvSim, m_mgr.m_fFoamMaskTextureScale), 4, 
    new CCopyProp("WindSpeed", "float", "WindSpeed", (void *)offsetof(EnvSim, m_mgr.m_fFoamWindSpeed), 4, 
    new CCopyProp("AnimationSpeed", "float", "AnimationSpeed", (void *)offsetof(EnvSim, m_mgr.m_fFoamAnimationSpeed), 4, 0))))))))), 
    new CArrayProp("Sky", "Sky parameters for different sun azimuth angles. The angles start from 90 degrees (zenith) and vary with a 15 degrees step to -90 degrees", (void *)offsetof(EnvSim, m_mgr.m_sky), 0xD, sizeof(EnvSkyParams),
    new CGroupProp("", "", 0,
    new CCopyProp("SunAltitudeAngle", "float", "The sun altitude angle corresponding to following values", (void *)offsetof(EnvSkyParams, m_fSunAltitudeAngle), 4, 
    new CCopyProp("SunRelativeSize", "float", "1.0f is normal size, the sun is larger at sunrise/sunset", (void *)offsetof(EnvSkyParams, m_fSunRelativeSize), 4, 
    new CCopyProp("SkyTextureIndex", "int", "Textures are arranged in column major order. -1 means no texture at this position", (void *)offsetof(EnvSkyParams, m_nSkyTextureIndex), 4, 0))), 0), 0)))))))))));
}
ENG_ASSERT_OFFSET(EnvSim, m_bShowInfo, 0x538);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_bUseControllersWeatherData, 0xa0);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fUpdateTime, 0xb8);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fOverHorizon, 0x12c);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fUnderHorizon, 0x130);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fLightOverHorizon, 0x134);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunAltitudeAngleScale, 0x110);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunReflectAngle, 0x114);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fMaxUnderwaterSunLightAngle, 0x118);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunHaloStartFade, 0x138);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunHaloEndFade, 0x13c);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunHaloReflectionStartFade, 0x140);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunHaloReflectionFade, 0x144);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fSunRadius, 0x104);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fMoonRadius, 0x108);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fStarsRadius, 0x10c);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fStartWindSpeed, 0x40c);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fStartWindHeading, 0x408);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fEndWindSpeed, 0x414);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fEndWindHeading, 0x410);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fWindHeadingChangeSpeed, 0x3f0);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fWindSpeedChangeSpeed, 0x3f4);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_waves, 0x1e4);
ENG_ASSERT_SIZE(EnvWaveParams, 0x3c);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fWindSpeed, 0x0);
ENG_ASSERT_OFFSET(EnvWaveParams, m_vScale, 0x4);
ENG_ASSERT_OFFSET(EnvWaveParams, m_vBumpScale, 0x14);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fFresnelCoef, 0x20);
ENG_ASSERT_OFFSET(EnvWaveParams, m_nLargeWavesArmonics, 0x24);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fLargeWavesCoef, 0x28);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fSeaSpeed, 0x2c);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fReflIntensity, 0x30);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fReflBias, 0x34);
ENG_ASSERT_OFFSET(EnvWaveParams, m_fWindCoef, 0x38);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fog.m_nCurrent, 0x2f8);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fog.m_nTarget, 0x2fc);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fog.m_fSpeed, 0x300);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fog.m_params, 0x30c);
ENG_ASSERT_SIZE(FogWeatherParams, 0x2c);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fNear, 0x0);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fFar, 0x4);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fDensityMin, 0x8);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fDensityMax, 0xc);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fA, 0x10);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fB, 0x14);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fC, 0x18);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fD, 0x1c);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fE, 0x20);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fF, 0x24);
ENG_ASSERT_OFFSET(FogWeatherParams, m_fG, 0x28);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_bFoamUseSlope, 0x2d4);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamIncreaseSpeed, 0x2d8);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamDecreaseSpeed, 0x2dc);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamIncreaseAngleMin, 0x2e0);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamIncreaseAngleMax, 0x2e4);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamTextureScale, 0x2e8);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamMaskTextureScale, 0x2ec);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamWindSpeed, 0x2f4);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_fFoamAnimationSpeed, 0x2f0);
ENG_ASSERT_OFFSET(EnvSim, m_mgr.m_sky, 0x148);
ENG_ASSERT_SIZE(EnvSkyParams, 0xc);
ENG_ASSERT_OFFSET(EnvSkyParams, m_fSunAltitudeAngle, 0x0);
ENG_ASSERT_OFFSET(EnvSkyParams, m_fSunRelativeSize, 0x4);
ENG_ASSERT_OFFSET(EnvSkyParams, m_nSkyTextureIndex, 0x8);
EnvSimClass g_EnvSimClass;

// FUNCTION: ENVSIM 0x1000b230
unsigned int EnvSim::GetClassID() { return ENVSIM_CLASSID; }

// FUNCTION: ENVSIM 0x1000b260
EnvSim::EnvSim(sRuntimeInstance **list, sRuntimeInstance *root) : sRenderController(list), m_mgr(sCamera::camlist, root)
{
    m_bInit = false;
    m_bShowInfo = false;
    m_nTimeScale = 1;
}

// FUNCTION: ENVSIM 0x1000b2b0
bool EnvSim::IsKindOf(unsigned int classID) { return classID == ENVSIM_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x1000b2e0
sRuntimeClass *EnvSim::GetRuntimeClass() { return &g_EnvSimClass; }

MsgNet::TObjectCreator<CNSEnvMgrMsg, NSENVMGRMSG_NETTYPE> CNSEnvMgrMsg::s_creator;
MsgNet::TObjectCreator<CNSEnvMgrTimeMsg, NSENVMGRTIMEMSG_NETTYPE> CNSEnvMgrTimeMsg::s_creator;
MsgNet::TObjectCreator<CNSEnvMgrDateTimeMsg, NSENVMGRDATETIMEMSG_NETTYPE> CNSEnvMgrDateTimeMsg::s_creator;

static float s_fLastMoonAzimuth;    // .bss 0x1002020c

// The moon: position, orientation towards the sun, phase
// FUNCTION: ENVSIM 0x1000b610
bool SEnvMgr::UpdateMoon()
{
    sObject *moon = m_pMoonObj;
    if (!moon)
        return false;
    moon->local.t[0] = m_vMoonPos[0];
    moon->local.t[1] = m_vMoonPos[1];
    moon->local.t[2] = m_vMoonPos[2];
    float d[3], up[3];
    FastNormalize(d, m_pMoonObj->local.t);
    d[0] = -d[0];
    d[1] = -d[1];
    up[0] = 0.0f;
    up[1] = 1.0f;
    up[2] = 0.0f;
    d[2] = -d[2];
    sObject *sun;
    if (!m_nMoonSide || !(sun = m_pSunObj))
        GetMatrix(m_pMoonObj->local.m, d, up, (GetMatrixMode)5);
    else {
        moon = m_pMoonObj;
        float s[3];
        if (m_nMoonSide == 1) {
            s[0] = sun->local.t[0] - moon->local.t[0];
            s[1] = sun->local.t[1] - moon->local.t[1];
            s[2] = sun->local.t[2] - moon->local.t[2];
        } else {
            s[0] = moon->local.t[0] - sun->local.t[0];
            s[1] = moon->local.t[1] - sun->local.t[1];
            s[2] = moon->local.t[2] - sun->local.t[2];
        }
        FastNormalize(s, s);
        GetMatrix(m_pMoonObj->local.m, d, s, (GetMatrixMode)4);
    }
    m_pMoonObj->local.flag = true;
    m_pMoonObj->UpdateMatrix(1);
    m_pMoonObj->visible = m_pMoonObj->geometry->bboxMax[1] + m_pMoonObj->world.t[1] > 0.0f;
    if (!m_pMoonObj->visible || fabs(s_fLastMoonAzimuth - m_fMoonAzimuth) > PI) {
        UpdateMoonPhase();
        s_fLastMoonAzimuth = m_fMoonAzimuth;
    }
    if (m_pMoon)
        m_pMoon->SetSunAltitude(m_fSunAltitude);
    return true;
}

// The debug display (ShowInfo): a compass, the date and time, the sky colour entries
// FUNCTION: ENVSIM 0x1000b820
bool EnvSim::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (!SH3MOD_FILTERING(SH3F_STARS) || !ModDrawStars(cam, &m_mgr))  // the mod API (5B): the stars' brightness
        DrawStars(cam, m_mgr.m_fStarsRadius, m_mgr.m_fSunLight);
    if (m_bShowInfo) {
        cam->WriteText(0x2EB, 0x68, -1, "N", 0xFF0000FF, -1);
        cam->WriteText(0x318, 0x39, -1, "E", 0xFF0000FF, -1);
        cam->WriteText(0x2EB, 0x0C, -1, "S", 0xFF0000FF, -1);
        cam->WriteText(0x2BA, 0x39, -1, "W", 0xFF0000FF, -1);
        float dir[3];
        cam->world.GetColumn(dir, 2);
        dir[1] = 0;
        if (dir[0] != 0.0f || dir[2] != 0.0f) {
            FastNormalize(dir, dir);
            sPoint pts[4];
            sPoint *list[4];
            pts[0].x = dir[0] * 40.0f + 750.0f;
            pts[0].y = dir[2] * 40.0f + 60.0f;
            pts[0].z = -1.0f;
            pts[0].r = 1.0f;
            pts[0].g = 0.5f;
            pts[0].b = 0.5f;
            pts[0].a = 1.0f;
            pts[0].u = 0;
            pts[0].v = 0;
            pts[0].su = 0;
            pts[0].sv = 0;
            memset(pts[0].uv23, 0, sizeof(pts[0].uv23));
            pts[1].x = 750.0f + dir[2] * 4.0f;
            pts[1].y = 60.0f - dir[0] * 4.0f;
            pts[1].z = -1.0f;
            pts[1].r = 1.0f;
            pts[1].g = 0;
            pts[1].b = 0;
            pts[1].a = 1.0f;
            pts[1].u = 0;
            pts[1].v = 0;
            pts[1].su = 0;
            pts[1].sv = 0;
            memset(pts[1].uv23, 0, sizeof(pts[1].uv23));
            pts[2].x = 750.0f;
            pts[2].y = 60.0f;
            pts[2].z = -1.0f;
            pts[2].r = 1.0f;
            pts[2].g = 0.5f;
            pts[2].b = 0.5f;
            pts[2].a = 1.0f;
            pts[2].u = 0;
            pts[2].v = 0;
            pts[2].su = 0;
            pts[2].sv = 0;
            memset(pts[2].uv23, 0, sizeof(pts[2].uv23));
            pts[3].x = 750.0f - dir[2] * 4.0f;
            pts[3].y = dir[0] * 4.0f + 60.0f;
            pts[3].z = -1.0f;
            pts[3].r = 0;
            pts[3].g = 0;
            pts[3].b = 0;
            pts[3].a = 1.0f;
            pts[3].u = 0;
            pts[3].v = 0;
            pts[3].su = 0;
            pts[3].sv = 0;
            memset(pts[3].uv23, 0, sizeof(pts[3].uv23));
            list[0] = &pts[0];
            list[1] = &pts[1];
            list[2] = &pts[2];
            list[3] = &pts[3];
            static sMaterial s_compass(0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0);
            cam->BeginDrawPrimitive(&s_compass, 4, false);
            cam->DrawPrimitive(list, true);
            cam->EndDrawPrimitive();
        }
        char text[512];
        sprintf(text, "GMT  Time: %02d/%02d/%04d %02d:%02d\nLocal Time: %02d/%02d/%04d %02d:%02d\nTime accel: %d times\nLong/Lat: %+2.5f/%+2.5f",
            m_mgr.m_date.m_nDay, m_mgr.m_date.m_nMonth, m_mgr.m_date.m_nYear, m_mgr.m_date.m_nHour, m_mgr.m_date.m_nMinute,
            m_mgr.m_localDate.m_nDay, m_mgr.m_localDate.m_nMonth, m_mgr.m_localDate.m_nYear, m_mgr.m_localDate.m_nHour, m_mgr.m_localDate.m_nMinute,
            m_nTimeScale, m_mgr.m_fLongitude * 57.295784f, m_mgr.m_fLatitude * 57.295784f);
        cam->WriteText(500, 0x30, -1, text, 0xFFFF00FF, -1);
        int lo, hi;
        float t;
        FindSkyEntries(&lo, &hi, &t, m_mgr.m_sky, m_mgr.m_fSunAltitude);
        sprintf(text, "ColorIndex %d\nColorNextIndex %d\nColorRatio: %+2.5f\n", lo, hi, t);
        cam->WriteText(500, 0x60, -1, text, 0xFFFF00FF, -1);
    }
    return true;
}

// FUNCTION: ENVSIM 0x1000bcc0
CNSEnvMgrMsg::CNSEnvMgrMsg(bool owned) : CMessage(owned)
{
    ENVMGR_MSG_INIT() STAB_DO(m_pMgr = 0)   // COL-28: set by SEnvMgr for its own messages only
}

// FUNCTION: ENVSIM 0x1000bd90
bool CNSEnvMgrMsg::OnReceive(IMessenger *messenger)
{ STAB_RETV(!m_pMgr, true)   // COL-28: a type-created copy has no manager
    m_pMgr->m_net.m_fStormFactor = m_fStormFactor;
    m_pMgr->m_net.m_fMinWindSpeed = m_fMinWindSpeed;
    m_pMgr->m_net.m_fMaxWindSpeed = m_fMaxWindSpeed;
    m_pMgr->m_net.m_nFog = m_nFog;
    m_pMgr->m_net.m_nFogVar = m_nFogVar;
    m_pMgr->m_net.m_nClouds = m_nClouds;
    m_pMgr->m_net.m_nCloudsVar = m_nCloudsVar;
    m_pMgr->m_net.m_nPrecipitation = m_nPrecipitation;
    m_pMgr->m_net.m_nPrecipitationVar = m_nPrecipitationVar;
    m_pMgr->m_net.m_nWindHeading = m_nWindHeading;
    m_pMgr->m_net.m_fWindSpeed = m_fWindSpeed;
    m_pMgr->m_net.m_nWindVar = m_nWindVar;
    m_pMgr->m_net.m_nWeatherHours = m_nWeatherHours;
    m_pMgr->m_net.m_fWindSpeedTarget = m_fWindSpeedTarget;
    m_pMgr->m_net.m_fWindHeadingTarget = m_fWindHeadingTarget;
    m_pMgr->m_net.m_fWindSpeedNow = m_fWindSpeedNow;
    m_pMgr->m_net.m_fWindHeadingNow = m_fWindHeadingNow;
    m_pMgr->m_net.m_nSeed = m_nSeed;
    m_pMgr->m_net.m_fRainTarget = m_fRainTarget;
    m_pMgr->m_net.m_vRainCam[0] = m_vRainCam[0];
    m_pMgr->m_net.m_vRainCam[1] = m_vRainCam[1];
    m_pMgr->m_net.m_vRainCam[2] = m_vRainCam[2];
    m_pMgr->m_net.m_vRainCam[3] = m_vRainCam[3];
    m_pMgr->m_net.m_vRainWind[0] = m_vRainWind[0];
    m_pMgr->m_net.m_vRainWind[1] = m_vRainWind[1];
    m_pMgr->m_net.m_vRainWind[2] = m_vRainWind[2];
    m_pMgr->m_net.m_vRainWind[3] = m_vRainWind[3];
    m_pMgr->m_net.m_vRainWind[4] = m_vRainWind[4];
    m_pMgr->m_net.m_nCloudsChange = m_nCloudsChange;
    m_pMgr->m_net.m_fCloudsFogG = m_fCloudsFogG;
    m_pMgr->m_net.m_fCloudsRainDarkening = m_fCloudsRainDarkening;
    m_pMgr->m_net.m_nCloudsCurrent = m_nCloudsCurrent;
    m_pMgr->m_net.m_fCloudsScrollU = m_fCloudsScrollU;
    m_pMgr->m_net.m_fCloudsScrollV = m_fCloudsScrollV;
    m_pMgr->m_net.m_bCloudsChanging = m_bCloudsChanging;
    m_pMgr->m_net.m_nCloudsFrom = m_nCloudsFrom;
    m_pMgr->m_net.m_nCloudsTo = m_nCloudsTo;
    m_pMgr->m_net.m_fCloudsTransition = m_fCloudsTransition;
    m_pMgr->m_net.m_fCloudsWindAngle = m_fCloudsWindAngle;
    m_pMgr->m_net.m_nFogCurrent = m_nFogCurrent;
    m_pMgr->m_net.m_nFogTarget = m_nFogTarget;
    m_pMgr->m_net.m_fFogSpeed = m_fFogSpeed;
    m_pMgr->m_net.m_fFogBlend = m_fFogBlend;
    m_pMgr->m_net.m_fFogScale = m_fFogScale;
    m_pMgr->m_net.m_nHour = m_nHour;
    m_pMgr->m_net.m_nMinute = m_nMinute;
    m_pMgr->m_net.m_nSecond = m_nSecond;
    m_pMgr->m_bNetWeather = true;
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 3, GetMultiplayerMaster()->GetMode() == 3))   // COL-28: no session object
        m_pMgr->m_bMPMode3 = true;
    return true;
}

// FUNCTION: ENVSIM 0x1000c070
CNSEnvMgrTimeMsg::CNSEnvMgrTimeMsg(bool owned) : CMessage(owned)
{
    ENVMGR_MSG_INIT() STAB_DO(m_pMgr = 0)   // COL-28: set by SEnvMgr for its own messages only
}

// FUNCTION: ENVSIM 0x1000c140
bool CNSEnvMgrTimeMsg::OnReceive(IMessenger *messenger)
{ STAB_RETV(!m_pMgr, true)   // COL-28: a type-created copy has no manager
    m_pMgr->m_net.m_nTimeScale = m_nTime;
    m_pMgr->m_bNetTime = true;
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 3, GetMultiplayerMaster()->GetMode() == 3))   // COL-28: no session object
        m_pMgr->m_bMPMode3 = true;
    return true;
}

// FUNCTION: ENVSIM 0x1000c1b0
CNSEnvMgrDateTimeMsg::CNSEnvMgrDateTimeMsg(bool owned) : CMessage(owned)
{
    ENVMGR_MSG_INIT() STAB_DO(m_pMgr = 0)   // COL-28: set by SEnvMgr for its own messages only
}

// FUNCTION: ENVSIM 0x1000c280
bool CNSEnvMgrDateTimeMsg::OnReceive(IMessenger *messenger)
{ STAB_RETV(!m_pMgr, true)   // COL-28: a type-created copy has no manager
    m_pMgr->m_nNetDate = m_nDate;
    m_pMgr->m_nNetDateTime = m_nTime;
    m_pMgr->m_bNetDateTime = true;
    if (STAB_SEL(GetMultiplayerMaster() && GetMultiplayerMaster()->GetMode() == 3, GetMultiplayerMaster()->GetMode() == 3))   // COL-28: no session object
        m_pMgr->m_bMPMode3 = true;
    return true;
}

// The sky, the lights and the scene colours for the current sun altitude and weather
// Every colour comes from the EnvColors table, interpolated by the cloud weather (0..2) and the sun
// altitude: cloud colour, ambient light, sun light and its reflection, ship wake colours, the
// sea/underwater colours and fog of the game root.  Lightning is switched on under rain clouds
// when the weather's storm factor (m_fStormFactor, the season value of RandomWeather) exceeds 0.5.
// FUNCTION: ENVSIM 0x1000c400
void SEnvMgr::Update()
{
    UpdateSun();
    UpdateMoon();
    StarPositions(m_fLongitude, m_fLatitude, &m_date, m_fStarsRadius);
    UpdateSky();
    float w = 0.0f;
    if (m_pClouds && m_pColors) {
        w = m_pClouds->GetWeather();
        m_pClouds->m_dwColor40 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwClouds));
    }
    Flash *flash = m_pFlash;
    if (flash && !flash->m_bDebug) {
        if (m_fStormFactor > 0.5) {         // P4b: a rainy weather below 2 clears the flag without testing it, as the original
            if (w >= 2.0f) flash->m_bActive = true; else flash->m_bActive = false;
        } else if (flash->m_bActive)
            flash->m_bActive = false;
        if (SH3MOD_LINKED && s_modOwned && s_modLightning >= 0)     // (the mod API, step 3: the provider's lightning)
            flash->m_bActive = s_modLightning != 0;
        if (SH3MOD_FILTERING(SH3F_LIGHTNING))
            ModLightning(flash, w, m_fStormFactor);
    }
    if (m_pAmbientLight && m_pColors) {
        ColorToRGB(m_pAmbientLight->color, m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwAmbientLight)));
        if (SH3MOD_FILTERING(SH3F_LIGHT_COLOR))
            ModLightColor(SH3LIGHT_AMBIENT, m_pAmbientLight, false, w, m_fSunAltitude);
        m_pAmbientLight->dirty = true;
    }
    if (m_pSunLight && m_pColors) {
        unsigned int c = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwSunLight));
        ColorToRGB(m_pSunLight->color, c);
        ColorToRGB(m_pSunLight->diffuse, c);
        m_pSunLight->intensity = m_pColors->GetFloat(w, m_fSunAltitude, offsetof(EnvColorSet, m_fSunLightMul));
        if (SH3MOD_FILTERING(SH3F_LIGHT_COLOR))
            ModLightColor(SH3LIGHT_SUN, m_pSunLight, true, w, m_fSunAltitude);
        if (m_pClouds) {
            m_pClouds->m_dwColor44 = c;
            m_pSunLight->world.GetColumn(m_pClouds->m_vDir48, 1);
        }
        m_pSunLight->dirty = true;
    }
    if (m_pSunReflection && m_pColors) {
        ColorToRGB(m_pSunReflection->color, m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwSunReflect)));
        if (SH3MOD_FILTERING(SH3F_LIGHT_COLOR))
            ModLightColor(SH3LIGHT_SUN_REFLECTION, m_pSunReflection, false, w, m_fSunAltitude);
        m_pSunReflection->dirty = true;
    }
    if (m_pColors) {
        g_dwShipWakeColor = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwShipWakeAbove));
        g_dwShipWakeColor2 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwShipWakeUnder));
        if (m_pFastGenClass)
            m_pFastGenClass->Message(0, g_dwShipWakeColor, 0);   // FastParticleGeneratorClass: the ship wake colour
    }
    if (m_pRoot) {
        if (m_pColors) {
            unsigned int c10 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwWaterLight));
            unsigned int c14 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwWaterDark));
            ColorToRGB(&EnvGameRoot(m_pRoot)->m_water.m_sea.m_lightColorR, c10);
            ColorToRGB(&EnvGameRoot(m_pRoot)->m_water.m_sea.m_darkColorR, c14);
            unsigned int c18 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwUnderwaterUp));
            float f1c = m_pColors->GetFloat(w, m_fSunAltitude, offsetof(EnvColorSet, m_fUnderwaterUp));
            unsigned int c20 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwUnderwaterDown));
            float f24 = m_pColors->GetFloat(w, m_fSunAltitude, offsetof(EnvColorSet, m_fUnderwaterDown));
            ColorToVector(c18, EnvGameRoot(m_pRoot)->m_waterColor0, true);
            EnvGameRoot(m_pRoot)->m_waterAlpha0 = f1c;
            ColorToVector(c20, EnvGameRoot(m_pRoot)->m_waterColor1, true);
            EnvGameRoot(m_pRoot)->m_waterAlpha1 = f24;
            unsigned int c8 = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwFog));
            unsigned int cc = m_pColors->GetColor(w, m_fSunAltitude, offsetof(EnvColorSet, m_dwUnderwaterFog));
            EnvGameRoot(m_pRoot)->m_fogAbove.color = c8;
            EnvGameRoot(m_pRoot)->m_fogUnder.color = cc;
            EnvGameRoot(m_pRoot)->m_water.m_reflColor = c8;
        }
        m_fog.GetRange(&EnvGameRoot(m_pRoot)->m_fogAbove.start, &EnvGameRoot(m_pRoot)->m_fogAbove.end);
        if (SH3MOD_FILTERING(SH3F_CREW_FOG_DISTANCE_OBJECT))    // (after H.sie's night vision in GetRange)
            ModFogEnd(SH3F_CREW_FOG_DISTANCE_OBJECT, &EnvGameRoot(m_pRoot)->m_fogAbove.start,
                      &EnvGameRoot(m_pRoot)->m_fogAbove.end, EnvGameRoot(m_pRoot)->m_fogDistance * 10.0f, m_fog.m_nCurrent);
        m_fog.GetEF(&EnvGameRoot(m_pRoot)->m_water.m_fogStart, &EnvGameRoot(m_pRoot)->m_water.m_fogEnd);
        if (SH3MOD_FILTERING(SH3F_CREW_FOG_DISTANCE_SEA))       // (fractions of the camera's far plane)
            ModFogEnd(SH3F_CREW_FOG_DISTANCE_SEA, &EnvGameRoot(m_pRoot)->m_water.m_fogStart,
                      &EnvGameRoot(m_pRoot)->m_water.m_fogEnd,
                      sCamera::activeCamera ? sCamera::activeCamera->zFar * 10.0f : 0.0f, m_fog.m_nCurrent);
        EnvGameRoot(m_pRoot)->m_water.m_foam->m_dayColor = g_dwShipWakeColor;
        EnvGameRoot(m_pRoot)->m_water.m_foam->m_nightColor = g_dwShipWakeColor2;
    }
}

#define ENV_MSG_INT(v)  st->SerializeInt(*(int *)&(v))

// FUNCTION: ENVSIM 0x1000c820
void CNSEnvMgrMsg::Serialize(CMsgStream *s)
{
    CEnvMsgStream *st = (CEnvMsgStream *)s;
    st->SerializeByte(&m_To.machine);
    st->SerializeShort(&m_To.id);
    ENV_MSG_INT(m_fStormFactor);
    ENV_MSG_INT(m_fMinWindSpeed);
    ENV_MSG_INT(m_fMaxWindSpeed);
    st->SerializeByte((unsigned char *)&m_nFog);
    st->SerializeByte((unsigned char *)&m_nFogVar);
    st->SerializeByte((unsigned char *)&m_nClouds);
    st->SerializeByte((unsigned char *)&m_nCloudsVar);
    st->SerializeByte((unsigned char *)&m_nPrecipitation);
    st->SerializeByte((unsigned char *)&m_nPrecipitationVar);
    ENV_MSG_INT(m_nWindHeading);
    ENV_MSG_INT(m_fWindSpeed);
    st->SerializeByte((unsigned char *)&m_nWindVar);
    ENV_MSG_INT(m_nWeatherHours);
    ENV_MSG_INT(m_fWindSpeedTarget);
    ENV_MSG_INT(m_fWindHeadingTarget);
    ENV_MSG_INT(m_fWindSpeedNow);
    ENV_MSG_INT(m_fWindHeadingNow);
    ENV_MSG_INT(m_nSeed);
    ENV_MSG_INT(m_fRainTarget);
    ENV_MSG_INT(m_vRainCam[0]);
    ENV_MSG_INT(m_vRainCam[1]);
    ENV_MSG_INT(m_vRainCam[2]);
    ENV_MSG_INT(m_vRainCam[3]);
    ENV_MSG_INT(m_vRainWind[0]);
    ENV_MSG_INT(m_vRainWind[1]);
    ENV_MSG_INT(m_vRainWind[2]);
    ENV_MSG_INT(m_vRainWind[3]);
    ENV_MSG_INT(m_vRainWind[4]);
    ENV_MSG_INT(m_nCloudsChange);
    ENV_MSG_INT(m_fCloudsFogG);
    ENV_MSG_INT(m_fCloudsRainDarkening);
    ENV_MSG_INT(m_nCloudsCurrent);
    ENV_MSG_INT(m_fCloudsScrollU);
    ENV_MSG_INT(m_fCloudsScrollV);
    st->SerializeByte((unsigned char *)&m_bCloudsChanging);
    ENV_MSG_INT(m_nCloudsFrom);
    ENV_MSG_INT(m_nCloudsTo);
    ENV_MSG_INT(m_fCloudsTransition);
    ENV_MSG_INT(m_fCloudsWindAngle);
    ENV_MSG_INT(m_nFogCurrent);
    ENV_MSG_INT(m_nFogTarget);
    ENV_MSG_INT(m_fFogSpeed);
    ENV_MSG_INT(m_fFogBlend);
    ENV_MSG_INT(m_fFogScale);
    ENV_MSG_INT(m_nHour);
    ENV_MSG_INT(m_nMinute);
    ENV_MSG_INT(m_nSecond);
}

// FUNCTION: ENVSIM 0x1000cd40
void CNSEnvMgrTimeMsg::Serialize(CMsgStream *s)
{
    CEnvMsgStream *st = (CEnvMsgStream *)s;
    st->SerializeByte(&m_To.machine);
    st->SerializeShort(&m_To.id);
    st->SerializeInt(m_nTime);
}

// FUNCTION: ENVSIM 0x1000cd90
void CNSEnvMgrDateTimeMsg::Serialize(CMsgStream *s)
{
    CEnvMsgStream *st = (CEnvMsgStream *)s;
    st->SerializeByte(&m_To.machine);
    st->SerializeShort(&m_To.id);
    st->SerializeInt(m_nDate);
    st->SerializeInt(m_nTime);
}

// Set up: finds the sky objects and controllers, the date, time and place, the weather, the
// messages; true when the sun and the moon objects exist
// FUNCTION: ENVSIM 0x1000cdf0
bool SEnvMgr::Init(sObject *obj, int time, int date, float lon, float lat)
{
    m_pSunObj = (sObject *)sObject::globallist->FindByName("Sun");
    m_pMoonObj = (sObject *)sObject::globallist->FindByName("Moon");
    ENV_OBJROOT(obj) = obj;
    sObject *p = obj->parent;
    while (p && !ENV_OBJROOT(obj)->IsKindOf(9)) {
        ENV_OBJROOT(obj) = ENV_OBJROOT(obj)->parent;
        p = ENV_OBJROOT(obj)->parent;
    }
    int hour, minute, year, month, day;
    if (!m_bUseControllersWeatherData && m_pRoot) {
        CMission *m = EnvGameRoot(m_pRoot)->m_mission;
        hour = m->m_nStartHour;
        minute = m->m_nStartMinute;
        year = m->m_nStartYear;
        month = m->m_nStartMonth;
        day = m->m_nStartDay;
    } else {
        hour = time / 100;
        minute = time - hour * 100;
        year = date / 10000;
        month = (date - year * 10000) / 100;
        day = date - (year * 100 + month) * 100;
    }
    m_date.m_nMonth = month;
    m_fOverHorizon *= 0.017453292f;
    m_fLastUpdate = m_fTime;
    m_date.m_nYear = year;
    m_fUnderHorizon = -(m_fUnderHorizon * 0.017453292f);
    m_date.m_nDay = day;
    m_fSunHaloStartFade *= 0.017453292f;
    m_fSunHaloEndFade *= 0.017453292f;
    m_fSunHaloReflectionStartFade *= 0.017453292f;
    m_fSunHaloReflectionFade *= 0.017453292f;
    float l = m_fLightOverHorizon * 0.01f;
    if (!(1.0f < l) && 0.0f > l)        // P4b: a NaN is kept, as the original
        l = 0.0f;
    else if (1.0f < l)
        l = 1.0f;
    m_fLightOverHorizon = l;
    if (!m_bUseControllersWeatherData && m_pRoot) {
        lat = g_f1002004c * 0.0f;
        m_fX = lat;
    } else {
        m_fX = g_f1002004c * lon;
        lat = g_f1002004c * lat;
    }
    sRuntimeInstance *root = m_pRoot;
    m_fZ = lat;
    if (root) {
        float *pos = EnvGameRoot(root)->m_loader->root->local.t, *player = EnvGameRoot(root)->m_player->local.t;
        float x = pos[0] + player[0], z = player[2] + pos[2];
        x *= 0.01f; x *= 0.0083333f; m_fLongitude = x * 0.017453292f;
        z *= 0.01f; z *= 0.0083333f; m_fLatitude = z * 0.017453292f;
    } else {
        m_fLatitude = 0;
        m_fLongitude = 0;
    }
    m_date.SetZoneFromLongitude(m_fLongitude);
    m_date.SetTime((float)((hour * 60 + minute) * 60));
    m_date.SetZone(0);
    m_startDate = m_date;
    m_localDate = m_date;
    m_localDate.MoveToLongitude(m_fLongitude);
    m_fTime = m_fLastUpdate = (float)((m_date.m_nHour * 60 + m_date.m_nMinute) * 60);
    SunHorizontal(m_fLongitude, m_fLatitude, &m_date, &m_fSunAltitude, &m_fSunAzimuth, m_unused_94);
    float alt = m_fSunAltitudeAngleScale * m_fSunAltitude;
    m_fSunAltitude = alt;
    float min = -(m_fMaxUnderwaterSunLightAngle * 0.017453292f);
    if (alt < min)
        alt = min;
    SphericalToCartesian(m_fSunAzimuth, alt, m_fSunRadius, m_vSunPos);
    MoonHorizontal(m_fLongitude, m_fLatitude, &m_date, &m_fMoonAltitude, &m_fMoonAzimuth, m_unused_B4);
    SphericalToCartesian(m_fMoonAzimuth, m_fMoonAltitude, m_fMoonRadius, m_vMoonPos);
    m_fDayFraction = (float)DayFraction(&m_date);
    if (SH3MOD_FILTERING(SH3F_MOON_PHASE))
        m_fDayFraction = ModMoonPhase(m_date, m_fDayFraction);
    for (sObject *c = obj->child; c; c = c->sibling) {
        char *name = c->name;
        if (!strcmp(name, "SkyColor")) {
            m_pSky = (Sky *)ENV_OBJCTLS(c)->FindByID(0, SKY_CLASSID, 0);
            if (m_pSky)
                m_pSky->SetTiles((SkyTileDesc *)m_sky);
        } else if (!strcmp(name, "Sun"))
            m_pSun = (Sun *)ENV_OBJCTLS(c)->FindByID(0, SUN_CLASSID, 0);
        else if (!strcmp(name, "Moon"))
            m_pMoon = (Moon *)ENV_OBJCTLS(c)->FindByID(0, MOON_CLASSID, 0);
        else if (!strcmp(name, "Clouds"))
            m_pClouds = (Clouds *)ENV_OBJCTLS(c)->FindByID(0, CLOUDS_CLASSID, 0);
        else if (!strcmp(name, "Flash"))
            m_pFlash = (Flash *)((sRuntimeInstance *)c->controllers)->FindByID(0, FLASH_CLASSID, 0);
        else if (!strcmp(name, "Rain"))
            m_pRain = (Rain *)ENV_OBJCTLS(c)->FindByID(0, RAIN_CLASSID, 0);
        else if (c->GetClassID() == 0xD)
            m_pAmbientLight = (sLight *)c;
        else if (c->GetClassID() == 0xE) {
            if (!strcmp(c->name, "SunLight"))
                m_pSunLight = (sLight *)c;
            if (!strcmp(c->name, "SunReflection")) {
                m_pSunReflection = (sLight *)c;
                ColorToRGB(m_pSunReflection->diffuse, 0);
            }
        }
    }
    m_pEnvData = obj->subObjects->FindByID(0, 0x2C913C15, 0);
    m_pColors = (EnvColors *)obj->subObjects->FindByID(0, ENVCOLORS_CLASSID, 0);
    UpdateMoonPhase();
    Update();
    root = m_pRoot;
    m_fWeatherTimer = 0;
    if (!root || !EnvGameRoot(root)->m_mission) {
        m_nFogType = 0;
        m_nCloudsType = 0;
        m_nPrecipitation = 0;
        if (!m_bUseControllersWeatherData) {
            m_fStartWindHeading = 0;
            m_fStartWindSpeed = 5.0f;
        }
    } else {
        m_nCloudsType = EnvGameRoot(root)->m_mission->m_nClouds;
        if (m_nCloudsType == 2)
            m_nPrecipitation = EnvGameRoot(root)->m_mission->m_nPrecipitation;
        else
            m_nPrecipitation = 0;
        int fog = EnvGameRoot(root)->m_mission->m_nFog;
        int fmin, fmax;
        GetFogRange(m_nCloudsType, &fmin, &fmax);
        if (fog <= fmin)
            fog = fmin;
        if (fog >= fmax)
            fog = fmax;
        if (m_nPrecipitation)
            fog = 3;
        m_nFogType = fog;
        if (!m_bUseControllersWeatherData) {
            float h = (float)EnvGameRoot(root)->m_mission->m_nWindHeading;
            m_fStartWindHeading = h;
            m_fEndWindHeading = h;
            float s = EnvGameRoot(root)->m_mission->m_fWindSpeed;
            m_fStartWindSpeed = s;
            m_fEndWindSpeed = s;
        }
    }
    if (m_pClouds) {
        m_pClouds->SetWindHeading(m_fStartWindHeading);
        m_pClouds->m_fWindSpeed = m_fStartWindSpeed;
        m_fog.GetAB(&m_pClouds->m_fFogA, &m_pClouds->m_fFogB);
        m_pClouds->m_fFogG = m_fog.GetG();
        if (!m_bUseControllersWeatherData) {
            m_pClouds->m_nCurrentWeather = m_nCloudsType;
            m_pClouds->m_nChangeToWeather = m_nCloudsType;
        }
    }
    if (!m_bUseControllersWeatherData) {
        m_fog.m_nCurrent = m_nFogType;
        m_fog.m_nTarget = m_nFogType;
    }
    if (m_pRoot) {
        m_fog.GetRange(&EnvGameRoot(m_pRoot)->m_fogAbove.start, &EnvGameRoot(m_pRoot)->m_fogAbove.end);
        EnvGameRoot(m_pRoot)->m_precipitation = (float)m_nPrecipitation * 0.5f;
        if (m_pRain) {
            m_pRain->m_fIntensity = EnvGameRoot(m_pRoot)->m_precipitation;
            m_pRain->m_fTargetIntensity = EnvGameRoot(m_pRoot)->m_precipitation;
        }
        m_fog.GetEF(&EnvGameRoot(m_pRoot)->m_water.m_fogStart, &EnvGameRoot(m_pRoot)->m_water.m_fogEnd);
    }
    UpdateWaves(0.0f);
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_enabled = m_bFoamUseSlope;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_buildUpRate = m_fFoamIncreaseSpeed;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_decreaseRate = m_fFoamDecreaseSpeed;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_minSlope = m_fFoamIncreaseAngleMin;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_maxSlope = m_fFoamIncreaseAngleMax;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_dayColor = -1;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_nightColor = -1;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_textureScale = m_fFoamTextureScale;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_maskTextureScale = m_fFoamMaskTextureScale;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_scrollSpeed = m_fFoamWindSpeed;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_fps = m_fFoamAnimationSpeed;
    EnvGameRoot(m_pRoot)->m_water.m_foam->m_wind = m_fStartWindSpeed;
    m_pFastGenClass = sRuntimeClass::GetRuntimeClass("FastParticleGenerator");
    m_fGenTimer = 0;
    m_bGenActive = false;
    m_fMinWindSpeed = 0.45f;
    m_fMaxWindSpeed = 15.0f;
    MsgNet::TIDManager<IBaseObject> *mgr = MsgNet::GetDefaultIDManager();
    MsgNet::GetDefaultMessenger();
    unsigned char world = mgr->SetCrtWorld(0);
    SIDNet id = mgr->RegisterObject(this);
    m_ID = id;
    mgr->SetCrtWorld(world);
    m_pMsg = new CNSEnvMgrMsg(true);
    m_pMsg->m_pMgr = this;
    m_pTimeMsg = new CNSEnvMgrTimeMsg(true);
    m_pTimeMsg->m_pMgr = this;
    m_pDateTimeMsg = new CNSEnvMgrDateTimeMsg(true);
    m_pDateTimeMsg->m_pMgr = this;
    m_bNetWeather = false;
    m_bNetTime = false;
    m_bNetDateTime = false;
    m_bMaster = MsgNet::GetDefaultIDManager()->IsServer() || STAB_SEL(!GetMultiplayerMaster() || !GetMultiplayerMaster()->GetMode(), !GetMultiplayerMaster()->GetMode());     // vf18 is CIDManager::IsServer (bool: only al is defined); SH3A-15: no Multiplayer.Master (act not loaded): master, as single player / SH3A-15
    m_dShipsX = 1e+38;
    m_dShipsZ = 1e+38;
    m_bMPMode3 = false;
    m_fStormFactor = 0;
    m_nShips = 0;
    if (SH3MOD_OWNED(SH3OV_WEATHER) || SH3MOD_DLL_LISTENING(SH3EV_ENV_INIT))
        s_modEnvInit = this;                // (the mod API, step 3: at the first Animate, once a save's weather is in)
    return m_pSunObj && m_pMoonObj;
}

static float RandomRange(float min, float max) { if (min >= max) return max; return (float)((max - min) * (Random32() * 2.3283064365386963e-10) + min); }   // == Flash.cpp's RandomRange (ICF)
static int s_nGusts;                // .bss 0x100202bc

// The weather and the wind of the frame: the multiplayer weather (master: the ships' mean position
// picks a random weather; the others: the received state), the weather changes every few hours,
// the wind towards its target, the fast particle generators' check every 10 s
// Weather change (master, every WeatherHours of game time, scaled by the mission's *Var values
// 0..2 as factor var/2):
//   wind speed target += random(-1..1) * MaxWind * var, clamped to [MinWind, MaxWind]; after two
//     rises in a row the next rise is turned into a drop; heading target += random(-1..1) * var * 180;
//   cloud type += random(-4..4) * var, clamped to 0..2;
//   under rain clouds the rain level (0..2, intensity level / 2) changes the same way and the wind
//     target rises by 7.5 m/s; otherwise no rain;
//   fog target += random(-4..4) * var, clamped to 0..2, then to the cloud type's range; rain -> 3.
// The new state goes to the other machines (CNSEnvMgrMsg; receivers copy it verbatim - the rain
// camera z goes into x, as in the original).  Every frame the current wind turns toward its target
// at WindHeadingChangeSpeed (deg/s, the short way round) and changes speed at
// WindSpeedChangeSpeed; while the 10 s check finds an active ship entry the wind target is capped
// at 6 m/s.  GlobalWind gets the heading and speed / 15.
// FUNCTION: ENVSIM 0x1000d8c0
void SEnvMgr::Animate(float dt)
{
    double x = 0.0;
    double z = 0.0;
    if (!m_pRoot)
        return;
    bool master = false;
    if (m_bMPMode3) {
        master = m_bMaster;
        m_bMaster = false;
    }
    if (m_bMaster) {
        sRuntimeInstance *root = m_pRoot;
        int n = 0;
        m_dShipsX = 1e+38;
        m_nShips = 0;
        m_dShipsZ = 1e+38;
        float *pos = EnvGameRoot(root)->m_loader->root->local.t;
        float *player = EnvGameRoot(root)->m_player->local.t;
        x = player[0] + pos[0];
        z = player[2] + pos[2];
        double dist = sqrt((x - m_dShipsX) * (x - m_dShipsX) + (z - m_dShipsZ) * (z - m_dShipsZ));
        double sx = 0.0;
        double sz = 0.0;
        CUnit **players = EnvGameRoot(root)->m_units->m_pPlayers;   // the multiplayer boats
        // (cl unrolls the 32-slot loop 8 times)
#define ENV_SHIP(k) if (players[i + k]) { CUnit *unit = EnvGameRoot(m_pRoot)->m_units->m_pPlayers[i + k]; n++;             sx = unit->m_dX * 0.1 + sx; sz = unit->m_dZ * 0.1 + sz; }   // the multiplayer boats' positions
        for (int i = 0; i < 32; i++) {
            ENV_SHIP(0)
        }
#undef ENV_SHIP
        if (n) {
            m_nShips = n;
            x = 1.0 / n * sx;
            z = 1.0 / n * sz;
            dist = 1001.0;
        }
        unsigned int seed = Random32();
        if (dist > 1000.0) {
            m_dShipsX = x;
            m_dShipsZ = z;
            RandomWeather(x, z, seed);
        }
    }
#ifdef ENVSIM_CP
    // community patch stiebler.envsim_weather (GWX: cave at +0x356, 3.0): every frame, on every machine;
    // [Stiebler] FoggyStormsMinWind, 0 = not forced
    if (g_cpEnvSim.foggyStorms && g_cpEnvSim.foggyStormsMinWind > 0.0f)
        m_fMinWindSpeed = g_cpEnvSim.foggyStormsMinWind;
#endif
    bool changed = false;
    bool net = false;
    SH3Weather modPrevious = { 0, 0, 0, 0.0f, 0.0f };   // (the mod API, WP5: the targets before the weather step)
    if (!m_bUseControllersWeatherData && m_pRoot) {
        int period = ENV_MISSION(m_nWeatherInterval) * 3600;
        if (m_bMaster) {
            int scale = m_pOwner->m_nTimeScale;
            if (g_n10020048 != scale) {
                g_n10020048 = scale;
                m_pTimeMsg->m_nTime = scale;
                MsgNet::GetDefaultMessenger()->Post(m_pTimeMsg, 0, 0);
            }
#ifdef ENVSIM_CP
            if (g_cpEnvSim.randomFirstPeriod) {     // community patch hsie.weather_timer_random (GWX: +0x3de)
                if (CPEnvSim_WeatherTimer(this, dt, period))
                    net = true;
            } else {
#endif
            float t = dt + m_fWeatherTimer;
            m_fWeatherTimer = t;
            if (t > period) {
                m_fWeatherTimer = t - period;
                net = true;
            }
#ifdef ENVSIM_CP
            }
#endif
            if (SH3MOD_FILTERING(SH3F_WEATHER_DUE) && !SH3MOD_OWNED(SH3OV_WEATHER))    // (0.13: not with a provider)
                net = ModWeatherDue(this, net, dt, period);
        } else {
            if (m_bNetWeather) {
                net = true;
                m_bNetWeather = false;
            }
            if (m_bNetTime) {
                m_pOwner->m_nTimeScale = m_net.m_nTimeScale;
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_nTimeScale = m_net.m_nTimeScale;   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_nTimeScale = m_net.m_nTimeScale;   // COL-27: received weather: null test
                m_bNetTime = false;
            }
        }
        if (net) {
            if (SH3MOD_FILTERING(SH3F_WEATHER_TRANSITION) || SH3MOD_DLL_LISTENING(SH3EV_WEATHER_CHANGED)
                || SH3MOD_OWNED(SH3OV_WEATHER))
                ModWeatherGet(this, &modPrevious);
            if (m_bMaster) {
                if (SH3MOD_FILTERING(SH3F_WEATHER_START) && !SH3MOD_OWNED(SH3OV_WEATHER))    // (0.13)
                    ModWeatherStart(this, period);
                float var = (float)ENV_MISSION(m_nWindRand) * 0.5f;
#ifdef ENVSIM_CP
                float hi = 1.0f;
                if (g_cpEnvSim.badWeather)          // community patch hsie.bad_weather (H.sie: +0x48d)
                    hi = CPEnvSim_BadWeatherWindHigh(this);
                float d = (float)((x87float)RandomRange(-1.0f, hi) * m_fMaxWindSpeed * var);
#else
                float d = (float)((x87float)RandomRange(-1.0f, 1.0f) * m_fMaxWindSpeed * var);
#endif
                if (d > 0.0f) {
                    if (s_nGusts > 1) {
                        d *= -1.0f;
                        s_nGusts = 0;
                    } else
                        s_nGusts++;
                } else
                    s_nGusts = 0;
                m_fEndWindSpeed += d;
                if (m_fEndWindSpeed < m_fMinWindSpeed)
                    m_fEndWindSpeed = m_fMinWindSpeed;
                float modRolled = m_fEndWindSpeed;  // (SH3F_WIND_TARGET's context)
#ifdef ENVSIM_CP
                if (g_cpEnvSim.foggyStorms)         // community patch stiebler.envsim_weather (GWX: +0x4fe)
                    CPEnvSim_StieblerWind(this);
                else
#endif
                if (m_fEndWindSpeed > m_fMaxWindSpeed)
                    m_fEndWindSpeed = m_fMaxWindSpeed;
                if (SH3MOD_FILTERING(SH3F_WIND_TARGET) && !SH3MOD_OWNED(SH3OV_WEATHER))    // (0.13)
                    ModWindTarget(this, modRolled);
                m_fEndWindHeading +=(float)((x87float)RandomRange(-1.0f, 1.0f) * var * 180.0f);
                if (m_fEndWindHeading < 0.0f)
                    m_fEndWindHeading += 360.0f;
                if (m_fEndWindHeading > 360.0f)
                    m_fEndWindHeading -= 360.0f;
                Clouds *clouds = 0;
                if (m_pClouds) {
                    float cv = (float)ENV_MISSION(m_nCloudsRand) * 0.5f;
                    m_pClouds->m_nChangeToWeather += (int)(RandomRange(-4.0f, 4.0f) * cv);
                    if (m_pClouds->m_nChangeToWeather < 0)
                        m_pClouds->m_nChangeToWeather = 0;
                    if (m_pClouds->m_nChangeToWeather > 2)
                        m_pClouds->m_nChangeToWeather = 2;
                    clouds = m_pClouds;
#ifdef ENVSIM_CP
                    if (g_cpEnvSim.badWeather)      // community patch hsie.bad_weather (H.sie: +0x605)
                        CPEnvSim_BadWeatherClouds(clouds);
#endif
                    m_nCloudsType = clouds->m_nChangeToWeather;
                }
                if (m_pRain) {
                    if (clouds->m_nChangeToWeather == 2) {
                        float pv = (float)ENV_MISSION(m_nPrecipitationRand) * 0.5f;
                        int r = (int)(RandomRange(-4.0f, 4.0f) * pv);
                        r += (int)floor(m_pRain->m_fTargetIntensity + m_pRain->m_fTargetIntensity);
                        if (r < 0)
                            r = 0;
                        else if (r > 2)
                            r = 2;
                        m_nPrecipitation = r;
                        m_pRain->m_fTargetIntensity = (float)r * 0.5f;
                        m_fEndWindSpeed += 7.5f;
                        if (m_fEndWindSpeed > m_fMaxWindSpeed)
                            m_fEndWindSpeed = m_fMaxWindSpeed;
                    } else {
                        m_nPrecipitation = 0;
                        m_pRain->m_fTargetIntensity = 0;
                    }
                }
                float fv = (float)ENV_MISSION(m_nFogRand) * 0.5f;
                m_fog.m_nTarget += (int)(RandomRange(-4.0f, 4.0f) * fv);
                if (m_fog.m_nTarget < 0)
                    m_fog.m_nTarget = 0;
                if (m_fog.m_nTarget > 2)
                    m_fog.m_nTarget = 2;
                int fmin, fmax;
                GetFogRange(m_nCloudsType, &fmin, &fmax);
                m_fog.m_nTarget = m_fog.m_nTarget > fmin ? m_fog.m_nTarget : fmin;     // P4b: stored unconditionally, as the original
                if (m_fog.m_nTarget >= fmax)
                    m_fog.m_nTarget = fmax;
                if (m_nPrecipitation)
                    m_fog.m_nTarget = 3;
                if (SH3MOD_FILTERING(SH3F_WEATHER_TRANSITION) && !SH3MOD_OWNED(SH3OV_WEATHER))     // (step 3: not with a provider)
                    ModWeatherStep(this, modPrevious, period);
                ENV_MISSION(m_nFog) = m_fog.m_nTarget;
                FillWeatherMsg(x, z, Random32());
                MsgNet::GetDefaultMessenger()->Post(m_pMsg, 0, 0);
            } else {
                m_fStormFactor = m_net.m_fStormFactor;
                m_fMaxWindSpeed = m_net.m_fMaxWindSpeed;
                m_fMinWindSpeed = m_net.m_fMinWindSpeed;
                ENV_MISSION(m_nFog) = m_net.m_nFog;
                ENV_MISSION(m_nFogRand) = m_net.m_nFogVar;
                ENV_MISSION(m_nClouds) = m_net.m_nClouds;
                ENV_MISSION(m_nCloudsRand) = m_net.m_nCloudsVar;
                ENV_MISSION(m_nPrecipitation) = m_net.m_nPrecipitation;
                ENV_MISSION(m_nPrecipitationRand) = m_net.m_nPrecipitationVar;
                ENV_MISSION(m_nWindHeading) = m_net.m_nWindHeading;
                ENV_MISSION(m_fWindSpeed) = m_net.m_fWindSpeed;
                ENV_MISSION(m_nWindRand) = m_net.m_nWindVar;
                ENV_MISSION(m_nWeatherInterval) = m_net.m_nWeatherHours;
                m_fEndWindHeading = m_net.m_fWindHeadingTarget;
                m_fEndWindSpeed = m_net.m_fWindSpeedTarget;
                m_fStartWindSpeed = m_net.m_fWindSpeedNow;
                m_fStartWindHeading = m_net.m_fWindHeadingNow;
                RandomSeed(m_net.m_nSeed);
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fTargetIntensity = m_net.m_fRainTarget;   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_vCamPos[0] = m_net.m_vRainCam[0];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_vCamPos[1] = m_net.m_vRainCam[1];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_vCamPos[0] = m_net.m_vRainCam[2];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fTimeSinceDraw = m_net.m_vRainCam[3];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fWindSpeed = m_net.m_vRainWind[0];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fWindSpeedTarget = m_net.m_vRainWind[1];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fWindHeading = m_net.m_vRainWind[2];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fWindHeadingTarget = m_net.m_vRainWind[3];   // COL-27: received weather: null test
                if (STAB_SEL(m_pRain != 0, true)) m_pRain->m_fWindTimer = m_net.m_vRainWind[4];   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_nChangeToWeather = STAB_SEL(StabClamp(m_net.m_nCloudsChange, 0, 2), m_net.m_nCloudsChange);   // COL-27: received weather: null test, index 0..2
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_fFogG = m_net.m_fCloudsFogG;   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_fRainDarkening = m_net.m_fCloudsRainDarkening;   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_nCurrentWeather = STAB_SEL(StabClamp(m_net.m_nCloudsCurrent, 0, 2), m_net.m_nCloudsCurrent);   // COL-27: received weather: null test, index 0..2
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_fScrollU = m_net.m_fCloudsScrollU;   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_fScrollV = m_net.m_fCloudsScrollV;   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_bChanging = m_net.m_bCloudsChanging;   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_nFromWeather = STAB_SEL(StabClamp(m_net.m_nCloudsFrom, 0, 2), m_net.m_nCloudsFrom);   // COL-27: received weather: null test, index 0..2
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_nToWeather = STAB_SEL(StabClamp(m_net.m_nCloudsTo, 0, 2), m_net.m_nCloudsTo);   // COL-27: received weather: null test, index 0..2
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_fTransition = m_net.m_fCloudsTransition;   // COL-27: received weather: null test
                if (STAB_SEL(m_pClouds != 0, true)) m_pClouds->m_fWindAngle = m_net.m_fCloudsWindAngle;   // COL-27: received weather: null test
                m_fog.m_nCurrent = STAB_SEL(StabClamp(m_net.m_nFogCurrent, 0, FOG_WEATHER_TYPES - 1), m_net.m_nFogCurrent);   // COL-27: fog index in the table
                m_fog.m_nTarget = STAB_SEL(StabClamp(m_net.m_nFogTarget, 0, FOG_WEATHER_TYPES - 1), m_net.m_nFogTarget);   // COL-27: fog index in the table
                m_fog.m_fSpeed = m_net.m_fFogSpeed;
                m_fog.m_fBlend = m_net.m_fFogBlend;
                m_fog.m_fScale = m_net.m_fFogScale;
                m_date.m_nHour = m_net.m_nHour;
                m_date.m_nMinute = m_net.m_nMinute;
                m_date.m_nSecond = m_net.m_nSecond;
                m_fTime = m_fLastUpdate = m_date.GetTime();
                // GC-16 (B, FixEnvDateAfterLoad): the first frame after an in-mission load (m_bMPMode3: the save's
                // messages came in session mode 3).  The save's date message (CNSEnvMgrDateTimeMsg::OnReceive,
                // original 0x1000c280) has set m_nNetDate and m_bNetDateTime, but its only reader is SetTime's
                // branch for a machine that is not the master (0x10009cd2), and the load's ConfigObject(0) has made
                // this one the master before the first frame: the date stays the one Init read from the mission
                // (the start of the mission or patrol), only the time of day is taken here.  The fix takes the
                // saved year / month / day here too (a date that is no calendar date is ignored), and puts the
                // sky update back by one period so that the next frame's UpdateTime computes sun and moon for
                // the loaded date and time.  A multiplayer client (m_bMPMode3 false) is not touched.
                if (STAB_FIX(FixEnvDateAfterLoad) && m_bMPMode3 && m_bNetDateTime) {
                    int ymd = m_nNetDate, mo = ymd / 100 % 100, d = ymd % 100;
                    if (ymd > 0 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31) {
                        m_date.m_nYear = ymd / 10000;
                        m_date.m_nMonth = mo;
                        m_date.m_nDay = d;
                        m_fLastUpdate = m_fTime - m_fUpdateTime;
                    }
                }
                changed = true;
            }
            if (SH3MOD_DLL_LISTENING(SH3EV_WEATHER_CHANGED) && !(m_bMaster && SH3MOD_OWNED(SH3OV_WEATHER)))
                ModWeatherChanged(this, modPrevious, !m_bMaster);   // (step 3: a provider's step raises its own)
        }
    }
    if (SH3MOD_LINKED && (s_modEnvInit == this || SH3MOD_OWNED(SH3OV_WEATHER) || s_modOwned))     // the mod API, step 3
        ModWeatherFrame(this, dt, net && !changed, changed, modPrevious);
    float t = dt + m_fGenTimer;
    m_fGenTimer = t;
    if (t > 10.0f) {
        m_fGenTimer = 0;
        m_bGenActive = false;
        // Is a land location (one with a file) in one of the terrain's sectors?
        for (int i = 0; i < EnvGameRoot(m_pRoot)->m_terrain->m_numSectors; i++) {
            CTerrain *terrain = EnvGameRoot(m_pRoot)->m_terrain;
            CTerrainSector *sector = terrain->m_sectors[i];
            int key = sector->m_gridY << 16 | sector->m_gridX;
            for (LocationMap::iterator it = terrain->m_locations.find(key); it != terrain->m_locations.end(); ++it) {
                if (it->first != key)
                    break;
                if (it->second->m_file)
                    m_bGenActive = true;
            }
            if (m_bGenActive)
                break;
        }
    }
    if (m_bGenActive)
        m_fEndWindSpeed = m_fEndWindSpeed < 6.0f ? m_fEndWindSpeed : 6.0f;
    if (fabs(m_fEndWindHeading - m_fStartWindHeading) > dt * m_fWindHeadingChangeSpeed || changed) {
        float s = m_fEndWindHeading > m_fStartWindHeading ? 1.0f : -1.0f;
        float d = -(m_fStartWindHeading - m_fEndWindHeading);     // P4b: computed afresh, unrounded (== end - start exactly), as the original
        if (d > 180.0f || d < -180.0f)
            s *= -1.0f;
        float h = s * m_fWindHeadingChangeSpeed; h = h * dt + m_fStartWindHeading;      // P4b: (s * speed) * dt, the original's order
        h -= (float)(int)(h * 0.0027777778f) * 360.0f;
        m_fStartWindHeading = h;
        if (h < 0.0f)
            m_fStartWindHeading = h + 360.0f;
        if (m_fStartWindHeading >= 360.0f)
            m_fStartWindHeading -= 360.0f;
        if (m_pClouds)
            m_pClouds->SetWindHeading(m_fStartWindHeading);
        // GC-18 (B, FixSeaWindDirection): 1.4b writes the sea's wind direction (read by the bump scroll, the rain
        // and the flags) only in UpdateWaves, which runs only while the wind SPEED changes (below); with the speed
        // at its target or clamp (MaxWind, MinWind) the heading turns for the report, the clouds and GlobalWind
        // while the sea keeps its old direction.  The fix writes the direction (UpdateWaves' own expressions) with
        // every heading change; nothing else of UpdateWaves runs (the wave rebuilds and the bump steps keep 1.4b's
        // timing)
        if (STAB_FIX(FixSeaWindDirection)) {
            EnvGameRoot(m_pRoot)->m_water.m_sea.m_windDir[0] = (float)sin((m_fStartWindHeading + 180.0f) * 0.017453292f);
            EnvGameRoot(m_pRoot)->m_water.m_sea.m_windDir[1] = 0;
            EnvGameRoot(m_pRoot)->m_water.m_sea.m_windDir[2] = (float)cos((m_fStartWindHeading + 180.0f) * 0.017453292f);
        }
    }
    if (fabs(m_fEndWindSpeed - m_fStartWindSpeed) > 0.0f || changed) {
        float s = m_fEndWindSpeed > m_fStartWindSpeed ? 1.0f : -1.0f;
        m_fStartWindSpeed = s * m_fWindSpeedChangeSpeed * dt + m_fStartWindSpeed;
        if (m_fStartWindSpeed < m_fMinWindSpeed)
            m_fStartWindSpeed = m_fMinWindSpeed;
        if (m_fStartWindSpeed > m_fMaxWindSpeed)
            m_fStartWindSpeed = m_fMaxWindSpeed;
        if (m_pClouds)
            m_pClouds->m_fWindSpeed = m_fStartWindSpeed;
        UpdateWaves(dt);
        EnvGameRoot(m_pRoot)->m_water.m_foam->m_scrollSpeed = m_fFoamWindSpeed;
        EnvGameRoot(m_pRoot)->m_water.m_foam->m_wind = m_fStartWindSpeed;
    }
    if (m_pClouds) {
        m_fog.GetAB(&m_pClouds->m_fFogA, &m_pClouds->m_fFogB);
        m_pClouds->m_fFogG = m_fog.GetG();
    }
    GlobalWind::SetWind(m_fStartWindHeading, m_fStartWindSpeed * 0.06666667f);
    if (m_bMPMode3) {
        m_bMaster = master;
        m_bMPMode3 = false;
    }
}

// The environment's tick: first-time Init (default time 0x4B0 = 12:00, date 0x128A4AA =
// 19440810), then the network clock, the clock scaled by the time compression (m_nTimeScale),
// the sky update when needed and the weather/wind animation.
// FUNCTION: ENVSIM 0x1000e790
void EnvSim::Action(float dt)
{
    if (!m_bInit) {
        sObject *obj = (sObject *)target;
        if (!obj)
            return;
        if (!obj->geometry)
            ((sObject *)target)->geometry = new sGeometry(0);     // P4b: target re-read after the allocation, as the original
        m_mgr.Init((sObject *)target, 0x4B0, 0x128A4AA, 0, 0);
        m_mgr.m_pOwner = this;
        m_mgr.Update();
        m_bInit = true;
    }
    m_mgr.SetTime(dt, m_nTimeScale);
    if (m_mgr.UpdateTime(m_nTimeScale * dt))
        m_mgr.Update();
    m_mgr.Animate(m_nTimeScale * dt);
    if (m_mgr.m_pClouds)
        m_mgr.m_pClouds->m_nTimeScale = m_nTimeScale;
    if (m_mgr.m_pRain)
        m_mgr.m_pRain->m_nTimeScale = m_nTimeScale;
}

// In-class and template members:
// FUNCTION: ENVSIM 0x10008140
// CEnvMsgStream::ReadInt (in-class, in the header)
// FUNCTION: ENVSIM 0x10008760
// SEnvMgr::GetID
// FUNCTION: ENVSIM 0x10009d20
// SEnvMgr::GetInterface
// FUNCTION: ENVSIM 0x10009d40
// SEnvMgr::GetObjectType
// FUNCTION: ENVSIM 0x1000b240
// ??_GEnvSimClass
// FUNCTION: ENVSIM 0x1000b2f0
// EnvSim::AfterRender
// FUNCTION: ENVSIM 0x1000b300
// TObjectCreator<CNSEnvMgrMsg>::GetCreator
// FUNCTION: ENVSIM 0x1000b310
// TObjectCreator<CNSEnvMgrMsg>::GetName
// FUNCTION: ENVSIM 0x1000b320
// TEnvMgrMsg::GetInterface
// FUNCTION: ENVSIM 0x1000b340
// TObjectCreator<CNSEnvMgrTimeMsg>::GetCreator
// FUNCTION: ENVSIM 0x1000b350
// TObjectCreator<CNSEnvMgrTimeMsg>::GetName
// FUNCTION: ENVSIM 0x1000b360
// TObjectCreator<CNSEnvMgrDateTimeMsg>::GetCreator
// FUNCTION: ENVSIM 0x1000b370
// TObjectCreator<CNSEnvMgrDateTimeMsg>::GetName
// FUNCTION: ENVSIM 0x1000b380
// TEnvMgrMsg::GetPhysicalDest
// FUNCTION: ENVSIM 0x1000b390
// TEnvMgrMsg::GetID
// FUNCTION: ENVSIM 0x1000b3a0
// TEnvMgrMsg<0xa930>::GetObjectType
// FUNCTION: ENVSIM 0x1000b3b0
// TEnvMgrMsg<0xa92e>::GetObjectType
// FUNCTION: ENVSIM 0x1000b3c0
// TEnvMgrMsg<0xa92f>::GetObjectType
// FUNCTION: ENVSIM 0x1000b3d0
// TObjectCreator::OnUnRegister
// FUNCTION: ENVSIM 0x1000b3e0
// ??_G TObjectCreator<CNSEnvMgrMsg>
// FUNCTION: ENVSIM 0x1000b420
// ??_G TObjectCreator<CNSEnvMgrTimeMsg>
// FUNCTION: ENVSIM 0x1000b460
// ??_G TObjectCreator<CNSEnvMgrDateTimeMsg>
// FUNCTION: ENVSIM 0x1000b4a0
// CEnvMsgStream::SerializeShort (in-class, in the header)
// FUNCTION: ENVSIM 0x1000b560
// CEnvMsgStream::WriteInt (in-class, in the header)
// FUNCTION: ENVSIM 0x1000b5b0
// EnvSimClass::CreateInstance
// FUNCTION: ENVSIM 0x1000b5f0
// ??_GSEnvMgr
// FUNCTION: ENVSIM 0x1000b7f0
// ??_GEnvSim
// FUNCTION: ENVSIM 0x1000bd50
// ??_GCNSEnvMgrMsg
// FUNCTION: ENVSIM 0x1000c100
// ??_GCNSEnvMgrTimeMsg
// FUNCTION: ENVSIM 0x1000c240
// ??_GCNSEnvMgrDateTimeMsg
// FUNCTION: ENVSIM 0x1000c300
// TObjectCreator<CNSEnvMgrMsg>::CreateObject
// FUNCTION: ENVSIM 0x1000c330
// TObjectCreator<CNSEnvMgrTimeMsg>::CreateObject
// FUNCTION: ENVSIM 0x1000c360
// TObjectCreator<CNSEnvMgrDateTimeMsg>::CreateObject
// FUNCTION: ENVSIM 0x1000c390
// CEnvMsgStream::SerializeByte
// FUNCTION: ENVSIM 0x100148a0
// dynamic initializer
// FUNCTION: ENVSIM 0x100148d0
// dynamic initializer
// FUNCTION: ENVSIM 0x10014900
// dynamic initializer
// FUNCTION: ENVSIM 0x1000d850
// std::multimap<int, CLocation *>::find (CTerrain::m_locations)
