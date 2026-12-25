// Sky.cpp - EnvSim.act, 0x10011990-0x10011f4b (no __FILE__ of its own; the header is attested).
// The runtime class is a CRuntimeProps without properties (dynamic initializer 0x10014700,
// atexit 0x10014960); its ??_G is folded (ICF) with SEnvMgr's 0x1000b240.
#include "Sky.h"
#include "../Stability/Stability.h"
#include "../ModApi/ModFilterHooks.h"    // SH3RL_3D_SKY (the mod API, 5C; nothing without it)
// FUNCTION: ENVSIM 0x10011990
Sky::Sky(sRuntimeInstance **list, sRuntimeInstance *owner) : sRenderController(list)
{
    for (int i = 0; i < SKY_TILES; i++)
        m_aTiles[i] = 0;
    m_nTile0 = 0;
    m_nTile1 = 0;
    m_fBlend = 0;
    m_bInit = false;
    m_pTexture = 0;
    m_pReflTexture = 0;
    m_fAlpha = 1.0f;
    m_pOwner = owner;
}

// GC-12: a copy.  The material is shared with the original (sGeometry's copy shares its materials) and the
// original's first Action took the atlas out of it, so a copy of an initialised Sky shares the original's
// textures (one more reference each, released by its destructor) and keeps m_bInit.
Sky::Sky(Sky &o) : sRenderController(o)
{
    if (!StabOn())
        return;     // the original: nothing copied
    m_fAlpha = o.m_fAlpha;
    m_pOwner = o.m_pOwner;
    m_bInit = o.m_bInit;
    m_fBlend = o.m_fBlend;
    m_nTile0 = o.m_nTile0;
    m_nTile1 = o.m_nTile1;
    for (int i = 0; i < SKY_TILES; i++)
        m_aTiles[i] = o.m_aTiles[i];
    m_pTexture = o.m_bInit ? o.m_pTexture : 0;
    m_pReflTexture = o.m_bInit ? o.m_pReflTexture : 0;
    if (m_pTexture)
        m_pTexture->refcount++;
    if (m_pReflTexture)
        m_pReflTexture->refcount++;
}

SkyClass g_SkyClass;

// FUNCTION: ENVSIM 0x10011a10
unsigned int Sky::GetClassID() { return SKY_CLASSID; }

// FUNCTION: ENVSIM 0x10011a20
bool Sky::IsKindOf(unsigned int classID) { return classID == SKY_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10011a50
sRuntimeClass *Sky::GetRuntimeClass() { return &g_SkyClass; }

// FUNCTION: ENVSIM 0x10011a60
void Sky::SetTiles(SkyTileDesc *tiles)
{
    for (int i = 0; i < SKY_TILES; i++)
        m_aTiles[i] = tiles[i].tile;
}

// FUNCTION: ENVSIM 0x10011a90
void Sky::Action(float dt)
{
    if (m_bInit)
        return;
    sGeometry *geom = ((sObject *)target)->geometry;
    sMaterial *mat = geom->materials[0];
    mat->transparent = false;
    if (mat->textures[0])
        mat->textures[0]->matFlags &= ~1;
    if (mat->textures[1])
        mat->textures[1]->matFlags &= ~1;
    mat->SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)1, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                           (RGBAOp)0, (RGBAScale)0, (RGBAFunc)6, (RGBASource)0, (RGBASource)3, (RGBASource)1,
                           (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
    mat->SetTexEnvFunction(1, (RGBAFunc)9, (RGBASource)0, (RGBASource)3, (RGBASource)1, (RGBAOp)2, (RGBAOp)2,
                           (RGBAOp)0, (RGBAScale)0, (RGBAFunc)9, (RGBASource)0, (RGBASource)3, (RGBASource)1,
                           (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
    geom->radius = 999.0f;
    m_pTexture = mat->textures[0];
    m_pReflTexture = mat->textures[1];
    mat->textures[0] = 0;
    mat->textures[1] = 0;
    m_bInit = true;
}

// FUNCTION: ENVSIM 0x10011b50
void Sky::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (!m_bInit)
        return;
    if (cam == sCamera::camlist && m_pOwner->Message(10, 0, 0))
        return;
    sCamera::EnableTexGen(0, 0, 0, (TexGenMode)4, 0, 0, 0);
    sCamera::EnableTexGen(1, 0, 0, (TexGenMode)4, 0, 0, 0);
    sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
    sObject *obj = (sObject *)target;
    obj->geometry->materials[0]->textures[0] = 0;
    obj->geometry->materials[0]->textures[1] = 0;
    SH3MOD_SKY_LAYER(render, cam, obj, tr)  // the mod API (5C C1): the sky layer, right after the dome
}

// FUNCTION: ENVSIM 0x10011be0
void Sky::SetBlend(int tile0, int tile1, float blend)
{
    m_fBlend = blend;
    m_nTile0 = m_aTiles[tile0];
    m_nTile1 = m_aTiles[tile1];
}

// FUNCTION: ENVSIM 0x10011cd0
void Sky::SetSunDirection(float *dir)
{
    float v[3];
    v[0] = dir[0];
    v[2] = dir[2];
    v[1] = 0;
    float up[3] = { 0, 1.0f, 0 };
    float n[3];
    FastNormalize(n, v);
    sObject *obj = (sObject *)target;
    GetMatrix(obj->local.m, n, up, (GetMatrixMode)0);
    obj->local.flag = true;
    obj->UpdateMatrix(1);
}

// FUNCTION: ENVSIM 0x10011d50
// The sky texture is an atlas of 128x128 tiles; the two tiles chosen by SEnvMgr for the current
// sun altitude ("Sky" table, SkyTextureIndex) are mapped on texture stages 0 and 1 and blended by
// m_fBlend.  The main camera uses texture 0, other cameras (reflections) texture 1; the dome is
// turned so that its front faces the sun's azimuth (SetSunDirection).
bool Sky::BeforeRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (m_bInit && !(cam == sCamera::camlist && m_pOwner->Message(10, 0, 0))) {
        sMaterial *mat = ((sObject *)target)->geometry->materials[0];
        if (sCamera::camlist != cam) {
            mat->textures[0] = m_pReflTexture;
            mat->textures[1] = m_pReflTexture;
        } else {
            mat->textures[0] = m_pTexture;
            mat->textures[1] = m_pTexture;
        }
        sTexture *tex = mat->textures[0]; STAB_RETV(!tex || tex->width < 128 || tex->height == 0, false)   // GC-10: a missing or < 128 px atlas (integer divide by zero)
        float sx = 128.0f / tex->width;
        int perRow = tex->width / 128;
        int x0 = m_nTile0 % perRow;
        int y0 = m_nTile0 / perRow;
        float sy = 128.0f / tex->height;
        Transform3D tt(true);
        tt.m[0][0] *= sx;
        tt.m[0][1] *= sx;
        tt.m[0][2] *= sx;
        tt.m[1][0] *= sy;
        tt.m[1][1] *= sy;
        tt.m[1][2] *= sy;
        tt.t[0] = x0 * sx;
        tt.t[1] = y0 * sy;
        sCamera::EnableTexGen(0, 0, 0, (TexGenMode)4, 0, &tt, 0);
        tt.t[0] = (m_nTile1 % perRow) * sx;
        tt.t[1] = (m_nTile1 / perRow) * sy;
        sCamera::EnableTexGen(1, 0, 0, (TexGenMode)4, 0, &tt, 0);
        float a = cam == sCamera::camlist ? 1.0f : m_fAlpha;
        Quat q;
        q.w = a * m_fBlend;
        q.x = q.y = q.z = (a - q.w) / (1.0f - q.w);
        mat->texFactor[0] = QuatToColor(q) | 1;
        mat->Update();
        sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
        return true;
    }
    return false;
}

// In-class members:
// FUNCTION: ENVSIM 0x10011c00
// Sky::Clone
// FUNCTION: ENVSIM 0x10011c40
// SkyClass::CreateInstance
// FUNCTION: ENVSIM 0x10011c80
// ??_GSky
// FUNCTION: ENVSIM 0x10014700
// dynamic initializer
