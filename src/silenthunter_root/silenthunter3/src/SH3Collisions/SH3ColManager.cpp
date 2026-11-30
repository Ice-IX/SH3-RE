// SH3ColManager.cpp - the "SH3ColManager" controller (SH3Collisions.act, 0x1000a250-0x1000e0cf; the
// image has no __FILE__ strings, so the file name is a reconstruction; the class name is attested
// by its runtime class).  The collision manager of the scene: the ray, terrain, zone and object
// collisions of the collisionable objects (ColisionableObject.cpp), the registry of the hit
// listeners (Message MSG_GET_COLMGR) and the "SH3CollisionEffects" sub-object.
#include <math.h>
#include <float.h>
#include "../Kernel/Kernel.h"
#include "../property/property.h"
#include "../Utils/Utils.h"
#include "ColisionableObject.h"
#include "SH3ZonesCtrl.h"
#include "../Stability/Stability.h"
#define COLMANAGER_CLASSID  0x36261551
#define MSG_GET_COLMGR      0x095BC8D4      // FITTED name (ShipDamageState.cpp)
#define MSG_GET_EXPLOSIVE   0x24AF823C      // Explossive.cpp
#define EXPLOSSIVE_CLASSID  0x3689B344      // Explossive.cpp
#define AMMOINFO_CLASSID    0x368B14FE      // AmmoDamageInfo.h

// The fields of sh3.exe's scene object (SH3ColManager's owner) used here.   // FITTED names
#define SCENE_COMMANDS(o)   (*(sObject **)((char *)(o) + 0x7F8))
#define SCENE_TERRAIN(o)    (*(CTerrain **)((char *)(o) + 0x79C))
#define SCENE_VIEW(o)       (*(char **)((char *)(o) + 0xC4))
#define VIEW_ORIGIN(v)      ((float *)(*(char **)((v) + 0x2240) + 0x5C))

// sObject::rtp (Kernel's ray; the type is not exported).
struct KERNEL_API sRayTracingParams
{
    bool (__cdecl *filter)(sObject *);     // +0x00
    float   org[3];                        // +0x04
    float   dir[3];                        // +0x10
    float   tmin;                          // +0x1C
    float   tmax;                          // +0x20
    sObject *hit;                          // +0x24
};

// The terrain height field (sh3.exe).   // FITTED names
struct CTerrainHeights
{
    virtual void v0() = 0;
    virtual void v1() = 0;
    virtual void GetHeights(double x, double z, float *h00, float *h10, float *h11, float *h01) = 0;
};
struct CTerrain
{
    int              _pad[2];
    CTerrainHeights *m_pHeights;    // +0x08
};

// StaticObject.cpp's controller, the slots used here.   // FITTED view
struct CStaticCollider : public sRenderController
{
    virtual sObject *Collide(float *sphere, float *point) = 0;  // 16
    virtual sObject *Collide2(sRayTracingParams *ray) = 0;      // 17
};

float SweptSphere(float *s1, float *p1, float *s2, float *p2, float *tr);   // DamageMessages.cpp (0x100157b0)
void ScaleVector(float *r, float *v, float s);                              // ColisionableObject.cpp (0x10001700)

extern char g_szSH3CollisionsCommands[];        // SH3CollisionsCommands.cpp
extern sAutoList *g_StaticObjects;              // StaticObject.cpp (0x100206dc)

// One instance lives on the game's scene root (sh3.exe creates it): each tick it runs the
// grounding and ship-ship collision pass over all ColisionableObjects, and it offers the queries
// the weapons code uses (RayCollide for shells/torpedoes, TerrainCollide, Explode).
class SH3ColManager : public sController
{
public:
    CHitListeners    *m_pListeners;     // +0x40
    sObject          *m_pOwner;         // +0x44

    SH3ColManager(sRuntimeInstance **list, sObject *owner);
    SH3ColManager(SH3ColManager &other) : sController(other) { m_pListeners = 0; }
    __forceinline virtual ~SH3ColManager() { delete m_pListeners; }     // FITTED: __forceinline
    virtual unsigned int GetClassID() { return COLMANAGER_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new SH3ColManager(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual SRayHit *RayCollide(float *from, float *to, float radius, void *source);      // 14
    virtual STerrainHit *TerrainCollide(float *p, float radius, sRayTracingParams *ray); // 15
    virtual void Explode(float *p, float radius, sRuntimeInstance *ammo, SRayHit *hit);  // 16
    virtual sAutoList *GetStaticObjects();      // 17
};

char g_szSH3ColManager[] = "SH3ColManager";     // .data 0x1002010c (FITTED name, as g_szSH3CollisionsCommands)
int g_nNextAxis[5] = { 0, 1, 2, 0, 1 };         // .data 0x1002011c: (i + 1) % 3 and (i + 2) % 3 by lookup (FITTED name)
int g_nBoxTriangles[2][3] = { { 0, 3, 1 }, { 1, 3, 2 } };  // .data 0x10020130: a box face as two triangles (FITTED name)

static float s_fHeights[4];                     // .bss 0x10020550   (FITTED names)
static STerrainHit s_TerrainHit;                // .bss 0x10020560
static float s_Quad[4][3];                      // .bss 0x100205a0
static SRayHit s_RayHit;                        // .bss 0x100205d0

class SH3ColManagerClass : public sRuntimeClass
{
public:
    SH3ColManagerClass() : sRuntimeClass(g_szSH3ColManager, 0, (RuntimeCategory)1000) {}
    virtual unsigned int GetClassID() { return COLMANAGER_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new SH3ColManager(list, (sObject *)id0);
    }
};

SH3ColManagerClass g_SH3ColManagerClass;

// r = tr * v with the grouping of the row sums that the original's inline copy at each site has (P7, read from the
// original's code site by site: cl sorts a `+` chain's operands by temp numbers that depend on the context, so the
// copies of one inline group differently; only parentheses fix the grouping).  The header's TransformPointInline
// has the out-of-line TransformPoint's grouping (0x100016a0).  All rows before the stores (alias-safe).
#define COL_XFORM(name, x0, x1, x2, y0, y1, y2, z0, z1, z2)                                         \
    static inline void name(float *r, float *tr, float *v)                                       \
    {                                                                                             \
        float x = (tr[x0] * v[x0] + tr[x1] * v[x1]) + tr[x2] * v[x2] + tr[9];                     \
        float y = (tr[y0] * v[y0 - 3] + tr[y1] * v[y1 - 3]) + tr[y2] * v[y2 - 3] + tr[10];        \
        float z = (tr[z0] * v[z0 - 6] + tr[z1] * v[z1 - 6]) + tr[z2] * v[z2 - 6] + tr[11];        \
        r[0] = x;                                                                                 \
        r[1] = y;                                                                                 \
        r[2] = z;                                                                                 \
    }
// CollidePair's copies store z first, as the header's TransformPointInline (FLOAT_RESTORE.md 2026-11-30): cl then
// computes the rows in the original's order x, y, z (with r[0] stored first it computed y, z, x).  The same values
// either way (each row is computed on its own); only the instruction order follows the original's.
#define COL_XFORM_P(name, x0, x1, x2, y0, y1, y2, z0, z1, z2)                                       \
    static inline void name(float *r, float *tr, float *v)                                       \
    {                                                                                             \
        float x = (tr[x0] * v[x0] + tr[x1] * v[x1]) + tr[x2] * v[x2] + tr[9];                     \
        float y = (tr[y0] * v[y0 - 3] + tr[y1] * v[y1 - 3]) + tr[y2] * v[y2 - 3] + tr[10];        \
        float z = (tr[z0] * v[z0 - 6] + tr[z1] * v[z1 - 6]) + tr[z2] * v[z2 - 6] + tr[11];        \
        r[2] = z;                                                                                 \
        r[0] = x;                                                                                 \
        r[1] = y;                                                                                 \
    }
COL_XFORM(ColXformS, 0, 1, 2, 5, 4, 3, 6, 8, 7)     // SphereHit
COL_XFORM_P(ColXformL, 0, 1, 2, 3, 4, 5, 6, 7, 8)     // CollidePair: p2 = tb * s2
COL_XFORM_P(ColXformA, 0, 1, 2, 4, 5, 3, 7, 8, 6)     // CollidePair: p1 = ta * s1, p = ta * sa, p = tb * sb
COL_XFORM_P(ColXformU, 1, 2, 0, 4, 3, 5, 7, 6, 8)     // CollidePair: hit A = oa->world * sa
COL_XFORM_P(ColXformR, 2, 1, 0, 5, 4, 3, 8, 7, 6)     // CollidePair's copies of RelativeTransform (in place)
COL_XFORM(ColXformZ, 0, 2, 1, 4, 3, 5, 7, 8, 6)     // Action: the zone spheres (zo->world * s)

// FUNCTION: SH3COLLISIONS 0x1000a260
// The deepest penetration of a sphere into the collision spheres of a collisionable object.
sObject *SphereHit(ColisionableObject *col, CStaticCollider *so, float *p, float *normal, float *depth)
{
    if (!col->m_pZones)
        return 0;
    *depth = 0;
    sObject *res = 0;
    for (sAutoList *n = col->m_pHead; n; n = n->next) {
        CZonesCtrl *zc = ((TListNode<CZonesCtrl> *)n)->owner;
        CZonesMesh *mesh = zc->m_pMesh;
        sObject *obj = (sObject *)zc->m_n30;
        for (int i = 0; i < mesh->m_n18; i++) {
            CSphereZone *s = &((CSphereZone *)mesh->m_pAll)[i];
            float sphere[4];
            ColXformS(sphere, &obj->world.m[0][0], s->m_vCenter);
            sphere[3] = s->m_fRadius;
            sObject *hit = so->Collide(sphere, p);
            if (hit) {
                normal[0] = sphere[0] - p[0];
                normal[1] = sphere[1] - p[1];
                normal[2] = sphere[2] - p[2];
                float d = Normalize(*(float (*)[3])normal, *(float (*)[3])normal);
                if (*depth < sphere[3] - d) {
                    *depth = sphere[3] - d;
                    res = hit;
                }
            }
        }
    }
    return res;
}

// FUNCTION: SH3COLLISIONS 0x1000a3e0
bool HasGeometry(sObject *obj)
{
    if (obj && obj->geometry && *(int *)((char *)obj->geometry + 0x2C))
        return true;
    return false;
}

// FUNCTION: SH3COLLISIONS 0x1000a400
bool SH3ColManager::IsKindOf(unsigned int id)
{
    return id == COLMANAGER_CLASSID || sController::IsKindOf(id);
}

// FUNCTION: SH3COLLISIONS 0x1000a430
sRuntimeClass *SH3ColManager::GetRuntimeClass() { return &g_SH3ColManagerClass; }

// FUNCTION: SH3COLLISIONS 0x1000a440
int SH3ColManager::Message(int msg, unsigned int p1, unsigned int p2)
{
    if (msg != MSG_GET_COLMGR)
        return 0;
    return (int)m_pListeners;
}

// FUNCTION: SH3COLLISIONS 0x1000a460
// The four corners of a 200 m terrain cell.
void GetTerrainQuad(CTerrain *terrain, int x, int z, float (*quad)[3])
{
    quad[3][0] = quad[2][0] = quad[2][2] = quad[1][2] = 200.0f;
    quad[1][0] = quad[0][0] = quad[3][2] = quad[0][2] = 0;
    terrain->m_pHeights->GetHeights((double)x, (double)z, &quad[0][1], &quad[3][1], &quad[2][1], &quad[1][1]);
}

// FUNCTION: SH3COLLISIONS 0x1000a4c0
sAutoList *SH3ColManager::GetStaticObjects() { return g_StaticObjects; }

// FUNCTION: SH3COLLISIONS 0x1000a4d0
int CMsgFinder::Message(int msg, unsigned int p1, unsigned int p2)
{
    sRuntimeInstance *inst = (sRuntimeInstance *)p1;
    if (inst)
        return inst->Message(m_nMsg, 0, 0);
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x1000a500
sRuntimeInstance *FindExplosive(sObject *obj, int depth)
{
    CMsgFinder finder(MSG_GET_EXPLOSIVE);
    return utl::FullHSweep::Sweep(obj, &finder, 0, depth);
}

// FUNCTION: SH3COLLISIONS 0x1000a550
// Sphere-sphere overlap: the depth, the contact point and the normal (fast 1/sqrt).
// The bit tricks work on by-value copies (the helpers' parameters), so d2 itself stays an x87 value:
// the compare and the Newton steps use the unrounded sum, as the original does (P7: with the alias
// taken on d2 itself the sum was rounded to float first, 1 ulp off at 53-bit precision).
static inline float ColInvSqrt(float f) { *(int *)&f = 0x5F3485BD - (*(int *)&f >> 1); return f; }
static inline float ColSqrt(float f) { *(unsigned int *)&f = (*(unsigned int *)&f >> 1) + 0x1FBC4B00; return f; }
float SphereOverlap(float *c1, float *r1, float *c2, float *r2, float *point, float *normal)
{
    float d[3];
    d[0] = c2[0] - c1[0];
    d[1] = c2[1] - c1[1];
    d[2] = c2[2] - c1[2];
    float d2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    if (d2 < (*r1 + *r2) * (*r1 + *r2)) {
        if (normal) {
            float y = ColInvSqrt(d2);
            y = (1.5f - y * y * d2 * 0.5f) * y;
            normal[0] = d[0] * y;
            normal[1] = d[1] * y;
            normal[2] = d[2] * y;
        }
        if (point) {
            float y = ColInvSqrt(d2);
            y = (1.5f - y * y * d2 * 0.5f) * *r1 * y;
            d[0] *= y;                      // the scaled direction goes through d (float-rounded,
            d[1] *= y;                      // as in the original)
            d[2] *= y;
            point[0] = d[0] + c1[0];
            point[1] = d[1] + c1[1];
            point[2] = d[2] + c1[2];
        }
        return *r1 + *r2 - ColSqrt(d2);
    }
    return 0.0f;
}

// FUNCTION: SH3COLLISIONS 0x1000a6b0
// The intersection of the line p + t * dir with a plane.
float LinePlane(float *p, float *dir, float *plane, float *out)
{
    float d = p[0] * plane[0] + p[1] * plane[1] + p[2] * plane[2] + plane[3];
    float k = dir[0] * plane[0] + dir[1] * plane[1] + dir[2] * plane[2];
    if (k != 0.0f) {
        float t = -(d / k);
        out[0] = t * dir[0] + p[0];
        out[1] = t * dir[1] + p[1];
        out[2] = t * dir[2] + p[2];
        return t;
    }
    if (d == 0.0f) {
        out[0] = p[0];
        out[1] = p[1];
        out[2] = p[2];
        return 0.0f;
    }
    *(SColVec3 *)out = *(SColVec3 *)p;
    // FITTED: a whole-vector copy; written element-wise, cl hoists the copy common to both arms

    return FLT_MAX;
}

// FUNCTION: SH3COLLISIONS 0x1000a770
void ClampToBox(float *p, float *box, float *out)
{
    out[0] = p[0] <= box[0] ? box[0] : (p[0] >= box[3] ? box[3] : p[0]);
    out[1] = p[1] <= box[1] ? box[1] : (p[1] >= box[4] ? box[4] : p[1]);
    out[2] = p[2] <= box[2] ? box[2] : (p[2] >= box[5] ? box[5] : p[2]);
}

// FUNCTION: SH3COLLISIONS 0x1000a800
// The transform of a sub-object relative to its root, applied to the root's transform tr.
void RelativeTransform(Transform3D &out, sObject *obj, sObject *root, Transform3D &tr)
{
    if (obj == root) {
        out = tr;
        return;
    }
    VectorInverseTransform(out.t, root->world, obj->world.t);
    MatrixProductWithTranspose(out.m, obj->world.m, root->world.m);
    TransformPointInline(out.t, &tr.m[0][0], out.t);       // in place: r == v (the header form is alias-safe)
    MatrixProduct(out.m, out.m, tr.m);
}

// RelativeTransform as CollidePair has it in place (P7: the original's copies there sum the rows of the point
// transform in the reverse order, ColXformR).
static __forceinline void ColRelativeTransform(Transform3D &out, sObject *obj, sObject *root, Transform3D &tr)
{
    if (obj == root) {
        out = tr;
        return;
    }
    VectorInverseTransform(out.t, root->world, obj->world.t);
    MatrixProductWithTranspose(out.m, obj->world.m, root->world.m);
    ColXformR(out.t, &tr.m[0][0], out.t);
    MatrixProduct(out.m, out.m, tr.m);
}

// FUNCTION: SH3COLLISIONS 0x1000a8d0
// A world position to its terrain cell: the degree square, the 200 m cell and the offset in it.
void TerrainCell(double x, double z, int *lon, int *lat, unsigned int *cx, unsigned int *cz, float *fx, float *fz)
{
    float t = (float)floor((x + 21600000.0) * (1.0 / 120000.0)) + 8388608.0f;
    *lon = (*(int *)&t & 0x7FFFFF) - 180;
    t = (float)ceil((z + 10800000.0) * (1.0 / 120000.0)) + 8388608.0f;
    *lat = (*(int *)&t & 0x7FFFFF) - 90;
    double dx = fabs(x - *lon * 120000.0);
    double dz = fabs(*lat * 120000.0 - z);
    double gx = floor(dx * 0.005);
    double gz = floor(dz * 0.005);
    t = (float)gx + 8388608.0f;
    *cx = *(int *)&t & 0x7FFFFF;
    t = (float)gz + 8388608.0f;
    *cz = *(int *)&t & 0x7FFFFF;
    *fx = (float)(dx - gx * 200.0);
    *fz = (float)(dz - gz * 200.0);
}

// FUNCTION: SH3COLLISIONS 0x1000aa00
// The terrain cell of a point relative to the view origin; returns the wrap flags.
unsigned int TerrainLocate(float x, float z, float ox, float oz, int *lon, int *lat, unsigned int *cx,
    unsigned int *cz, int *gx, int *gz, float *fx, float *fz)
{
    float px = (x + ox) * 10.0f;
    float pz = (z + oz) * 10.0f;
    unsigned int wx, wz;
    if (px >= 21600000.0) {
        wx = 8;
        px -= 43200000.0;
    } else if (px < -21600000.0) {
        wx = 4;
        px += 43200000.0;
    } else
        wx = 0;
    if (pz > 10800000.0) {
        pz -= 21600000.0;
        wz = 1;
    } else if (pz <= -10800000.0) {
        pz += 21600000.0;
        wz = 2;
    } else
        wz = 0;
    TerrainCell(px, pz, lon, lat, cx, cz, fx, fz);
    *gx = (*lon * 600 + *cx) * 200;
    *gz = (*lat * 600 - *cz) * 200;
    return wz | wx;
}

// FUNCTION: SH3COLLISIONS 0x1000ab20
// sObject::rtp against the faces (or the zones) of an object and its hierarchy.
int RayHit(sObject *obj, unsigned int flags, CZoneState **zone, float *normal)
{
    int res = -1;
    int res2 = -1;
    // (P7: sObject::rtp named at each use, as the original reads its import slot only on the paths using it)
    if (obj->visible && (!obj->geometry || (obj->geometry->ID[0] && obj->geometry->ID[1]))) {
        float org[3], dir[3];
        org[0] = sObject::rtp.org[0] - obj->world.t[0];
        org[1] = sObject::rtp.org[1] - obj->world.t[1];
        org[2] = sObject::rtp.org[2] - obj->world.t[2];
        VectorInverseRotate(org, obj->world.m, org);
        VectorInverseRotate(dir, obj->world.m, sObject::rtp.dir);
        sGeometry *geom = obj->geometry;
        if (geom && geom->faceIndices) {
            res = geom->RayIntersect(org, dir, sObject::rtp.tmin, &sObject::rtp.tmax, (flags & 4) != 0);
            if (res >= 0) {
                sObject::rtp.hit = obj;
                *zone = 0;
                float *plane = (float *)obj->geometry->faces + res * 4;
                normal[0] = plane[0];
                normal[1] = plane[1];
                normal[2] = plane[2];
                if (flags & 4)
                    return res;
            }
        } else {
            CZonesCtrl *zc = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
            CZonesMesh *mesh;
            CZone *z;
            if (zc && (mesh = zc->m_pMesh) != 0 && (z = mesh->RayIntersect(org, dir, &sObject::rtp.tmax, 0, normal, 0)) != 0) {
                sObject::rtp.hit = obj;
                if (z->m_nShape == 0)
                    *zone = &zc->m_pStates[(CSphereZone *)z - mesh->m_pSpheres];
                else if (z->m_nShape == 1)
                    *zone = &zc->m_pStates[(CBoxZone *)z - mesh->m_pBoxes + mesh->m_nSpheres];
                res = 0;
                if (flags & 4)
                    return 0;
            }
        }
    }
    if ((flags & 2) && obj->sibling) {
        res2 = RayHit(obj->sibling, flags, zone, normal);
        if (res2 >= 0 && (flags & 4))
            return res2;
    }
    if ((flags & 1) && obj->child) {
        int res3 = RayHit(obj->child, flags | 2, zone, normal);
        if (res3 >= 0)
            return res3;
    }
    if (res2 < 0)
        return res;
    return res2;
}

// FUNCTION: SH3COLLISIONS 0x1000ad80
// A sphere against the faces, zone boxes or collision spheres of an object and its hierarchy.
sObject *SphereObjectHit(sObject *obj, float *p, float radius, float *point, float *normal, float *depth, unsigned int flags)
{
    sGeometry *geom = obj->geometry;
    if (geom && geom->ID[0] && geom->ID[1]) {
        float lp[3], cp[3];
        VectorInverseTransform(lp, obj->world, *(float (*)[3])p);
        if (utl::IntersectSphereWithBB(lp, radius, *(float (*)[2][3])obj->geometry->bboxMin, cp)) {
            float best = radius - *depth;
            CZonesCtrl *zc = (CZonesCtrl *)obj->subObjects->FindByID(0, ZONES_CLASSID, 0);
            CZonesMesh *mesh = zc ? zc->m_pMesh : 0;
            int i = 0;
            bool found = false;
            if (mesh && mesh->m_pAll) {
                for (int j = 0; j < mesh->m_n18; j++) {
                    CSphereZone *s = &((CSphereZone *)mesh->m_pAll)[j];
                    float d = SphereOverlap(s->m_vCenter, &s->m_fRadius, lp, &radius, point, normal);
                    if (*depth < d) {
                        *depth = d;
                        return obj;
                    }
                }
            } else if (obj->visible && obj->geometry->faceIndices) {
                sGeometry *g = obj->geometry;
                for (int f = 0; f < g->numFaces; f++) {
                    float *plane = (float *)g->faces + f * 4;
                    float d = lp[0] * plane[0] + lp[1] * plane[1] + lp[2] * plane[2] + plane[3];
                    if (d < best && -radius < d) {
                        ScaleVector(cp, plane, d);
                        cp[0] = lp[0] - cp[0];
                        cp[1] = lp[1] - cp[1];
                        cp[2] = lp[2] - cp[2];
                        int *face = g->faceIndices[f];
                        int edge = PointInsideTriangleQuad(g->vertices[face[0]], g->vertices[face[1]], g->vertices[face[2]],
                            cp, *(float (*)[3])plane, 0);
                        if (edge == -1) {
                            found = false;
                            *depth = radius - d;
                            float *n = (float *)obj->geometry->faces + f * 4;
                            normal[0] = n[0];
                            normal[1] = n[1];
                            normal[2] = n[2];
                            point[0] = cp[0];
                            point[1] = cp[1];
                            point[2] = cp[2];
                            best = d;
                        } else {
                            int *idx = &obj->geometry->faceIndices[f][0];
                            float (*v)[3] = obj->geometry->vertices;
                            float e = utl::GetDistance(v[idx[g_nNextAxis[edge]]], v[idx[g_nNextAxis[edge + 1]]], lp, cp, 0);
                            if (e < best * best) {
                                *(unsigned int *)&best = (*(unsigned int *)&e >> 1) + 0x1FBC4B00;
                                found = true;
                                *depth = radius - best;
                                point[0] = cp[0];
                                point[1] = cp[1];
                                point[2] = cp[2];
                            }
                        }
                    }
                    g = obj->geometry;
                }
            } else if (mesh && mesh->m_nBoxes > 0) {
                found = false;
                for (int b = 0; b < mesh->m_nBoxes; b++) {
                    ClampToBox(lp, mesh->m_pBoxes[b].m_vMin, cp);
                    float e = ((lp[2] - cp[2]) * (lp[2] - cp[2]) + (lp[1] - cp[1]) * (lp[1] - cp[1]))
                        + (lp[0] - cp[0]) * (lp[0] - cp[0]);    // P7: the original's grouping (24-bit: 1 ulp)
                    if (e < best * best) {
                        *(unsigned int *)&best = (*(unsigned int *)&e >> 1) + 0x1FBC4B00;
                        found = true;
                        *depth = radius - best;
                        point[0] = cp[0];
                        point[1] = cp[1];
                        point[2] = cp[2];
                    }
                }
            }
            if (best < radius) {
                if (found) {
                    normal[0] = lp[0] - point[0];
                    normal[1] = lp[1] - point[1];
                    normal[2] = lp[2] - point[2];
                    Normalize(*(float (*)[3])normal, *(float (*)[3])normal);
                }
                return obj;
            }
        }
    }
    sObject *res;
    if ((flags & 2) && obj->sibling && (res = SphereObjectHit(obj->sibling, p, radius, point, normal, depth, flags)) != 0)
        return res;
    if ((flags & 1) && obj->child && (geom = obj->geometry) != 0 && geom->ID[0] && geom->ID[1]
        && (res = SphereObjectHit(obj->child, p, radius, point, normal, depth, flags | 2)) != 0)
        return res;
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x1000b250
// The impulse of a body against a fixed surface (restitution and friction).
void ImpulseOnSurface(CRigidBody *body, float rebound, float *p, float *n)
{
    float v[3];
    body->GetPointVelocity(v, p);
    float vn = v[0] * n[0] + v[1] * n[1] + v[2] * n[2];
    if (vn < 0.0f) {
        float ln[3];
        VectorInverseRotate(ln, body->m_Transform.m, *(float (*)[3])n);
        float j = -((rebound + 1.0f) * body->GetFactor(ln, p) * vn);
        float imp[3], t[3];
        imp[0] = j * n[0];
        imp[1] = j * n[1];
        imp[2] = j * n[2];
        ln[0] = vn * n[0];
        ln[1] = vn * n[1];
        ln[2] = vn * n[2];
        t[0] = ln[0] - v[0];
        t[1] = ln[1] - v[1];
        t[2] = ln[2] - v[2];
        float tl = Normalize(t, t);
        VectorInverseRotate(ln, body->m_Transform.m, t);
        // the friction limit in memory and scaled in two steps, as ImpulseBetween's (FLOAT_RESTORE.md 2026-11-30:
        // the original stores factor * tl, then multiplies the stored value by 0.1; P7's one-product form rounded
        // once, a plain float local made cl compute f first and keep the limit in a register)
        float k[1];
        float &ft = k[0];
        ft = body->GetFactor(ln, p) * tl;
        float f = j * 0.4f;
        ft *= 0.1f;
        if (f > ft)
            f = ft;
        t[0] *= f;
        t[1] *= f;
        t[2] *= f;
        imp[0] += t[0];
        imp[1] += t[1];
        imp[2] += t[2];
        body->ApplyImpulse(imp, p);
    }
}

// FUNCTION: SH3COLLISIONS 0x1000b400
// The impulse between two colliding bodies (restitution and friction).
void ImpulseBetween(CRigidBody *a, CRigidBody *b, float rebound, float *pa, float *pb, SColPair *hit)
{
    float n[3];
    n[0] = hit->m_vNormal[0];
    n[1] = hit->m_vNormal[1];
    n[2] = hit->m_vNormal[2];
    float va[3], vb[3];
    a->GetPointVelocity(va, pa);
    b->GetPointVelocity(vb, pb);
    va[0] -= vb[0];
    va[1] -= vb[1];
    va[2] -= vb[2];
    float vn = va[0] * n[0] + va[1] * n[1] + va[2] * n[2];
    if (vn < 0.0f) {
        // P7: the impulse magnitude and the friction limit live in memory (float-rounded at every assignment,
        // the limit scaled in two steps), as in the original (1 ulp at 53 / 64-bit precision otherwise).
        // FLOAT_RESTORE.md (2026-11-30): the original stores j and reads it back for each imp[i]; as k[0] (and
        // as a plain local, through a pointer helper, in a loop) cl multiplied n[0] by the unrounded register
        // value.  `volatile` gives exactly the original's store and reloads (j is read four times, as there).
        float k[1];
        float &tl = k[0];
        volatile float j = -((rebound + 1.0f) * a->GetPairFactor(n, pa, b, pb) * vn);
        float imp[3], t[3];
        imp[0] = n[0] * j;
        imp[1] = n[1] * j;
        imp[2] = n[2] * j;
        vb[0] = n[0] * vn;
        vb[1] = n[1] * vn;
        vb[2] = n[2] * vn;
        t[0] = vb[0] - va[0];
        t[1] = vb[1] - va[1];
        t[2] = vb[2] - va[2];
        tl = Normalize(t, t);
        tl = a->GetPairFactor(t, pa, b, pb) * tl;
        float f = j * 0.4f;
        tl *= 0.1f;
        if (f > tl)
            f = tl;
        t[0] *= f;
        t[1] *= f;
        t[2] *= f;
        imp[0] += t[0];
        imp[1] += t[1];
        imp[2] += t[2];
        a->ApplyImpulse(imp, pa);
        imp[0] = -imp[0];
        imp[1] = -imp[1];
        imp[2] = -imp[2];
        b->ApplyImpulse(imp, pb);
        hit->m_vImpulse[0] = imp[0];
        hit->m_vImpulse[1] = imp[1];
        hit->m_vImpulse[2] = imp[2];
    }
}

// r = a - b through pointers (CollidePair's contact normal, FLOAT_RESTORE.md 2026-11-30): the original reads both
// contact points back from the hit record; written inline on hit->m_vPointA / m_vPointB, cl kept the just-stored
// m_vPointB[0] on the x87 stack and subtracted the unrounded value (57.6 % of contacts differed at 64-bit).
static inline void ColSub(float *r, float *a, float *b)
{
    r[0] = a[0] - b[0];
    r[1] = a[1] - b[1];
    r[2] = a[2] - b[2];
}

// FUNCTION: SH3COLLISIONS 0x1000b630
// The earliest contact of the collision spheres of two objects, swept from their saved transforms.
bool CollidePair(ColisionableObject *a, ColisionableObject *b, SColPair *hit)
{
    if (!a->m_pZones && !b->m_pZones)
        return false;
    float best = FLT_MAX;
    for (sAutoList *na = a->m_pHead; na; na = na->next) {
        CZonesCtrl *za = ((TListNode<CZonesCtrl> *)na)->owner;
        CZonesMesh *ma = za->m_pMesh;
        sObject *oa = (sObject *)za->m_n30;
        Transform3D ta;
        ColRelativeTransform(ta, oa, (sObject *)a->target, a->m_Local);
        for (sAutoList *nb = b->m_pHead; nb; nb = nb->next) {
            CZonesCtrl *zb = ((TListNode<CZonesCtrl> *)nb)->owner;
            CZonesMesh *mb = zb->m_pMesh;
            sObject *ob = (sObject *)zb->m_n30;
            Transform3D rel, tb;
            ColRelativeTransform(tb, ob, (sObject *)b->target, b->m_Local);
            VectorInverseTransform(rel.t, oa->world, ob->world.t);
            MatrixProductWithTranspose(rel.m, ob->world.m, oa->world.m);
            CSphereZone *sa = 0, *sb = 0;
            float t = FLT_MAX;
            for (int i = 0; i < ma->m_n18; i++) {
                CSphereZone *s1 = &((CSphereZone *)ma->m_pAll)[i];
                float p1[3];
                ColXformA(p1, &ta.m[0][0], s1->m_vCenter);
                VectorInverseTransform(p1, oa->world, p1);
                for (int j = 0; j < mb->m_n18; j++) {
                    CSphereZone *s2 = &((CSphereZone *)mb->m_pAll)[j];
                    float p2[3];
                    ColXformL(p2, &tb.m[0][0], s2->m_vCenter);
                    VectorInverseTransform(p2, oa->world, p2);
                    float u = SweptSphere(s1->m_vCenter, p1, s2->m_vCenter, p2, &rel.m[0][0]);
                    if (u < t) {
                        t = u;
                        sa = s1;
                        sb = s2;
                    }
                }
            }
            if (t < 1.0f && t < best) {
                best = t;
                float p[3];
                ColXformA(p, &ta.m[0][0], sa->GetCenter());
                ColXformU(hit->m_vPointA, &oa->world.m[0][0], sa->GetCenter());
                hit->m_vPointA[0] = (hit->m_vPointA[0] - p[0]) * t + p[0];
                hit->m_vPointA[1] = (hit->m_vPointA[1] - p[1]) * t + p[1];
                hit->m_vPointA[2] = (hit->m_vPointA[2] - p[2]) * t + p[2];
                ColXformA(p, &tb.m[0][0], sb->GetCenter());
                TransformPointInline(hit->m_vPointB, &ob->world.m[0][0], sb->GetCenter());
                hit->m_vPointB[0] = (hit->m_vPointB[0] - p[0]) * t + p[0];
                hit->m_vPointB[1] = (hit->m_vPointB[1] - p[1]) * t + p[1];
                hit->m_vPointB[2] = (hit->m_vPointB[2] - p[2]) * t + p[2];
                float *n = hit->m_vNormal;
                ColSub(n, hit->m_vPointA, hit->m_vPointB);
                Normalize(*(float (*)[3])n, *(float (*)[3])n);
                VectorInverseRotate(p, oa->world.m, *(float (*)[3])n);
                float r = -sa->m_fRadius;
                float *c = sa->GetCenter();
                hit->m_vPointA[0] = r * p[0] + c[0];
                hit->m_vPointA[1] = p[1] * r + c[1];
                hit->m_vPointA[2] = p[2] * r + c[2];
                VectorInverseRotate(p, ob->world.m, *(float (*)[3])n);
                r = sb->m_fRadius;
                c = sb->GetCenter();
                hit->m_vPointB[0] = r * p[0] + c[0];
                hit->m_vPointB[1] = p[1] * r + c[1];
                hit->m_vPointB[2] = p[2] * r + c[2];
                hit->m_pObjA = oa->visible ? oa : oa->parent;
                hit->m_pObjB = ob->visible ? ob : ob->parent;
            }
        }
    }
    return best < 1.0f;
}

// The longitude / latitude wrap of a grid coordinate, returning its wrap flag (inlined at every use; FITTED names).
static inline unsigned int WrapLon(int &g) { if (g >= 21600000) { g -= 43200000; return 8; } if (g < -21600000) { g += 43200000; return 4; } return 0; }
static inline unsigned int WrapLat(int &g) { if (g > 10800000) { g -= 21600000; return 1; } if (g <= -10800000) { g += 21600000; return 2; } return 0; }
// FUNCTION: SH3COLLISIONS 0x1000bf20
// A sphere (or, with a ray, a swept sphere) against the terrain around it.
STerrainHit *SH3ColManager::TerrainCollide(float *p, float radius, sRayTracingParams *ray)
{
    if (!m_pOwner)
        return 0;
    CTerrain *terrain = SCENE_TERRAIN(m_pOwner);
    if (!terrain)
        return 0;
    radius *= 10.0f;
    float limit;
    if (ray)
        limit = ray->tmax * 10.0f;
    else
        limit = radius;
    float *origin = VIEW_ORIGIN(SCENE_VIEW(m_pOwner));
    int lon, lat, gx, gz;
    unsigned int cx, cz;
    float lx, lz;
    bool found = false;
    unsigned int wrap = TerrainLocate(p[0], p[2], origin[0], origin[2], &lon, &lat, &cx, &cz, &gx, &gz, &lx, &lz);
    float lp[3];
    lp[0] = lx;
    lp[1] = p[1] * 10.0f;
    lp[2] = lz;
    if (ray) {
        float dir[3];
        dir[0] = ray->dir[0];
        dir[1] = ray->dir[1];
        dir[2] = -ray->dir[2];
        float dist = 0;
        for (;;) {
            s_Quad[0][0] = s_Quad[1][0] = 0;
            s_Quad[2][0] = s_Quad[3][0] = 200.0f;
            s_Quad[0][2] = s_Quad[3][2] = 0;
            s_Quad[1][2] = s_Quad[2][2] = 200.0f;
            terrain->m_pHeights->GetHeights((double)gx, (double)gz, &s_Quad[0][1], &s_Quad[3][1], &s_Quad[2][1], &s_Quad[1][1]);
            float y = dir[1] > 0.0f ? lp[1] : dir[1] * limit + lp[1];
            if (!(s_Quad[0][1] < y && s_Quad[1][1] < y && s_Quad[2][1] < y && s_Quad[3][1] < y)) {
                for (int i = 0; i < 2; i++) {
                    int *tri = g_nBoxTriangles[i];
                    Quat plane;
                    ComputeFaceNormal(plane, s_Quad[tri[0]], s_Quad[tri[1]], s_Quad[tri[2]], true);
                    float t = LinePlane(lp, dir, (float *)&plane, s_TerrainHit.m_vLocal);
                    if (t > ray->tmin && t < limit
                        && PointInsideTriangleQuad(s_Quad[tri[0]], s_Quad[tri[1]], s_Quad[tri[2]], s_TerrainHit.m_vLocal,
                            *(float (*)[3])&plane, 0) == -1) {
                        float *pl = (float *)&plane;
                        s_TerrainHit.m_vNormal[0] = pl[0];
                        s_TerrainHit.m_vNormal[1] = pl[1];
                        s_TerrainHit.m_vNormal[2] = pl[2];
                        s_TerrainHit.m_fDepth = t;
                        s_TerrainHit.m_nCellX = gx;
                        s_TerrainHit.m_nCellZ = gz;
                        goto hit;
                    }
                }
            }
            if (dist > limit)
                return 0;
            int sx = dir[0] < 0.0f ? -1 : 1;
            int sz = dir[2] < 0.0f ? -1 : 1;
            int stepx = sx * 200;
            int stepz = sz * 200;
            if (dir[0] != 0.0f) {
                float u = stepx / dir[0];
                dist += u;
                if ((dir[2] * u + lp[2]) * sz < stepz) {
                    gx += stepx;
                    wrap |= WrapLon(gx);
                    lp[0] += stepx;
                } else {
                    gz += stepz;
                    wrap |= WrapLat(gz);
                    lp[2] += stepz;
                }
            } else {
                if (dir[2] == 0.0f)
                    return 0;
                float u = stepz / dir[2];
                dist += u;
                if ((dir[0] * u + lp[0]) * sx < stepx) {
                    gz += stepz;
                    wrap |= WrapLat(gz);
                    lp[2] += stepz;
                } else {
                    gx += stepx;
                    wrap |= WrapLon(gx);
                    lp[0] += stepx;
                }
            }
        }
    } else {
        GetTerrainQuad(terrain, gx, gz, s_Quad);
        s_fHeights[0] = -(s_Quad[0][1] - lp[1]);
        s_fHeights[1] = -(s_Quad[1][1] - lp[1]);
        s_fHeights[2] = -(s_Quad[2][1] - lp[1]);
        s_fHeights[3] = -(s_Quad[3][1] - lp[1]);
        for (int i = 0; i < 2; i++) {
            int *tri = g_nBoxTriangles[i];
            if (!(s_fHeights[tri[0]] > radius && s_fHeights[tri[1]] > radius && s_fHeights[tri[2]] > radius)) {
                Quat plane;
                ComputeFaceNormal(plane, s_Quad[tri[0]], s_Quad[tri[1]], s_Quad[tri[2]], true);
                float *pl = (float *)&plane;
                float side = (pl[0] * lp[0] + pl[2] * lp[2]) + pl[1] * lp[1] + pl[3];     // (the original's grouping)
                int sign = side == 0.0f ? 0 : (side < 0.0f ? -1 : 1);
                float closest[3], cnormal[3];
                float d = utl::GetDistance(s_Quad[tri[0]], s_Quad[tri[1]], s_Quad[tri[2]], lp, closest, cnormal, &plane) * sign;
                if (d < 0.0f) {
                    float q[3];
                    q[0] = lp[0];
                    q[2] = lp[2];
                    q[1] = (-pl[3] - pl[0] * lp[0] - pl[2] * lp[2]) / pl[1];
                    if (PointInsideTriangleQuad(s_Quad[tri[0]], s_Quad[tri[1]], s_Quad[tri[2]], q, *(float (*)[3])pl, 0) != -1)
                        continue;
                }
                // Below the surface (limit < 0) the shallowest penetration within the radius wins.
                if (limit >= 0.0f ? d >= limit : d < limit || d >= radius)
                    continue;
                limit = d;
                s_TerrainHit.m_vLocal[0] = closest[0];
                s_TerrainHit.m_vLocal[1] = closest[1];
                s_TerrainHit.m_vLocal[2] = closest[2];
                s_TerrainHit.m_vNormal[0] = cnormal[0];
                s_TerrainHit.m_vNormal[1] = cnormal[1];
                s_TerrainHit.m_vNormal[2] = cnormal[2];
                found = true;
            }
        }
    }
    if (found) {
hit:
        s_TerrainHit.m_vPoint[1] = s_TerrainHit.m_vLocal[1] * 0.1f;
        // the hit point: its cell plus the offset inside the cell, wrapped, relative to the view origin
        int ix = gx + (int)s_TerrainHit.m_vLocal[0];
        wrap |= WrapLon(ix);
        int iz = gz - (int)s_TerrainHit.m_vLocal[2];
        wrap |= WrapLon(iz);
        double x = ix - origin[0] * 10.0f;
        double z = iz - origin[2] * 10.0f;
        if (wrap) {
            if (wrap & 8)
                x += 43200000.0;
            if (wrap & 4)
                x -= 43200000.0;
            if (wrap & 1)
                z += 21600000.0;
            if (wrap & 2)
                z -= 21600000.0;
        }
        s_TerrainHit.m_vPoint[0] = (float)(x * 0.1f);
        s_TerrainHit.m_vPoint[2] = (float)(z * 0.1f);
        s_TerrainHit.m_vNormal[2] = -s_TerrainHit.m_vNormal[2];
        s_TerrainHit.m_fDepth = (!ray ? radius - limit : s_TerrainHit.m_fDepth) * 0.1f;
        return &s_TerrainHit;
    }
    return 0;
}

// FUNCTION: SH3COLLISIONS 0x1000c8b0
// A ray (from != 0) or a sphere against the collisionable objects, the terrain and the static
// objects.
SRayHit *SH3ColManager::RayCollide(float *from, float *to, float radius, void *source)
{
#define r (sObject::rtp)        // P7: the import named at each use (the original reads its slot per path)
    if (from) {
        float d[3];
        d[0] = to[0] - from[0];
        d[1] = to[1] - from[1];
        d[2] = to[2] - from[2];
        r.tmax = Normalize(r.dir, d);
        r.org[0] = from[0];
        r.org[1] = from[1];
        r.org[2] = from[2];
        r.tmin = 0;
        r.filter = HasGeometry;
        r.hit = 0;
    }
    for (sAutoList *n = g_ColisionableObjects; n; n = n->next) {
        ColisionableObject *col = ((TListNode<ColisionableObject> *)n)->owner;
        char *src = (char *)source;
        if (!col || (src && !src[0x9C] && *(CRigidBody **)(src + 0x84) && *(CRigidBody **)(src + 0x84) == col->m_pBody))
            continue;
        sObject *obj = (sObject *)col->target;
        float lp[3];
        if (!from) {
            VectorInverseTransform(lp, obj->world, *(float (*)[3])to);
            sGeometry *g = obj->geometry;
            lp[0] -= g->center[0];
            lp[1] -= g->center[1];
            lp[2] -= g->center[2];
            float d2 = lp[0] * lp[0] + lp[1] * lp[1] + lp[2] * lp[2];
            col->m_fDist2 = d2;
            float rr = radius + obj->geometry->radius;
            if (d2 < rr * rr) {
                float depth = 0;
                s_RayHit.m_pHit = SphereObjectHit(obj, to, radius, s_RayHit.m_vLocal, s_RayHit.m_vNormal, &depth, 1);
                if (s_RayHit.m_pHit) {
                    TransformPoint(s_RayHit.m_vPoint, &s_RayHit.m_pHit->world.m[0][0], s_RayHit.m_vLocal);
                    VectorInverseTransform(s_RayHit.m_vLocal, obj->world, s_RayHit.m_vPoint);
                    s_RayHit.m_vDir[0] = s_RayHit.m_vPoint[0] - to[0];
                    s_RayHit.m_vDir[1] = s_RayHit.m_vPoint[1] - to[1];
                    s_RayHit.m_vDir[2] = s_RayHit.m_vPoint[2] - to[2];
                    FastNormalize(s_RayHit.m_vDir, s_RayHit.m_vDir);
                    s_RayHit.m_vFrom[0] = s_RayHit.m_vPoint[0];
                    s_RayHit.m_pObject = obj;
                    s_RayHit.m_vFrom[1] = s_RayHit.m_vPoint[1];
                    s_RayHit.m_pZone = 0;
                    s_RayHit.m_vFrom[2] = s_RayHit.m_vPoint[2];
                    s_RayHit.m_pSource = source;
                    s_RayHit.m_pColObj = col;
                    s_RayHit.m_n48 = 0;
                    s_RayHit.m_n4C = 0;
                    s_RayHit.m_pBody = col->m_pBody;
                    return &s_RayHit;
                }
            }
        } else {
            s_RayHit.m_pHit = 0;
            s_RayHit.m_pZone = 0;
            if (radius == 0.0f) {
                sGeometry *g = obj->geometry;
                VectorInverseTransform(lp, obj->world, *(float (*)[3])to);
                col->m_fDist2 = lp[0] * lp[0] + lp[1] * lp[1] + lp[2] * lp[2];
                float l;
                if (PointInBox(g->bboxMin, lp)
                    || (r.tmax > 0.5f && (l = r.tmax, g->bboxMin[0] - l <= lp[0]) && lp[0] <= l + g->bboxMax[0]
                        && g->bboxMin[1] - l <= lp[1] && lp[1] <= l + g->bboxMax[1]
                        && g->bboxMin[2] - l <= lp[2] && lp[2] <= l + g->bboxMax[2])) {
                    s_RayHit.m_pZone = 0;
                    if (RayHit(obj, 1, &s_RayHit.m_pZone, s_RayHit.m_vNormal) >= 0) {
                        float t = r.tmax;
                        s_RayHit.m_vPoint[0] = t * r.dir[0] + r.org[0];
                        s_RayHit.m_vPoint[1] = t * r.dir[1] + r.org[1];
                        s_RayHit.m_vPoint[2] = t * r.dir[2] + r.org[2];
                        VectorInverseTransform(s_RayHit.m_vLocal, obj->world, s_RayHit.m_vPoint);
                        s_RayHit.m_vDir[0] = r.dir[0];
                        s_RayHit.m_vDir[1] = r.dir[1];
                        s_RayHit.m_vDir[2] = r.dir[2];
                        s_RayHit.m_vFrom[0] = s_RayHit.m_vPoint[0];
                        s_RayHit.m_vFrom[1] = s_RayHit.m_vPoint[1];
                        s_RayHit.m_vFrom[2] = s_RayHit.m_vPoint[2];
                        s_RayHit.m_pHit = r.hit;
                        RotateVector(s_RayHit.m_vNormal, &r.hit->world.m[0][0], s_RayHit.m_vNormal);
                    }
                }
            } else {
                Transform3D tr;
                float sphere[4];
                sphere[0] = to[0];
                sphere[1] = to[1];
                sphere[2] = to[2];
                sphere[3] = radius;
                if (SweptSphere(sphere, from, obj->geometry->center, col->m_vLocalCenter, &obj->world.m[0][0]) != 1.0f) {
                    CSphereZone *best = 0;
                    float t = 1.0f;
                    for (sAutoList *z = col->m_pHead; z; z = z->next) {
                        CZonesCtrl *zc = ((TListNode<CZonesCtrl> *)z)->owner;
                        CZonesMesh *mesh = zc->m_pMesh;
                        sObject *zo = (sObject *)zc->m_n30;
                        RelativeTransform(tr, zo, obj, col->m_Local);
                        for (int i = 0; i < mesh->m_n18; i++) {
                            CSphereZone *s = &((CSphereZone *)mesh->m_pAll)[i];
                            float p[3];
                            ColXformL(p, &tr.m[0][0], s->m_vCenter);       // (the original's grouping here)
                            float u = SweptSphere(sphere, from, s->m_vCenter, p, &zo->world.m[0][0]);
                            if (u < t) {
                                t = u;
                                s_RayHit.m_pHit = zo;
                                best = s;
                            }
                        }
                    }
                    if (best) {
                        float q[3], p0[3], p1[3];
                        q[0] = (to[0] - from[0]) * t + from[0];
                        q[1] = (to[1] - from[1]) * t + from[1];
                        q[2] = (to[2] - from[2]) * t + from[2];
                        RelativeTransform(tr, s_RayHit.m_pHit, obj, col->m_Local);
                        TransformPoint(p0, &tr.m[0][0], best->GetCenter());
                        TransformPoint(p1, &s_RayHit.m_pHit->world.m[0][0], best->GetCenter());
                        p1[0] = (p1[0] - p0[0]) * t + p0[0];
                        p1[1] = (p1[1] - p0[1]) * t + p0[1];
                        p1[2] = (p1[2] - p0[2]) * t + p0[2];
                        s_RayHit.m_vNormal[0] = q[0] - p1[0];
                        s_RayHit.m_vNormal[1] = q[1] - p1[1];
                        s_RayHit.m_vNormal[2] = q[2] - p1[2];
                        Normalize(s_RayHit.m_vNormal, s_RayHit.m_vNormal);
                        float k = -sphere[3];
                        s_RayHit.m_vPoint[0] = s_RayHit.m_vNormal[0] * k + sphere[0];
                        s_RayHit.m_vPoint[1] = s_RayHit.m_vNormal[1] * k + sphere[1];
                        s_RayHit.m_vPoint[2] = s_RayHit.m_vNormal[2] * k + sphere[2];
                        VectorInverseTransform(s_RayHit.m_vLocal, s_RayHit.m_pHit->world, s_RayHit.m_vPoint);
                        s_RayHit.m_vDir[0] = to[0] - from[0];
                        s_RayHit.m_vDir[1] = to[1] - from[1];
                        s_RayHit.m_vDir[2] = to[2] - from[2];
                        s_RayHit.m_vFrom[0] = q[0];
                        s_RayHit.m_vFrom[1] = q[1];
                        s_RayHit.m_vFrom[2] = q[2];
                    }
                }
            }
            if (s_RayHit.m_pHit) {
                s_RayHit.m_pObject = obj;
                s_RayHit.m_pSource = source;
                s_RayHit.m_pColObj = col;
                s_RayHit.m_pBody = col->m_pBody;
                s_RayHit.m_n48 = 0;
                s_RayHit.m_n4C = 0;
                return &s_RayHit;
            }
        }
    }
    STerrainHit *t = TerrainCollide(to, radius, from ? &r : 0);
    if (t) { STAB_DO(s_RayHit.m_pHit = 0)   // COL-22: a terrain hit names no object (not the previous query's)
        s_RayHit.m_vLocal[0] = t->m_vPoint[0];
        s_RayHit.m_vLocal[1] = t->m_vPoint[1];
        s_RayHit.m_vLocal[2] = t->m_vPoint[2];
        s_RayHit.m_vFrom[0] = t->m_vPoint[0];
        s_RayHit.m_vFrom[1] = t->m_vPoint[1];
        s_RayHit.m_vPoint[2] = t->m_vPoint[2];
        s_RayHit.m_vDir[0] = r.dir[0];
        s_RayHit.m_vDir[1] = r.dir[1];
        s_RayHit.m_vDir[2] = r.dir[2];
    } else {
        sAutoList *n;
        for (n = g_StaticObjects;; n = n->next) {
            if (!n)
                return 0;
            s_RayHit.m_pHit = ((TListNode<CStaticCollider> *)n)->owner->Collide2(&r);
            if (s_RayHit.m_pHit)
                break;
            s_RayHit.m_pHit = 0;
        }
        float k = r.tmax;
        s_RayHit.m_vLocal[0] = k * r.dir[0] + r.org[0];
        s_RayHit.m_vLocal[1] = k * r.dir[1] + r.org[1];
        s_RayHit.m_vPoint[2] = k * r.dir[2] + r.org[2];
        s_RayHit.m_vDir[0] = r.dir[0];
        s_RayHit.m_vDir[1] = r.dir[1];
        s_RayHit.m_vDir[2] = r.dir[2];
        s_RayHit.m_vLocal[2] = s_RayHit.m_vPoint[2];
        s_RayHit.m_vFrom[0] = s_RayHit.m_vLocal[0];
        s_RayHit.m_vFrom[1] = s_RayHit.m_vLocal[1];
    }
    s_RayHit.m_pZone = 0;
    s_RayHit.m_pObject = 0;
    s_RayHit.m_pBody = 0;
    s_RayHit.m_pColObj = 0;
    s_RayHit.m_n48 = 0;
    s_RayHit.m_vFrom[2] = s_RayHit.m_vPoint[2];
    s_RayHit.m_pSource = source;        // P7: the source (ours had `from`, the ray's start point)
    s_RayHit.m_n4C = 0;
    s_RayHit.m_vPoint[0] = s_RayHit.m_vFrom[0];
    s_RayHit.m_vPoint[1] = s_RayHit.m_vFrom[1];
    return &s_RayHit;
#undef r
}

// FUNCTION: SH3COLLISIONS 0x1000d2a0
// An explosion: the damage of the hit object and of every collisionable object in its radius.
// `ammo` is the projectile's AmmoDamageInfo or an Explossive (which supplies its own damage
// info); the radius is at least the ammunition's MaxRadius.  The directly hit ship takes the hit
// first (ApplyDamage), then every other collisionable object whose bounding box the explosion
// sphere touches, with the direction from the explosion to the nearest box point.  Finally the
// hit listeners and an explosive object at the hit point are notified (chain explosions).
void SH3ColManager::Explode(float *p, float radius, sRuntimeInstance *ammo, SRayHit *hit)
{
    sRuntimeInstance *info = 0;
    sRuntimeInstance *expl = 0;
    ColisionableObject *target = 0;
    if (hit)
        target = hit->m_pColObj;
    if (ammo->IsKindOf(EXPLOSSIVE_CLASSID)) {
        expl = ammo;
        if (!*((bool *)ammo + 0x50))
            return;
        info = ((sObject *)((sController *)ammo)->target)->subObjects->FindByID(0, AMMOINFO_CLASSID, 0);
    } else if (ammo->IsKindOf(AMMOINFO_CLASSID))
        info = ammo;
    else
        goto noinfo;
    if (info && *(float *)((char *)info + 0x28) > radius)
        radius = *(float *)((char *)info + 0x28);
noinfo:
    s_RayHit.m_vFrom[0] = p[0];
    s_RayHit.m_vFrom[1] = p[1];
    s_RayHit.m_vFrom[2] = p[2];
    if (target)
        target->ApplyDamage(info, expl, hit, true);
    if (radius > 0.0f) {
        for (sAutoList *n = g_ColisionableObjects; n;) {
            ColisionableObject *col = ((TListNode<ColisionableObject> *)n)->owner;
            n = n->next;
            if (!col)
                continue;
            sObject *obj = (sObject *)col->target;
            if (STAB_SEL(target && obj->geometry, target)) {   // COL-02: geometry tested before its radius is read
                float rr = radius + obj->geometry->radius;
                if (col->m_fDist2 > rr * rr || target == col)
                    continue;
            }
            if (!obj->geometry)
                continue;
            float lp[3];
            VectorInverseTransform(lp, obj->world, *(float (*)[3])p);
            if (utl::IntersectSphereWithBB(lp, radius, *(float (*)[2][3])obj->geometry->bboxMin, s_RayHit.m_vLocal)) {
                TransformPoint(s_RayHit.m_vPoint, &obj->world.m[0][0], s_RayHit.m_vLocal);
                s_RayHit.m_vDir[0] = s_RayHit.m_vLocal[0] - p[0];
                s_RayHit.m_vDir[1] = s_RayHit.m_vLocal[1] - p[1];
                s_RayHit.m_vDir[2] = s_RayHit.m_vLocal[2] - p[2];
                FastNormalize(s_RayHit.m_vDir, s_RayHit.m_vDir);
                s_RayHit.m_pZone = 0;
                s_RayHit.m_pSource = hit ? hit->m_pSource : 0;
                s_RayHit.m_pHit = 0;
                s_RayHit.m_pObject = obj;
                s_RayHit.m_pBody = col->m_pBody;
                s_RayHit.m_pColObj = col;
                s_RayHit.m_n4C = 0;
                col->ApplyDamage(info, expl, &s_RayHit, true);
            }
        }
    }
    if (hit) {
        if (hit->m_pSource && target)
            m_pListeners->OnHit((char *)hit);
        sRuntimeInstance *e;
        if (hit->m_pHit && (e = FindExplosive(hit->m_pHit, 0x1C)) != 0)
            ((IExplosive *)e)->OnHit((char *)hit);
    }
}

// FUNCTION: SH3COLLISIONS 0x1000d520
SH3ColManager::SH3ColManager(sRuntimeInstance **list, sObject *owner) : sController(list)
{
    m_pListeners = new CHitListeners;
    if (owner)
        sRuntimeClass::Create("SH3CollisionEffects", &owner->subObjects, (unsigned int)owner, 0);
    m_pOwner = owner;
}

// A2-SIM-02: the step of COL-17's loops (fixes on). The saved successor covers "the current ship broke"; when
// instead the saved successor itself was unlinked (a listener broke it: Break -> m_Node.Remove() clears its
// next and pprev) and the current ship is still linked, the successor is taken from the current node again
// (Remove relinked it), so the pass goes on with the ship after the broken one, as v1.3 did.
static inline sAutoList *StabColStep(sAutoList *n, sAutoList *saved)
{
    if (saved && !saved->pprev && n->pprev)
        return n->next;
    return saved;
}

// FUNCTION: SH3COLLISIONS 0x1000d5a0
// The collision pass: every object against the terrain and the static objects, then every pair.
// 1. Grounding: for each moving ship whose bounding sphere touches the terrain, its collision
//    spheres (zones marked "Collision") are tested; the deepest contact (or a static object's)
//    pushes the body out along the normal and an impulse with restitution 0.4 is applied; the
//    lost kinetic energy is passed to the OnImpact listeners (SH3CollisionEffects: damage, dust).
// 2. Ship against ship: pairs whose bounding spheres overlap are swept (CollidePair); both are
//    put back to their transforms of the frame start, the impulse is exchanged with the lower
//    of their two Rebound values, both bodies are advanced half a step, and the energies lost
//    go to the OnCollision listeners (collision damage, effects).
// Contact points are converted to the rigid body's space (x10) before the impulses.
void SH3ColManager::Action(float dt)
{
    if (dt == 0.0f && m_pOwner && SCENE_COMMANDS(m_pOwner))
        sRuntimeClass::Create(g_szSH3CollisionsCommands, &SCENE_COMMANDS(m_pOwner)->subObjects, (unsigned int)m_pOwner, 0);
    sAutoList *n; sAutoList *stabNext; sAutoList *stabNextM;   // COL-17: the saved next nodes (used by the fixes only)
    for (n = g_ColisionableObjects; n; n = STAB_SEL(StabColStep(n, stabNext), n->next)) { STAB_DO(stabNext = n->next)   // COL-17, A2-SIM-02 (StabColStep: the saved next ship broken by a listener): a ship broken by a listener (Break unlinks its node) does not end the pass
        ColisionableObject *col = ((TListNode<ColisionableObject> *)n)->owner;
        sObject *obj = (sObject *)col->target;
        if (!col->m_bCenterValid)
            col->UpdateCenter();
        if (!col->m_pBody || !col->m_pBody->running)
            continue;
        STerrainHit best;
        best.m_pHit = 0;
        best.m_fDepth = 0;
        if (TerrainCollide(col->m_vCenter, obj->geometry->radius, 0)) {
            for (sAutoList *z = col->m_pHead; z; z = z->next) {
                CZonesCtrl *zc = ((TListNode<CZonesCtrl> *)z)->owner;
                CZonesMesh *mesh = zc->m_pMesh;
                sObject *zo = (sObject *)zc->m_n30;
                if (mesh && mesh->m_pAll) {
                    for (int i = 0; i < mesh->m_n18; i++) {
                        CSphereZone *s = &((CSphereZone *)mesh->m_pAll)[i];
                        float p[3];
                        ColXformZ(p, &zo->world.m[0][0], s->m_vCenter);
                        STerrainHit *h = TerrainCollide(p, s->m_fRadius, 0);
                        if (h && h->m_fDepth > best.m_fDepth)
                            best = *h;
                    }
                }
            }
        }
        for (sAutoList *s = g_StaticObjects; s; s = s->next) {
            float sphere[4], p[3], normal[3], depth;
            sphere[0] = col->m_vCenter[0];
            sphere[1] = col->m_vCenter[1];
            sphere[2] = col->m_vCenter[2];
            CStaticCollider *so = ((TListNode<CStaticCollider> *)s)->owner;
            sphere[3] = obj->geometry->radius;
            sObject *hit;
            if (so->Collide(sphere, p) && (hit = SphereHit(col, so, p, normal, &depth)) != 0 && depth > best.m_fDepth) {
                best.m_fDepth = depth;
                best.m_vPoint[0] = p[0];
                best.m_vPoint[1] = p[1];
                best.m_vPoint[2] = p[2];
                best.m_vNormal[0] = normal[0];
                best.m_vNormal[1] = normal[1];
                best.m_vNormal[2] = normal[2];
                best.m_pHit = hit;
            }
        }
        if (best.m_fDepth > 0.0f) {
            best.m_pObject = col;
            best.m_pBody = col->m_pBody;
            float p[3];
            p[0] = best.m_vNormal[0] * best.m_fDepth + obj->world.t[0];
            p[1] = best.m_vNormal[1] * best.m_fDepth + obj->world.t[1];
            p[2] = best.m_vNormal[2] * best.m_fDepth + obj->world.t[2];
            col->m_pBody->SetPosition(p, true);
            VectorInverseTransform(p, obj->world, best.m_vPoint);
            float *c = col->m_pBody->m_vCenter;
            p[0] -= c[0];
            p[1] -= c[1];
            p[2] -= c[2];
            p[0] *= 10.0f;
            p[1] *= 10.0f;
            p[2] *= 10.0f;
            best.m_fEnergy = col->m_pBody->GetEnergy();
            ImpulseOnSurface(col->m_pBody, 0.4f, p, best.m_vNormal);
            best.m_fEnergy -= col->m_pBody->GetEnergy();
            sRuntimeInstance *e;
            if (best.m_pHit && (e = FindExplosive(best.m_pHit, 0x1C)) != 0)
                ((IExplosive *)e)->OnImpact((char *)&best);
            std::vector<IExplosive *> list(m_pListeners->m_List);
            for (std::vector<IExplosive *>::iterator it = list.begin(); it != list.end(); ++it)
                (*it)->OnImpact((char *)&best);
            if (!col->m_bCenterValid)
                col->UpdateCenter();
        }
    }
    for (n = g_ColisionableObjects; n; n = STAB_SEL(StabColStep(n, stabNext), n->next)) { STAB_DO(stabNext = n->next)   // COL-17, A2-SIM-02
        ColisionableObject *a = ((TListNode<ColisionableObject> *)n)->owner;
        sObject *oa = (sObject *)a->target;
        if (!a->m_pZones)
            continue;
        for (sAutoList *m = n->next; m; m = STAB_SEL(stabNextM, m->next)) { STAB_DO(if (!n->pprev) break; stabNextM = m->next)   // COL-17: stop the inner loop once ship a has broken
            ColisionableObject *b = ((TListNode<ColisionableObject> *)m)->owner;
            sObject *ob = (sObject *)b->target;
            if (!b->m_pZones)
                continue;
            float dx = a->m_vCenter[0] - b->m_vCenter[0];
            float dy = a->m_vCenter[1] - b->m_vCenter[1];
            float dz = a->m_vCenter[2] - b->m_vCenter[2];
            float rr = ob->geometry->radius + oa->geometry->radius;
            if (dx * dx + dy * dy + dz * dz > rr * rr)
                continue;
            SColPair pair;
            pair.m_pObjA = 0;
            pair.m_pObjB = 0;
            pair.m_fEnergyA = 0;
            pair.m_fEnergyB = 0;
            if (!CollidePair(a, b, &pair))
                continue;
            if (!a->m_pBody) {
                oa->world = a->m_Local;
                oa->world.flag = true;
            } else {
                a->m_pBody->m_Transform = a->m_Saved;
                a->m_pBody->UpdateTransform(0);
            }
            if (!b->m_pBody) {
                ob->world = b->m_Local;
                ob->world.flag = true;
            } else {
                b->m_pBody->m_Transform = b->m_Saved;
                b->m_pBody->UpdateTransform(0);
            }
            pair.m_pA = a;
            pair.m_pB = b;
            pair.m_vImpulse[2] = 0;
            pair.m_vImpulse[1] = 0;
            pair.m_vImpulse[0] = 0;
            if (a->m_pBody && b->m_pBody) {
                float pa[3], pb[3];
                float *c = a->m_pBody->m_vCenter;
                pa[0] = pair.m_vPointA[0] - c[0];       // P7: the difference first, then the scale (each
                pa[1] = pair.m_vPointA[1] - c[1];       // float-rounded, as the original; 53-bit precision)
                pa[2] = pair.m_vPointA[2] - c[2];
                pa[0] *= 10.0f;
                pa[1] *= 10.0f;
                pa[2] *= 10.0f;
                c = b->m_pBody->m_vCenter;
                pb[0] = pair.m_vPointB[0] - c[0];
                pb[1] = pair.m_vPointB[1] - c[1];
                pb[2] = pair.m_vPointB[2] - c[2];
                pb[0] *= 10.0f;
                pb[1] *= 10.0f;
                pb[2] *= 10.0f;
                pair.m_fEnergyA = a->m_pBody->GetEnergy();
                pair.m_fEnergyB = b->m_pBody->GetEnergy();
                float rebound = b->m_fRebound < a->m_fRebound ? b->m_fRebound : a->m_fRebound;
                ImpulseBetween(a->m_pBody, b->m_pBody, rebound, pa, pb, &pair);
                float h = dt * 0.5f;
                a->m_pBody->Action(h);
                b->m_pBody->Action(h);
                pair.m_fEnergyA -= a->m_pBody->GetEnergy();
                pair.m_fEnergyB -= b->m_pBody->GetEnergy();
            }
            std::vector<IExplosive *> list(m_pListeners->m_List);
            for (std::vector<IExplosive *>::iterator it = list.begin(); it != list.end(); ++it)
                (*it)->OnCollision((char *)&pair);
        }
    }
    for (n = g_ColisionableObjects; n; n = n->next)
        ((TListNode<ColisionableObject> *)n)->owner->m_bCenterValid = false;
}

// In-class members (bound by sh3match):
// FUNCTION: SH3COLLISIONS 0x1000a250
// GetClassID
// FUNCTION: SH3COLLISIONS 0x1000a870
// SH3ColManager::Clone
// FUNCTION: SH3COLLISIONS 0x1000a8b0
// ??_GSH3ColManagerClass
// FUNCTION: SH3COLLISIONS 0x1000bee0
// ??_GSH3ColManager
// FUNCTION: SH3COLLISIONS 0x1000e0a0
// SH3ColManagerClass::CreateInstance
