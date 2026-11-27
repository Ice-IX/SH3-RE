// Object.cpp - scene objects of Kernel.dll (__FILE__ ".\Object.cpp"; the EngAlloc call of
// sGeometry::RayIntersect that survived LTCG inlining is on line 214: keep it there).  Notes
// and the deleting-destructor annotations of this object are at the end of the file.
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include "KernelImpl_Object.h"
// allocsize, WriteMessage: OTLENG_dx.CPP (.bss 0x10077518 / 0x10077510)
// .data of this object (0x10068138-0x1006814f, definition order): fDefMinRenderDim, the strip
// builder's index table (next3, below) and sObject::sFrame.
float sGeometry::fDefMinRenderDim = 4.0f;

// FUNCTION: KERNEL 0x1000c5b0
void *EngAlloc(unsigned int size, char const *file, int line)
{
    void *p = 0;
    STAB_DO(if (size) { p = malloc(size); if (p) allocsize += _msize(p); } return p) if (size) allocsize += _msize(p = malloc(size));     // KRN-10: no _msize(NULL) when malloc fails (size 0 still gives NULL)
    return p;
}
void *operator new(unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); }
void *operator new[](unsigned int size, char const *file, int line) { return EngAlloc(size, file, line); } void *operator new(unsigned int size) { return EngAlloc(size, 0, 0); }   // the plain new d3dx9.lib calls (ICF-folded with EngAlloc at 0x1000c5b0)
// FUNCTION: KERNEL 0x1000c870
sRuntimeInstance *GlobalFind(unsigned int *id)
{
    sRuntimeInstance *r = sObject::globallist->FindByID(id[0], id[1], 1);
    if (!r) r = sGeometry::globallist->FindByID(id[0], id[1], 1);
    if (!r) r = sMaterial::globallist->FindByID(id[0], id[1], 1);
    if (!r) r = sRuntimeInstance::globallist->FindByID(id[0], id[1], 1);
    return r;
}
// FUNCTION: KERNEL 0x1000c8e0
sGeometry::sGeometry(sRuntimeInstance **list) : sRefTarget(list)
{
    vertices = 0; normals = 0; faces = 0; faceIndices = 0; faceFlags = 0; texCoords = 0;
    numVertices = 0; numFaces = 0; numTexCoords = 0; numMaterials = 0; materials = 0;
    _unk_0x68 = 0; _unk_0x64 = 0; FLD(int, 0x6c) = 0; source = 0; _unk_0xa4 = 1;
    memset(&_unk_0x48, 0, 16);
    _unk_0x9c = 0; _unk_0xa0 = 0; _unk_0xa5 = 0; sharedFlags = 3; FLD(unsigned char, 0xa7) = 2;
    memset(bboxMin, 0, 24); memset(center, 0, 16);
    _unk_0xa8 = *(int *)&fDefMinRenderDim;
}
// FUNCTION: KERNEL 0x1000c9b0
sGeometry::sGeometry(sGeometry &o) : sRefTarget(o)
{
    int i;
    numFaces = o.numFaces; numVertices = o.numVertices; numTexCoords = o.numTexCoords; numMaterials = o.numMaterials;
    _unk_0x9c = o._unk_0x9c; _unk_0xa0 = o._unk_0xa0; faceFlags = o.faceFlags; _unk_0x68 = o._unk_0x68;
    faceIndices = o.faceIndices;
    _unk_0x48 = o._unk_0x48; _unk_0x4c = o._unk_0x4c; _unk_0x50 = o._unk_0x50; _unk_0x54 = o._unk_0x54;
    materials = new(__FILE__, __LINE__) sMaterial *[o.numMaterials];
    memcpy(materials, o.materials, o.numMaterials * 4);
    for (i = 0; i < numMaterials; i++)
        materials[i]->refcount++;
    sController *c = o.controllers;
    sharedFlags = 0;
    for (; c; c = (sController *)c->next) {
        if (c->target == o.vertices)
            sharedFlags |= 1;
        else if (c->target == o.texCoords)
            sharedFlags |= 2;
    }
    if (sharedFlags & 1) {
        faces = new(__FILE__, __LINE__) char[numFaces * 16];
        memcpy(faces, o.faces, numFaces * 16);
        vertices = new(__FILE__, __LINE__) float[numVertices][3];
        memcpy(vertices, o.vertices, numVertices * 12);
        normals = new(__FILE__, __LINE__) float[numVertices][3];
        memcpy(normals, o.normals, numVertices * 12);
        if (o.sharedFlags & 4) sharedFlags |= 4;
    } else {
        faces = o.faces;
        vertices = o.vertices;
        normals = o.normals;
    }
    if (sharedFlags & 2) {
        texCoords = new(__FILE__, __LINE__) char[numTexCoords * 8];
        memcpy(texCoords, o.texCoords, STAB_SEL(numTexCoords * 8, numTexCoords * 12));     // KRN-03: a texture coordinate is 2 floats (the block is * 8)
    } else
        texCoords = o.texCoords;
    _unk_0x64 = 0;
    if (o._unk_0x64) {
        _unk_0x64 = new(__FILE__, __LINE__) char[numVertices * 4];
        memcpy(_unk_0x64, o._unk_0x64, numVertices * 4);
    }
    FLD(int, 0x6c) = FLDP(&o, int, 0x6c);
    *(Quat *)center = *(Quat *)o.center;
    *(sBox *)bboxMin = *(sBox *)o.bboxMin;
    source = &o;
    o.refcount++;
    _unk_0xa5 = o._unk_0xa5;
    for (c = controllers; c; c = (sController *)c->next) {
        if (c->IsKindOf(0x18)) {
            // the controller animates the vertices or the texture coordinates of o
            void *t = FLDP(FLDP(c, sController *, 0x40), void *, 0x2c) == o.texCoords ? (void *)texCoords
                                                                                    : (void *)vertices;
            c->Assign(t, (bool *)&_unk_0xa4, 0);
        } else
            c->Assign(this, 0, 0);
    }
    FLD(unsigned char, 0xa7) = FLDP(&o, unsigned char, 0xa7);
    _unk_0xa8 = o._unk_0xa8;
    ComputeNormals(true, true, true);
}
// FUNCTION: KERNEL 0x1000cd70
sGeometry::~sGeometry()
{
    sRefTarget::DeleteCtlList(&controllers);
    if (sharedFlags & 1) {
        delete[] faces;
        delete[] vertices;
        delete[] normals;
    }
    if (sharedFlags & 2) delete[] texCoords;
    if (source) source->DeleteMe();
    else {
        EngFree(faceFlags);
        EngFree(FLD(void *, 0x6c));
        for (int i = 0; i < 4; i++)
            delete[] (&FLD(char *, 0x48))[i];
        delete[] (char *)_unk_0x9c;
        DeleteDrawList();
        delete[] faceIndices;
        delete[] _unk_0x68;
    }
    delete[] _unk_0x64;
    if (materials) {
        for (int i = 0; i < numMaterials; i++)
            if (materials[i])
                materials[i]->DeleteMe();
        delete[] materials;
    }
}
// FUNCTION: KERNEL 0x1000d110
void sGeometry::ComputeBoundingBox()
{
    int i;
    if (!numVertices) {
        memset(bboxMin, 0, 24);
        memset(center, 0, 16);
        return;
    }
    VectorCopy(bboxMin, vertices[0]);
    VectorCopy(bboxMax, vertices[0]);
    for (i = 1; i < numVertices; i++) {
        if (bboxMin[0] > vertices[i][0]) bboxMin[0] = vertices[i][0];
        if (bboxMin[1] > vertices[i][1]) bboxMin[1] = vertices[i][1];
        if (bboxMin[2] > vertices[i][2]) bboxMin[2] = vertices[i][2];
        if (bboxMax[0] < vertices[i][0]) bboxMax[0] = vertices[i][0];
        if (bboxMax[1] < vertices[i][1]) bboxMax[1] = vertices[i][1];
        if (bboxMax[2] < vertices[i][2]) bboxMax[2] = vertices[i][2];
    }
    for (i = 0; i < 3; i++)
        center[i] = (bboxMax[i] - bboxMin[i]) * 0.5f + bboxMin[i];
    radius = 0;
    for (i = 0; i < numVertices; i++) {
        float dx = vertices[i][0] - center[0];
        float dy = vertices[i][1] - center[1];
        float dz = vertices[i][2] - center[2];
        float r = dx * dx + dy * dy + dz * dz;
        if (r > radius) radius = r;
    }
    radius = (float)sqrt(radius);
}
// FUNCTION: KERNEL 0x1000d2d0
void sGeometry::ComputeNormals(bool unitFaces, bool vertexNormals, bool unitVertices)
{
    int i;
    if (!numVertices || !faces) return;
    if (vertexNormals && normals)   // K3 fix: the 2nd argument decides (was the 1st; 0x1000d2ec)
        memset(normals, 0, numVertices * 12);
    for (i = 0; i < numFaces; i++) {
        ComputeFaceNormal(((Quat *)faces)[i], vertices[faceIndices[i][0]], vertices[faceIndices[i][1]],
                          vertices[faceIndices[i][2]], unitFaces);
        if (STAB_SEL(vertexNormals && normals, vertexNormals)) {     // K-ComputeNormals: no normals array
            for (int k = 0; k < 3; k++)
                VectorAdd(normals[faceIndices[i][k]], normals[faceIndices[i][k]],
                          *(float (*)[3])&((Quat *)faces)[i]);
            // The 1st argument only normalizes the face planes; the 2nd recomputes the vertex
            // normals (sum of the face normals; an original quirk: no null test of normals here),
            // the 3rd normalizes them.  K3 found that the 1st was tested in place of the 2nd.
        }
    }
    if (STAB_SEL(vertexNormals && normals && unitVertices, vertexNormals && unitVertices))   // K3 fix: the 2nd argument, as above; K-ComputeNormals
        for (i = 0; i < numVertices; i++)
            Normalize(normals[i], normals[i]);
    _unk_0xa4 = 0;
    if (vertexNormals) {   // K3 fix: the 2nd argument, as above
        sGeometry *g = this;
        while (!(sharedFlags & 1) && g->source)
            g = g->source;
        g->sharedFlags &= ~4;
    }
}

// FUNCTION: KERNEL 0x1000d4e0
int sGeometry::RayIntersect(float (&org)[3], float (&dir)[3], float tmin, float *tmax, bool first)
{
    int hit = -1;
    float d[3];
    d[0] = org[0] - center[0];
    d[1] = org[1] - center[1];
    d[2] = org[2] - center[2];
    float b = d[0] * dir[0] + d[2] * dir[2] + d[1] * dir[1];
    float disc = radius * radius + (b * b - (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]));
    if (disc >= 0 && fabs(b) * b < disc && disc > fabs(b + tmin) * (b + tmin) &&
        fabs(b + *tmax) * (b + *tmax) + disc > 0)
    {
        if (!faceIndices)
            return 0;
        GetNormalVector(d, dir);
        float plane = d[0] * org[0] + d[1] * org[1] + d[2] * org[2];
        bool *side = new(__FILE__, __LINE__) bool[numVertices];
        int i;
        for (i = 0; i < numVertices; i++)
            side[i] = d[0] * vertices[i][0] + d[1] * vertices[i][1] + d[2] * vertices[i][2] >= plane;
        for (i = 0; i < numFaces; i++) {
            int *f = faceIndices[i];
            int n = side[f[0]] + side[f[1]] + side[f[2]];
            if (n == 0 || n == 3)
                continue;
            float *p = (float *)&((Quat *)faces)[i];
            bool cull = !materials[faceFlags[i]]->_unk_0xa5;
            float dist = org[0] * p[0] + p[1] * org[1] + p[2] * org[2] + p[3];
            if (cull && dist < 0)
                continue;
            float den = dir[0] * p[0] + p[2] * dir[2] + p[1] * dir[1];
            if (cull && den > 0)
                continue;
            if (den == 0)
                continue;
            float t = -(dist / den);
            if (t < *tmax && t > tmin) {
                VectorMulAdd(d, org, t, dir);
                if (PointInsideTriangleQuad(vertices[f[0]], vertices[f[1]], vertices[f[2]], d,
                                            *(float (*)[3])p, 0) < 0) {
                    hit = i;
                    *tmax = t;
                    if (first)
                        break;
                }
            }
        }
        delete[] side;
    }
    return hit;
}

// FUNCTION: KERNEL 0x1000d8b0
void sGeometry::ReplaceMaterial(int index, sMaterial *mat)
{
    sMaterial *old = materials[index];
    for (int i = 0; i < numMaterials; i++)
        if (materials[i] == old) {
            old->DeleteMe();
            materials[i] = mat;
            mat->refcount++;
        }
}

// Triangle-strip builder (CreateStrips): one record per usable face, 0x18 bytes.
struct sStripFace
{
    int  slot;          // +0x00  record index of a face (per face index), -1: none
    int  face;          // +0x04  face index
    int  adj[3];        // +0x08  neighbour face across edge i, -1: none
    char nadj;          // +0x14  number of neighbours
    char mark;          // +0x15
};

static int next3[4] = { 1, 2, 0, 1 };   // i + 1 mod 3 (next3[i + 1]: i + 2 mod 3)
unsigned int sObject::sFrame = 1;

// Connects face `face` (record `self`) and the face of record `other` if they share an edge
// with matching texture coordinates (both UV sets).
// LTCG convention: g in eax (g wins esi in the body).  Only CreateStrips calls it.  Global
// linkage (not static) so that the relink can /ORDER it; LTCG treats both alike.
#define GEO_UV(g, set)  ((unsigned short *)(g)->set)
#define GEO_TC(g)       ((float (*)[2])(g)->texCoords)
// FUNCTION: KERNEL 0x1000d900
void ConnectFaces(sGeometry *g, int face, int other, sStripFace *recs, int self)
{
    int *fa = g->faceIndices[face];
    sStripFace *ro = &recs[other];
    int fb = ro->face;
    int *pb = g->faceIndices[fb];
    int i, j, k;
    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            if (fa[i] == pb[j] && fa[next3[i]] == pb[next3[j + 1]])
                goto found;
    return;
found:
    // FITTED: the UV sets and texture coordinates are read through g at every use (GEO_UV /
    // GEO_TC, standing in for typed members), no locals: that gives g the reference count to
    // win esi, so LTCG passes it in eax and the k loop reloads g->_unk_0x48 (codegen item 20).
    for (k = 0; k < 2; k++) {
        if (g->_unk_0x48) {
            int a = GEO_UV(g, _unk_0x48)[face * 3 + i], b = GEO_UV(g, _unk_0x48)[fb * 3 + j];
            if (a != b) {
                if (fabs(GEO_TC(g)[a][0] - GEO_TC(g)[b][0]) > 0.015f)
                    return;
                if (fabs(GEO_TC(g)[a][1] - GEO_TC(g)[b][1]) > 0.015f)
                    return;
            }
        }
        if (g->_unk_0x4c) {
            int a = GEO_UV(g, _unk_0x4c)[face * 3 + i], b = GEO_UV(g, _unk_0x4c)[fb * 3 + j];
            if (a != b) {
                if (fabs(GEO_TC(g)[a][0] - GEO_TC(g)[b][0]) > 0.015f)
                    return;
                if (fabs(GEO_TC(g)[a][1] - GEO_TC(g)[b][1]) > 0.015f)
                    return;
            }
        }
        i = next3[i];
        j = next3[j + 1];
    }
    if (recs[self].adj[i] == -1 && recs[other].adj[j] == -1) {
        recs[self].nadj++;
        recs[self].adj[i] = ro->face;
        ro->nadj++;
        recs[other].adj[j] = face;
    }
}

// Builds the triangle strips of each run of faces with the same material.  Result layout:
// [nruns] { [material] [ushort nstrips] { [ntris] { [ushort face] [edge] } } }.  Strips of
// two triangles are parked at the end of the work buffer (`tail`) and flushed after the run
// or before the next single triangle.
// FUNCTION: KERNEL 0x1000dac0
unsigned char *sGeometry::CreateStrips()
{
    if (!numVertices || !numFaces) return 0;
    int nrec = 0, start = 0, cur = 0;
    sStripFace *recs = new(__FILE__, __LINE__) sStripFace[numFaces];
    unsigned char *buf = new(__FILE__, __LINE__) unsigned char[numFaces * 4 + 0x301];
    unsigned char *end = buf + numFaces * 4 + 0x301;
    unsigned char *tail = end;
    unsigned short (*vfaces)[16] = new(__FILE__, __LINE__) unsigned short[numVertices][16];
    buf[0] = 0;
    unsigned char *out = buf + 1;
    int i, k, m;
    for (i = 0; i < numVertices; i++)
        vfaces[i][0] = 0;
    for (i = 0; i < numFaces; i++) {
        recs[i].slot = -1;
        int *f = faceIndices[i];
        if (f[0] != f[1] && f[0] != f[2] && f[1] != f[2]) {
            for (k = 0; k < 3; k++) {
                int v = faceIndices[i][k];
                if (vfaces[v][0] < 15)
                    vfaces[v][++vfaces[v][0]] = (unsigned short)i;
            }
        }
    }
    for (; start < numFaces; start = cur) {
        buf[0]++;
        *out++ = faceFlags[cur];
        for (; cur < numFaces; cur++)
            if (faceFlags[start] != faceFlags[cur])
                break;
        int j;
        for (j = start; j < cur; j++) {
            int *f = faceIndices[j];
            if (f[0] == f[1] || f[0] == f[2] || f[1] == f[2])
                continue;
            recs[j].slot = nrec;
            sStripFace *r = &recs[nrec];
            r->face = j;
            r->nadj = 0;
            r->adj[2] = -1;
            r->adj[1] = -1;
            r->adj[0] = -1;
            for (k = 0; k < 3; k++)
                for (m = 1; m <= vfaces[f[k]][0]; m++)
                    recs[vfaces[f[k]][m]].mark = 0;
            for (k = 0; k < 3; k++)
                for (m = 1; m <= vfaces[f[k]][0]; m++)
                    recs[vfaces[f[k]][m]].mark++;
            if (vfaces[f[0]][0] == 15 || vfaces[f[1]][0] == 15 || vfaces[f[2]][0] == 15) {
                for (k = 0; k < nrec; k++)
                    ConnectFaces(this, j, k, recs, nrec);
            } else {
                for (k = 0; k < 3; k++)
                    for (m = 1; m <= vfaces[f[k]][0]; m++) {
                        int o = vfaces[f[k]][m];
                        if (recs[o].mark >= 2 && o != j) {
                            recs[o].mark = 0;
                            if (recs[o].slot != -1)
                                ConnectFaces(this, j, recs[o].slot, recs, nrec);
                        }
                    }
            }
            nrec++;
        }
        unsigned short *nstrips = (unsigned short *)out;
        *nstrips = 0;
        out += 2;
        while (nrec) {
            (*nstrips)++;
            unsigned char *hdr = out++;
            int r;
            for (r = 0; r < nrec; r++)
                if (recs[r].nadj > 0)
                    break;
            if (r == nrec)
                r = 0;
            else
                for (k = r + 1; k < nrec; k++) {
                    if (recs[k].nadj < recs[r].nadj && recs[k].nadj > 0)
                        r = k;
                    if (recs[r].nadj == 1)
                        break;
                }
            sStripFace *rr = &recs[r];
            if (!rr->nadj) {
                if (tail != end) {
                    memcpy(hdr, tail, end - tail);
                    hdr += end - tail;
                    out = hdr + 1;
                    tail = end;
                }
                *hdr = 1;
                *(unsigned short *)out = (unsigned short)rr->face;
                out[2] = 0;
                int s = rr->slot;
                nrec--;
                *rr = recs[nrec];
                recs[rr->face].slot = r;
                rr->slot = s;
                recs[*(unsigned short *)out].slot = -1;
                out += 3;
            } else {
                int e = -1;
                *hdr = 0;
                while (r != -1) {
                    if (*hdr >= 255)
                        break;
                    if (e == -1) {
                        e = 1;
                        if (recs[r].adj[e] == -1) {
                            e = 2;
                            if (recs[r].adj[e] == -1)
                                e = 0;
                        }
                        out[2] = (unsigned char)e;
                    } else
                        out[2] = (unsigned char)next3[e - (*hdr & 1) + 1];
                    int cr = r;
                    unsigned short fc = (unsigned short)recs[r].face;
                    *(unsigned short *)out = fc;
                    r = recs[cr].adj[e];
                    e = fc;
                    out += 3;
                    if (r != -1) {
                        r = recs[r].slot;
                        if (recs[r].adj[0] == fc)
                            e = 2;
                        else
                            e = recs[r].adj[1] != fc;
                        if (*hdr & 1)
                            e = next3[e + 1];
                        if (r == nrec - 1)
                            r = cr;
                    }
                    sStripFace *p = &recs[cr];
                    for (k = 0; k < 3; k++)
                        if (p->adj[k] != -1) {
                            int q = recs[p->adj[k]].slot;
                            for (m = 0; m < 3; m++)
                                if (recs[q].adj[m] == p->face) {
                                    recs[q].adj[m] = -1;
                                    recs[q].nadj--;
                                    break;
                                }
                        }
                    int s = p->slot;
                    nrec--;
                    int of = p->face;
                    *p = recs[nrec];
                    recs[p->face].slot = cr;
                    p->slot = s;
                    recs[of].slot = -1;
                    (*hdr)++;
                }
            }
            if (*hdr == 2) {
                tail -= 7;
                memcpy(tail, hdr, 7);
                out = hdr;
            }
        }
        if (tail != end) {
            memcpy(out, tail, end - tail);
            out += end - tail;
            tail = end;
        }
    }
    delete[] vfaces;
    delete[] recs;
    unsigned int size = out - buf;
    unsigned char *res = new(__FILE__, __LINE__) unsigned char[size];
    memcpy(res, buf, size);
    delete[] buf;
    return res;
}

// ===========================================================================
// sObject
// ===========================================================================

// .bss of this object, 0x1006c5b4-0x100771f7, in definition order (all `= 0`: codegen-recipes item 23)
float sCamera::fGlobalTransparencyFactor = 0;        // 0x1006c5b4
// the transparent-face sort pool (as data carves they were stubs: RenderTransparentFaces kept left_block in a callee-saved register)
float sCamera::pool[10000] = { 0 };                  // 0x1006c5b8
float *sCamera::bp[1000] = { 0 };                    // 0x100761f8
int sCamera::poolpos = 0;                            // 0x10077198
int sCamera::blocks = 0;                             // 0x1007719c
int sCamera::left_block = 0;                         // 0x100771a0
int sCamera::FrameObjects = 0, sCamera::FrameVertices = 0, sCamera::FrameFaces = 0;   // 0x100771a4
float sCamera::fogDensity = 0, sCamera::fogZmax = 0, sCamera::fogZmin = 0;           // 0x100771b0
int sCamera::fogcolor = 0, sCamera::fogtype = 0;     // 0x100771bc
sVertexProgram *sVertexProgram::VertexProgramsList = 0;   // 0x100771c4
int sCamera::FrameRenderControllers = 0;             // 0x100771c8
static int nRenderControllers = 0;                   // 0x100771cc
sRayTracingParams sObject::rtp = { 0 };              // 0x100771d0


// FUNCTION: KERNEL 0x1000e480
sObject::sObject(sObject *p, sGeometry *geom, sRuntimeInstance **list)
    : sRefTarget(list), local(true), world(true)
{
    depth = p ? (unsigned short)p->depth + 1 : 0;
    visible = true;
    _unk_0xb0 = 0;
    _unk_0xb1 = 0;
    geometry = geom;
    if (geom)
        geom->refcount++;
    sibling = 0;
    child = 0;
    OBJ_SECTOR(this) = 0;
    if (p)
        p->AddChild(this);
    else
        parent = 0;
    OBJ_RCL(this) = 0;
    _unk_0xae = 0;
    _unk_0xa8 = 0;
    local.flag = true;
}

// FUNCTION: KERNEL 0x1000e540
sObject::sObject(sObject &o) : sRefTarget(o), world(true)
{
    depth = o.depth;
    visible = o.visible;
    _unk_0xb0 = 0;
    _unk_0xb1 = o._unk_0xb1;
    geometry = o.geometry ? (sGeometry *)o.geometry->Clone() : 0;
    if (geometry)
        geometry->refcount++;
    sibling = 0;
    child = 0;
    OBJ_SECTOR(this) = 0;
    local = o.local;
    if (o.parent)
        o.parent->AddChild(this);
    else
        parent = 0;
    OBJ_RCL(this) = 0;
    _unk_0xae = o._unk_0xae;
    _unk_0xa8 = 0;
    sController *c, *tmp = 0;
    for (c = controllers; c; c = (sController *)c->next) {
        if (c->IsKindOf(0x17))
            c->Assign(&local, &local.flag, 0);
        else if (c->IsKindOf(0x15))
            c->Assign(&visible, 0, 0);
        else if (c->IsKindOf(0x14))
            c->Assign(&FLD(char, 0xd8), &FLD(bool, 0xe0), 0);
        else if (c->IsKindOf(0x1a))
            c->Assign(&FLD(char, 0xb4), &FLD(bool, 0xe0), 0);
        else
            c->Assign(this, 0, 0);
    }
    for (c = OBJ_RCL(&o); c; c = (sController *)c->next) {
        sController *n = (sController *)c->Clone();
        if (n) {
            n->Link((sAutoList **)&tmp);
            n->Assign(this, 0, 0);
            n->refcount++;
        }
    }
    for (c = tmp; c; c = tmp) {
        c->Remove();
        c->Link((sAutoList **)&OBJ_RCL(this));
    }
}

// FUNCTION: KERNEL 0x1000e760
sObject::~sObject()
{
    sRefTarget::DeleteCtlList(&OBJ_RCL(this));
    sRefTarget::DeleteCtlList(&controllers);
    if (geometry)
        geometry->DeleteMe();
    while (child)
        RemoveChild(child, false, true);
}

// FUNCTION: KERNEL 0x1000e7e0
void sObject::Action(float dt)
{
    sController *c, *n;
    if (geometry)
        geometry->Action(dt);
    sRefTarget::Action(dt);
    for (c = OBJ_RCL(this); c; c = n) {
        n = (sController *)c->next;
        if (c->running)
            c->Action(dt);
    }
    if (!(_unk_0xb1 & 4))
        UpdateMatrix(0);
    sObject *o, *next;
    for (o = child; o; o = next) {
        next = o->sibling;
        o->Action(dt);
    }
    _unk_0xb0 = 0;
    world.flag = false;
    if (_unk_0xae & 8) {
        if (parent) {
            parent->RemoveChild(this, false, false);
            refcount++;
        }
        int del = _unk_0xae & 0x10;
        _unk_0xae &= ~0x18;
        if (del)
            DeleteMe();
    }
}

// FUNCTION: KERNEL 0x1000e900
bool sObject::Render(sCamera *cam, Transform3D *tr, bool b)
{
    int n = 0;
    bool ok = true;
    for (sController *c = OBJ_RCL(this); c && ok; c = (sController *)c->next, n++)
        if (c->running)
            ok = ((sRenderController *)c)->BeforeRender(cam, tr, b);
    nRenderControllers = n;
    return ok;
}

// FUNCTION: KERNEL 0x1000e950
void sObject::AfterRender(sCamera *cam, Transform3D *tr, bool b)
{
    int n = nRenderControllers;
    sCamera::FrameRenderControllers += n;
    for (sController *c = OBJ_RCL(this); c && n; c = (sController *)c->next, n--)
        if (c->running)
            ((sRenderController *)c)->AfterRender(cam, tr, b);
}

// FUNCTION: KERNEL 0x1000e9b0
void sObject::AddChild(sObject *o)
{
    o->sibling = child;
    child = o;
    o->refcount++;
    o->parent = this;
    ComposeTransform(o->world, o->local, world);
    o->world.flag = true;
}

// FUNCTION: KERNEL 0x1000e9e0
void sObject::RemoveChild(sObject *o, bool later, bool del)
{
    if (later) {
        o->_unk_0xae |= 8;
        if (del)
            o->_unk_0xae |= 0x10;
        return;
    }
    for (sObject **p = &child; *p; p = &(*p)->sibling)
        if (*p == o) {
            *p = o->sibling;
            o->sibling = 0;
            o->parent = 0;
            if (del)
                o->DeleteMe();
            else
                o->refcount--;
            return;
        }
}

// FUNCTION: KERNEL 0x1000ea60
void sObject::ComputeCurrentSector(sObject *w)
{
    if (OBJ_SECTOR(this) && w) {
        if (OBJ_SECTOR(this)->InSector(world.t))
            return;
        for (sVisSectorRec *v = (sVisSectorRec *)OBJ_SECTOR(this)->visibleSectors; v; v = v->next)
            if (v->sector && v->sector->InSector(world.t)) {
                OBJ_SECTOR(this) = v->sector;
                return;
            }
    }
    for (OBJ_SECTOR(this) = (sSector *)w->child; OBJ_SECTOR(this);
         OBJ_SECTOR(this) = (sSector *)OBJ_SECTOR(this)->sibling)
        if (OBJ_SECTOR(this)->IsKindOf(9) && OBJ_SECTOR(this)->InSector(world.t))
            return;
    OBJ_SECTOR(this) = 0;
}

// FUNCTION: KERNEL 0x1000eb20
void sObject::ChangeParent(sObject *np, bool keepWorld)
{
    if (parent == np)
        return;
    if (parent) {
        ComposeTransform(world, local, parent->world);
        parent->RemoveChild(this, false, false);
    }
    if (np) {
        if (keepWorld)
            RelativeTransform(local, world, np->world);
        np->AddChild(this);
    } else
        local = world;
    local.flag = true;
}
#pragma inline_depth(0)   // FITTED (function, K3): ChangeParent out of line; our inlined ComposeTransform reassociated its sums
// FUNCTION: KERNEL 0x1000eba0
void sObject::RecCloneSubHierarchy(sObject *src)
{
    int n = 0;
    for (sObject *c = src->child; c; c = c->sibling, n++)
        ((sObject *)c->Clone())->RecCloneSubHierarchy(c);
    for (; n; n--)
        src->child->ChangeParent(this, false);
}
#pragma inline_depth(8)   // the default depth again
// FUNCTION: KERNEL 0x1000eca0
int sObject::RayIntersect(char flags)
{
    int r = -1, rs = -1;
    if (visible && geometry && (!rtp.filter || rtp.filter(this))) {
        float o[3], d[3];
        o[0] = rtp.org[0] - world.t[0];
        o[1] = rtp.org[1] - world.t[1];
        o[2] = rtp.org[2] - world.t[2];
        VectorInverseRotate(o, world.m, o);
        VectorInverseRotate(d, world.m, rtp.dir);
        r = geometry->RayIntersect(o, d, rtp.tmin, &rtp.tmax, (bool)(((unsigned int)(unsigned char)flags >> 2) & 1));
        if (r >= 0) {
            rtp.hit = this;
            if (flags & 4)
                return r;
        }
    }
    if ((flags & 2) && sibling && (rs = sibling->RayIntersect(flags)) >= 0 && (flags & 4))
        return rs;
    if ((flags & 1) && child) {
        int rc = child->RayIntersect(flags | 2);
        if (rc >= 0)
            return rc;
    }
    return rs >= 0 ? rs : r;
}

// FUNCTION: KERNEL 0x1000edd0
void sObject::UpdateMatrix(int flags)
{
    if (parent && (parent->world.flag || local.flag)) {
        ComposeTransform(world, local, parent->world);
        world.flag = true;
    } else if (!parent && local.flag) {
        world = local;
        world.flag = true;
    }
    local.flag = false;
    if (flags & 1) {
        if (child)
            child->UpdateMatrix(3);
        world.flag = false;
    }
    if (flags & 2)
        for (sObject *o = sibling; o; o = o->sibling)
            o->UpdateMatrix(flags & ~2);
}

// FUNCTION: KERNEL 0x1000ee70
sAutoList *sObject::SweepSubObjects(sVirtual *finder, unsigned int flags)
{
    sAutoList *r = sRefTarget::SweepSubObjects(finder, flags);
    if (r)
        return r;
    for (sController *c = OBJ_RCL(this); c; c = (sController *)c->next)
        if ((r = (sAutoList *)finder->Message(flags, (unsigned int)c, 0)) != 0)
            return r;
    return 0;
}

// FUNCTION: KERNEL 0x1000eeb0
sObject *sObject::HierarchySweep(sVirtual *finder, unsigned int flags, int mode)
{
    sObject *r = (sObject *)finder->Message(flags, (unsigned int)this, 0);
    if (r)
        return r;
    if ((mode & 1) && child && (r = child->HierarchySweep(finder, flags, 3)) != 0)
        return r;
    if (mode & 2)
        for (sObject *o = sibling; o; o = o->sibling)
            if ((r = o->HierarchySweep(finder, flags, mode & ~2)) != 0)
                return r;
    return r;
}

// FUNCTION: KERNEL 0x1000ef20
sRuntimeInstance *sObject::HFindByID(unsigned int id0, unsigned int id1, unsigned char mode, int depth)
{
    sStdIDFinder f(id0, id1, mode);
    return HierarchySweep(&f, 0, depth);
}

// ===========================================================================
// Sectors
// ===========================================================================

// FUNCTION: KERNEL 0x1000ef60
// noinline: the original calls it out of line everywhere (??_E sSector, ~sSectorAlignedBox).
// FITTED: noinline keeps the original's out-of-line calls
__declspec(noinline) sSector::~sSector()
{
    while (visibleSectors) {
        sVisSectorRec *n = ((sVisSectorRec *)visibleSectors)->next;
        delete[] (sVisSectorRec *)visibleSectors;
        visibleSectors = n;
    }
}

// FUNCTION: KERNEL 0x1000eff0
void __cdecl AddVisibleSector(sBind *b)     // global linkage (/ORDER cannot place statics)
{
    sRuntimeInstance *o = (sRuntimeInstance *)b->target;
    if (o && o->IsKindOf(9))
        new(__FILE__, __LINE__) sVisSectorRec((sSector *)b->target, (sVisSectorRec **)&((sSector *)b->user)->visibleSectors);
}

// FUNCTION: KERNEL 0x1000f050
void sSector::AddVisibleSectorID(unsigned int *id, bool solve)
{
    Bind(id, 0, (sRuntimeInstance **)&sObject::globallist, solve, AddVisibleSector, (int)this);
}

// The sSector ctor is a header inline (Kernel.h DLL view; first object 0x10002640).

// FUNCTION: KERNEL 0x1000f070
sSectorAlignedBox::sSectorAlignedBox(sObject *p, sGeometry *geom, sRuntimeInstance **list)
    : sSector(p, geom, list)
{
    box[0][0] = box[0][1] = box[0][2] = 0;
    box[1][0] = box[1][1] = box[1][2] = 0;
}

// FUNCTION: KERNEL 0x1000f0d0
bool sSectorAlignedBox::InSector(float (&pos)[3])
{
    float l[3];
    VectorInverseTransform(l, world, pos);
    return l[0] >= box[0][0] && l[0] <= box[1][0] && l[1] >= box[0][1] && l[1] <= box[1][1] && l[2] >= box[0][2] && l[2] <= box[1][2];
}

// ===========================================================================
// sMaterial
// ===========================================================================

#define MAT_COLOR2      FLD(unsigned int, 0x40)

// FUNCTION: KERNEL 0x1000f1c0
sMaterial::sMaterial(unsigned int c, unsigned int p2, float f3, float f4, float f5, unsigned int flags,
                     sTexture *t, sRuntimeInstance **list)
    : sRefTarget(list)
{
    MAT_COLOR2 = c;
    color = c;
    ColorToQuat(c, colorQ, true);
    FLD(unsigned int, 0x3c) = p2;
    FLD(float, 0x44) = f3;
    FLD(float, 0x48) = f4;
    FLD(float, 0x4c) = f5;
    textures[0] = t;
    if (t)
        t->refcount++;
    _unk_0xa4 = (c & 0xff) < 0xff || (flags & 1);
    _unk_0xa5 = (flags >> 1) & 1;
    _unk_0xa7 = (flags >> 6) & 1;
    memset(&textures[1], 0, 12);
    _unk_0xa6 = 0;
    memset(&FLD(char, 0x80), 0, 16);
    FLD(unsigned int, 0x60) = 0x284c00;
    FLD(unsigned int, 0x64) = 0x4c05;
    for (int j = 1; j < 4; j++) {
        (&FLD(unsigned int, 0x60))[j * 2] = 0x284c01;
        (&FLD(unsigned int, 0x64))[j * 2] = 0x4c05;
    }
    memset(&FLD(char, 0x90), 0, 16);
    _unk_0xa0 = 0;
}

// FUNCTION: KERNEL 0x1000f300
sMaterial::sMaterial(sMaterial &o) : sRefTarget(o)
{
    memcpy(&color, &o.color, 0x80);
    for (int i = 0; i < 4; i++)
        if (textures[i])
            textures[i]->refcount++;
    if (_unk_0xa0)
        _unk_0xa0->refcount++;
    for (sController *c = controllers; c; c = (sController *)c->next)
        c->Assign(this, 0, 0);
}

// FUNCTION: KERNEL 0x1000f380
sMaterial::~sMaterial()
{
    sRefTarget::DeleteCtlList(&controllers);
    for (int i = 0; i < 4; i++)
        if (textures[i])
            textures[i]->DeleteMe();
    if (_unk_0xa0)
        _unk_0xa0->DeleteMe();
    if (ActiveMaterial == this)
        ActivateMaterial(0, false);
}

// A colour channel 0..1 to a byte, rounded (float + 2^23 trick).
static inline unsigned char ColorByte(float v)
{
    float f = v * 255.0f + 8388608.0f;
    return *(unsigned char *)&f;
}

// FUNCTION: KERNEL 0x1000f3e0
void sMaterial::SetColor(Quat *c)
{
    colorQ = *c;
    color = 0;
    for (int i = 0; i < 4; i++)
        color = (color << 8) + ColorByte((&colorQ.x)[i]);   // i == 3: alpha (+0x38)
    _unk_0xa4 = (color & 0xff) < 0xff || (textures[0] && (textures[0]->_unk_0x38 & 1));
}

// FUNCTION: KERNEL 0x1000f4c0
void sMaterial::Update()
{
    _unk_0xa4 = (color & 0xff) < 0xff || (textures[0] && (textures[0]->_unk_0x38 & 1));
    if (ActiveMaterial == this)
        ActivateMaterial(0, false);
}

// FUNCTION: KERNEL 0x1000f500
void sMaterial::SetTexEnvFunction(int i, RGBAFunc f, RGBASource s0, RGBASource s1, RGBASource s2, RGBAOp o0,
                                  RGBAOp o1, RGBAOp o2, RGBAScale sc, RGBAFunc af, RGBASource as0,
                                  RGBASource as1, RGBASource as2, RGBAOp ao0, RGBAOp ao1, RGBAScale asc)
{
    (&FLD(unsigned int, 0x60))[i * 2] =
        ((((((((sc << 2 | o2) << 2 | o1) << 2 | o0) << 4 | s2) << 4 | s1) << 4 | s0) << 6) | f);
    (&FLD(unsigned int, 0x64))[i * 2] =
        ((((((asc << 4 | ao1) << 2 | ao0) << 4 | as2) << 4 | as1) << 4 | as0) << 6) | af;
}

// ===========================================================================
// Vertex programs / pixel shaders
// ===========================================================================

// FUNCTION: KERNEL 0x1000f590
sVertexProgram::sVertexProgram(char *n, unsigned char *c, unsigned int size, bool own)
    : sRefTarget((sRuntimeInstance **)&VertexProgramsList)
{
    name = new(__FILE__, __LINE__) char[strlen(n) + 1];
    strcpy(name, n);
    code = c;
    shader = 0;
    errorText = 0;
    loaded = false;
    codeSize = size;
    _unk_0x38 = own;
}

// FUNCTION: KERNEL 0x1000f630
sVertexProgram::~sVertexProgram()
{
    Unload();
    if (_unk_0x38 && code)
        EngFree(code);
}

// FUNCTION: KERNEL 0x1000f660
sPixelShader::sPixelShader(char *n, unsigned char *c, unsigned int size, bool own)
    : sRefTarget((sRuntimeInstance **)&PixelShadersList)
{
    name = new(__FILE__, __LINE__) char[strlen(n) + 1];
    strcpy(name, n);
    code = c;
    shader = 0;
    errorText = 0;
    _unk_0x39 = false;
    codeSize = size;
    _unk_0x38 = own;
}

// FUNCTION: KERNEL 0x1000f700
sPixelShader::~sPixelShader()
{
    Unload();
    if (_unk_0x38 && code)
        EngFree(code);
}

// ===========================================================================
// sCamera (scene members)
// ===========================================================================

// FUNCTION: KERNEL 0x1000f730
sCamera::sCamera(sObject *p, sGeometry *geom, float a, float b, float c, float d, float e, float f, float g,
                 float h)
    : sObject(p, geom, (sRuntimeInstance **)&camlist)
{
    SetParameters(a, b, c, d, e, f, g, h, 0, 0);
    worldObject = 0;
    FLD(int, 0x15c) = 0;
    FrameFaces = 0;
    FrameVertices = 0;
    FrameObjects = 0;
    FrameRenderControllers = 0;
    FLD(int, 0x1d0) = 0;
    FLD(int, 0xd8) = 0;
    FLD(int, 0xdc) = 0;
    FLD(int, 0x1d4) = 0;
    FLD(float, 0x1d8) = 1.0f;
}

// FITTED (layout): these lines stand where the decomp had a static FastFtoi copy (now one
// header inline in KernelImpl.h); they keep the file's later __LINE__ values.
//
//
//
//

// Math's VectorialProduct, inlined here by LTCG (only here: kernel.md).  FITTED: if-form copy
static inline void CrossProduct(float (&r)[3], float (&a)[3], float (&b)[3])
{
    float tmp[3], *p = r;
    if (&r == &a || &r == &b)
        p = tmp;
    p[0] = b[1] * a[2] - b[2] * a[1];
    p[1] = b[2] * a[0] - a[2] * b[0];
    p[2] = a[1] * b[0] - b[1] * a[0];
    if (p != r) {
        r[0] = p[0];
        r[1] = p[1];
        r[2] = p[2];
    }
}

// d = a - b (the frustum edges below)
static inline void VectorSub(float (&d)[3], float (&a)[3], float (&b)[3])
{
    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];
}

// The plane normals below use Math's Normalize; LTCG inlines it into SetParameters only (the
// other callers keep the call).  The decomp had a static copy of it here; that extra IL cost
// the whole-link inline budget (kernel.md, "Session 2026-11-05 (LTCG inline budget)").
// FITTED (layout): this comment block stands in the copy's lines so that the later
// __LINE__ values stay.
//
//
//
//

// Viewport (fractions of the screen), depth range, projection scale and centre offset; the
// frustum planes (+0x170: 4 sides, +0x1B0 near, +0x1C0 far) follow from them.
// FUNCTION: KERNEL 0x1000f7d0
void sCamera::SetParameters(float l, float t, float r, float b, float zfar, float znear, float sx, float sy,
                            float ox, float oy)
{
    int w = ScreenWidth, h = ScreenHeight;
    if (!w)
        w = 1;
    float fw = (float)w;
    FLD(float, 0xb4) = l;
    FLD(float, 0xbc) = r;
    zFar = zfar;
    _unk_0xd8 = ox;
    _unk_0xdc = oy;
    zNear = znear;
    FLD(float, 0xb8) = t;
    _unk_0xe4 = sx;
    FLD(float, 0xc0) = b;
    viewportLeft = FastFtoi(l * fw);
    float fh = (float)h;
    viewportTop = FastFtoi(t * fh);
    viewportRight = FastFtoi(fw * r);
    viewportBottom = FastFtoi(b * fh);
    float asp = ((b - t) * fh * sx) / ((r - l) * fw * sy);
    FLD(float, 0xe8) = asp;
    FLD(float, 0xec) = sy;
    FLD(float, 0xf0) = 1.0f / sx;
    FLD(float, 0xf4) = 1.0f / asp;
    float q = (zfar - znear * 0.0f) / (zfar - znear);
    FLD(float, 0xf8) = q;
    FLD(float, 0xfc) = (1.0f - q) * zfar;
    Quat pl[2] = { { 0, 0, -1, znear }, { 0, 0, 1, -zfar } };
    FLD(float, 0x100) = 1.0f / (float)(viewportRight - viewportLeft);
    FLD(float, 0x104) = 1.0f / (float)(viewportBottom - viewportTop);
    float x = -(sx * ox), y = -(asp * oy);
    float c[5][3] = { { 0, 0, 0 }, { x + sx, asp + y, 1 }, { x - sx, asp + y, 1 }, { x - sx, y - asp, 1 }, { x + sx, y - asp, 1 } };
    *(Quat *)&FLD(float, 0x1b0) = pl[0];
    *(Quat *)&FLD(float, 0x1c0) = pl[1];
    for (int i = 0; i < 4; i++) {
        float *p = &FLD(float, 0x170 + i * 16);
        float a[3], e[3];
        VectorSub(a, c[0], c[i + 1]);
        VectorSub(e, c[0], c[((i + 1) & 3) + 1]);
        CrossProduct(*(float (*)[3])p, a, e);
        Normalize(*(float (*)[3])p, *(float (*)[3])p);
        p[3] = (p[0] + p[1] + p[2]) * 0.0f;
    }
    FLD(float, 0x160) = 1.0f;
    FLD(float, 0x164) = 1.0f;
    FLD(float, 0x168) = 1.0f;
    FLD(float, 0x16c) = 1.0f;
}
sMaterial sCamera::font(0xffffffff, 0, 0, 0, 0, 0x40, 0, 0);   // 0x100777e8, constructed by this object's $E (0x10047980)
// Text in the built-in 5x9 font (texture "Font", 256x32, built on first use from FontBits:
// 180 rows of 32 pixels).  z: depth; color: RGBA; width > 0: wrap after that many pixels.
// FUNCTION: KERNEL 0x10010020
void sCamera::WriteText(int x, int y, int z, char *text, unsigned int color, int width)
{
    int x0 = x;
    if (!font.textures[0]) {
        unsigned int pix[0x2000];
        memset(pix, 0, sizeof(pix));
        for (unsigned int i = 0; i < 180; i++) {
            unsigned int bits = FontBits[i];
            for (int j = 0; j < 32; j++, bits += bits)
                pix[0x100 + (((int)i / 10 & 7) + ((int)i % 10 + (int)i / 80 * 10) * 8) * 32 + j] =
                    (bits & 0x80000000) ? 0xffffffff : 0;
        }
        sTexture *t = Tex.GetTexture("Font");
        if (!t)
            t = new(__FILE__, __LINE__) sTexture("Font", (char *)pix, (MatFlag)0x60, (TexFormat)7, 0x100, 0x20,
                                                 (DataFormat)0, (TexType)0, 1, (sRuntimeInstance **)&sTexture::globallist, true);
        font.textures[0] = t;
        t->refcount++;
    }
    y += 9;
    float r = (float)(color >> 24) * (1.0f / 255);
    float g = (float)(color >> 16 & 0xff) * (1.0f / 255);
    float b = (float)(color >> 8 & 0xff) * (1.0f / 255);
    float a = (float)(color & 0xff) * (1.0f / 255);
    if (a != font.colorQ.w) {
        font.colorQ.w = a;
        font.color ^= (font.color ^ color) & 0xff;
        font._unk_0xa4 = (font.color & 0xff) < 0xff || (font.textures[0] && (font.textures[0]->_unk_0x38 & 1));
        if (ActiveMaterial == &font)
            ActivateMaterial(0, false);
    }
    FLD(sMaterial *, 0x1d0) = &font;
    cPendingFlush = -4;
    bNoFlush = 0;
    nActiveStages = 0;
    for (int i = 0; i < sTextureManager::NumTMU; i++)
        if (font.textures[i])
            nActiveStages = (signed char)(i + 1);
    for (; *text; text++) {
        int c = *text;
        if (c == '\n') {
            y -= 12;
            x = x0;
        } else if (c == ' ')
            x += 5;
        else {
            if (c < 0x20 || c > 0x7f)
                c = 0x5f;
            c -= 0x21;
            float v = 0.03125f;
            if (c > 0x2b)
                v = 0.34375f;
            if (c > 0x54)
                v += 0.3125f;
            int u = FontX[c], w = FontX[c + 1] - u;
            if (w < 0)
                w += 0x100 - (c == 0x54) * 2 - FontX[c + 1];
            DrawBitmap((float)x, (float)y, -1.0f, -1.0f, (float)z, r, g, b, a, u * (1.0f / 256), v,
                       w * (1.0f / 256), 0.3125f);
            x += isdigit(*text) ? 7 : w + 1;
            if (width > 0 && x > width + x0) {
                y -= 12;
                x = x0;
            }
        }
    }
    if (cPendingFlush > 0 && !bNoFlush)
        FlushPrimitives();
    font.textures[0]->_unk_0x51 = true;
    cPendingFlush = 0;
}

// FUNCTION: KERNEL 0x1000fc60
void sCamera::ViewportTo3D(float (&out)[3], float (&in)[3])
{
    out[0] = ((in[0] + in[0]) * FLD(float, 0x100) - 1.0f) * _unk_0xe4 * in[2];
    out[1] = ((in[1] + in[1]) * FLD(float, 0x104) - 1.0f) * FLD(float, 0xe8) * in[2];
    out[2] = in[2];
}

// FUNCTION: KERNEL 0x1000fcb0
void sCamera::UpdateLights()
{
    if (CAM_LIGHTSTATE(this) == dLightState)
        return;
    CAM_LIGHTSTATE(this) = dLightState;
    while (CAM_NLIGHTS(this)) {
        sLight *l = CAM_LIGHTS(this)[--CAM_NLIGHTS(this)];
        if (l) {
            int i = l->slot;
            if (i != -1 && LightSlots[i].light == l && LightSlots[i].enabled) {
                if (LightSlots[i].index < 8)
                    D3DDEV_CALL(0xd4, LightSlots[i].index, 0);
                else
                    D3DDEV_CALL(0xe4, 0x8b, 0);
                LightSlots[i].enabled = false;
            }
        }
        CAM_LIGHTS(this)[CAM_NLIGHTS(this)]->DeleteMe();
    }
    if (worldObject) {
        if (worldObject->IsKindOf(9)) {
            for (sVisSectorRec *v = (sVisSectorRec *)((sSector *)worldObject)->visibleSectors; v; v = v->next)
                v->sector->HierarchySweep(this, 1000, 1);
        } else
            worldObject->HierarchySweep(this, 1000, 1);
    }
}

// FUNCTION: KERNEL 0x1000fdd0
void sCamera::SetWorld(sObject *w)
{
    if (w != worldObject) {
        if (!w)
            OBJ_SECTOR(this) = 0;
        worldObject = w;
        CAM_LIGHTSTATE(this) = dLightState - 1;
    }
    UpdateLights();
}

// FUNCTION: KERNEL 0x1000fe00
void sCamera::ComputeCurrentSector(sObject *w)
{
    sObject::ComputeCurrentSector(w);
    SetWorld(OBJ_SECTOR(this) ? OBJ_SECTOR(this) : w);
}

// Mouse picking: casts a ray from the camera through viewport pixel (x, y) into the world and
// returns the first object hit (sObject::rtp holds the ray and the result): the face index, the
// hit point relative to the camera (`pos`) and in the world (`hit`).
// FUNCTION: KERNEL 0x1000fe30
sObject *sCamera::Pick(int x, int y, int *face, float (*pos)[3], float (*hit)[3], bool (__cdecl *filter)(sObject *))
{
    sObject::rtp.hit = 0;
    if (worldObject && x >= viewportLeft && x <= viewportRight && y >= viewportTop && y <= viewportBottom) {
        float d[3];
        d[0] = ((2 * x - viewportRight - viewportLeft) * FLD(float, 0x100) - _unk_0xd8) * _unk_0xe4;
        d[1] = ((2 * y - viewportBottom - viewportTop) * FLD(float, 0x104) - _unk_0xdc) * FLD(float, 0xe8);
        d[2] = 1.0f;
        float len = Normalize(d, d);
        VectorRotate(sObject::rtp.dir, world.m, d);
        *(sVec3 *)sObject::rtp.org = *(sVec3 *)world.t;
        sObject::rtp.tmax = 1e8f;
        sObject::rtp.filter = filter;
        sObject::rtp.tmin = len * zNear;
        int f = worldObject->RayIntersect(1);
        if (face)
            *face = f;
        if (pos) {
            (*pos)[0] = sObject::rtp.tmax * d[0];
            (*pos)[1] = d[1] * sObject::rtp.tmax;
            (*pos)[2] = sObject::rtp.tmax * d[2];
        }
        if (hit) {
            (*hit)[0] = sObject::rtp.dir[0] * sObject::rtp.tmax;
            (*hit)[1] = sObject::rtp.dir[1] * sObject::rtp.tmax;
            (*hit)[2] = sObject::rtp.dir[2] * sObject::rtp.tmax;
            (*hit)[0] = (*hit)[0] + world.t[0];
            (*hit)[1] = world.t[1] + (*hit)[1];
            (*hit)[2] = world.t[2] + (*hit)[2];
        }
    }
    return sObject::rtp.hit;
}

// FUNCTION: KERNEL 0x10010440
void sCamera::MoveTo2D(float x, float y, Quat *c)
{
    MoveTo2D(x, y, c ? QuatToColor(*c) : 0u);
}

// FUNCTION: KERNEL 0x10010490
void sCamera::LineTo2D(float x, float y, Quat *c)
{
    LineTo2D(x, y, c ? QuatToColor(*c) : 0u);
}

// FUNCTION: KERNEL 0x100104e0
void sCamera::MoveTo3D(float (&p)[3], Quat *c)
{
    MoveTo3D(p, c ? QuatToColor(*c) : 0u);
}

// FUNCTION: KERNEL 0x10010520
void sCamera::LineTo3D(float (&p)[3], Quat *c)
{
    LineTo3D(p, c ? QuatToColor(*c) : 0u);
}

// FUNCTION: KERNEL 0x10010560
int sCamera::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg == 1000 && CAM_NLIGHTS(this) < 20) {
        sObject *o = (sObject *)p1;
        if (o->IsKindOf(0xb) && !(o->_unk_0xae & 1)) {
            CAM_LIGHTS(this)[CAM_NLIGHTS(this)] = (sLight *)o;
            o->refcount++;
            CAM_NLIGHTS(this)++;
        }
        return 0;
    }
    return 0;
}

// FUNCTION: KERNEL 0x100105b0
void sCamera::Projection(float *in, float *out, float &w)
{
    float r = in[2] > 0 ? 1.0f / in[2] : 1.0f;
    w = r;
    out[0] = r * in[0];
    out[1] = in[1] * w;
}

// Draws the camera's world: for a sectored world (kind 9) only the sectors visible from the
// camera, otherwise the whole tree; transparent faces and sprites are not drawn on the way but
// queued by depth (SortObject) and drawn last, back to front, without depth writes.
// FUNCTION: KERNEL 0x100105f0
void sCamera::Render()
{
    if (!worldObject)
        return;
    poolpos = 0;
    blocks = 0;
    left_block = 0;
    if (bZWriteEnabled != 1) {
        bZWriteEnabled = 1;
        D3DDEV_CALL(0xe4, 0xe, 1);
    }
    if (worldObject->IsKindOf(9)) {
        for (sVisSectorRec *v = (sVisSectorRec *)((sSector *)worldObject)->visibleSectors; v; v = v->next)
            LowRender(v->sector, 1);
    } else
        LowRender(worldObject, 3);
    RenderTransparentFaces(-1e8f);
}

// FUNCTION: KERNEL 0x100106b0
void sCamera::RenderTransparentFaces(float zmin)
{
    if (!blocks || CAM_BP[left_block][1] < zmin)
        return;
    if (nCullMode != 1) {
        nCullMode = 1;
        D3DDEV_CALL(0xe4, 0x16, 1);
    }
    sortmode = true;
    for (; left_block < blocks && !(CAM_BP[left_block][1] < zmin); left_block++) {
        float *b = CAM_BP[left_block];
        if (*(sObject **)b)
            LowRender(*(sObject **)b, 0);
        else {
            if (bZWriteEnabled != 0) {
                bZWriteEnabled = 0;
                D3DDEV_CALL(0xe4, 0xe, 0);
            }
            BeginDrawPrimitive(((sMaterial **)CAM_BP[left_block])[2], 4, false);
            b = CAM_BP[left_block];
            DrawBitmap(b[3], b[4], b[5], b[6], b[1], b[7], b[8], b[9], b[10], b[11], b[12], b[13], b[14]);
            if (cPendingFlush > 0 && !bNoFlush)
                FlushPrimitives();
            cPendingFlush = 0;
        }
    }
    if (bZWriteEnabled != 1) {
        bZWriteEnabled = 1;
        D3DDEV_CALL(0xe4, 0xe, 1);
    }
    sortmode = false;
    if (left_block >= blocks) {
        poolpos = 0;
        blocks = 0;
        left_block = 0;
    }
}

// Inserts a transparent object (or, with obj 0, a 2D bitmap with its 12 parameters) into the
// depth-sorted queue: at most 1000 entries and a 10000-float pool per frame; binary search by z.
// FUNCTION: KERNEL 0x10010860
void sCamera::SortObject(sObject *obj, float z, void *mat, float a, float b, float c, float d, float e, float f,
                         float g, float h, float i, float j, float k, float l)
{
    if (blocks >= 1000 || poolpos + (obj == 0) * 12 + 3 > 10000)
        return;
    float *p = &CAM_POOL[poolpos];
    int lo = left_block, hi = blocks;   // read before the stores: left_block is loaded up front
    *(sObject **)p = obj;
    p[1] = z;
    ((void **)p)[2] = mat;
    if (!obj) {
        p[3] = a; p[4] = b; p[5] = c; p[6] = d; p[7] = e; p[8] = f;
        p[9] = g; p[10] = h; p[11] = i; p[12] = j; p[13] = k; p[14] = l;
        poolpos += 12;
    }
    poolpos += 3;
    while (hi != lo) {
        int mid = (hi + lo) >> 1;
        if (CAM_BP[mid][1] >= z)
            lo = mid + (mid == lo);
        else
            hi = mid;
    }
    shiftright((unsigned int *)&CAM_BP[lo], blocks++ - lo);
    CAM_BP[lo] = p;
}

// ===========================================================================
// sPointSpriteGeometry
// ===========================================================================

// FUNCTION: KERNEL 0x10010980
sPointSpriteGeometry::sPointSpriteGeometry(sRuntimeInstance **list) : sGeometry(list)
{
    minSize = 1.0f;
    sizeScale = 1.0f;
    _unk_0xac[0] = _unk_0xac[1] = _unk_0xac[2] = _unk_0xac[3] = 0;
    maxSize = 64.0f;
}

// FUNCTION: KERNEL 0x100109d0
sPointSpriteGeometry::sPointSpriteGeometry(sPointSpriteGeometry &o) : sGeometry(o)
{
    minSize = o.minSize;
    sizeScale = o.sizeScale;
    maxSize = o.maxSize;
    _unk_0xac[1] = o._unk_0xac[1];
    _unk_0xac[2] = o._unk_0xac[2];
    _unk_0xac[3] = o._unk_0xac[3];
    _unk_0xac[0] = o._unk_0xac[0];
}

// FUNCTION: KERNEL 0x10010a40
sPointSpriteGeometry::~sPointSpriteGeometry()
{
    if (!source)
        EngFree(*(void **)&_unk_0xac[0]);
}

// ---------------------------------------------------------------------------
// Object.cpp - scene objects of Kernel.dll (original file name: __FILE__ ".\Object.cpp", used by
// the EngAlloc call of sGeometry::RayIntersect at line 214).
//
// The LTCG object spans 0x1000c5b0-0x10010a70: EngAlloc (= operator new / new[], folded by
// ICF), a vector helper, the scalar/vector deleting dtors of sMaterial, sGeometry, sObject and
// sPointSpriteGeometry (their vftables are emitted only here, see re/docs/ltcg.md), GlobalFind,
// then sGeometry, sObject, sSector, sMaterial, sVertexProgram/sPixelShader ctors, the sCamera
// scene members and the sPointSpriteGeometry ctors.
// __LINE__ matters only where a call to EngAlloc survived LTCG inlining (RayIntersect: 214).
// (Kernel.h restores the inline depth explicitly after its operator delete block, so no
// local inline_depth pragma is needed; these lines keep __LINE__ of the EngAlloc calls below,
// e.g. RayIntersect's line 214.)
//
// The header inline VectorMulAdd (KernelImpl_Object.h), out of line for sGeometry::RayIntersect:
// FUNCTION: KERNEL 0x1000c5e0
//
// Deleting destructors (emitted at the start of the object, bound by name):
// FUNCTION: KERNEL 0x1000c610 sMaterial::`vector deleting destructor'
// FUNCTION: KERNEL 0x1000c680 sGeometry::`vector deleting destructor'
// FUNCTION: KERNEL 0x1000c6f0 sObject::`vector deleting destructor'
// FUNCTION: KERNEL 0x1000c760 sPointSpriteGeometry::`vector deleting destructor'
