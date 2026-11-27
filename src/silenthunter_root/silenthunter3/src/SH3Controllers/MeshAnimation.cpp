// MeshAnimation.cpp - "MeshAnimation" (SH3Controllers.act, __FILE__ .\MeshAnimation.cpp).
// ComputeNormals and Action follow the original (2026-11-04).
#include "MeshAnimation.h"
#include "../Stability/Stability.h"
MeshAnimationClass g_MeshAnimationClass;

// FUNCTION: SH3CONTROLLERS 0x1000b290
sRuntimeClass *MeshAnimation::GetRuntimeClass() { return &g_MeshAnimationClass; }

// FUNCTION: SH3CONTROLLERS 0x1000b2e0
void MeshAnimation::ComputeNormals(sGeometry *geo)
{
    STAB_RET(!geo->normals || !geo->faces || !geo->faceIndices) float (*v)[3] = geo->vertices;
    memset(geo->normals, 0, geo->numVertices * sizeof(float[3]));
    for (int i = 0; i < geo->numFaces; i++) {
        float *plane = (float *)geo->faces + 4 * i;   // the face table is re-read for every face (as the original)
        int *f = geo->faceIndices[i];
        float e[3], *a = v[f[0]], *b = v[f[1]];
        plane[0] = a[0] - b[0];
        plane[1] = a[1] - b[1];
        plane[2] = a[2] - b[2];
        f = geo->faceIndices[i]; a = v[f[0]]; b = v[f[2]];
        e[0] = a[0] - b[0];
        e[1] = a[1] - b[1];
        e[2] = a[2] - b[2];
        VectorialProduct(*(float (*)[3])plane, *(float (*)[3])plane, e);
        float *p = v[geo->faceIndices[i][0]];
        plane[3] = -(plane[0] * p[0] + p[1] * plane[1] + v[geo->faceIndices[i][0]][2] * plane[2]);
        float *n = geo->normals[geo->faceIndices[i][0]];
        n[0] = geo->normals[geo->faceIndices[i][0]][0] + plane[0];
        n[1] += plane[1];
        n[2] += plane[2];
        n = geo->normals[geo->faceIndices[i][1]];
        n[0] = plane[0] + n[0];
        n[1] += plane[1];
        n[2] += plane[2];
        n = geo->normals[geo->faceIndices[i][2]];
        n[0] = plane[0] + n[0];
        n[1] += plane[1];
        n[2] += plane[2];
    }
}

// "MeshAnimation" (no properties): makes a vertex-animated geometry (an animation controller
// on the geometry moves its vertices) render correctly on a cloned object.  The first Action
// gives the clone private copies of the face planes, vertices and normals (the source keeps
// its own), points the geometry's animation at the private vertices and builds a draw list
// (with per-face extra data when a BumpMap controller, class 0x180FF4A7, is present).  Each
// frame, when the object is visible and the geometry changed, ComputeNormals recomputes the
// face planes and vertex normals and the draw list is refreshed; BeforeRender/AfterRender
// have the renderer normalize the normals.  (The lines above keep EngAlloc on 60-62, 69.)
// FUNCTION: SH3CONTROLLERS 0x1000b480
void MeshAnimation::Action(float dt)
{
    sObject *obj = (sObject *)target;
    sGeometry *g = obj->geometry;
    if (!g)
        return; STAB_RET(!(g->sharedFlags & 1) && (!g->source || !g->source->faces || !g->source->vertices || !g->source->normals))   // COL-73: a clone whose source has no faces/vertices/normals
    if (!(g->sharedFlags & 1)) {
        memcpy(g->faces = EngAlloc(g->numFaces << 4, __FILE__, __LINE__), g->source->faces, g->numFaces << 4); //@L60
        memcpy(g->vertices = (float (*)[3])EngAlloc(g->numVertices * sizeof(float[3]), __FILE__, __LINE__), g->source->vertices, g->numVertices * sizeof(float[3]));
        memcpy(g->normals = (float (*)[3])EngAlloc(g->numVertices * sizeof(float[3]), __FILE__, __LINE__), g->source->normals, g->numVertices * sizeof(float[3]));
        sRefTarget *c = (sRefTarget *)g->controllers; g->sharedFlags |= 1;
        if (c && FLD(void *, c, 0x2C) != g->vertices) FLD(void *, c, 0x2C) = g->vertices;
    }
    if (!g->_unk_0xa0) {
        bool mod = ((sRuntimeInstance *)obj->_unk_0xa0)->FindByID(0, 0x180FF4A7, 0) != 0;   // the render controllers (BumpMap)
        if (!g->_unk_0x64 && mod)
            g->_unk_0x64 = EngAlloc(g->numFaces << 2, __FILE__, __LINE__); //@L69
        sGeometry *src = g->source;
        g->source = 0;
        g->CreateDrawList(true, true, false, true);
        g->source = src;
        m_pAnim = (void *)g->_unk_0xa0;
        if (!mod) {
            Remove();
            Link((sAutoList **)&obj->_unk_0xa0);   // becomes a render controller of the object
        }
    }
    for (sRefTarget *c = (sRefTarget *)obj->geometry->controllers; c; c = (sRefTarget *)c->next)
        FLD(int, c, 0x38) = 0;
    if (obj->_unk_0xb0 && obj->geometry->_unk_0xa4) {
        ComputeNormals(obj->geometry);
        obj->geometry->UpdateDrawList(0, 0xFFFFFFFF, true);
        obj->geometry->_unk_0xa4 = 0;
    }
}

// Header (MeshAnimation.h) and compiler-generated functions:
// FUNCTION: SH3CONTROLLERS 0x1000b190
// MeshAnimationClass::CreateInstance
// FUNCTION: SH3CONTROLLERS 0x1000b1d0
// MeshAnimation::GetClassID (folded with MeshAnimationClass::GetClassID)
// FUNCTION: SH3CONTROLLERS 0x1000b1e0
// MeshAnimation::IsKindOf
// FUNCTION: SH3CONTROLLERS 0x1000b210
// MeshAnimation::Clone
// FUNCTION: SH3CONTROLLERS 0x1000b250
// MeshAnimation::BeforeRender
// FUNCTION: SH3CONTROLLERS 0x1000b270
// MeshAnimation::AfterRender
// FUNCTION: SH3CONTROLLERS 0x1000b2a0
// MeshAnimation::`scalar deleting destructor'
