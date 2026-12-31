// Clouds.cpp - EnvSim.act, __FILE__ .\Clouds.cpp, 0x10001000-0x100022c7.  The runtime class
// is a CRuntimeProps (.bss 0x10020078, dynamic initializer 0x10014430, atexit 0x100147c0).
#include "Clouds.h"
#include "../Stability/Stability.h"
#include <math.h>
#include <string.h>
#include <float.h>                      // _finite (the mod API's results)

char *g_szCloudsProgram =           // .data 0x1001d070
    "vs.1.1\n"
    "dcl_position\tv0\n"
    "dcl_normal\t\tv1\n"
    "dcl_texcoord0\tv2\n"
    "dcl_texcoord1\tv3\n"
    "dp4\t\toPos.x,\tc0,\tv0\n"
    "dp4\t\toPos.y,\tc1,\tv0\n"
    "dp4\t\toPos.z,\tc2,\tv0\n"
    "dp4\t\toPos.w,\tc3,\tv0\n"
    "mov\t\tr0,v0\n"
    "mul\t\tr0.y, r0.y, c8.z\n"
    "dp3\t\tr0,\tr0,\tr0\n"
    "rsq\t\tr0, r0.x\n"
    "rcp\t\tr0.x, r0.x\n"
    "dp3\t\tr1, -v1, c9\n"
    "lit\t\tr1,r1\n"
    "mad\t\tr0.x, -r0.x, c8.x, c8.y\n"
    "mad\t\toFog, r1.y, c8.w, r0.x \n"
    "mul\t\tr1, r1.yyyy,  c10\n"
    "mul\t\tr1, r1, c10.wwww\n"
    "add\t\toD0, r1, c11\n"
    "dp4\t\toT0.x, v2, c4\n"
    "dp4\t\toT0.y, v2, c5\n"
    "dp4\t\toT1.x, v3, c6\n"
    "dp4\t\toT1.y, v3, c7\n";
float g_f1001d074 = 0.0005f;        // .data 0x1001d074 (user unknown; our name)
int g_nDaysInMonth[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };   // .data 0x1001d078, used by SEnvMgr.cpp's EnvDate
#include "../FileManager/FileManager.h"
// The cloud layer: a dome mesh whose material shows one cloud texture per weather type (0 clear
// sky, 1 overcast, 2 rain; files under data/Misc/), cross-faded through a transition texture when
// SEnvMgr asks for another weather (ChangeToWeather).  The textures scroll with the wind.  The
// vertex program above lights the clouds with one directional light (c9 the direction, c10 its
// colour, c11 added: presumably sun and ambient) and computes the fog from the vertex distance
// with the height scaled (c8).
// SceneParameters (per weather type) scale the water's reflection of the clouds and its Fresnel
// term (SEnvMgr::UpdateWaves reads them through GetReflectionIntensity / GetFresnel).
// FUNCTION: ENVSIM 0x10001000
CloudsClass::CloudsClass()
{
    ExportClass("Clouds", "Clouds Render Controller.", (RuntimeCategory)1001, new(__FILE__, __LINE__) CGroupProp("Wind", "Wind direction and speed", 0,
        new(__FILE__, __LINE__) CCopyProp("CurrentWeather", "enum{ClearSky,Overcast,Rain}", "The current weather", (void *)offsetof(Clouds, m_nCurrentWeather), 4,
        new(__FILE__, __LINE__) CCopyProp("ChangeToWeather", "enum{ClearSky,Overcast,Rain}", "The upcoming weather. If different from CurrentWeather, a transition between the two weather types is made", (void *)offsetof(Clouds, m_nChangeToWeather), 4,
        new(__FILE__, __LINE__) CStrProp("CloudsTransitionTextureName", "The texture used for blending between two different cloud textures", (void *)offsetof(Clouds, m_szTransitionTexture), 0x20,
        new(__FILE__, __LINE__) CCopyProp("CloudsTilingFactor", "float", "The clouds textures are tiled by this factor", (void *)offsetof(Clouds, m_fTilingFactor), 4,
        new(__FILE__, __LINE__) CCopyProp("SunLightScale", "float", "The sun light on clouds is multiplied with this value", (void *)offsetof(Clouds, m_fSunLightScale), 4, 0))))),

        new(__FILE__, __LINE__) CArrayProp("CloudTextures", "Textures for different weather conditions", (void *)offsetof(Clouds, m_szTextures), 3, 0x20,
            new(__FILE__, __LINE__) CStrProp("CloudTextureName", "The cloud texture name for this weather type", 0, 0x20, 0),

        new(__FILE__, __LINE__) CArrayProp("SceneParameters", "SceneParameters", (void *)offsetof(Clouds, m_scene), 3, sizeof(CloudsSceneParams),
            new(__FILE__, __LINE__) CGroupProp("SceneParameters", "SceneParameters", 0,
                new(__FILE__, __LINE__) CCopyProp("CloudsReflection", "float", "0 .. 1 The clouds reflection alpha", (void *)offsetof(CloudsSceneParams, m_fReflection), 4,
                new(__FILE__, __LINE__) CCopyProp("GlobalFresnel", "float", "Fresnel is multiplied with this coef", (void *)offsetof(CloudsSceneParams, m_fFresnel), 4,
                new(__FILE__, __LINE__) CCopyProp("GlobalReflectionIntensity", "float", "Reflection is multiplied with this coef", (void *)offsetof(CloudsSceneParams, m_fReflectionIntensity), 4, 0))), 0), 0))));
}
ENG_ASSERT_SIZE(CloudsSceneParams, 0xc);
ENG_ASSERT_OFFSET(CloudsSceneParams, m_fReflection, 0x0);
ENG_ASSERT_OFFSET(CloudsSceneParams, m_fFresnel, 0x8);
ENG_ASSERT_OFFSET(CloudsSceneParams, m_fReflectionIntensity, 0x4);
ENG_ASSERT_OFFSET(Clouds, m_nCurrentWeather, 0x80);
ENG_ASSERT_OFFSET(Clouds, m_nChangeToWeather, 0x68);
ENG_ASSERT_OFFSET(Clouds, m_szTransitionTexture, 0x84);
ENG_ASSERT_OFFSET(Clouds, m_fTilingFactor, 0x6c);
ENG_ASSERT_OFFSET(Clouds, m_fSunLightScale, 0x108);
ENG_ASSERT_OFFSET(Clouds, m_szTextures, 0xa4);
ENG_ASSERT_OFFSET(Clouds, m_scene, 0x110);
CloudsClass g_CloudsClass;

// FUNCTION: ENVSIM 0x100013a0
unsigned int Clouds::GetClassID() { return CLOUDS_CLASSID; }

// FUNCTION: ENVSIM 0x100013b0
Clouds::Clouds(sRuntimeInstance **list, sRuntimeInstance *owner) : sRenderController(list)
{
    m_bRendered = false;
    m_dwColor40 = 0xFFFFFFFF;
    m_nTimeScale = 1;
    m_fScrollU = 0;
    m_fScrollV = 0;
    m_fScrollAngle = 0;
    m_fSunLightScale = 0.3f;
    m_fTilingFactor = 1.0f;
    m_fFogG = 0;
    m_fFogA = 0.9f;
    m_fFogB = 0.95f;
    m_fRainDarkening = 0.5f;
    m_bChanging = false;
    m_nFromWeather = 0;
    m_nToWeather = 0;
    m_fTransition = 0;
    m_fWindAngle = 0;
    m_fWindSpeed = 0;
    m_vWindDir[0] = 1.0f;
    m_vWindDir[1] = 0;
    m_fWindHeading = 0;
    m_nCurrentWeather = 0;
    m_nChangeToWeather = 0;
    for (int i = 0; i < 3; i++) {
        m_szTextures[i][0] = 0;
        m_pTextures[i] = 0;
        m_scene[i].m_fReflection = 1.0f;
        m_scene[i].m_fReflectionIntensity = 1.0f;
        m_scene[i].m_fFresnel = 1.0f;
    }
    m_szTransitionTexture[0] = 0;
    m_pTransitionTexture = 0;
    m_pProgram = new(__FILE__, __LINE__) CloudsProgram("CloudsProgram", (unsigned char *)g_szCloudsProgram, strlen(g_szCloudsProgram), false);
    if (m_pProgram)
        m_pProgram->refcount++;
    m_pWaterReflection = 0;
    m_pOwner = owner;
}

// GC-12: a copy of the properties and of the weather/wind state; the textures, the WaterReflection link and
// the "rendered" flag start as in a new instance (the first Action loads the textures again), with an own
// vertex program as the normal constructor makes.
Clouds::Clouds(Clouds &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    int i;
    m_dwColor40 = o.m_dwColor40; m_dwColor44 = o.m_dwColor44;
    for (i = 0; i < 3; i++)
        m_vDir48[i] = o.m_vDir48[i];
    m_nTimeScale = o.m_nTimeScale;
    m_vWindDir[0] = o.m_vWindDir[0]; m_vWindDir[1] = o.m_vWindDir[1];
    m_fWindSpeed = o.m_fWindSpeed; m_fWindHeading = o.m_fWindHeading; m_nChangeToWeather = o.m_nChangeToWeather;
    m_fTilingFactor = o.m_fTilingFactor; m_fFogG = o.m_fFogG; m_fFogA = o.m_fFogA; m_fFogB = o.m_fFogB; m_fRainDarkening = o.m_fRainDarkening;
    m_nCurrentWeather = o.m_nCurrentWeather;
    memcpy(m_szTransitionTexture, o.m_szTransitionTexture, sizeof(m_szTransitionTexture));
    memcpy(m_szTextures, o.m_szTextures, sizeof(m_szTextures));
    m_fSunLightScale = o.m_fSunLightScale;
    m_pOwner = o.m_pOwner;
    for (i = 0; i < 3; i++) {
        m_scene[i] = o.m_scene[i];
        m_pTextures[i] = 0;
    }
    m_bRendered = false;
    m_pTransitionTexture = 0;
    m_fScrollU = o.m_fScrollU; m_fScrollV = o.m_fScrollV; m_fScrollAngle = o.m_fScrollAngle;
    m_bChanging = o.m_bChanging; m_nFromWeather = o.m_nFromWeather; m_nToWeather = o.m_nToWeather;
    m_fTransition = o.m_fTransition; m_fWindAngle = o.m_fWindAngle;
    m_pWaterReflection = 0;
    m_pProgram = new(__FILE__, __LINE__) CloudsProgram("CloudsProgram", (unsigned char *)g_szCloudsProgram, strlen(g_szCloudsProgram), false);
    if (m_pProgram)
        m_pProgram->refcount++;
}

// FUNCTION: ENVSIM 0x10001500
bool Clouds::IsKindOf(unsigned int classID) { return classID == CLOUDS_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10001530
Clouds::~Clouds()
{
    for (int i = 0; i < 3; i++) {
        if (m_pTextures[i]) {
            m_pTextures[i]->DeleteMe();
            m_pTextures[i] = 0;
        }
    }
    if (m_pTransitionTexture) {
        m_pTransitionTexture->DeleteMe();
        m_pTransitionTexture = 0;
    }
    if (m_pProgram)
        m_pProgram->DeleteMe();
}

// FUNCTION: ENVSIM 0x10001590
sRuntimeClass *Clouds::GetRuntimeClass() { return &g_CloudsClass; }

// FUNCTION: ENVSIM 0x100015c0
void Clouds::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (m_bRendered) {
        if (cam == sCamera::camlist && m_pOwner->Message(10, 0, 0))
            return;
        if (m_pWaterReflection)
            m_pWaterReflection->Message(0, 1, 0);
        if (m_pProgram && !m_pProgram->errorText)
            sVertexProgram::Disable();
        sMaterial *mat = ((sObject *)target)->geometry->materials[0];
        mat->textures[0] = 0;
        mat->textures[1] = 0;
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    }
}

// FUNCTION: ENVSIM 0x10001650
void Clouds::SetWindHeading(float heading)
{
    float a = (heading + 180.0f) * 0.017453292f;
    m_vWindDir[1] = cosf(a);
    m_vWindDir[0] = sinf(a);
    m_fWindAngle = (heading + 90.0f) * 0.017453292f;
    if (m_fWindAngle >= 6.283185f)
        m_fWindAngle -= 6.283185f;
    m_fWindHeading = heading;
}

STAB_SWITCH(FixCloudDriftDirection, 1)   // GC-17 (Action, BeforeRender); here, after the constructors: their new() line numbers stay

#include "../ModApi/ModFilterHooks.h"    // SH3F_CLOUD_TEXTURE (the mod API, WP5; nothing without it)
// SH3F_CLOUD_LIGHT (5B): the light constants of one drawing (c9 the direction in the dome's space, c10 the light's
// colour and factor, c11 the colour added).  The game's own values (the sun light's direction and colour, the
// sky's cloud colour) are the value; a changed, valid result goes into the constants only.
static void ModCloudLight(sObject *obj, float (*v)[4], const float *dir, int weather, bool reflection)
{
    SH3CtxCloudLight ctx = { sizeof(ctx), reflection ? 1 : 0, weather };
    SH3CloudLight l, game;
    for (int i = 0; i < 3; i++) {
        l.direction[i] = dir[i];
        l.lightColor[i] = v[10][i];
        l.ambientColor[i] = v[11][i];
    }
    l.lightScale = v[10][3];
    game = l;
    SH3MOD_FILTER_VALUE(SH3F_CLOUD_LIGHT, &ctx, &l, sizeof(l));
    if (!memcmp(&l, &game, sizeof(l)))
        return;
    const float *f = l.lightColor;
    for (size_t i = 0; i < sizeof(l) / sizeof(float); i++)
        if (!_finite(f[i]))
            return;
    double n = sqrt((double)l.direction[0] * l.direction[0] + (double)l.direction[1] * l.direction[1]
                    + (double)l.direction[2] * l.direction[2]);
    if (!(n > 1e-6))
        return;
    float d[3] = { (float)(l.direction[0] / n), (float)(l.direction[1] / n), (float)(l.direction[2] / n) };
    VectorInverseRotate(*(float (*)[3])v[9], obj->world.m, d);
    for (int i = 0; i < 3; i++) {
        v[10][i] = l.lightColor[i];
        v[11][i] = l.ambientColor[i];
    }
    v[10][3] = l.lightScale;
}

// SH3F_CLOUD_TEXTURE: the file a cloud texture is loaded from (weather 0..2, 3 the transition texture); true when a
// mod changed it (path then holds the new file, at most 0x7f characters).
// (the mod API's helpers copy and compare with these bounded loops, not the CRT's: run_passthrough's emulator stubs
// the CRT string functions)
static void ModStrCopy(char *d, const char *s, int size)
{
    int i = 0;
    for (; i < size - 1 && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}
static bool ModStrEq(const char *a, const char *b)
{
    for (int i = 0; i < 0x80; i++) {
        if (a[i] != b[i])
            return false;
        if (!a[i])
            break;
    }
    return true;
}
static bool ModCloudTexture(int weather, const char *gameName, char *path, int reason)
{
    SH3CtxCloudTexture ctx = { sizeof(ctx), weather, gameName, reason };
    char file[128];
    ModStrCopy(file, path, sizeof(file));
    SH3MOD_FILTER_VALUE(SH3F_CLOUD_TEXTURE, &ctx, file, sizeof(file));
    file[sizeof(file) - 1] = 0;
    if (!file[0] || ModStrEq(file, path))
        return false;
    ModStrCopy(path, file, 0x80);
    return true;
}
#if defined(SH3MOD_DLL)
// SH3F_CLOUD_TEXTURE at a weather transition's end (0.13): the two types not shown are asked again, the value the
// texture they have now (the game's file while it is the game's own); the result is a texture already loaded under
// that name (one of a library .dat, say) or a file, the game's file its own texture.  An unchanged result keeps it;
// else the type's texture is swapped (its reference moves to the new one).
static void ModCloudsRepick(Clouds *c)
{
    char path[0x80];
    sObject *obj = (sObject *)c->target;
    sMaterial *mat = obj && obj->geometry ? obj->geometry->materials[0] : 0;
    for (int i = 0; i < 3; i++) {
        if (i == c->m_nCurrentWeather || !c->m_pTextures[i] || !c->m_szTextures[i][0])
            continue;
        char game[0x80];
        ModStrCopy(game, "data/Misc/", sizeof(game));
        ModStrCopy(game + 10, c->m_szTextures[i], sizeof(game) - 10);
        const char *now = c->m_pTextures[i]->name;
        bool own = !now || ModStrEq(now, c->m_szTextures[i]);    // (the load caches the game's under its scene name)
        ModStrCopy(path, own ? game : now, sizeof(path));
        if (!ModCloudTexture(i, c->m_szTextures[i], path, 1))
            continue;
        sTexture *t;
        if (ModStrEq(path, game))
            t = LoadTgaTexture(game, 0xd, 9, c->m_szTextures[i]);   // (the game's own, as the load named it)
        else if (!(t = Tex.GetTexture(path)))
            t = LoadTgaTexture(path, 0xd, 9, path);
        if (!t || t == c->m_pTextures[i])
            continue;
        t->refcount++;
        t->matFlags &= ~1;
        if (mat && mat->textures[0] == c->m_pTextures[i])  // (no pointer to the released texture stays behind)
            mat->textures[0] = t;
        c->m_pTextures[i]->DeleteMe();
        c->m_pTextures[i] = t;
    }
}
#define CLOUDMOD_REPICK(c) if (SH3MOD_FILTERING(SH3F_CLOUD_TEXTURE)) ModCloudsRepick(c);
#else
#define CLOUDMOD_REPICK(c)
#endif

// Per tick: on the first tick load the textures; then scroll the clouds with the wind (1.4b: upwind, GC-17) by
// time compression * wind speed (m/s) * 0.0005 texture widths per second, and run the weather
// transition: m_fTransition goes from -0.5 to 1.5 at the same rate, after which the new weather
// is current.  m_fRainDarkening (0..0.5) is the rain darkening while rain clouds come or go.
// FUNCTION: ENVSIM 0x100017f0
void Clouds::Action(float dt)
{
    sObject *obj = (sObject *)target;
    if (!m_bRendered) {
        // first update: load the weather textures and the transition texture
        char path[0x80];
        for (int i = 0; i < 3; i++) {
            if (strlen(m_szTextures[i])) {
                strcpy(path, "data/Misc/");
                strcat(path, m_szTextures[i]);
                if (SH3MOD_FILTERING(SH3F_CLOUD_TEXTURE) && ModCloudTexture(i, m_szTextures[i], path, 0)) {
                    m_pTextures[i] = LoadTgaTexture(path, 0xd, 9, path);   // (cached under the new file's name)
                    if (!m_pTextures[i]) {                                 // (a mod's file that does not load: the game's)
                        strcpy(path, "data/Misc/");
                        strcat(path, m_szTextures[i]);
                        m_pTextures[i] = LoadTgaTexture(path, 0xd, 9, m_szTextures[i]);
                    }
                } else
                    m_pTextures[i] = LoadTgaTexture(path, 0xd, 9, m_szTextures[i]);
                if (m_pTextures[i]) {
                    m_pTextures[i]->refcount++;
                    m_pTextures[i]->matFlags &= ~1;
                }
            } else
                m_pTextures[i] = 0;
        }
        strcpy(path, "data/Misc/");
        strcat(path, m_szTransitionTexture);
        if (SH3MOD_FILTERING(SH3F_CLOUD_TEXTURE) && ModCloudTexture(3, m_szTransitionTexture, path, 0)) {
            m_pTransitionTexture = LoadTgaTexture(path, 0x29, 9, path);
            if (!m_pTransitionTexture) {
                strcpy(path, "data/Misc/");
                strcat(path, m_szTransitionTexture);
                m_pTransitionTexture = LoadTgaTexture(path, 0x29, 9, m_szTransitionTexture);
            }
        } else
            m_pTransitionTexture = LoadTgaTexture(path, 0x29, 9, m_szTransitionTexture);
        if (m_pTransitionTexture)
            m_pTransitionTexture->refcount++;
        sMaterial *mat = obj->geometry->materials[0];
        if (mat->textures[0]) {
            mat->textures[0]->DeleteMe();
            mat->textures[0] = 0;
        }
        if (mat->textures[1]) {
            mat->textures[1]->DeleteMe();
            mat->textures[1] = 0;
        }
        mat->transparent = false;
        m_pWaterReflection = ((sRuntimeInstance *)((sObject *)target)->renderControllers)->FindByID(0, 0x2F4496D7, 0);   // WaterReflection
        float h = m_fWindHeading;
        float a = (h + 180.0f) * 0.017453292f;
        m_vWindDir[1] = cosf(a);
        m_vWindDir[0] = sinf(a);
        m_fWindAngle = (h + 90.0f) * 0.017453292f;
        if (m_fWindAngle >= 6.283185f)
            m_fWindAngle -= 6.283185f;
        m_bRendered = true;
    }
    // scroll the clouds with the wind
    float d = (float)m_nTimeScale * m_fWindSpeed * g_f1001d074 * dt;
    // GC-17 (B, FixCloudDriftDirection): the vertex program ADDS (U, V) to the dome's texture coordinates, which
    // run u = east, v = south (scene.dat's cloud dome), so the picture moves by -(U, V): 1.4b's U += east, V -= north
    // of the downwind vector moves the clouds upwind.  The fix scrolls the other way (U -= east, V += north); the
    // wrap below brings a decreasing U / V back into [0, 1) as well
    if (STAB_FIX(FixCloudDriftDirection))
        d = -d;
    float c = cosf(m_fScrollAngle);
    float s = sinf(m_fScrollAngle);
    float dir[2];
    dir[0] = c * m_vWindDir[0] + s * m_vWindDir[1];
    dir[1] = c * m_vWindDir[1] - s * m_vWindDir[0];
    float x = m_fScrollU + dir[0] * d;
    m_fScrollU = x;
    m_fScrollV -= dir[1] * d;
    if (x >= 1.0f)
        m_fScrollU -= (float)floor(x);
    if (m_fScrollU < 0)
        m_fScrollU -= (float)floor(m_fScrollU);
    if (m_fScrollV >= 1.0f)
        m_fScrollV -= (float)floor(m_fScrollV);
    if (m_fScrollV < 0)
        m_fScrollV -= (float)floor(m_fScrollV);
    // the weather transition
    if (m_nCurrentWeather == 2) {
        m_fRainDarkening = 0;
        if (m_bChanging) {
            float t = m_fTransition;
            if (t < 0)
                t = 0;
            else if (t > 1.0f)
                t = 1.0f;
            m_fRainDarkening = t * 0.5f;
        }
    }
    if (m_bChanging) {
        float t = m_fTransition += (float)m_nTimeScale * m_fWindSpeed * g_f1001d074 * dt;
        if (t >= 1.5f) {
            m_bChanging = false;
            m_nCurrentWeather = m_nToWeather;
            CLOUDMOD_REPICK(this)
        }
        if (m_nChangeToWeather == 2) {
            if (t < 0)
                t = 0;
            else if (t > 1.0f)
                t = 1.0f;
            m_fRainDarkening = (1.0f - t) * 0.5f;
        }
        if (m_bChanging)
            return;
    }
    if (m_nChangeToWeather != m_nCurrentWeather) {
        m_nToWeather = m_nChangeToWeather;
        m_bChanging = true;
        m_nFromWeather = m_nCurrentWeather;
        m_fTransition = -0.5f;
        m_fWindAngle = (m_fWindHeading + 90.0f) * 0.017453292f;
        if (m_fWindAngle >= 6.283185f)
            m_fWindAngle -= 6.283185f;
    }
}

// FUNCTION: ENVSIM 0x10001cb0
bool Clouds::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (!m_bRendered || cam == sCamera::camlist && m_pOwner->Message(10, 0, 0))
        return false;
    sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
    sObject *obj = (sObject *)target;
    sMaterial *mat = obj->geometry->materials[0];
    mat->textures[0] = m_pTextures[m_nCurrentWeather];
    float c = cosf(m_fScrollAngle);
    float s = sinf(m_fScrollAngle);
    Transform3D tex(true);
    tex.m[0][0] = c * m_fTilingFactor;
    tex.m[0][1] = s * m_fTilingFactor;
    tex.m[1][0] = -(s * m_fTilingFactor);
    tex.m[1][1] = c * m_fTilingFactor;
    tex.t[0] = m_fScrollU;
    tex.t[1] = m_fScrollV;
    float v[12][4];             // the vertex shader constants c0-c11
    if (m_pProgram) {
        float sx = cam->projX;
        v[0][0] = sx * tr->m[0][0];
        v[0][1] = sx * tr->m[0][1];
        v[0][2] = sx * tr->m[0][2];
        v[0][3] = tr->t[0] * cam->projX;
        float sy = cam->projY;
        v[1][0] = sy * tr->m[1][0];
        v[1][1] = sy * tr->m[1][1];
        v[1][2] = sy * tr->m[1][2];
        v[1][3] = tr->t[1] * cam->projY;
        float sz = cam->projZ;
        v[2][0] = sz * tr->m[2][0];
        v[2][1] = sz * tr->m[2][1];
        v[2][2] = sz * tr->m[2][2];
        v[2][3] = tr->t[2] * cam->projZ + cam->projZOffset;
        v[3][0] = tr->m[2][0];
        v[3][1] = tr->m[2][1];
        v[3][2] = tr->m[2][2];
        v[3][3] = tr->t[2];
        v[4][0] = tex.m[0][0];
        v[4][1] = tex.m[0][1];
        v[4][2] = tex.m[0][2];
        v[4][3] = tex.t[0];
        v[5][0] = tex.m[1][0];
        v[5][1] = tex.m[1][1];
        v[5][2] = tex.m[1][2];
        v[5][3] = tex.t[1];
        float r = m_fFogB - m_fFogA;
        v[8][0] = 1.0f / (r * obj->geometry->radius);
        v[8][1] = m_fFogB / r;
        v[8][2] = m_fFogG;
        v[8][3] = m_fRainDarkening;
        VectorInverseRotate(*(float (*)[3])v[9], obj->world.m, m_vDir48);
        v[9][3] = 1.0f;
        ColorToVector(m_dwColor44, *(float (*)[3])v[10], true);
        v[10][3] = 1.0f;
        ColorToVector(m_dwColor40, *(float (*)[3])v[11], true);
        v[11][3] = 1.0f;
        if (sCamera::camlist != cam)
            v[11][3] = m_scene[m_nCurrentWeather].m_fReflection;
        v[10][3] = m_fSunLightScale;
        if (SH3MOD_FILTERING(SH3F_CLOUD_LIGHT))     // the mod API (5B): the shader's light, this drawing only
            ModCloudLight(obj, v, m_vDir48, m_nCurrentWeather, sCamera::camlist != cam);
        if (m_pWaterReflection)
            m_pWaterReflection->Message(0, 0, 0);
        m_pProgram->Enable();
    }
    Transform3D tex2(true);
    if (m_bChanging) {
        // the transition: the second stage blends in the transition texture
        mat->SetTexEnvFunction(1, (RGBAFunc)6, (RGBASource)3, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                               (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
                               (RGBAOp)1, (RGBAOp)0, (RGBAScale)0);
        mat->textures[1] = m_pTransitionTexture;
        float c2 = cosf(m_fWindAngle);
        float s2 = sinf(m_fWindAngle);
        // GC-17 (B, FixCloudDriftDirection): TEXCOORD1.x = cos(a) u + sin(a) v + m_fTransition with a = heading + 90,
        // i.e. (cos a, sin a) is the downwind direction in (u, v); m_fTransition grows, so the weather front (a line
        // of constant TEXCOORD1.x) moves upwind and the new weather appears on the downwind side first.  Turned by
        // 180 degrees (a = heading - 90; the dome's texture coordinates are a disc around 0, so the range swept is
        // the same) the front comes from upwind and moves downwind with the clouds.  m_fWindAngle itself (sent in
        // the weather message) keeps 1.4b's value
        if (STAB_FIX(FixCloudDriftDirection)) {
            c2 = -c2;
            s2 = -s2;
        }
        tex2.t[1] = 0;
        tex2.t[0] = m_fTransition;
        tex2.m[0][0] = c2;
        tex2.m[0][1] = s2;
        tex2.m[1][0] = -s2;
        tex2.m[1][1] = c2;
        v[6][0] = tex2.m[0][0];
        v[6][1] = tex2.m[0][1];
        v[6][2] = tex2.m[0][2];
        v[6][3] = tex2.t[0];
        v[7][0] = tex2.m[1][0];
        v[7][1] = tex2.m[1][1];
        v[7][2] = tex2.m[1][2];
        v[7][3] = tex2.t[1];
        // first pass: the outgoing weather's clouds
        if (!m_pProgram->errorText)
            sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 12, v);
        else
            cam->WriteText(10, 300, -1, m_pProgram->errorText, -1, -1);
        Stop();
        cam->LowRender(obj, 0);
        Reset();
        // second pass: the incoming weather's
        mat->textures[0] = m_pTextures[m_nToWeather];
        mat->SetTexEnvFunction(1, (RGBAFunc)6, (RGBASource)3, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                               (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
                               (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        mat->Update();
        if (sCamera::camlist != cam)
            v[11][3] = m_scene[m_nToWeather].m_fReflection;
    } else
        mat->textures[1] = 0;
    if (!m_pProgram->errorText)
        sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 12, v);
    else
        cam->WriteText(10, 300, -1, m_pProgram->errorText, -1, -1);
    return true;
}

// FUNCTION: ENVSIM 0x100021a0
float Clouds::GetWeather()
{
    float t = m_fTransition;
    if (t < 0)
        t = 0;
    else if (t > 1.0f)
        t = 1.0f;
    return (float)m_nCurrentWeather + ((float)m_nChangeToWeather - (float)m_nCurrentWeather) * t;
}

// FUNCTION: ENVSIM 0x100021f0
float Clouds::GetReflectionIntensity()
{
    float w = GetWeather();
    int i = (int)floor(w);
    int j = i + 1;
    if (j >= 2)
        j = 2;
    if (i >= 2)
        i = 2;
    float a = m_scene[i].m_fReflectionIntensity;
    return a + (m_scene[j].m_fReflectionIntensity - a) * (w - (float)i);
}

// FUNCTION: ENVSIM 0x10002260
float Clouds::GetFresnel()
{
    float w = GetWeather();
    int i = (int)floor(w);
    int j = i + 1;
    if (j >= 2)
        j = 2;
    if (i >= 2)
        i = 2;
    float a = m_scene[i].m_fFresnel;
    return a + (m_scene[j].m_fFresnel - a) * (w - (float)i);
}

// In-class members:
// FUNCTION: ENVSIM 0x100016b0
// ??_GCGroupProp
// FUNCTION: ENVSIM 0x100016d0
// ??_GCArrayProp
// FUNCTION: ENVSIM 0x100016f0
// ??_GCCopyProp
// FUNCTION: ENVSIM 0x10001710
// ??_GCStrProp
// FUNCTION: ENVSIM 0x10001730
// Clouds::Clone
// FUNCTION: ENVSIM 0x10001770
// CloudsClass::CreateInstance
// FUNCTION: ENVSIM 0x100017b0
// ??_GClouds
// FUNCTION: ENVSIM 0x100017d0
// ??_GCloudsProgram
// FUNCTION: ENVSIM 0x100015a0
// floorf (inline <math.h> floor)
