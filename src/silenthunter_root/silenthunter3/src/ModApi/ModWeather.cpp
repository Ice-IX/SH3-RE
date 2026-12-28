// ModWeather.cpp -- the weather provider, the override role SH3OV_WEATHER (docs/modernization/MOD_API_STEP3_WORKPLAN.md
// WP1).  Host side: the owner's callbacks, SetWeather's pending state and the provider's report values.  The game's
// side (EnvSim SEnvMgr::Init / Animate) asks through SH3MOD_OVERRIDE(SH3OV_WEATHER, SH3MOD_WEATHER_*, ...) and applies
// the state with the game's rules.  Compiled only with SH3MOD_ENABLED.
#include "ModInternal.h"
#include "ModFilterHooks.h"                 // SH3MOD_WEATHER_INIT / _UPDATE / _PENDING
#include <math.h>
#include <string.h>

namespace sh3mod
{
namespace
{
const sh3u32 kStateMask = SH3WS_CLOUDS | SH3WS_PRECIPITATION | SH3WS_FOG | SH3WS_WIND | SH3WS_WIND_NOW |
                          SH3WS_WIND_LIMITS | SH3WS_LIGHTNING | SH3WS_WAVES | SH3WS_REPORT | SH3WS_FOG_IN_RAIN |
                          SH3WS_PRECIP_INTENSITY;
const sh3u32 kStateSize02 = (sh3u32)offsetof(SH3WeatherState, precipIntensity);   // a mod built for 0.2 to 0.4

bool s_pending = false;                     // SetWeather's state, taken at the environment's next update
SH3WeatherState s_pendingState;
bool s_report = false;                      // the provider's last report values
float s_air, s_water, s_pressure;

void Remember(const SH3WeatherState &s)
{
    if (s.mask & SH3WS_REPORT) {
        s_report = true;
        s_air = s.airTemperature;
        s_water = s.waterTemperature;
        s_pressure = s.pressure;
    }
}

void Forget()
{
    s_pending = false;
    s_report = false;
}
}

int SH3MOD_CALL Api_SetWeather(const SH3WeatherState *state)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!state || state->size < kStateSize02 || ((state->mask & SH3WS_WAVES) && !SH3ModWavesValid(state->waves)))
        return ApiError(mod, "SetWeather", SH3MOD_E_INVALID);
    SH3WeatherState given;                  // (the 0.2 struct: the 0.5 fields are not there, nor their mask bits)
    memset(&given, 0, sizeof(given));
    memcpy(&given, state, state->size < sizeof(given) ? state->size : sizeof(given));
    if (state->size < sizeof(SH3WeatherState))
        given.mask &= ~(sh3u32)SH3WS_PRECIP_INTENSITY;
    state = &given;
    const OverrideClaim *owner = OwnerOf(SH3OV_WEATHER);
    if (!owner && g_inMission && g_multiplayer)
        return SH3MOD_E_STATE;              // (a claim stands, but the game's weather runs in a multiplayer mission)
    if (!owner || owner->mod != mod)
        return ApiError(mod, "SetWeather", SH3MOD_E_REFUSED);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    if (s_pending) {                        // two calls before the next update: the later fields win, the masks add up
        sh3u32 mask = s_pendingState.mask;
        SH3WeatherState merged = s_pendingState;
        const SH3WeatherState &n = *state;
        if (n.mask & SH3WS_CLOUDS) merged.weather.clouds = n.weather.clouds;
        if (n.mask & SH3WS_PRECIPITATION) {
            merged.weather.precipitation = n.weather.precipitation;
            mask &= ~(sh3u32)SH3WS_PRECIP_INTENSITY;        // (a level without an intensity ends the intensity)
        }
        if (n.mask & SH3WS_PRECIP_INTENSITY) merged.precipIntensity = n.precipIntensity;
        if (n.mask & SH3WS_FOG) {
            merged.weather.fog = n.weather.fog;
            mask &= ~(sh3u32)SH3WS_FOG_IN_RAIN;             // (the flag goes with the fog it came with)
        }
        if (n.mask & SH3WS_WIND) {
            merged.weather.windSpeed = n.weather.windSpeed;
            merged.weather.windHeading = n.weather.windHeading;
        }
        if (n.mask & SH3WS_WIND_NOW) {
            merged.windSpeedNow = n.windSpeedNow;
            merged.windHeadingNow = n.windHeadingNow;
        }
        if (n.mask & SH3WS_WIND_LIMITS) {
            merged.minWindSpeed = n.minWindSpeed;
            merged.maxWindSpeed = n.maxWindSpeed;
        }
        if (n.mask & SH3WS_LIGHTNING) merged.lightning = n.lightning;
        if (n.mask & SH3WS_REPORT) {
            merged.airTemperature = n.airTemperature;
            merged.waterTemperature = n.waterTemperature;
            merged.pressure = n.pressure;
        }
        if (n.mask & SH3WS_WAVES)
            memcpy(merged.waves, n.waves, sizeof(merged.waves));
        merged.mask = (mask | n.mask) & kStateMask;
        s_pendingState = merged;
    } else {
        s_pendingState = *state;
        s_pendingState.size = sizeof(SH3WeatherState);
        s_pendingState.mask &= kStateMask;
        s_pending = true;
    }
    Remember(s_pendingState);
    return SH3MOD_OK;
}

void WeatherMissionEnd()
{
    Forget();
}

// The game asks: Init / Update call the owner's callback with the environment's values in *out (mask 0); PENDING
// hands over SetWeather's state once.  SH3MOD_OK: out's masked fields apply.
int WeatherCall(const OverrideClaim &owner, int call, const void *context, void *out)
{
    SH3WeatherState *state = (SH3WeatherState *)out;
    if (!state)
        return SH3MOD_DEFAULT;
    if (call == SH3MOD_WEATHER_PENDING) {
        if (!s_pending || !s_pendingState.mask)
            return SH3MOD_DEFAULT;
        s_pending = false;
        *state = s_pendingState;
        return SH3MOD_OK;
    }
    const SH3WeatherProvider *p = (const SH3WeatherProvider *)owner.callbacks;
    int (SH3MOD_CALL *fn)(void *, const SH3WeatherCtx *, SH3WeatherState *) =
        call == SH3MOD_WEATHER_INIT ? p->Init : call == SH3MOD_WEATHER_UPDATE ? p->Update : 0;
    if (!fn || !context)
        return SH3MOD_DEFAULT;
    SH3WeatherState work = *state;
    work.size = sizeof(SH3WeatherState);
    work.mask = 0;
    int r;
    {
        CurrentScope scope(owner.mod);
        r = fn(p->user, (const SH3WeatherCtx *)context, &work);
    }
    work.mask &= kStateMask;
    if (r != SH3MOD_OK || !work.mask)
        return SH3MOD_DEFAULT;
    work.size = sizeof(SH3WeatherState);
    *state = work;
    Remember(work);
    return SH3MOD_OK;
}

void WeatherClaimEnded(const OverrideClaim &claim)
{
    Forget();
    const SH3WeatherProvider *p = (const SH3WeatherProvider *)claim.callbacks;
    if (claim.callbacksSize >= offsetof(SH3WeatherProvider, Release) + sizeof(p->Release) &&
        p->size >= offsetof(SH3WeatherProvider, Release) + sizeof(p->Release) && p->Release) {
        CurrentScope scope(claim.mod);
        p->Release(p->user);
    }
}

// ---- 5B (B4): the sea
int SH3MOD_CALL Api_SeaHeight(double x, double z, sh3u32 flags, float *height)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!height || !(fabs(x) <= 1.0e9) || !(fabs(z) <= 1.0e9))     // (NaN, infinite or beyond any map: 1e6 km)
        return ApiError(mod, "SeaHeight", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    return Game().SeaHeight(x, z, (flags & SH3SEA_BILINEAR) != 0, InRender3D(), height);
}

int SH3MOD_CALL Api_GetSeaPatch(SH3SeaPatch *out)
{
    int err;
    ModRecord *mod = Caller(&err);
    if (!mod)
        return err;
    if (!out || out->size < sizeof(SH3SeaPatch))
        return ApiError(mod, "GetSeaPatch", SH3MOD_E_INVALID);
    if (!g_inMission)
        return SH3MOD_E_STATE;
    sh3u32 size = out->size;
    int r = Game().SeaPatch(out, InRender3D());
    out->size = size;
    out->reserved = 0;
    return r;
}

bool WeatherReport(float *air, float *water, float *pressure)
{
    if (!s_report || !g_roleOwned[SH3OV_WEATHER])
        return false;
    *air = s_air;
    *water = s_water;
    *pressure = s_pressure;
    return true;
}
}
