// VisualDamage.cpp - EnvSim.act, __FILE__ .\VisualDamage.cpp, 0x100123f0-0x10013c12.  EngAlloc
// lines 31-39 (the property tree) are attested: keep them in place.  The runtime class is a CRuntimeProps (dynamic initializer 0x10014770, atexit 0x10014990).
#include "../Stability/Stability.h"
#include "VisualDamage.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "../FileManager/FileManager.h"
// Explosion traces painted on a ship's hull.  For a hit of at least MinDamage hit points (the hit
// level of the shell's effect emitter, capped at MaxDamage) the hull triangles within the damage
// range (MinDamageRange..MaxDamageRange, linear in the damage) of the impact are copied into the
// decal mesh as a new material: the tiled dirt texture (DirtTileFactor tiles per 10 m) masked by
// the decal shape texture, both from data/Misc/.  Each new decal fades in to its alpha
// (MinDamageAlpha for the weakest hits).  VisualDamageManager delivers the hits.
// (The '//' lines keep the EngAlloc __LINE__ values in place.)
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: ENVSIM 0x100123f0
VisualDamageClass::VisualDamageClass()
{
    ExportClass("VisualDamage", "VisualDamage Render Controller.", (RuntimeCategory)1001,
        new(__FILE__, __LINE__) CCopyProp("MinDamage", "float", "The minimum number of hit points that generate a damage decal", (void *)offsetof(VisualDamage, m_fMinDamage), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxDamage", "float", "The number of hit points that cause the maximum damage", (void *)offsetof(VisualDamage, m_fMaxDamage), 4,
        new(__FILE__, __LINE__) CCopyProp("MinDamageRange", "float", "The radius of the damage decal for minimum damage", (void *)offsetof(VisualDamage, m_fMinDamageRange), 4,
        new(__FILE__, __LINE__) CCopyProp("MaxDamageRange", "float", "The radius of the damage decal for maximum damage", (void *)offsetof(VisualDamage, m_fMaxDamageRange), 4,
        new(__FILE__, __LINE__) CCopyProp("MinDamageAlpha", "float", "The transparency of the decal for minimum damage", (void *)offsetof(VisualDamage, m_fMinDamageAlpha), 4,
        new(__FILE__, __LINE__) CStrProp("MaskTextureName", "The texture used for decal shape", (void *)offsetof(VisualDamage, m_szMaskTexture), 0x20,
        new(__FILE__, __LINE__) CStrProp("DirtTextureName", "The tilable texture with explosion traces", (void *)offsetof(VisualDamage, m_szDirtTexture), 0x20,
        new(__FILE__, __LINE__) CCopyProp("DirtTileFactor", "float", "The number of tiles per 10 meters of ship surface", (void *)offsetof(VisualDamage, m_fDirtTileFactor), 4,
        new(__FILE__, __LINE__) CCopyProp("DirtRotationAngle", "float", "", (void *)offsetof(VisualDamage, m_fDirtRotationAngle), 4, 0))))))))));
}
ENG_ASSERT_OFFSET(VisualDamage, m_fMinDamage, 0x44);
ENG_ASSERT_OFFSET(VisualDamage, m_fMaxDamage, 0x40);
ENG_ASSERT_OFFSET(VisualDamage, m_fMinDamageRange, 0x50);
ENG_ASSERT_OFFSET(VisualDamage, m_fMaxDamageRange, 0x4c);
ENG_ASSERT_OFFSET(VisualDamage, m_fMinDamageAlpha, 0x48);
ENG_ASSERT_OFFSET(VisualDamage, m_szMaskTexture, 0x7c);
ENG_ASSERT_OFFSET(VisualDamage, m_szDirtTexture, 0x5c);
ENG_ASSERT_OFFSET(VisualDamage, m_fDirtTileFactor, 0x58);
ENG_ASSERT_OFFSET(VisualDamage, m_fDirtRotationAngle, 0x54);
VisualDamageClass g_VisualDamageClass;

// FUNCTION: ENVSIM 0x10012690
VisualDamage::VisualDamage(sRuntimeInstance **list, unsigned int) : sRenderController(list),
    m_bLoaded(false), m_pDecal(0)
{
    m_szDirtTexture[0] = 0;
    m_szMaskTexture[0] = 0;
    m_fTexScale = 0;
    m_fMaxDamage = 100.0f;
    m_fMinDamage = 30.0f;
    m_fMinDamageAlpha = 0.5f;
    m_fMaxDamageRange = 1.0f;
    m_fMinDamageRange = 0.3f;
    m_fDirtTileFactor = 1.0f;
    m_fDirtRotationAngle = 45.0f;
}

// FUNCTION: ENVSIM 0x10012700
unsigned int VisualDamage::GetClassID() { return VISUALDAMAGE_CLASSID; }

// FUNCTION: ENVSIM 0x10012710
bool VisualDamage::IsKindOf(unsigned int classID) { return classID == VISUALDAMAGE_CLASSID || sRenderController::IsKindOf(classID); }

// FUNCTION: ENVSIM 0x10012740
VisualDamage::VisualDamage(VisualDamage &other) : sRenderController(other)
{
    m_bLoaded = false;
    m_pDecal = 0;
    m_fMaxDamage = other.m_fMaxDamage;
    m_fMinDamage = other.m_fMinDamage;
    m_fMinDamageAlpha = other.m_fMinDamageAlpha;
    m_fMaxDamageRange = other.m_fMaxDamageRange;
    m_fMinDamageRange = other.m_fMinDamageRange;
    m_fDirtTileFactor = other.m_fDirtTileFactor;
    m_fDirtRotationAngle = other.m_fDirtRotationAngle;
    strcpy(m_szDirtTexture, other.m_szDirtTexture);
    strcpy(m_szMaskTexture, other.m_szMaskTexture);
    m_fTexScale = 0;
}

// FUNCTION: ENVSIM 0x100127d0
sRuntimeClass *VisualDamage::GetRuntimeClass() { return &g_VisualDamageClass; }

// FUNCTION: ENVSIM 0x100127e0
bool VisualDamage::BeforeRender(sCamera *cam, Transform3D *tr, bool render) { return true; }

// FUNCTION: ENVSIM 0x100127f0
void VisualDamage::AfterRender(sCamera *cam, Transform3D *tr, bool render)
{
    if (m_pDecal && m_pDecal->geometry->numVertices > 0) {
        m_pDecal->world = ((sObject *)target)->world;
        float a = m_fDirtRotationAngle * 0.017453292f;
        float c = cosf(a);
        float s = sinf(a);
        Quat planes[2] = { { 1, 0, 0, 0 }, { 0, 0, 1, 0 } };
        Transform3D m(true);
        float *p = &m.m[0][0];
        p[0] = c * m_fTexScale;
        p[1] = s * m_fTexScale;
        p[2] = 0;
        p[3] = -(m_fTexScale * s);
        p[4] = m_fTexScale * c;
        p[5] = 0;
        p[6] = 0;
        p[7] = 0;
        p[8] = 0;
        p[9] = 0;
        p[10] = 0;
        p[11] = 0;
        sCamera::EnableTexGen(0, 0, 0, (TexGenMode)4, planes, &m, 0);
        sCamera::SetBlendFunction((BlendFunc)7, (BlendFunc)8);
        cam->LowRender(m_pDecal, 0);
        sCamera::SetBlendFunction((BlendFunc)0, (BlendFunc)0);
        sCamera::EnableTexGen(0, 0, 0, (TexGenMode)4, planes, 0, 0);
    }
}

// Adds a decal around the impact point (VisualDamage.h): the mesh faces within the damage range
// FUNCTION: ENVSIM 0x10012a20
bool VisualDamage::OnHit(SRayHit *ev, float level)
{
    STAB_RETV(!m_bLoaded || !m_pDecal || !m_pDecal->geometry || !target || !((sObject *)target)->geometry, false) if (level < m_fMinDamage)   // COL-25: before the first Action (no decal); the mesh's planes, face indices and normals are tested where they are first read (below)
        return false;
    float (&dir)[3] = ev->m_vDir;
    if (dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2] < 0.001f)
        return false;
    if (level > m_fMaxDamage)
        level = m_fMaxDamage;
    sGeometry *src = ((sObject *)target)->geometry;
    if (!src->vertices)
        return false;
//
//
    VDVertex *verts = (VDVertex *)EngAlloc(src->numVertices << 3, __FILE__, __LINE__);
    unsigned char *faceIn = (unsigned char *)EngAlloc(src->numFaces, __FILE__, __LINE__);
    float p[3], d[3];
    VectorInverseTransform(p, ((sObject *)target)->world, *(float (*)[3])ev);
    VectorInverseRotate(d, ((sObject *)target)->world.m, dir);
    int i = 0;
    float range = (level - m_fMinDamage) * (m_fMaxDamageRange - m_fMinDamageRange) / (m_fMaxDamage - m_fMinDamage) + m_fMinDamageRange;
    for (; i < src->numVertices; i++) {
        verts[i].used = 0;
        verts[i].dist = VDSqrt(VDDist2(p, src->vertices[i]));
    }
    unsigned int nFaces = 0; STAB_DO(if (src->numFaces > 0 && (!src->faces || (!src->faceIndices && StabAnyFaceInRange(src, p, range)))) { EngFree(verts); EngFree(faceIn); return false; })   // COL-25: no planes (read for every face) / no face indices (read for a face in range)
    for (i = 0; i < src->numFaces; i++) {
        faceIn[i] = 0;
        float *pl = VD_FACEPLANES(src)[i];
        if (!(fabs(p[0] * pl[0] + p[1] * pl[1] + p[2] * pl[2] + pl[3]) > range)) {     // P4b: a NaN distance is inside, as the original
            float e1, e2, r1, r2;
            int k;
#define VD_F(n) src->faceIndices[i][n]
#define VD_D(n) verts[VD_F(n)].dist
#define VD_EDGES(a, b, c) e1 = VDDist2(src->vertices[VD_F(a)], src->vertices[VD_F(b)]); r1 = VDRSqrt(e1); \
                          e2 = VDDist2(src->vertices[VD_F(a)], src->vertices[VD_F(c)]); r2 = VDRSqrt(e2); k = VD_F(a)
            if (VD_D(0) > VD_D(1) && VD_D(0) > VD_D(2)) {
                VD_EDGES(0, 1, 2);
            } else if (VD_D(0) <= VD_D(1) && VD_D(1) > VD_D(2)) {
                VD_EDGES(1, 0, 2);
            } else {
                VD_EDGES(2, 0, 1);
            }
//
//
//
#undef VD_EDGES
#undef VD_D
#undef VD_F
//
//
//
            if (r1 * e1 + range <= verts[k].dist && r2 * e2 + range <= verts[k].dist)
                continue;
            verts[src->faceIndices[i][0]].used = 1;
            verts[src->faceIndices[i][1]].used = 1;
            verts[src->faceIndices[i][2]].used = 1;
            faceIn[i] = 1;
            nFaces++;
        }
    }
    unsigned short nVerts = 0; STAB_DO(if (nFaces && !src->normals) { EngFree(verts); EngFree(faceIn); return false; })   // COL-25: the normals of the used vertices are copied below (a face in range: they are used)
    for (i = 0; i < src->numVertices; i++)
        if (verts[i].used)
            verts[i].index = nVerts++;
    sGeometry *dst = m_pDecal->geometry; STAB_DO(if ((dst->vertices && dst->numMaterials >= 256) || dst->numVertices + nVerts + src->numTexCoords > 65536) { Random32(); Random32(); Random32(); EngFree(verts); EngFree(faceIn); return false; })   // COL-26: the byte material index and the short texcoord indices would wrap: no more decals on this ship.  A3-SIDE-02: at the real limits (the Kernel reads the texcoord indices as unsigned short, OTLENG_dx.CPP GEO_TCINDEX, and material 255 is a valid byte), and the refused hit still takes its three numbers from the shared generator (the draws below), so the random stream stays that of 1.4b
    int mat = 0;
    if (dst->vertices) {
        mat = dst->numMaterials;
        dst->numMaterials = mat + 1;
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
        sMaterial **mats = (sMaterial **)EngAlloc((mat + 1) * 4, __FILE__, __LINE__);
        memcpy(mats, dst->materials, mat * 4);
        EngFree(dst->materials);
        dst->materials = mats;
        dst->materials[mat] = (sMaterial *)mats[mat - 1]->Clone();
        dst->materials[mat]->refcount++;
    }
    float a = (level - m_fMinDamage) / (m_fMaxDamage - m_fMinDamage);
    if (a > 1.0f)
        a = 1.0f;
    float white[4] = { 1.0f, 1.0f, 1.0f, 0 };
    float alpha = ((1.0f - m_fMinDamageAlpha) * a + m_fMinDamageAlpha) * 255.0f + 8388608.0f;
    dst->materials[mat]->color = *(unsigned int *)&alpha & 0xFF | 0xFFFFFF00;
    *(Quat *)dst->materials[mat]->colorVec = *(Quat *)white;
//
    float (*v)[3] = (float (*)[3])EngAlloc((dst->numVertices + nVerts) * 12, __FILE__, __LINE__);
    if (dst->vertices) {
        memcpy(v, dst->vertices, dst->numVertices * 12);
        EngFree(dst->vertices);
    }
    dst->vertices = v;
//
//
    float (*n)[3] = (float (*)[3])EngAlloc((dst->numVertices + nVerts) * 12, __FILE__, __LINE__);
    if (dst->normals) {
        memcpy(n, dst->normals, dst->numVertices * 12);
        EngFree(dst->normals);
    }
    dst->normals = n;
    if (dst->texCoords) {
//
//
//
        void *tc = EngAlloc((dst->numTexCoords + nVerts) * 8, __FILE__, __LINE__);
        memcpy(tc, dst->texCoords, dst->numTexCoords * 8);
        EngFree(dst->texCoords);
        dst->texCoords = tc;
        dst->numTexCoords += nVerts;
    } else {
        dst->numTexCoords = src->numTexCoords + nVerts;
        //
        //
        dst->texCoords = EngAlloc((src->numTexCoords + nVerts) * 8, __FILE__, __LINE__);
        memcpy(dst->texCoords, src->texCoords, src->numTexCoords * 8);
    }
    unsigned int nf = nFaces & 0xFFFF;
    void *planes = EngAlloc((dst->numFaces + nf) * 16, __FILE__, __LINE__);
    if (dst->faces) {
        memcpy(planes, dst->faces, dst->numFaces * 16);
        EngFree(dst->faces);
    }
    dst->faces = planes;
//
//
    int (*fi)[3] = (int (*)[3])EngAlloc((dst->numFaces + nf) * 12, __FILE__, __LINE__);
    if (dst->faceIndices) {
        memcpy(fi, dst->faceIndices, dst->numFaces * 12);
        EngFree(dst->faceIndices);
    }
    dst->faceIndices = fi;
//
//
    void *fuv = EngAlloc((dst->numFaces + nf) * 6, __FILE__, __LINE__);
    if (dst->tcIndex[0]) {
        memcpy(fuv, dst->tcIndex[0], dst->numFaces * 6);
        EngFree(dst->tcIndex[0]);
    }
    dst->tcIndex[0] = (unsigned short *)fuv;
//
//
    void *ftc = EngAlloc((dst->numFaces + nf) * 6, __FILE__, __LINE__);
    if (dst->tcIndex[1]) {
        memcpy(ftc, dst->tcIndex[1], dst->numFaces * 6);
        EngFree(dst->tcIndex[1]);
    }
    dst->tcIndex[1] = (unsigned short *)ftc;
//
//
    unsigned char *flags = (unsigned char *)EngAlloc(dst->numFaces + nf, __FILE__, __LINE__);
    if (dst->faceFlags) {
        memcpy(flags, dst->faceFlags, dst->numFaces);
        EngFree(dst->faceFlags);
    }
    int v0 = dst->numVertices;
    int f0 = dst->numFaces;
    dst->numVertices = v0 + nVerts;
    dst->numFaces = f0 + nf;
    dst->faceFlags = flags;
    memset(flags + f0, mat, nf);
    float r[3];
    r[0] = (float)(2.0f * (Random32() * 2.3283064365386963e-10)) - 1.0f;
    r[1] = (float)(2.0f * (Random32() * 2.3283064365386963e-10)) - 1.0f;
    r[2] = (float)(2.0f * (Random32() * 2.3283064365386963e-10)) - 1.0f;
    Normalize(r, r);
    float m[3][3];
    GetMatrix(m, d, r, (GetMatrixMode)4);
    int j = 0;
    for (i = 0; i < src->numVertices; i++) {
        if (verts[i].used) {
            float *dv = dst->vertices[v0 + j], *sv = src->vertices[i];
            dv[0] = sv[0];
            dv[1] = sv[1];
            dv[2] = sv[2];
            dv = dst->normals[v0 + j], sv = src->normals[i];
            dv[0] = sv[0]; dv[1] = sv[1];
            dv[2] = sv[2];
            float rel[3], uv[3];
            rel[0] = src->vertices[i][0] - p[0];
            rel[1] = src->vertices[i][1] - p[1];
            rel[2] = src->vertices[i][2] - p[2];
            VectorInverseRotate(uv, m, rel);
            uv[2] = 0;
            float len = (float)sqrt(rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2]);
            Normalize(uv, uv);
            float inv = 1.0f / range;
            float s = len * inv;
            uv[0] *= s;
            uv[1] *= s;
            uv[2] = s * uv[2];
            VD_TEXCOORDS(dst)[j + v0 + src->numTexCoords][0] = (uv[0] * inv * len + 1.0f) * 0.5f;
            VD_TEXCOORDS(dst)[j + v0 + src->numTexCoords][1] = (inv * uv[1] * len + 1.0f) * 0.5f;
            j++;
        }
    }
    int k = 0;
    for (i = 0; i < src->numFaces; i++) {
        if (faceIn[i]) {
            int *sf = src->faceIndices[i];
            dst->faceIndices[f0 + k][0] = verts[sf[0]].index + v0;
            dst->faceIndices[f0 + k][1] = verts[src->faceIndices[i][1]].index + v0;
            dst->faceIndices[f0 + k][2] = verts[src->faceIndices[i][2]].index + v0;
            VD_FACEUV(dst)[f0 + k][0] = VD_FACEUV(src)[i][0];
            VD_FACEUV(dst)[f0 + k][1] = VD_FACEUV(src)[i][1];
            VD_FACEUV(dst)[f0 + k][2] = VD_FACEUV(src)[i][2];
            VD_FACETC(dst)[f0 + k][0] = verts[src->faceIndices[i][0]].index + (short)v0 + (short)src->numTexCoords;
            VD_FACETC(dst)[f0 + k][1] = verts[src->faceIndices[i][1]].index + (short)v0 + (short)src->numTexCoords;
            VD_FACETC(dst)[f0 + k][2] = verts[src->faceIndices[i][2]].index + (short)v0 + (short)src->numTexCoords;
            *(Quat *)VD_FACEPLANES(dst)[f0 + k] = *(Quat *)VD_FACEPLANES(src)[i];
            k++;
        }
    }
    EngFree(verts);
    EngFree(faceIn);
    return true;
}

//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
//
// FUNCTION: ENVSIM 0x10013820
void VisualDamage::Action(float dt)
{
    if (!m_bLoaded) {
        // first frame: the decal object with the dirt and mask textures
        sObject *ship = (sObject *)target;
        m_fTexScale = __max(ship->geometry->bboxMax[0] - ship->geometry->bboxMin[0],
                            __max(ship->geometry->bboxMax[1] - ship->geometry->bboxMin[1],
                                  ship->geometry->bboxMax[2] - ship->geometry->bboxMin[2])) * m_fDirtTileFactor;
        m_pDecal = new(__FILE__, __LINE__) sObject(0, new(__FILE__, __LINE__) sGeometry(0), 0);
        m_pDecal->refcount++;
        m_pDecal->geometry->numMaterials = 1;
        //
        m_pDecal->geometry->materials = (sMaterial **)EngAlloc(sizeof(sMaterial *), __FILE__, __LINE__);
        //
        m_pDecal->geometry->materials[0] = new(__FILE__, __LINE__) sMaterial(0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0);
        m_pDecal->geometry->materials[0]->refcount++;
        char path[0x80];
        strcpy(path, "data/Misc/");
        strcat(path, m_szDirtTexture);
        sTexture *tex = LoadTgaTexture(path, 8, 9, m_szDirtTexture);
        m_pDecal->geometry->materials[0]->textures[0] = tex;
        if (tex)
            tex->refcount++;
        m_pDecal->geometry->materials[0]->SetTexEnvFunction(0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
            (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
            (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        strcpy(path, "data/Misc/");
        strcat(path, m_szMaskTexture);
        tex = LoadTgaTexture(path, 0x28, 9, m_szMaskTexture);
        m_pDecal->geometry->materials[0]->textures[1] = tex;
        if (tex)
            tex->refcount++;
        m_pDecal->geometry->materials[0]->SetTexEnvFunction(1, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
            (RGBAOp)2, (RGBAOp)2, (RGBAOp)0, (RGBAScale)0, (RGBAFunc)5, (RGBASource)0, (RGBASource)3, (RGBASource)1,
            (RGBAOp)0, (RGBAOp)0, (RGBAScale)0);
        m_pDecal->geometry->center[0] = ship->geometry->center[0];
        m_pDecal->geometry->center[1] = ship->geometry->center[1];
        m_pDecal->geometry->center[2] = ship->geometry->center[2];
        m_pDecal->geometry->radius = ship->geometry->radius;
        m_bLoaded = true;
    }
    // the decals fade in up to their colour's alpha
    for (int i = 0; i < m_pDecal->geometry->numMaterials; i++) {
        sMaterial *mat = m_pDecal->geometry->materials[i];
        float a = dt + mat->alpha;
        if (255.0f * a <= (float)(mat->color & 0xFF))
            m_pDecal->geometry->materials[i]->alpha = a;
    }
}

// In-class members emitted with the vftables (bound by sh3match):
// FUNCTION: ENVSIM 0x10012970
// VisualDamage::Clone
// FUNCTION: ENVSIM 0x100129a0
// VisualDamageClass::CreateInstance
// FUNCTION: ENVSIM 0x100129e0
// ??_GVisualDamage

// COL-25 (stability fix, not in the original): does any face of the mesh pass OnHit's range test (the same expression
// as there)?  OnHit reads the face indices only for such a face.
bool StabAnyFaceInRange(sGeometry *src, float *p, float range)
{
    for (int i = 0; i < src->numFaces; i++) {
        float *pl = VD_FACEPLANES(src)[i];
        if (!(fabs(p[0] * pl[0] + p[1] * pl[1] + p[2] * pl[2] + pl[3]) > range))
            return true;
    }
    return false;
}
