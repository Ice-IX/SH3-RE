// WaterObject.cpp - the sea surface (sh3.exe 0x5016f0-0x5037ef): FFT wave mesh (Sea.cpp),
// reflection camera, vertex/pixel shaders, horizon polygon, foam.
#include <math.h>
#include <string.h>
#include "../Kernel/Kernel.h"
#include "WaterObject.h"
#include "../Stability/Stability.h"
// sPoint (DrawPrimitive vertex, 0x3c bytes) comes from Kernel.h.
#include <stdlib.h>
// Part of sh3.exe (game library).  How the sea is drawn: one FFT wave patch (CSeaWaves, 65 x 65
// vertices, periodic) is the geometry of this object; Render draws it as a grid of tiles around
// the camera (tile size 3 * m_sea.m_heightScale by 3 * m_sea.m_18 scene units, heights scaled by
// m_sea.m_14), picking one of 5 index-buffer LODs per tile from its distance.  The vertex program
// does the projection, fog, a drop d^2 / (2 * m_5c) with distance (presumably the earth's curvature), the reflection
// texture coordinates; the pixel shader mixes two water colours by the view angle, the bump-
// mapped reflection texture (RenderReflection: the scene mirrored in y) and, with foam, the
// foam textures.  ComputeHorizon decides whether the camera is under water and RenderHorizon
// masks the view below the near-plane water line.  (Line count fixed: the __LINE__s below.)

// sCamera fields not named in Kernel.h (+0xe8: SetParameters argument; +0xf0..0xfc projection)
#define CAMF(cam, off) (*(float *)((char *)(cam) + (off)))
// sCamera +0xe8 (not named in Kernel.h; SetParameters argument)
#define CAM_E8(cam) (*(float *)((char *)(cam) + 0xe8))
inline void ResetWaterShaders(CWaterObject *w) { sMaterial::SetGlobalPixelShader((PixelShaderMode)0, 0); if (w->m_program && !*(char **)((char *)w->m_program + 0x34)) sVertexProgram::Disable(); sCamera::EnableTexGen(1, 0, 0, (TexGenMode)4, 0, 0, 0); }   // the tail of Render as an inline compiled in front of the object's first function (fableL10): sh3.exe imports EnableTexGen, Disable, SetGlobalPixelShader (one function's externals, last use first) in front of every other name of this object, i.e. in front of the constructor's. Name and the free-function form FITTED (a member would do the same; this keeps WaterObject.h's tokens). On this line: the constructor's __LINE__s stay.
inline unsigned int FtoU(float f)
{
    f += 8388608.0f;
    return *(unsigned int *)&f & 0x7fffff;
}
inline void SetVector(float *v, float x, float y, float z) { v[0] = x; v[1] = y; v[2] = z; }   // as Terrain.cpp's
// Shader sources (.rdata 0x52ffe8-0x5306ff; pointers in .data 0x541c74-0x541c80).
static char *g_waterVSProjected = "vs.1.1\ndcl_position v0\ndcl_normal v3\ndcl_color0 v6\ndcl_color1 v7\nmov\t\tr0, c11\nmad\t\toT0.xy, v7, c10, r0\nmul\t\tr0, v0, c1\nadd\t\tr0.xyz, r0, c0\nmad\t\toT2.xy, r0.xz, c12.xy, c12.zz\nadd\t\tr1.xz, r0, -c9\nmul\t\tr1.xz, r1.xz, r1.xz\nadd\t\tr1.x, r1.x, r1.z\nmad\t\tr0.y, r1.x, c0.w, r0.y\nm4x4\t\tr1, r0, c2\nmov\t\toPos, r1\nmad\t\toFog, -r1.w, c6.x, c6.y\nmov\t\tr1.y, -r1.y\nadd\t\tr1, r1, r1.w\nmul\t\toT1, r1, c6.z\nadd\t\tr0, -r0, c9\ndp3\t\tr0.w, r0, r0\nrsq\t\tr0.w, r0.w\nmul\t\tr0, r0, r0.w\nmul\t\tr1, v3, c10.wzww\ndp3\t\tr1.w, r1, r1\nrsq\t\tr1.w, r1.w\nmad\t\toD0.xyz, r0.xzy, c6.z, c6.z\ndp3\t\tr0, r0, r1\nmad\t\tr0.x, r1.w, r0.x, c6.w\nmov\t\tr0.w, -c8.z\nlit\t\tr0.z, r0.xxww\nadd\t\toD0.w, r0.z, r0.z\nmov\t\toD1, v6\nmul\t\tr0, v7, c12.w\nadd\t\toT3.xy, r0, c11\n";
static char *g_waterVS = "vs.1.1\ndcl_position v0\ndcl_normal v3\ndcl_color0 v6\ndcl_color1 v7\nmov\t\tr0, c11\nmad\t\toT0.xy, v7, c10, r0\nmul\t\tr0, v0, c1\nadd\t\tr0.xyz, r0, c0\nmad\t\toT2.xy, r0.xz, c12.xy, c12.zz\nadd\t\tr1.xz, r0, -c9\nmul\t\tr1.xz, r1.xz, r1.xz\nadd\t\tr1.x, r1.x, r1.z\nmad\t\tr0.y, r1.x, c0.w, r0.y\nm4x4\t\tr1, r0, c2\nmov\t\toPos, r1\nmad\t\toFog, -r1.w, c6.x, c6.y\nmov\t\tr1.y, -r1.y\nadd\t\tr1, r1, r1.w\nmul\t\tr1, r1, c6.z\nrcp\t\tr1.z, r1.w\nmul\t\toT1, r1, r1.z\nadd\t\tr0, -r0, c9\ndp3\t\tr0.w, r0, r0\nrsq\t\tr0.w, r0.w\nmul\t\tr0, r0, r0.w\nmul\t\tr1, v3, c10.wzww\ndp3\t\tr1.w, r1, r1\nrsq\t\tr1.w, r1.w\nmad\t\toD0.xyz, r0.xzy, c6.z, c6.z\ndp3\t\tr0, r0, r1\nmad\t\tr0.x, r1.w, r0.x, c6.w\nmov\t\tr0.w, -c8.z\nlit\t\tr0.z, r0.xxww\nadd\t\toD0.w, r0.z, r0.z\nmov\t\toD1, v6\nmul\t\tr0, v7, c12.w\nadd\t\toT3.xy, r0, c11\n";
char *g_waterPS = "ps.1.1\ntex\t\t\t\t\t\tt0\ntexbem\t\t\t\tt1, t0\nmad\t\t\t\t\t\tt1, t1, c0.a, c1.a\ndp3_sat\t\t\t\tr0, v0_bx2, t0\nlrp\t\t\t\t\t\tr0.rgb, r0.a, c0, c1\nlrp\t\t\t\t\t\tr0.rgb, v0.a, t1, r0\n+mov\t\t\t\t\tr0.a, t0.a\n";
char *g_foamPS = "ps.1.1\ntex\t\t\t\t\t\tt0\ntexbem\t\t\t\tt1, t0\ntex\t\t\t\t\t\tt2\ntex\t\t\t\t\t\tt3\nmad\t\t\t\t\t\tt1, t1, c0.a, c1.a\ndp3_sat\t\t\t\tr0, v0_bx2, t0\nlrp\t\t\t\t\t\tr0.rgb, r0.a, c0, c1\nlrp\t\t\t\t\t\tr0.rgb, v0.a, t1, r0\n+mov\t\t\t\t\tr0.a, t0.a\nmul\t\t\t\t\t\tr1, t3, t2\nmul\t\t\t\t\t\tr1, r1, v1\nlrp\t\t\t\t\t\tr0.rgb, r1.a, r1, r0\n";

// The two triangles of a grid quad (vertex offsets in a 65-wide grid), .data 0x541c84.
int g_waterQuad[6] = { 0, 1, 0x41, 1, 0x42, 0x41 };
// Next vertex of each triangle edge, .data 0x541c9c.
int g_waterNext[3] = { 1, 2, 0 };

bool g_bUnderwater;                 // 0x5feff4

// FUNCTION: SH3 0x0051b9c0
// (dynamic initializer of g_waterShader, .text$yc)
// FUNCTION: SH3 0x0051ce60
// (its atexit destructor, .text$yd)
sPixelShader g_waterShader("WaterPixelShader", (unsigned char *)g_waterPS, strlen(g_waterPS), false);  // 0x5feff8
// FUNCTION: SH3 0x0051ba00
// (dynamic initializer of g_FoamShader, .text$yc)
// FUNCTION: SH3 0x0051ce70
// (its atexit destructor, .text$yd)
sPixelShader g_FoamShader("FoamPixelShader", (unsigned char *)g_foamPS, strlen(g_foamPS), false);     // 0x5ff034
// The sky never gets culled: huge bounding radius.
// FUNCTION: SH3 0x005016f0
void CSkyController::Assign(void *target, bool *a, bool *b)
{
    sController::Assign(target, a, b);
    if (target) {
        sGeometry *g = ((sObject *)target)->geometry;
        if (g)
            g->radius = 1e8f;
    }
}

// FUNCTION: SH3 0x00501720
bool CSkyController::BeforeRender(sCamera *cam, Transform3D *tr, bool)
{
    sObject *obj = (sObject *)target;
    obj->world.t[0] = cam->world.t[0];
    obj->world.t[1] = 0.0f;
    obj->world.t[2] = cam->world.t[2];
    obj->world.flag = true;
    if (tr)
        VectorInverseTransform(tr->t, cam->world, obj->world.t);
    obj->UpdateMatrix(1);
    return ((sVirtual *)m_scene)->Message(10, 0, 0) ? false : true;
}
// Per-scene reset: new wave spectrum, reflection camera re-attached to the world, bump map cleared.
// FUNCTION: SH3 0x005017a0
void CWaterObject::Reset()
{
    m_sea.Init();
    m_reflCamera.SetWorld(0);
    m_reflCamera.SetWorld(parent);
    unsigned char b = m_sea.m_58;
    memset(geometry->materials[0]->textures[0]->pixels, b, 0x4000);
    g_bUnderwater = false;
    _unk_0xb0 = 1;
    m_338 = 0.0f;
    m_33c = 0.3f;
    Action(0.0f);
}

// FUNCTION: SH3 0x00501830
void CWaterObject::SetDefaults()
{
    m_sea.SetDefaults();
    m_334 = 4;
    m_330 = 1.0f;
}
// (m_334: tiles drawn in each direction around the camera; m_330: LOD distance factor.)
// FUNCTION: SH3 0x00501860
void CWaterObject::AfterRender(sCamera *, Transform3D *, bool)
{
}



































// Builds the wave mesh (65 x 65 vertices, 5 LOD triangle lists over the same vertices), the
// water material (bump map "WaterBumpMap" 64 x 64, reflection target "WaterEnvironment"
// 256 x 256), the vertex program (projected-bump variant when the card supports it) and the foam.
// FUNCTION: SH3 0x00501870 (fableB3: the loop variables x / z are reused by the face loops (frame slots); the row base is z * stride (its zero is set behind the guard); the quad is indexed (signed compare); the shader strings are file statics (their load is not ordered behind the texture stores); m_bumpScroll through a pointer, FITTED: sets the temp parity of the m_lodStart sum, item 148)
CWaterObject::CWaterObject(sObject *parent, sRuntimeInstance **list) : sObject(parent, new(__FILE__, __LINE__) CWaterGeometry, list),
      m_reflCamera(0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 1000.0f, 0.08f, 1.0f, 1.0f)
{
    m_sea.m_mesh = (SeaMesh *)geometry;
    // index-buffer ranges of the 5 LOD levels (quad steps 1, 2, 4, 8, 16)
    m_lodStart[0] = 0;
    m_lodStart[1] = 0x2000;
    for (int k = 2; k < 6; k++)
        m_lodStart[k] = m_lodStart[k - 1] + (0x8000 >> (k * 2));
    geometry->numVertices = (SEA_N + 1) * (SEA_N + 1);
    geometry->numFaces = m_lodStart[5];
    geometry->numMaterials = 1;


    geometry->vertices = (float (*)[3])new(__FILE__, __LINE__) char[geometry->numVertices * 12];
    geometry->normals = (float (*)[3])new(__FILE__, __LINE__) char[geometry->numVertices * 12];
    geometry->faceIndices = (int (*)[3])new(__FILE__, __LINE__) char[geometry->numFaces * 12];
    geometry->faceFlags = (unsigned char *)new(__FILE__, __LINE__) char[geometry->numFaces];
    memset(geometry->faceFlags, 0, geometry->numFaces);
    geometry->materials = (sMaterial **)new(__FILE__, __LINE__) char[4];
    geometry->materials[0] = new(__FILE__, __LINE__) sMaterial((unsigned int)-1, 0, 0.0f, 0.0f, 0.0f, 2, 0, 0);
    geometry->materials[0]->refcount++;
    geometry->_unk_0x64 = new(__FILE__, __LINE__) char[geometry->numVertices * 4];
    geometry->_unk_0x68 = new(__FILE__, __LINE__) char[geometry->numVertices * 4];
    // 65x65 grid in [-1.5, 1.5], normals up, (z << 8 | x) texture coordinates as colours
    int i = 0, x, z; for (z = 0; z <= SEA_N; z++) {
        float fz = z * 0.046875f - 1.5f; x = 0;
        int cz = (int)((float)(z * 0.015625f) * 255.0f) << 8;
        for (; x <= SEA_N; x++, i++) {
            float *v = geometry->vertices[i];
            v[1] = 0.0f; v[2] = fz; v[0] = x * 0.046875f - 1.5f;
            float *n = geometry->normals[i]; n[0] = 0.0f; n[1] = 1.0f; n[2] = 0.0f;
            ((unsigned int *)geometry->_unk_0x68)[i] = (int)((float)(x * 0.015625f) * 255.0f) | cz;
        }
    }   // faces: one triangle list per LOD level, two triangles (g_waterQuad) per grid quad
    for (int l = 0; l < 5; l++) {
        int step = 1 << l, f = 0;
        for (z = 0; z < (SEA_N >> l); z++)
            for (x = 0; x < SEA_N; x += step, f++)
                for (int k = 0, t = 0, v = z * (step * (SEA_N + 1) - SEA_N); k < 6; k += 3, t++) {
                    geometry->faceIndices[m_lodStart[l] + f * 2 + t][0] = ((g_waterQuad[k] + f) << l) + v;
                    geometry->faceIndices[m_lodStart[l] + f * 2 + t][1] = ((g_waterQuad[k + 1] + f) << l) + v;
                    geometry->faceIndices[m_lodStart[l] + f * 2 + t][2] = ((g_waterQuad[k + 2] + f) << l) + v;
                }
    }   float *ctr = geometry->center; ctr[0] = 0.0f; ctr[1] = 0.0f; ctr[2] = 0.0f;
    geometry->CreateDrawList(1, 1, 1, 0); if (!geometry->_unk_0xa0) geometry->_unk_0x9c = (int)geometry->CreateStrips(); geometry->_unk_0xa5 |= 4;
    geometry->materials[0]->textures[0] = Tex.AddTexture("WaterBumpMap", new(__FILE__, __LINE__) char[0x4000], (MatFlag)8,
                                                         (TexFormat)0x13, 0x40, 0x40, (DataFormat)0, (TexType)0, 1, true);
    geometry->materials[0]->textures[0]->refcount++;
    geometry->materials[0]->textures[1] = Tex.AddTexture("WaterEnvironment", 0, (MatFlag)0x28, (TexFormat)0x48,
                                                         0x100, 0x100, (DataFormat)6, (TexType)0, 1, true);
    geometry->materials[0]->textures[1]->refcount++;
    char *vs = g_waterVSProjected; if (!sTexture::bProjectedBumpEnv) vs = g_waterVS;
    m_program = new(__FILE__, __LINE__) CWaterProgram("WaterProgram", (unsigned char *)vs, strlen(vs), false);
    if (m_program) m_program->refcount++;
    ((sAutoList *)&m_reflCamera)->Remove();     // the reflection camera is not in the camera list
    m_updateBump = true;
    float *bs = m_bumpScroll; bs[2] = 0.0f; bs[1] = 0.0f; bs[0] = 0.0f;
    m_foam = new(__FILE__, __LINE__) CSeaFoam;
}

// FUNCTION: SH3 0x00501e60
// CWaterObject::GetClassID: in-class body (WaterObject.h). fableL12: a vftable-only inline virtual is compiled on demand behind the constructor, in front of the local ??_G of the two import classes, as in sh3.exe (0x501e60 / 0x501e70 in front of 0x501ea0 / 0x501ec0); as an out-of-line function it follows them
//
//
//

// FUNCTION: SH3 0x00501e70
// CWaterObject::IsKindOf: in-class body (WaterObject.h), as GetClassID
//
//
//

// FUNCTION: SH3 0x00501ea0
// CWaterGeometry::`scalar deleting destructor'

// FUNCTION: SH3 0x00501ec0
// CWaterProgram::`scalar deleting destructor'

// Per frame: animate the waves, scroll the bump map with the wind (wrapped to -1..1), update the
// foam and upload the new normal map.
// FUNCTION: SH3 0x00501ee0
void CWaterObject::Action(float dt)
{
    m_sea.Update(dt);
    // Bump map scroll step.  The third component is never set (sh3.exe adds an
    // uninitialised stack value to m_bumpScroll[2]).
    float d[3];
    d[0] = m_sea.m_windDir[0] * m_sea.m_windSpeed * dt * m_sea.m_6c / (m_sea.m_20 * m_sea.m_heightScale * 3.0f);
    d[1] = m_sea.m_windDir[2] * m_sea.m_windSpeed * dt * m_sea.m_6c / (m_sea.m_24 * m_sea.m_18 * 3.0f);
    float *s = m_bumpScroll;   // added through a pointer: the wrap loops below reload each value
    s[0] += d[0];
    s[1] += d[1];
    s[2] += d[2];
    while (m_bumpScroll[0] > 1.0f)
        m_bumpScroll[0] -= 1.0f;
    while (m_bumpScroll[0] < -1.0f)
        m_bumpScroll[0] += 1.0f;
    while (m_bumpScroll[1] > 1.0f)
        m_bumpScroll[1] -= 1.0f;
    while (m_bumpScroll[1] < -1.0f)
        m_bumpScroll[1] += 1.0f;
    m_foam->Update((SeaMesh *)geometry, dt, g_bUnderwater, m_sea.m_14);
    if (m_updateBump) {
        geometry->UpdateDrawList(0, (unsigned int)-1, true);
        geometry->materials[0]->textures[0]->Update(0, 0, 0x40, 0x40, 0, 0, 0x40, 0, 0);
    }
    sObject::Action(dt);
    geometry->radius = 1e8f;
}

// 0x4a342cbd: recentre the sea at the origin.  1000: sent by RenderReflection's hierarchy sweep
// for every object; an object whose reflection controller (id 0x2f4496d7) agrees is drawn into
// the reflection with that controller switched on (it is asked with Message(1, underwater)).
// FUNCTION: SH3 0x005020d0
int CWaterObject::Message(int msg, unsigned int p1, unsigned int p2)
{
    switch (msg) {
    case 0x4a342cbd:
        local.t[2] = 0.0f;
        local.t[1] = 0.0f;
        local.t[0] = 0.0f;
        local.flag = true;
        break;
    case 1000: {
        sObject *obj = (sObject *)p1;
        sRuntimeInstance *light = ((sRuntimeInstance *)obj->_unk_0xa0)->FindByID(0, 0x2f4496d7, 0);
        if (light && ((sVirtual *)light)->Message(1, g_bUnderwater, 0)) {
            bool vis = obj->visible;
            obj->visible = true;
            ((sVirtual *)light)->Message(0, 1, 0);
            m_reflCamera.LowRender(obj, 0);
            ((sVirtual *)light)->Message(0, 0, 0);
            obj->visible = vis;
        }
        break;
    }
    }
    return 0;
}

// Render the reflection texture: the main camera mirrored in the water plane (y negated; not
// mirrored under water), every reflecting object drawn through Message 1000.
// FUNCTION: SH3 0x00502180 (matches since Kernel.h declares sMaterial::SetGlobalPixelShader as an in-class __declspec(noinline) body; not ordinal-sensitive: 64/64)
void CWaterObject::RenderReflection(sTexture *target, sCamera *cam)
{
    sCamera *rc = &m_reflCamera;
    rc->zNear = cam->zNear;
    rc->_unk_0xe4 = cam->_unk_0xe4;
    rc->zFar = cam->zFar;
    rc->world = cam->world;
    if (!g_bUnderwater) {
        rc->world.m[1][0] = -rc->world.m[1][0];
        rc->world.m[1][1] = -rc->world.m[1][1];
        rc->world.m[1][2] = -rc->world.m[1][2];
        rc->world.t[1] = -rc->world.t[1];
    }
    sObject::sFrame++;
    sMaterial::SetGlobalPixelShader((PixelShaderMode)1, 0);
    rc->SetRenderTarget(target, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f,
                        ((float)cam->viewportRight - cam->viewportLeft) /
                            (cam->viewportBottom - cam->viewportTop));
    rc->ClearViewport(3, m_reflColor, 0);
    if (rc->worldObject)
        rc->worldObject->HierarchySweep(this, 1000, 3);
    rc->RenderTransparentFaces(-1e8f);
    rc->ReleaseRenderTarget();
    sMaterial::SetGlobalPixelShader((PixelShaderMode)0, 0);
    sObject::sFrame--;
}

// Load the shader constants for this frame (vertex c2..c12, pixel c0..c1) and pick the water
// or the foam pixel shader (foam when the material has a foam texture).
// FUNCTION: SH3 0x005022c0 (c12's x/y/z through the library's inline SetVector: its pointer parameter is one more scratch-register pick before the m_foam load, so m_foam->m_14 goes through edx; fableB2)
void CWaterObject::SetupShaders(sCamera *cam)
{
    Transform3D inv;
    float c[13][4];                 // c0..c1 pixel shader, c2..c12 vertex shader constants
    cam->world.Inverse(inv);
    if (m_program) {
        // c2..c4: view rows scaled by the projection, c5: depth row
        float k = CAMF(cam, 0xf0);
        c[2][0] = inv.m[0][0] * k;
        c[2][1] = inv.m[0][1] * k;
        c[2][2] = inv.m[0][2] * k;
        c[2][3] = inv.t[0] * CAMF(cam, 0xf0);
        k = CAMF(cam, 0xf4);
        c[3][0] = inv.m[1][0] * k;
        c[3][1] = inv.m[1][1] * k;
        c[3][2] = inv.m[1][2] * k;
        c[3][3] = inv.t[1] * CAMF(cam, 0xf4);
        k = CAMF(cam, 0xf8);
        c[4][0] = inv.m[2][0] * k;
        c[4][1] = inv.m[2][1] * k;
        c[4][2] = inv.m[2][2] * k;
        c[4][3] = inv.t[2] * CAMF(cam, 0xf8) + CAMF(cam, 0xfc);
        c[5][0] = inv.m[2][0];
        c[5][1] = inv.m[2][1];
        c[5][2] = inv.m[2][2];
        c[5][3] = inv.t[2];
        // c8: specular, c9: camera position, c10: bump map tiling, c11: bump scroll
        float spec = g_bUnderwater ? m_sea.m_54 : m_sea.m_50; c[8][2] = spec;
        c[9][0] = cam->world.t[0];
        c[9][1] = cam->world.t[1];
        c[9][2] = cam->world.t[2];
        c[10][0] = m_sea.m_20;
        c[10][1] = m_sea.m_24;
        c[10][2] = m_sea.m_normalScale / m_sea.m_2c;
        c[11][0] = m_bumpScroll[0];
        c[11][1] = m_bumpScroll[1];
        c[11][2] = m_bumpScroll[2];
        c[8][0] = 0.0f;
        c[8][1] = 1.0f;
        c[8][3] = 0.1f;
        c[9][3] = 1.0f;
        c[0][0] = c[0][1] = c[0][2] = 0.0f;
        c[0][3] = 0.0f;
        c[11][3] = 0.0f;
        c[10][3] = 1.0f;





        // c6: fog range, 0.5, under-water flag + 1
        c[6][0] = 1.0f / (sCamera::fogZmax - sCamera::fogZmin);
        c[6][1] = c[6][0] * sCamera::fogZmax;
        c[6][2] = 0.5f;
        c[6][3] = g_bUnderwater + 1.0f;
        // c12: foam tiling and scroll
        SetVector(c[12], m_foam->m_18 / (m_sea.m_heightScale * 3.0f),
                  m_foam->m_18 / (m_sea.m_18 * 3.0f), m_foam->m_scroll);
        c[12][3] = m_foam->m_14;




        m_program->Enable();
        char *err = *(char **)((char *)m_program + 0x34);
        if (!err)
            sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 2, 11, c[2]);
        else
            cam->WriteText(10, 300, -1, err, (unsigned int)-1, -1);
    }
    // c0/c1: deep and shallow water colours (swapped under water), alpha = bump scale
    Quat *ps = (Quat *)c;
    ps[0] = *(Quat *)(g_bUnderwater ? &m_sea.m_30 : &m_sea.m_40);
    ps[1] = *(Quat *)(g_bUnderwater ? &m_sea.m_40 : &m_sea.m_30);
    ps[0].w = m_sea.m_60;
    ps[1].w = m_sea.m_64;
    sPixelShader::LoadVParameters((VParamClass)0, (VParamType)0, 0, 2, c);
    Transform3D id(true);
    ps[0].z = 0.0f;
    ps[0].y = 0.0f;
    ps[0].x = 0.0f;
    ps[0].w = 1.0f;
    sCamera::EnableTexGen(1, 0, 0, (TexGenMode)4, 0, &id, &ps[0]);
    float bump = m_sea.m_68 * 0.1f;
    sMaterial::SetBumpEnvParams(1, bump, 0.0f, 0.0f, bump, m_sea.m_60, m_sea.m_64);
    sMaterial::SetGlobalPixelShader((PixelShaderMode)1,
                                    geometry->materials[0]->textures[2] ? &g_FoamShader : &g_waterShader);
}

// Draw the wave patch as tile (x, z): c0 = tile centre + curvature constant, c1 = scales.
// The LOD is the first level l (1..5) with l * lod > 1; close tiles (lod <= 1) are stretched by
// 1.3 in x and z (as coded; purpose not confirmed).
// FUNCTION: SH3 0x005026d0
void CWaterObject::RenderTile(sCamera *cam, int x, int z, float lod)
{
    float c[8];
    c[3] = 0.5f / m_sea.m_5c;
    c[0] = x * m_sea.m_heightScale * 3.0f;
    c[1] = 0.0f;
    c[2] = z * m_sea.m_18 * 3.0f;
    float *center = geometry->center;
    center[0] = c[0];
    center[1] = c[1];
    center[2] = c[2];
    c[4] = m_sea.m_heightScale;
    c[5] = m_sea.m_14;
    c[6] = m_sea.m_18;
    c[7] = m_sea.m_1c;
    for (int l = 1; l <= 5; l++)
    {
        if (l * lod > 1.0f || l == 5)
        {
            geometry->SetDrawListRange(0, m_lodStart[l - 1], m_lodStart[l] - m_lodStart[l - 1]);
            break;
        }
    }
    if (lod <= 1.0f) {
        c[4] *= 1.3f;
        c[6] *= 1.3f;
    }
    sVertexProgram::LoadVParameters((VParamClass)0, (VParamType)0, 0, 2, c);
    cam->LowRender(this, 0);
}

// FUNCTION: SH3 0x00502800
// Wave height at (x, z): the wave mesh repeats every 3 tiles; the position is wrapped to
// the nearest period and the 65x65 vertex grid is sampled at the nearest vertex.
float CWaterObject::GetHeight(float x, float z)
{
    float rx = 1.0f / (m_sea.m_heightScale * 3.0f);
    float rz = 1.0f / (m_sea.m_18 * 3.0f);
    int sx = x < 0.0f ? -1 : 1;
    int ix = FtoU((rx * x - (int)(fabs(x) * rx + 0.5f) * sx + 0.5f) * 64.0f);
    int sz = z < 0.0f ? -1 : 1;
    int iz = FtoU((rz * z - (int)(fabs(z) * rz + 0.5f) * sz + 0.5f) * 64.0f);
    return geometry->vertices[iz * 65 + ix][1] * m_sea.m_14;
}

// Adds the point where the triangle edge e -> g_waterNext[e] crosses the near plane to m_horizon.
#define CLIP_EDGE(e)                                                                    \
    if ((tri[e][2] > cam->zNear) ^ (tri[g_waterNext[e]][2] > cam->zNear)) {             \
        float *o = m_horizon[m_horizonCount++];                                         \
        float t = (cam->zNear - tri[e][2]) / (tri[g_waterNext[e]][2] - tri[e][2]);      \
        float *b = tri[g_waterNext[e]];                                                 \
        o[0] = (b[0] - tri[e][0]) * t + tri[e][0];                                      \
        o[1] = (b[1] - tri[e][1]) * t + tri[e][1];                                      \
        o[2] = (b[2] - tri[e][2]) * t + tri[e][2];                                      \
    }

// Scales one coordinate in place (the coordinate is passed by reference: see ComputeHorizon's note).
inline void ScaleCoord(float &v, float s) { v *= s; }

// FUNCTION: SH3 0x00502930 (underwater test + near-plane horizon clip. fableB4: `found` first; fableS11 (item 198): the cell conversions written in the loop, the quad indices as one int[2] and fx named in front of sx give sh3.exe's three z induction variables, the shift behind the merge and every operand order; fableS12 (item 201): the tile offset of the loop is an array of its own, `off' (frame packer: pos alone has weight 8 against saved's 9 and off joins pos's dead group, so saved stands below pos as in sh3.exe; with the offsets kept in pos its weight was 16 and it stood first), and the screen scale goes through a reference to the coordinate (ScaleCoord): with the element's address in a variable the product with scale[2] == 1.0f folds to a load and a store of their own (`mov ecx, [eax + 8]' behind the store of [1]), where `p[2] *= scale[2]' is one mem-to-mem tuple whose load the scheduler issues in front of the `lea')
// Decides whether the camera is under water and collects m_horizon: the points where the
// wave triangles of the 5x5 grid quads around the camera cross the near plane, projected
// to [-1,1] screen space (two points per crossing triangle).
void CWaterObject::ComputeHorizon(sCamera *cam)
{
    float saved[3];
    float pos[3];
    float scale[3];
    float tri[3][3];
    int found;

    found = 0;
    pos[0] = cam->world.t[0];
    pos[1] = cam->world.t[1];
    pos[2] = cam->world.t[2];
    saved[0] = cam->world.t[0];
    saved[1] = cam->world.t[1];
    saved[2] = cam->world.t[2];
    scale[0] = 1.0f / (cam->_unk_0xe4 * cam->zNear);
    scale[1] = 1.0f / (CAM_E8(cam) * cam->zNear);
    m_horizonCount = 0;
    scale[2] = 1.0f;
    if (fabs(cam->world.t[1]) > 0.5f) {
        if (cam->world.t[1] < 0.0f)
            g_bUnderwater = true;
        else
            g_bUnderwater = false;
        return;
    }
    g_bUnderwater = GetHeight(saved[0], saved[2]) > saved[1] + 0.1f;

    // move the camera into the centre wave tile
    float fx = pos[0];                              // fx is named in front of sx (item 191 A: the operand keys of `sx * fx' and of the three m_sea products follow the numbers)
    float sx = m_sea.m_heightScale * 3.0f; fx /= sx;
    pos[2] = pos[2] / (m_sea.m_18 * 3.0f);
    int sign = fx < 0.0f ? -1 : 1;
    fx -= (int)(fabs(fx) + 0.5f) * sign;
    sign = pos[2] < 0.0f ? -1 : 1;
    float fz = pos[2] - (int)(fabs(pos[2]) + 0.5f) * sign;
    cam->world.t[0] = sx * fx;
    cam->world.t[2] = fz * (m_sea.m_18 * 3.0f);
    // fableS11: the tile cell of the camera is converted where the loop uses it (no cx / cz locals: sh3.exe converts fz first and forms the three z terms -2 - cz, -66 - cz, 62 - cz in front of fx's conversion, i.e. three hoisted loop expressions);
    // the quad indices are one two-element object, the z index starts as the middle tile's (sh3.exe shifts after the merge: with two int locals cl strength-reduces qz * 64 into the arms).
#define WAVE_CELL(v) ((int)(((v) + 0.5f) * -64.0f))
    for (int i = -2; i <= 2; i++) {
        for (int j = -2; j <= 2; j++) {
            float off[3]; int quad[2]; quad[0] = i - WAVE_CELL(fx); int z = j - WAVE_CELL(fz) + 64; quad[1] = j - WAVE_CELL(fz);
            off[0] = 0.0f; off[2] = 0.0f;       // the tile's offset in tile units (x and z)
            if (quad[0] < 0) {
                quad[0] += 64;
                off[0] = -3.0f;
            } else if (quad[0] >= 64) {
                quad[0] -= 64;
                off[0] = 3.0f;
            }
            if (z < 64) {
                quad[1] = z;
                off[2] = -3.0f;
            } else if (z >= 128) {
                quad[1] = j - WAVE_CELL(fz) - 64;
                off[2] = 3.0f;
            }
#undef WAVE_CELL

            int face = (quad[1] * 64 + quad[0]) * 2;
            for (int t = 0; t < 2; t++, face++) {
                for (int k = 0; k < 3; k++) {
                    float *p = tri[k];
                    float *v = geometry->vertices[geometry->faceIndices[face][k]];
                    p[0] = off[0] + v[0];
                    p[1] = v[1];
                    p[2] = off[2] + v[2];
                    p[0] = m_sea.m_heightScale * p[0];
                    p[1] *= m_sea.m_14;
                    p[2] *= m_sea.m_18;
                    VectorInverseTransform(*(float (*)[3])p, cam->world, *(float (*)[3])p);
                }
                int before = m_horizonCount; STAB_DO(if (m_horizonCount > 30) continue)   // SIM-222: m_horizon[32] full (pairs stay complete)
                CLIP_EDGE(0)
                CLIP_EDGE(1)
                CLIP_EDGE(2)
                if (m_horizonCount != before) {
                    float *p = m_horizon[m_horizonCount - 2];
                    ScaleCoord(p[0], scale[0]);
                    ScaleCoord(p[1], scale[1]);
                    ScaleCoord(p[2], scale[2]);
                    float *q = m_horizon[m_horizonCount - 1];
                    ScaleCoord(q[0], scale[0]);
                    ScaleCoord(q[1], scale[1]);
                    ScaleCoord(q[2], scale[2]);
#define HP(k, i) m_horizon[m_horizonCount - (k)][i]
                    if ((HP(2, 0) < -1.0f && HP(1, 0) < -1.0f) || (HP(2, 0) > 1.0f && HP(1, 0) > 1.0f))
                        m_horizonCount = before;    // off screen to the side
                    else if (HP(2, 1) < -1.0f && HP(1, 1) < -1.0f)
                        m_horizonCount = before;    // below the screen
                    else if (!(HP(2, 1) < 1.0f) && !(HP(1, 1) < 1.0f))
                        g_bUnderwater = true;       // above the screen
#undef HP
                    else
                        found = 1;
                }
            }
        }
    }
    if (!found)
        m_horizonCount = 0;
    if (m_horizonCount)
        g_bUnderwater = true;
    cam->world.t[0] = saved[0];
    cam->world.t[1] = saved[1];
    cam->world.t[2] = saved[2];
}

// FUNCTION: SH3 0x00503040
// Fills the depth buffer (colour writes off) below the clipped horizon line: a fan of
// triangles in view space at 1.0015 * zNear down to the bottom-left screen corner.
void CWaterObject::RenderHorizon(sCamera *cam)
{
// FUNCTION: SH3 0x0051ce80
// (atexit destructor of the static material below)
    static sMaterial mat((unsigned int)-1, 0, 0.0f, 0.0f, 0.0f, 0, 0, 0);     // 0x5ff070
    float w = cam->_unk_0xe4 * cam->zNear;
    float h = CAM_E8(cam) * cam->zNear;
    float z = cam->zNear * 1.0015f;
    sPoint pts[3] = {
        { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f },
        { -w, -h, z, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f }
    };
    sPoint *list[3] = { &pts[0], &pts[1], &pts[2] };
    sCamera::LoadModelViewMatrix(0);
    sCamera::SetColorMask(0);
    cam->BeginDrawPrimitive(&mat, 3, false);
    int best = 0;
    for (int i = 0; i < m_horizonCount; i++) {
        sPoint &p = pts[i & 1];
        p.x = w * m_horizon[i][0];
        p.y = h * m_horizon[i][1];
        p.z = z;
        if (m_horizon[i][0] > m_horizon[best][0])
            best = i;
        if (i & 1)
            cam->DrawPrimitive(list, false);
    }
    pts[0].x = w * m_horizon[best][0];
    pts[0].y = h * m_horizon[best][1];
    pts[0].z = z;
    pts[1].x = w;
    pts[1].y = -h;
    pts[1].z = z;
    cam->DrawPrimitive(list, false);
    cam->EndDrawPrimitive();
    sCamera::SetColorMask(0xf);
}

// The foam textures in slots 2 / 3 belong to CSeaFoam and are unhooked before it is deleted.
// FUNCTION: SH3 0x00503370
CWaterObject::~CWaterObject()
{
    EngFree(geometry->materials[0]->textures[0]->pixels);
    if (m_program)
        m_program->DeleteMe();
    geometry->materials[0]->textures[2] = 0;
    geometry->materials[0]->textures[3] = 0;
    delete m_foam;
}

inline float FastInvSqrt(float x); inline float FastRcp(float x);   // fableL12: defined behind Render (the end of the file). sh3.exe has RenderHorizon 0x503040, ~CWaterObject 0x503370, Render 0x503400 and the scalar deleting destructor 0x5037d0 in that order; RenderHorizon and the destructor are end-phase functions (the thunk of the function static, the local ??_G of CSeaFoam), so Render is one too: it stands in front of something it calls (re/docs/cl-emission-order.md, fableL11 / fableL12)
// FUNCTION: SH3 0x00503400 (fableB7: the tile centre goes into d through SetVector and the camera position is subtracted in place (d[0] / d[2] are x87 variables: `fld z*tileZ / fxch`); the height clamp is __max in the product (no local h: dist2 stays on the x87 stack and each fast-math inline stores its own argument); FastInvSqrt / FastRcp read their parameter's bits through a cast (parameter and result are two frame symbols: x, x, i and lod share the dead cam slot))
// Draws the wave tiles around the camera (m_334 tiles in each direction, 1 under water)
// with a LOD from the distance, using the water fog range while drawing.
bool CWaterObject::Render(sCamera *cam, Transform3D *tr, bool b)
{
    static bool s_inRender;         // 0x5ff11c
    if (s_inRender)
        return true;
    float lodScale = m_330 * m_sea.m_18 * m_sea.m_heightScale * 1080.0f;
    s_inRender = true;
    float tileX = m_sea.m_heightScale * 3.0f;
    float tileZ = m_sea.m_18 * 3.0f;
    int sign = cam->world.t[0] < 0.0f ? -1 : 1;
    int cx = (int)(fabs(cam->world.t[0]) / tileX + 0.5f) * sign;
    sign = cam->world.t[2] < 0.0f ? -1 : 1;
    int cz = (int)(fabs(cam->world.t[2]) / tileZ + 0.5f) * sign;
    float fogMin = sCamera::fogZmin;
    float fogMax = sCamera::fogZmax;
    sObject::Render(cam, tr, b);
    if (!g_bUnderwater)
        sCamera::SetFog(1, sCamera::fogcolor, m_338 * cam->zFar, m_33c * cam->zFar, 1.0f);
    geometry->radius = (m_sea.m_heightScale > m_sea.m_18 ? m_sea.m_heightScale : m_sea.m_18) * 2.12999988f;   // 0x400851eb, one ulp below 2.13f
    SetupShaders(cam);
    int range = g_bUnderwater ? 1 : m_334;
    for (int z = cz - range; z <= cz + range; z++) {
        for (int x = cx - range; x <= cx + range; x++) {
            float d[3], dir[3];
            SetVector(d, x * tileX, 0.0f, z * tileZ);
            d[0] -= cam->world.t[0];
            d[1] -= cam->world.t[1];
            d[2] -= cam->world.t[2];
            cam->world.GetColumn(dir, 2);
            float dist2 = d[2] * d[2] + d[1] * d[1] + d[0] * d[0];
            float lod;
            if (dist2 > 0.0f) {
                lod = __max(1.0f, fabs(d[1])) * CAMF(cam, 0xf0) * FastInvSqrt(dist2) * FastRcp(dist2) * lodScale;
            } else {
                lod = 0.0f;
            }
            if (dir[2] * d[2] + dir[1] * d[1] + dir[0] * d[0] > -geometry->radius)
                RenderTile(cam, x, z, lod);
        }
    }
    // pixel shader off, the vertex program off (when it is not the fixed pipeline's), texture
    // generation of stage 1 off: the inline at the head of the file (same code as written
    // out here; its standalone copy dates the three imports)
    ResetWaterShaders(this);
    if (!g_bUnderwater)
        sCamera::SetFog(1, sCamera::fogcolor, fogMin, fogMax, 1.0f);
    float *c = geometry->center;
    c[0] = cam->world.t[0]; c[1] = cam->world.t[1];
    c[2] = cam->world.t[2];
    sObject::AfterRender(cam, tr, b);
    s_inRender = false;
    return false;
}

// FUNCTION: SH3 0x005037d0
// CWaterObject::`scalar deleting destructor'

// Bit-trick approximations of 1/sqrt(x) and 1/x.
inline float FastInvSqrt(float x)
{
    int i = 0x5f3485bd - (*(int *)&x >> 1);
    return *(float *)&i;
}
inline float FastRcp(float x)
{
    int i = 0x7ef0d000 - *(int *)&x;
    return *(float *)&i;
}
